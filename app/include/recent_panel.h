#pragma once

#include "details_dialog.h"
#include "play_order.h"
#include "song_table.h"
#include "song_tree.h"

#include "library/library.h"
#include "playback/playback.h"
#include "youtube/names.h"

#include <windows.h>
#include <commctrl.h>

#include <filesystem>
#include <optional>
#include <set>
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

    // Whether the list has a file with this title and artist.
    bool has_song(const youtube::SongNames& wanted) const;
    bool has_artist(const std::wstring& artist) const;
    bool has_list_focus() const { return GetFocus() == list_; }
    bool is_renaming() const; // Enter and Esc then belong to the name being typed

private:
    static LRESULT CALLBACK window_procedure(HWND handle, UINT message, WPARAM first, LPARAM second);
    LRESULT on_message(UINT message, WPARAM first, LPARAM second);
    LRESULT on_list_message(const NMHDR& message);
    LRESULT draw_switch(const NMCUSTOMDRAW& drawing, bool is_on, const wchar_t* symbol) const;
    LRESULT draw_row(const NMLVCUSTOMDRAW& drawing) const;
    void on_position_bar(int code);

    void create_columns();
    void fill_list();
    void show_cells(std::size_t row);
    void show_order();
    void load_details();

    int current_row() const; // -1 if nothing is selected
    std::optional<std::filesystem::path> selected() const; // A folder's first song, if that is what is selected
    std::vector<std::filesystem::path> all_selected() const; // In the order shown
    std::vector<std::filesystem::path> all_checked() const;  // The same
    std::vector<std::filesystem::path> chosen() const;       // The checked songs, or the selected ones if none are
    void select(const std::vector<std::filesystem::path>& files);
    void on_check(std::size_t row);
    void show_checks();
    void open_or_close(std::size_t row);
    void set_closed(std::size_t row, bool is_closed);
    bool is_arrow(const NMITEMACTIVATE& click) const;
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
    void play(const std::filesystem::path& song);
    void play_next();
    void skip();
    void go_back();
    void move_on_to(const std::filesystem::path& song);
    std::vector<std::filesystem::path> playable_songs() const; // In the order shown
    void play_or_pause();
    void change_loop();
    void change_shuffle();
    void show_play_order();
    void show_playback();
    void show_message(const std::wstring& message);

    library::Library library_;
    playback::Playback playback_;
    SongTable table_;
    std::vector<TreeRow> tree_; // Every folder and song
    std::vector<TreeRow> rows_; // The ones on the list, which leaves out what is in closed folders
    std::set<std::filesystem::path> closed_;  // Folders
    std::set<std::filesystem::path> checked_; // Songs, including any in closed folders
    PlayOrder play_order_;
    HFONT font_ = nullptr;
    HFONT folder_font_ = nullptr;
    HFONT symbol_font_ = nullptr; // For the buttons with symbols on
    COLORREF colour_ = 0;
    HBRUSH background_ = nullptr;
    bool is_filling_ = false; // Many rows are changing, so the count of checked songs waits
    std::filesystem::path renaming_;

    HWND panel_ = nullptr;
    HWND heading_ = nullptr;
    HWND list_ = nullptr;
    HWND play_ = nullptr;
    HWND loop_ = nullptr;
    HWND shuffle_ = nullptr;
    HWND edit_ = nullptr;
    HWND open_ = nullptr;
    HWND remove_ = nullptr;
    HWND check_all_ = nullptr;
    HWND song_ = nullptr;
    HWND back_ = nullptr;
    HWND next_ = nullptr;
    HWND position_ = nullptr;
    HWND time_ = nullptr;
};

} // namespace to_me_my_music::app
