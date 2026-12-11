#pragma once

// Opening a file, a folder or a web page with the system (SDL_OpenURL), off the main thread.
//
// On Windows SDL_OpenURL is ShellExecuteW, which waits: for the file manager to start (5 to 19 s seen for a folder) or,
// for an installer, for the player to answer Windows' permission (UAC). Called by the main thread, it froze the game
// (« Le jeu ne répond plus depuis 5 s »). Here the call runs on a thread of its own (SDL initialises COM there for each
// call); the screen that asked polls its outcome each frame (poll()) and says « Ouverture… » meanwhile (pending()).

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace cosmic {

class UrlOpener {
public:
    /// What opens a URL (SDL_OpenURL by default): true when the system opened it, else false with its message in
    /// `error`. Runs on the opener's thread.
    using Backend = std::function<bool(const std::string& url, std::string* error)>;
    /// Tests: another backend (empty: SDL_OpenURL again). Taken by each open() when it starts.
    static void setBackend(Backend backend);

    UrlOpener() = default;
    /// Never waits: an opening under way ends on its own thread, its outcome dropped.
    ~UrlOpener() = default;
    UrlOpener(const UrlOpener&) = delete;
    UrlOpener& operator=(const UrlOpener&) = delete;

    /// Starts opening `url` on a thread of its own. False, nothing started, while another opening of this opener is
    /// under way; false too when no thread can be started (then poll() gives the failure at once).
    bool open(const std::string& url);
    /// An opening is under way (started, its outcome not taken yet by poll()).
    bool pending() const;
    /// Main thread, each frame: once the system answered, its outcome (true: opened), given once; then nothing until
    /// the next open(). nullopt while it is under way or when nothing was asked.
    std::optional<bool> poll();
    /// The system's message of the last failure (for the log), "" when none.
    std::string error() const;

    /// The file:// URL of a local folder or file (the forms SDL_OpenURL accepts on Windows and elsewhere).
    static std::string fileUrl(const std::filesystem::path& path);

    struct Shared;

private:
    std::shared_ptr<Shared> shared_;
    std::string error_;
};

}  // namespace cosmic
