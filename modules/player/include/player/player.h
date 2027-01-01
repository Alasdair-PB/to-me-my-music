#pragma once

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace to_me_my_music::player {

enum class Activity { loading, advert, skippable_advert };

struct Video {
    double duration = 0;
    std::wstring channel;
    std::wstring title;
    std::vector<std::wstring> keywords; // The uploader's tags
    std::vector<std::pair<std::wstring, std::wstring>> credits; // Names in the description, each with YouTube's note about it
};

struct Playlist {
    std::wstring title;
    std::vector<std::string> videos; // Their IDs, in order
    int listed = 0; // How many YouTube says there are, or 0 if it doesn't
};

// What the player reports. All are called on the window's thread.
struct Events {
    std::function<void(const Video& video)> on_video; // Once, before any sound
    std::function<void(std::span<const std::uint8_t> data)> on_sound;         // The video's own sound, as MP4 data
    std::function<void()> on_restart; // The next sound doesn't follow on from the last
    std::function<void(Activity activity)> on_activity;
    std::function<void(const Playlist& playlist)> on_playlist; // After opening the page of a playlist or mix
    std::function<void(const std::string& reason)> on_failed;
};

// Plays YouTube videos inside a window, muted and in private mode, and gives a copy of the sound that
// the page loads. No account or saved cookies are used.
class Player {
public:
    // folder holds the browser's working files, and can be deleted once the player is gone.
    Player(HWND parent, const std::filesystem::path& folder, Events events);
    ~Player();

    void open(const std::string& page);
    void close_page();

    // How much sound has arrived without a gap. The player moves forward to load what comes next.
    void set_loaded(double seconds);
    void set_size(int width, int height);
    void focus(); // Moves the keyboard to the page

private:
    struct State;
    std::shared_ptr<State> state_; // Shared with callbacks that can arrive after the player is gone
};

} // namespace to_me_my_music::player
