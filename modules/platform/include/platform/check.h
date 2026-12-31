#pragma once

#include <windows.h>

namespace to_me_my_music::platform {

// Throws std::runtime_error with this message if result is a failure.
void check(HRESULT result, const char* message);

} // namespace to_me_my_music::platform
