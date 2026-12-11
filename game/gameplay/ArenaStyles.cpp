#include "game/gameplay/ArenaStyles.h"

#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/LevelData.h"

namespace cosmic {

namespace {
struct Style {
    const char* boss;
    Color title, glow;
};
// The raids' fifteen (the order of game/raid/EntryFilms.cpp), then the campaign's seven giga-boss; their titles in the
// colours of their arenas (tools/levelgen/entry_films.py: the same as their films').
constexpr Style kStyles[kArenaStyles] = {
    {"skullmaw", {201, 168, 255, 255}, {176, 112, 255, 255}},
    {"dreadfang", {127, 246, 255, 255}, {90, 216, 255, 255}},
    {"pyroclast", {255, 138, 42, 255}, {255, 106, 16, 255}},
    {"heartbreaker", {255, 93, 143, 255}, {255, 45, 106, 255}},
    {"voidworm", {157, 255, 58, 255}, {106, 224, 32, 255}},
    {"graviton", {127, 246, 255, 255}, {74, 184, 255, 255}},
    {"titanus", {255, 176, 80, 255}, {255, 138, 32, 255}},
    {"asterion_coeur", {255, 210, 122, 255}, {255, 176, 48, 255}},
    {"jardinier", {143, 232, 160, 255}, {63, 168, 90, 255}},
    {"colosse_givre", {159, 246, 255, 255}, {90, 216, 255, 255}},
    {"forgeron_fourneau", {255, 180, 106, 255}, {255, 122, 32, 255}},
    {"pelerin", {214, 168, 255, 255}, {154, 96, 255, 255}},
    {"bibliothecaire", {244, 232, 200, 255}, {255, 210, 122, 255}},
    {"sentinelle_cadran", {255, 224, 138, 255}, {255, 192, 64, 255}},
    {"innomme", {200, 160, 255, 255}, {138, 96, 255, 255}},
    {"kraken", {120, 220, 255, 255}, {40, 150, 220, 255}},
    {"liche", {190, 255, 210, 255}, {90, 220, 150, 255}},
    {"monolithe", {230, 220, 200, 255}, {200, 170, 120, 255}},
    {"phenix", {255, 200, 90, 255}, {255, 120, 40, 255}},
    {"pyrrhax", {255, 150, 70, 255}, {255, 80, 30, 255}},
    {"singularis", {200, 150, 255, 255}, {120, 80, 255, 255}},
    {"titan", {255, 210, 140, 255}, {255, 150, 60, 255}},
};
}  // namespace

int arenaStyleOf(const std::string& boss) {
    for (int k = 0; k < kArenaStyles; ++k)
        if (boss == kStyles[k].boss) return k;
    return -1;
}

const char* arenaStyleBoss(int style) { return style >= 0 && style < kArenaStyles ? kStyles[style].boss : ""; }

namespace {
std::vector<std::string> idsOf(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ',' || c == ';' || c == ' ') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}
}  // namespace

int arenaStyleOfObject(const LevelData& level, const std::string& objectId) {
    const LevelObject* o = objectId.empty() ? nullptr : level.findObject(objectId);
    return o && o->type == "enemy" ? arenaStyleOf(o->propStr("enemy")) : -1;
}

void styleDoors(GameWorld& w, const std::vector<std::string>& ids, int style) {
    if (style < 0) return;
    for (const std::string& id : ids)
        if (auto* d = dynamic_cast<DoorEntity*>(w.entity(id))) d->setStyle(w, style);
}

void styleArenaDoors(GameWorld& w) {
    for (const LevelObject& o : w.level().objects) {
        if (o.type != "combat_zone") continue;
        int style = -1;
        for (const std::string& id : idsOf(o.propStr("waves")))
            if (style < 0) style = arenaStyleOfObject(w.level(), id);
        if (style >= 0) styleDoors(w, idsOf(o.propStr("doors")), style);
    }
}

ArenaColors arenaColors(int style) {
    ArenaColors c;
    if (style < 0 || style >= kArenaStyles) return c;
    c.title = kStyles[style].title;
    c.glow = kStyles[style].glow;
    return c;
}

}  // namespace cosmic
