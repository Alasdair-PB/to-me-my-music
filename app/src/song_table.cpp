#include "song_table.h"

#include <windows.h>
#include <shlwapi.h>

#include <algorithm>
#include <map>
#include <system_error>

namespace to_me_my_music::app {
namespace {

Song read_song(const std::filesystem::path& file, std::size_t age)
{
    std::error_code error;
    Song song;
    song.file = file;
    song.age = age;
    song.changed = std::filesystem::last_write_time(file, error);
    song.is_missing = static_cast<bool>(error);
    song.is_loaded = song.is_missing; // There is nothing to read.
    return song;
}

using SongsByFile = std::map<std::filesystem::path, const Song*>;

SongsByFile by_file(const std::vector<Song>& songs)
{
    SongsByFile result;
    for (const Song& song : songs) {
        result[song.file] = &song;
    }
    return result;
}

void keep_details(Song& song, const SongsByFile& old_songs)
{
    const auto found = old_songs.find(song.file);
    if (found != old_songs.end()) {
        const Song* const old = found->second;
        song.details = old->details; // Shown until any newer ones are read
        song.is_loaded = song.is_missing || (old->is_loaded && !old->is_missing && old->changed == song.changed);
    }
}

// Numbers are compared by value, and empty cells always come last.
bool comes_before(const Song& first, const Song& second, const Order& order)
{
    const std::wstring first_text = cell_text(first, order.column);
    const std::wstring second_text = cell_text(second, order.column);
    if (first_text.empty() != second_text.empty()) {
        return second_text.empty();
    }
    const int result = StrCmpLogicalW(first_text.c_str(), second_text.c_str());
    return order.is_descending ? result > 0 : result < 0;
}

} // namespace

std::wstring cell_text(const Song& song, Column column)
{
    switch (column) {
    case Column::title:
        return tags::value_of(song.details, tags::Field::title);
    case Column::artist:
        return tags::value_of(song.details, tags::Field::artist);
    case Column::album:
        return tags::value_of(song.details, tags::Field::album);
    case Column::track:
        return tags::value_of(song.details, tags::Field::track);
    default:
        return song.file.stem().wstring() + (song.is_missing ? L" (missing)" : L"");
    }
}

bool SongTable::set_files(const std::vector<std::filesystem::path>& files)
{
    const std::vector<Song> old_songs = std::move(songs_);
    const SongsByFile old_by_file = by_file(old_songs);
    songs_.clear();
    for (std::size_t age = 0; age < files.size(); ++age) {
        songs_.push_back(read_song(files[age], age));
        keep_details(songs_.back(), old_by_file);
    }
    sort();
    return songs_ != old_songs;
}

std::optional<std::size_t> SongTable::load_next()
{
    const auto next = std::find_if(songs_.begin(), songs_.end(), [](const Song& song) { return !song.is_loaded; });
    if (next == songs_.end()) {
        return std::nullopt;
    }
    next->details = tags::read(next->file);
    next->is_loaded = true;
    return static_cast<std::size_t>(next - songs_.begin());
}

void SongTable::sort_by(Column column)
{
    if (!order_ || order_->column != column) {
        order_ = Order{column, false};
    } else if (!order_->is_descending) {
        order_->is_descending = true;
    } else {
        order_.reset();
    }
    sort();
}

bool SongTable::sort()
{
    const std::vector<Song> old_songs = songs_;
    const Order order = order_.value_or(Order{Column::track, false});
    std::sort(songs_.begin(), songs_.end(), [](const Song& first, const Song& second) { return first.age < second.age; });
    std::stable_sort(songs_.begin(), songs_.end(), [&order](const Song& first, const Song& second) {
        return comes_before(first, second, order);
    });
    return songs_ != old_songs;
}

} // namespace to_me_my_music::app
