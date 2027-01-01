#include "player/player.h"

#include "advert_script.h"
#include "messages.h"
#include "mix_script.h"
#include "page_script.h"
#include "playlist_script.h"

#include "platform/check.h"
#include "platform/text_encoding.h"

#include <ole2.h> // WebView2.h needs this first
#include <WebView2.h>
#include <WebView2EnvironmentOptions.h>
#include <wrl.h>

#include <exception>
#include <format>
#include <optional>
#include <string_view>

namespace to_me_my_music::player {
namespace {

using namespace Microsoft::WRL;
using platform::check;

constexpr char start_message[] = "Could not start WebView2, the Windows component that shows web pages.";
constexpr std::wstring_view youtube_site = L"https://www.youtube.com/";

// Lets videos start by themselves, and keeps the page working at full speed while it is covered or minimised.
constexpr wchar_t browser_arguments[] =
    L"--autoplay-policy=no-user-gesture-required --disable-background-timer-throttling "
    L"--disable-renderer-backgrounding --disable-backgrounding-occluded-windows "
    L"--disable-features=CalculateNativeWinOcclusion";

// Text that WebView2 allocated.
std::wstring take_text(wchar_t* text)
{
    std::wstring result = text ? text : L"";
    CoTaskMemFree(text);
    return result;
}

void wait_for_exit(DWORD process_id)
{
    constexpr DWORD longest_wait = 3000;
    if (const HANDLE process = process_id ? OpenProcess(SYNCHRONIZE, FALSE, process_id) : nullptr) {
        WaitForSingleObject(process, longest_wait);
        CloseHandle(process);
    }
}

} // namespace

struct Player::State : std::enable_shared_from_this<Player::State> {
    HWND parent = nullptr;
    Events events;
    RECT area{};
    std::wstring page; // To open once the browser is ready
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> view;
    bool is_closed = false;

    // Runs one step of starting the browser, reporting a failure instead of throwing into WebView2.
    template <typename Step>
    HRESULT attempt(Step step)
    {
        if (!is_closed) {
            try {
                step();
            } catch (const std::exception& error) {
                events.on_failed(error.what());
            }
        }
        return S_OK;
    }

    void create_browser(const std::filesystem::path& folder)
    {
        const auto options = Make<CoreWebView2EnvironmentOptions>();
        check(options->put_AdditionalBrowserArguments(browser_arguments), start_message);
        const auto on_created = Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [self = shared_from_this()](HRESULT result, ICoreWebView2Environment* environment) {
                return self->attempt([&] {
                    check(result, start_message);
                    self->create_private_view(environment);
                });
            });
        check(CreateCoreWebView2EnvironmentWithOptions(nullptr, folder.c_str(), options.Get(), on_created.Get()),
              start_message);
    }

    void create_private_view(ICoreWebView2Environment* environment)
    {
        ComPtr<ICoreWebView2Environment10> creator;
        ComPtr<ICoreWebView2ControllerOptions> options;
        check(environment->QueryInterface(IID_PPV_ARGS(&creator)), start_message);
        check(creator->CreateCoreWebView2ControllerOptions(&options), start_message);
        check(options->put_IsInPrivateModeEnabled(TRUE), start_message);
        const auto on_created = Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
            [self = shared_from_this()](HRESULT result, ICoreWebView2Controller* created) {
                return self->attempt([&] {
                    check(result, start_message);
                    self->use_view(created);
                });
            });
        check(creator->CreateCoreWebView2ControllerWithOptions(parent, options.Get(), on_created.Get()), start_message);
    }

    void use_view(ICoreWebView2Controller* created)
    {
        controller = created;
        check(controller->get_CoreWebView2(&view), start_message);
        check(controller->put_Bounds(area), start_message);
        mute();
        reject_optional_cookies();
        listen_to_page();
        // Opening the page waits until the script is in place.
        const auto on_added = Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>(
            [self = shared_from_this()](HRESULT result, const wchar_t*) {
                return self->attempt([&] {
                    check(result, start_message);
                    self->open_page();
                });
            });
        const std::wstring scripts = std::wstring(advert_script) + page_script + playlist_script + mix_script;
        check(view->AddScriptToExecuteOnDocumentCreated(scripts.c_str(), on_added.Get()), start_message);
    }

    // Mutes the whole browser before any page opens, so that nothing is heard. The copied sound isn't affected.
    void mute()
    {
        ComPtr<ICoreWebView2_8> sound;
        check(view.As(&sound), start_message);
        check(sound->put_IsMuted(TRUE), start_message);
    }

    // Stores the answer that YouTube keeps when someone rejects them, so that it doesn't ask. If this ever stops
    // working, YouTube asks as usual.
    void reject_optional_cookies()
    {
        ComPtr<ICoreWebView2_2> browser;
        ComPtr<ICoreWebView2CookieManager> cookies;
        ComPtr<ICoreWebView2Cookie> answer;
        if (SUCCEEDED(view.As(&browser)) && SUCCEEDED(browser->get_CookieManager(&cookies))
            && SUCCEEDED(cookies->CreateCookie(L"SOCS", L"CAI", L".youtube.com", L"/", &answer))) {
            answer->put_IsSecure(TRUE);
            cookies->AddOrUpdateCookie(answer.Get());
        }
    }

    void listen_to_page()
    {
        EventRegistrationToken token{};
        const std::weak_ptr<State> weak = weak_from_this(); // The view holds these callbacks, so avoid a loop.
        check(view->add_WebMessageReceived(
                  Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                      [weak](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* message) {
                          const std::shared_ptr<State> self = weak.lock();
                          return self ? self->attempt([&] { self->read_message(message); }) : S_OK;
                      })
                      .Get(),
                  &token),
              start_message);
        check(view->add_NewWindowRequested(
                  Callback<ICoreWebView2NewWindowRequestedEventHandler>(
                      [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* request) {
                          return request->put_Handled(TRUE); // Everything stays in this window.
                      })
                      .Get(),
                  &token),
              start_message);
    }

    void read_message(ICoreWebView2WebMessageReceivedEventArgs* message)
    {
        wchar_t* source = nullptr;
        wchar_t* text = nullptr;
        message->get_Source(&source);
        const bool is_youtube = take_text(source).starts_with(youtube_site);
        if (is_youtube && SUCCEEDED(message->TryGetWebMessageAsString(&text))) {
            on_message(take_text(text));
        }
    }

    void on_message(std::wstring_view text)
    {
        constexpr std::wstring_view video = L"video:";
        constexpr std::wstring_view sound = L"sound:";
        constexpr std::wstring_view list = L"playlist:";
        constexpr std::wstring_view failed = L"failed:";
        if (text.starts_with(sound)) {
            events.on_sound(decode_data(text.substr(sound.size())));
        } else if (text == L"restart") {
            events.on_restart();
        } else if (text == L"loading") {
            events.on_activity(Activity::loading);
        } else if (text == L"advert") {
            events.on_activity(Activity::advert);
        } else if (text == L"skippable-advert") {
            events.on_activity(Activity::skippable_advert);
        } else if (text.starts_with(video)) {
            const std::optional<Video> details = read_video(text.substr(video.size()));
            check(details ? S_OK : E_FAIL, "Could not read the video's details.");
            events.on_video(*details);
        } else if (text.starts_with(list)) {
            const std::optional<Playlist> playlist = read_playlist(text.substr(list.size()));
            check(playlist ? S_OK : E_FAIL, "Could not read the playlist.");
            events.on_playlist(*playlist);
        } else if (text.starts_with(failed)) {
            events.on_failed(platform::to_utf8(text.substr(failed.size())));
        }
    }

    void open_page()
    {
        if (view && !page.empty()) {
            check(view->Navigate(page.c_str()), "Could not open the video.");
        }
    }
};

Player::Player(HWND parent, const std::filesystem::path& folder, Events events)
    : state_(std::make_shared<State>())
{
    state_->parent = parent;
    state_->events = std::move(events);
    state_->create_browser(folder);
}

Player::~Player()
{
    state_->is_closed = true;
    UINT32 browser = 0;
    if (state_->view) {
        state_->view->get_BrowserProcessId(&browser);
    }
    if (state_->controller) {
        state_->controller->Close();
    }
    state_->view.Reset();
    state_->controller.Reset();
    wait_for_exit(browser); // It keeps its files open until then.
}

void Player::open(const std::string& page)
{
    state_->page = platform::to_wide(page);
    state_->open_page();
}

void Player::set_loaded(double seconds)
{
    if (state_->view) {
        state_->view->PostWebMessageAsString(std::format(L"loaded:{}", seconds).c_str());
    }
}

void Player::close_page()
{
    state_->page.clear();
    if (state_->view) {
        state_->view->Navigate(L"about:blank");
    }
}

void Player::focus()
{
    if (state_->controller) {
        state_->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
    }
}

void Player::set_size(int width, int height)
{
    state_->area = {0, 0, width, height};
    if (state_->controller) {
        state_->controller->put_Bounds(state_->area);
    }
}

} // namespace to_me_my_music::player
