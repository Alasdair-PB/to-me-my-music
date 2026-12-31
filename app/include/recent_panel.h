#pragma once

#include "details_dialog.h"
#include "song_table.h"

#include "library/library.h"
#include "playback/playback.h"

#include <windows.h>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace to_me_my_music::app {

// Lists downloads and other music, plays and renames songs, and edits their details.
class RecentPanel {
public:
    RecentPanel();
    ~RecentPanel();
    RecentPanel(const RecentPanel&) = delete;
    RecentPanel& operator=(const RecentPanel&) = delete;

    void create(HWND parent);
    void set_font(HFONT font);
    void set_area(const RECT& area);

    void add(const std::filesystem::path& song);
    void refresh(); // Also notices files that have gone or come back
    void play_selected();

    bool has_list_focus() const { return GetFocus() == list_; }
    bool is_renaming() const; // Enter and Esc then belong to the name being typed

private:
    static LRESULT CALLBACK window_procedure(HWND handle, UINT message, WPARAM first, LPARAM second);
    LRESULT on_message(UINT message, WPARAM first, LPARAM second);
    LRESULT on_list_message(const NMHDR& message);
    void on_position_bar(int code);

    void create_columns();
    void fill_list();
    void show_cells(std::size_t row);
    void show_order();
    void load_details();

    int current_row() const; // -1 if nothing is selected
    std::optional<std::filesystem::path> selected() const;
    std::vector<std::filesystem::path> all_selected() const; // In the order shown
    std::vector<std::filesystem::path> all_checked() const;  // The same
    std::vector<std::filesystem::path> chosen() const;       // The checked songs, or the selected ones if none are
    void select(const std::vector<std::filesystem::path>& files);
    void check(const std::vector<std::filesystem::path>& files);
    void check_all(bool is_checked);
    void show_checked_count();
    void remove(const std::vector<std::filesystem::path>& files);
    void close_if_playing(const std::vector<std::filesystem::path>& files);
    void edit_details();
    void open_folder();
    std::optional<std::size_t> add_files(const std::vector<std::filesystem::path>& files);
    void apply(const DetailsEdit& edit, const std::vector<std::filesystem::path>& files);
    void start_rename();
    void rename(const std::filesystem::path& file, const std::wstring& name);
    void create_colours();
    LRESULT colour_control(HDC context) const;
    void play_or_pause();
    void show_playback();
    void show_message(const std::wstring& message);

    library::Library library_;
    playback::Playback playback_;
    SongTable table_;
    std::vector<std::filesystem::path> shown_; // The file on each row of the list
    HFONT font_ = nullptr;
    COLORREF colour_ = 0;
    HBRUSH background_ = nullptr;
    bool is_filling_ = false; // Many rows are changing, so the count of checked songs waits
    std::filesystem::path renaming_;
    bool is_moving_ = false; // The position bar is being used

    HWND panel_ = nullptr;
    HWND heading_ = nullptr;
    HWND list_ = nullptr;
    HWND play_ = nullptr;
    HWND rename_ = nullptr;
    HWND edit_ = nullptr;
    HWND open_ = nullptr;
    HWND remove_ = nullptr;
    HWND check_all_ = nullptr;
    HWND song_ = nullptr;
    HWND position_ = nullptr;
    HWND time_ = nullptr;
};

} // namespace to_me_my_music::app
