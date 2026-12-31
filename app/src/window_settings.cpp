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

} // namespace to_me_my_music::app
