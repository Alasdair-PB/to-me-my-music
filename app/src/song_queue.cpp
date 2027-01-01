#include "song_queue.h"

#include "youtube/names.h"

#include <algorithm>
#include <format>

namespace to_me_my_music::app {
namespace {

std::wstring describe(const SkippedSong& song)
{
    const std::wstring title = song.title.empty() ? L"" : L" (" + song.title + L")";
    const std::wstring name = song.number > 0 ? std::format(L"Song {}{}", song.number, title)
                              : song.title.empty() ? L"A song" : song.title;
    return std::format(L"{}: {}\n", name, song.reason);
}

// The current song's place among those to save
std::size_t song_number(const SongQueue& queue)
{
    return (queue.wanted > 0 ? queue.saved : queue.position) + 1;
}

std::size_t song_count(const SongQueue& queue)
{
    return queue.wanted > 0 ? queue.wanted : queue.videos.size();
}

} // namespace

bool is_finished(const SongQueue& queue)
{
    return queue.position >= queue.videos.size() || (queue.wanted > 0 && queue.saved >= queue.wanted);
}

void mark_saved(SongQueue& queue)
{
    ++queue.position;
    ++queue.saved;
    queue.failures_in_a_row = 0;
}

void mark_skipped(SongQueue& queue, const std::wstring& title, const std::wstring& reason)
{
    ++queue.position;
    ++queue.failures_in_a_row;
    queue.skipped.push_back({queue.wanted > 0 ? 0 : queue.position, title, reason});
}

void mark_unsuitable(SongQueue& queue, const std::wstring& title, const std::wstring& reason)
{
    ++queue.position;
    queue.skipped.push_back({0, title, reason});
}

bool is_too_long(const SongQueue& queue, double duration)
{
    constexpr double longest = 20 * 60; // Seconds. Anything longer is probably a whole album or concert.
    const bool is_mix = queue.wanted > 0;
    return is_mix && queue.position > 0 && duration > longest; // The first is the song that was asked for.
}

bool is_failing(const SongQueue& queue)
{
    constexpr std::size_t most_failures = 5;
    return queue.failures_in_a_row >= most_failures;
}

std::wstring heading(const SongQueue& queue, const std::wstring& title)
{
    if (!queue.is_playlist) {
        return title;
    }
    const std::wstring place = std::format(L"Song {} of {}", song_number(queue), song_count(queue));
    return title.empty() ? place : place + L": " + title;
}

tags::Details details_for(const SongQueue& queue, const std::wstring& title, const std::wstring& artist)
{
    tags::Details details{{tags::Field::title, title}, {tags::Field::artist, artist}};
    if (queue.is_playlist) {
        details[tags::Field::album] = youtube::album_name(queue.playlist);
        details[tags::Field::track] = std::to_wstring(song_number(queue));
    }
    return details;
}

std::wstring summary(const SongQueue& queue)
{
    std::wstring text = std::format(L"Saved {} of {} songs in {}.", queue.saved, song_count(queue), queue.folder.wstring());
    if (queue.listed > static_cast<int>(queue.videos.size())) {
        text += std::format(L" YouTube lists {}, but the others weren't shown.", queue.listed);
    }
    if (queue.wanted > queue.saved && queue.position >= queue.videos.size()) {
        text += L" YouTube had no more songs like this one.";
    }
    if (queue.without_details > 0) {
        text += std::format(L" The artist and other details couldn't be added to {}.", queue.without_details);
    }
    return text;
}

std::wstring skipped_report(const SongQueue& queue)
{
    constexpr std::size_t most_lines = 20;
    std::wstring text;
    const std::size_t shown = std::min(queue.skipped.size(), most_lines);
    for (std::size_t index = 0; index < shown; ++index) {
        text += describe(queue.skipped[index]);
    }
    if (queue.skipped.size() > shown) {
        text += std::format(L"...and {} more.", queue.skipped.size() - shown);
    }
    return text;
}

} // namespace to_me_my_music::app
