#include "main_window.h"

#include "controls.h"
#include "downloads.h"
#include "progress_panel.h"
#include "recent_panel.h"
#include "window_settings.h"

#include "platform/text_encoding.h"
#include "youtube/link.h"

#include <commctrl.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <optional>
#include <string>

namespace to_me_my_music::app {
namespace {

constexpr wchar_t class_name[] = L"ToMeMyMusicWindow";
constexpr wchar_t app_name[] = L"To Me, My Music";
constexpr int link_id = 101; // Not 1, which is IDOK
constexpr int generate_id = 102;
constexpr int song_count_id = 103;
constexpr int block_id = 104;
constexpr int discover_id = 105;
constexpr int most_songs = 50; // In a generated playlist. Many mixes run out before 100.
constexpr int divider_width = 6;
constexpr double smallest_share = 0.25; // Of the window's width, for the music list
constexpr double largest_share = 0.85;
constexpr UINT skipped_message = Downloads::saved_message + 1;

struct Window {
    HWND handle = nullptr;
    HWND link = nullptr;
    HWND button = nullptr;
    HWND song_count = nullptr; // For a generated playlist
    HWND song_arrows = nullptr;
    HWND generate = nullptr;
    HWND block_adverts = nullptr;
    HWND discover = nullptr;
    HWND status = nullptr;
    HWND page = nullptr; // Holds the web page, so that it can be disabled
    HFONT font = nullptr;
    ProgressPanel progress;
    RecentPanel recent;
    double recent_share = 0.42; // Of the window's width. The page has the rest.
    std::wstring skipped; // Songs to report once a playlist has finished
    std::unique_ptr<Downloads> downloads;
};

std::string trimmed(const std::wstring& text)
{
    const std::size_t first = text.find_first_not_of(L" \t");
    return first == std::wstring::npos ? std::string()
                                       : platform::to_utf8(text.substr(first, text.find_last_not_of(L" \t") - first + 1));
}

void show_status(Window& window, const std::wstring& text)
{
    SetWindowTextW(window.status, text.c_str());
}

// Shows whether there is something to cancel.
void show_stage(Window& window)
{
    const bool is_busy = window.downloads->is_busy();
    for (const HWND control : {window.link, window.song_count, window.song_arrows, window.generate, window.discover}) {
        EnableWindow(control, !is_busy);
    }
    EnableWindow(window.button, !is_busy || window.downloads->can_cancel());
    SetWindowTextW(window.button, is_busy ? L"&Cancel" : L"&Convert");
}

// The keyboard can't stay on a page that is about to be covered, but it can stay anywhere else.
void leave_page(Window& window)
{
    const HWND focus = GetFocus();
    if (!focus || focus == window.page || IsChild(window.page, focus)) {
        SetFocus(window.button);
    }
}

bool is_blocking_adverts(const Window& window)
{
    return SendMessageW(window.block_adverts, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

bool is_discovering(const Window& window)
{
    return SendMessageW(window.discover, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void create_downloads(Window& window)
{
    DownloadEvents events;
    events.on_status = [&window](const std::wstring& text) { show_status(window, text); };
    events.on_stage = [&window] { show_stage(window); };
    events.on_covered = [&window] { leave_page(window); };
    events.on_saved = [&window](const std::filesystem::path& file) { window.recent.add(file); };
    events.has_song = [&window](const youtube::SongNames& song) { return window.recent.has_song(song); };
    events.has_artist = [&window](const std::wstring& artist) { return window.recent.has_artist(artist); };
    events.on_blocking_stopped = [&window] {
        SendMessageW(window.block_adverts, BM_SETCHECK, BST_UNCHECKED, 0);
        save_advert_blocking(false);
    };
    events.on_skipped = [&window](const std::wstring& skipped) {
        window.skipped = skipped;
        PostMessageW(window.handle, skipped_message, 0, 0); // The browser may be waiting for this to return.
    };
    window.downloads = std::make_unique<Downloads>(window.handle, window.page, window.progress, std::move(events));
    window.downloads->set_advert_blocking(is_blocking_adverts(window));
}

enum class Choice { song, playlist, neither };

Choice ask_what_to_convert(HWND parent)
{
    constexpr int song = 1001;
    constexpr int playlist = 1002;
    const TASKDIALOG_BUTTON buttons[] = {{song, L"Just this song"}, {playlist, L"The whole playlist"}};
    TASKDIALOGCONFIG dialog{};
    dialog.cbSize = sizeof(dialog);
    dialog.hwndParent = parent;
    dialog.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
    dialog.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    dialog.pszWindowTitle = app_name;
    dialog.pszMainInstruction = L"This song is part of a playlist. What do you want to convert?";
    dialog.pButtons = buttons;
    dialog.cButtons = static_cast<UINT>(std::size(buttons));
    int answer = 0;
    TaskDialogIndirect(&dialog, &answer, nullptr, nullptr);
    return answer == song ? Choice::song : answer == playlist ? Choice::playlist : Choice::neither;
}

// Why a playlist can't be converted. Empty if it can.
std::wstring playlist_problem(const std::string& playlist)
{
    switch (youtube::playlist_type(playlist)) {
    case youtube::PlaylistType::mix:
        return L"That is a YouTube mix, which has no end, so it can't be converted.";
    case youtube::PlaylistType::personal:
        return L"That playlist needs a YouTube account, so it can't be converted.";
    default:
        return L"";
    }
}

void convert(Window& window)
{
    const std::string link = trimmed(text_of(window.link));
    const std::optional<std::string> video = youtube::video_id(link);
    const std::optional<std::string> playlist = youtube::playlist_id(link);
    const std::wstring problem = playlist ? playlist_problem(*playlist) : L"";
    if (!video && !playlist) {
        show_status(window, L"That isn't a link to a YouTube video or playlist.");
    } else if (!video && !problem.empty()) {
        show_status(window, problem);
    } else if (!playlist || !problem.empty()) {
        window.downloads->start_video(*video);
    } else {
        const Choice choice = video ? ask_what_to_convert(window.handle) : Choice::playlist;
        if (choice == Choice::playlist) {
            window.downloads->start_playlist(*playlist);
        } else if (choice == Choice::song) {
            window.downloads->start_video(*video);
        }
    }
}

// Converts songs like the one in the link.
void generate_playlist(Window& window)
{
    const std::optional<std::string> video = youtube::video_id(trimmed(text_of(window.link)));
    BOOL is_number = FALSE;
    const UINT songs = GetDlgItemInt(window.handle, song_count_id, &is_number, FALSE);
    if (!video) {
        show_status(window, L"Paste a link to a song on YouTube, then choose Find Similar.");
    } else if (!is_number || songs < 1 || songs > most_songs) {
        show_status(window, L"Choose between 1 and " + std::to_wstring(most_songs) + L" songs.");
    } else {
        window.downloads->start_mix(*video, static_cast<int>(songs), is_discovering(window));
    }
}

void create_controls(Window& window)
{
    window.link = create_control(window.handle, L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, link_id);
    window.button = create_control(window.handle, L"BUTTON", L"&Convert", WS_TABSTOP | BS_DEFPUSHBUTTON, IDOK);
    window.song_count = create_control(window.handle, L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_NUMBER, song_count_id);
    window.song_arrows = create_control(window.handle, UPDOWN_CLASSW, L"", UDS_SETBUDDYINT | UDS_ARROWKEYS);
    SendMessageW(window.song_count, EM_SETLIMITTEXT, 3, 0);
    SendMessageW(window.song_arrows, UDM_SETBUDDY, reinterpret_cast<WPARAM>(window.song_count), 0);
    SendMessageW(window.song_arrows, UDM_SETRANGE32, 1, most_songs);
    SendMessageW(window.song_arrows, UDM_SETPOS32, 0, 25);
    window.generate = create_control(window.handle, L"BUTTON", L"&Find Similar", WS_TABSTOP, generate_id);
    window.discover = create_control(window.handle, L"BUTTON", L"&Discover artists", WS_TABSTOP | BS_AUTOCHECKBOX, discover_id);
    SendMessageW(window.discover, BM_SETCHECK, load_discovering() ? BST_CHECKED : BST_UNCHECKED, 0);
    window.block_adverts = create_control(window.handle, L"BUTTON", L"&Block adverts", WS_TABSTOP | BS_AUTOCHECKBOX, block_id);
    SendMessageW(window.block_adverts, BM_SETCHECK, load_advert_blocking() ? BST_CHECKED : BST_UNCHECKED, 0);
    window.status = create_control(window.handle, L"STATIC", L"Paste a link to a YouTube video or playlist, then choose Convert.",
                                   SS_NOPREFIX | SS_ENDELLIPSIS);
    window.page = create_control(window.handle, L"STATIC", L"", WS_CLIPCHILDREN | WS_CLIPSIBLINGS);
    window.progress.create(window.handle);
    window.recent.create(window.handle);
    add_hover_text(window.handle, window.generate, L"Generate a playlist of similar music");
    add_hover_text(window.handle, window.discover, L"Find Similar skips artists you already have");
    SetFocus(window.link);
}

void update_font(Window& window)
{
    NONCLIENTMETRICSW metrics{};
    metrics.cbSize = sizeof(metrics);
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, GetDpiForWindow(window.handle));
    const HFONT old_font = window.font;
    window.font = CreateFontIndirectW(&metrics.lfMessageFont);
    for (const HWND control : {window.link, window.button, window.song_count, window.generate, window.discover,
                               window.block_adverts, window.status}) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(window.font), TRUE);
    }
    window.progress.set_font(window.font);
    window.recent.set_font(window.font);
    DeleteObject(old_font);
}

// The gap between the page and the recent list, which can be dragged
RECT divider_area(const Window& window)
{
    RECT client{};
    GetClientRect(window.handle, &client);
    const auto size = [&window](int value) { return scaled(window.handle, value); };
    const LONG right = std::lround(client.right * (1 - window.recent_share));
    return {std::max<LONG>(0, right - size(divider_width)), std::min<LONG>(client.bottom, size(84)), right, client.bottom};
}

bool is_over_divider(const Window& window)
{
    const RECT area = divider_area(window);
    POINT mouse{};
    GetCursorPos(&mouse);
    ScreenToClient(window.handle, &mouse);
    return PtInRect(&area, mouse) != FALSE;
}

void arrange(Window& window)
{
    RECT client{};
    GetClientRect(window.handle, &client);
    const auto size = [&window](int value) { return scaled(window.handle, value); };
    const int width = client.right;
    MoveWindow(window.link, size(12), size(12), std::max(size(80), width - size(326)), size(26), TRUE);
    MoveWindow(window.button, width - size(302), size(11), size(86), size(28), TRUE);
    MoveWindow(window.song_count, width - size(204), size(12), size(40), size(26), TRUE);
    MoveWindow(window.song_arrows, width - size(164), size(12), size(18), size(26), TRUE);
    MoveWindow(window.generate, width - size(140), size(11), size(128), size(28), TRUE);
    MoveWindow(window.status, size(12), size(52), std::max(0, width - size(298)), size(22), TRUE);
    MoveWindow(window.discover, width - size(274), size(50), size(128), size(22), TRUE);
    MoveWindow(window.block_adverts, width - size(140), size(50), size(128), size(22), TRUE);

    const LONG top = std::min<LONG>(client.bottom, size(84));
    const RECT divider = divider_area(window);
    const RECT page{0, top, divider.left, client.bottom};
    MoveWindow(window.page, 0, top, page.right, client.bottom - top, TRUE);
    window.progress.set_area(page);
    window.recent.set_area({divider.right, top, width, client.bottom});
    window.downloads->set_page_size(page.right, client.bottom - top);
}

// Convert, or Enter anywhere
void on_button(Window& window)
{
    if (window.recent.has_list_focus()) {
        window.recent.play_selected();
    } else if (!window.downloads->is_busy()) {
        convert(window);
    } else if (window.downloads->can_cancel()) {
        window.downloads->cancel();
    }
}

void drag_divider(Window& window, int mouse)
{
    RECT client{};
    GetClientRect(window.handle, &client);
    const double share = 1 - static_cast<double>(mouse) / std::max<LONG>(1, client.right);
    window.recent_share = std::clamp(share, smallest_share, largest_share);
    arrange(window);
}

LRESULT CALLBACK window_procedure(HWND handle, UINT message, WPARAM first, LPARAM second)
{
    Window* const window = reinterpret_cast<Window*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
    if (!window) {
        return DefWindowProcW(handle, message, first, second);
    }
    switch (message) {
    case WM_SIZE:
        if (first != SIZE_MINIMIZED) {
            arrange(*window);
        }
        return 0;
    case WM_SETCURSOR:
        if (reinterpret_cast<HWND>(first) == handle && LOWORD(second) == HTCLIENT && is_over_divider(*window)) {
            SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
            return TRUE;
        }
        return DefWindowProcW(handle, message, first, second);
    case WM_LBUTTONDOWN:
        if (is_over_divider(*window)) {
            SetCapture(handle);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (GetCapture() == handle) {
            drag_divider(*window, static_cast<short>(LOWORD(second))); // Can be negative
        }
        return 0;
    case WM_LBUTTONUP:
        if (GetCapture() == handle) {
            ReleaseCapture();
            save_music_share(window->recent_share);
        }
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(first) != WA_INACTIVE) {
            window->recent.refresh(); // Files may have been moved meanwhile.
        }
        return DefWindowProcW(handle, message, first, second);
    case WM_COMMAND:
        if (LOWORD(first) == IDOK) {
            on_button(*window);
        } else if (LOWORD(first) == generate_id) {
            generate_playlist(*window);
        } else if (LOWORD(first) == block_id) {
            window->downloads->set_advert_blocking(is_blocking_adverts(*window));
            save_advert_blocking(is_blocking_adverts(*window));
        } else if (LOWORD(first) == discover_id) {
            save_discovering(is_discovering(*window));
        } else if (LOWORD(first) == ProgressPanel::skip_id) {
            window->downloads->let_user_skip();
        } else if (const HWND parent = GetParent(reinterpret_cast<HWND>(second)); parent && parent != handle) {
            SendMessageW(parent, message, first, second); // Enter on a button inside a panel arrives here.
        }
        return 0;
    case WM_TIMER:
        window->downloads->on_timer();
        return 0;
    case Downloads::saved_message:
        window->downloads->on_save_finished();
        return 0;
    case skipped_message:
        MessageBoxW(handle, window->skipped.c_str(), L"Songs that were skipped", MB_OK | MB_ICONINFORMATION);
        return 0;
    case WM_DPICHANGED: {
        const RECT& area = *reinterpret_cast<const RECT*>(second);
        update_font(*window);
        SetWindowPos(handle, nullptr, area.left, area.top, area.right - area.left, area.bottom - area.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DESTROY:
        SetWindowLongPtrW(handle, GWLP_USERDATA, 0);
        window->downloads.reset();
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(handle, message, first, second);
    }
}

HWND create_window(HINSTANCE instance)
{
    register_window_class(class_name, window_procedure);
    return CreateWindowExW(WS_EX_CONTROLPARENT, class_name, app_name, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                           CW_USEDEFAULT, CW_USEDEFAULT, 1200, 720, nullptr, nullptr, instance, nullptr);
}

} // namespace

int run(HINSTANCE instance, int show)
{
    Window window;
    window.handle = create_window(instance);
    if (!window.handle) {
        return 1;
    }
    window.recent_share = std::clamp(load_music_share().value_or(window.recent_share), smallest_share, largest_share);
    create_controls(window);
    create_downloads(window);
    SetWindowLongPtrW(window.handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&window));
    update_font(window);
    arrange(window);
    ShowWindow(window.handle, show);

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (window.recent.is_renaming() || !IsDialogMessageW(window.handle, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    DeleteObject(window.font);
    return static_cast<int>(message.wParam);
}

} // namespace to_me_my_music::app
