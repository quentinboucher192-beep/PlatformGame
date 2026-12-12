#include "game/raid/RaidBranch.h"

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <memory>
#include <mutex>

#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "engine/core/Tasks.h"

namespace cosmic::raid {

namespace {
Rect rectOf(const Json& a) {
    if (!a.is_array() || a.size() != 4) return {};
    return {a[0].get<float>(), a[1].get<float>(), a[2].get<float>(), a[3].get<float>()};
}
}  // namespace

const char* missionKindId(MissionKind k) {
    switch (k) {
        case MissionKind::Carry: return "carry";
        case MissionKind::Wind: return "wind";
        case MissionKind::Hold: return "hold";
        case MissionKind::Defend: return "defend";
    }
    return "carry";
}

bool Branch::parseCatalog(const Json& j, std::string* error) {
    auto fail = [&](const std::string& e) {
        if (error) *error = e;
        return false;
    };
    if (!j.is_object()) return fail("catalogue de la branche illisible");
    id = jstr(j, "id");
    name = jstr(j, "name");
    gigaboss = jstr(j, "gigaboss");
    raid = jstr(j, "raid", "asterion");  // raid 2: « horloger »
    revision = jget<int>(j, "revision", 0);
    startZone = jget<int>(j, "start_zone", 1);
    generatorsNeeded = jget<int>(j, "generators_needed", 2);
    zones.clear();
    edges.clear();
    objectives.clear();
    for (const auto& z : j.value("zones", Json::array())) {
        ZoneInfo i;
        i.id = jget<int>(z, "id", 0);
        i.name = jstr(z, "name");
        i.sub = jstr(z, "sub");
        i.level = jstr(z, "level");
        i.inside = jstr(z, "inside");
        i.event = jstr(z, "event");
        i.mapPos = {jget<float>(z, "x", 0.0f), jget<float>(z, "y", 0.0f)};
        i.secret = jget<bool>(z, "secret", false);
        i.boss = jget<bool>(z, "boss", false);
        i.groupsRequired = jget<int>(z, "groups_required", 1);
        if (i.id != static_cast<int>(zones.size()) + 1) return fail("zones de la branche dans le désordre");
        zones.push_back(i);
    }
    for (const auto& e : j.value("edges", Json::array()))
        edges.push_back({jget<int>(e, "a", 0), jget<int>(e, "b", 0), jstr(e, "lock"), jget<bool>(e, "secret", false)});
    lockTexts.clear();
    const Json locks = j.value("lock_texts", Json::object());  // 2.68 (kept alive while iterating)
    for (const auto& it : locks.items())
        lockTexts[it.key()] = {jstr(it.value(), "hint"), jstr(it.value(), "message"), jstr(it.value(), "objective")};
    for (const auto& o : j.value("objectives", Json::array())) {
        ObjectiveInfo i;
        i.id = jstr(o, "id");
        i.index = jget<int>(o, "index", -1);
        i.zone = jget<int>(o, "zone", 0);
        i.label = jstr(o, "label");
        i.optional = jget<bool>(o, "optional", false);
        i.role = jstr(o, "role");
        i.pair = jstr(o, "pair");
        i.mission = jstr(o, "mission");  // raid 2
        i.weight = jget<int>(o, "weight", 0);
        if (i.index != static_cast<int>(objectives.size()) || i.index >= kLinkBit0) return fail("objectifs de la branche dans le désordre");
        objectives.push_back(i);
    }
    if (zones.empty() || id.empty()) return fail("branche vide");
    return true;
}

bool Branch::load(const std::filesystem::path& dir, std::string* error) {
    auto cat = FileUtil::loadJson(dir / "branch.json");
    if (!cat || !parseCatalog(*cat, error)) {
        if (error && error->empty()) *error = "branch.json introuvable";
        return false;
    }
    levels.clear();
    rules.clear();
    for (const ZoneInfo& z : zones) {
        auto j = FileUtil::loadJson(dir / z.level);
        std::string e;
        std::optional<LevelData> l = j ? LevelData::fromJson(*j, &e) : std::nullopt;
        if (!l) {
            if (error) *error = z.level + " : " + (e.empty() ? "introuvable" : e);
            return false;
        }
        levels.push_back(std::move(*l));
        rules.push_back(parseZoneRules(levels.back(), *this));
    }
    // 2.75: the armory (zone 0), when the branch has one.
    armoryLevel.reset();
    // Optional files (a world of the Échappement and a trial arena have no armory): absent without a word in the log.
    if (auto j = FileUtil::loadJsonIfExists(dir / "armory.json")) {
        std::string e;
        if (std::optional<LevelData> l = LevelData::fromJson(*j, &e)) {
            armoryLevel = std::move(*l);
            armoryRules = parseZoneRules(*armoryLevel, *this);
            armoryRules.zone = 0;
            armoryInfo = ZoneInfo{};
            armoryInfo.id = 0;
            armoryInfo.name = "Vestiaire";
            armoryInfo.level = "armory.json";
        }
    }
    // 2.78: the armory before the lair (zone kLairArmory, between the expedition and the gigaboss's arena).
    lairArmoryLevel.reset();
    if (auto j = FileUtil::loadJsonIfExists(dir / "armory_lair.json")) {
        std::string e;
        if (std::optional<LevelData> l = LevelData::fromJson(*j, &e)) {
            lairArmoryLevel = std::move(*l);
            lairArmoryRules = parseZoneRules(*lairArmoryLevel, *this);
            lairArmoryRules.zone = kLairArmory;
            lairArmoryInfo = ZoneInfo{};
            lairArmoryInfo.id = kLairArmory;
            lairArmoryInfo.name = "Vestiaire de l'antre";
            lairArmoryInfo.level = "armory_lair.json";
            // On the maps: between the lair and the zone before it.
            const ZoneInfo* lair = nullptr;
            for (const ZoneInfo& z : zones)
                if (z.boss) lair = &z;
            const ZoneInfo* before = lair ? zone(lair->id - 1) : nullptr;
            if (lair && before) lairArmoryInfo.mapPos = (lair->mapPos + before->mapPos) * 0.5f;
            lairArmoryInfo.sub = "zone de passage · pouvoirs pour le gigaboss";
        }
    }
    return true;
}

std::filesystem::path Branch::builtinDir(const std::string& part) {
    const bool safe = !part.empty() && part.find_first_not_of("abcdefghijklmnopqrstuvwxyz_") == std::string::npos;
    if (!safe) return {};
    const std::filesystem::path raids = Paths::dataDir() / "raids";
    // Raid 2 (docs/HORLOGER.md): « horloger_<dir> » is a world of the Échappement (data/raids/horloger/<dir>); its
    // revision with the raid's (horloger.json), as a branch has the titan's.
    if (part.rfind("horloger_", 0) == 0) return raids / "horloger" / part.substr(9);
    // Raid « L'Horloger »: a gigaboss's trial arena (data/raids/essais/<part>, docs/HORLOGER.md « Le Jardinier »),
    // when Asterion has no branch of that name.
    std::error_code ec;
    if (!std::filesystem::exists(raids / "asterion" / part / "branch.json", ec) && std::filesystem::exists(raids / "essais" / part / "branch.json", ec))
        return raids / "essais" / part;
    return raids / "asterion" / part;
}

const Branch* Branch::builtin(const std::string& part) {
    // Each branch once (null when it cannot be read); the titan's links attached.
    static std::mutex mutex;
    static std::map<std::string, std::unique_ptr<Branch>> loaded;
    std::lock_guard<std::mutex> lock(mutex);
    auto it = loaded.find(part);
    if (it == loaded.end()) {
        auto b = std::make_unique<Branch>();
        const std::filesystem::path dir = builtinDir(part);
        const bool world = !dir.empty() && part.rfind("horloger_", 0) == 0;
        const bool trial = !dir.empty() && !world && dir.parent_path().filename() == "essais";
        if (dir.empty() || !b->load(dir)) b.reset();
        if (b && world) {
            b->part = part;
            if (auto h = FileUtil::loadJson(Paths::dataDir() / "raids/horloger/horloger.json")) {
                b->titanRevision = jget<int>(*h, "revision", 0);
                for (const auto& wj : h->value("worlds", Json::array()))
                    if (jstr(wj, "part") == part) {
                        b->law = jstr(wj, "law");
                        b->calm = jstr(wj, "calm");
                    }
            }
        } else if (b) {
            b->part = part;
            if (!trial)
                if (auto titan = FileUtil::loadJson(Paths::dataDir() / "raids/asterion/titan.json")) b->attachTitan(*titan);
        }
        it = loaded.emplace(part, std::move(b)).first;
    }
    return it->second.get();
}

void Branch::attachTitan(const Json& titan) {
    titanRevision = jget<int>(titan, "revision", 0);
    effects.clear();
    for (const auto& l : titan.value("links", Json::array())) {
        if (jstr(l, "to") != id) continue;
        EffectInfo e;
        e.id = jstr(l, "id");
        e.kind = jstr(l, "kind");
        e.label = jstr(l, "label");
        e.bit = jget<int>(l, "bit", -1);
        if (e.bit < kLinkBit0 || e.bit >= 32) continue;
        for (const auto& z : l.value("zones", Json::array()))
            if (z.is_number_integer()) e.zones.push_back(z.get<int>());
        for (const auto& o : l.value("objects", Json::array()))
            if (o.is_string()) e.objects.push_back(o.get<std::string>());
        for (const auto& f : l.value("from", Json::array())) e.from.emplace_back(jstr(f, "branch"), jstr(f, "objective_id"));
        effects.push_back(std::move(e));
    }
    // 2.74 (phase 6): the gigaboss of each zone knows the links acting on its branch (the Cœur
    // d'Asterion reads its « modifier » links: the parts of the titan fallen).
    for (ZoneRules& z : rules) {
        z.gigaboss.titanLinks.clear();
        for (const EffectInfo& e : effects) z.gigaboss.titanLinks[e.id] = e.bit;
    }
}

bool EffectInfo::inZone(int z) const { return std::find(zones.begin(), zones.end(), z) != zones.end(); }

const EffectInfo* Branch::effect(const std::string& eid) const {
    for (const auto& e : effects)
        if (e.id == eid) return &e;
    return nullptr;
}

bool Branch::hazardOff(int zid, uint32_t mask) const {
    if (horloger() && repaired(mask)) return true;  // raid 2: the world repaired, its law of time calms down
    for (const auto& e : effects)
        if (e.kind == "hazard_off" && on(mask, e) && e.inZone(zid)) return true;
    return false;
}

Branch::AmbushCount Branch::ambushes(int zid, uint32_t mask) const {
    AmbushCount c;
    for (const ObjectiveInfo& o : objectives) {
        if (o.zone != zid || o.role != "ambush") continue;
        ++c.total;
        if (!done(mask, o.index)) ++c.left;
    }
    return c;
}

std::string Branch::ambushesLeftText(const AmbushCount& c) {
    return "Embuscades restantes : " + std::to_string(c.left) + " sur " + std::to_string(c.total);
}

bool Branch::ambushesOpenLair(int zid) const {
    const std::string lock = "ambushes:" + std::to_string(zid);
    for (const EdgeInfo& e : edges) {
        if (e.lock != lock) continue;
        const ZoneInfo* a = zone(e.a);
        const ZoneInfo* b = zone(e.b);
        if ((a && a->boss) || (b && b->boss)) return true;
    }
    return false;
}

LockText Branch::lockText(const std::string& lock) const {
    if (auto it = lockTexts.find(lock); it != lockTexts.end()) return it->second;
    // The BRAS DROIT (its catalog has no texts): its two generators, the forearm's lever.
    if (lock == "generators")
        return {"il faut les deux générateurs", "Les deux générateurs tournent : le Poignet-verrou s'ouvre",
                "allumer les deux générateurs (Veine, Avant-bras)"};
    if (lock == "shortcut")
        return {"le levier de l'avant-bras l'ouvre", "Le raccourci Veine – Avant-bras est ouvert", "raccourci fermé (le levier est dans l'Avant-bras)"};
    if (lock.rfind("ambushes:", 0) == 0) {  // 2.78: the catalogs say it too (lock_texts)
        // Titan 9: the gate of a zone that does not lead to a lair (the entry's guard) opens the way on.
        if (!ambushesOpenLair(std::atoi(lock.c_str() + 9)))
            return {"toutes les vagues de l'embuscade de la zone doivent être vaincues", "L'embuscade est vaincue : les passages vers la suite s'ouvrent",
                    "vaincre l'embuscade de la zone (toutes ses vagues)"};
        return {"toutes les vagues de toutes les embuscades de la zone doivent être vaincues", "Toutes les embuscades sont vaincues : l'antre s'ouvre",
                "vaincre toutes les embuscades de la zone"};
    }
    if (lock.rfind("link:", 0) == 0) {
        const EffectInfo* e = effect(lock.substr(5));
        return {"une autre branche du titan l'ouvre", e ? e->label : std::string(), "fermé : une autre branche du titan l'ouvre"};
    }
    if (lock == "repair")  // raid 2 (the catalogs say it too: lock_texts)
        return {"le portail s'ouvre quand le monde est réparé", "Le monde est réparé : le portail du puits s'ouvre !", "réparer le monde (toutes ses missions)"};
    return {};
}

const Titan* Titan::builtin() {
    static std::once_flag once;
    static Titan titan;
    static bool ok = false;
    std::call_once(once, [] {
        auto j = FileUtil::loadJson(Paths::dataDir() / "raids/asterion/titan.json");
        ok = j && titan.parse(*j);
    });
    return ok ? &titan : nullptr;
}

bool Titan::parse(const Json& j, std::string* error) {
    if (!j.is_object() || jstr(j, "format") != "cosmic.raid_titan") {
        if (error) *error = "titan.json illisible";
        return false;
    }
    revision = jget<int>(j, "revision", 0);
    branches.clear();
    for (const auto& b : j.value("branches", Json::array())) branches.push_back({jstr(b, "part"), jstr(b, "id"), jstr(b, "dir")});
    links = j.value("links", Json::array());
    // 2.74 (phase 6): its heart (the final fight), apart from the seven branches.
    const Json hj = j.value("heart", Json::object());
    heart = {};
    if (hj.is_object()) heart = TitanBranch{jstr(hj, "part"), jstr(hj, "id"), jstr(hj, "dir")};
    return !branches.empty();
}

const TitanBranch* Titan::branch(const std::string& part) const {
    for (const auto& b : branches)
        if (b.part == part) return &b;
    return nullptr;
}

const std::vector<const Branch*>& Branch::all() {
    // The titan's catalog (titan.json) lists its branches in the order of its body: a branch added
    // there (and to the game's data) appears in every list built from this one.
    static std::once_flag once;
    static std::vector<const Branch*> list;
    std::call_once(once, [] {
        if (const Titan* t = Titan::builtin()) {
            for (const TitanBranch& tb : t->branches)
                if (const Branch* b = builtin(tb.part)) list.push_back(b);
            // 2.74 (phase 6): its heart last (the administrators' tests list it after the seven branches).
            if (!t->heart.part.empty())
                if (const Branch* b = builtin(t->heart.part)) list.push_back(b);
        }
        if (list.empty())
            if (const Branch* b = builtin()) list.push_back(b);
    });
    return list;
}

const std::vector<const Branch*>& Branch::trials() {
    static std::once_flag once;
    static std::vector<const Branch*> list;
    std::call_once(once, [] {
        std::vector<std::string> names;
        std::error_code ec;
        const std::filesystem::path dir = Paths::dataDir() / "raids" / "essais";
        for (const auto& e : std::filesystem::directory_iterator(dir, ec))
            if (e.is_directory(ec) && std::filesystem::exists(e.path() / "branch.json")) names.push_back(e.path().filename().string());
        std::sort(names.begin(), names.end());  // the same order on every computer
        for (const std::string& n : names)
            if (const Branch* b = builtin(n)) list.push_back(b);
    });
    return list;
}

const std::vector<const Branch*>& Branch::testable() {
    static std::once_flag once;
    static std::vector<const Branch*> list;
    std::call_once(once, [] {
        list = all();
        for (const Branch* b : trials()) list.push_back(b);
    });
    return list;
}

std::future<size_t> Branch::warmUp() {
    return COSMIC_ASYNC([] { return testable().size(); });
}

std::vector<const Branch*> Branch::ofParts(const std::vector<std::string>& parts) {
    std::vector<const Branch*> out;
    for (const std::string& p : parts)
        if (const Branch* b = builtin(p); b && std::find(out.begin(), out.end(), b) == out.end()) out.push_back(b);
    return out;
}

bool Branch::isFinal() const { return part == kHeartPart || part == kInnommePart; }

bool Branch::trial() const {
    const auto& t = trials();
    return std::find(t.begin(), t.end(), this) != t.end();
}

const Branch* Branch::testableById(const std::string& idOrPart) {
    for (const Branch* b : testable())
        if (b->id == idOrPart) return b;
    for (const Branch* b : testable())
        if (b->part == idOrPart) return b;
    return nullptr;
}

const Branch* Branch::byId(const std::string& bid) {
    for (const Branch* b : all())
        if (b->id == bid) return b;
    if (bid.rfind("horloger_", 0) == 0) return builtin(bid);  // raid 2: a world (its id is its part)
    for (const Branch* b : trials())  // raid « L'Horloger »: a gigaboss's trial arena (« essai_jardinier »)
        if (b->id == bid) return b;
    return nullptr;
}

const ZoneInfo* Branch::zone(int zid) const {
    if (zid == 0) return armoryLevel ? &armoryInfo : nullptr;  // 2.75: the armory
    if (zid == kLairArmory) return lairArmoryLevel ? &lairArmoryInfo : nullptr;  // 2.78
    return zid >= 1 && zid <= static_cast<int>(zones.size()) ? &zones[static_cast<size_t>(zid - 1)] : nullptr; }

const ObjectiveInfo* Branch::objective(const std::string& oid) const {
    for (const auto& o : objectives)
        if (o.id == oid) return &o;
    return nullptr;
}

int Branch::objectiveIndex(const std::string& oid) const {
    const ObjectiveInfo* o = objective(oid);
    return o ? o->index : -1;
}

const LevelData* Branch::level(int zid) const {
    if (zid == 0) return armoryLevel ? &*armoryLevel : nullptr;  // 2.75: the armory
    if (zid == kLairArmory) return lairArmoryLevel ? &*lairArmoryLevel : nullptr;  // 2.78
    return zid >= 1 && zid <= static_cast<int>(levels.size()) ? &levels[static_cast<size_t>(zid - 1)] : nullptr; }

const ZoneRules* Branch::zoneRules(int zid) const {
    if (zid == 0) return armoryLevel ? &armoryRules : nullptr;  // 2.75: the armory
    if (zid == kLairArmory) return lairArmoryLevel ? &lairArmoryRules : nullptr;  // 2.78
    return zid >= 1 && zid <= static_cast<int>(rules.size()) ? &rules[static_cast<size_t>(zid - 1)] : nullptr; }

int Branch::generators(uint32_t mask) const {
    int n = 0;
    for (const auto& o : objectives)
        if (o.role == "generator" && done(mask, o.index)) ++n;
    return n;
}

bool Branch::shortcut(uint32_t mask) const {
    for (const auto& o : objectives)
        if (o.role == "shortcut" && done(mask, o.index)) return true;
    return false;
}

int Branch::repair(uint32_t mask) const {
    int total = 0, sum = 0;
    for (const auto& o : objectives) {
        if (o.role != "mission") continue;
        total += std::max(0, o.weight);
        if (done(mask, o.index)) sum += std::max(0, o.weight);
    }
    return total > 0 ? std::clamp(sum * 100 / total, 0, 100) : 0;
}

bool Branch::repaired(uint32_t mask) const {
    bool any = false;
    for (const auto& o : objectives) {
        if (o.role != "mission") continue;
        any = true;
        if (!done(mask, o.index)) return false;
    }
    return any;
}

std::vector<const ObjectiveInfo*> Branch::missions() const {
    std::vector<const ObjectiveInfo*> out;
    for (const auto& o : objectives)
        if (o.role == "mission") out.push_back(&o);
    return out;
}

bool Branch::lockOpen(const std::string& lock, uint32_t mask) const {
    if (lock.empty()) return true;
    if (lock == "repair") {
        // Raid 2: the portal of a world opens once it is repaired (every mission) and every ambush of it beaten (never one
        // left behind: titan 9's rule); the server's raidHorloger.ts reads the same.
        if (!repaired(mask)) return false;
        for (const auto& o : objectives)
            if (o.role == "ambush" && !done(mask, o.index)) return false;
        return true;
    }
    if (lock == "generators") return generators(mask) >= generatorsNeeded;
    if (lock == "shortcut") return shortcut(mask);
    if (lock.rfind("objective:", 0) == 0) return done(mask, objectiveIndex(lock.substr(10)));
    if (lock.rfind("ambushes:", 0) == 0) {  // 2.78: every ambush of the zone beaten (all their waves)
        const AmbushCount c = ambushes(std::atoi(lock.c_str() + 9), mask);
        return c.total > 0 && c.left == 0;
    }
    if (lock.rfind("link:", 0) == 0) {  // 2.68: opened from another branch of the titan
        const EffectInfo* e = effect(lock.substr(5));
        return e && e->kind == "open" && on(mask, *e);
    }
    return false;  // "sealed" or unknown: closed
}

bool Branch::controlled(int zid, uint32_t mask) const {
    bool any = false;
    for (const auto& o : objectives) {
        if (o.zone != zid || o.optional) continue;
        any = true;
        if (!done(mask, o.index)) return false;
    }
    return any;
}

std::vector<bool> Branch::reachable(uint32_t mask) const {
    std::vector<bool> r(zones.size() + 1, false);
    if (!zone(startZone)) return r;
    std::deque<int> todo{startZone};
    r[static_cast<size_t>(startZone)] = true;
    while (!todo.empty()) {
        const int z = todo.front();
        todo.pop_front();
        for (const auto& e : edges) {
            if (e.a != z && e.b != z) continue;
            const int other = e.a == z ? e.b : e.a;
            if (other < 1 || other >= static_cast<int>(r.size()) || r[static_cast<size_t>(other)] || !lockOpen(e.lock, mask)) continue;
            r[static_cast<size_t>(other)] = true;
            todo.push_back(other);
        }
    }
    return r;
}

std::vector<const EdgeInfo*> Branch::edgesOf(int zid) const {
    std::vector<const EdgeInfo*> out;
    for (const auto& e : edges)
        if (e.a == zid || e.b == zid) out.push_back(&e);
    return out;
}

std::string Branch::pairDone(const ObjectiveInfo& o, uint32_t mask) const {
    if (o.pair.empty()) return {};
    for (const auto& x : objectives)
        if (x.index != o.index && x.pair == o.pair && done(mask, x.index)) return x.id;
    return {};
}

ZoneRules parseZoneRules(const LevelData& level, const Branch& b) {
    ZoneRules z;
    const Json raid = level.metadata.value("raid", Json::object());
    z.zone = jget<int>(raid, "zone", 0);
    const Json spawns = raid.value("spawns", Json::object());  // kept alive while iterating
    for (const auto& it : spawns.items()) {
        std::vector<Vec2>& list = z.spawns[it.key()];
        for (const auto& p : it.value())
            if (p.is_array() && p.size() == 2) list.push_back({p[0].get<float>(), p[1].get<float>()});
    }
    for (const auto& p : raid.value("passages", Json::array()))
        z.passages.push_back({jstr(p, "id"), jget<int>(p, "to", 0), rectOf(p.value("rect", Json())), jstr(p, "lock"), jstr(p, "door"), jstr(p, "plate"),
                              jget<int>(p, "via", -1)});
    for (const auto& pt : raid.value("route", Json::array()))  // 2.78
        if (pt.is_array() && pt.size() >= 2) z.route.push_back({pt[0].get<float>(), pt[1].get<float>()});
    for (const auto& o : raid.value("objectives", Json::array())) {
        ZoneObjective zo{jstr(o, "id"), jstr(o, "source"), jstr(o, "trigger"), -1};
        zo.index = b.objectiveIndex(zo.id);
        if (zo.index >= 0) z.objectives.push_back(zo);
    }
    const Json magma = raid.value("magma", Json());
    if (magma.is_object()) {
        z.magma.present = true;
        z.magma.zone = jstr(magma, "zone");
        z.magma.period = std::max(10.0f, jget<float>(magma, "period", 90.0f));
        z.magma.first = jget<float>(magma, "first", 45.0f);
        z.magma.warn = jget<float>(magma, "warn", 3.0f);
        z.magma.duration = std::min(z.magma.period - 1.0f, jget<float>(magma, "duration", 8.0f));
        if (!jstr(magma, "name").empty()) z.magma.name = jstr(magma, "name");
        if (!jstr(magma, "hint").empty()) z.magma.hint = jstr(magma, "hint");
        if (!jstr(magma, "message").empty()) z.magma.message = jstr(magma, "message");
    }
    for (const auto& c : raid.value("coop", Json::array())) {  // 2.68
        CoopPlate p;
        p.id = jstr(c, "id");
        p.label = jstr(c, "label");
        p.message = jstr(c, "message");
        p.action = jstr(c, "action", "open");
        p.rect = rectOf(c.value("rect", Json()));
        p.players = std::clamp(jget<int>(c, "players", 2), 1, kMaxInstancePlayers);
        p.echoes = std::clamp(jget<int>(c, "echoes", 0), 0, kMaxInstancePlayers);  // la Forge: echoes of Nova it needs besides
        for (const auto& t : c.value("targets", Json::array()))
            if (t.is_string()) p.targets.push_back(t.get<std::string>());
        p.group = jstr(c, "group");  // 2.68 (phase 3): plates held together
        for (const auto& a : c.value("ambushes", Json::array()))  // 2.81.2: the ambushes before it
            if (a.is_string()) {
                p.ambushes.push_back(a.get<std::string>());
                p.ambushIndex.push_back(b.objectiveIndex(p.ambushes.back()));
            }
        z.coops.push_back(std::move(p));
    }
    for (const auto& g : raid.value("gates", Json::array())) {  // titan 12: the ambush gates
        AmbushGate a;
        a.id = jstr(g, "id");
        a.rect = rectOf(g.value("rect", Json()));
        for (const auto& d : g.value("doors", Json::array()))
            if (d.is_string()) a.doors.push_back(d.get<std::string>());
        for (const auto& x : g.value("ambushes", Json::array()))
            if (x.is_string()) {
                a.ambushes.push_back(x.get<std::string>());
                a.ambushIndex.push_back(b.objectiveIndex(a.ambushes.back()));
            }
        z.gates.push_back(std::move(a));
    }
    for (const auto& c : raid.value("checkpoints", Json::array()))
        if (c.is_string()) z.checkpoints.push_back(c.get<std::string>());
    // Raid 2 (docs/HORLOGER.md §17): its floors. A floor holds its room and the slab it stands on (two tiles under its
    // top), so the limit between a floor and the one under it is the bottom of its slab.
    const Json grid = raid.value("grid", Json());
    if (grid.is_object()) {
        const Json tops = grid.value("tops", Json::array());
        const float slab = grid.value("slab", 32.0f);
        for (size_t k = 1; k < tops.size(); ++k)
            if (tops[k].is_number()) z.floorLimits.push_back(tops[k].get<float>() + slab);
    }
    // Raid 2 (docs/HORLOGER.md): the world's well and its missions.
    const Json well = raid.value("well", Json());
    if (well.is_object()) {
        z.well.present = true;
        z.well.rect = rectOf(well.value("rect", Json()));
        z.well.mechanism = rectOf(well.value("mechanism", Json()));
        z.well.portal = jstr(well, "portal");
        for (const auto& b : well.value("balconies", Json::array())) z.well.balconies.push_back(rectOf(b));
    }
    for (const auto& m : raid.value("missions", Json::array())) {
        MissionRules r;
        r.id = jstr(m, "id");
        r.index = b.objectiveIndex(r.id);
        if (r.index < 0) continue;
        const std::string kind = jstr(m, "kind");
        r.kind = kind == "wind" ? MissionKind::Wind : kind == "hold" ? MissionKind::Hold : kind == "defend" ? MissionKind::Defend : MissionKind::Carry;
        r.label = jstr(m, "label");
        if (const ObjectiveInfo* o = b.objective(r.id); o && r.label.empty()) r.label = o->label;
        r.piece = jstr(m, "piece", "rouage");
        for (const auto& a : m.value("ambushes", Json::array()))
            if (a.is_string()) {
                r.ambushes.push_back(a.get<std::string>());
                r.ambushIndex.push_back(b.objectiveIndex(r.ambushes.back()));
            }
        r.target = z.well.mechanism;  // Carry: the central mechanism
        if (m.contains("mechanism")) r.target = rectOf(m.value("mechanism", Json()));
        if (m.contains("lever")) r.target = rectOf(m.value("lever", Json()));
        for (const auto& p : m.value("pieces", Json::array()))
            if (p.is_array() && p.size() == 2) r.pieces.push_back({p[0].get<float>(), p[1].get<float>()});
        r.need = std::clamp(jget<int>(m, "need", static_cast<int>(r.pieces.size())), 0, static_cast<int>(r.pieces.size()));
        for (const auto& k : m.value("keys", Json::array())) r.keys.push_back(rectOf(k));
        r.seconds = std::clamp(jget<float>(m, "seconds", r.seconds), 3.0f, 600.0f);
        for (const auto& p : m.value("plates", Json::array()))
            r.plates.push_back({rectOf(p.value("rect", Json())), std::clamp(jget<int>(p, "players", 1), 1, kMaxInstancePlayers)});
        r.hp = std::clamp(jget<int>(m, "hp", r.hp), 1, 10000);
        r.radius = std::clamp(jget<float>(m, "radius", r.radius), 8.0f, 1000.0f);
        r.damage = std::clamp(jget<int>(m, "damage", r.damage), 0, 1000);
        r.every = std::clamp(jget<float>(m, "every", r.every), 2.0f, 600.0f);
        for (const auto& wv : m.value("waves", Json::array())) {
            std::vector<MissionSpawn> wave;
            for (const auto& e : wv) {
                const Json at = e.value("at", Json());
                if (at.is_array() && at.size() == 2) wave.push_back({jstr(e, "enemy"), {at[0].get<float>(), at[1].get<float>()}});
            }
            if (!wave.empty()) r.waves.push_back(std::move(wave));
        }
        if (r.kind == MissionKind::Carry && r.pieces.empty()) continue;
        if (r.kind == MissionKind::Wind && r.keys.empty()) continue;
        z.missions.push_back(std::move(r));
    }
    // Raid 2, les Archives Figées: its registers (three mechanisms, a clock, a door).
    for (const auto& q : raid.value("sequences", Json::array())) {
        SequenceRules r;
        r.id = jstr(q, "id");
        r.index = b.objectiveIndex(r.id);
        for (const auto& l : q.value("levers", Json::array()))
            if (l.is_string()) r.levers.push_back(l.get<std::string>());
        r.clock = jstr(q, "clock");
        r.door = jstr(q, "door");
        r.book = rectOf(q.value("book", Json()));
        r.room = rectOf(q.value("room", Json()));
        for (const auto& a : q.value("ambushes", Json::array()))
            if (a.is_string()) r.ambushes.push_back(a.get<std::string>());
        if (r.index < 0 || r.levers.size() != 3 || r.door.empty()) continue;
        z.sequences.push_back(std::move(r));
    }
    for (const auto& r : raid.value("instability", Json::array())) {  // le Cadran Central: its rooms that change rule
        RuleRoom room;
        room.id = jstr(r, "id");
        room.clock = jstr(r, "clock");
        room.rect = rectOf(r.value("rect", Json()));
        room.hour = std::clamp(jget<float>(r, "hour", 4.0f), 0.5f, 60.0f);
        for (const auto& x : r.value("rules", Json::array())) {
            RuleRoom::Rule rule;
            rule.name = jstr(x, "name");
            rule.factor = std::clamp(jget<float>(x, "factor", 1.0f), 0.05f, 4.0f);
            for (const auto& t : x.value("targets", Json::array()))
                if (t.is_string()) rule.targets.push_back(t.get<std::string>());
            room.rules.push_back(std::move(rule));
        }
        if (room.rules.empty() || room.rules.size() > 12 || room.clock.empty()) continue;
        room.span = std::clamp(jget<int>(r, "span", 12 / static_cast<int>(room.rules.size())), 1, 12 / static_cast<int>(room.rules.size()));
        z.instability.push_back(std::move(room));
    }
    const Json sealed = raid.value("sealed", Json());
    if (sealed.is_object()) {
        z.sealedDoor = jstr(sealed, "door");
        z.sealedLabel = jstr(sealed, "label");
    }
    // 2.68: the arena of a gigaboss (the seven branches write the same format).
    const Json arena = raid.value("arena", Json());
    if (arena.is_object()) {
        z.arena.present = true;
        z.arena.rect = rectOf(arena.value("rect", Json()));
        z.arena.floor = jget<float>(arena, "floor", 0.0f);
        z.arena.door = jstr(arena, "door");
        const Json entry = arena.value("entry", Json());
        if (entry.is_array() && entry.size() == 2) z.arena.entry = {entry[0].get<float>(), entry[1].get<float>()};
        z.arenaBoss = jstr(arena, "boss");  // raid 2: the enemy it waits for (« jardinier »)
        const Json bossAt = arena.value("boss_at", Json());
        if (bossAt.is_array() && bossAt.size() == 2) z.arenaBossAt = {bossAt[0].get<float>(), bossAt[1].get<float>()};
    }
    // 2.68: the gigaboss of the zone, its vents and its weak points.
    const Json giga = raid.value("gigaboss", Json());
    if (giga.is_object()) {
        GigabossRules& g = z.gigaboss;
        g.boss = jstr(giga, "boss");
        g.name = jstr(giga, "name");
        g.objective = jstr(giga, "objective");
        g.present = !g.boss.empty();
        for (const auto& v : giga.value("vents", Json::array())) {
            g.ventIds.push_back(jstr(v, "id"));
            g.vents.push_back(rectOf(v.value("rect", Json())));
        }
        const Json carapace = giga.value("carapace", Json::array());
        if (carapace.is_array() && carapace.size() == 2) {
            g.carapaceFrom = carapace[0].get<int>();
            g.carapaceUntil = carapace[1].get<int>();
        }
        g.hold = std::clamp(jget<float>(giga, "hold", g.hold), 0.5f, 10.0f);
        g.reopen = std::clamp(jget<float>(giga, "reopen", g.reopen), 3.0f, 60.0f);
        g.exposed = std::clamp(jget<float>(giga, "exposed", g.exposed), 2.0f, 30.0f);
        g.exposedMult = std::clamp(jget<float>(giga, "exposedMult", g.exposedMult), 1.0f, 4.0f);
        const Json jet = giga.value("jet", Json());
        if (jet.is_object()) {
            g.jetPeriod = std::clamp(jget<float>(jet, "period", g.jetPeriod), 2.0f, 30.0f);
            g.jetWarn = std::clamp(jget<float>(jet, "warn", g.jetWarn), 0.2f, g.jetPeriod * 0.5f);
            g.jetTime = std::clamp(jget<float>(jet, "duration", g.jetTime), 0.1f, g.jetPeriod * 0.4f);
            g.jetHeight = jget<float>(jet, "height", g.jetHeight);
            g.jetDamage = jget<float>(jet, "damage", g.jetDamage);
        }
        const Json fists = giga.value("fists", Json());
        if (fists.is_object()) {
            for (const auto& v : fists.value("periods", Json::array()))
                if (v.is_number()) g.fistPeriods.push_back(std::clamp(v.get<float>(), 2.0f, 60.0f));
            g.fistWarn = std::clamp(jget<float>(fists, "warn", g.fistWarn), 0.5f, 4.0f);
            g.fistWidth = std::clamp(jget<float>(fists, "width", g.fistWidth), 16.0f, 160.0f);
            g.fistDamage = jget<float>(fists, "damage", g.fistDamage);
        }
        g.weakEnemy = jstr(giga, "weakEnemy");
        for (const auto& p : giga.value("weakSpots", Json::array()))
            if (p.is_array() && (p.size() == 2 || p.size() == 3)) {
                g.weakSpots.push_back({p[0].get<float>(), p[1].get<float>()});
                // 2.69 (phase 4B): a spot may name its own enemy (Skullmaw's eyes and its crystal).
                g.weakEnemies.push_back(p.size() == 3 && p[2].is_string() ? p[2].get<std::string>() : std::string());
            }
        g.weakShare = std::clamp(jget<float>(giga, "weakShare", g.weakShare), 0.0f, 0.2f);
        g.hpPerPlayer = std::clamp(jget<float>(giga, "hpPerPlayer", g.hpPerPlayer), 0.0f, 2.0f);
        g.hpScale = std::clamp(jget<float>(giga, "hpScale", g.hpScale), 0.05f, 4.0f);  // titan 13
        g.weakHpPerPlayer = std::clamp(jget<float>(giga, "weakHpPerPlayer", g.weakHpPerPlayer), 0.0f, 2.0f);
        g.pressurePerPlayer = std::clamp(jget<float>(giga, "pressurePerPlayer", g.pressurePerPlayer), 0.0f, 0.3f);
        // 2.69 (phase 4B): the routine of the other gigaboss, their texts, the objectives they read.
        g.routine = jstr(giga, "routine");
        g.extra = giga;
        const Json links = giga.value("links", Json::object());  // kept alive while its items are read
        for (const auto& [name, id] : links.items())
            if (id.is_string()) g.links[name] = b.objectiveIndex(id.get<std::string>());
        if (fists.is_object()) g.fistName = jstr(fists, "name", g.fistName);
        if (fists.is_object()) g.fistRise = jget<bool>(fists, "rise", false);  // 2.69: out of the ground
        if (jet.is_object()) g.jetName = jstr(jet, "name", g.jetName);
        g.fallText = jstr(giga, "fallText", g.fallText);
        g.goneText = jstr(giga, "goneText", g.goneText);
        g.fx = jstr(giga, "fx", g.fx);
        g.summary = jstr(giga, "summary", g.summary);
    }
    return z;
}

}  // namespace cosmic::raid
