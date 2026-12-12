#include "game/levels/LevelPreload.h"

#include <system_error>

#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Tasks.h"
#include "engine/core/WorkerResult.h"
#include "game/content/ContentDatabase.h"

namespace cosmic {

std::shared_ptr<const PreloadedLevel> readPreloadedLevel(const std::string& id, const fs::path& path) {
    auto p = std::make_shared<PreloadedLevel>();
    std::error_code ec;
    // Taken before the reading: a file changed while it is read has another time of writing, never taken for this one.
    p->size = fs::file_size(path, ec);
    if (ec) return nullptr;
    p->written = fs::last_write_time(path, ec);
    if (ec) return nullptr;
    // As ContentDatabase::loadLevel reads it.
    auto j = FileUtil::loadJson(path);
    if (!j) return nullptr;
    auto d = LevelData::fromJson(*j);
    if (!d) return nullptr;
    p->id = id;
    p->path = path;
    p->data = std::move(*d);
    return p;
}

std::optional<LevelData> loadLevelPreloaded(const ContentDatabase& content, const std::string& id, const PreloadedLevel* pre,
                                            std::string* error, bool* reused) {
    if (reused) *reused = false;
    if (pre && pre->id == id)
        if (const LevelEntry* e = content.level(id); e && e->path == pre->path) {
            std::error_code ec1, ec2;
            const uintmax_t size = fs::file_size(e->path, ec1);
            const fs::file_time_type written = fs::last_write_time(e->path, ec2);
            if (!ec1 && !ec2 && size == pre->size && written == pre->written) {
                if (reused) *reused = true;
                return pre->data;
            }
        }
    return content.loadLevel(id, error);
}

LevelPreloader::~LevelPreloader() { settle(); }

void LevelPreloader::settle() {
    if (job_.valid()) job_.wait();
}

void LevelPreloader::reset() {
    done_.reset();
    wanted_.clear();
    failed_.clear();
    reading_.clear();  // a reading under way is dropped when it ends (the files may have changed meanwhile)
}

void LevelPreloader::want(const std::string& id) {
    if (job_.valid() && job_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        auto got = takeIfReady(job_, "Lecture du niveau choisi");
        std::shared_ptr<const PreloadedLevel> read = got ? *got : nullptr;
        if (reading_.empty()) {
            // dropped by reset()
        } else if (read && read->id == reading_) {
            done_ = std::move(read);
        } else {
            failed_ = reading_;  // not read again at each frame: read at the start of its game, as before
            Log::warn("Lecture à l'avance du niveau {} impossible : il sera lu au lancement", reading_);
        }
        reading_.clear();
    }
    wanted_ = id;
    if (done_ && done_->id != wanted_) done_.reset();  // another level wanted: this one let go
    if (wanted_.empty() || wanted_ == failed_ || job_.valid() || (done_ && done_->id == wanted_)) return;
    const LevelEntry* e = content_.level(wanted_);
    if (!e) return;
    reading_ = wanted_;
    job_ = COSMIC_ASYNC([id = wanted_, path = e->path] { return readPreloadedLevel(id, path); });
}

std::shared_ptr<const PreloadedLevel> LevelPreloader::ready(const std::string& id) const {
    return done_ && done_->id == id ? done_ : nullptr;
}

}  // namespace cosmic
