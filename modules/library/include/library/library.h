#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace to_me_my_music::library {

// The music files in a folder and the folders inside it, in order of name. Skips folders that can't be opened.
std::vector<std::filesystem::path> find_music(const std::filesystem::path& folder);

// Remembers downloads and other music between sessions. Failures throw std::runtime_error.
class Library {
public:
    // Reads the list kept in this file, if there is one.
    explicit Library(std::filesystem::path list_file);

    // Newest first. A file may have been moved or deleted since.
    const std::vector<std::filesystem::path>& songs() const { return songs_; }

    // Puts the songs at the start, in this order. Ones already in the list stay where they are.
    // Returns how many were new. The oldest songs are dropped from a very long list.
    std::size_t add(const std::vector<std::filesystem::path>& songs);

    // Takes songs off the list. The files stay where they are.
    void remove(const std::vector<std::filesystem::path>& songs);

    // Renames the file itself, keeping its folder and extension. Returns its new path.
    std::filesystem::path rename(const std::filesystem::path& song, const std::wstring& name);

private:
    void save() const;

    std::filesystem::path list_file_;
    std::vector<std::filesystem::path> songs_;
};

} // namespace to_me_my_music::library
