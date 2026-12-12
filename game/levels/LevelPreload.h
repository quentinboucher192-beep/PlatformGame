#pragma once

// 2.143 (docs/PERFORMANCE.md « Écrans sans à-coup »): a level's file read and parsed off the main thread before the
// scene that plays it opens (the coop lobby: the level chosen), handed to that scene. The scene takes it only when it
// is still what the content's file holds (the same file, its size and time of writing unchanged since it was read);
// otherwise it reads the file as before (ContentDatabase::loadLevel). The same file gives the same level, so a game
// played from a level read ahead plays exactly as one read on the spot.

#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <string>

#include "engine/core/Paths.h"
#include "game/levels/LevelData.h"

namespace cosmic {

class ContentDatabase;

struct PreloadedLevel {
    std::string id;
    fs::path path;  // the file read
    uintmax_t size = 0;
    fs::file_time_type written{};  // its size and time of writing, taken before it was read
    LevelData data;
};

/// A worker's reading of the file `path` of level `id` (nullptr when it cannot be read). Any thread.
std::shared_ptr<const PreloadedLevel> readPreloadedLevel(const std::string& id, const fs::path& path);

/// The level `id` of `content` as ContentDatabase::loadLevel reads it: `pre`'s when it is that level read from the file the
/// content names for it, unchanged since (`reused` then true); otherwise read here. Main thread.
std::optional<LevelData> loadLevelPreloaded(const ContentDatabase& content, const std::string& id, const PreloadedLevel* pre,
                                            std::string* error = nullptr, bool* reused = nullptr);

/// One level kept read ahead for a screen (the coop lobby): the one it wants, read by a worker (one reading at a time,
/// the latest wish read once the current reading ends).
class LevelPreloader {
public:
    explicit LevelPreloader(const ContentDatabase& content) : content_(content) {}
    ~LevelPreloader();  // waits for a reading under way
    LevelPreloader(const LevelPreloader&) = delete;
    LevelPreloader& operator=(const LevelPreloader&) = delete;

    /// Each frame: the level to have ready ("" : none). Takes a finished reading, starts the next one.
    void want(const std::string& id);
    /// The level `id` once read (nullptr while it is read, when it could not be, or when another one is wanted).
    std::shared_ptr<const PreloadedLevel> ready(const std::string& id) const;
    /// Forgets what was read (the content was read again: its files may have changed); `want` reads it again.
    void reset();
    /// Tests: waits for the reading under way (its result taken at the next want()).
    void settle();

private:
    const ContentDatabase& content_;
    std::string wanted_, reading_, failed_;
    std::future<std::shared_ptr<const PreloadedLevel>> job_;
    std::shared_ptr<const PreloadedLevel> done_;
};

}  // namespace cosmic
