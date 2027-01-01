#include "youtube/names.h"

#include <algorithm>
#include <cwctype>
#include <locale.h>
#include <iterator>
#include <optional>
#include <regex>
#include <string_view>

namespace to_me_my_music::youtube {
namespace {

using Names = std::vector<std::wstring>;

bool is_ascii_word(wchar_t letter)
{
    return letter < 0x80 && std::iswalnum(letter);
}

std::wstring lower(std::wstring_view text)
{
    std::wstring result(text);
    std::transform(result.begin(), result.end(), result.begin(), [](wchar_t letter) { return std::towlower(letter); });
    return result;
}

// Only the letters and numbers, so that "AddisonRae" matches "Addison Rae"
std::wstring simplified(std::wstring_view text)
{
    std::wstring result = lower(text);
    std::erase_if(result, [](wchar_t letter) {
        return letter < 0x80 ? !std::iswalnum(letter) : std::iswpunct(letter) || std::iswspace(letter);
    });
    return result;
}

std::wstring trimmed(std::wstring_view text)
{
    constexpr std::wstring_view unwanted = L" \t\u3000\u00a0-\u2013\u2014|\uff5c/\uff0f:~\uff5e\u301c";
    const std::size_t first = text.find_first_not_of(unwanted);
    return first == std::wstring_view::npos
             ? std::wstring()
             : std::wstring(text.substr(first, text.find_last_not_of(unwanted) - first + 1));
}

// The words written in plain letters and numbers, in lower case
Names words_in(std::wstring_view text)
{
    Names words;
    bool is_inside = false;
    for (const wchar_t letter : lower(text)) {
        if (is_ascii_word(letter)) {
            if (!is_inside) {
                words.emplace_back();
            }
            words.back() += letter;
        }
        is_inside = is_ascii_word(letter);
    }
    return words;
}

template <std::size_t Count>
bool has_word(const Names& words, const std::wstring_view (&wanted)[Count])
{
    return std::any_of(words.begin(), words.end(), [&wanted](const std::wstring& word) {
        return std::find(std::begin(wanted), std::end(wanted), word) != std::end(wanted);
    });
}

// These make it a different recording, so they are worth keeping.
constexpr std::wstring_view version_words[] = {L"remix", L"mix", L"live", L"cover", L"acoustic", L"instrumental",
    L"extended", L"reimagined", L"demo", L"karaoke", L"nightcore", L"slowed", L"sped", L"edit", L"piano", L"orchestral"};

// These describe the video rather than the song.
constexpr std::wstring_view video_words[] = {L"official", L"video", L"audio", L"lyric", L"lyrics", L"visualizer",
    L"visualiser", L"mv", L"amv", L"hd", L"hq", L"4k", L"8k", L"remaster", L"remastered", L"full", L"opening", L"ending",
    L"subtitles", L"subbed", L"feat", L"ft", L"featuring", L"ost", L"soundtrack", L"clip", L"videoclip", L"explicit",
    L"uncensored", L"1080p", L"720p", L"1440p", L"2160p", L"60fps", L"hdr", L"pv", L"oficial", L"officiel", L"trailer",
    L"teaser", L"prod"};

bool describes_video(std::wstring_view note)
{
    const Names words = words_in(note);
    const bool is_mad = simplified(note) == L"mad"; // A Japanese fan video, but also an ordinary word
    const bool is_mv = lower(note).find(L"m/v") != std::wstring::npos;
    return (has_word(words, video_words) || is_mad || is_mv) && !has_word(words, version_words);
}

// Removes notes such as (Official Video) and [4K].
std::wstring without_notes(std::wstring text)
{
    constexpr std::wstring_view pairs[] = {L"()", L"[]", L"\uff08\uff09", L"\u3010\u3011", L"\uff3b\uff3d"};
    for (const std::wstring_view pair : pairs) {
        std::size_t start = 0;
        while ((start = text.find(pair[0], start)) != std::wstring::npos) {
            const std::size_t end = text.find(pair[1], start);
            if (end == std::wstring::npos) {
                break;
            }
            if (describes_video(std::wstring_view(text).substr(start + 1, end - start - 1))) {
                text.replace(start, end - start + 1, L" ");
            } else {
                start = end;
            }
        }
    }
    return text;
}

// Removes "ft. Someone", and "Official Video" when it isn't in brackets.
std::wstring without_ending(std::wstring text)
{
    constexpr std::wstring_view guests[] = {L" ft. ", L" ft ", L" feat. ", L" feat ", L" featuring "};
    // The second group could be a whole name, so something has to come before it.
    static const std::wregex ending(
        LR"((?:^|[^a-z0-9])(?:(?:official )?(?:hd |hq |4k )?(?:music|lyrics?) video(?: clip)?)"
        LR"(|official (?:hd |hq |4k )?(?:video(?: ?clip)?|audio|visuali[sz]er|clip|mv|m/v|lyrics|(?:game )?soundtrack))"
        LR"(|(?:video ?clip|video|clip|audio) (?:oficial|officiel))"
        LR"(|(?:with |w/ ?)?lyrics|visuali[sz]er|audio only|original (?:game )?soundtrack)"
        LR"(|hd|hq|4k|8k|[0-9]{3,4}p(?: ?[0-9]{2}fps)?|[0-9]{2}fps)"
        LR"(|(?:(?:19|20)[0-9]{2} )?remaster(?:ed)?(?: version)?(?: (?:19|20)[0-9]{2})?)$)"
        LR"(|[^a-z0-9](?:mv|m/v|amv|pv|ost)$)");
    for (const std::wstring_view guest : guests) {
        text.resize(std::min(text.size(), lower(text).find(guest)));
    }
    text = trimmed(text);
    std::wstring plain = lower(text);
    for (std::wsmatch match; std::regex_search(plain, match, ending); plain = lower(text)) { // There can be several.
        text = trimmed(std::wstring_view(text).substr(0, static_cast<std::size_t>(match.position())));
        text.erase(text.find_last_not_of(L", ") + 1);
    }
    return text;
}

bool is_topic(const std::wstring& channel)
{
    return channel.ends_with(L" - Topic"); // YouTube's own channels, named after the artist
}

// The likely artist, from the name of the channel
std::wstring channel_artist(const std::wstring& channel)
{
    constexpr std::wstring_view endings[] = {L" - topic", L"vevo", L"official youtube channel", L"official channel", L"official"};
    std::wstring name = channel;
    for (const std::wstring_view ending : endings) {
        if (name.size() > ending.size() && lower(name).ends_with(ending)) {
            name = trimmed(std::wstring_view(name).substr(0, name.size() - ending.size()));
        }
    }
    return name;
}

struct Credits {
    Names people;
    std::vector<std::pair<std::wstring, std::wstring>> songs; // With their artists
};

Credits sort_credits(const About& video)
{
    constexpr std::wstring_view jobs[] = {L"singer", L"musician", L"band", L"composer", L"rapper", L"songwriter", L"dj",
        L"producer", L"group", L"duo", L"trio", L"guitarist", L"actor", L"actress", L"artist", L"born", L"none"};
    Credits credits;
    for (const auto& [name, note] : video.credits) {
        if (note.empty() || has_word(words_in(note), jobs)) {
            credits.people.push_back(name);
        } else {
            credits.songs.emplace_back(name, note);
        }
    }
    return credits;
}

// Channels often leave out the "The" that starts a band's name.
std::wstring simplified_name(std::wstring_view text)
{
    constexpr std::wstring_view article = L"the ";
    return simplified(lower(text).starts_with(article) ? text.substr(article.size()) : text);
}

bool is_any_of(std::wstring_view text, const Names& names)
{
    const std::wstring wanted = simplified_name(text);
    return !wanted.empty() && std::any_of(names.begin(), names.end(), [&wanted](const std::wstring& name) {
        return simplified_name(name) == wanted;
    });
}

// Each of several artists, and also all of them together, as a band's name can contain "and"
Names artists_in(const std::wstring& text)
{
    constexpr std::wstring_view joins[] = {L";", L", ", L" & ", L" and ", L" x ", L" + ", L" \u00d7 ", L" ft. ", L" feat. "};
    Names artists{text};
    for (const std::wstring_view join : joins) {
        if (const std::size_t place = lower(text).find(join); place != std::wstring::npos) {
            for (const std::wstring& part : {text.substr(0, place), text.substr(place + join.size())}) {
                const Names found = artists_in(part);
                artists.insert(artists.end(), found.begin(), found.end());
            }
            break;
        }
    }
    return artists;
}

// Whether any of several artists, such as in "Calvin Harris, Rihanna", is one of the names
bool includes_any_of(std::wstring_view text, const Names& names)
{
    constexpr std::wstring_view joins[] = {L", ", L" & ", L" and ", L" x ", L" + ", L" \u00d7 "};
    if (is_any_of(text, names)) {
        return true;
    }
    for (const std::wstring_view join : joins) {
        if (const std::size_t place = lower(text).find(join); place != std::wstring::npos) {
            return includes_any_of(text.substr(0, place), names) || includes_any_of(text.substr(place + join.size()), names);
        }
    }
    return false;
}

// The song's name as the title writes it, if it is there as whole words
std::optional<std::wstring> find_in_title(const std::wstring& title, const std::wstring& song)
{
    const std::size_t start = song.empty() ? std::wstring::npos : lower(title).find(lower(song));
    if (start == std::wstring::npos) {
        return std::nullopt;
    }
    const std::size_t end = start + song.size();
    const bool is_cut = (start > 0 && is_ascii_word(title[start - 1]) && is_ascii_word(title[start]))
                     || (end < title.size() && is_ascii_word(title[end]) && is_ascii_word(title[end - 1]));
    return is_cut ? std::nullopt : std::optional(title.substr(start, song.size()));
}

bool loses_version(const std::wstring& title, const std::wstring& song)
{
    return has_word(words_in(title), version_words) && !has_word(words_in(song), version_words);
}

struct Quote {
    std::wstring before;
    std::wstring text;
};

// Japanese titles often put the song's name in these quotation marks, but also the name of a programme.
std::optional<Quote> find_quote(const std::wstring& title)
{
    constexpr std::wstring_view programmes[] = {L"\u30a2\u30cb\u30e1", L"\u6620\u753b", L"\u30b2\u30fc\u30e0", L"\u30c9\u30e9\u30de"}; // Anime, film, game, drama
    constexpr std::wstring_view theme = L"\u30c6\u30fc\u30de";
    const std::size_t start = title.find_first_of(L"\u300c\u300e");
    const std::size_t end = title.find_first_of(L"\u300d\u300f", std::min(start, title.size()));
    if (start == std::wstring::npos || end == std::wstring::npos
        || title.find_first_of(L"\u300c\u300e", end) != std::wstring::npos) {
        return std::nullopt;
    }
    const Quote quote{trimmed(std::wstring_view(title).substr(0, start)), trimmed(std::wstring_view(title).substr(start + 1, end - start - 1))};
    const bool is_programme = std::any_of(std::begin(programmes), std::end(programmes),
                                          [&quote](std::wstring_view kind) { return quote.before.ends_with(kind); });
    return quote.text.empty() || is_programme || quote.text.find(theme) != std::wstring::npos ? std::nullopt : std::optional(quote);
}

struct Part {
    std::wstring separator; // Before it
    std::wstring text;
};

// Splits such as "Artist - Song | Programme".
std::vector<Part> split(const std::wstring& title)
{
    constexpr std::wstring_view separators[] = {L" - ", L" \u2013 ", L" \u2014 ", L" | ", L" / ", L"\uff0f", L"\uff5c"};
    constexpr std::wstring_view kinds[] = {L"mv", L"m/v", L"amv", L"pv", L"ost"};
    std::vector<Part> parts;
    std::wstring separator;
    std::size_t start = 0;
    for (std::size_t place = 0; place <= title.size();) {
        const auto found = std::find_if(std::begin(separators), std::end(separators), [&](std::wstring_view text) {
            return title.compare(place, text.size(), text) == 0;
        });
        if (place < title.size() && found == std::end(separators)) {
            ++place;
            continue;
        }
        std::wstring text = without_ending(title.substr(start, place - start));
        const bool is_kind = !parts.empty() && has_word({lower(text)}, kinds); // Such as in "Artist - Song - MV"
        if (!text.empty() && !is_kind) {
            parts.push_back({separator, std::move(text)});
        }
        if (place >= title.size()) {
            break;
        }
        separator = *found;
        place += found->size();
        start = place;
    }
    return parts;
}

// Takes the artist's name out of the title, and returns it. Empty if it isn't there.
std::wstring take_artist(std::vector<Part>& parts, const Names& artists, const Names& keywords)
{
    std::wstring artist;
    for (std::size_t index = 0; index < parts.size() && parts.size() > 1;) {
        const bool is_artist = index == 0 && artist.empty() ? includes_any_of(parts[index].text, artists)
                                                            : is_any_of(parts[index].text, artists);
        if (is_artist) {
            artist = artist.empty() ? parts[index].text : artist;
            parts.erase(parts.begin() + static_cast<std::ptrdiff_t>(index));
        } else {
            ++index;
        }
    }
    // Keywords can also be the song's name, so they only help if they match the first part alone.
    if (artist.empty() && parts.size() > 1 && is_any_of(parts[0].text, keywords) && !is_any_of(parts[1].text, keywords)) {
        artist = parts[0].text;
        parts.erase(parts.begin());
    }
    return artist;
}

// An album's name to compare, without words that are often left out, such as "OST"
std::wstring simplified_album(std::wstring_view text)
{
    constexpr std::wstring_view extras[] = {L"ost", L"original", L"game", L"official", L"soundtrack", L"full", L"complete",
        L"album", L"playlist", L"deluxe", L"edition"};
    std::wstring result;
    while (!text.empty()) {
        const std::size_t end = std::min(text.find(L' '), text.size());
        const std::wstring word = simplified(text.substr(0, end));
        result += std::find(std::begin(extras), std::end(extras), word) == std::end(extras) ? word : L"";
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return result;
}

// Takes out the album's name, or any part of it, unless that would leave nothing.
void remove_album(std::vector<Part>& parts, const std::wstring& album)
{
    Names albums{simplified_album(album)};
    for (const Part& part : split(without_notes(album))) {
        if (!has_word(words_in(part.text), version_words)) {
            albums.push_back(simplified_album(part.text));
        }
    }
    std::vector<Part> others = parts;
    std::erase_if(others, [&albums](const Part& part) {
        const std::wstring text = simplified_album(part.text);
        return !text.empty() && std::find(albums.begin(), albums.end(), text) != albums.end();
    });
    if (!others.empty()) {
        parts = std::move(others);
    }
}

std::wstring join(const std::vector<Part>& parts)
{
    std::wstring text;
    for (const Part& part : parts) {
        text += (text.empty() ? L"" : part.separator) + part.text;
    }
    // Notes that were removed can leave two spaces.
    text.erase(std::unique(text.begin(), text.end(), [](wchar_t first, wchar_t second) { return first == L' ' && second == L' '; }),
               text.end());
    const bool is_quoted = text.size() > 2 && text.front() == L'"' && text.find(L'"', 1) == text.size() - 1;
    return is_quoted ? text.substr(1, text.size() - 2) : text;
}

// The usual functions only change unaccented letters.
_locale_t every_language()
{
    static const _locale_t locale = _create_locale(LC_CTYPE, ".UTF-8");
    return locale;
}

wchar_t capital(wchar_t letter)
{
    return _towupper_l(letter, every_language());
}

wchar_t small(wchar_t letter)
{
    return _towlower_l(letter, every_language());
}

bool is_capital(wchar_t letter)
{
    return small(letter) != letter;
}

bool is_small(wchar_t letter)
{
    return capital(letter) != letter;
}

struct TitleStyle {
    bool is_all_capitals;
    bool has_capitals;
    bool is_one_word;
};

std::wstring word_case(const std::wstring& word, bool is_outer, const TitleStyle& style)
{
    constexpr std::wstring_view minor[] = {L"a", L"an", L"the", L"and", L"but", L"or", L"nor", L"of", L"in", L"on", L"at",
        L"to", L"by", L"for", L"from", L"with", L"as", L"into", L"vs"};
    constexpr std::wstring_view foreign_minor[] = {L"de", L"la", L"le", L"les", L"du", L"des", L"et", L"el", L"y", L"x", L"\u00e0"};
    constexpr std::wstring_view short_words[] = {L"i'm", L"me", L"my", L"you", L"we", L"us", L"is", L"it", L"up", L"be",
        L"do", L"go", L"so", L"no", L"not", L"all", L"out", L"now", L"one", L"oh", L"hey", L"he", L"she", L"her", L"his",
        L"if", L"get", L"let", L"run", L"see", L"say", L"are", L"am", L"was", L"can", L"how", L"why", L"who", L"our"};
    const auto is_in = [](const std::wstring& text, const auto& list) {
        return std::find(std::begin(list), std::end(list), text) != std::end(list);
    };
    std::wstring plain = word;
    std::transform(plain.begin(), plain.end(), plain.begin(), small);
    const bool has_small = std::any_of(word.begin(), word.end(), is_small);
    const bool has_digit = plain.find_first_of(L"0123456789") != std::wstring::npos;
    constexpr wchar_t first_unspaced = 0x2e80; // Chinese and Japanese run into the words beside them.
    const bool is_mixed = std::any_of(word.begin(), word.end(), [](wchar_t letter) { return letter >= first_unspaced; });
    const bool has_dot = plain.find(L'.') != std::wstring::npos; // Such as "M.I.A"
    const bool is_numeral = !has_small && word.size() > 1 && plain.find_first_not_of(L"ivx") == std::wstring::npos;
    const bool is_inside_capital = has_small && std::any_of(word.begin() + 1, word.end(), is_capital); // Such as "McDonald"
    const bool is_initials = !has_small && word.size() > 1 && word.size() <= 3 && !is_in(plain, short_words)
                          && (!style.is_all_capitals || style.is_one_word); // Such as "USA"
    if (!is_outer && is_in(plain, minor)) {
        return plain;
    }
    if (!is_outer && style.has_capitals && word == plain && is_in(plain, foreign_minor)) {
        return plain;
    }
    if (is_mixed || has_dot || is_numeral || is_inside_capital || (has_digit && !has_small) || (is_initials && !is_in(plain, minor))) {
        return word;
    }
    plain[0] = capital(plain[0]);
    return plain;
}

// Gives each main word a capital, so that "KISS the ring" becomes "Kiss the Ring".
std::wstring title_case(const std::wstring& title)
{
    const auto is_in_word = [&title](std::size_t place) {
        const wchar_t letter = title[place];
        const bool is_joined = place > 0 && place + 1 < title.size() && std::iswalnum(title[place - 1]) && std::iswalnum(title[place + 1]);
        return std::iswalnum(letter) || (is_joined && (letter == L'\'' || letter == L'\u2019' || letter == L'.'));
    };
    TitleStyle style{};
    style.has_capitals = std::any_of(title.begin(), title.end(), is_capital);
    style.is_all_capitals = style.has_capitals && std::none_of(title.begin(), title.end(), is_small);
    style.is_one_word = title.find(L' ') == std::wstring::npos;
    std::wstring result;
    // A phrase can also start and end at a bracket, a dash and so on.
    const auto is_break = [&title](std::size_t place) {
        constexpr std::wstring_view breaks = L"()[]{}:|/\"!?\u201c\u201d\u300c\u300d\u300e\u300f\uff08\uff09\uff5e~";
        return title.compare(place, 3, L" - ") == 0 || breaks.find(title[place]) != std::wstring_view::npos;
    };
    bool is_first = true;
    for (std::size_t place = 0; place < title.size();) {
        std::size_t end = place;
        while (end < title.size() && is_in_word(end)) {
            ++end;
        }
        if (end > place) {
            const bool is_last = end == title.size() || is_break(end);
            result += word_case(title.substr(place, end - place), is_first || is_last, style);
            is_first = false;
            place = end;
            continue;
        }
        is_first = is_first || is_break(place);
        result += title[place++];
    }
    return result;
}

} // namespace

SongNames song_names(const About& video)
{
    const Credits credits = sort_credits(video);
    const std::wstring channel = channel_artist(video.channel);
    const bool has_one_song = credits.songs.size() == 1;
    Names artists = credits.people;
    artists.push_back(channel);
    for (const auto& [song, artist] : credits.songs) {
        artists.push_back(artist);
    }

    const std::wstring title = without_notes(video.title);
    std::vector<Part> parts = split(title);
    const std::wstring named = take_artist(parts, artists, video.keywords);
    remove_album(parts, video.album);
    SongNames names{join(parts), named};
    if (has_one_song) {
        names.artist = credits.songs[0].second;
    } else if (named.empty()) {
        names.artist = credits.people.size() == 1 && !is_topic(video.channel) ? credits.people[0] : channel;
    }

    const std::optional<std::wstring> credited = has_one_song ? find_in_title(title, credits.songs[0].first) : std::nullopt;
    const std::optional<Quote> quote = find_quote(title);
    if (credited && !loses_version(title, *credited)) {
        names.title = trimmed(*credited);
    } else if (quote && !loses_version(title, quote->text) && !is_any_of(quote->text, artists)) {
        names.title = quote->text;
        if (!has_one_song && is_any_of(quote->before, video.keywords)) {
            names.artist = quote->before;
        }
    }
    if (names.title.empty()) {
        names.title = video.title;
    }
    names.title = title_case(names.title);
    return names;
}

bool is_same_song(const SongNames& first, const SongNames& second)
{
    const std::wstring title = simplified(first.title);
    const bool has_same_title = title.empty() ? first.title == second.title : title == simplified(second.title);
    return has_same_title && simplified_name(first.artist) == simplified_name(second.artist);
}

bool shares_artist(const std::wstring& first, const std::wstring& second)
{
    const Names others = artists_in(second);
    const Names artists = artists_in(first);
    return std::any_of(artists.begin(), artists.end(), [&others](const std::wstring& artist) { return is_any_of(artist, others); });
}

std::wstring album_name(const std::wstring& playlist)
{
    constexpr std::wstring_view start = L"Album - ";
    return playlist.starts_with(start) ? playlist.substr(start.size()) : playlist;
}

} // namespace to_me_my_music::youtube
