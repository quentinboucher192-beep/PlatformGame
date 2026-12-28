#include "game/outremonde/Retouche.h"

#include <set>

namespace cosmic::outremonde {

namespace {

constexpr float kMarge = 64.0f;  // the rock of the rooms around, as far as the editor shows it

/// The room's box as roomAt reads it (a recoin with the pit dug under its floor).
Rect boite(const Room& r) {
    Rect b = r.rect;
    if (r.id.starts_with("recoin_")) b.h += 32.0f;
    return b;
}

}  // namespace

LevelData salleAEditer(const LevelData& world, const Layout& layout, int room) {
    LevelData l;
    if (room < 0 || room >= static_cast<int>(layout.rooms.size())) return l;
    const Room& salle = layout.rooms[static_cast<size_t>(room)];
    // What the world looks and sounds like; not its records, medals or films.
    l.id = "retouche_" + salle.id;
    l.name = salle.id;  // its name, as the lists of the admin mode write it
    l.planet = world.planet;
    l.author = world.author;
    l.difficulty = world.difficulty;
    l.music = world.music;
    l.bossMusic = world.bossMusic;
    l.ambience = world.ambience;
    l.ambientLight = world.ambientLight;
    l.background = world.background;
    l.backgroundColor = world.backgroundColor;
    l.timerMode = TimerMode::Unlimited;
    l.startPowers = world.startPowers;
    l.maxPowers = world.maxPowers;
    l.cameraZoom = world.cameraZoom;
    l.powerKeys = world.powerKeys;
    l.layers = world.layers;
    LevelLayer autour;
    autour.id = kRetoucheAutour;
    autour.name = "Autour de la salle (non modifiable)";
    autour.order = 11;  // over the terrain, under the gameplay
    autour.locked = true;
    l.layers.push_back(autour);
    const Rect b = boite(salle);
    l.bounds = {b.x - kMarge, b.y - kMarge, b.w + 2 * kMarge, b.h + 2 * kMarge};
    std::set<std::string> siens;
    for (const LevelObject& o : world.objects) {
        if (!o.rect.intersects(l.bounds)) continue;
        if (layout.roomAt(o.rect.center()) == room) {
            l.objects.push_back(o);
            siens.insert(o.id);
        } else if (o.type == "solid" || o.type == "oneway") {
            l.objects.push_back(o);
            l.objects.back().layer = kRetoucheAutour;
        }
    }
    for (const LevelEvent& e : world.events)
        if (siens.contains(e.source)) l.events.push_back(e);
    if (l.countObjects("player_start") == 0) {
        LevelObject start;
        start.id = kRetoucheDepart;
        start.type = "player_start";
        start.layer = "gameplay";
        start.rect = Rect::fromBottomCenter(salle.arrivee.value_or(Vec2{b.x + b.w / 2, b.bottom() - 64.0f}), {10, 22});
        l.objects.push_back(start);
    }
    l.metadata["retouche"] = {{"salle", salle.id}, {"rect", {salle.rect.x, salle.rect.y, salle.rect.w, salle.rect.h}}, {"recoin", salle.id.starts_with("recoin_")}};
    return l;
}

namespace {

/// The room's box of `edited` (metadata.retouche), as roomAt reads it.
std::optional<Rect> boiteDe(const LevelData& edited) {
    const Json r = jfield(edited.metadata, "retouche");
    const Json box = jfield(r, "rect");
    if (!box.is_array() || box.size() != 4) return std::nullopt;
    for (const Json& v : box)
        if (!v.is_number()) return std::nullopt;
    Rect b{box[0].get<float>(), box[1].get<float>(), box[2].get<float>(), box[3].get<float>()};
    if (jfield(r, "recoin") == true) b.h += 32.0f;
    return b;
}

bool envoye(const LevelObject& o) { return o.layer != kRetoucheAutour && o.id != kRetoucheDepart; }

}  // namespace

std::vector<std::string> horsDeLaSalle(const LevelData& edited) {
    std::vector<std::string> out;
    const auto b = boiteDe(edited);
    for (const LevelObject& o : edited.objects)
        if (envoye(o) && (!b || !b->contains(o.rect.center()))) out.push_back(o.id);
    return out;
}

Json retoucheDe(const LevelData& edited) {
    Json objects = Json::array(), events = Json::array();
    std::set<std::string> ids;
    for (const LevelObject& o : edited.objects)
        if (envoye(o)) {
            objects.push_back(o.toJson());
            ids.insert(o.id);
        }
    for (const LevelEvent& e : edited.events)
        if (ids.contains(e.source)) events.push_back(e.toJson());
    const Json r = jfield(edited.metadata, "retouche");
    return {{"room", jfield(r, "salle")}, {"rect", jfield(r, "rect")}, {"objects", std::move(objects)}, {"events", std::move(events)}};
}

}  // namespace cosmic::outremonde
