#pragma once

#include "tags/tags.h"

#include <windows.h>

#include <optional>
#include <string>
#include <vector>

namespace to_me_my_music::app {

struct DetailsEdit {
    tags::Details changes;        // Only the fields that were changed
    std::optional<std::wstring> file_name; // If it was changed, which is only possible for one song
    bool number_in_order = false; // Gives the songs track numbers 1, 2, 3...
};

// Asks for new details for one or more songs. file_name is the first one's. Empty if it was cancelled.
// The file name and title can only be changed for one song at a time.
std::optional<DetailsEdit> ask_for_details(HWND owner, HFONT font, const std::vector<tags::Details>& songs,
                                           const std::wstring& file_name);

} // namespace to_me_my_music::app
