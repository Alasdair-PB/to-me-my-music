#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace to_me_my_music::youtube {

// The 11 characters that identify a video, from any of YouTube's kinds of link. Empty if it isn't one.
std::optional<std::string> video_id(std::string_view link);

// The page where the video plays.
std::string watch_page(const std::string& video_id);

// What identifies the playlist in a link to one, or to a video in one. Empty if there is none.
std::optional<std::string> playlist_id(std::string_view link);

enum class PlaylistType {
    normal,
    mix,     // Made by YouTube as it plays, so it has no end
    personal // Such as Watch Later, which needs an account
};
PlaylistType playlist_type(std::string_view playlist_id);

// The page that lists the playlist's videos.
std::string playlist_page(const std::string& playlist_id);

} // namespace to_me_my_music::youtube
