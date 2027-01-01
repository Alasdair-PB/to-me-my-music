#pragma once

#include "conversion.h"
#include "progress_panel.h"
#include "song_queue.h"

#include "platform/files.h"
#include "player/player.h"
#include "youtube/names.h"

#include <windows.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <thread>

namespace to_me_my_music::app {

struct DownloadEvents {
    std::function<void(const std::wstring& text)> on_status;
    std::function<void()> on_stage; // is_busy or can_cancel may have changed
    std::function<void()> on_covered; // The page can't be used any more
    std::function<void(const std::filesystem::path& file)> on_saved;
    std::function<bool(const youtube::SongNames& song)> has_song; // Whether the user already has it
    std::function<bool(const std::wstring& artist)> has_artist; // Whether the user has any song by them
    std::function<void()> on_blocking_stopped; // Blocking adverts didn't work, so it is now off
    std::function<void(const std::wstring& skipped)> on_skipped; // At the end, if songs in a playlist were
};

// Converts a video, each video in a playlist, or songs like a video, using the page inside the window.
class Downloads {
public:
    // The window must call on_timer for WM_TIMER with timer_id, and on_save_finished for saved_message.
    static constexpr UINT_PTR timer_id = 1;
    static constexpr UINT saved_message = WM_APP + 1;

    Downloads(HWND window, HWND page, ProgressPanel& progress, DownloadEvents events);
    ~Downloads();

    void start_video(const std::string& video_id);
    void start_playlist(const std::string& playlist_id);
    // Starts with the video, in a new folder. Discovering leaves out artists that the user already has.
    void start_mix(const std::string& video_id, int songs, bool is_discovering);
    void cancel(); // Songs that are already saved are kept

    // From the next video to open. If blocking doesn't work, it turns itself off and the song carries on without it.
    void set_advert_blocking(bool is_on) { is_blocking_ = is_on; }

    bool is_busy() const { return stage_ != Stage::idle; }
    bool can_cancel() const;

    // Uncovers the page so that the user can click YouTube's Skip button. It is covered again afterwards.
    void let_user_skip();

    void set_page_size(int width, int height);
    void on_timer();
    void on_save_finished();

private:
    enum class Stage { idle, listing, opening, loading, saving };

    struct SaveResult {
        std::filesystem::path file; // Empty if it failed
        std::wstring problem;
    };

    template <typename Step>
    void attempt(Step step);

    void set_stage(Stage stage);
    void ensure_player();
    void start_queue();
    void open_next();
    void open_video();
    void stop_blocking(const std::wstring& reason);
    void start_listing(const std::wstring& message);
    void cover_page(const std::wstring& title);
    void uncover_if_stuck();
    void end_user_skip();
    void start_saving();
    void add_details(const std::filesystem::path& file);
    void fail(const std::wstring& reason);
    void go_on();
    void finish(const std::wstring& status);

    void on_video(const player::Video& video);
    std::wstring mix_problem(const youtube::SongNames& song, double duration) const; // Empty if it can be saved
    void on_sound(std::span<const std::uint8_t> data);
    void on_restart();
    void on_activity(player::Activity activity);
    void on_playlist(const player::Playlist& playlist);

    HWND window_;
    HWND page_;
    ProgressPanel& progress_;
    DownloadEvents events_;

    Stage stage_ = Stage::idle;
    bool is_covered_ = false;
    bool is_user_skipping_ = false;
    player::Activity activity_ = player::Activity::loading;
    bool is_stopping_ = false; // Once the current song is saved
    bool is_blocking_ = false;       // What the user chose
    bool is_page_blocking_ = false;  // Whether the current page was opened that way
    std::wstring blocked_problem_;   // Why the current song failed with adverts blocked, if it is being tried again
    std::wstring blocking_notice_;   // For the user, if blocking was turned off during this conversion
    ULONGLONG last_progress_ = 0;
    int page_width_ = 0;
    int page_height_ = 0;
    SongQueue queue_;
    std::optional<Conversion> conversion_;
    tags::Details details_; // For the current song
    youtube::SongNames names_; // The same
    std::thread saving_;
    SaveResult save_result_;

    platform::TemporaryFolder browser_folder_; // Deleted after the player, which comes later
    std::unique_ptr<player::Player> player_;
};

} // namespace to_me_my_music::app
