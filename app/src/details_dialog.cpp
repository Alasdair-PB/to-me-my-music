#include "details_dialog.h"

#include "controls.h"

#include <commctrl.h>

#include <algorithm>
#include <cwctype>
#include <format>
#include <map>
#include <string>
#include <utility>

namespace to_me_my_music::app {
namespace {

constexpr int number_id = 401;
constexpr int row_height = 34;
constexpr int example_height = 24;
constexpr int shared_id = 402;
constexpr int box_left = 124;

struct Row {
    tags::Field field;
    const wchar_t* label;
    bool is_number;
};

constexpr Row rows[] = {
    {tags::Field::title, L"&Title", false},
    {tags::Field::artist, L"&Artist", false},
    {tags::Field::album, L"Al&bum", false},
    {tags::Field::album_artist, L"Album a&rtist", false},
    {tags::Field::track, L"Trac&k number", true},
    {tags::Field::year, L"&Year", true},
    {tags::Field::genre, L"&Genre", false},
};

// The text that several names start and end with, which can be changed in all of them at once
struct SharedText {
    std::vector<std::wstring> names;
    std::size_t start = 0; // Lengths
    std::size_t end = 0;
    HWND start_box = nullptr;
    HWND end_box = nullptr;
    HWND example = nullptr;
};

struct Dialog {
    const std::vector<tags::Details>& songs;
    const std::vector<std::wstring>& file_names;
    HFONT font;
    int right; // Where the boxes end
    HWND file_box = nullptr; // For one song
    SharedText shared_file{}; // For several
    SharedText shared_title{};
    std::map<tags::Field, HWND> boxes{};
    HWND number = nullptr;
    DetailsEdit edit{};
};

bool is_same_in_all(const std::vector<tags::Details>& songs, tags::Field field)
{
    return std::all_of(songs.begin(), songs.end(), [&](const tags::Details& details) {
        return tags::value_of(details, field) == tags::value_of(songs.front(), field);
    });
}

// Whether a name can be split here without cutting a word or a character in two
bool is_word_edge(const std::wstring& name, std::size_t place)
{
    if (place == 0 || place >= name.size()) {
        return true;
    }
    constexpr wchar_t first_unspaced = 0x2e80; // Chinese and Japanese don't put spaces between words.
    const auto is_in_word = [](wchar_t letter) { return letter < first_unspaced && std::iswalnum(letter); };
    return !IS_LOW_SURROGATE(name[place]) && !(is_in_word(name[place - 1]) && is_in_word(name[place]));
}

// Names often differ only in their capitals, such as "Battle Theme" and "Battle theme".
bool is_same_letter(wchar_t first, wchar_t second)
{
    return CompareStringOrdinal(&first, 1, &second, 1, TRUE) == CSTR_EQUAL;
}

SharedText find_shared(std::vector<std::wstring> names)
{
    SharedText shared;
    const std::wstring& first = names.front();
    std::size_t shortest = first.size();
    shared.start = first.size();
    shared.end = first.size();
    for (const std::wstring& name : names) {
        shortest = std::min(shortest, name.size());
        const auto start = std::mismatch(first.begin(), first.end(), name.begin(), name.end(), is_same_letter).first;
        const auto end = std::mismatch(first.rbegin(), first.rend(), name.rbegin(), name.rend(), is_same_letter).first;
        shared.start = std::min(shared.start, static_cast<std::size_t>(start - first.begin()));
        shared.end = std::min(shared.end, static_cast<std::size_t>(end - first.rbegin()));
    }
    const auto cuts_a_word = [&names](auto place_in) {
        return std::any_of(names.begin(), names.end(),
                           [&](const std::wstring& name) { return !is_word_edge(name, place_in(name)); });
    };
    while (shared.start > 0 && cuts_a_word([&](const std::wstring&) { return shared.start; })) {
        --shared.start;
    }
    shared.end = std::min(shared.end, shortest - shared.start); // The same text can't be in both.
    while (shared.end > 0 && cuts_a_word([&](const std::wstring& name) { return name.size() - shared.end; })) {
        --shared.end;
    }
    // A space or two alone isn't worth showing.
    const auto is_blank = [&first](std::size_t place, std::size_t length) {
        return first.substr(place, length).find_first_not_of(L' ') == std::wstring::npos;
    };
    shared.start = is_blank(0, shared.start) ? 0 : shared.start;
    shared.end = is_blank(first.size() - shared.end, shared.end) ? 0 : shared.end;
    shared.names = std::move(names);
    return shared;
}

std::wstring without_outer_spaces(const std::wstring& text)
{
    const std::size_t first = text.find_first_not_of(L' ');
    return first == std::wstring::npos ? L"" : text.substr(first, text.find_last_not_of(L' ') - first + 1);
}

bool is_changed(HWND box)
{
    return SendMessageW(box, EM_GETMODIFY, 0, 0) != 0;
}

// A name with the shared text that was changed in the boxes. Otherwise, it keeps its own capitals.
std::wstring new_name(const SharedText& shared, const std::wstring& name)
{
    const std::wstring start = is_changed(shared.start_box) ? text_of(shared.start_box) : name.substr(0, shared.start);
    const std::wstring end = is_changed(shared.end_box) ? text_of(shared.end_box) : name.substr(name.size() - shared.end);
    return without_outer_spaces(start + name.substr(shared.start, name.size() - shared.start - shared.end) + end);
}

std::vector<std::wstring> changed_names(const SharedText& shared)
{
    std::vector<std::wstring> names;
    if (is_changed(shared.start_box) || is_changed(shared.end_box)) {
        for (const std::wstring& name : shared.names) {
            names.push_back(new_name(shared, name));
        }
    }
    return names;
}

void show_example(const SharedText& shared)
{
    if (shared.example) {
        SetWindowTextW(shared.example, (L"First song: " + new_name(shared, shared.names.front())).c_str());
    }
}

HWND add_control(HWND window, const Dialog& dialog, const wchar_t* type, const wchar_t* text, DWORD style, const RECT& area,
                 int id = 0)
{
    const HWND control = create_control(window, type, text, style, id);
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(dialog.font), TRUE);
    MoveWindow(control, scaled(window, area.left), scaled(window, area.top), scaled(window, area.right - area.left),
               scaled(window, area.bottom - area.top), TRUE);
    return control;
}

HWND add_box(HWND window, const Dialog& dialog, const wchar_t* label, const std::wstring& text, DWORD style, int top)
{
    add_control(window, dialog, L"STATIC", label, 0, {16, top + 4, 116, top + 24});
    return add_control(window, dialog, L"EDIT", text.c_str(), WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL | style,
                       {box_left, top, dialog.right, top + 24});
}

// Two boxes, for what the names start and end with, and how the first name will look
int add_shared_row(HWND window, const Dialog& dialog, SharedText& shared, const wchar_t* label, int top)
{
    constexpr int gap = 20;
    const int width = (dialog.right - box_left - gap) / 2;
    const std::wstring& name = shared.names.front();
    const bool is_any = shared.start > 0 || shared.end > 0;
    const DWORD style = WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL;
    add_control(window, dialog, L"STATIC", label, 0, {16, top + 4, 116, top + 24});
    shared.start_box = add_control(window, dialog, L"EDIT", is_any ? name.substr(0, shared.start).c_str() : L"(nothing shared)",
                                   style, {box_left, top, box_left + width, top + 24}, shared_id);
    add_control(window, dialog, L"STATIC", L"\u2026", SS_CENTER, {box_left + width, top + 4, box_left + width + gap, top + 24});
    shared.end_box = add_control(window, dialog, L"EDIT", name.substr(name.size() - shared.end).c_str(), style,
                                 {dialog.right - width, top, dialog.right, top + 24}, shared_id);
    EnableWindow(shared.start_box, shared.start > 0);
    EnableWindow(shared.end_box, shared.end > 0);
    if (!is_any) {
        return top + row_height;
    }
    shared.example = add_control(window, dialog, L"STATIC", L"", SS_NOPREFIX | SS_ENDELLIPSIS,
                                 {box_left, top + 28, dialog.right, top + 48});
    show_example(shared);
    return top + row_height + example_height;
}

HWND add_row(HWND window, const Dialog& dialog, const Row& row, int top)
{
    const bool is_same = is_same_in_all(dialog.songs, row.field);
    const std::wstring text = is_same ? tags::value_of(dialog.songs.front(), row.field) : L"";
    const HWND box = add_box(window, dialog, row.label, text, row.is_number ? ES_NUMBER : 0, top);
    if (!is_same) {
        Edit_SetCueBannerTextFocused(box, L"(multiple values)", TRUE);
    }
    return box;
}

// Sizes the dialog for its contents, in the middle of the window it belongs to.
void place(HWND window, int width, int height)
{
    RECT area{0, 0, scaled(window, width), scaled(window, height)};
    AdjustWindowRectExForDpi(&area, static_cast<DWORD>(GetWindowLongPtrW(window, GWL_STYLE)), FALSE,
                             static_cast<DWORD>(GetWindowLongPtrW(window, GWL_EXSTYLE)), GetDpiForWindow(window));
    RECT owner{};
    GetWindowRect(GetWindow(window, GW_OWNER), &owner);
    const int full_width = area.right - area.left;
    const int full_height = area.bottom - area.top;
    SetWindowPos(window, nullptr, (owner.left + owner.right - full_width) / 2, (owner.top + owner.bottom - full_height) / 2,
                 full_width, full_height, SWP_NOZORDER | SWP_NOACTIVATE);
}

void create_contents(HWND window, Dialog& dialog)
{
    const bool is_several = dialog.songs.size() > 1;
    SetWindowTextW(window, is_several ? std::format(L"Edit details of {} songs", dialog.songs.size()).c_str()
                                      : L"Edit details");
    int top = 16;
    if (is_several) {
        std::vector<std::wstring> titles;
        for (const tags::Details& details : dialog.songs) {
            titles.push_back(tags::value_of(details, tags::Field::title));
        }
        dialog.shared_file = find_shared(dialog.file_names);
        dialog.shared_title = find_shared(std::move(titles));
        top = add_shared_row(window, dialog, dialog.shared_file, L"&File names", top);
        top = add_shared_row(window, dialog, dialog.shared_title, L"&Titles", top);
    } else {
        dialog.file_box = add_box(window, dialog, L"&File name", dialog.file_names.front(), 0, top);
        top += row_height;
    }
    for (const Row& row : rows) {
        if (is_several && row.field == tags::Field::title) {
            continue;
        }
        dialog.boxes[row.field] = add_row(window, dialog, row, top);
        top += row_height;
    }
    if (is_several) {
        dialog.number = add_control(window, dialog, L"BUTTON", L"&Number tracks in the order listed, starting at 1",
                                    WS_TABSTOP | BS_AUTOCHECKBOX, {box_left, top, dialog.right, top + 24}, number_id);
        add_control(window, dialog, L"STATIC", L"Only the boxes you change are saved.", SS_NOPREFIX,
                    {box_left, top + 30, dialog.right, top + 50});
        top += 60;
    }
    add_control(window, dialog, L"BUTTON", L"&Save", WS_TABSTOP | BS_DEFPUSHBUTTON, {dialog.right - 180, top + 6, dialog.right - 94, top + 34}, IDOK);
    add_control(window, dialog, L"BUTTON", L"Cancel", WS_TABSTOP, {dialog.right - 86, top + 6, dialog.right, top + 34}, IDCANCEL);
    place(window, dialog.right + 16, top + 50);
    SetFocus(is_several ? dialog.boxes[tags::Field::artist] : dialog.file_box);
}

DetailsEdit read_edit(const Dialog& dialog)
{
    DetailsEdit edit;
    for (const auto& [field, box] : dialog.boxes) {
        if (SendMessageW(box, EM_GETMODIFY, 0, 0)) {
            edit.changes[field] = text_of(box);
        }
    }
    if (!dialog.file_box) {
        edit.file_names = changed_names(dialog.shared_file);
        edit.titles = changed_names(dialog.shared_title);
    } else if (SendMessageW(dialog.file_box, EM_GETMODIFY, 0, 0)) {
        edit.file_names = {text_of(dialog.file_box)};
    }
    edit.number_in_order = dialog.number && SendMessageW(dialog.number, BM_GETCHECK, 0, 0) == BST_CHECKED;
    return edit;
}

INT_PTR CALLBACK dialog_procedure(HWND window, UINT message, WPARAM first, LPARAM second)
{
    if (message == WM_INITDIALOG) {
        SetWindowLongPtrW(window, DWLP_USER, second);
        create_contents(window, *reinterpret_cast<Dialog*>(second));
        return FALSE; // The focus is already set.
    }
    Dialog* const dialog = reinterpret_cast<Dialog*>(GetWindowLongPtrW(window, DWLP_USER));
    if (!dialog || message != WM_COMMAND) {
        return FALSE;
    }
    switch (LOWORD(first)) {
    case IDOK:
        dialog->edit = read_edit(*dialog);
        EndDialog(window, IDOK);
        return TRUE;
    case IDCANCEL:
        EndDialog(window, IDCANCEL);
        return TRUE;
    case number_id:
        EnableWindow(dialog->boxes[tags::Field::track], SendMessageW(dialog->number, BM_GETCHECK, 0, 0) != BST_CHECKED);
        return TRUE;
    case shared_id:
        if (HIWORD(first) == EN_CHANGE) {
            show_example(dialog->shared_file);
            show_example(dialog->shared_title);
        }
        return TRUE;
    default:
        return FALSE;
    }
}

} // namespace

std::optional<DetailsEdit> ask_for_details(HWND owner, HFONT font, const std::vector<tags::Details>& songs,
                                           const std::vector<std::wstring>& file_names)
{
    // An empty dialog. Its contents are created when it opens.
    struct alignas(DWORD) Template {
        DLGTEMPLATE dialog{};
        WORD menu = 0;
        WORD type = 0;
        WORD title = 0;
    };
    Template empty;
    empty.dialog.style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME;
    Dialog dialog{.songs = songs, .file_names = file_names, .font = font, .right = songs.size() > 1 ? 604 : 444};
    const INT_PTR answer = DialogBoxIndirectParamW(GetModuleHandleW(nullptr), &empty.dialog, GetAncestor(owner, GA_ROOT),
                                                   dialog_procedure, reinterpret_cast<LPARAM>(&dialog));
    return answer == IDOK ? std::optional(dialog.edit) : std::nullopt;
}

} // namespace to_me_my_music::app
