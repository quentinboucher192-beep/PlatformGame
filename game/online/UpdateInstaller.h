#pragma once

#include <filesystem>
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "engine/core/UrlOpener.h"
#include "game/progression/NewsCenter.h"

namespace cosmic {

class OnlineService;

/// The installer of a newer version offered by Cosmic Online (NewsCenter item "update"):
/// downloaded on demand (straight to disk by the network thread: never held in memory), checked
/// against its announced SHA-256 off the main thread, then launched off the main thread too (Windows
/// asks the player's permission meanwhile). Shared by the main menu's alert and the Notifications
/// card, so that both show the same state.
class UpdateInstaller {
public:
    /// `Launching`: the installer was asked to start, the system has not answered yet (Windows' permission window).
    enum class State { Idle, Downloading, Checking, Ready, Launching, Failed };

    void init(OnlineService& online, NewsCenter& news, std::string currentVersion);

    /// The newest installer offered that is newer than this game, or nullptr.
    const NewsCenter::Item* offer() const;

    State state(const std::string& version) const;
    std::string error(const std::string& version) const;
    /// 2.63.8: bytes received so far and the expected size (0: unknown) of a download in progress.
    std::pair<size_t, int64_t> progress(const std::string& version) const;
    std::filesystem::path file(const std::string& version) const;

    /// Downloads the installer of `it` (no-op while one is under way). `launchWhenReady`: the
    /// caller wants it run as soon as it is checked (see takeLaunch).
    void download(const NewsCenter::Item& it, bool launchWhenReady);

    /// Every frame: picks up the result of the SHA-256 check and of a launch.
    void update();

    /// True once (then false) when an installer asked with `launchWhenReady` is ready.
    bool takeLaunch(std::string* version);

    /// Starts the installer (Windows: runs it, after the player's permission; elsewhere its folder opens) on a thread
    /// of its own: the state is Launching until the system answered. False when nothing started (not Ready, another
    /// launch under way). Once it started, takeLaunched() tells the main loop to close the game; when it could not,
    /// the state is Ready again and error() says where the file is.
    bool launch(const std::string& version);
    /// True once (then false) when a launch succeeded: the game closes.
    bool takeLaunched();
    /// What the player should do while Launching (« Autorisez l'installation dans la fenêtre de Windows… »).
    static const char* launchingText();

private:
    struct Check {
        std::mutex m;
        bool done = false;
        bool ok = false;
        std::string error;
    };
    void checkDownload(const std::string& version, const std::string& sha, const std::filesystem::path& downloaded);
    OnlineService* online_ = nullptr;
    NewsCenter* news_ = nullptr;
    std::string current_;
    std::map<std::string, State> states_;
    std::map<std::string, std::string> errors_;
    std::map<std::string, std::shared_ptr<Check>> checks_;
    std::map<std::string, std::shared_ptr<std::atomic<size_t>>> received_;
    std::map<std::string, int64_t> sizes_;
    std::string launchWhenReady_, launchNow_;
    UrlOpener opener_;          // the installer's start (Windows: ShellExecute, which waits for the permission)
    std::string launching_;     // the version being started
    bool launched_ = false;     // started: the game closes (takeLaunched)
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
};

}  // namespace cosmic
