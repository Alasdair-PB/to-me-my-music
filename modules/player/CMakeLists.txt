to_me_my_music_add_module(player
  SOURCES
    src/messages.cpp
    src/page_script.cpp
    src/player.cpp
    src/playlist_script.cpp
  DEPS platform
  LIBS webview2 crypt32 ole32)
