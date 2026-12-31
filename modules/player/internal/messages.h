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

struct VideoDetails {
    double duration = 0;
    std::wstring channel;
    std::wstring title;
};

// Reads "<seconds>:<channel><new line><title>".
std::optional<VideoDetails> read_details(std::wstring_view text);

// Reads "<how many are listed>:<ID>,<ID>...:<title>".
std::optional<Playlist> read_playlist(std::wstring_view text);

} // namespace to_me_my_music::player
