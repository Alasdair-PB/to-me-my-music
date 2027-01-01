#pragma once

#include <filesystem>
#include <string>

namespace to_me_my_music::platform {

// A new, empty folder that is deleted with everything in it when this goes out of scope.
class TemporaryFolder {
public:
    TemporaryFolder();
    ~TemporaryFolder();
    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;

    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

// Changes text so that Windows allows it as a file name. May be empty.
std::wstring as_file_name(std::wstring text);

// A folder in parent that doesn't exist yet. If the name is taken, a number is added. It isn't created.
std::filesystem::path unused_folder(const std::filesystem::path& parent, const std::wstring& name);

// Gives a file a new name in the same folder, keeping its extension. Nothing is replaced. Returns its new path.
std::filesystem::path rename_file(const std::filesystem::path& file, const std::wstring& name);

std::filesystem::path music_folder();
std::filesystem::path settings_folder(); // Where this program can keep things between sessions

// Moves a finished file into folder. If the name is taken, a number is added; nothing is replaced.
std::filesystem::path move_into_folder(const std::filesystem::path& file, const std::filesystem::path& folder,
                                       const std::wstring& name);

} // namespace to_me_my_music::platform
