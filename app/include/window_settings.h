#pragma once

#include <optional>

namespace to_me_my_music::app {

// The share of the window's width used by the music list, kept between sessions. Empty if none was saved.
std::optional<double> load_music_share();
void save_music_share(double share);

} // namespace to_me_my_music::app
