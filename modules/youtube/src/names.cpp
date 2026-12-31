#include "youtube/names.h"

#include <string_view>

namespace to_me_my_music::youtube {

std::wstring artist_name(const std::wstring& channel)
{
    constexpr std::wstring_view ending = L" - Topic";
    return channel.ends_with(ending) ? channel.substr(0, channel.size() - ending.size()) : channel;
}

std::wstring album_name(const std::wstring& playlist)
{
    constexpr std::wstring_view start = L"Album - ";
    return playlist.starts_with(start) ? playlist.substr(start.size()) : playlist;
}

} // namespace to_me_my_music::youtube
