#pragma once

namespace to_me_my_music::player {

// Runs in each page, but only acts on a playlist's page. It scrolls until every video has loaded, then sends
// "playlist:<how many YouTube lists>:<ID>,<ID>...:<title>", or "failed:<reason>".
extern const wchar_t playlist_script[];

} // namespace to_me_my_music::player
