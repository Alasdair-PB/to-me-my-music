#pragma once

#include <windows.h>

#include <string>

namespace to_me_my_music::app {

// Converts a size for the window's display scaling.
int scaled(HWND window, int size);

HWND create_control(HWND parent, const wchar_t* type, const wchar_t* text, DWORD style, int id = 0);

// Shows text while the mouse is over a control in the window.
void add_hover_text(HWND window, HWND control, const wchar_t* text);

void register_window_class(const wchar_t* name, WNDPROC procedure);

std::wstring text_of(HWND control);

// Such as 3:10 or 1:02:05
std::wstring time_text(double seconds);

} // namespace to_me_my_music::app
