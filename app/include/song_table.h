#pragma once

#include "tags/tags.h"

#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace to_me_my_music::app {

struct Song {
    std::filesystem::path file;
    std::size_t age = 0; // 0 is the newest download
    std::filesystem::file_time_type changed;
    bool is_missing = false;
    bool is_loaded = false; // Whether details has been read
    tags::Details details;

    bool operator==(const Song&) const = default;
};

enum class Column { file, title, artist, album, track };
constexpr std::array all_columns{Column::file, Column::title, Column::artist, Column::album, Column::track};

std::wstring cell_text(const Song& song, Column column);

struct Order {
    Column column;
    bool is_descending = false;
};

// The songs in the music list. The list shows them in this order inside each folder.
class SongTable {
public:
    const std::vector<Song>& songs() const { return songs_; }
    const std::optional<Order>& order() const { return order_; } // Empty for track order, then newest first

    // Takes the files newest first. Keeps details that are still right. Returns whether anything changed.
    bool set_files(const std::vector<std::filesystem::path>& files);

    // Reads the next song's details and returns its row, or nothing once all have been read.
    std::optional<std::size_t> load_next();

    // The first use sorts upwards, the second downwards, and the third goes back to track order.
    void sort_by(Column column);
    bool sort(); // Returns whether the order changed

private:
    std::vector<Song> songs_;
    std::optional<Order> order_;
};

} // namespace to_me_my_music::app
