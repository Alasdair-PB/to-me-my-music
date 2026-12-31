#include "recent_panel.h"

#include "controls.h"
#include "folder_dialog.h"

#include "platform/files.h"
#include "platform/text_encoding.h"

#include <commctrl.h>

#include <algorithm>
#include <exception>
#include <format>
#include <iterator>
#include <set>

namespace to_me_my_music::app {
namespace {

constexpr wchar_t class_name[] = L"ToMeMyMusicRecent";
constexpr int play_id = 201;
constexpr int rename_id = 202;
constexpr int edit_id = 203;
constexpr int open_id = 204;
constexpr int remove_id = 205;
constexpr int check_all_id = 206;
constexpr UINT_PTR playback_timer = 1;
constexpr UINT_PTR details_timer = 2;
constexpr UINT playback_interval = 250; // Milliseconds
constexpr UINT details_interval = 10;
constexpr UINT refresh_message = WM_APP + 1;
constexpr int steps_per_second = 10; // On the position bar

COLORREF darker(COLORREF colour, int percent)
{
    const auto part = [percent](int value) { return static_cast<BYTE>(value * percent / 100); };
    return RGB(part(GetRValue(colour)), part(GetGValue(colour)), part(GetBValue(colour)));
}

// Someone using a contrast theme needs its exact colours.
bool is_high_contrast()
{
    HIGHCONTRASTW contrast{};
    contrast.cbSize = sizeof(contrast);
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0)
        && (contrast.dwFlags & HCF_HIGHCONTRASTON);
}

} // namespace

RecentPanel::RecentPanel()
    : library_(platform::settings_folder() / L"recent.txt")
{
}

RecentPanel::~RecentPanel()
{
    DeleteObject(background_);
}

// Makes this side darker than the page's.
void RecentPanel::create_colours()
{
    const bool is_plain = is_high_contrast();
    const COLORREF list = darker(GetSysColor(COLOR_WINDOW), is_plain ? 100 : 90);
    colour_ = darker(GetSysColor(COLOR_BTNFACE), is_plain ? 100 : 84);
    background_ = CreateSolidBrush(colour_);
    ListView_SetBkColor(list_, list);
    ListView_SetTextBkColor(list_, list);
}

LRESULT RecentPanel::colour_control(HDC context) const
{
    SetTextColor(context, GetSysColor(COLOR_BTNTEXT));
    SetBkColor(context, colour_);
    return reinterpret_cast<LRESULT>(background_);
}

void RecentPanel::create(HWND parent)
{
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);
    register_window_class(class_name, window_procedure);
    constexpr DWORD text_style = SS_NOPREFIX | SS_ENDELLIPSIS;
    constexpr DWORD list_style = WS_TABSTOP | WS_BORDER | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_EDITLABELS;
    panel_ = create_control(parent, class_name, L"", WS_CLIPCHILDREN);
    SetWindowLongPtrW(panel_, GWL_EXSTYLE, WS_EX_CONTROLPARENT); // Lets Tab reach the controls inside
    SetWindowLongPtrW(panel_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    heading_ = create_control(panel_, L"STATIC", L"My music", text_style);
    check_all_ = create_control(panel_, L"BUTTON", L"Check &all", WS_TABSTOP | BS_AUTOCHECKBOX, check_all_id);
    open_ = create_control(panel_, L"BUTTON", L"&Open folder...", WS_TABSTOP, open_id);
    list_ = create_control(panel_, WC_LISTVIEWW, L"My music", list_style);
    play_ = create_control(panel_, L"BUTTON", L"&Play", WS_TABSTOP, play_id);
    rename_ = create_control(panel_, L"BUTTON", L"&Rename", WS_TABSTOP, rename_id);
    edit_ = create_control(panel_, L"BUTTON", L"&Edit details", WS_TABSTOP, edit_id);
    remove_ = create_control(panel_, L"BUTTON", L"Re&move from list", WS_TABSTOP, remove_id);
    song_ = create_control(panel_, L"STATIC", L"", text_style);
    position_ = create_control(panel_, TRACKBAR_CLASSW, L"Position", WS_TABSTOP | TBS_HORZ | TBS_NOTICKS);
    time_ = create_control(panel_, L"STATIC", L"", text_style);

    ListView_SetExtendedListViewStyle(list_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP | LVS_EX_CHECKBOXES);
    create_colours();
    create_columns();
    refresh();
    show_playback();
}

void RecentPanel::create_columns()
{
    struct Heading {
        const wchar_t* text;
        int width;
    };
    constexpr Heading headings[] = {{L"File", 190}, {L"Title", 150}, {L"Artist", 110}, {L"Album", 110}, {L"Track", 50}};
    static_assert(std::size(headings) == all_columns.size());
    for (std::size_t index = 0; index < all_columns.size(); ++index) {
        std::wstring text = headings[index].text;
        LVCOLUMNW column{};
        column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        column.pszText = text.data();
        column.cx = scaled(panel_, headings[index].width);
        column.iSubItem = static_cast<int>(index);
        ListView_InsertColumn(list_, static_cast<int>(index), &column);
    }
}

void RecentPanel::set_font(HFONT font)
{
    font_ = font;
    for (const HWND control : {heading_, check_all_, open_, list_, play_, rename_, edit_, remove_, song_, time_}) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
}

void RecentPanel::set_area(const RECT& area)
{
    const auto size = [this](int value) { return scaled(panel_, value); };
    const int margin = size(12);
    const int width = area.right - area.left;
    const int height = area.bottom - area.top;
    const int inside = std::max(0, width - 2 * margin);
    const int button = std::max(0, (inside - size(8)) / 2);
    const int bottom = height - size(168); // Where the controls below the list start
    MoveWindow(panel_, area.left, area.top, width, height, TRUE);
    const int open_width = std::min(inside, size(116));
    const int check_width = std::min(std::max(0, inside - open_width - size(8)), size(90));
    MoveWindow(check_all_, margin, size(4), check_width, size(20), TRUE);
    MoveWindow(heading_, margin + check_width + size(8), size(5),
               std::max(0, inside - open_width - check_width - 2 * size(8)), size(20), TRUE);
    MoveWindow(open_, margin + inside - open_width, 0, open_width, size(28), TRUE);
    MoveWindow(list_, margin, size(34), inside, std::max(0, bottom - size(42)), TRUE);
    MoveWindow(play_, margin, bottom, button, size(28), TRUE);
    MoveWindow(rename_, margin + button + size(8), bottom, button, size(28), TRUE);
    MoveWindow(edit_, margin, bottom + size(34), button, size(28), TRUE);
    MoveWindow(remove_, margin + button + size(8), bottom + size(34), button, size(28), TRUE);
    MoveWindow(song_, margin, bottom + size(72), inside, size(20), TRUE);
    MoveWindow(position_, margin, bottom + size(96), inside, size(28), TRUE);
    MoveWindow(time_, margin, bottom + size(128), inside, size(20), TRUE);
}

bool RecentPanel::is_renaming() const
{
    return ListView_GetEditControl(list_) != nullptr;
}

void RecentPanel::add(const std::filesystem::path& song)
{
    add_files({song});
}

// Returns how many weren't in the list already, or nothing if it failed, which it also shows.
std::optional<std::size_t> RecentPanel::add_files(const std::vector<std::filesystem::path>& files)
{
    std::optional<std::size_t> added;
    std::wstring problem;
    try {
        added = library_.add(files);
    } catch (const std::exception& error) {
        problem = platform::to_wide(error.what());
    }
    refresh();
    if (!problem.empty()) {
        show_message(problem);
    }
    return added;
}

void RecentPanel::open_folder()
{
    try {
        const std::optional<std::filesystem::path> folder = ask_for_folder(panel_, L"Choose a folder of music");
        if (!folder) {
            return;
        }
        const HCURSOR old_cursor = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
        const std::vector<std::filesystem::path> files = library::find_music(*folder);
        const std::optional<std::size_t> added = files.empty() ? std::nullopt : add_files(files);
        SetCursor(old_cursor);
        if (files.empty()) {
            show_message(L"There is no music in that folder.");
        } else if (added) {
            show_message(std::format(L"Added {} of {} songs found. Any others were already listed.", *added, files.size()));
        }
    } catch (const std::exception& error) {
        show_message(platform::to_wide(error.what()));
    }
}

void RecentPanel::refresh()
{
    if (is_renaming()) {
        return; // Filling the list would lose the name being typed. It is refreshed afterwards.
    }
    if (table_.set_files(library_.songs())) {
        fill_list();
    }
    SetTimer(panel_, details_timer, details_interval, nullptr);
}

// Reads a few songs at a time, so that a long list doesn't hold up the window.
void RecentPanel::load_details()
{
    constexpr int songs_at_once = 5;
    if (is_renaming()) {
        return;
    }
    for (int count = 0; count < songs_at_once; ++count) {
        const std::optional<std::size_t> row = table_.load_next();
        if (row) {
            show_cells(*row);
            continue;
        }
        KillTimer(panel_, details_timer);
        if (table_.order()) {
            table_.sort(); // Now that everything to sort by is known
            fill_list();
        }
        return;
    }
}

void RecentPanel::fill_list()
{
    const std::vector<std::filesystem::path> selection = all_selected();
    const std::vector<std::filesystem::path> checked = all_checked();
    is_filling_ = true;
    SendMessageW(list_, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(list_);
    shown_.clear();
    for (std::size_t row = 0; row < table_.songs().size(); ++row) {
        LVITEMW item{};
        item.iItem = static_cast<int>(row);
        shown_.push_back(table_.songs()[row].file);
        ListView_InsertItem(list_, &item);
        show_cells(row);
    }
    select(selection);
    check(checked);
    SendMessageW(list_, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list_, nullptr, TRUE);
    is_filling_ = false;
    show_checked_count();
}

void RecentPanel::show_cells(std::size_t row)
{
    for (std::size_t index = 0; index < all_columns.size(); ++index) {
        std::wstring text = cell_text(table_.songs()[row], all_columns[index]);
        ListView_SetItemText(list_, static_cast<int>(row), static_cast<int>(index), text.data());
    }
}

// Puts an arrow on the heading that the list is sorted by.
void RecentPanel::show_order()
{
    const HWND header = ListView_GetHeader(list_);
    for (std::size_t index = 0; index < all_columns.size(); ++index) {
        HDITEMW item{};
        item.mask = HDI_FORMAT;
        Header_GetItem(header, static_cast<int>(index), &item);
        item.fmt &= ~(HDF_SORTUP | HDF_SORTDOWN);
        if (table_.order() && table_.order()->column == all_columns[index]) {
            item.fmt |= table_.order()->is_descending ? HDF_SORTDOWN : HDF_SORTUP;
        }
        Header_SetItem(header, static_cast<int>(index), &item);
    }
}

int RecentPanel::current_row() const
{
    const int focused = ListView_GetNextItem(list_, -1, LVNI_SELECTED | LVNI_FOCUSED);
    return focused >= 0 ? focused : ListView_GetNextItem(list_, -1, LVNI_SELECTED);
}

std::optional<std::filesystem::path> RecentPanel::selected() const
{
    const int row = current_row();
    return row >= 0 ? std::optional(shown_.at(static_cast<std::size_t>(row))) : std::nullopt;
}

std::vector<std::filesystem::path> RecentPanel::all_selected() const
{
    std::vector<std::filesystem::path> files;
    for (int row = -1; (row = ListView_GetNextItem(list_, row, LVNI_SELECTED)) >= 0;) {
        files.push_back(shown_.at(static_cast<std::size_t>(row)));
    }
    return files;
}

std::vector<std::filesystem::path> RecentPanel::all_checked() const
{
    std::vector<std::filesystem::path> files;
    for (std::size_t row = 0; row < shown_.size(); ++row) {
        if (ListView_GetCheckState(list_, static_cast<int>(row))) {
            files.push_back(shown_[row]);
        }
    }
    return files;
}

std::vector<std::filesystem::path> RecentPanel::chosen() const
{
    const std::vector<std::filesystem::path> checked = all_checked();
    return checked.empty() ? all_selected() : checked;
}

void RecentPanel::check(const std::vector<std::filesystem::path>& files)
{
    const std::set<std::filesystem::path> wanted(files.begin(), files.end());
    for (std::size_t row = 0; row < shown_.size(); ++row) {
        if (wanted.contains(shown_[row])) {
            ListView_SetCheckState(list_, static_cast<int>(row), TRUE);
        }
    }
}

void RecentPanel::check_all(bool is_checked)
{
    is_filling_ = true;
    ListView_SetCheckState(list_, -1, is_checked);
    is_filling_ = false;
    show_checked_count();
}

// Shows how many songs the buttons will change.
void RecentPanel::show_checked_count()
{
    const std::size_t count = all_checked().size();
    const std::wstring ending = count > 0 ? std::format(L" ({})", count) : L"";
    SetWindowTextW(edit_, (L"&Edit details" + ending).c_str());
    SetWindowTextW(remove_, (L"Re&move from list" + ending).c_str());
    const bool is_all = count > 0 && count == shown_.size();
    SendMessageW(check_all_, BM_SETCHECK, is_all ? BST_CHECKED : BST_UNCHECKED, 0);
}

void RecentPanel::remove(const std::vector<std::filesystem::path>& files)
{
    if (files.empty()) {
        show_message(L"Check or select one or more songs first.");
        return;
    }
    try {
        library_.remove(files);
        refresh();
        show_message(std::format(L"Removed {} from the list. The files haven't been deleted.", files.size()));
    } catch (const std::exception& error) {
        show_message(platform::to_wide(error.what()));
    }
}

void RecentPanel::select(const std::vector<std::filesystem::path>& files)
{
    const std::set<std::filesystem::path> wanted(files.begin(), files.end());
    bool is_first = true;
    for (std::size_t index = 0; index < table_.songs().size(); ++index) {
        if (!wanted.contains(table_.songs()[index].file)) {
            continue;
        }
        const int row = static_cast<int>(index);
        const UINT state = is_first ? LVIS_SELECTED | LVIS_FOCUSED : LVIS_SELECTED;
        ListView_SetItemState(list_, row, state, state);
        if (is_first) {
            ListView_EnsureVisible(list_, row, FALSE);
        }
        is_first = false;
    }
}

// Windows can't change a file that is in use.
void RecentPanel::close_if_playing(const std::vector<std::filesystem::path>& files)
{
    if (std::find(files.begin(), files.end(), playback_.file()) != files.end()) {
        playback_.close();
        show_playback();
    }
}

void RecentPanel::edit_details()
{
    const std::vector<std::filesystem::path> files = chosen();
    if (files.empty()) {
        show_message(L"Check or select one or more songs first.");
        return;
    }
    std::vector<tags::Details> details;
    for (const std::filesystem::path& file : files) {
        details.push_back(tags::read(file));
    }
    if (const std::optional<DetailsEdit> edit = ask_for_details(panel_, font_, details, files.front().stem().wstring())) {
        apply(*edit, files);
    }
}

void RecentPanel::apply(const DetailsEdit& edit, const std::vector<std::filesystem::path>& files)
{
    if (edit.changes.empty() && !edit.number_in_order && !edit.file_name) {
        return;
    }
    close_if_playing(files);
    const HCURSOR old_cursor = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    std::size_t changed = 0;
    std::wstring problem;
    for (std::size_t index = 0; index < files.size(); ++index) {
        tags::Details changes = edit.changes;
        if (edit.number_in_order) {
            changes[tags::Field::track] = std::to_wstring(index + 1);
        }
        try {
            if (!changes.empty()) {
                tags::write(files[index], changes);
            }
            if (edit.file_name) {
                rename(files[index], *edit.file_name);
            }
            ++changed;
        } catch (const std::exception& error) {
            problem = platform::to_wide(error.what());
        }
    }
    SetCursor(old_cursor);
    refresh();
    show_message(std::format(L"Changed {} of {}. {}", changed, files.size(), problem));
}

void RecentPanel::start_rename()
{
    const int row = current_row();
    if (row < 0) {
        show_message(L"Choose a song to rename first.");
        return;
    }
    SetFocus(list_);
    ListView_EditLabel(list_, row);
}

// Failures throw std::runtime_error.
void RecentPanel::rename(const std::filesystem::path& file, const std::wstring& name)
{
    close_if_playing({file});
    const std::filesystem::path old_file = file;
    const std::filesystem::path new_file = library_.rename(old_file, name);
    std::replace(shown_.begin(), shown_.end(), old_file, new_file); // Keeps it checked and selected
}

void RecentPanel::play_selected()
{
    const std::optional<std::filesystem::path> song = selected();
    if (!song) {
        show_message(L"Choose a song to play first.");
        return;
    }
    try {
        playback_.open(*song);
        show_playback();
    } catch (const std::exception& error) {
        playback_.close();
        show_playback();
        show_message(platform::to_wide(error.what()));
    }
}

void RecentPanel::play_or_pause()
{
    const std::optional<std::filesystem::path> song = selected();
    const playback::State state = playback_.state();
    const bool can_resume = state == playback::State::paused || state == playback::State::ended;
    if (state == playback::State::playing) {
        playback_.pause();
    } else if (can_resume && (!song || *song == playback_.file())) {
        playback_.play();
    } else {
        play_selected();
        return;
    }
    show_playback();
}

// Shows what is playing, and keeps the position moving for as long as something is.
void RecentPanel::show_playback()
{
    const playback::State state = playback_.state();
    const bool is_playing = state == playback::State::playing;
    if (is_playing) {
        SetTimer(panel_, playback_timer, playback_interval, nullptr);
    } else {
        KillTimer(panel_, playback_timer);
    }
    const std::wstring button = is_playing ? L"&Pause" : L"&Play";
    if (text_of(play_) != button) {
        SetWindowTextW(play_, button.c_str());
    }
    const std::wstring song = state == playback::State::failed ? L"Windows could not play this file."
                                                               : playback_.file().stem().wstring();
    if (text_of(song_) != song) {
        SetWindowTextW(song_, song.c_str());
    }
    const double duration = playback_.duration();
    EnableWindow(position_, duration > 0);
    if (!is_moving_) {
        SendMessageW(position_, TBM_SETRANGEMAX, TRUE, static_cast<LPARAM>(duration * steps_per_second));
        SendMessageW(position_, TBM_SETPAGESIZE, 0, 10 * steps_per_second);
        SendMessageW(position_, TBM_SETLINESIZE, 0, steps_per_second);
        SendMessageW(position_, TBM_SETPOS, TRUE, static_cast<LPARAM>(playback_.position() * steps_per_second));
        const std::wstring time = duration > 0 ? time_text(playback_.position()) + L" of " + time_text(duration) : L"";
        SetWindowTextW(time_, time.c_str());
    }
}

void RecentPanel::show_message(const std::wstring& message)
{
    SetWindowTextW(time_, message.c_str());
}

void RecentPanel::on_position_bar(int code)
{
    is_moving_ = code != TB_ENDTRACK;
    if (!is_moving_) {
        playback_.move_to(static_cast<double>(SendMessageW(position_, TBM_GETPOS, 0, 0)) / steps_per_second);
    }
}

LRESULT RecentPanel::on_list_message(const NMHDR& message)
{
    switch (message.code) {
    case LVN_COLUMNCLICK:
        table_.sort_by(all_columns.at(static_cast<std::size_t>(reinterpret_cast<const NMLISTVIEW&>(message).iSubItem)));
        fill_list();
        show_order();
        return 0;
    case LVN_ITEMCHANGED: {
        const NMLISTVIEW& change = reinterpret_cast<const NMLISTVIEW&>(message);
        if (!is_filling_ && ((change.uNewState ^ change.uOldState) & LVIS_STATEIMAGEMASK)) {
            show_checked_count();
        }
        return 0;
    }
    case NM_DBLCLK: {
        LVHITTESTINFO place{};
        place.pt = reinterpret_cast<const NMITEMACTIVATE&>(message).ptAction;
        ListView_HitTest(list_, &place);
        if (place.iItem >= 0 && !(place.flags == LVHT_ONITEMSTATEICON)) { // Not two quick clicks on a checkbox
            play_selected();
        }
        return 0;
    }
    case LVN_KEYDOWN:
        if (const WORD key = reinterpret_cast<const NMLVKEYDOWN&>(message).wVKey; key == VK_F2) {
            start_rename();
        } else if (key == VK_DELETE) {
            remove(all_selected());
        }
        return 0;
    case LVN_BEGINLABELEDITW: {
        const std::size_t row = static_cast<std::size_t>(reinterpret_cast<const NMLVDISPINFOW&>(message).item.iItem);
        const bool can_rename = row < table_.songs().size() && !table_.songs()[row].is_missing;
        if (can_rename) {
            renaming_ = table_.songs()[row].file;
        } else {
            show_message(L"This file has been moved or deleted.");
        }
        return can_rename ? FALSE : TRUE; // TRUE stops it.
    }
    case LVN_ENDLABELEDITW:
        if (const wchar_t* const name = reinterpret_cast<const NMLVDISPINFOW&>(message).item.pszText) {
            try {
                rename(renaming_, name);
            } catch (const std::exception& error) {
                show_message(platform::to_wide(error.what()));
            }
        }
        PostMessageW(panel_, refresh_message, 0, 0); // Once the list has finished with the edit
        return FALSE;
    default:
        return 0;
    }
}

LRESULT RecentPanel::on_message(UINT message, WPARAM first, LPARAM second)
{
    switch (message) {
    case WM_COMMAND:
        if (LOWORD(first) == play_id) {
            play_or_pause();
        } else if (LOWORD(first) == rename_id) {
            start_rename();
        } else if (LOWORD(first) == edit_id) {
            edit_details();
        } else if (LOWORD(first) == open_id) {
            open_folder();
        } else if (LOWORD(first) == remove_id) {
            remove(chosen());
        } else if (LOWORD(first) == check_all_id) {
            check_all(SendMessageW(check_all_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        }
        return 0;
    case WM_NOTIFY: {
        const NMHDR& notice = *reinterpret_cast<const NMHDR*>(second);
        return notice.hwndFrom == list_ ? on_list_message(notice) : 0;
    }
    case WM_ERASEBKGND: {
        RECT area{};
        GetClientRect(panel_, &area);
        FillRect(reinterpret_cast<HDC>(first), &area, background_);
        return TRUE;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        return colour_control(reinterpret_cast<HDC>(first));
    case WM_HSCROLL:
        on_position_bar(LOWORD(first));
        return 0;
    case WM_TIMER:
        if (first == details_timer) {
            load_details();
        } else {
            show_playback();
        }
        return 0;
    case refresh_message:
        refresh();
        return 0;
    default:
        return DefWindowProcW(panel_, message, first, second);
    }
}

LRESULT CALLBACK RecentPanel::window_procedure(HWND handle, UINT message, WPARAM first, LPARAM second)
{
    RecentPanel* const panel = reinterpret_cast<RecentPanel*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
    return panel ? panel->on_message(message, first, second) : DefWindowProcW(handle, message, first, second);
}

} // namespace to_me_my_music::app
