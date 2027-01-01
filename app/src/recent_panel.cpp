#include "recent_panel.h"

#include "controls.h"
#include "folder_dialog.h"
#include "window_settings.h"

#include "platform/files.h"
#include "platform/text_encoding.h"

#include <uxtheme.h>
#include <vssym32.h>

#include <algorithm>
#include <exception>
#include <format>
#include <iterator>
#include <set>
#include <utility>

namespace to_me_my_music::app {
namespace {

constexpr wchar_t class_name[] = L"ToMeMyMusicRecent";
constexpr int play_id = 201;
constexpr int edit_id = 203;
constexpr int open_id = 204;
constexpr int remove_id = 205;
constexpr int check_all_id = 206;
constexpr int loop_id = 207;
constexpr int shuffle_id = 208;
constexpr int back_id = 209;
constexpr int next_id = 210;
constexpr int indent_width = 16; // For each folder that something is in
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
    DeleteObject(folder_font_);
    DeleteObject(symbol_font_);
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
    open_ = create_control(panel_, L"BUTTON", L"\U0001f4c1", WS_TABSTOP, open_id);
    list_ = create_control(panel_, WC_LISTVIEWW, L"My music", list_style);
    edit_ = create_control(panel_, L"BUTTON", L"", WS_TABSTOP, edit_id);
    remove_ = create_control(panel_, L"BUTTON", L"", WS_TABSTOP, remove_id);
    song_ = create_control(panel_, L"STATIC", L"", text_style);
    position_ = create_control(panel_, TRACKBAR_CLASSW, L"Position", WS_TABSTOP | TBS_HORZ | TBS_NOTICKS);
    loop_ = create_control(panel_, L"BUTTON", L"", WS_TABSTOP, loop_id);
    back_ = create_control(panel_, L"BUTTON", L"\u23ee", WS_TABSTOP, back_id);
    play_ = create_control(panel_, L"BUTTON", L"\u25b6", WS_TABSTOP, play_id);
    next_ = create_control(panel_, L"BUTTON", L"\u23ed", WS_TABSTOP, next_id);
    shuffle_ = create_control(panel_, L"BUTTON", L"", WS_TABSTOP, shuffle_id);
    time_ = create_control(panel_, L"STATIC", L"", text_style);
    add_hover_text(panel_, open_, L"Open folder");
    add_hover_text(panel_, loop_, L"Loop: off, the song, its folder or all music");
    add_hover_text(panel_, shuffle_, L"Shuffle");
    add_hover_text(panel_, edit_, L"Edit details and file names");
    add_hover_text(panel_, remove_, L"Remove from the list, without deleting any files");
    add_hover_text(panel_, back_, L"Back");
    add_hover_text(panel_, play_, L"Play or pause");
    add_hover_text(panel_, next_, L"Next");

    ListView_SetExtendedListViewStyle(list_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP | LVS_EX_CHECKBOXES);
    // Indents are measured in pictures, so this has the right size but no pictures. The list deletes it.
    ListView_SetImageList(list_, ImageList_Create(scaled(panel_, indent_width), scaled(panel_, indent_width), ILC_COLOR32, 0, 1),
                          LVSIL_SMALL);
    const PlaySettings settings = load_play_settings();
    play_order_.loop = settings.loop;
    play_order_.is_shuffled = settings.is_shuffled;
    show_play_order();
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
    constexpr Heading headings[] = {{L"File", 240}, {L"Title", 150}, {L"Artist", 110}, {L"Album", 110}, {L"Track", 50}};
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
    LOGFONTW bold{};
    GetObjectW(font, sizeof(bold), &bold);
    bold.lfWeight = FW_BOLD;
    DeleteObject(folder_font_);
    folder_font_ = CreateFontIndirectW(&bold);
    LOGFONTW symbols{};
    GetObjectW(font, sizeof(symbols), &symbols);
    wcscpy_s(symbols.lfFaceName, L"Segoe UI Symbol");
    DeleteObject(symbol_font_);
    symbol_font_ = CreateFontIndirectW(&symbols);
    for (const HWND control : {heading_, check_all_, list_, song_, time_}) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
    for (const HWND control : {open_, edit_, remove_, loop_, back_, play_, next_, shuffle_}) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(symbol_font_), TRUE);
    }
}

void RecentPanel::set_area(const RECT& area)
{
    const auto size = [this](int value) { return scaled(panel_, value); };
    const int margin = size(12);
    const int width = area.right - area.left;
    const int height = area.bottom - area.top;
    const int inside = std::max(0, width - 2 * margin);
    const int bottom = height - size(168); // Where the controls below the list start
    MoveWindow(panel_, area.left, area.top, width, height, TRUE);
    const int open_width = std::min(inside, size(40));
    const int check_width = std::min(std::max(0, inside - open_width - size(8)), size(90));
    MoveWindow(check_all_, margin, size(4), check_width, size(20), TRUE);
    MoveWindow(heading_, margin + check_width + size(8), size(5),
               std::max(0, inside - open_width - check_width - 2 * size(8)), size(20), TRUE);
    MoveWindow(open_, margin + inside - open_width, 0, open_width, size(28), TRUE);
    MoveWindow(list_, margin, size(34), inside, std::max(0, bottom - size(42)), TRUE);
    const int half = std::max(0, (inside - size(8)) / 2);
    MoveWindow(edit_, margin, bottom, half, size(28), TRUE);
    MoveWindow(remove_, margin + half + size(8), bottom, half, size(28), TRUE);
    MoveWindow(song_, margin, bottom + size(38), inside, size(20), TRUE);
    MoveWindow(position_, margin, bottom + size(62), inside, size(28), TRUE);
    const std::pair<HWND, int> buttons[] = {{loop_, size(56)}, {back_, size(36)}, {play_, size(48)}, {next_, size(36)}, {shuffle_, size(56)}};
    const int gap = size(4);
    int total = gap * static_cast<int>(std::size(buttons) - 1);
    for (const auto& [button, button_width] : buttons) {
        total += button_width;
    }
    int left = margin + std::max(0, (inside - total) / 2); // In the middle
    for (const auto& [button, button_width] : buttons) {
        MoveWindow(button, left, bottom + size(94), button_width, size(28), TRUE);
        left += button_width + gap;
    }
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
            const auto shown = std::find_if(rows_.begin(), rows_.end(), [&row](const TreeRow& line) {
                return !line.is_folder && line.song == *row;
            });
            if (shown != rows_.end()) {
                show_cells(static_cast<std::size_t>(shown - rows_.begin()));
            }
            continue;
        }
        KillTimer(panel_, details_timer);
        if (table_.sort()) { // Now that everything to sort by is known
            fill_list();
        }
        return;
    }
}

void RecentPanel::fill_list()
{
    std::vector<std::filesystem::path> selection;
    for (int row = -1; (row = ListView_GetNextItem(list_, row, LVNI_SELECTED)) >= 0;) {
        selection.push_back(rows_.at(static_cast<std::size_t>(row)).path);
    }
    const int top = ListView_GetTopIndex(list_);
    tree_ = build_tree(table_.songs(), platform::music_folder());
    rows_ = visible_rows(tree_, closed_);
    std::set<std::filesystem::path> listed;
    for (const Song& song : table_.songs()) {
        listed.insert(song.file);
    }
    std::erase_if(checked_, [&listed](const std::filesystem::path& file) { return !listed.contains(file); });

    is_filling_ = true;
    SendMessageW(list_, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(list_);
    for (std::size_t row = 0; row < rows_.size(); ++row) {
        LVITEMW item{};
        item.mask = LVIF_INDENT | LVIF_IMAGE;
        item.iItem = static_cast<int>(row);
        item.iIndent = rows_[row].depth;
        item.iImage = I_IMAGENONE;
        ListView_InsertItem(list_, &item);
        show_cells(row);
    }
    // Stays at the same place, apart from showing what is selected.
    ListView_EnsureVisible(list_, static_cast<int>(rows_.size()) - 1, FALSE);
    ListView_EnsureVisible(list_, std::min(top, static_cast<int>(rows_.size()) - 1), FALSE);
    select(selection);
    is_filling_ = false;
    show_checks();
    SendMessageW(list_, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list_, nullptr, TRUE);
}

void RecentPanel::show_cells(std::size_t row)
{
    if (rows_[row].is_folder) {
        std::wstring text = (closed_.contains(rows_[row].path) ? L"\u25b8 " : L"\u25be ") + rows_[row].name;
        ListView_SetItemText(list_, static_cast<int>(row), 0, text.data());
        return;
    }
    for (std::size_t index = 0; index < all_columns.size(); ++index) {
        std::wstring text = cell_text(table_.songs()[rows_[row].song], all_columns[index]);
        ListView_SetItemText(list_, static_cast<int>(row), static_cast<int>(index), text.data());
    }
}

void RecentPanel::set_closed(std::size_t row, bool is_closed)
{
    if (row >= rows_.size() || !rows_[row].is_folder || closed_.contains(rows_[row].path) == is_closed) {
        return;
    }
    if (is_closed) {
        closed_.insert(rows_[row].path);
    } else {
        closed_.erase(rows_[row].path);
    }
    fill_list();
}

void RecentPanel::open_or_close(std::size_t row)
{
    set_closed(row, row < rows_.size() && !closed_.contains(rows_[row].path));
}

// Whether a click was on the arrow at the start of a folder's name
bool RecentPanel::is_arrow(const NMITEMACTIVATE& click) const
{
    RECT label{};
    return click.iItem >= 0 && rows_.at(static_cast<std::size_t>(click.iItem)).is_folder
        && ListView_GetItemRect(list_, click.iItem, &label, LVIR_LABEL) && click.ptAction.x >= label.left
        && click.ptAction.x < label.left + scaled(panel_, indent_width);
}

// Draws a button's symbol in a lighter colour while it is off. Windows draws it otherwise.
LRESULT RecentPanel::draw_switch(const NMCUSTOMDRAW& drawing, bool is_on, const wchar_t* symbol) const
{
    if (is_on || drawing.dwDrawStage != CDDS_PREPAINT) {
        return CDRF_DODEFAULT;
    }
    const HTHEME theme = OpenThemeData(drawing.hdr.hwndFrom, L"BUTTON");
    if (!theme) {
        return CDRF_DODEFAULT; // The button's text also says that it is off.
    }
    const int state = drawing.uItemState & CDIS_SELECTED ? PBS_PRESSED : drawing.uItemState & CDIS_HOT ? PBS_HOT : PBS_NORMAL;
    RECT area{};
    GetClientRect(drawing.hdr.hwndFrom, &area);
    FillRect(drawing.hdc, &area, background_); // Shows at the rounded corners
    DrawThemeBackground(theme, drawing.hdc, BP_PUSHBUTTON, state, &area, nullptr);
    CloseThemeData(theme);
    const int saved = SaveDC(drawing.hdc);
    SelectObject(drawing.hdc, symbol_font_);
    SetBkMode(drawing.hdc, TRANSPARENT);
    SetTextColor(drawing.hdc, is_high_contrast() ? GetSysColor(COLOR_GRAYTEXT) : RGB(165, 165, 165));
    DrawTextW(drawing.hdc, symbol, -1, &area, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RestoreDC(drawing.hdc, saved);
    const bool shows_focus = (SendMessageW(drawing.hdr.hwndFrom, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS) == 0;
    if (GetFocus() == drawing.hdr.hwndFrom && shows_focus) {
        InflateRect(&area, -scaled(panel_, 3), -scaled(panel_, 3));
        DrawFocusRect(drawing.hdc, &area);
    }
    return CDRF_SKIPDEFAULT;
}

// Makes folders stand out from songs.
LRESULT RecentPanel::draw_row(const NMLVCUSTOMDRAW& drawing) const
{
    if (drawing.nmcd.dwDrawStage == CDDS_PREPAINT) {
        return CDRF_NOTIFYITEMDRAW;
    }
    const std::size_t row = drawing.nmcd.dwItemSpec;
    if (drawing.nmcd.dwDrawStage == CDDS_ITEMPREPAINT && row < rows_.size() && rows_[row].is_folder) {
        SelectObject(drawing.nmcd.hdc, folder_font_);
        return CDRF_NEWFONT;
    }
    return CDRF_DODEFAULT;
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
    return row >= 0 ? std::optional(rows_.at(static_cast<std::size_t>(row)).files.front()) : std::nullopt;
}

std::vector<std::filesystem::path> RecentPanel::all_selected() const
{
    std::vector<std::filesystem::path> files;
    std::set<std::filesystem::path> known; // A song and its folder can both be selected.
    for (int row = -1; (row = ListView_GetNextItem(list_, row, LVNI_SELECTED)) >= 0;) {
        for (const std::filesystem::path& file : rows_.at(static_cast<std::size_t>(row)).files) {
            if (known.insert(file).second) {
                files.push_back(file);
            }
        }
    }
    return files;
}

std::vector<std::filesystem::path> RecentPanel::all_checked() const
{
    std::vector<std::filesystem::path> files;
    for (const TreeRow& row : tree_) {
        if (!row.is_folder && checked_.contains(row.path)) {
            files.push_back(row.path);
        }
    }
    return files;
}

std::vector<std::filesystem::path> RecentPanel::chosen() const
{
    const std::vector<std::filesystem::path> checked = all_checked();
    return checked.empty() ? all_selected() : checked;
}

// Checking a folder checks everything inside it.
void RecentPanel::on_check(std::size_t row)
{
    const bool is_checked = ListView_GetCheckState(list_, static_cast<int>(row)) != 0;
    for (const std::filesystem::path& file : rows_.at(row).files) {
        if (is_checked) {
            checked_.insert(file);
        } else {
            checked_.erase(file);
        }
    }
    show_checks();
}

void RecentPanel::show_checks()
{
    is_filling_ = true;
    for (std::size_t row = 0; row < rows_.size(); ++row) {
        const std::vector<std::filesystem::path>& files = rows_[row].files;
        const BOOL is_checked = std::all_of(files.begin(), files.end(), [this](const std::filesystem::path& file) {
            return checked_.contains(file);
        });
        if ((ListView_GetCheckState(list_, static_cast<int>(row)) != 0) != (is_checked != FALSE)) {
            ListView_SetCheckState(list_, static_cast<int>(row), is_checked);
        }
    }
    is_filling_ = false;
    show_checked_count();
}

void RecentPanel::check_all(bool is_checked)
{
    checked_.clear();
    for (const Song& song : table_.songs()) {
        if (is_checked) {
            checked_.insert(song.file);
        }
    }
    show_checks();
}

// Shows how many songs the buttons will change.
void RecentPanel::show_checked_count()
{
    const std::size_t count = checked_.size();
    const std::wstring ending = count > 0 ? std::format(L" ({})", count) : L"";
    SetWindowTextW(edit_, (L"\u270f" + ending).c_str());
    SetWindowTextW(remove_, (L"\u2716" + ending).c_str());
    const bool is_all = count > 0 && count == table_.songs().size();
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
    for (std::size_t index = 0; index < rows_.size(); ++index) {
        if (!wanted.contains(rows_[index].path)) {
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
    std::vector<std::wstring> names;
    for (const std::filesystem::path& file : files) {
        details.push_back(tags::read(file));
        names.push_back(file.stem().wstring());
    }
    if (const std::optional<DetailsEdit> edit = ask_for_details(panel_, font_, details, names)) {
        apply(*edit, files);
    }
}

void RecentPanel::apply(const DetailsEdit& edit, const std::vector<std::filesystem::path>& files)
{
    if (edit.changes.empty() && !edit.number_in_order && edit.titles.empty() && edit.file_names.empty()) {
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
        if (!edit.titles.empty()) {
            changes[tags::Field::title] = edit.titles.at(index);
        }
        try {
            if (!changes.empty()) {
                tags::write(files[index], changes);
            }
            if (!edit.file_names.empty()) {
                rename(files[index], edit.file_names.at(index));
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
    if (row < 0 || rows_.at(static_cast<std::size_t>(row)).is_folder) {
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
    for (TreeRow& row : rows_) {
        row.path = row.path == old_file ? new_file : row.path; // Keeps it selected
    }
    if (checked_.erase(old_file) > 0) {
        checked_.insert(new_file);
    }
}

bool RecentPanel::has_song(const youtube::SongNames& wanted) const
{
    return std::any_of(table_.songs().begin(), table_.songs().end(), [&wanted](const Song& song) {
        const std::wstring title = tags::value_of(song.details, tags::Field::title);
        const youtube::SongNames names{title.empty() ? song.file.stem().wstring() : title,
                                       tags::value_of(song.details, tags::Field::artist)};
        return !song.is_missing && youtube::is_same_song(names, wanted);
    });
}

bool RecentPanel::has_artist(const std::wstring& artist) const
{
    return std::any_of(table_.songs().begin(), table_.songs().end(), [&artist](const Song& song) {
        return !song.is_missing && youtube::shares_artist(tags::value_of(song.details, tags::Field::artist), artist);
    });
}

void RecentPanel::play_selected()
{
    const std::optional<std::filesystem::path> song = selected();
    if (!song) {
        show_message(L"Choose a song to play first.");
        return;
    }
    play_order_.start(*song);
    play(*song);
}

void RecentPanel::play(const std::filesystem::path& song)
{
    if (GetCapture() == position_) {
        ReleaseCapture(); // Otherwise, letting go of the bar would move the new song.
    }
    try {
        playback_.open(song);
        show_playback();
    } catch (const std::exception& error) {
        playback_.close();
        show_playback();
        show_message(platform::to_wide(error.what()));
    }
}

// Carries on after a song ends, if loop or shuffle is on.
void RecentPanel::play_next()
{
    if (const std::optional<std::filesystem::path> next = play_order_.next(playback_.file(), playable_songs())) {
        move_on_to(*next);
    } else {
        show_playback();
    }
}

void RecentPanel::skip()
{
    if (const std::optional<std::filesystem::path> next = play_order_.skip(playback_.file(), playable_songs())) {
        move_on_to(*next);
    } else {
        show_message(play_order_.is_shuffled ? L"Every song has been played." : L"This is the last song.");
    }
}

// Goes back to the start of the song, or to the one before if it has only just started.
void RecentPanel::go_back()
{
    constexpr double just_started = 5; // Seconds
    const std::filesystem::path current = playback_.file();
    const std::optional<std::filesystem::path> previous =
        playback_.position() > just_started ? std::nullopt : play_order_.back(current, playable_songs());
    move_on_to(previous.value_or(current));
}

std::vector<std::filesystem::path> RecentPanel::playable_songs() const
{
    std::vector<std::filesystem::path> songs;
    for (const TreeRow& row : tree_) {
        if (!row.is_folder && !table_.songs()[row.song].is_missing) {
            songs.push_back(row.path);
        }
    }
    return songs;
}

void RecentPanel::move_on_to(const std::filesystem::path& song)
{
    const std::filesystem::path last = playback_.file();
    // The selection follows the music, unless the user has chosen something else.
    const int row = current_row();
    const bool is_following = row >= 0 && rows_.at(static_cast<std::size_t>(row)).path == last
                           && ListView_GetSelectedCount(list_) == 1;
    if (is_following && !is_renaming()) {
        ListView_SetItemState(list_, -1, 0, LVIS_SELECTED);
        select({song});
    }
    play(song);
}

void RecentPanel::change_loop()
{
    play_order_.loop = play_order_.loop == Loop::all ? Loop::off : static_cast<Loop>(static_cast<int>(play_order_.loop) + 1);
    show_play_order();
    save_play_settings({play_order_.loop, play_order_.is_shuffled});
}

void RecentPanel::change_shuffle()
{
    play_order_.is_shuffled = !play_order_.is_shuffled;
    play_order_.start(playback_.file());
    show_play_order();
    save_play_settings({play_order_.loop, play_order_.is_shuffled});
}

void RecentPanel::show_play_order()
{
    constexpr const wchar_t* loops[] = {L"\U0001f501 Off", L"\U0001f502 \U0001f3b5", L"\U0001f501 \U0001f4c1", L"\U0001f501 \U0001f30d"};
    SetWindowTextW(loop_, loops[static_cast<std::size_t>(play_order_.loop)]);
    SetWindowTextW(shuffle_, play_order_.is_shuffled ? L"\U0001f500" : L"\U0001f500 Off");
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
    // A song that is still opening may not count as playing yet.
    const bool is_opening = state == playback::State::paused && playback_.duration() <= 0;
    if (is_playing || is_opening) {
        SetTimer(panel_, playback_timer, playback_interval, nullptr);
    } else {
        KillTimer(panel_, playback_timer);
    }
    const std::wstring button = is_playing ? L"\u23f8" : L"\u25b6";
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
    EnableWindow(back_, state != playback::State::empty);
    EnableWindow(next_, state != playback::State::empty);
    if (GetCapture() != position_) { // Not while the user is dragging it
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
    if (code != TB_THUMBTRACK) { // While it is dragged, the song carries on.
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
        if (!is_filling_ && change.iItem >= 0 && ((change.uNewState ^ change.uOldState) & LVIS_STATEIMAGEMASK)) {
            on_check(static_cast<std::size_t>(change.iItem));
        }
        return 0;
    }
    case NM_CUSTOMDRAW:
        return draw_row(reinterpret_cast<const NMLVCUSTOMDRAW&>(message));
    case NM_CLICK:
        if (const NMITEMACTIVATE& click = reinterpret_cast<const NMITEMACTIVATE&>(message); is_arrow(click)) {
            open_or_close(static_cast<std::size_t>(click.iItem));
        }
        return 0;
    case NM_DBLCLK: {
        LVHITTESTINFO place{};
        place.pt = reinterpret_cast<const NMITEMACTIVATE&>(message).ptAction;
        ListView_HitTest(list_, &place);
        if (place.iItem < 0 || place.flags == LVHT_ONITEMSTATEICON) { // Not two quick clicks on a checkbox
            return 0;
        }
        if (rows_.at(static_cast<std::size_t>(place.iItem)).is_folder) {
            open_or_close(static_cast<std::size_t>(place.iItem)); // On the arrow, this is the second of two clicks.
        } else {
            play_selected();
        }
        return 0;
    }
    case LVN_KEYDOWN:
        if (const WORD key = reinterpret_cast<const NMLVKEYDOWN&>(message).wVKey; key == VK_F2) {
            start_rename();
        } else if (key == VK_DELETE) {
            remove(all_selected());
        } else if ((key == VK_LEFT || key == VK_RIGHT) && current_row() >= 0) {
            set_closed(static_cast<std::size_t>(current_row()), key == VK_LEFT);
        }
        return 0;
    case LVN_BEGINLABELEDITW: {
        const std::size_t row = static_cast<std::size_t>(reinterpret_cast<const NMLVDISPINFOW&>(message).item.iItem);
        if (row >= rows_.size() || rows_[row].is_folder) {
            return TRUE;
        }
        const bool can_rename = !table_.songs()[rows_[row].song].is_missing;
        if (can_rename) {
            renaming_ = rows_[row].path;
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
        } else if (LOWORD(first) == loop_id) {
            change_loop();
        } else if (LOWORD(first) == shuffle_id) {
            change_shuffle();
        } else if (LOWORD(first) == back_id) {
            go_back();
        } else if (LOWORD(first) == next_id) {
            skip();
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
        if (notice.code == NM_CUSTOMDRAW && notice.hwndFrom == loop_) {
            return draw_switch(reinterpret_cast<const NMCUSTOMDRAW&>(notice), play_order_.loop != Loop::off, L"\U0001f501");
        }
        if (notice.code == NM_CUSTOMDRAW && notice.hwndFrom == shuffle_) {
            return draw_switch(reinterpret_cast<const NMCUSTOMDRAW&>(notice), play_order_.is_shuffled, L"\U0001f500");
        }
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
        } else if (playback_.state() == playback::State::ended) {
            play_next();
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
