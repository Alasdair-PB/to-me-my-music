#pragma once

#include "tags/tags.h"

#include <filesystem>
#include <string>
#include <vector>

namespace to_me_my_music::app {

struct SkippedSong {
    std::size_t number = 0;
    std::wstring title; // Empty if it never opened
    std::wstring reason;
};

// The videos to convert, one after another.
struct SongQueue {
    std::vector<std::string> videos;
    std::filesystem::path folder;
    std::wstring playlist; // Its name
    bool is_playlist = false;
    int listed = 0; // How many YouTube says are in the playlist, or 0 if it doesn't

    std::size_t position = 0;
    std::size_t saved = 0;
    std::size_t without_details = 0; // Saved, but their details couldn't be added
    std::size_t failures_in_a_row = 0;
    std::vector<SkippedSong> skipped;
};

bool is_finished(const SongQueue& queue);
void mark_saved(SongQueue& queue);
void mark_skipped(SongQueue& queue, const std::wstring& title, const std::wstring& reason);

// Many failures together mean that something is wrong with more than those songs.
bool is_failing(const SongQueue& queue);

std::wstring heading(const SongQueue& queue, const std::wstring& title); // "Song 4 of 25: Title"
std::wstring name_start(const SongQueue& queue);                         // "04 - ", to keep files in order

// What to store in the current song's file
tags::Details details_for(const SongQueue& queue, const std::wstring& title, const std::wstring& channel);

std::wstring summary(const SongQueue& queue);
std::wstring skipped_report(const SongQueue& queue); // Empty if none were skipped

} // namespace to_me_my_music::app
