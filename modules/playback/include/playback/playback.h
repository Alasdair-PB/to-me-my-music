#pragma once

#include <filesystem>
#include <memory>

namespace to_me_my_music::playback {

enum class State { empty, playing, paused, ended, failed };

// Plays one sound file at a time, on this program's own Windows audio channel. Use it from one thread that
// has set up COM. Failures throw std::runtime_error, except ones found later, which state() reports.
class Playback {
public:
    Playback();
    ~Playback();
    Playback(const Playback&) = delete;
    Playback& operator=(const Playback&) = delete;

    // Starts playing this file instead of any other.
    void open(const std::filesystem::path& file);
    void close(); // Also lets go of the file

    void play();
    void pause();
    void move_to(double seconds);

    const std::filesystem::path& file() const; // Empty if none is open
    State state() const;
    double position() const; // In seconds
    double duration() const; // 0 until it is known

private:
    struct Engine;
    std::unique_ptr<Engine> engine_;
};

} // namespace to_me_my_music::playback
