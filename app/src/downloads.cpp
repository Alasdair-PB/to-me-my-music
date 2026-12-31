#include "downloads.h"

#include "platform/text_encoding.h"
#include "tags/tags.h"
#include "youtube/link.h"

#include <exception>
#include <utility>

namespace to_me_my_music::app {

Downloads::Downloads(HWND window, HWND page, ProgressPanel& progress, DownloadEvents events)
    : window_(window), page_(page), progress_(progress), events_(std::move(events))
{
}

Downloads::~Downloads()
{
    if (saving_.joinable()) {
        saving_.join(); // Finishes the MP3 first.
    }
}

// Runs one step of a conversion. If it fails, so does the song.
template <typename Step>
void Downloads::attempt(Step step)
{
    try {
        step();
    } catch (const std::exception& error) {
        fail(platform::to_wide(error.what()));
    }
}

void Downloads::start_video(const std::string& video_id)
{
    queue_ = {};
    queue_.videos = {video_id};
    queue_.folder = platform::music_folder();
    open_next();
}

void Downloads::start_playlist(const std::string& playlist_id)
{
    queue_ = {};
    set_stage(Stage::listing);
    events_.on_status(L"Reading the playlist. If YouTube asks about cookies, choose an answer below.");
    attempt([&] {
        ensure_player();
        player_->open(youtube::playlist_page(playlist_id));
    });
}

void Downloads::cancel()
{
    if (stage_ == Stage::saving) {
        is_stopping_ = true;
        events_.on_stage();
    } else {
        finish(queue_.is_playlist ? L"Cancelled. " + summary(queue_) : L"Cancelled.");
    }
}

bool Downloads::can_cancel() const
{
    return stage_ != Stage::saving || (queue_.is_playlist && !is_stopping_);
}

void Downloads::set_page_size(int width, int height)
{
    page_width_ = width;
    page_height_ = height;
    if (player_) {
        player_->set_size(width, height);
    }
}

void Downloads::set_stage(Stage stage)
{
    stage_ = stage;
    events_.on_stage();
}

// Made when first needed, then used again.
void Downloads::ensure_player()
{
    if (player_) {
        return;
    }
    player::Events events;
    events.on_video = [this](const std::wstring& title, const std::wstring& channel, double duration) {
        on_video(title, channel, duration);
    };
    events.on_sound = [this](std::span<const std::uint8_t> data) { on_sound(data); };
    events.on_restart = [this] { on_restart(); };
    events.on_activity = [this](player::Activity activity) { on_activity(activity); };
    events.on_playlist = [this](const player::Playlist& playlist) { on_playlist(playlist); };
    events.on_failed = [this](const std::string& reason) {
        if (stage_ != Stage::idle && stage_ != Stage::saving) {
            fail(platform::to_wide(reason));
        }
    };
    player_ = std::make_unique<player::Player>(page_, browser_folder_.path(), std::move(events));
    player_->set_size(page_width_, page_height_);
}

void Downloads::open_next()
{
    constexpr UINT interval = 1000; // Milliseconds
    set_stage(Stage::opening);
    last_progress_ = GetTickCount64();
    SetTimer(window_, timer_id, interval, nullptr);
    if (is_covered_) {
        progress_.show(heading(queue_, L""));
    }
    on_activity(player::Activity::loading);
    attempt([&] {
        ensure_player();
        player_->open(youtube::watch_page(queue_.videos[queue_.position]));
    });
}

// Sound is arriving, so nothing more is needed from the page. It stays covered for the rest of a playlist.
void Downloads::cover_page()
{
    if (is_covered_) {
        return;
    }
    is_covered_ = true;
    progress_.show(heading(queue_, conversion_->title()));
    events_.on_covered();
    EnableWindow(page_, FALSE);
    events_.on_status(L"");
}

void Downloads::let_user_skip()
{
    if (!is_covered_ || activity_ != player::Activity::skippable_advert) {
        return;
    }
    is_user_skipping_ = true;
    EnableWindow(page_, TRUE);
    progress_.hide();
    player_->focus();
    events_.on_status(L"Choose Skip in the video. The page will be covered again afterwards.");
}

void Downloads::end_user_skip()
{
    if (!is_user_skipping_) {
        return;
    }
    is_user_skipping_ = false;
    progress_.reveal();
    events_.on_covered();
    EnableWindow(page_, FALSE);
    events_.on_status(L"");
}

void Downloads::start_saving()
{
    end_user_skip();
    set_stage(Stage::saving);
    progress_.set_saving();
    player_->close_page();
    saving_ = std::thread([this, folder = queue_.folder, start = name_start(queue_)] {
        try {
            save_result_ = {conversion_->save(folder, start), L""};
        } catch (const std::exception& error) {
            save_result_ = {{}, platform::to_wide(error.what())};
        }
        PostMessageW(window_, saved_message, 0, 0);
    });
}

// The song is kept even if this fails.
void Downloads::add_details(const std::filesystem::path& file)
{
    try {
        tags::write(file, details_);
    } catch (const std::exception&) {
        ++queue_.without_details;
    }
}

void Downloads::on_save_finished()
{
    saving_.join();
    if (save_result_.file.empty()) {
        fail(save_result_.problem);
        return;
    }
    add_details(save_result_.file);
    mark_saved(queue_);
    events_.on_saved(save_result_.file);
    if (queue_.is_playlist) {
        go_on();
    } else {
        const std::wstring note = queue_.without_details > 0 ? L" The artist and other details couldn't be added." : L"";
        finish(L"Saved: " + save_result_.file.wstring() + L" (loaded in " + progress_.time_taken() + L")" + note);
    }
}

void Downloads::fail(const std::wstring& reason)
{
    if (!queue_.is_playlist) {
        finish(reason);
        return;
    }
    mark_skipped(queue_, conversion_ ? conversion_->title() : L"", reason);
    go_on();
}

// Moves to the playlist's next song, unless it should stop.
void Downloads::go_on()
{
    conversion_.reset();
    if (is_finished(queue_)) {
        finish(summary(queue_));
    } else if (is_stopping_) {
        finish(L"Cancelled. " + summary(queue_));
    } else if (is_failing(queue_)) {
        finish(L"Stopped, because several songs in a row failed. " + summary(queue_));
    } else {
        open_next();
    }
}

void Downloads::finish(const std::wstring& status)
{
    KillTimer(window_, timer_id);
    conversion_.reset();
    if (player_) {
        player_->close_page();
    }
    progress_.hide();
    EnableWindow(page_, TRUE);
    is_covered_ = false;
    is_user_skipping_ = false;
    is_stopping_ = false;
    set_stage(Stage::idle);
    events_.on_status(status);
    if (const std::wstring skipped = skipped_report(queue_); !skipped.empty()) {
        events_.on_skipped(skipped);
    }
}

void Downloads::on_playlist(const player::Playlist& playlist)
{
    if (stage_ != Stage::listing) {
        return;
    }
    const std::wstring name = platform::as_file_name(playlist.title);
    queue_.videos = playlist.videos;
    queue_.listed = playlist.listed;
    queue_.playlist = playlist.title;
    queue_.is_playlist = true;
    queue_.folder = platform::music_folder() / (name.empty() ? L"YouTube playlist" : name);
    open_next();
}

void Downloads::on_video(const std::wstring& title, const std::wstring& channel, double duration)
{
    if (stage_ != Stage::opening) {
        return;
    }
    conversion_.emplace(title, duration);
    details_ = details_for(queue_, title, channel);
    last_progress_ = GetTickCount64();
    progress_.set_title(heading(queue_, title));
}

void Downloads::on_sound(std::span<const std::uint8_t> data)
{
    if (!conversion_ || stage_ == Stage::saving) {
        return;
    }
    attempt([&] {
        const double before = conversion_->loaded();
        conversion_->add(data);
        const double loaded = conversion_->loaded();
        if (loaded <= before) {
            return;
        }
        last_progress_ = GetTickCount64();
        if (stage_ == Stage::opening) {
            cover_page();
            set_stage(Stage::loading);
        }
        progress_.set_progress(loaded, conversion_->duration());
        player_->set_loaded(loaded);
        if (conversion_->is_complete()) {
            start_saving();
        }
    });
}

void Downloads::on_restart()
{
    if (conversion_ && stage_ != Stage::saving) {
        conversion_->restart();
    }
}

void Downloads::on_activity(player::Activity activity)
{
    if (stage_ != Stage::opening && stage_ != Stage::loading) {
        return;
    }
    activity_ = activity;
    const bool is_advert = activity != player::Activity::loading;
    const bool can_skip = activity == player::Activity::skippable_advert;
    if (!can_skip) {
        end_user_skip();
    }
    last_progress_ = GetTickCount64(); // Start waiting afresh.
    if (is_covered_) {
        progress_.set_advert(is_advert, can_skip);
    } else {
        events_.on_status(is_advert ? L"Waiting for an advert to finish..."
                                    : L"Opening the video. If YouTube asks about cookies, choose an answer below.");
    }
}

void Downloads::on_timer()
{
    constexpr ULONGLONG longest_wait = 60000;
    if (stage_ != Stage::opening && stage_ != Stage::loading) {
        return;
    }
    progress_.update_timer();
    // A single video can wait for as long as someone takes to answer YouTube's questions.
    const bool can_give_up = conversion_ || queue_.is_playlist;
    if (activity_ != player::Activity::loading) {
        last_progress_ = GetTickCount64();
    } else if (can_give_up && GetTickCount64() - last_progress_ > longest_wait) {
        fail(L"YouTube stopped sending sound, so this video couldn't be converted.");
    }
}

} // namespace to_me_my_music::app
