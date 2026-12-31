#pragma once

#include <string>
#include <string_view>

// Text is UTF-8, except where Windows needs UTF-16.
namespace to_me_my_music::platform {

std::wstring to_wide(std::string_view text);
std::string to_utf8(std::wstring_view text);

} // namespace to_me_my_music::platform
