#include "song_queue.h"

#include "youtube/names.h"

#include <algorithm>
#include <format>

namespace to_me_my_music::app {
namespace {

std::wstring describe(const SkippedSong& song)
{
    const std::wstring title = song.title.empty() ? L"" : L" (" + song.title + L")";
    return std::format(L"Song {}{}: {}\n", song.number, title, song.reason);
}

} // namespace

bool is_finished(const SongQueue& queue)
{
    return queue.position >= queue.videos.size();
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
    queue.skipped.push_back({queue.position, title, reason});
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
    const std::wstring place = std::format(L"Song {} of {}", queue.position + 1, queue.videos.size());
    return title.empty() ? place : place + L": " + title;
}

std::wstring name_start(const SongQueue& queue)
{
    if (!queue.is_playlist) {
        return L"";
    }
    const std::size_t width = std::max<std::size_t>(2, std::to_wstring(queue.videos.size()).size());
    return std::format(L"{:0{}} - ", queue.position + 1, width);
}

tags::Details details_for(const SongQueue& queue, const std::wstring& title, const std::wstring& channel)
{
    tags::Details details{{tags::Field::title, title}, {tags::Field::artist, youtube::artist_name(channel)}};
    if (queue.is_playlist) {
        details[tags::Field::album] = youtube::album_name(queue.playlist);
        details[tags::Field::track] = std::to_wstring(queue.position + 1);
    }
    return details;
}

std::wstring summary(const SongQueue& queue)
{
    std::wstring text = std::format(L"Saved {} of {} songs in {}.", queue.saved, queue.videos.size(), queue.folder.wstring());
    if (queue.listed > static_cast<int>(queue.videos.size())) {
        text += std::format(L" YouTube lists {}, but the others weren't shown.", queue.listed);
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
