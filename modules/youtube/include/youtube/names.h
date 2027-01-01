#pragma once

#include <string>
#include <utility>
#include <vector>

namespace to_me_my_music::youtube {

// What YouTube says about a video
struct About {
    std::wstring title;
    std::wstring channel;
    std::vector<std::wstring> keywords; // The uploader's tags
    // From the description: a song and its artist, or a person and who they are, such as "Norwegian singer"
    std::vector<std::pair<std::wstring, std::wstring>> credits;
    std::wstring album; // The playlist it is in, if it is known to be an album or similar
};

struct SongNames {
    std::wstring title; // With a capital for each main word, and without the artist, album or notes such as "(Official Video)"
    std::wstring artist;
};

// The likely names of the song and its artist. When unsure, more of the video's title is kept.
SongNames song_names(const About& video);

// Whether both the titles and the artists match, apart from capitals, spaces and punctuation.
bool is_same_song(const SongNames& first, const SongNames& second);

// Whether they have an artist in common, such as "Calvin Harris, Rihanna" and "Rihanna"
bool shares_artist(const std::wstring& first, const std::wstring& second);

// The album, from the name of the playlist. YouTube Music's albums are called "Album - Name".
std::wstring album_name(const std::wstring& playlist);

} // namespace to_me_my_music::youtube
