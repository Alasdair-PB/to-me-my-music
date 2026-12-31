#pragma once

#include <string>

namespace to_me_my_music::youtube {

// The likely artist, from the name of the channel. YouTube's own music channels are called "Artist - Topic".
std::wstring artist_name(const std::wstring& channel);

// The album, from the name of the playlist. YouTube Music's albums are called "Album - Name".
std::wstring album_name(const std::wstring& playlist);

} // namespace to_me_my_music::youtube
