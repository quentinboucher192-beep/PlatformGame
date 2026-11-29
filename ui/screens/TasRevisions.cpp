#include "ui/screens/TasRevisions.h"

#include <algorithm>
#include <format>
#include <map>

#include "game/GameServices.h"
#include "game/ghost/ReplayCompare.h"
#include "game/online/LevelFingerprint.h"
#include "game/tas/TasHistory.h"

namespace cosmic::tas {

namespace {

/// « 29/11 » from « 2026-11-29… » (empty when it is not a date).
std::string dayMonth(const std::string& iso) {
    if (iso.size() < 10 || iso[4] != '-' || iso[7] != '-') return {};
    for (int i : {0, 1, 2, 3, 5, 6, 8, 9})
        if (iso[static_cast<size_t>(i)] < '0' || iso[static_cast<size_t>(i)] > '9') return {};
    return iso.substr(8, 2) + "/" + iso.substr(5, 2);
}

TasRun runOf(TasRecord rec) {
    TasRun t;
    static_cast<TasRecord&>(t) = std::move(rec);
    t.replayFile = tasReplayPath(t, t.sourceRoot);
    return t;
}

struct Cached {
    bool built = false;
    std::string hash;
    uint64_t generation = 0, epoch = 0;
    fs::path root;
    std::vector<Revision> list;
};

std::map<std::string, Cached>& cache() {
    static std::map<std::string, Cached> c;
    return c;
}

std::vector<Revision> build(GameServices& g, const std::string& levelId, RunCategory c, const std::string& hash, int installedVersion) {
    std::vector<Revision> out;
    const TasHistory& history = g.tasHistory;
    // The runs already here for this version (the rule of tasFor): the shipped one, the current one downloaded.
    const fs::path root = catalog().root();
    struct Local {
        TasRecord rec;
        bool shipped = false;
        bool used = false;
    };
    std::vector<Local> locals;
    if (!hash.empty()) {
        if (auto r = bestTasAmong(levelId, c, hash, {root})) locals.push_back({std::move(*r), true});
        if (root == tasRoot())
            if (fs::path d = tasDownloadedRoot(); !d.empty() && d != root)
                if (auto r = bestTasAmong(levelId, c, hash, {d})) locals.push_back({std::move(*r), false});
    }
    if (const TasHistoryPair* p = history.store().pair(levelId, c)) {
        for (const TasHistoryEntry& h : p->revisions) {
            const TasOnlineEntry& e = h.run;
            Revision r;
            r.number = e.revision;
            r.category = c;
            r.levelId = levelId;
            r.levelHash = e.levelHash;
            r.levelVersion = e.levelVersion;
            r.simVersion = e.simVersion;
            r.timeMs = e.timeMs;
            r.date = e.publishedAt;
            r.current = h.current;
            if (e.simVersion != kSimulationVersion) {
                r.state = Revision::State::OtherSim;
                r.newer = e.simVersion > kSimulationVersion;
            } else if (hash.empty() || e.levelHash != hash) {
                r.state = Revision::State::OtherLevel;
                r.newer = installedVersion > 0 && e.levelVersion > installedVersion;
            } else if (auto v = history.store().verified(e)) {
                r.state = Revision::State::Playable;
                r.run = runOf(std::move(*v));
            } else {
                // The shipped run or the current one downloaded, when it is this revision (its time on this version).
                for (Local& l : locals)
                    if (!l.used && l.rec.timeMs == e.timeMs && l.rec.levelHash == e.levelHash && l.rec.simVersion == e.simVersion) {
                        l.used = true;
                        r.state = Revision::State::Playable;
                        r.run = runOf(l.rec);
                        break;
                    }
                if (!r.run) {
                    const TasHistoryVerdict v = history.store().verdict(e);
                    if (v.status == "refused") {
                        r.state = Revision::State::Refused;
                        r.why = v.why;
                    } else {
                        r.state = Revision::State::Pending;
                        r.working = history.working(e);
                        r.waitsOnline = !history.fetching() || !g.online.usable();
                    }
                }
            }
            out.push_back(std::move(r));
        }
        // A run here that is a revision the history gives for its time too (seen above): not twice.
        for (Local& l : locals)
            for (const Revision& r : out)
                if (!l.used && r.state != Revision::State::OtherLevel && r.state != Revision::State::OtherSim && r.timeMs == l.rec.timeMs &&
                    r.levelHash == l.rec.levelHash)
                    l.used = true;
    }
    // A run here that no history names (offline before any list, a server without history, a shipped run
    // never published): « TAS », after the others.
    for (Local& l : locals) {
        if (l.used) continue;
        if (std::any_of(out.begin(), out.end(), [&](const Revision& r) { return r.number == 0 && r.timeMs == l.rec.timeMs; })) continue;
        Revision r;
        r.number = 0;
        r.category = c;
        r.levelId = levelId;
        r.levelHash = l.rec.levelHash;
        r.levelVersion = l.rec.levelVersion;
        r.simVersion = l.rec.simVersion;
        r.timeMs = l.rec.timeMs;
        r.date = l.rec.computedAt;
        r.shipped = l.shipped;
        r.state = Revision::State::Playable;
        r.run = runOf(l.rec);
        out.push_back(std::move(r));
    }
    std::stable_sort(out.begin(), out.end(), [](const Revision& a, const Revision& b) {
        if ((a.number == 0) != (b.number == 0)) return a.number != 0;
        return a.number > b.number;
    });
    // The gain of each one over the previous revision of its version.
    for (size_t i = 0; i < out.size(); ++i) {
        if (out[i].number == 0) continue;
        for (size_t j = i + 1; j < out.size(); ++j)
            if (out[j].number != 0 && out[j].levelHash == out[i].levelHash && out[j].simVersion == out[i].simVersion) {
                out[i].hasGain = true;
                out[i].gainMs = out[j].timeMs - out[i].timeMs;
                break;
            }
    }
    return out;
}

}  // namespace

std::string Revision::name() const { return number > 0 ? std::format("TAS n°{}", number) : std::string("TAS"); }

std::string Revision::label() const {
    std::string s = name() + " · " + timeText(timeMs);
    if (const std::string d = dayMonth(date); !d.empty()) s += " · " + d;
    return s;
}

std::string Revision::stateText() const {
    switch (state) {
        case State::Playable:
            if (current) return "actuel";
            if (number == 0) return shipped ? "livré avec le jeu" : "téléchargé";
            return "rejouable";
        case State::Pending:
            if (working) return "vérification en cours…";
            if (waitsOnline) return "à télécharger (en ligne)";
            return "en attente de vérification";
        case State::Refused: return "ne se rejoue pas à l'identique : non montré";
        case State::OtherLevel: return newer ? "version plus récente du niveau : non rejouable ici" : "ancienne version du niveau : non rejouable";
        case State::OtherSim: return newer ? "version plus récente du jeu : non rejouable ici" : "ancienne version du jeu : non rejouable";
    }
    return {};
}

std::string Revision::key() const { return "tas:" + std::string(categoryId(category)) + ":" + std::to_string(number); }

GhostEntry Revision::ghost() const {
    if (!run) return {};
    GhostEntry e = run->ghost();
    e.meta.label = name();
    if (!date.empty()) e.meta.date = date;
    return e;
}

const std::vector<Revision>& revisions(GameServices& g, const std::string& levelId, RunCategory c) {
    static const std::vector<Revision> none;
    if (levelId.empty()) return none;
    // Only the levels shipped with the game have a rankings' fingerprint, hence a TAS.
    const LevelFingerprint* fp = g.online.fingerprints().get(g.content, levelId);
    const std::string hash = fp ? fp->hash : std::string();
    // Made again only when the history, the version of the level or the catalog (its folder) changed:
    // never within a frame (the pointers given stay valid).
    Cached& k = cache()[levelId + "/" + categoryId(c)];
    const fs::path root = catalog().root();
    const uint64_t epoch = catalog().epoch();
    if (k.built && k.generation == g.tasHistory.generation() && k.epoch == epoch && k.hash == hash && k.root == root) return k.list;
    k.list = build(g, levelId, c, hash, fp ? fp->version : 0);
    k.hash = hash;
    k.root = root;
    k.epoch = epoch;
    k.generation = g.tasHistory.generation();
    k.built = true;
    return k.list;
}

const Revision* revision(GameServices& g, const std::string& levelId, RunCategory c, int number) {
    for (const Revision& r : revisions(g, levelId, c))
        if (r.number == number) return &r;
    return nullptr;
}

std::vector<const Revision*> playableRevisions(GameServices& g, const std::string& levelId) {
    std::vector<const Revision*> out;
    for (RunCategory c : kAllCategories)
        for (const Revision& r : revisions(g, levelId, c))
            if (r.playable()) out.push_back(&r);
    return out;
}

const Revision* revisionByKey(GameServices& g, const std::string& levelId, const std::string& key) {
    if (key.rfind("tas:", 0) != 0) return nullptr;
    const size_t colon = key.find(':', 4);
    if (colon == std::string::npos) return nullptr;
    RunCategory c = RunCategory::AnyPercent;
    if (!categoryFromId(key.substr(4, colon - 4), c)) return nullptr;
    int n = -1;
    try {
        n = std::stoi(key.substr(colon + 1));
    } catch (...) {
        return nullptr;
    }
    return revision(g, levelId, c, n);
}

const Revision* revisionOf(GameServices& g, const TasRun& t) {
    for (const Revision& r : revisions(g, t.levelId, t.category))
        if (r.playable() && r.timeMs == t.timeMs && r.levelHash == t.levelHash) return &r;
    return nullptr;
}

std::string gainText(const Revision& r) {
    if (!r.hasGain) return "—";
    return gapText(-r.gainMs);
}

}  // namespace cosmic::tas
