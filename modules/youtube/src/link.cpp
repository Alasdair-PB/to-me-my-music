#include "youtube/link.h"

#include <algorithm>
#include <iterator>

namespace to_me_my_music::youtube {
namespace {

constexpr std::string_view full_hosts[] = {"youtube.com", "www.youtube.com", "m.youtube.com", "music.youtube.com"};
constexpr std::string_view short_host = "youtu.be";
constexpr std::string_view video_folders[] = {"/shorts/", "/live/", "/embed/"};

void remove_prefix(std::string_view& text, std::string_view prefix)
{
    if (text.starts_with(prefix)) {
        text.remove_prefix(prefix.size());
    }
}

bool is_id_character(char character)
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z')
        || (character >= '0' && character <= '9') || character == '-' || character == '_';
}

std::optional<std::string> read_id(std::string_view text)
{
    constexpr std::size_t id_length = 11;
    const auto end = std::find_if_not(text.begin(), text.end(), is_id_character);
    const auto length = static_cast<std::size_t>(end - text.begin());
    return length == id_length ? std::optional(std::string(text.substr(0, length))) : std::nullopt;
}

// The value of one setting in ?v=...&t=..., where name is such as "v=". Empty if it isn't there.
std::string_view query_value(std::string_view query, std::string_view name)
{
    while (!query.empty()) {
        query.remove_prefix(1); // The ? or &
        const std::string_view setting = query.substr(0, query.find('&'));
        if (setting.starts_with(name)) {
            return setting.substr(name.size());
        }
        query.remove_prefix(setting.size());
    }
    return {};
}

std::string_view query_of(std::string_view path)
{
    return path.substr(std::min(path.find('?'), path.size()));
}

struct Address {
    std::string_view host;
    std::string_view path; // With the query
};

Address split(std::string_view link)
{
    remove_prefix(link, "https://");
    remove_prefix(link, "http://");
    link = link.substr(0, link.find('#'));
    const std::size_t host_end = std::min(link.find('/'), link.size());
    return {link.substr(0, host_end), link.substr(host_end)};
}

bool is_full_host(std::string_view host)
{
    return std::find(std::begin(full_hosts), std::end(full_hosts), host) != std::end(full_hosts);
}

std::optional<std::string> id_from_full_link(std::string_view path)
{
    for (const std::string_view folder : video_folders) {
        if (path.starts_with(folder)) {
            return read_id(path.substr(folder.size()));
        }
    }
    return path.starts_with("/watch?") ? read_id(query_value(query_of(path), "v=")) : std::nullopt;
}

} // namespace

std::optional<std::string> video_id(std::string_view link)
{
    const auto [host, path] = split(link);
    if (host == short_host && !path.empty()) {
        return read_id(path.substr(1));
    }
    return is_full_host(host) ? id_from_full_link(path) : std::nullopt;
}

std::string watch_page(const std::string& video_id)
{
    return "https://www.youtube.com/watch?v=" + video_id;
}

std::string advert_free_page(const std::string& video_id)
{
    return watch_page(video_id) + "#to_me_my_music_no_adverts"; // This part of an address isn't sent to YouTube.
}

std::optional<std::string> playlist_id(std::string_view link)
{
    const auto [host, path] = split(link);
    const std::string_view id = query_value(query_of(path), "list=");
    const bool is_valid = !id.empty() && std::all_of(id.begin(), id.end(), is_id_character);
    return is_valid && (host == short_host || is_full_host(host)) ? std::optional(std::string(id)) : std::nullopt;
}

PlaylistType playlist_type(std::string_view playlist_id)
{
    constexpr std::string_view personal_lists[] = {"WL", "LL", "LM"}; // Watch Later, and liked videos and music
    if (std::find(std::begin(personal_lists), std::end(personal_lists), playlist_id) != std::end(personal_lists)) {
        return PlaylistType::personal;
    }
    // YouTube Music's own playlists start the same way as mixes, but do have an end.
    const bool is_mix = playlist_id.starts_with("RD") && !playlist_id.starts_with("RDCLAK");
    return is_mix ? PlaylistType::mix : PlaylistType::normal;
}

std::string playlist_page(const std::string& playlist_id)
{
    return "https://www.youtube.com/playlist?list=" + playlist_id;
}

std::string mix_page(const std::string& video_id, int count, bool is_varied)
{
    // YouTube ignores the last settings, which are for the player's scripts.
    return watch_page(video_id) + "&list=RD" + video_id + "&to_me_my_music_mix=" + std::to_string(count)
         + (is_varied ? "&to_me_my_music_varied=1" : "");
}

} // namespace to_me_my_music::youtube
