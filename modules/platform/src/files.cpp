#include "platform/files.h"

#include <windows.h>
#include <shlobj.h>

#include <algorithm>
#include <stdexcept>
#include <string_view>
#include <system_error>

namespace to_me_my_music::platform {
namespace {

bool is_name_taken(DWORD error)
{
    return error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS;
}

std::filesystem::path known_folder(const KNOWNFOLDERID& id)
{
    wchar_t* path = nullptr;
    const HRESULT result = SHGetKnownFolderPath(id, 0, nullptr, &path);
    const std::filesystem::path folder = SUCCEEDED(result) ? std::filesystem::path(path) : std::filesystem::current_path();
    CoTaskMemFree(path);
    return folder;
}

} // namespace

TemporaryFolder::TemporaryFolder()
{
    const std::filesystem::path parent = std::filesystem::temp_directory_path();
    const std::wstring name = L"to-me-my-music-" + std::to_wstring(GetCurrentProcessId()) + L"-";
    for (int number = 1; path_.empty(); ++number) {
        const std::filesystem::path candidate = parent / (name + std::to_wstring(number));
        if (std::filesystem::create_directory(candidate)) { // False if it already exists.
            path_ = candidate;
        }
    }
}

TemporaryFolder::~TemporaryFolder()
{
    std::error_code ignored;
    std::filesystem::remove_all(path_, ignored);
}

std::wstring as_file_name(std::wstring text)
{
    constexpr std::size_t longest = 120;
    constexpr std::wstring_view forbidden = L"<>:\"/\\|?*";
    for (wchar_t& character : text) {
        if (character < L' ' || forbidden.find(character) != std::wstring_view::npos) {
            character = L'_';
        }
    }
    text.resize(std::min(text.size(), longest));
    text.erase(text.find_last_not_of(L" .") + 1); // Windows doesn't allow these at the end.
    return text;
}

std::filesystem::path unused_folder(const std::filesystem::path& parent, const std::wstring& name)
{
    std::filesystem::path folder = parent / name;
    for (int number = 2; std::filesystem::exists(folder); ++number) {
        folder = parent / (name + L" (" + std::to_wstring(number) + L")");
    }
    return folder;
}

std::filesystem::path rename_file(const std::filesystem::path& file, const std::wstring& name)
{
    const std::wstring allowed = as_file_name(name);
    if (allowed.empty()) {
        throw std::runtime_error("Type a name for the file.");
    }
    const std::filesystem::path target = file.parent_path() / (allowed + file.extension().wstring());
    if (!MoveFileExW(file.c_str(), target.c_str(), 0)) {
        throw std::runtime_error(is_name_taken(GetLastError())
                                     ? "There is already a file with that name."
                                     : "Could not rename the file. Another program may be using it.");
    }
    return target;
}

std::filesystem::path music_folder()
{
    return known_folder(FOLDERID_Music);
}

std::filesystem::path settings_folder()
{
    const std::filesystem::path parent = known_folder(FOLDERID_LocalAppData);
    const std::filesystem::path folder = parent / L"To Me, My Music";
    // Keeps the list from when the program was called TubeConvert. Does nothing if the new folder exists.
    MoveFileExW((parent / L"TubeConvert").c_str(), folder.c_str(), 0);
    return folder;
}

std::filesystem::path move_into_folder(const std::filesystem::path& file, const std::filesystem::path& folder,
                                       const std::wstring& name)
{
    std::filesystem::create_directories(folder);
    const std::wstring extension = file.extension().wstring();
    std::filesystem::path target = folder / (name + extension);
    for (int number = 2; !MoveFileExW(file.c_str(), target.c_str(), MOVEFILE_COPY_ALLOWED); ++number) {
        if (!is_name_taken(GetLastError())) {
            throw std::runtime_error("Could not save the file in the chosen folder.");
        }
        target = folder / (name + L" (" + std::to_wstring(number) + L")" + extension);
    }
    return target;
}

} // namespace to_me_my_music::platform
