#pragma once

#include <filesystem>
#include <map>
#include <string>

namespace to_me_my_music::tags {

enum class Field { title, artist, album, album_artist, track, year, genre };

// What is stored inside a music file. Fields that it doesn't have are left out or empty.
// Several artists or genres are separated by semicolons.
using Details = std::map<Field, std::wstring>;

std::wstring value_of(const Details& details, Field field);

// Both must be called on a thread that has set up COM.

// Empty if the file can't be read.
Details read(const std::filesystem::path& file);

// Changes only the fields given. Empty ones are removed from the file. Failures throw std::runtime_error.
void write(const std::filesystem::path& file, const Details& changes);

} // namespace to_me_my_music::tags
