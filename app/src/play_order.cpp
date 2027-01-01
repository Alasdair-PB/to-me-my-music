#include "play_order.h"

#include <algorithm>
#include <iterator>

namespace to_me_my_music::app {

void PlayOrder::start(const std::filesystem::path& song)
{
    played_ = {song};
    history_ = {song};
}

// The songs in the same folder if that is looping, or otherwise all of them
std::vector<std::filesystem::path> PlayOrder::choices(const std::filesystem::path& current,
                                                      const std::vector<std::filesystem::path>& songs) const
{
    std::vector<std::filesystem::path> result;
    std::copy_if(songs.begin(), songs.end(), std::back_inserter(result), [&](const std::filesystem::path& song) {
        return loop != Loop::folder || song.parent_path() == current.parent_path();
    });
    return result;
}

std::optional<std::filesystem::path> PlayOrder::next(const std::filesystem::path& current,
                                                     const std::vector<std::filesystem::path>& songs)
{
    if (loop == Loop::song) {
        return current;
    }
    return is_shuffled || repeats_list() ? skip(current, songs) : std::nullopt;
}

std::optional<std::filesystem::path> PlayOrder::skip(const std::filesystem::path& current,
                                                     const std::vector<std::filesystem::path>& songs)
{
    const std::vector<std::filesystem::path> list = choices(current, songs);
    if (list.empty()) {
        return std::nullopt;
    }
    if (is_shuffled) {
        return pick(current, list);
    }
    const auto place = std::find(list.begin(), list.end(), current);
    if (place == list.end()) {
        return list.front();
    }
    if (std::next(place) != list.end()) {
        return *std::next(place);
    }
    return repeats_list() ? std::optional(list.front()) : std::nullopt;
}

std::optional<std::filesystem::path> PlayOrder::back(const std::filesystem::path& current,
                                                     const std::vector<std::filesystem::path>& songs)
{
    const std::vector<std::filesystem::path> list = choices(current, songs);
    if (is_shuffled) {
        while (!history_.empty()) {
            const std::filesystem::path song = history_.back();
            if (song != current && std::find(list.begin(), list.end(), song) != list.end()) {
                return song; // It stays in the history, as the current song.
            }
            history_.pop_back();
        }
        history_ = {current};
        return std::nullopt;
    }
    const auto place = std::find(list.begin(), list.end(), current);
    if (place != list.begin() && place != list.end()) {
        return *std::prev(place);
    }
    return repeats_list() && !list.empty() ? std::optional(list.back()) : std::nullopt;
}

// A song that hasn't played yet. Once all have, a loop starts again.
std::optional<std::filesystem::path> PlayOrder::pick(const std::filesystem::path& current,
                                                     const std::vector<std::filesystem::path>& songs)
{
    played_.insert(current);
    const auto unplayed = [&] {
        std::vector<std::filesystem::path> left;
        std::copy_if(songs.begin(), songs.end(), std::back_inserter(left),
                     [this](const std::filesystem::path& song) { return !played_.contains(song); });
        return left;
    };
    std::vector<std::filesystem::path> left = unplayed();
    if (left.empty() && !repeats_list()) {
        return std::nullopt;
    }
    if (left.empty()) {
        played_ = {current}; // Not the same song twice in a row
        left = unplayed();
    }
    if (left.empty()) {
        return current; // It is the only one.
    }
    std::uniform_int_distribution<std::size_t> any(0, left.size() - 1);
    const std::filesystem::path song = left[any(random_)];
    played_.insert(song);
    history_.push_back(song);
    return song;
}

} // namespace to_me_my_music::app
