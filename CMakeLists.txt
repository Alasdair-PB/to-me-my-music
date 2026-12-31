cmake_minimum_required(VERSION 3.28)
project(ToMeMyMusic VERSION 0.1.0 LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "To Me, My Music uses Windows' own media and web components, so it only builds on Windows.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

include(cmake/WebView2.cmake)
include(cmake/Modules.cmake)

foreach(module IN LISTS TO_ME_MY_MUSIC_MODULES)
  add_subdirectory(modules/${module})
endforeach()
add_subdirectory(app)
