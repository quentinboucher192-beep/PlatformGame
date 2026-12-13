#include "game/online/EnemySync.h"

#include <algorithm>
#include <chrono>

#include "engine/core/Log.h"
#include "engine/core/Tasks.h"
#include "game/content/ContentDatabase.h"
#include "game/online/EnemyChanges.h"
#include "packaging/Sha256.h"

namespace cosmic {

namespace {
std::string whoOf(const EnemyRevisionFile& r) { return r.name.empty() ? r.enemyId : r.name; }
int filesOf(const EnemySync::Job& j) { return static_cast<int>(j.assets.size()) + 1; }
}  // namespace

std::vector<EnemySync::Entity> EnemySync::group(const std::vector<Job>& jobs, const ContentDatabase* content) {
    std::vector<Entity> out;
    for (size_t i = 0; i < jobs.size(); ++i) {
        const EnemyRevisionFile& r = jobs[i].rev;
        auto it = std::find_if(out.begin(), out.end(), [&](const Entity& e) { return e.id == r.enemyId; });
        if (it == out.end()) {
            Entity e;
            e.id = r.enemyId;
            e.created = r.created;
            if (r.created) e.name = r.name;
            out.push_back(std::move(e));
            it = out.end() - 1;
        }
        it->jobs.push_back(i);
        it->newest = std::max(it->newest, r.revision);
        it->current = std::max(it->current, r.current);
    }
    for (Entity& e : out) {
        if (e.current <= 0) e.current = e.newest;  // a manifest without it: the newest is the current one
        e.changesCurrent = std::any_of(e.jobs.begin(), e.jobs.end(), [&](size_t j) { return jobs[j].rev.revision == e.current; });
        if (!e.changesCurrent) continue;  // older revisions only: nothing to compare, no records choice to tell
        if (content) {
            // The newest revision held below the current one (the new ones are not installed yet), else a native's own.
            // (A few lookups: the numbers come from the server, at most 4096 asked.)
            for (int r = e.current - 1, asked = 0; r >= 1 && !e.before && asked < 4096; --r, ++asked)
                if (const EnemyDefinition* d = content->enemyRevision(e.id, r)) {
                    e.before = std::make_shared<EnemyDefinition>(*d);
                    e.beforeRevision = r;
                }
            if (!e.before && !e.created && content->isNativeEnemy(e.id))
                if (const EnemyDefinition* d = content->enemy(e.id)) e.before = std::make_shared<EnemyDefinition>(*d);
        }
        bool any = false;
        e.levelsListed = true;
        for (size_t j : e.jobs) {
            const EnemyRevisionFile& r = jobs[j].rev;
            if (r.revision <= e.beforeRevision) continue;
            any = true;
            e.levelsListed = e.levelsListed && r.levelsListed;
            enemychanges::mergeLevels(e.levels, r.levels);
        }
        e.levelsListed = e.levelsListed && any;
    }
    return out;
}

void EnemySync::begin(std::vector<Job> jobs, EnemyRefs refs, std::map<std::string, EnemyAssetFile> manifest,
                      std::function<void(const std::string&)> finished, const ContentDatabase* content) {
    if (jobs.empty()) {
        // Nothing to download: what is shown (an end not read yet) stays as it is.
        if (finished) finished({});
        return;
    }
    life_ = std::make_shared<int>(0);  // an answer of a former download is dropped
    jobs_ = std::move(jobs);
    refs_ = std::move(refs);
    manifest_ = std::move(manifest);
    finished_ = std::move(finished);
    status_.assign(jobs_.size(), JobStatus{});
    queue_.clear();
    filesDone_ = filesTotal_ = 0;
    for (size_t i = 0; i < jobs_.size(); ++i) {
        const Job& j = jobs_[i];
        int64_t bytes = std::max<int64_t>(0, j.rev.size);
        for (const EnemyAssetFile& a : j.assets) bytes += std::max<int64_t>(0, a.size);
        status_[i].bytes = bytes;
        filesTotal_ += filesOf(j);
        queue_.push_back(i);
    }
    entities_ = group(jobs_, content);
    job_ = kNone;
    file_ = 0;
    pending_ = {};
    waitingAnswer_ = false;
    received_.reset();
    stall_ = 0.0f;
    acknowledged_ = false;
    opened_ = false;
    checking_.clear();
    downloaded_.clear();
    chain_ = {};
    state_ = State::Waiting;  // started by update() once the modal is open and no level is played
}

int64_t EnemySync::bytesTotal() const {
    int64_t n = 0;
    for (const JobStatus& s : status_) n += s.bytes;
    return n;
}

int64_t EnemySync::bytesDone() const {
    int64_t n = 0;
    for (size_t i = 0; i < status_.size(); ++i) {
        const JobStatus& s = status_[i];
        if (s.step == Step::Waiting) continue;
        if (s.step != Step::Downloading) {
            n += s.bytes;  // settled (or checked): whole
            continue;
        }
        n += s.done;
        if (i == job_ && waitingAnswer_ && received_) n += std::min<int64_t>(static_cast<int64_t>(received_->load()), static_cast<int64_t>(expected_));
    }
    return std::min(n, bytesTotal());
}

int64_t EnemySync::entityBytes(const Entity& e) const {
    int64_t n = 0;
    for (size_t j : e.jobs)
        if (j < status_.size()) n += status_[j].bytes;
    return n;
}

int64_t EnemySync::entityBytesDone(const Entity& e) const {
    int64_t n = 0;
    for (size_t j : e.jobs) {
        if (j >= status_.size()) continue;
        const JobStatus& s = status_[j];
        if (s.step == Step::Waiting) continue;
        if (s.step != Step::Downloading) n += s.bytes;
        else {
            n += s.done;
            if (j == job_ && waitingAnswer_ && received_) n += std::min<int64_t>(static_cast<int64_t>(received_->load()), static_cast<int64_t>(expected_));
        }
    }
    return std::min(n, entityBytes(e));
}

EnemySync::Step EnemySync::entityStep(const Entity& e) const {
    bool waiting = false, failed = false, refused = false;
    for (size_t j : e.jobs) {
        if (j >= status_.size()) continue;
        switch (status_[j].step) {
            case Step::Downloading:
            case Step::Checking: return Step::Downloading;
            case Step::Waiting: waiting = true; break;
            case Step::Failed: failed = true; break;
            case Step::Refused: refused = true; break;
            case Step::Installed: break;
        }
    }
    if (waiting) return Step::Waiting;
    if (failed) return Step::Failed;
    if (refused) return Step::Refused;
    return Step::Installed;
}

std::string EnemySync::entityError(const Entity& e) const {
    for (size_t j : e.jobs)
        if (j < status_.size() && !status_[j].error.empty()) return status_[j].error;
    return {};
}

float EnemySync::fraction() const {
    if (state_ == State::Finished) return 1.0f;
    const int64_t total = bytesTotal();
    if (total <= 0) return filesTotal_ > 0 ? std::clamp(static_cast<float>(filesDone_) / static_cast<float>(filesTotal_), 0.0f, 1.0f) : 1.0f;
    return std::clamp(static_cast<float>(static_cast<double>(bytesDone()) / static_cast<double>(total)), 0.0f, 1.0f);
}

std::string EnemySync::currentName() const {
    if (state_ != State::Running || job_ >= jobs_.size()) return {};
    return whoOf(jobs_[job_].rev);
}

std::vector<std::string> EnemySync::errors() const {
    std::vector<std::string> out;
    for (size_t i = 0; i < status_.size() && i < jobs_.size(); ++i)
        if (!status_[i].error.empty()) out.push_back(whoOf(jobs_[i].rev) + " : " + status_[i].error);
    return out;
}

void EnemySync::fail(size_t job, Step step, const std::string& why) {
    if (job >= status_.size()) return;
    status_[job].step = step;
    status_[job].error = why;
    Log::warn("Nouvelles entités : {} {} ({})", whoOf(jobs_[job].rev), step == Step::Refused ? "refusé" : "non téléchargé", why);
}

void EnemySync::next() {
    if (state_ != State::Running || job_ != kNone) return;
    if (queue_.empty()) return;
    job_ = queue_.front();
    queue_.pop_front();
    file_ = 0;
    pending_ = {};
    status_[job_].step = Step::Downloading;
    status_[job_].done = 0;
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
        fail(job_, Step::Failed, "téléchargement impossible");
        filesDone_ += filesOf(job) - static_cast<int>(file_);
        job_ = kNone;
        return next();
    }
    std::weak_ptr<int> life = life_;
    fetch(path, max, received_, [this, life](const HttpResponse& h) {
        if (!life.lock() || state_ != State::Running || job_ >= jobs_.size()) return;
        waitingAnswer_ = false;
        stall_ = 0.0f;
        const Job& job = jobs_[job_];
        if (h.networkFailure() || h.status != 200) {
            fail(job_, Step::Failed,
                 h.networkFailure() ? std::string("téléchargement impossible (réseau)") : "téléchargement impossible (" + std::to_string(h.status) + ")");
            filesDone_ += filesOf(job) - static_cast<int>(file_);
            job_ = kNone;
            return next();
        }
        status_[job_].done += file_ < job.assets.size() ? job.assets[file_].size : job.rev.size;
        if (file_ < job.assets.size()) downloaded_[job.assets[file_].path] = h.body;
        else pending_.definition = h.body;
        ++filesDone_;
        ++file_;
        if (file_ <= job.assets.size()) return startFile();
        // Every file of this revision is here: checked on a worker thread, never here.
        Checked c;
        c.job = job_;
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
        status_[job_].step = Step::Checking;
        checking_.push_back(std::move(c));
        job_ = kNone;
        pending_ = {};
        next();
    });
}

bool EnemySync::update(float dt, bool mayInstall, ContentDatabase& content, EnemyRevisionStore& store) {
    if (state_ == State::Waiting && mayInstall && opened_) {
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
            if (!err.empty()) {
                fail(it->job, Step::Refused, err);
            } else {
                status_[it->job].step = Step::Installed;
                status_[it->job].error.clear();
                changed = true;
            }
            it = checking_.erase(it);
        }
        if (changed) store.save();
    }
    if (job_ == kNone && queue_.empty() && !waitingAnswer_ && checking_.empty()) settle();
    return changed;
}

void EnemySync::settle() {
    const bool failed = std::any_of(status_.begin(), status_.end(), [](const JobStatus& s) { return s.step == Step::Failed; });
    if (!failed) return finish();
    // The player chooses: « Réessayer » or « Jouer avec l'ancienne version ».
    state_ = State::Failed;
    stall_ = 0.0f;
}

void EnemySync::finish() {
    state_ = State::Finished;
    waitingAnswer_ = false;
    std::string all;
    for (const std::string& e : errors()) all += (all.empty() ? "" : " · ") + e;
    auto done = std::move(finished_);
    finished_ = nullptr;
    if (done) done(all);
}

void EnemySync::retry() {
    if (stalled() && job_ < jobs_.size()) {
        // The file under way asked again (its late answer, if any, dropped).
        life_ = std::make_shared<int>(0);
        waitingAnswer_ = false;
        stall_ = 0.0f;
        startFile();
        return;
    }
    if (state_ != State::Failed) return;
    life_ = std::make_shared<int>(0);
    for (size_t i = 0; i < status_.size(); ++i) {
        if (status_[i].step != Step::Failed) continue;
        status_[i].step = Step::Waiting;
        status_[i].error.clear();
        status_[i].done = 0;
        filesDone_ = std::max(0, filesDone_ - filesOf(jobs_[i]));
        queue_.push_back(i);
    }
    stall_ = 0.0f;
    state_ = State::Running;
    next();
}

void EnemySync::playOffline() {
    if (!offlineAllowed()) return;
    life_ = std::make_shared<int>(0);  // the answer of the file under way is dropped
    for (Checked& c : checking_) {
        if (c.check.valid()) c.check.wait();
        if (c.nativeCheck.valid()) c.nativeCheck.wait();
    }
    checking_.clear();
    queue_.clear();
    job_ = kNone;
    acknowledged_ = true;
    finish();
}

}  // namespace cosmic
