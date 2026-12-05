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
        if (x.boss == BossState::Fallen) ++d.fallen;
        d.worlds.push_back(std::move(x));
    }
    d.finalOpen = d.fallen >= static_cast<int>(h.worlds.size()) && !h.worlds.empty();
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
    d.finalOpen = jget<bool>(answer.value("final", Json::object()), "open", false);
    return d;
}

}  // namespace cosmic::raid
