#include "boxes.h"

#include <stdexcept>

namespace to_me_my_music::fragments {
namespace {

[[noreturn]] void fail()
{
    throw std::runtime_error("The sound from YouTube is in a form To Me, My Music doesn't understand.");
}

// Many boxes start with a version, in one byte, and flags, in three.
std::uint8_t version_of(Data content)
{
    return static_cast<std::uint8_t>(read_32(content, 0) >> 24);
}

std::uint32_t flags_of(Data content)
{
    return read_32(content, 0) & 0xFFFFFF;
}

// The sample duration in a "tfhd" box, if it has one.
std::uint32_t piece_default_duration(Data header, std::uint32_t fallback)
{
    constexpr std::uint32_t has_offset = 0x1;
    constexpr std::uint32_t has_description = 0x2;
    constexpr std::uint32_t has_duration = 0x8;
    const std::uint32_t flags = flags_of(header);
    const std::size_t position = 8 + (flags & has_offset ? 8 : 0) + (flags & has_description ? 4 : 0);
    return flags & has_duration ? read_32(header, position) : fallback;
}

// The total duration of the samples in a "trun" box.
std::uint64_t run_duration(Data run, std::uint32_t default_duration)
{
    constexpr std::uint32_t has_offset = 0x1;
    constexpr std::uint32_t has_first_flags = 0x4;
    constexpr std::uint32_t has_duration = 0x100;
    const std::uint32_t flags = flags_of(run);
    const std::uint32_t count = read_32(run, 4);
    if (!(flags & has_duration)) {
        return std::uint64_t{count} * default_duration;
    }
    std::size_t sample_size = 0;
    for (const std::uint32_t field : {0x100u, 0x200u, 0x400u, 0x800u}) {
        sample_size += flags & field ? 4 : 0;
    }
    std::size_t position = 8 + (flags & has_offset ? 4 : 0) + (flags & has_first_flags ? 4 : 0);
    std::uint64_t total = 0;
    for (std::uint32_t index = 0; index < count; ++index, position += sample_size) {
        total += read_32(run, position);
    }
    return total;
}

} // namespace

std::uint32_t read_32(Data data, std::size_t offset)
{
    if (offset + 4 > data.size()) {
        fail();
    }
    return std::uint32_t{data[offset]} << 24 | std::uint32_t{data[offset + 1]} << 16
        | std::uint32_t{data[offset + 2]} << 8 | data[offset + 3];
}

std::uint64_t read_64(Data data, std::size_t offset)
{
    return std::uint64_t{read_32(data, offset)} << 32 | read_32(data, offset + 4);
}

std::optional<Box> first_box(Data data)
{
    constexpr std::uint32_t long_size = 1;
    if (data.size() < 8) {
        return std::nullopt;
    }
    const bool is_long = read_32(data, 0) == long_size;
    const std::size_t header = is_long ? 16 : 8;
    if (data.size() < header) {
        return std::nullopt;
    }
    const std::uint64_t size = is_long ? read_64(data, 8) : read_32(data, 0);
    if (size < header) {
        fail();
    }
    if (data.size() < size) {
        return std::nullopt;
    }
    const Data whole = data.first(static_cast<std::size_t>(size));
    return Box{read_32(data, 4), whole, whole.subspan(header)};
}

Data find_box(Data data, std::uint32_t type)
{
    while (const std::optional<Box> box = first_box(data)) {
        if (box->type == type) {
            return box->content;
        }
        data = data.subspan(box->whole.size());
    }
    fail();
}

TrackTimes read_track_times(Data movie)
{
    const Data media = find_box(find_box(movie, box_type("trak")), box_type("mdia"));
    const Data media_header = find_box(media, box_type("mdhd"));
    const Data defaults = find_box(find_box(movie, box_type("mvex")), box_type("trex"));
    const TrackTimes times{read_32(media_header, version_of(media_header) == 1 ? 20 : 12), read_32(defaults, 12)};
    if (times.units_per_second == 0) {
        fail();
    }
    return times;
}

PieceTimes read_piece_times(Data piece_index, std::uint32_t default_duration)
{
    const Data track = find_box(piece_index, box_type("traf"));
    const Data start = find_box(track, box_type("tfdt"));
    const std::uint32_t sample_duration =
        piece_default_duration(find_box(track, box_type("tfhd")), default_duration);

    PieceTimes times;
    times.start = version_of(start) == 1 ? read_64(start, 4) : read_32(start, 4);
    Data rest = track;
    while (const std::optional<Box> box = first_box(rest)) {
        if (box->type == box_type("trun")) {
            times.duration += run_duration(box->content, sample_duration);
        }
        rest = rest.subspan(box->whole.size());
    }
    return times;
}

} // namespace to_me_my_music::fragments
