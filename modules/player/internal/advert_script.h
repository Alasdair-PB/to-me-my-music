#pragma once

namespace to_me_my_music::player {

// Runs in each page before the page's own scripts, but only acts on one from youtube::advert_free_page. It removes
// the list of adverts from what YouTube tells its player, and sends "failed:<reason>" if the video then doesn't play.
// YouTube changes how adverts work from time to time, so this is the part most likely to need updating.
extern const wchar_t advert_script[];

} // namespace to_me_my_music::player
