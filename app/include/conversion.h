#pragma once

#include "fragments/sound_buffer.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace to_me_my_music::app {

// One video's sound on its way to an MP3. Failures throw std::runtime_error.
class Conversion {
public:
    Conversion(std::wstring title, double duration);

    void add(std::span<const std::uint8_t> data) { sound_.add(data); }
    void restart() { sound_.restart(); }

    const std::wstring& title() const { return title_; }
    double duration() const { return duration_; }
    double loaded() const { return sound_.loaded(); }
    bool is_complete() const;

    // Returns the finished MP3, named after the video with name_start before it. This takes a while, so it runs on its own thread.
    std::filesystem::path save(const std::filesystem::path& folder, const std::wstring& name_start) const;

private:
    std::wstring title_;
    double duration_;
    fragments::SoundBuffer sound_;
};

} // namespace to_me_my_music::app
