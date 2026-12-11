#include "game/raid/Horloger.h"

#include <algorithm>
#include <mutex>

#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "game/raid/RaidBranch.h"

namespace cosmic::raid {

bool Horloger::parse(const Json& j, std::string* error) {
    if (!j.is_object() || jstr(j, "format") != "cosmic.raid_horloger") {
        if (error) *error = "horloger.json illisible";
        return false;
    }
    revision = jget<int>(j, "revision", 0);
    minutes = std::clamp(jget<int>(j, "minutes", 120), 10, 600);
    name = jstr(j, "name", "L'HORLOGER");
    worlds.clear();
    for (const auto& w : j.value("worlds", Json::array())) {
        HorlogerWorld x;
        x.part = jstr(w, "part");
        x.dir = jstr(w, "dir");
        x.hour = std::clamp(jget<int>(w, "hour", 12), 1, 12);
        x.name = jstr(w, "name");
        x.law = jstr(w, "law");
        x.calm = jstr(w, "calm");
        x.boss = jstr(w, "boss");
        x.bossEnemy = jstr(w, "boss_enemy");
        x.reason = jstr(w, "reason");
        x.color = Color::fromHex(jstr(w, "color"), Color{255, 210, 122, 255});
        x.open = jget<bool>(w, "open", false);
        if (!x.part.empty()) worlds.push_back(std::move(x));
    }
    const Json f = j.value("final", Json::object());
    finalId = jstr(f, "id");
    finalName = jstr(f, "name");
    finalDescription = jstr(f, "description");
    finalSealed = jstr(f, "sealed");
    finalDir = jstr(f, "dir");
    finalOpen = jget<bool>(f, "open", false) && !finalId.empty();
    const Json in = j.value("innomme", Json::object());
    innommeName = jstr(in, "name");
    innommeDescription = jstr(in, "description");
    if (worlds.empty() && error) *error = "aucun monde";
    return !worlds.empty();
}

const Horloger* Horloger::builtin() {
    static std::once_flag once;
    static Horloger h;
    static bool ok = false;
    std::call_once(once, [] {
        auto j = FileUtil::loadJson(Paths::dataDir() / "raids/horloger/horloger.json");
        ok = j && h.parse(*j);
    });
    return ok ? &h : nullptr;
}

const HorlogerWorld* Horloger::world(const std::string& part) const {
    for (const HorlogerWorld& w : worlds)
        if (w.part == part) return &w;
    return nullptr;
}

const Branch* Horloger::branchOf(const HorlogerWorld& w) { return w.open ? Branch::builtin(w.part) : nullptr; }

int Horloger::indexOf(const std::string& part) const {
    for (size_t k = 0; k < worlds.size(); ++k)
        if (worlds[k].part == part) return static_cast<int>(k);
    return -1;
}

const char* innommeStateText(InnommeState s) {
    switch (s) {
        case InnommeState::Sealed: return "scellé";
        case InnommeState::Open: return "ouvert";
        case InnommeState::Pushed: return "repoussé";
    }
    return "scellé";
}

const char* bossStateText(BossState s) {
    switch (s) {
        case BossState::Asleep: return "endormi";
        case BossState::Awake: return "éveillé";
        case BossState::Fallen: return "tombé";
    }
    return "endormi";
}

BossState bossStateOf(const Branch& b, uint32_t mask) {
    for (const ObjectiveInfo& o : b.objectives)
        if (o.role == "gigaboss" && Branch::done(mask, o.index)) return BossState::Fallen;
    return b.lockOpen("repair", mask) ? BossState::Awake : BossState::Asleep;
}

std::map<std::string, uint32_t>& localMasks() {
    static std::map<std::string, uint32_t> masks;
    return masks;
}

std::vector<std::string>& localRepairs() {
    static std::vector<std::string> parts;
    return parts;
}

bool& localSixFallen() {
    static bool six = false;
    return six;
}

void noteLocalRepair(const std::string& part, bool repaired) {
    std::vector<std::string>& r = localRepairs();
    if (repaired && std::find(r.begin(), r.end(), part) == r.end()) r.push_back(part);
}

std::vector<int> localOrder(const Horloger& h) {
    std::vector<int> out;
    for (const std::string& p : localRepairs())
        if (const int k = h.indexOf(p); k >= 0 && std::find(out.begin(), out.end(), k) == out.end()) out.push_back(k);
    for (int k = 0; k < static_cast<int>(h.worlds.size()); ++k)
        if (std::find(out.begin(), out.end(), k) == out.end()) out.push_back(k);
    return out;
}

void markSixFallen(const Horloger& h) {
    for (const HorlogerWorld& w : h.worlds) {
        if (const Branch* b = Horloger::branchOf(w)) {
            uint32_t all = 0;
            for (const ObjectiveInfo& o : b->objectives)
                if (o.index >= 0 && o.index < 32) all |= 1u << o.index;
            localMasks()[w.part] |= all;
        }
        noteLocalRepair(w.part, true);
    }
    localSixFallen() = true;
}

DomeState localDome(const Horloger& h, const std::map<std::string, uint32_t>& masks) {
    DomeState d;
    d.local = true;
    for (const HorlogerWorld& w : h.worlds) {
        DomeWorld x;
        x.world = &w;
        const Branch* b = Horloger::branchOf(w);
        x.open = b != nullptr;
        x.reason = x.open ? std::string() : w.reason;
        if (b) {
            const auto it = masks.find(w.part);
            const uint32_t m = it != masks.end() ? it->second : 0u;
            x.repair = b->repair(m);
            for (const ObjectiveInfo* o : b->missions())
                x.missions.push_back({o->id, o->label, o->mission, o->weight, Branch::done(m, o->index), Branch::done(m, o->index) ? "vous" : ""});
            x.boss = bossStateOf(*b, m);
            x.bossHealth = x.boss == BossState::Fallen ? 0 : 10000;
        }
        if (localSixFallen()) {
            // The administrators' test state: the six guardians fallen (a world still closed too).
            x.boss = BossState::Fallen;
            x.bossHealth = 0;
        }
        if (x.boss == BossState::Fallen) ++d.fallen;
        d.worlds.push_back(std::move(x));
    }
    d.finalOpen = d.fallen >= static_cast<int>(h.worlds.size()) && !h.worlds.empty() && h.finalOpen;
    d.order = localOrder(h);
    bool pushed = false;
    if (const Branch* fb = h.finalOpen ? Branch::builtin(h.finalId) : nullptr) {
        const auto it = masks.find(h.finalId);
        if (it != masks.end())
            for (const ObjectiveInfo& o : fb->objectives)
                pushed = pushed || (o.role == "gigaboss" && Branch::done(it->second, o.index));
    }
    d.innomme = pushed ? InnommeState::Pushed : d.finalOpen ? InnommeState::Open : InnommeState::Sealed;
    d.innommeHealth = pushed ? 0 : 10000;
    return d;
}

DomeState domeFromServer(const Horloger& h, const Json& answer) {
    DomeState d;
    const Json worlds = answer.value("worlds", Json::array());
    for (const HorlogerWorld& w : h.worlds) {
        DomeWorld x;
        x.world = &w;
        x.reason = w.reason;
        for (const auto& s : worlds) {
            if (jstr(s, "part") != w.part) continue;
            x.open = jget<bool>(s, "open", false) && Horloger::branchOf(w) != nullptr;
            if (!jstr(s, "reason").empty()) x.reason = jstr(s, "reason");
            x.repair = std::clamp(jget<int>(s, "repair", 0), 0, 100);
            for (const auto& m : s.value("missions", Json::array()))
                x.missions.push_back({jstr(m, "id"), jstr(m, "label"), jstr(m, "kind"), jget<int>(m, "weight", 0), jget<bool>(m, "done", false), jstr(m, "by")});
            const std::string boss = jstr(s.value("boss", Json::object()), "state", "endormi");
            x.boss = boss == "tombe" ? BossState::Fallen : boss == "eveille" ? BossState::Awake : BossState::Asleep;
            x.bossHealth = std::clamp(jget<int>(s.value("boss", Json::object()), "health", 10000), 0, 10000);
            x.groups = std::max(0, jget<int>(s, "groups", 0));
            x.mine = jget<bool>(s, "mine", false);
        }
        if (x.open) x.reason.clear();
        if (x.boss == BossState::Fallen) ++d.fallen;
        d.worlds.push_back(std::move(x));
    }
    const Json fin = answer.value("final", Json::object());
    d.finalOpen = jget<bool>(fin, "open", false) && h.finalOpen;
    d.finalGroups = std::max(0, jget<int>(fin, "groups", 0));
    d.finalMine = jget<bool>(fin, "mine", false);
    const Json inn = answer.value("innomme", Json::object());
    const std::string st = jstr(inn, "state", "scelle");
    d.innomme = st == "repousse" ? InnommeState::Pushed : st == "ouvert" && d.finalOpen ? InnommeState::Open : InnommeState::Sealed;
    d.innommeHealth = std::clamp(jget<int>(inn, "health", 10000), 0, 10000);
    for (const auto& p : answer.value("order", Json::array()))
        if (p.is_string())
            if (const int k = h.indexOf(p.get<std::string>()); k >= 0 && std::find(d.order.begin(), d.order.end(), k) == d.order.end()) d.order.push_back(k);
    return d;
}

}  // namespace cosmic::raid
