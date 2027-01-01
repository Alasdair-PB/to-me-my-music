#pragma once

namespace to_me_my_music::player {

// Runs in each page before the page's own scripts. It copies the sound that the page gives to the
// browser's player. It sends "video:" and what read_video reads, then "sound:<base64>" and
// "restart", and also "advert", "skippable-advert", "loading" and "failed:<reason>". It is sent "loaded:<seconds>".
// It does nothing in a page that is only opened to read a mix.
extern const wchar_t page_script[];

} // namespace to_me_my_music::player
