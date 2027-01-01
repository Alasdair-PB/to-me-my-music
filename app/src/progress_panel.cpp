#include "progress_panel.h"

#include "controls.h"

#include <commctrl.h>

#include <algorithm>
#include <format>

namespace to_me_my_music::app {
namespace {

constexpr wchar_t class_name[] = L"ToMeMyMusicProgress";
constexpr int bar_steps = 1000;

// Passes the button on to the main window.
LRESULT CALLBACK panel_procedure(HWND handle, UINT message, WPARAM first, LPARAM second)
{
    return message == WM_COMMAND ? SendMessageW(GetParent(handle), message, first, second)
                                 : DefWindowProcW(handle, message, first, second);
}

} // namespace

void ProgressPanel::create(HWND parent)
{
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&controls);
    register_window_class(class_name, panel_procedure);
    constexpr DWORD text_style = SS_CENTER | SS_NOPREFIX | SS_ENDELLIPSIS;
    panel_ = create_control(parent, class_name, L"", WS_CLIPCHILDREN | WS_CLIPSIBLINGS);
    SetWindowLongPtrW(panel_, GWL_EXSTYLE, WS_EX_CONTROLPARENT); // Lets Tab reach the button inside
    title_ = create_control(panel_, L"STATIC", L"", text_style);
    bar_ = create_control(panel_, PROGRESS_CLASSW, L"Progress", PBS_SMOOTH);
    message_ = create_control(panel_, L"STATIC", L"", text_style);
    timer_ = create_control(panel_, L"STATIC", L"", text_style);
    skip_ = create_control(panel_, L"BUTTON", L"&Let me skip", WS_TABSTOP, skip_id);
    show_skip(false);
    SendMessageW(bar_, PBM_SETRANGE32, 0, bar_steps);
    hide();
}

void ProgressPanel::set_font(HFONT font)
{
    for (const HWND control : {title_, message_, timer_, skip_}) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
}

void ProgressPanel::set_area(const RECT& area)
{
    const auto size = [this](int value) { return scaled(panel_, value); };
    const int width = area.right - area.left;
    const int height = area.bottom - area.top;
    const int inside = std::max(0, std::min(size(560), width - size(48)));
    const int left = (width - inside) / 2;
    const int top = std::max(0, height / 2 - size(50));
    SetWindowPos(panel_, HWND_TOP, area.left, area.top, width, height, SWP_NOACTIVATE);
    MoveWindow(title_, left, top, inside, size(24), TRUE);
    MoveWindow(bar_, left, top + size(36), inside, size(18), TRUE);
    MoveWindow(message_, left, top + size(66), inside, size(24), TRUE);
    MoveWindow(timer_, left, top + size(94), inside, size(24), TRUE);
    MoveWindow(skip_, (width - size(120)) / 2, top + size(128), size(120), size(28), TRUE);
}

void ProgressPanel::show(const std::wstring& title, const std::wstring& message)
{
    set_title(title);
    is_advert_ = false;
    show_skip(false);
    progress_ = message;
    show_message(progress_);
    loaded_ = 0;
    duration_ = 0;
    total_time_ = 0;
    loading_time_ = 0;
    updated_at_ = GetTickCount64();
    update_timer();
    SendMessageW(bar_, PBM_SETSTATE, PBST_NORMAL, 0);
    SendMessageW(bar_, PBM_SETPOS, 0, 0);
    reveal();
}

void ProgressPanel::set_title(const std::wstring& title)
{
    SetWindowTextW(title_, title.c_str());
}

void ProgressPanel::hide()
{
    ShowWindow(panel_, SW_HIDE);
}

void ProgressPanel::reveal()
{
    ShowWindow(panel_, SW_SHOWNA);
}

void ProgressPanel::show_skip(bool is_shown)
{
    if (!is_shown && GetFocus() == skip_) {
        SetFocus(GetParent(panel_)); // The keyboard can't stay on a hidden button.
    }
    ShowWindow(skip_, is_shown ? SW_SHOWNA : SW_HIDE);
}

void ProgressPanel::show_message(const std::wstring& message)
{
    SetWindowTextW(message_, message.c_str());
}

void ProgressPanel::set_progress(double loaded, double duration)
{
    loaded_ = loaded;
    duration_ = duration;
    const double part = std::clamp(loaded / duration, 0.0, 1.0);
    SendMessageW(bar_, PBM_SETPOS, static_cast<WPARAM>(part * bar_steps), 0);
    progress_ = time_text(std::min(loaded, duration)) + L" of " + time_text(duration);
    if (!is_advert_) {
        show_message(progress_);
    }
}

void ProgressPanel::update_timer()
{
    const ULONGLONG now = GetTickCount64();
    const ULONGLONG passed = now - updated_at_;
    updated_at_ = now;
    total_time_ += passed;
    loading_time_ += is_advert_ ? 0 : passed;

    std::wstring text = L"Time taken: " + time_taken();
    if (loaded_ > 0 && loading_time_ > 0) {
        const double seconds_left = static_cast<double>(loading_time_) / 1000 * std::max(0.0, duration_ - loaded_) / loaded_;
        text += L"   About " + time_text(seconds_left) + L" left";
    }
    SetWindowTextW(timer_, text.c_str());
}

std::wstring ProgressPanel::time_taken() const
{
    return time_text(static_cast<double>(total_time_) / 1000);
}

void ProgressPanel::set_advert(bool is_advert, bool can_skip)
{
    show_skip(can_skip);
    if (is_advert == is_advert_) {
        return;
    }
    is_advert_ = is_advert;
    SendMessageW(bar_, PBM_SETSTATE, is_advert ? PBST_PAUSED : PBST_NORMAL, 0);
    show_message(is_advert ? L"Paused for an advert. This will carry on by itself." : progress_);
}

void ProgressPanel::set_saving()
{
    set_advert(false, false);
    update_timer();
    SendMessageW(bar_, PBM_SETPOS, bar_steps, 0);
    show_message(L"Making the MP3...");
}

} // namespace to_me_my_music::app
