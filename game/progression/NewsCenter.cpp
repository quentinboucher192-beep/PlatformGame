#include "game/progression/NewsCenter.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <set>

#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "engine/core/WorkerResult.h"
#include "engine/core/Tasks.h"
#include "game/content/ContentDatabase.h"
#include "game/levels/LevelTimer.h"
#include "game/records/KeptRecords.h"
#include "game/online/LevelFingerprint.h"
#include "game/records/Records.h"

namespace cosmic {

namespace {
fs::path newsPath() { return Paths::savesDir() / "news.json"; }
constexpr size_t kMaxItems = 80;

const char* medalLabel(Medal m) {
    switch (m) {
        case Medal::Bronze: return "bronze";
        case Medal::Silver: return "argent";
        case Medal::Gold: return "or";
        case Medal::Platinum: return "platine";
        default: return "";
    }
}
}  // namespace

const int NewsCenter::kRankingGenerationNow = kRankingGeneration;

int NewsCenter::knownGeneration() const {
    if (known_.empty() || !known_.contains("levels")) return 0;  // a fresh install: nothing was ranked before
    return jget<int>(known_, "generation", 8);                    // 2.110 and before did not keep it: 8
}

namespace {
/// 2.112: the news of new rules of the simulation (a new generation of the rankings): every record starts again.
const char* const kRulesTitle = "Nouvelles règles : tous les records repartent de zéro";
const char* const kRulesText =
    "Chaque partie d'un niveau se joue désormais de la même façon quel que soit le moment où vous l'atteignez : "
    "chaque ennemi tire ses propres choix et chaque zone entre deux points de contrôle attend votre arrivée. "
    "Aller plus vite n'est plus jamais puni par la chance. Les records, classements et replays d'avant ne sont "
    "plus comparables : à vous d'en établir de nouveaux !";
}  // namespace

bool versionNewer(const std::string& a, const std::string& b) {
    int pa[3] = {0, 0, 0}, pb[3] = {0, 0, 0};
    std::sscanf(a.c_str(), "%d.%d.%d", &pa[0], &pa[1], &pa[2]);
    std::sscanf(b.c_str(), "%d.%d.%d", &pb[0], &pb[1], &pb[2]);
    for (int i = 0; i < 3; ++i)
        if (pa[i] != pb[i]) return pa[i] > pb[i];
    return false;
}

bool ReleaseWatch::tick(float dt, bool usable, bool offline) {
    if (!usable) {
        usable_ = false;
        return false;
    }
    if (!usable_) due_ = true;             // Cosmic Online just became usable (start, settings)
    if (offline_ && !offline) due_ = true;  // the connection came back
    usable_ = true;
    offline_ = offline;
    if (busy_) return false;
    sinceCheck_ += dt;
    return due_ || sinceCheck_ >= period_;
}

void ReleaseWatch::sent() {
    busy_ = true;
    usable_ = true;
    due_ = false;
    sinceCheck_ = 0.0f;
}

void ReleaseWatch::answered(bool ok) {
    busy_ = false;
    period_ = ok ? every_ : kRetrySeconds;
    if (!ok) return;
    // This answer already says what the server has: no second check for the same reason.
    offline_ = false;
    due_ = false;
}

bool ReleaseWatch::announce(const std::string& version, const std::string& sha256) {
    int dots = 0;
    for (char c : version) {
        if (c == '.') ++dots;
        else if (c < '0' || c > '9') return false;
    }
    if (version.empty() || version.size() > 14 || dots != 2 || version.front() == '.' || version.back() == '.' ||
        version.find("..") != std::string::npos)
        return false;
    if (sha256.size() != 64) return false;
    for (char c : sha256)
        if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
    return announced_.insert(version).second;
}

Json NewsCenter::Item::toJson() const {
    Json j = {{"id", id}, {"kind", kind}, {"title", title}, {"text", text}, {"date", date}, {"target", target}, {"read", read}};
    if (!textEn.empty()) j["text_en"] = textEn;
    if (kind == "update") {
        j["size"] = size;
        j["sha256"] = sha256;
        j["download"] = download;
    }
    return j;
}

NewsCenter::Item NewsCenter::Item::fromJson(const Json& j) {
    Item it;
    it.id = jstr(j, "id");
    it.kind = jstr(j, "kind");
    it.title = jstr(j, "title");
    it.text = jstr(j, "text");
    it.textEn = jstr(j, "text_en");
    it.date = jstr(j, "date");
    it.target = jstr(j, "target");
    it.read = jget<bool>(j, "read", false);
    it.size = jget<int64_t>(j, "size", 0);
    it.sha256 = jstr(j, "sha256");
    it.download = jstr(j, "download");
    return it;
}

NewsCenter::Snapshot NewsCenter::snapshot(const ContentDatabase& content) {
    Snapshot s;
    for (const PlanetData* p : content.planets())
        for (const LevelEntry* e : content.levelsForPlanet(p->id)) {
            if (e->source != ContentSource::Builtin) continue;
            if (auto l = content.loadLevel(e->id)) {
                s.levels[e->id] = fingerprintGameplay(content, *l);
                s.levelNames[e->id] = l->name + " (" + p->name + ")";
            }
        }
    KeptRecords kept;
    kept.loadDefault();
    for (const auto& [id, h] : s.levels)
        if (!kept.gameplay(id).empty()) s.keptLevels[id] = kept.gameplay(id);
    for (const PowerDefinition* p : content.powers()) s.powers.push_back({p->id, p->name});
    for (const EnemyDefinition* e : content.enemies()) {
        if (!content.isNativeEnemy(e->id) || !e->variantOf.empty() || e->tutorial || !e->raid.empty()) continue;  // echoes: their original is announced; 2.68: a raid's gigaboss is the raid's news
        if (!e->outremonde.empty()) continue;  // L'Outremonde is found, never announced
        (e->isBoss ? s.bosses : s.enemies).push_back({e->id, e->name});
    }
    return s;
}

void NewsCenter::load() {
    auto j = FileUtil::loadJson(newsPath());
    if (!j || !j->is_object()) return;
    known_ = j->value("known", Json::object());
    lastVersion_ = jstr(*j, "lastVersion");
    items_.clear();
    if (j->contains("items") && (*j)["items"].is_array())
        for (const auto& it : (*j)["items"]) items_.push_back(Item::fromJson(it));
}

bool NewsCenter::save() const {
    Json list = Json::array();
    for (const auto& it : items_) list.push_back(it.toJson());
    Json j = {{"format", "cosmic.news"}, {"version", 1}, {"lastVersion", lastVersion_}, {"known", known_}, {"items", list}};
    return FileUtil::saveJsonSoon(newsPath(), j);  // 2.237: never in a frame (written at each start)
}

void NewsCenter::startScan(const ContentDatabase& content) {
    std::lock_guard<std::mutex> l(pendingMutex_);
    pending_ = COSMIC_ASYNC([&content] { return snapshot(content); }).share();
}

void NewsCenter::finishScan() const {
    std::shared_future<Snapshot> f;
    {
        std::lock_guard<std::mutex> l(pendingMutex_);
        f = pending_;
    }
    if (f.valid()) f.wait();
}

void NewsCenter::poll(const ContentDatabase& content, RecordsManager& records, const std::string& gameVersion) {
    (void)content;
    Snapshot s;
    {
        std::lock_guard<std::mutex> l(pendingMutex_);
        if (!pending_.valid() || pending_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        std::optional<Snapshot> got = takeIfReady(pending_, "Lecture des actualités");
        pending_ = {};
        if (!got) return;  // failed (out of memory, told): the news as they were, read again at the next scan
        s = std::move(*got);
    }
    auto changelog = FileUtil::loadJson(Paths::dataDir() / "news" / "changelog.json");
    apply(s, records, gameVersion, changelog ? *changelog : Json::object());
    records.save();
    save();
}

void NewsCenter::add(Item it) {
    for (const auto& e : items_)
        if (e.id == it.id) return;
    if (it.date.empty()) it.date = FileUtil::nowString();
    items_.insert(items_.begin(), std::move(it));
    if (items_.size() > kMaxItems) items_.resize(kMaxItems);
}

void NewsCenter::apply(const Snapshot& now, RecordsManager& records, const std::string& gameVersion, const Json& changelog) {
    bool first = known_.empty() || !known_.contains("levels");
    // 2.112: new rules of the simulation since the last start (a new generation of the rankings): one news says
    // why every level's fingerprint changed and every record stops counting (no news per level « modifié »).
    const bool newRules = !first && rulesChanged();
    if (newRules) rulesChangedNow_ = true;
    if (newRules)
        add({"rules:" + std::to_string(kRankingGeneration), "rules", kRulesTitle, kRulesText, "", std::to_string(kRankingGeneration)});
    // The bundled levels seen at the previous start (before this update).
    const Json previous = known_.value("levels", Json::object());
    // The version just installed, with its changes.
    if (lastVersion_ != gameVersion) {
        Item v;
        v.id = "version:" + gameVersion;
        v.kind = "version";
        v.target = gameVersion;
        v.title = "Version " + gameVersion + " installée";
        if (changelog.contains(gameVersion) && changelog[gameVersion].is_array()) {
            for (const auto& line : changelog[gameVersion])
                if (line.is_string()) v.text += "• " + line.get<std::string>() + "\n";
            if (!v.text.empty()) v.text.pop_back();
        }
        add(v);
    }
    auto knownList = [&](const char* key) {
        std::set<std::string> out;
        if (known_.contains(key) && known_[key].is_array())
            for (const auto& x : known_[key])
                if (x.is_string()) out.insert(x.get<std::string>());
        return out;
    };
    if (!first) {
        std::set<std::string> powers = knownList("powers"), enemies = knownList("enemies"), bosses = knownList("bosses");
        for (const auto& [id, name] : now.powers)
            if (!powers.count(id)) add({"power:" + id, "power", "Nouveau pouvoir : " + name,
                                        "Il apparaît dans les niveaux et l'éditeur (Bibliothèque › Pouvoirs).", "", id});
        for (const auto& [id, name] : now.enemies)
            if (!enemies.count(id)) add({"enemy:" + id, "enemy", "Nouveau monstre : " + name, "Il rejoint la bibliothèque de l'éditeur.", "", id});
        for (const auto& [id, name] : now.bosses)
            if (!bosses.count(id)) add({"boss:" + id, "boss", "Nouveau boss : " + name, "Un nouvel adversaire attend dans la campagne.", "", id});
        const Json& lv = known_["levels"];
        for (const auto& [id, hash] : now.levels) {
            std::string name = now.levelNames.count(id) ? now.levelNames.at(id) : id;
            if (!lv.contains(id)) add({"level:" + id, "level", "Nouveau niveau dans la campagne : " + name, "À jouer depuis la carte des planètes.", "", id});
            else if (!newRules && lv[id].is_string() && lv[id].get<std::string>() != hash) {
                auto k = now.keptLevels.find(id);
                if (k != now.keptLevels.end() && k->second.count(lv[id].get<std::string>()))
                    add({"level_kept:" + id + ":" + hash.substr(0, 12), "level_changed", "Niveau modifié sans changement majeur : " + name,
                         "Aucun classement n'est remis à zéro : votre record et les classements restent les mêmes.", "", id});
                else
                    add({"level_changed:" + id + ":" + hash.substr(0, 12), "level_changed", "Niveau modifié : " + name,
                         "Sa nouvelle version change le parcours : les records sont comparés sur la nouvelle version.", "", id});
            }
        }
    }
    // Best times set on another version of a campaign level no longer count: the bundled level
    // of before this update (or a time from before 2.4.0, without fingerprint). 2.49.1: a best
    // time set on a revision downloaded from Cosmic Online is not compared with the bundled
    // file (it was dropped at every start): GameServices::checkRevisionRecords() checks it
    // against the revisions, keeping it on a revision published with « Garder les records ».
    for (const auto& [id, hash] : now.levels) {
        const LevelRecord* r = records.get(id);
        if (!r || r->bestTime <= 0.0f || r->levelHash == hash) continue;
        const std::string before = previous.contains(id) && previous[id].is_string() ? previous[id].get<std::string>() : std::string();
        if (!r->levelHash.empty() && r->levelHash != before) continue;
        // 2.50: an earlier version kept (no major change): the best time stays (never across new rules: 2.112).
        if (auto k = now.keptLevels.find(id); !newRules && k != now.keptLevels.end() && k->second.count(r->levelHash)) continue;
        auto old = records.invalidateBest(id);
        if (!old) continue;
        std::string name = now.levelNames.count(id) ? now.levelNames.at(id) : id;
        // 2.112: new rules of the simulation, not a change of the level.
        std::string text = newRules ? "Les nouvelles règles de la simulation rendent incomparable votre record de " + LevelTimer::format(old->bestTime)
                                    : "Le niveau a changé depuis votre record de " + LevelTimer::format(old->bestTime);
        if (old->bestMedal != Medal::None) text += std::string(" (médaille ") + medalLabel(old->bestMedal) + ")";
        text += " : il ne compte plus. À vous d'en établir un nouveau !";
        add({"record:" + id + ":" + hash.substr(0, 12), "record", "Record perdu : " + name, text, "", id});
    }
    // Remember what was seen.
    Json levels = Json::object();
    for (const auto& [id, hash] : now.levels) levels[id] = hash;
    Json pw = Json::array(), en = Json::array(), bo = Json::array();
    for (const auto& [id, n] : now.powers) pw.push_back(id);
    for (const auto& [id, n] : now.enemies) en.push_back(id);
    for (const auto& [id, n] : now.bosses) bo.push_back(id);
    known_ = {{"levels", levels}, {"powers", pw}, {"enemies", en}, {"bosses", bo}, {"generation", kRankingGeneration}};
    lastVersion_ = gameVersion;
    scanned_ = true;
}

void NewsCenter::noteRevision(const std::string& levelId, const std::string& levelName, const std::string& hash, bool kept,
                              const std::optional<LevelRecord>& old) {
    const std::string tag = hash.substr(0, 12);
    if (kept) {
        add({"level_kept:" + levelId + ":" + tag, "level_changed", "Niveau modifié sans changement majeur : " + levelName,
             "Aucun classement n'est remis à zéro : votre record et les classements restent les mêmes.", "", levelId});
        return;
    }
    if (!old || old->bestTime <= 0.0f) return;
    std::string text;
    if (rulesChanged()) {
        // 2.112: the record stops counting because the rules of the simulation changed (not the level).
        text = "Les nouvelles règles de la simulation rendent incomparable votre record de " + LevelTimer::format(old->bestTime);
        if (old->bestMedal != Medal::None) text += std::string(" (médaille ") + medalLabel(old->bestMedal) + ")";
        text += " : il ne compte plus. À vous d'en établir un nouveau !";
    } else {
        text = "Une nouvelle version du niveau change le parcours : votre record de " + LevelTimer::format(old->bestTime);
        if (old->bestMedal != Medal::None) text += std::string(" (médaille ") + medalLabel(old->bestMedal) + ")";
        text += " ne compte plus. À vous d'en établir un nouveau !";
    }
    add({"record:" + levelId + ":" + tag, "record", "Record perdu : " + levelName, text, "", levelId});
}

void NewsCenter::offerRelease(const std::string& version, int64_t size, const std::string& sha256, const std::string& download,
                              const std::string& notes, const std::string& notesEn) {
    // Asked again every 10 minutes: an installer already offered changes nothing (no write).
    for (const auto& e : items_)
        if (e.id == "update:" + version) return;
    Item it;
    it.id = "update:" + version;
    it.kind = "update";
    it.target = version;
    it.title = "Nouvelle version disponible : " + version;
    it.text = notes.empty() ? "L'installateur est prêt à être téléchargé." : notes;
    if (!notes.empty()) it.textEn = notesEn;
    it.size = size;
    it.sha256 = sha256;
    it.download = download;
    add(it);
    save();
}

int NewsCenter::unread() const {
    int n = 0;
    for (const auto& it : items_) n += it.read ? 0 : 1;
    return n;
}

void NewsCenter::markAllRead() {
    for (auto& it : items_) it.read = true;
    save();
}

}  // namespace cosmic
