#pragma once

namespace to_me_my_music::player {

// Runs in each page, but only acts on one from youtube::mix_page. It reads the mix a part at a time until it has
// as many videos as the address asks for, then sends the same messages as the playlist script.
extern const wchar_t mix_script[];

} // namespace to_me_my_music::player
