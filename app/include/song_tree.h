#pragma once

#include "song_table.h"

#include <cstddef>
#include <filesystem>
#include <set>
#include <vector>

namespace to_me_my_music::app {

// One line of the music list: a folder, or a song inside the folder above it.
struct TreeRow {
    std::filesystem::path path;
    std::wstring name; // A folder's. The first ones have their whole path, and the ones inside have the rest.
    int depth = 0;
    bool is_folder = false;
    std::size_t song = 0;                     // Its place in the table, unless it is a folder
    std::vector<std::filesystem::path> files; // The song, or every song in the folder and the folders inside it
};

// Puts songs under their folders, in the table's order, followed by the folders inside. The folder with the newest song
// comes first. main_folder is shown whenever there is music anywhere inside it.
std::vector<TreeRow> build_tree(const std::vector<Song>& songs, const std::filesystem::path& main_folder);

// Leaves out what is inside the closed folders.
std::vector<TreeRow> visible_rows(const std::vector<TreeRow>& tree, const std::set<std::filesystem::path>& closed);

} // namespace to_me_my_music::app
