#pragma once

#include <windows.h>

#include <string>

namespace to_me_my_music::app {

// Covers the web page while a video is converted, so that it can't be clicked by accident.
class ProgressPanel {
public:
    static constexpr int skip_id = 301; // Sent to the parent window when "Let me skip" is chosen

    void create(HWND parent);
    void set_font(HFONT font);
    void set_area(const RECT& area);

    void show(const std::wstring& title, const std::wstring& message = L"Opening the video...");
    void set_title(const std::wstring& title);
    void hide();
    void reveal(); // Shows it again as it was
    void set_progress(double loaded, double duration); // In seconds
    void set_advert(bool is_advert, bool can_skip);
    void set_saving();
    void update_timer(); // Call it about once a second
    std::wstring time_taken() const;
    bool is_advert() const { return is_advert_; }

private:
    void show_message(const std::wstring& message);
    void show_skip(bool is_shown);

    HWND panel_ = nullptr;
    HWND title_ = nullptr;
    HWND bar_ = nullptr;
    HWND message_ = nullptr;
    HWND timer_ = nullptr;
    HWND skip_ = nullptr;
    std::wstring progress_; // The message to go back to after an advert
    bool is_advert_ = false;
    double loaded_ = 0;
    double duration_ = 0;
    ULONGLONG updated_at_ = 0;
    ULONGLONG total_time_ = 0;   // Milliseconds since loading started
    ULONGLONG loading_time_ = 0; // The same, without adverts
};

} // namespace to_me_my_music::app
