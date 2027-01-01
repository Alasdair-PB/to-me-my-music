#pragma once

#include <filesystem>
#include <optional>
#include <random>
#include <set>
#include <vector>

namespace to_me_my_music::app {

enum class Loop { off, song, folder, all };

// Chooses what plays when a song ends, and when the user moves to another.
class PlayOrder {
public:
    Loop loop = Loop::off;
    bool is_shuffled = false;

    // The user chose this song, so a new shuffle starts from it.
    void start(const std::filesystem::path& song);

    // songs are all those that can be played, in the order shown. Nothing plays next if this is empty.
    std::optional<std::filesystem::path> next(const std::filesystem::path& current,
                                              const std::vector<std::filesystem::path>& songs);

    // For the next and back buttons, which move on even if the song is looping. Empty at either end of the list.
    std::optional<std::filesystem::path> skip(const std::filesystem::path& current,
                                              const std::vector<std::filesystem::path>& songs);
    std::optional<std::filesystem::path> back(const std::filesystem::path& current,
                                              const std::vector<std::filesystem::path>& songs);

private:
    std::vector<std::filesystem::path> choices(const std::filesystem::path& current,
                                               const std::vector<std::filesystem::path>& songs) const;
    bool repeats_list() const { return loop == Loop::folder || loop == Loop::all; }
    std::optional<std::filesystem::path> pick(const std::filesystem::path& current,
                                              const std::vector<std::filesystem::path>& songs);

    std::set<std::filesystem::path> played_;     // In this shuffle
    std::vector<std::filesystem::path> history_; // The same songs in order, ending with the current one
    std::mt19937 random_{std::random_device{}()};
};

} // namespace to_me_my_music::app
