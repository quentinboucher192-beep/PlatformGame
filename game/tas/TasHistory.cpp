#include "game/tas/TasHistory.h"

#include <algorithm>
#include <atomic>

#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Tasks.h"
#include "game/content/ContentDatabase.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/OnlineService.h"

namespace cosmic {

namespace {

constexpr const char* kHistoryFormat = "cosmic.tas.history";

/// The fields of a run of the list, as the list gives them (kept as such in the index, read back the same way).
Json entryJson(const TasOnlineEntry& e) {
    return {{"level_id", e.levelId},
            {"category", categoryId(e.category)},
            {"revision", e.revision},
            {"level_hash", e.levelHash},
            {"level_version", e.levelVersion},
            {"sim_version", e.simVersion},
            {"time_ms", e.timeMs},
            {"published_at", e.publishedAt},
            {"record_sha256", e.recordSha256},
            {"record_size", e.recordSize},
            {"replay_sha256", e.replaySha256},
            {"replay_size", e.replaySize},
            {"record_path", e.recordPath},
            {"replay_path", e.replayPath}};
}

/// A date of the list: « 2026-11-28T21:33:30.000Z » (at most 40 characters of digits and signs), else "".
std::string safeDate(const std::string& s) {
    if (s.size() < 10 || s.size() > 40) return {};
    for (char c : s)
        if (!((c >= '0' && c <= '9') || c == '-' || c == ':' || c == 'T' || c == 'Z' || c == '.' || c == '+')) return {};
    return s;
}

/// One pair of the list's `history` (or of the index): nullopt when it is not one.
std::optional<TasHistoryPair> readPair(const Json& p) {
    if (!p.is_object()) return std::nullopt;
    TasHistoryPair out;
    out.levelId = jstr(p, "level_id");
    if (out.levelId.empty() || out.levelId.size() > 64 || !Paths::isSafeRelative(out.levelId) || out.levelId.find('/') != std::string::npos)
        return std::nullopt;
    if (!categoryFromId(jstr(p, "category"), out.category)) return std::nullopt;
    const Json& revs = jfield(p, "revisions", Json::array());
    if (!revs.is_array()) return std::nullopt;
    bool current = false;
    for (const Json& raw : revs) {
        if (out.revisions.size() >= TasHistoryStore::kMaxRevisionsPerPair) break;
        auto e = TasOnlineEntry::fromJson(raw);
        // Another pair's run in this pair, a revision twice: left out.
        if (!e || e->levelId != out.levelId || e->category != out.category) continue;
        if (std::any_of(out.revisions.begin(), out.revisions.end(), [&](const TasHistoryEntry& x) { return x.run.revision == e->revision; })) continue;
        e->publishedAt = safeDate(e->publishedAt);
        TasHistoryEntry h;
        h.run = std::move(*e);
        // One current run at most.
        h.current = !current && raw.is_object() && jget<bool>(raw, "current", false);
        current = current || h.current;
        out.revisions.push_back(std::move(h));
    }
    std::sort(out.revisions.begin(), out.revisions.end(), [](const TasHistoryEntry& a, const TasHistoryEntry& b) { return a.run.revision > b.run.revision; });
    out.total = std::max(static_cast<int>(out.revisions.size()), std::clamp(jget<int>(p, "total", 0), 0, 1000000));
    if (out.revisions.empty()) return std::nullopt;
    return out;
}

std::string pairKey(const std::string& levelId, RunCategory c) { return levelId + "/" + categoryId(c); }

}  // namespace

// ------------------------------------------------------------------ the store

void TasHistoryStore::load() {
    pairs_.clear();
    verdicts_ = Json::object();
    server_.clear();
    auto text = FileUtil::readText(dir_ / "index.json");
    if (!text) return;
    Json j = Json::parse(*text, nullptr, false);
    if (!j.is_object() || jstr(j, "format") != kHistoryFormat) return;
    server_ = jstr(j, "server");
    const Json& pairs = jfield(j, "pairs", Json::array());
    if (pairs.is_array())
        for (const Json& p : pairs) {
            if (pairs_.size() >= kMaxPairs) break;
            if (auto pair = readPair(p)) pairs_[pairKey(pair->levelId, pair->category)] = std::move(*pair);
        }
    const Json& v = jfield(j, "verdicts", Json::object());
    if (v.is_object()) verdicts_ = v;
}

std::string TasHistoryStore::indexText() const {
    Json pairs = Json::array();
    for (const auto& [k, p] : pairs_) {
        Json revs = Json::array();
        for (const TasHistoryEntry& h : p.revisions) {
            Json e = entryJson(h.run);
            e["current"] = h.current;
            revs.push_back(std::move(e));
        }
        pairs.push_back({{"level_id", p.levelId}, {"category", categoryId(p.category)}, {"total", p.total}, {"revisions", std::move(revs)}});
    }
    Json j = {{"format", kHistoryFormat}, {"server", server_}, {"pairs", std::move(pairs)}, {"verdicts", verdicts_}};
    return j.dump(1) + "\n";
}

bool TasHistoryStore::saveText(const fs::path& dir, const std::string& text) {
    if (dir.empty()) return false;
    return FileUtil::writeTextAtomic(dir / "index.json", text);
}

bool TasHistoryStore::save() const { return saveText(dir_, indexText()); }

bool TasHistoryStore::readList(const Json& data, const std::string& server) {
    const Json& list = jfield(data, "history", Json());
    if (!list.is_array()) return false;  // a server before the history: what is kept stays
    if (server_ != server) {
        // Another server: its runs are its own (and so are its revision numbers).
        std::error_code ec;
        if (!dir_.empty())
            for (const auto& it : fs::directory_iterator(dir_, ec))
                if (it.is_directory(ec)) fs::remove_all(it.path(), ec);
        verdicts_ = Json::object();
        server_ = server;
    }
    pairs_.clear();
    for (const Json& p : list) {
        if (pairs_.size() >= kMaxPairs) break;
        if (auto pair = readPair(p)) pairs_[pairKey(pair->levelId, pair->category)] = std::move(*pair);
    }
    return true;
}

const TasHistoryPair* TasHistoryStore::pair(const std::string& levelId, RunCategory c) const {
    auto it = pairs_.find(pairKey(levelId, c));
    return it == pairs_.end() ? nullptr : &it->second;
}

std::string TasHistoryStore::verdictKey(const TasOnlineEntry& e) { return e.key() + "/" + std::to_string(e.revision); }

TasHistoryVerdict TasHistoryStore::verdict(const TasOnlineEntry& e) const {
    const std::string k = verdictKey(e);
    if (!verdicts_.contains(k)) return {};
    const Json& v = verdicts_[k];
    // A verdict is for these very files.
    if (jstr(v, "record_sha256") != e.recordSha256 || jstr(v, "replay_sha256") != e.replaySha256) return {};
    return {jstr(v, "status"), jstr(v, "why")};
}

void TasHistoryStore::noteVerified(const TasOnlineEntry& e) {
    verdicts_[verdictKey(e)] = {{"record_sha256", e.recordSha256},
                                {"replay_sha256", e.replaySha256},
                                {"status", "verified"},
                                {"time_ms", e.timeMs},
                                {"checked_at", FileUtil::nowString()}};
    Log::info("Historique des TAS : {} révision {} vérifiée ({})", e.key(), e.revision, formatRunTime(e.timeMs));
}

void TasHistoryStore::noteRefused(const TasOnlineEntry& e, const std::string& why) {
    verdicts_[verdictKey(e)] = {{"record_sha256", e.recordSha256},
                                {"replay_sha256", e.replaySha256},
                                {"status", "refused"},
                                {"why", why.substr(0, 300)},
                                {"checked_at", FileUtil::nowString()}};
    Log::warn("Historique des TAS : {} révision {} ignorée : {}", e.key(), e.revision, why);
}

std::string TasHistoryStore::replayName(const TasOnlineEntry& e) { return std::string(categoryId(e.category)) + "." + std::to_string(e.revision) + ".cprz"; }

fs::path TasHistoryStore::recordPath(const TasOnlineEntry& e) const {
    return dir_ / Paths::fromUtf8(e.levelId) / (std::string(categoryId(e.category)) + "." + std::to_string(e.revision) + ".json");
}

std::optional<TasRecord> TasHistoryStore::verified(const TasOnlineEntry& e) const {
    if (dir_.empty() || verdict(e).status != "verified") return std::nullopt;
    auto r = readTasFile(recordPath(e));
    // What the list says of it, its replay next to it.
    if (!r || r->levelId != e.levelId || r->category != e.category || r->levelHash != e.levelHash || r->simVersion != e.simVersion || r->timeMs != e.timeMs)
        return std::nullopt;
    r->sourceRoot = dir_;
    std::error_code ec;
    if (!fs::is_regular_file(tasReplayPath(*r, dir_), ec)) return std::nullopt;
    return r;
}

bool TasHistoryStore::writeFiles(const fs::path& recordFile, TasRecord rec, const std::string& replayBytes) {
    rec.sourceRoot.clear();
    const fs::path replayFile = recordFile.parent_path() / Paths::fromUtf8(rec.replay);
    return FileUtil::writeBinary(replayFile, std::vector<uint8_t>(replayBytes.begin(), replayBytes.end())) && writeTasFile(recordFile, rec);
}

std::vector<TasOnlineEntry> TasHistoryStore::wanted(const std::function<std::string(const std::string&)>& hashOf,
                                                    const std::function<bool(const TasOnlineEntry&)>& local) const {
    std::vector<TasOnlineEntry> out;
    for (const auto& [k, p] : pairs_) {
        const std::string hash = hashOf(p.levelId);
        if (hash.empty()) continue;
        for (const TasHistoryEntry& h : p.revisions) {
            const TasOnlineEntry& e = h.run;
            // Another version of the level or of the rules: it cannot be played again here.
            if (e.simVersion != kSimulationVersion || e.levelHash != hash) continue;
            if (!verdict(e).status.empty()) continue;
            if (local && local(e)) continue;
            out.push_back(e);
        }
    }
    return out;
}

std::optional<TasRecord> tasRunMatching(const fs::path& root, const TasOnlineEntry& e) {
    if (root.empty()) return std::nullopt;
    auto r = readTasFile(tasFilePath(e.levelId, e.category, root));
    if (!r || r->levelId != e.levelId || r->category != e.category || r->levelHash != e.levelHash || r->simVersion != e.simVersion || r->timeMs != e.timeMs)
        return std::nullopt;
    r->sourceRoot = root;
    std::error_code ec;
    if (!fs::is_regular_file(tasReplayPath(*r, root), ec)) return std::nullopt;
    return r;
}

// ------------------------------------------------------------------ the game's side

void TasHistory::changed() {
    static std::atomic<uint64_t> next{1};
    generation_ = ++next;
}

TasHistory::~TasHistory() {
    for (Write& w : writes_)
        if (w.done.valid()) w.done.wait();
    if (save_.valid()) save_.wait();
}

void TasHistory::start(const fs::path& dir, bool fetch) {
    store_.setDir(dir);
    store_.load();
    fetch_ = fetch;
    dirty_ = true;
    changed();
}

void TasHistory::onList(const Json& data, const std::string& server) {
    if (!store_.readList(data, server)) return;
    skipped_.clear();  // what failed to download is asked again
    dirty_ = true;
    saveSoon();
    changed();
}

bool TasHistory::busy() const { return current_.has_value() || !writes_.empty() || verifier_.busy(); }

bool TasHistory::working(const TasOnlineEntry& e) const {
    auto same = [&](const TasOnlineEntry& x) { return x.key() == e.key() && x.revision == e.revision; };
    if (current_ && same(*current_)) return true;
    return std::any_of(writes_.begin(), writes_.end(), [&](const Write& w) { return same(w.entry); });
}

void TasHistory::update(bool idle) {
    // The checks finished: a refused revision is remembered, a verified one written off the main thread.
    for (TasVerifier::Result& r : verifier_.poll()) {
        current_.reset();
        if (!r.check.ok) {
            store_.noteRefused(r.entry, r.check.why);
            saveSoon();
            changed();
            dirty_ = true;
            continue;
        }
        Write w;
        w.entry = r.entry;
        w.done = COSMIC_ASYNC([file = store_.recordPath(r.entry), rec = std::move(r.record), bytes = std::move(r.replayBytes)]() {
            return TasHistoryStore::writeFiles(file, rec, bytes);
        });
        writes_.push_back(std::move(w));
    }
    for (auto it = writes_.begin(); it != writes_.end();) {
        if (it->done.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            ++it;
            continue;
        }
        // A write that failed with an exception (out of memory): nothing noted, the run checked again at the next launch.
        const std::optional<bool> wrote = task::take(it->done, "Écriture d'une course vérifiée");
        if (wrote && *wrote) store_.noteVerified(it->entry);
        else if (wrote) store_.noteRefused(it->entry, "écriture impossible");
        it = writes_.erase(it);
        saveSoon();
        changed();
        dirty_ = true;
    }
    // The index, written off the main thread too (one write at a time, the latest state).
    if (saveDirty_ && (!save_.valid() || save_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)) {
        if (save_.valid()) task::take(save_, "Écriture de l'index des courses");  // a failure: written again just below
        saveDirty_ = false;
        save_ = COSMIC_ASYNC([dir = store_.dir(), text = store_.indexText()]() { return TasHistoryStore::saveText(dir, text); });
    }
    // The current runs first: the history waits until they are downloaded and checked; a run newly
    // checked by TasOnline may be a revision that needs no download any more.
    if (idle && !wasIdle_) {
        dirty_ = true;
        changed();  // the screens see the current run checked meanwhile (it may be a revision of the history)
    }
    wasIdle_ = idle;
    if (dirty_ && idle && !busy()) pump();
}

void TasHistory::pump() {
    dirty_ = false;
    if (!fetch_ || !online_.usable()) return;
    std::vector<TasOnlineEntry> todo = store_.wanted(
        [this](const std::string& id) {
            const LevelFingerprint* fp = fingerprints_.get(content_, id);
            return fp ? fp->hash : std::string();
        },
        [](const TasOnlineEntry& e) { return tasRunMatching(tasRoot(), e).has_value() || tasRunMatching(tasDownloadedRoot(), e).has_value(); });
    todo.erase(std::remove_if(todo.begin(), todo.end(), [&](const TasOnlineEntry& e) { return skipped_.count(e.key() + "/" + std::to_string(e.revision)) > 0; }),
               todo.end());
    if (todo.empty()) return;
    const TasOnlineEntry e = todo.front();
    current_ = e;
    changed();
    std::weak_ptr<int> alive = life_;
    auto skip = [this, e]() {
        skipped_.insert(e.key() + "/" + std::to_string(e.revision));
        current_.reset();
        dirty_ = true;
        changed();
    };
    online_.getBinary(
        e.recordPath,
        [this, e, alive, skip](const HttpResponse& h) {
            if (alive.expired()) return;
            if (h.networkFailure() || h.status != 200) return skip();
            std::string recordText = h.body;
            online_.getBinary(
                e.replayPath,
                [this, e, alive, skip, recordText](const HttpResponse& h2) {
                    if (alive.expired()) return;
                    if (h2.networkFailure() || h2.status != 200) return skip();
                    std::string why;
                    auto rec = TasOnlineStore::readDownload(e, recordText, h2.body, &why);
                    if (!rec) {
                        current_.reset();
                        store_.noteRefused(e, why);
                        saveSoon();
                        changed();
                        dirty_ = true;
                        return;
                    }
                    rec->replay = TasHistoryStore::replayName(e);  // its name here, next to its JSON
                    TasVerifier::Job job;
                    job.entry = e;
                    job.record = *rec;
                    job.recordText = recordText;
                    job.replayBytes = h2.body;
                    job.server = online_.config().serverUrl;
                    job.userDir = Paths::userDir();
                    verifier_.submit(std::move(job));
                },
                static_cast<size_t>(e.replaySize) + 1024);
        },
        static_cast<size_t>(e.recordSize) + 1024);
}

}  // namespace cosmic
