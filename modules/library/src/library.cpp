#include "library/library.h"

#include "platform/files.h"
#include "platform/text_encoding.h"

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace to_me_my_music::library {
namespace {

constexpr std::size_t most_songs = 5000;

// Types that Windows can play
bool is_music(const std::filesystem::path& file)
{
    constexpr std::wstring_view types[] = {L".mp3", L".m4a", L".wav", L".wma", L".flac"};
    std::wstring type = file.extension().wstring();
    std::transform(type.begin(), type.end(), type.begin(), [](wchar_t letter) { return std::towlower(letter); });
    return std::find(std::begin(types), std::end(types), type) != std::end(types);
}

// One path on each line, in UTF-8
std::vector<std::filesystem::path> read_list(const std::filesystem::path& file)
{
    std::vector<std::filesystem::path> songs;
    std::ifstream input(file, std::ios::binary);
    for (std::string line; std::getline(input, line);) {
        if (!line.empty()) {
            songs.emplace_back(platform::to_wide(line));
        }
    }
    return songs;
}

void write_list(const std::filesystem::path& file, const std::vector<std::filesystem::path>& songs)
{
    std::ofstream output(file, std::ios::binary);
    for (const std::filesystem::path& song : songs) {
        output << platform::to_utf8(song.wstring()) << '\n';
    }
    output.close();
    if (!output) {
        throw std::runtime_error("Could not save the list of recent downloads.");
    }
}

} // namespace

std::vector<std::filesystem::path> find_music(const std::filesystem::path& folder)
{
    std::vector<std::filesystem::path> files;
    std::error_code error;
    std::filesystem::recursive_directory_iterator entry(
        folder, std::filesystem::directory_options::skip_permission_denied, error);
    for (; !error && entry != std::filesystem::recursive_directory_iterator(); entry.increment(error)) {
        std::error_code ignored;
        if (entry->is_regular_file(ignored) && is_music(entry->path())) {
            files.push_back(entry->path());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

Library::Library(std::filesystem::path list_file)
    : list_file_(std::move(list_file)), songs_(read_list(list_file_))
{
}

std::size_t Library::add(const std::vector<std::filesystem::path>& songs)
{
    const std::set<std::filesystem::path> known(songs_.begin(), songs_.end());
    std::vector<std::filesystem::path> added;
    std::copy_if(songs.begin(), songs.end(), std::back_inserter(added),
                 [&known](const std::filesystem::path& song) { return !known.contains(song); });
    songs_.insert(songs_.begin(), added.begin(), added.end());
    songs_.resize(std::min(songs_.size(), most_songs));
    save();
    return added.size();
}

void Library::remove(const std::vector<std::filesystem::path>& songs)
{
    const std::set<std::filesystem::path> unwanted(songs.begin(), songs.end());
    std::erase_if(songs_, [&unwanted](const std::filesystem::path& song) { return unwanted.contains(song); });
    save();
}

std::filesystem::path Library::rename(const std::filesystem::path& song, const std::wstring& name)
{
    const std::filesystem::path renamed = platform::rename_file(song, name);
    std::replace(songs_.begin(), songs_.end(), std::filesystem::path(song), renamed);
    save();
    return renamed;
}

// Written to a second file first, so that a failure can't lose the old list.
void Library::save() const
{
    std::error_code error;
    std::filesystem::create_directories(list_file_.parent_path(), error);
    std::filesystem::path unfinished = list_file_;
    unfinished += L".new";
    write_list(unfinished, songs_);
    std::filesystem::rename(unfinished, list_file_, error);
    if (error) {
        throw std::runtime_error("Could not save the list of recent downloads.");
    }
}

} // namespace to_me_my_music::library
