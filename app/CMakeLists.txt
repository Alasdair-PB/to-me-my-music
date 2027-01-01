add_executable(to_me_my_music WIN32
  src/controls.cpp
  src/conversion.cpp
  src/details_dialog.cpp
  src/downloads.cpp
  src/folder_dialog.cpp
  src/main.cpp
  src/main_window.cpp
  src/play_order.cpp
  src/progress_panel.cpp
  src/recent_panel.cpp
  src/song_queue.cpp
  src/song_table.cpp
  src/song_tree.cpp
  src/window_settings.cpp)
set_target_properties(to_me_my_music PROPERTIES OUTPUT_NAME "To Me, My Music")
target_include_directories(to_me_my_music PRIVATE include)
target_compile_options(to_me_my_music PRIVATE /W4 /permissive- /utf-8)
target_link_libraries(to_me_my_music PRIVATE
  to_me_my_music_fragments
  to_me_my_music_library
  to_me_my_music_media
  to_me_my_music_platform
  to_me_my_music_playback
  to_me_my_music_player
  to_me_my_music_tags
  to_me_my_music_youtube
  comctl32 uxtheme ole32 shell32 shlwapi)
