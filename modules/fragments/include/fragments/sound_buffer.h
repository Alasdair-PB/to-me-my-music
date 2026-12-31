#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <span>
#include <vector>

namespace to_me_my_music::fragments {

using Bytes = std::vector<std::uint8_t>;

// Collects the pieces of MP4 sound that a web player loads, in any order, and joins them into one file.
// Failures throw std::runtime_error.
class SoundBuffer {
public:
    // The next data the player loaded. A piece can be split across calls.
    void add(std::span<const std::uint8_t> data);

    // Forgets an unfinished piece, because the player has moved to another place.
    void restart();

    // How many seconds there are from the start without a gap.
    double loaded() const;

    void write(const std::filesystem::path& file) const;

private:
    struct Piece {
        double duration = 0;
        Bytes data;
    };

    // Sound in one format. The player can change format if the connection changes.
    struct Track {
        Bytes header;
        std::uint32_t units_per_second = 0;
        std::uint32_t default_duration = 0;
        std::map<double, Piece> pieces; // By start time, in seconds
    };

    void read_box(std::uint32_t type, std::span<const std::uint8_t> box, std::span<const std::uint8_t> content);
    void use_track(std::span<const std::uint8_t> description, std::span<const std::uint8_t> content);
    void add_piece(std::span<const std::uint8_t> sound);
    static double loaded(const Track& track);
    const Track* best_track() const;

    Bytes pending_;     // Data that isn't a whole box yet
    Bytes file_type_;   // The box that starts a file
    Bytes piece_index_; // The box that describes the sound that follows it
    std::vector<Track> tracks_;
    std::size_t current_ = 0;
};

} // namespace to_me_my_music::fragments
