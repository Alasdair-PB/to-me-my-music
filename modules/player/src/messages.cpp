#include "messages.h"

#include "platform/text_encoding.h"

#include <windows.h>
#include <wincrypt.h>

#include <algorithm>
#include <charconv>

namespace to_me_my_music::player {
namespace {

// Removes the text up to the separator, and the separator, and returns that text.
std::wstring_view take_field(std::wstring_view& text, wchar_t separator)
{
    const std::wstring_view field = text.substr(0, text.find(separator));
    text.remove_prefix(std::min(field.size() + 1, text.size()));
    return field;
}

template <typename Number>
std::optional<Number> read_number(std::wstring_view text)
{
    const std::string digits = platform::to_utf8(text);
    Number number{};
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), number);
    return error == std::errc() ? std::optional(number) : std::nullopt;
}

} // namespace

std::vector<std::uint8_t> decode_data(std::wstring_view text)
{
    const DWORD length = static_cast<DWORD>(text.size());
    DWORD size = 0;
    if (text.empty() || !CryptStringToBinaryW(text.data(), length, CRYPT_STRING_BASE64, nullptr, &size, nullptr, nullptr)) {
        return {};
    }
    std::vector<std::uint8_t> data(size);
    if (!CryptStringToBinaryW(text.data(), length, CRYPT_STRING_BASE64, data.data(), &size, nullptr, nullptr)) {
        return {};
    }
    data.resize(size);
    return data;
}

std::optional<VideoDetails> read_details(std::wstring_view text)
{
    VideoDetails details;
    const std::optional<double> duration = read_number<double>(take_field(text, L':'));
    details.duration = duration.value_or(0);
    details.channel = take_field(text, L'\n');
    details.title = text;
    return details.duration > 0 ? std::optional(details) : std::nullopt;
}

std::optional<Playlist> read_playlist(std::wstring_view text)
{
    Playlist playlist;
    playlist.listed = read_number<int>(take_field(text, L':')).value_or(0);
    std::wstring_view videos = take_field(text, L':');
    while (!videos.empty()) {
        playlist.videos.push_back(platform::to_utf8(take_field(videos, L',')));
    }
    playlist.title = text;
    return playlist.videos.empty() ? std::nullopt : std::optional(playlist);
}

} // namespace to_me_my_music::player
