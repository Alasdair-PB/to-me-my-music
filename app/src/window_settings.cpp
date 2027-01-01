#include "window_settings.h"

#include "platform/files.h"

#include <filesystem>
#include <fstream>
#include <system_error>

namespace to_me_my_music::app {
namespace {

std::filesystem::path share_file()
{
    return platform::settings_folder() / L"music-share.txt";
}

std::filesystem::path blocking_file()
{
    return platform::settings_folder() / L"block-adverts.txt";
}

std::filesystem::path play_file()
{
    return platform::settings_folder() / L"play-order.txt";
}

std::filesystem::path discover_file()
{
    return platform::settings_folder() / L"discover-artists.txt";
}

bool load_switch(const std::filesystem::path& file)
{
    std::ifstream input(file);
    bool is_on = false;
    return input >> is_on && is_on;
}

void save_switch(const std::filesystem::path& file, bool is_on)
{
    std::error_code ignored;
    std::filesystem::create_directories(file.parent_path(), ignored);
    std::ofstream(file) << is_on;
}

} // namespace

std::optional<double> load_music_share()
{
    std::ifstream input(share_file());
    double share = 0;
    return input >> share ? std::optional(share) : std::nullopt;
}

// Not worth interrupting anyone if this fails: the width goes back to normal next time.
void save_music_share(double share)
{
    std::error_code ignored;
    std::filesystem::create_directories(share_file().parent_path(), ignored);
    std::ofstream(share_file()) << share;
}

bool load_advert_blocking()
{
    return load_switch(blocking_file());
}

void save_advert_blocking(bool is_on)
{
    save_switch(blocking_file(), is_on);
}

bool load_discovering()
{
    return load_switch(discover_file());
}

void save_discovering(bool is_on)
{
    save_switch(discover_file(), is_on);
}

PlaySettings load_play_settings()
{
    std::ifstream input(play_file());
    int loop = 0;
    bool is_shuffled = false;
    const bool is_valid = input >> loop >> is_shuffled && loop >= 0 && loop <= static_cast<int>(Loop::all);
    return is_valid ? PlaySettings{static_cast<Loop>(loop), is_shuffled} : PlaySettings{};
}

void save_play_settings(const PlaySettings& settings)
{
    std::error_code ignored;
    std::filesystem::create_directories(play_file().parent_path(), ignored);
    std::ofstream(play_file()) << static_cast<int>(settings.loop) << ' ' << settings.is_shuffled;
}

} // namespace to_me_my_music::app
