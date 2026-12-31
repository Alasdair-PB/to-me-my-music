#pragma once

#include <windows.h>

#include <filesystem>
#include <optional>

namespace to_me_my_music::app {

// Empty if it was cancelled. Failures throw std::runtime_error.
std::optional<std::filesystem::path> ask_for_folder(HWND owner, const wchar_t* title);

} // namespace to_me_my_music::app
