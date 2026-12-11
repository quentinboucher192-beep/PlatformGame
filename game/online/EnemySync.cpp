#include "game/online/EnemySync.h"

#include <algorithm>
#include <chrono>

#include "engine/core/Log.h"
#include "engine/core/Tasks.h"
#include "game/content/ContentDatabase.h"
#include "packaging/Sha256.h"

namespace cosmic {

void EnemySync::begin(std::vector<Job> jobs, EnemyRefs refs, std::map<std::string, EnemyAssetFile> manifest,
                      std::function<void(const std::string&)> finished) {
    life_ = std::make_shared<int>(0);  // an answer of a former download is dropped
    jobs_ = std::move(jobs);
    refs_ = std::move(refs);
    manifest_ = std::move(manifest);
    finished_ = std::move(finished);
    job_ = file_ = 0;
    pending_ = {};
    waitingAnswer_ = false;
    received_.reset();
    filesDone_ = filesTotal_ = 0;
    for (const Job& j : jobs_) filesTotal_ += static_cast<int>(j.assets.size()) + 1;
    stall_ = 0.0f;
    errors_.clear();
    acknowledged_ = false;
    checking_.clear();
    downloaded_.clear();
    chain_ = {};
    if (jobs_.empty()) {
        state_ = State::Finished;
        if (finished_) finished_({});
        return;
    }
    state_ = State::Waiting;  // started by update() as soon as no level is played
}

float EnemySync::fraction() const {
    if (filesTotal_ <= 0) return 1.0f;
    float part = 0.0f;
    if (waitingAnswer_ && received_ && expected_ > 0) part = std::min(1.0f, static_cast<float>(received_->load()) / static_cast<float>(expected_));
    return std::clamp((static_cast<float>(filesDone_) + part) / static_cast<float>(filesTotal_), 0.0f, 1.0f);
}

std::string EnemySync::currentName() const {
    if (state_ != State::Running || job_ >= jobs_.size()) return {};
    const EnemyRevisionFile& r = jobs_[job_].rev;
    return r.name.empty() ? r.enemyId : r.name;
}

void EnemySync::fail(const std::string& who, const std::string& why) {
    errors_.push_back(who + " : " + why);
    Log::warn("Nouveaux contenus : {} refusé ({})", who, why);
}

void EnemySync::next() {
    if (state_ != State::Running || job_ >= jobs_.size()) return;
    startFile();
}

void EnemySync::startFile() {
    const Job& job = jobs_[job_];
    std::string path;
    size_t max = 0;
    if (file_ < job.assets.size()) {
        path = job.assets[file_].url;
        max = static_cast<size_t>(job.assets[file_].size) + 1024;
    } else {
        path = job.rev.path;
        max = static_cast<size_t>(job.rev.size) + 1024;
    }
    received_ = std::make_shared<std::atomic<size_t>>(0);
    expected_ = max - 1024;
    lastReceived_ = 0;
    waitingAnswer_ = true;
    stall_ = 0.0f;
    if (!fetch) {
        waitingAnswer_ = false;
        fail(job.rev.name.empty() ? job.rev.enemyId : job.rev.name, "téléchargement impossible");
        filesDone_ += static_cast<int>(job.assets.size()) + 1 - static_cast<int>(file_);
        ++job_;
        file_ = 0;
        pending_ = {};
        return next();
    }
    std::weak_ptr<int> life = life_;
    fetch(path, max, received_, [this, life](const HttpResponse& h) {
        if (!life.lock() || state_ != State::Running || job_ >= jobs_.size()) return;
        waitingAnswer_ = false;
        stall_ = 0.0f;
        const Job& job = jobs_[job_];
        const std::string who = job.rev.name.empty() ? job.rev.enemyId : job.rev.name;
        if (h.networkFailure() || h.status != 200) {
            fail(who, h.networkFailure() ? std::string("téléchargement impossible (réseau)") : "téléchargement impossible (" + std::to_string(h.status) + ")");
            filesDone_ += static_cast<int>(job.assets.size()) + 1 - static_cast<int>(file_);
            ++job_;
            file_ = 0;
            pending_ = {};
            return next();
        }
        if (file_ < job.assets.size()) downloaded_[job.assets[file_].path] = h.body;
        else pending_.definition = h.body;
        ++filesDone_;
        ++file_;
        if (file_ <= job.assets.size()) return startFile();
        // Every file of this revision is here: checked on a worker thread, never here.
        Checked c;
        c.rev = job.rev;
        c.definition = pending_.definition;
        if (job.rev.created) {
            const EnemyRefs refs = refs_;
            const auto manifest = manifest_;
            const auto downloaded = downloaded_;  // an asset two revisions share is downloaded once
            const fs::path dir = assetsDir;
            const EnemyRevisionFile rev = job.rev;
            const std::string def = pending_.definition;
            // One check after the other (they write the same asset files).
            std::shared_future<void> prev = chain_;
            auto done = std::make_shared<std::promise<void>>();
            chain_ = done->get_future().share();
            c.check = COSMIC_ASYNC([refs, manifest, downloaded, dir, rev, def, prev, done]() {
                if (prev.valid()) prev.wait();
                CreatedEnemyCheck r = EnemyRevisionStore::checkCreated(refs, rev, def, downloaded, manifest, dir);
                done->set_value();
                return r;
            });
        } else {
            const std::string def = pending_.definition, sha = job.rev.sha256;
            c.nativeCheck = COSMIC_ASYNC([def, sha]() { return Sha256::hex(def) == sha ? std::string() : std::string("SHA-256 différent"); });
        }
        checking_.push_back(std::move(c));
        ++job_;
        file_ = 0;
        pending_ = {};
        next();
    });
}

bool EnemySync::update(float dt, bool mayInstall, ContentDatabase& content, EnemyRevisionStore& store) {
    if (state_ == State::Waiting && mayInstall) {
        state_ = State::Running;
        next();
    }
    if (state_ != State::Running) return false;
    if (waitingAnswer_ && received_) {
        const size_t now = received_->load();
        if (now != lastReceived_) {
            lastReceived_ = now;
            stall_ = 0.0f;
        } else {
            stall_ += dt;
        }
    } else if (!checking_.empty()) {
        stall_ = 0.0f;  // a check under way is progress
    }
    bool changed = false;
    if (mayInstall) {
        for (auto it = checking_.begin(); it != checking_.end();) {
            const bool created = it->check.valid();
            const bool ready = created ? it->check.wait_for(std::chrono::seconds(0)) == std::future_status::ready
                                       : it->nativeCheck.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
            if (!ready) {
                ++it;
                continue;
            }
            const std::string who = it->rev.name.empty() ? it->rev.enemyId : it->rev.name;
            std::string err;
            if (created) {
                // A check that failed (out of memory): this revision not installed, tried again at the next sync.
                std::optional<CreatedEnemyCheck> checked = task::take(it->check, "Vérification d'un ennemi créé");
                CreatedEnemyCheck c = checked ? std::move(*checked) : CreatedEnemyCheck{};
                if (!checked) err = "installation impossible";
                else if (!c.ok) err = c.error;
                else if (!store.keepCreated(content, it->rev, it->definition, std::move(c.def), &err) && err.empty()) err = "installation impossible";
            } else {
                err = task::take(it->nativeCheck, "Vérification d'un ennemi").value_or("installation impossible");
                if (err.empty() && !store.install(content, it->rev, it->definition, &err) && err.empty()) err = "installation impossible";
            }
            if (!err.empty()) fail(who, err);
            else changed = true;
            it = checking_.erase(it);
        }
        if (changed) store.save();
    }
    if (job_ >= jobs_.size() && !waitingAnswer_ && checking_.empty()) finish();
    return changed;
}

void EnemySync::finish() {
    state_ = State::Finished;
    waitingAnswer_ = false;
    std::string all;
    for (const std::string& e : errors_) all += (all.empty() ? "" : " · ") + e;
    auto done = std::move(finished_);
    finished_ = nullptr;
    if (done) done(all);
}

void EnemySync::playOffline() {
    if (!offlineAllowed()) return;
    life_ = std::make_shared<int>(0);  // the answer of the file under way is dropped
    for (Checked& c : checking_) {
        if (c.check.valid()) c.check.wait();
        if (c.nativeCheck.valid()) c.nativeCheck.wait();
    }
    checking_.clear();
    job_ = jobs_.size();
    acknowledged_ = true;
    finish();
}

}  // namespace cosmic
