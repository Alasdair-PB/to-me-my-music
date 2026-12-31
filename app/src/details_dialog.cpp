#include "details_dialog.h"

#include "controls.h"

#include <commctrl.h>

#include <algorithm>
#include <format>
#include <map>
#include <string>

namespace to_me_my_music::app {
namespace {

constexpr int number_id = 401;
constexpr int row_height = 34;
constexpr wchar_t locked_text[] = L"(one song at a time)";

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

struct Dialog {
    const std::vector<tags::Details>& songs;
    const std::wstring& file_name;
    HFONT font;
    HWND file_box = nullptr;
    std::map<tags::Field, HWND> boxes;
    HWND number = nullptr;
    DetailsEdit edit;
};

bool is_same_in_all(const std::vector<tags::Details>& songs, tags::Field field)
{
    return std::all_of(songs.begin(), songs.end(), [&](const tags::Details& details) {
        return tags::value_of(details, field) == tags::value_of(songs.front(), field);
    });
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
                       {124, top, 444, top + 24});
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

void lock(HWND box)
{
    SetWindowTextW(box, locked_text);
    EnableWindow(box, FALSE);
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
    dialog.file_box = add_box(window, dialog, L"&File name", dialog.file_name, 0, top);
    top += row_height;
    for (const Row& row : rows) {
        dialog.boxes[row.field] = add_row(window, dialog, row, top);
        top += row_height;
    }
    if (is_several) {
        lock(dialog.file_box);
        lock(dialog.boxes[tags::Field::title]);
        dialog.number = add_control(window, dialog, L"BUTTON", L"&Number tracks in the order listed, starting at 1",
                                    WS_TABSTOP | BS_AUTOCHECKBOX, {124, top, 444, top + 24}, number_id);
        add_control(window, dialog, L"STATIC", L"Only the boxes you change are saved.", SS_NOPREFIX,
                    {124, top + 30, 444, top + 50});
        top += 60;
    }
    add_control(window, dialog, L"BUTTON", L"&Save", WS_TABSTOP | BS_DEFPUSHBUTTON, {264, top + 6, 350, top + 34}, IDOK);
    add_control(window, dialog, L"BUTTON", L"Cancel", WS_TABSTOP, {358, top + 6, 444, top + 34}, IDCANCEL);
    place(window, 460, top + 50);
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
    if (SendMessageW(dialog.file_box, EM_GETMODIFY, 0, 0)) {
        edit.file_name = text_of(dialog.file_box);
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
    default:
        return FALSE;
    }
}

} // namespace

std::optional<DetailsEdit> ask_for_details(HWND owner, HFONT font, const std::vector<tags::Details>& songs,
                                           const std::wstring& file_name)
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
    Dialog dialog{songs, file_name, font, nullptr, {}, nullptr, {}};
    const INT_PTR answer = DialogBoxIndirectParamW(GetModuleHandleW(nullptr), &empty.dialog, GetAncestor(owner, GA_ROOT),
                                                   dialog_procedure, reinterpret_cast<LPARAM>(&dialog));
    return answer == IDOK ? std::optional(dialog.edit) : std::nullopt;
}

} // namespace to_me_my_music::app
