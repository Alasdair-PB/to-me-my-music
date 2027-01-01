#pragma once

#include "player/player.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Text sent by the page script.
namespace to_me_my_music::player {

// Data written as base64. Empty if it can't be read.
std::vector<std::uint8_t> decode_data(std::wstring_view text);

// Reads five lines: seconds, channel, title, keywords, and credits as names and notes in turn. Tabs separate items.
std::optional<Video> read_video(std::wstring_view text);

// Reads "<how many are listed>:<ID>,<ID>...:<title>".
std::optional<Playlist> read_playlist(std::wstring_view text);

} // namespace to_me_my_music::player
