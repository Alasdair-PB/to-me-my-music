#pragma once

#include "play_order.h"

#include <optional>

namespace to_me_my_music::app {

// The share of the window's width used by the music list, kept between sessions. Empty if none was saved.
std::optional<double> load_music_share();
void save_music_share(double share);

// Whether to block adverts, kept between sessions. It is off to begin with.
bool load_advert_blocking();
void save_advert_blocking(bool is_on);

// Whether to leave out artists that the user already has when finding similar music. The same.
bool load_discovering();
void save_discovering(bool is_on);

// How the music list plays, kept between sessions
struct PlaySettings {
    Loop loop = Loop::off;
    bool is_shuffled = false;
};
PlaySettings load_play_settings();
void save_play_settings(const PlaySettings& settings);

} // namespace to_me_my_music::app
