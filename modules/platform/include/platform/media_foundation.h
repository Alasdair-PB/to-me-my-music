#pragma once

namespace to_me_my_music::platform {

// Windows' media tools are available for as long as this exists. Throws std::runtime_error if they can't start.
class MediaFoundation {
public:
    MediaFoundation();
    ~MediaFoundation();
    MediaFoundation(const MediaFoundation&) = delete;
    MediaFoundation& operator=(const MediaFoundation&) = delete;
};

} // namespace to_me_my_music::platform
