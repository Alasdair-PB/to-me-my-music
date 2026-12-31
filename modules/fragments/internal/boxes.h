#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

// MP4 files are made of boxes, each with a size, a four-letter type and its content, which can be more boxes.
namespace to_me_my_music::fragments {

using Data = std::span<const std::uint8_t>;

constexpr std::uint32_t box_type(const char (&name)[5])
{
    std::uint32_t type = 0;
    for (int index = 0; index < 4; ++index) {
        type = type << 8 | static_cast<std::uint8_t>(name[index]);
    }
    return type;
}

struct Box {
    std::uint32_t type = 0;
    Data whole;
    Data content;
};

// Throws if there is not enough data.
std::uint32_t read_32(Data data, std::size_t offset);
std::uint64_t read_64(Data data, std::size_t offset);

// Empty if data doesn't hold all of the box yet.
std::optional<Box> first_box(Data data);

// The content of the first box of this type. Throws if there is none.
Data find_box(Data data, std::uint32_t type);

struct TrackTimes {
    std::uint32_t units_per_second = 0;
    std::uint32_t default_duration = 0;
};

TrackTimes read_track_times(Data movie);

struct PieceTimes {
    std::uint64_t start = 0;
    std::uint64_t duration = 0;
};

PieceTimes read_piece_times(Data piece_index, std::uint32_t default_duration);

} // namespace to_me_my_music::fragments
