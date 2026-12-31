#include "conversion.h"

#include "media/mp3.h"
#include "platform/files.h"

#include <utility>

namespace to_me_my_music::app {
Conversion::Conversion(std::wstring title, double duration)
    : title_(std::move(title)), duration_(duration)
{
}

bool Conversion::is_complete() const
{
    constexpr double tolerance = 0.5; // The sound can end a little before the picture.
    return loaded() >= duration_ - tolerance;
}

std::filesystem::path Conversion::save(const std::filesystem::path& folder, const std::wstring& name_start) const
{
    const platform::TemporaryFolder work;
    const std::filesystem::path sound = work.path() / L"sound.m4a";
    const std::filesystem::path mp3 = work.path() / L"sound.mp3";
    sound_.write(sound);
    media::write_mp3(sound, mp3);
    const std::wstring name = platform::as_file_name(name_start + title_);
    return platform::move_into_folder(mp3, folder, name.empty() ? L"YouTube audio" : name);
}

} // namespace to_me_my_music::app
