#include "song_tree.h"

#include <algorithm>
#include <map>
#include <optional>

namespace to_me_my_music::app {
namespace {

struct Folder {
    std::vector<std::size_t> songs;
    std::vector<std::filesystem::path> folders;
    std::size_t newest = 0; // The age of the newest song anywhere inside
};
using Folders = std::map<std::filesystem::path, Folder>;

bool is_inside(const std::filesystem::path& inner, const std::filesystem::path& outer)
{
    const auto [outer_end, inner_end] = std::mismatch(outer.begin(), outer.end(), inner.begin(), inner.end());
    return outer_end == outer.end() && inner_end != inner.end();
}

// The closest folder around this one that is also shown
std::optional<std::filesystem::path> parent_of(const std::filesystem::path& folder, const Folders& folders)
{
    for (std::filesystem::path outer = folder.parent_path(), inner = folder; outer != inner;
         inner = outer, outer = outer.parent_path()) {
        if (folders.contains(outer)) {
            return outer;
        }
    }
    return std::nullopt;
}

// A folder that only holds other folders is shown if it brings several together, unless it is a whole drive.
void add_shared_parents(Folders& folders, const std::filesystem::path& main_folder)
{
    std::map<std::filesystem::path, std::set<std::filesystem::path>> branches;
    for (const auto& [folder, contents] : folders) {
        std::filesystem::path inner = folder;
        for (std::filesystem::path outer = inner.parent_path(); outer != inner && outer != outer.root_path();
             inner = outer, outer = outer.parent_path()) {
            branches[outer].insert(inner);
        }
    }
    for (const auto& [folder, inside] : branches) {
        if (folder == main_folder || (inside.size() > 1 && !is_inside(main_folder, folder))) {
            folders[folder];
        }
    }
}

void add_rows(const std::filesystem::path& path, const std::wstring& name, int depth, Folders& folders,
              const std::vector<Song>& songs, std::vector<TreeRow>& rows)
{
    Folder& folder = folders.at(path);
    const std::size_t place = rows.size();
    rows.push_back({path, name, depth, true, 0, {}});
    for (const std::size_t song : folder.songs) {
        rows.push_back({songs[song].file, L"", depth + 1, false, song, {songs[song].file}});
    }
    std::sort(folder.folders.begin(), folder.folders.end(), [&folders](const auto& first, const auto& second) {
        return folders.at(first).newest < folders.at(second).newest;
    });
    for (const std::filesystem::path& inner : folder.folders) {
        add_rows(inner, inner.lexically_relative(path).wstring(), depth + 1, folders, songs, rows);
    }
    std::vector<std::filesystem::path> files;
    for (std::size_t row = place + 1; row < rows.size(); ++row) {
        if (!rows[row].is_folder) {
            files.push_back(rows[row].path);
        }
    }
    rows[place].files = std::move(files);
}

} // namespace

std::vector<TreeRow> build_tree(const std::vector<Song>& songs, const std::filesystem::path& main_folder)
{
    Folders folders;
    for (std::size_t index = 0; index < songs.size(); ++index) {
        folders[songs[index].file.parent_path()].songs.push_back(index);
    }
    add_shared_parents(folders, main_folder);
    for (auto& [path, folder] : folders) {
        folder.newest = songs.size();
    }
    for (const Song& song : songs) {
        for (std::optional<std::filesystem::path> path = song.file.parent_path(); path; path = parent_of(*path, folders)) {
            Folder& folder = folders.at(*path);
            folder.newest = std::min(folder.newest, song.age);
        }
    }
    std::vector<std::filesystem::path> first_folders;
    for (const auto& [path, folder] : folders) {
        const std::optional<std::filesystem::path> parent = parent_of(path, folders);
        (parent ? folders.at(*parent).folders : first_folders).push_back(path);
    }
    std::sort(first_folders.begin(), first_folders.end(), [&folders](const auto& first, const auto& second) {
        return folders.at(first).newest < folders.at(second).newest;
    });
    std::vector<TreeRow> rows;
    for (const std::filesystem::path& path : first_folders) {
        add_rows(path, path.wstring(), 0, folders, songs, rows);
    }
    return rows;
}

std::vector<TreeRow> visible_rows(const std::vector<TreeRow>& tree, const std::set<std::filesystem::path>& closed)
{
    std::vector<TreeRow> rows;
    std::optional<int> closed_depth; // While passing over what is inside a closed folder
    for (const TreeRow& row : tree) {
        if (closed_depth && row.depth > *closed_depth) {
            continue;
        }
        closed_depth = row.is_folder && closed.contains(row.path) ? std::optional(row.depth) : std::nullopt;
        rows.push_back(row);
    }
    return rows;
}

} // namespace to_me_my_music::app
