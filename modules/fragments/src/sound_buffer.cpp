#include "fragments/sound_buffer.h"

#include "boxes.h"

#include <algorithm>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace to_me_my_music::fragments {
namespace {

void append(Bytes& bytes, Data data)
{
    bytes.insert(bytes.end(), data.begin(), data.end());
}

// Rented films and similar are encrypted, and are left alone.
bool is_protected(Data movie)
{
    constexpr std::string_view mark = "enca"; // The type that encrypted sound is given
    return std::search(movie.begin(), movie.end(), mark.begin(), mark.end()) != movie.end();
}

void write_bytes(std::ofstream& output, const Bytes& bytes)
{
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

} // namespace

void SoundBuffer::add(Data data)
{
    append(pending_, data);
    Data rest = pending_;
    while (const std::optional<Box> box = first_box(rest)) {
        read_box(box->type, box->whole, box->content);
        rest = rest.subspan(box->whole.size());
    }
    pending_.erase(pending_.begin(), pending_.end() - static_cast<std::ptrdiff_t>(rest.size()));
}

void SoundBuffer::restart()
{
    pending_.clear();
    piece_index_.clear();
}

void SoundBuffer::read_box(std::uint32_t type, Data box, Data content)
{
    if (type == box_type("ftyp")) {
        file_type_.assign(box.begin(), box.end());
    } else if (type == box_type("moov")) {
        use_track(box, content);
    } else if (type == box_type("moof")) {
        piece_index_.assign(box.begin(), box.end());
    } else if (type == box_type("mdat")) {
        add_piece(box);
    }
}

void SoundBuffer::use_track(Data description, Data content)
{
    if (is_protected(content)) {
        throw std::runtime_error("This video is copy-protected, so it can't be converted.");
    }
    Bytes header = file_type_;
    append(header, description);
    const auto known = std::find_if(tracks_.begin(), tracks_.end(),
                                    [&header](const Track& track) { return track.header == header; });
    current_ = static_cast<std::size_t>(known - tracks_.begin());
    if (known == tracks_.end()) {
        const TrackTimes times = read_track_times(content);
        tracks_.push_back({std::move(header), times.units_per_second, times.default_duration, {}});
    }
}

void SoundBuffer::add_piece(Data sound)
{
    if (piece_index_.empty() || current_ >= tracks_.size()) {
        return;
    }
    Track& track = tracks_[current_];
    const std::optional<Box> index = first_box(piece_index_);
    const PieceTimes times = read_piece_times(index->content, track.default_duration);
    const double units = track.units_per_second;
    Piece piece{static_cast<double>(times.duration) / units, piece_index_};
    append(piece.data, sound);
    track.pieces.insert_or_assign(static_cast<double>(times.start) / units, std::move(piece));
    piece_index_.clear();
}

double SoundBuffer::loaded(const Track& track)
{
    constexpr double tolerance = 0.05; // Times are rounded.
    double end = 0;
    for (const auto& [start, piece] : track.pieces) {
        if (start > end + tolerance) {
            break;
        }
        end = std::max(end, start + piece.duration);
    }
    return end;
}

const SoundBuffer::Track* SoundBuffer::best_track() const
{
    const auto best = std::max_element(tracks_.begin(), tracks_.end(), [](const Track& first, const Track& second) {
        return loaded(first) < loaded(second);
    });
    return best == tracks_.end() ? nullptr : &*best;
}

double SoundBuffer::loaded() const
{
    const Track* const track = best_track();
    return track ? loaded(*track) : 0;
}

void SoundBuffer::write(const std::filesystem::path& file) const
{
    const Track* const track = best_track();
    if (!track) {
        throw std::runtime_error("No sound was loaded.");
    }
    std::ofstream output(file, std::ios::binary);
    write_bytes(output, track->header);
    for (const auto& [start, piece] : track->pieces) {
        write_bytes(output, piece.data);
    }
    output.close();
    if (!output) {
        throw std::runtime_error("Could not store the sound.");
    }
}

} // namespace to_me_my_music::fragments
