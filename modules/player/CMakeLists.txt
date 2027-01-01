to_me_my_music_add_module(player
  SOURCES
    src/advert_script.cpp
    src/messages.cpp
    src/mix_script.cpp
    src/page_script.cpp
    src/player.cpp
    src/playlist_script.cpp
  DEPS platform
  LIBS webview2 crypt32 ole32)
