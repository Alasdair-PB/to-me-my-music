#pragma once

#include "tags/tags.h"

#include <windows.h>

#include <optional>
#include <string>
#include <vector>

namespace to_me_my_music::app {

struct DetailsEdit {
    tags::Details changes;                // Only the fields that were changed, the same for every song
    std::vector<std::wstring> titles;     // One for each song, if the text they share was changed
    std::vector<std::wstring> file_names; // One for each song, if they were changed
    bool number_in_order = false;         // Gives the songs track numbers 1, 2, 3...
};

// Asks for new details for one or more songs, given their file names in the same order. Empty if it was cancelled.
// For several songs, only the text that all the file names or titles start or end with can be changed.
std::optional<DetailsEdit> ask_for_details(HWND owner, HFONT font, const std::vector<tags::Details>& songs,
                                           const std::vector<std::wstring>& file_names);

} // namespace to_me_my_music::app
