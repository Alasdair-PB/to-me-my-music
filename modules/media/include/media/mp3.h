#pragma once

#include <filesystem>

namespace to_me_my_music::media {

// Converts a sound file that Windows can play. Call it from a thread that hasn't set up COM.
// Failures throw std::runtime_error.
void write_mp3(const std::filesystem::path& sound, const std::filesystem::path& mp3);

} // namespace to_me_my_music::media
