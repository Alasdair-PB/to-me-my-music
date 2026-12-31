#include "platform/media_foundation.h"

#include "platform/check.h"

#include <mfapi.h>

namespace to_me_my_music::platform {

MediaFoundation::MediaFoundation()
{
    check(MFStartup(MF_VERSION), "Could not start Windows Media Foundation.");
}

MediaFoundation::~MediaFoundation()
{
    MFShutdown();
}

} // namespace to_me_my_music::platform
