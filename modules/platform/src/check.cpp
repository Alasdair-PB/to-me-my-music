#include "platform/check.h"

#include <format>
#include <stdexcept>

namespace to_me_my_music::platform {

void check(HRESULT result, const char* message)
{
    if (FAILED(result)) {
        throw std::runtime_error(std::format("{} (error {:#010x})", message, static_cast<unsigned long>(result)));
    }
}

} // namespace to_me_my_music::platform
