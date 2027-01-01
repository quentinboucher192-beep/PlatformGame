// 2.191: L'Outremonde (docs/OUTREMONDE.md) — the world as tools/levelgen/outremonde.py builds it, what the save keeps
// from a visit to the next, and what can be reached with which power.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <sstream>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Perf.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/BossStories.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/LevelAnalyzer.h"
#include "game/outremonde/Monde.h"
#include "game/outremonde/ObjetsMonde.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/PauseMap.h"

using namespace cosmic;
using outremonde::Layout;
using outremonde::Save;

namespace {
constexpr float kDt = 1.0f / 120.0f;

ContentDatabase& content() {
    static ContentDatabase c;
    static bool loaded = false;
    if (!loaded) {
        c.reload();
        loaded = true;
    }
    return c;
}

LevelData world() {
    std::string err;
    auto level = outremonde::loadLevel(&err);
    if (!level) std::printf("  Outremonde illisible : %s\n", err.c_str());
    CHECK(level.has_value());
    return level ? *level : LevelData{};
}

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

const LevelObject* firstOf(const LevelData& l, const char* type, const char* power = nullptr) {
    for (const LevelObject& o : l.objects)
        if (o.type == type && (!power || o.propStr("power") == power)) return &o;
    return nullptr;
}

Vec2 feet(const LevelObject& o) { return {o.rect.center().x, o.rect.bottom()}; }

/// What only a form of Nova reaches (metadata « passages », étape 3): walked in test_outremonde_formes.cpp.
std::vector<Rect> formPassages(const LevelData& level) {
    std::vector<Rect> out;
    if (const Json ps = jfield(jfield(level.metadata, "outremonde"), "passages"); ps.is_array())
        for (const Json& p : ps)
            if (const Json r = jfield(p, "rect"); r.is_array() && r.size() == 4)
                out.push_back({r[0].get<float>(), r[1].get<float>(), r[2].get<float>(), r[3].get<float>()});
    return out;
}
bool within(const std::vector<Rect>& rects, const LevelObject& o) {
    return std::any_of(rects.begin(), rects.end(), [&](const Rect& r) { return r.contains(o.rect.center()); });
}

/// The ids of « targets », « doors »...
/// What carries Nova, as the model of LevelAnalyzer can read it. It knows floors, platforms where they rest, walls, ladders,
/// updrafts, bounce pads and grapple points; a zip line, the way of a moving platform, a platform on the beat, a clock's
/// hand, a pendulum and a cannon's shot are nothing to it, and a treasure kept behind one of them would be told out of reach.
/// Each becomes platforms where it can hold her feet: generous like the model (it only adds supports, so what is out of
/// reach here is out of reach), never a proof that the ride can be done (tools/levelgen/outremonde_preuve.py). What goes
/// one way only (a zip line, a bubble) holds her where it arrives, never back up; a shot stops at the first rock or door;
/// what is hidden or waits to be turned on carries nothing.
LevelData withCarriers(LevelData level) {
    std::vector<LevelObject> more;
    int n = 0;
    auto step = [&](const LevelObject& from, Vec2 feet, float w) {
        const Rect r{feet.x - w * 0.5f, feet.y, w, 16.0f};
        if (!level.bounds.containsRect(r)) return;
        LevelObject o;
        o.id = "porteur_" + std::to_string(n++) + "_" + from.id;
        o.type = "oneway";
        o.layer = "terrain";
        o.rect = r;
        o.props = Json::object();
        more.push_back(std::move(o));
    };
    auto along = [&](const LevelObject& from, Vec2 a, Vec2 b, float w) {
        const int parts = std::max(1, static_cast<int>(std::ceil((b - a).length() / 16.0f)));
        for (int i = 0; i <= parts; ++i) step(from, a + (b - a) * (static_cast<float>(i) / static_cast<float>(parts)), w);
    };
    // One way only: the model's own one-way link, a portal whose twin does not answer (LevelAnalyzer, « warp »).
    auto ride = [&](const LevelObject& from, Vec2 a, Vec2 b) {
        LevelObject in, out;
        out.id = "porteur_" + std::to_string(n++) + "_" + from.id;
        out.type = in.type = "portal";
        out.layer = in.layer = "terrain";
        out.rect = {b.x - 8.0f, b.y - 32.0f, 16.0f, 32.0f};
        out.props = Json::object();
        in.id = "porteur_" + std::to_string(n++) + "_" + from.id;
        in.rect = {a.x - 16.0f, a.y - 40.0f, 32.0f, 48.0f};
        in.props = Json::object({{"link", out.id}});
        if (!level.bounds.containsRect(in.rect) || !level.bounds.containsRect(out.rect)) return;
        more.push_back(std::move(in));
        more.push_back(std::move(out));
    };
    const float kPi = 3.14159265f;
    const auto blocked = [&](Vec2 p) {
        for (const LevelObject& s : level.objects)
            if ((s.type == "solid" || s.type == "door") && s.prop<bool>("collision", true) && s.rect.contains(p)) return true;
        return false;
    };
    for (const LevelObject& o : level.objects) {
        const Rect r = o.rect;
        if (o.prop<bool>("hidden", false) || !o.prop<bool>("active", true)) continue;
        if (o.type == "zipline") {  // ZiplineEntity: her hands on the line, her feet 2 px + her height (22) under it
            const bool left = o.propStr("dir", "right") == "left";
            ride(o, {left ? r.right() : r.x, r.y + 24.0f}, {left ? r.x : r.right(), r.bottom() + 24.0f});  // it only goes down, start to end
        } else if (o.type == "bubble") {  // it bursts at the end of its way and is born again at the start
            step(o, {r.center().x, r.y}, r.w);
            ride(o, {r.center().x, r.y}, Vec2{r.center().x, r.y} + Vec2{o.prop<float>("dx", 128.0f), o.prop<float>("dy", 0.0f)});
        } else if (o.type == "moving_platform") {  // MovingPlatformEntity: from its place to dx, dy, or around
            const float dx = o.prop<float>("dx", 128.0f), dy = o.prop<float>("dy", 0.0f);
            const Vec2 top{r.center().x, r.y};
            if (o.prop<bool>("orbit", false))
                for (int i = 0; i < 64; ++i) {
                    const float a = 2.0f * kPi * static_cast<float>(i) / 64.0f;
                    step(o, {top.x + std::cos(a) * std::abs(dx), top.y + std::sin(a) * std::abs(dy)}, r.w);
                }
            else along(o, top, top + Vec2{dx, dy}, r.w);
        } else if (o.type == "beat_platform") {  // there half of the time: there
            step(o, {r.center().x, r.y}, r.w);
        } else if (o.type == "clock_hand") {  // ClockHandEntity::surfaceAt: its bar, while it leans less than maxSlope
            const float length = std::max(16.0f, o.prop<float>("length", 160.0f)), back = std::max(0.0f, o.prop<float>("back", 32.0f));
            const float slope = std::clamp(o.prop<float>("maxSlope", 40.0f), 5.0f, 75.0f);
            for (float deg = -slope; deg <= slope; deg += 5.0f)
                for (const float side : {-1.0f, 1.0f}) {
                    const Vec2 d{side * std::cos(deg * kPi / 180.0f), std::sin(deg * kPi / 180.0f)};
                    along(o, r.center() - d * back, r.center() + d * length, 16.0f);
                }
        } else if (o.type == "pendulum") {  // PendulumEntity::bobAt: its weight, from one end of the swing to the other
            const float length = std::max(16.0f, r.h - 8.0f), amplitude = std::clamp(o.prop<float>("amplitude", 40.0f), 0.0f, 85.0f);
            for (float deg = -amplitude; deg <= amplitude; deg += 2.5f)
                step(o, Vec2{r.center().x, r.y} + Vec2{std::sin(deg * kPi / 180.0f), std::cos(deg * kPi / 180.0f)} * length - Vec2{0.0f, 6.0f},
                     std::max(16.0f, r.w));
        } else if (o.type == "cannon") {  // CannonEntity: shot straight along « dir » for « range » px, falling from there
            const std::string dir = o.propStr("dir", "up");
            Vec2 d{dir.find("right") != std::string::npos ? 1.0f : dir.find("left") != std::string::npos ? -1.0f : 0.0f,
                   dir.find("up") != std::string::npos ? -1.0f : 0.0f};
            if (d.length() > 0.0f) {
                d = d / d.length();
                const float range = std::max(16.0f, o.prop<float>("range", 240.0f));
                for (float t = 0.0f; t <= range && !blocked(feet(o) + d * t - Vec2{0.0f, 12.0f}); t += 16.0f) step(o, feet(o) + d * t, 16.0f);
            }
        }
    }
    level.objects.insert(level.objects.end(), more.begin(), more.end());
    return level;
}

std::vector<std::string> split(std::string ids) {
    std::replace_if(ids.begin(), ids.end(), [](char c) { return c == ',' || c == ';'; }, ' ');
    std::istringstream in(ids);
    std::vector<std::string> v;
    for (std::string id; in >> id;) v.push_back(id);
    return v;
}
}  // namespace

TEST_CASE("outremonde: the save comes back as written, a damaged one gives what can be read") {
    Save s;
    s.visited = {"seuil", "r0_1"};
    s.taken = {"fragment_10_20", "coeur_-3_4"};
    s.reussies = {"r0_1", "r-2_3"};
    s.powers = {"dash", "triple_jump"};
    s.balise = "balise_1168_616";
    s.mapCols = 5;
    s.mapRows = 3;
    s.map = {1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0};  // starts with cells seen: an empty first run
    const Save b = Save::fromJson(Json::parse(s.toJson().dump()));  // through the text of a file
    CHECK(b.visited == s.visited);
    CHECK(b.taken == s.taken);
    CHECK(b.reussies == s.reussies);
    CHECK(b.powers == s.powers);
    CHECK(b.balise == s.balise);
    CHECK(b.mapCols == 5 && b.mapRows == 3);
    CHECK(b.map == s.map);
    // On this computer.
    std::error_code ec;
    std::filesystem::remove(Save::file(), ec);
    CHECK(Save::load().visited.empty());  // no file: a new player
    CHECK(s.write());
    CHECK(Save::load().taken == s.taken);
    CHECK(Save::load().map == s.map);
    CHECK(Save::load().reussies == s.reussies);
    std::filesystem::remove(Save::file(), ec);
    // Nothing found yet; not a save at all.
    const Save e = Save::fromJson(Save{}.toJson());
    CHECK(e.visited.empty() && e.map.empty() && e.mapCols == 0);
    CHECK(Save::fromJson(Json(42)).visited.empty());
    CHECK(Save::fromJson(Json::array()).taken.empty());
    // Each field alone: the wrong ones are dropped, the others kept.
    Json j = s.toJson();
    j["map"]["runs"] = Json::array({0, 2, 3});  // too short for 5 × 3
    j["powers"] = Json::array({"dash", "dash", 7, std::string(65, 'x'), "glide"});
    j["visited"] = Json::array({"seuil", "", 3, std::string(65, 'x')});
    j["checkpoint"] = std::string(65, 'x');
    const Save d = Save::fromJson(j);
    CHECK(d.map.empty() && d.mapCols == 0 && d.mapRows == 0);
    CHECK(d.powers == std::vector<std::string>({"dash", "glide"}));
    CHECK(d.visited == std::set<std::string>({"seuil"}));
    CHECK(d.balise.empty());
    CHECK(d.taken == s.taken);
    CHECK(d.reussies == s.reussies);
    // The rooms done: the wrong names dropped; a list of another shape, a save from before the key: none, still version 1.
    j["reussies"] = Json::array({"r0_1", "", 7, nullptr, Json::object(), std::string(65, 'x')});
    CHECK(Save::fromJson(j).reussies == std::set<std::string>({"r0_1"}));
    for (const Json& other : {Json("r0_1"), Json(3), Json{{"r0_1", true}}, Json(nullptr)}) {
        j["reussies"] = other;
        CHECK(Save::fromJson(j).reussies.empty() && Save::fromJson(j).visited == d.visited);
    }
    j.erase("reussies");
    CHECK(Save::fromJson(j).reussies.empty() && !Save::fromJson(j).newer);
    CHECK(jget<int>(s.toJson(), "version", 0) == 1);
    // Runs that overflow, negative, not whole, not a list; a map too large to be one.
    for (const Json& runs : {Json::array({0, 16}), Json::array({-1, 16}), Json::array({7.5, 7.5}), Json("x"),
                             Json::array({1000000000, 1000000000})}) {
        Json k = s.toJson();
        k["map"]["runs"] = runs;
        CHECK(Save::fromJson(k).map.empty());
    }
    Json big = s.toJson();
    big["map"]["columns"] = 100000;
    big["map"]["rows"] = 100000;
    CHECK(Save::fromJson(big).map.empty());
    CHECK(Save::fromJson(big).visited == s.visited);
}

// The file on the disk is never lost to a game that cannot read all of it.
TEST_CASE("outremonde: a file cut short is kept aside, a later step's keys and a later version's file stay as they are") {
    std::error_code ec;
    const std::filesystem::path file = Save::file();
    std::filesystem::path aside = file;
    aside += ".corrupt";
    Save s;
    s.visited = {"seuil", "r0_1"};
    s.taken = {"fragment_10_20"};
    // Cut short (the power went off), emptied, not a save: kept aside whole, and a new player's save written beside it.
    const std::string whole = s.toJson().dump(2);
    for (const std::string& text : {whole.substr(0, whole.size() - 25), std::string(), std::string("[1, 2]")}) {
        std::filesystem::remove(aside, ec);
        CHECK(FileUtil::writeTextAtomic(file, text));
        CHECK(Save::load().visited.empty());
        CHECK(!std::filesystem::exists(file, ec));
        CHECK(FileUtil::readText(aside) == text);
        CHECK(Save{}.write());
        CHECK(std::filesystem::exists(file, ec));
        CHECK(FileUtil::readText(aside) == text);
    }
    // Neither read nor kept aside (the way aside is taken, as when another program holds the file): never written over.
    std::filesystem::remove(aside, ec);
    std::filesystem::create_directories(aside / "held", ec);
    CHECK(FileUtil::writeTextAtomic(file, "[1, 2]"));
    const Save held = Save::load();
    CHECK(held.newer);
    CHECK(held.write());
    CHECK(FileUtil::readText(file) == "[1, 2]");
    std::filesystem::remove_all(aside, ec);
    std::filesystem::remove(aside, ec);
    // The keys a later step keeps in this file: written back as they were read, the known ones as they are now.
    Json j = s.toJson();
    j["lives"] = 3;
    j["bag"] = Json::array({"cle_rouge", "potion"});
    j["forms"] = Json{{"worn", "loup"}};
    CHECK(FileUtil::writeTextAtomic(file, j.dump(2)));
    Save k = Save::load();
    CHECK(!k.newer);
    CHECK(k.visited == s.visited);
    k.taken.insert("coeur_-3_4");
    k.balise = "balise_1168_616";
    CHECK(k.write());
    const Json back = Json::parse(FileUtil::readText(file).value_or("null"));
    CHECK(back.is_object() && back.size() == j.size());
    CHECK(jfield(back, "lives") == j["lives"] && jfield(back, "bag") == j["bag"] && jfield(back, "forms") == j["forms"]);
    CHECK(jget<int>(back, "version", 0) == 1 && jstr(back, "checkpoint") == k.balise && jfield(back, "taken").size() == 2);
    CHECK(Save::load().taken == k.taken);
    // A later version's file (here a known key in another shape): read as far as understood, never written over.
    j["version"] = 2;
    j["checkpoint"] = Json{{"room", "r0_1"}};
    const std::string later = j.dump(2);
    CHECK(FileUtil::writeTextAtomic(file, later));
    Save n = Save::load();
    CHECK(n.newer);
    CHECK(n.visited == s.visited && n.balise.empty());
    n.visited.insert("r3_4");
    CHECK(n.write());  // nothing to do, not a failure
    CHECK(FileUtil::readText(file) == later);
    CHECK(!std::filesystem::exists(aside, ec));
    std::filesystem::remove(file, ec);
    // In the game the file is written behind: read back at once, on disk yet or not (a fall right after a first find).
    perf::setMainThread();
    const bool was = FileUtil::writeBehind();
    FileUtil::setWriteBehind(true);
    CHECK(k.write());
    CHECK(Save::load().taken == k.taken);
    FileUtil::flushWrites();
    FileUtil::setWriteBehind(was);
    CHECK(Save::load().taken == k.taken);
    CHECK(!std::filesystem::exists(aside, ec));
    std::filesystem::remove(file, ec);
}

TEST_CASE("outremonde: the world as built — rooms, regions, what is kept, no giga boss") {
    const LevelData level = world();
    if (level.objects.empty()) return;
    CHECK(level.id == outremonde::kLevelId);
    CHECK(level.livesAllowed() == 0);  // dying costs the way back from the last balise, nothing else
    const Layout lay = Layout::of(level);
    CHECK(lay.rooms.size() >= 50);
    CHECK(lay.regions.size() >= 2);
    CHECK(lay.count("seuil") == 1);
    CHECK(lay.count("gardien") >= 1);
    CHECK(lay.count("cachee") >= 5);
    CHECK(lay.count("sanctuaire") >= 2);
    CHECK(lay.count("") == static_cast<int>(lay.rooms.size()));
    std::set<std::string> ids;
    for (size_t i = 0; i < lay.rooms.size(); ++i) {
        const outremonde::Room& r = lay.rooms[i];
        CHECK(!r.id.empty() && r.id.size() <= 64);
        CHECK(ids.insert(r.id).second);
        CHECK(lay.region(r.region) != nullptr);
        const bool inside = r.rect.w > 0.0f && r.rect.h > 0.0f && r.rect.x >= level.bounds.x && r.rect.y >= level.bounds.y &&
                            r.rect.right() <= level.bounds.right() && r.rect.bottom() <= level.bounds.bottom();
        if (!inside) std::printf("  salle hors du monde : %s\n", r.id.c_str());
        CHECK(inside);
        for (size_t k = i + 1; k < lay.rooms.size(); ++k) {
            const bool overlap = r.rect.expanded(-1.0f).intersects(lay.rooms[k].rect.expanded(-1.0f));
            if (overlap) std::printf("  salles superposées : %s et %s\n", r.id.c_str(), lay.rooms[k].id.c_str());
            CHECK(!overlap);
        }
    }
    for (const outremonde::Region& r : lay.regions) CHECK(!r.id.empty() && !r.name.empty());
    // Nova arrives in the Seuil.
    const LevelObject* start = firstOf(level, "player_start");
    CHECK(start != nullptr);
    if (start) {
        const int at = lay.roomAt(start->rect.center());
        CHECK(at >= 0 && lay.rooms[static_cast<size_t>(at)].kind == "seuil");
    }
    // What is kept for good is named by its place (a save stays right when the world is built again), once; every
    // balise is in a room; the creatures exist, and none of them is a giga boss (their fights would never end here).
    std::set<std::string> kept;
    int shards = 0, balises = 0, guardians = 0, tablets = 0;
    for (const LevelObject& o : level.objects) {
        if (outremonde::keptOnceTaken(o) || o.type == "checkpoint") {
            const bool named = o.id.size() <= 64 && o.id.find('_') != std::string::npos && kept.insert(o.id).second;
            if (!named) std::printf("  objet gardé sans nom stable : %s (%s)\n", o.id.c_str(), o.type.c_str());
            CHECK(named);
            const bool inRoom = lay.roomAt(o.rect.center()) >= 0;
            if (!inRoom) std::printf("  objet gardé hors des salles : %s\n", o.id.c_str());
            CHECK(inRoom);
        }
        shards += o.type == "shard";
        balises += o.type == "checkpoint";
        tablets += o.type == "power_unlock";
        if (o.type != "enemy") continue;
        const EnemyDefinition* def = content().enemy(o.propStr("enemy"));
        if (!def) std::printf("  créature inconnue : %s\n", o.propStr("enemy").c_str());
        CHECK(def != nullptr);
        if (!def) continue;
        CHECK(!isGigaBoss(*def));
        if (o.prop<bool>("boss", false)) ++guardians;
    }
    CHECK(shards >= 300);
    CHECK(balises >= 8);
    CHECK(tablets >= 3);
    // The card of a room made from the catalogue (docs/OUTREMONDE_SALLES.md): all its fields, each in its bounds. The
    // rooms of the first deliveries have none of them.
    const Json om = jfield(level.metadata, "outremonde");
    std::set<std::string> ends;
    int champions = 0;  // 2.201: a champion's arena holds a boss too, outside any den
    for (const Json& r : jfield(om, "rooms")) {
        const std::string id = jstr(r, "id"), type = jstr(r, "type");
        champions += type == "champion";
        bool ok = true;
        if (!r.contains("type")) {
            // (2.206: an ordinary room may have its ambush, « reussie » below)
            for (const char* k : {"variante", "mecanique", "tension", "recompense", "mortelle", "ferme"}) ok = ok && !r.contains(k);
        } else {
            auto whole = [&](const char* k, int lo, int hi) {
                const Json v = jfield(r, k);
                return v.is_number_integer() && v.get<int>() >= lo && v.get<int>() <= hi;
            };
            auto among = [&](const char* k, const std::set<std::string>& known) {
                const Json v = jfield(r, k);
                return v.is_string() && known.contains(v.get<std::string>());
            };
            ok = !type.empty() && type.size() <= 64 && type.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string::npos &&
                 whole("variante", 1, 5) && whole("tension", 0, 3) && among("mecanique", {"", "lianes", "sous_plateformes", "troncs"}) &&
                 among("recompense", {"eclats", "coeur", "coffre", "objet", "cle", "raccourci", "relique", "aucune"}) &&
                 jfield(r, "mortelle").is_boolean() && jfield(r, "ferme").is_boolean();
        }
        if (r.contains("reussie")) {  // one event ends one room (Layout::reussiePar gives the first)
            const Json fin = jfield(r, "reussie"), objets = jfield(fin, "objets");
            ok = ok && !jstr(fin, "source").empty() && !jstr(fin, "trigger").empty() && objets.is_object() &&
                 ends.insert(jstr(fin, "source") + " " + jstr(fin, "trigger")).second;
            for (const Json& v : objets) ok = ok && (v.is_null() || v.is_object());
        }
        if (!ok) std::printf("  fiche de salle fausse : %s\n", r.dump().c_str());
        CHECK(ok);
    }
    CHECK(guardians == lay.count("gardien") + champions);
    // Nothing hidden stays hidden for ever: a guardian's defeat shows it (her reward is not taken over her head), or the
    // event that ends its room — which then shows it at the next visits too.
    int rewards = 0;
    for (const LevelObject& o : level.objects) {
        if (!o.prop<bool>("hidden", false)) continue;
        if (o.type == "thorn_wall") {
            // 2.219, « Le danger aux trousses »: a thorn wall hidden at rest is there once it sets off — something sets it off.
            bool set = false;
            for (const LevelEvent& e : level.events)
                for (const EventAction& a : e.actions) set = set || (a.type == "activate" && a.target == o.id && level.findObject(e.source));
            if (!set) std::printf("  mur de ronces caché que rien ne lance : %s\n", o.id.c_str());
            CHECK(set);
            continue;
        }
        bool shown = false;
        const int at = lay.roomAt(o.rect.center());
        const outremonde::Room* room = at >= 0 ? &lay.rooms[static_cast<size_t>(at)] : nullptr;
        const bool kept = room && !jget<bool>(jfield(room->fait, o.id.c_str()), "hidden", true);
        for (const LevelEvent& e : level.events) {
            const bool by = level.findObject(e.source) &&
                            (e.trigger == "bossDefeated" || (kept && e.source == room->finSource && e.trigger == room->finTrigger));
            for (const EventAction& a : e.actions) shown = shown || (by && a.type == "spawn" && a.target == o.id);
        }
        if (!shown) std::printf("  objet caché que rien ne montre : %s\n", o.id.c_str());
        CHECK(shown);
        ++rewards;
    }
    CHECK(rewards >= guardians - champions);  // a champion's reward waits in its alcove, in sight
}

// The players' saves name what they took: tools/levelgen/outremonde.py refuses to write a world that lost one of the ids of
// its list, but says nothing of those the list does not know (emptied, cut short, not made again at the last release).
TEST_CASE("outremonde: around a room, the rooms touching it and no farther (2.192, the enemies' arrows)") {
    Layout lay;
    // A row of three, one above the second, a wide one under the first two.
    lay.rooms = {{"a", "r", "salle", {0.0f, 0.0f, 100.0f, 50.0f}},   {"b", "r", "salle", {100.0f, 0.0f, 100.0f, 50.0f}},
                 {"c", "r", "salle", {200.0f, 0.0f, 100.0f, 50.0f}}, {"d", "r", "salle", {100.0f, -50.0f, 100.0f, 50.0f}},
                 {"e", "r", "salle", {0.0f, 50.0f, 200.0f, 50.0f}}};
    // The ids of the rooms within reach, in the layout's order.
    auto ids = [](const Layout& l, const std::string& id, int steps) {
        std::string out;
        int at = -1;
        for (size_t i = 0; i < l.rooms.size(); ++i)
            if (l.rooms[i].id == id) at = static_cast<int>(i);
        if (at < 0) return std::string("?");
        for (const Rect& r : l.around(at, steps))
            for (const auto& room : l.rooms)
                if (room.rect.x == r.x && room.rect.y == r.y && room.rect.w == r.w && room.rect.h == r.h) out += room.id + " ";
        return out;
    };
    CHECK(ids(lay, "a", 1) == "a b d e ");    // b, d by its corner, e: not c
    CHECK(ids(lay, "b", 1) == "a b c d e ");  // all of them
    CHECK(ids(lay, "c", 1) == "b c d e ");    // e by its corner — and a, which the wide e touches, stays out
    CHECK(ids(lay, "a", 0) == "a ");          // no step: the room alone
    CHECK(ids(lay, "a", 2) == "a b c d e ");  // two rooms away: c too
    // The world as built. Beside the double room of the Seuil, the rooms two away stay out of reach (a box around the
    // neighbours held them): from r2_1, which touches the Seuil by a corner, r0_1 and r0_2 come only at two rooms.
    const Layout built = Layout::of(world());
    const std::string one = ids(built, "r2_1", 1), two = ids(built, "r2_1", 2);
    CHECK(one.find("seuil ") != std::string::npos);
    CHECK(one.find("r1_1 ") != std::string::npos);
    CHECK(one.find("r0_1 ") == std::string::npos);
    CHECK(one.find("r0_2 ") == std::string::npos);
    CHECK(two.find("r0_1 ") != std::string::npos);
    CHECK(two.find("r0_2 ") != std::string::npos);
    // Everywhere: at one room, the room itself and only rooms touching it.
    for (size_t i = 0; i < built.rooms.size(); ++i) {
        const Rect touch = built.rooms[i].rect.expanded(1.0f);
        const std::vector<Rect> reach = built.around(static_cast<int>(i));
        bool ok = !reach.empty();
        for (const Rect& r : reach) ok = ok && r.intersects(touch);
        if (!ok) std::printf("around %s: %zu rooms\n", built.rooms[i].id.c_str(), reach.size());
        CHECK(ok);
    }
}

TEST_CASE("outremonde: tools/levelgen/outremonde_kept.txt lists exactly what the saves can name in this world") {
    const LevelData level = world();
    const auto text = FileUtil::readText(std::filesystem::path(COSMIC_SOURCE_DIR) / "tools" / "levelgen" / "outremonde_kept.txt");
    CHECK(text.has_value());
    std::set<std::string> listed, built;  // "id type"
    std::istringstream in(*text);
    for (std::string id, type; in >> id >> type;) listed.insert(id + " " + type);
    // Grand monde step 5: the saves name the ids of every file of the world (data/outremonde/monde.json).
    std::vector<LevelData> files{level};
    const outremonde::Monde monde = outremonde::Monde::lire();
    for (size_t i = 1; i < monde.fichiers.size(); ++i)
        if (auto f = outremonde::loadLevel(nullptr, monde.fichiers[i].fichier.c_str())) files.push_back(*f);
    CHECK(files.size() == std::max<size_t>(1, monde.fichiers.size()));
    for (const LevelData& f : files)
        for (const LevelObject& o : f.objects)
            if (outremonde::keptOnceTaken(o) || o.type == "checkpoint") built.insert(o.id + " " + o.type);
    int wrong = 0;
    for (const std::string& s : built)
        if (!listed.contains(s) && ++wrong <= 12) std::printf("  absent de la liste : %s\n", s.c_str());
    for (const std::string& s : listed)
        if (!built.contains(s) && ++wrong <= 12) std::printf("  absent du monde : %s\n", s.c_str());
    if (wrong)
        std::printf("  %d écarts : ajouter la grille livrée à DELIVERED, puis python3 tools/levelgen/outremonde.py --freeze\n", wrong);
    CHECK(!built.empty());
    CHECK(listed == built);
}

// A player's file names rooms and objects by their place from the Seuil — and, for the portable balise and the bags dropped,
// by pixels of the world. Each release leaves a witness (tools/levelgen/outremonde_temoin.py: everything visited and taken,
// and where all of it was): opened in the world of today, nothing of it is lost nor points elsewhere.
TEST_CASE("outremonde: a save of a version released opens in the world of today and loses nothing") {
    const LevelData level = world();
    if (level.objects.empty()) return;
    const Layout lay = Layout::of(level);
    const outremonde::Room* seuil = nullptr;
    for (const outremonde::Room& r : lay.rooms)
        if (r.id == "seuil") seuil = &r;
    CHECK(seuil != nullptr);
    if (!seuil) return;
    const Vec2 origin = seuil->rect.pos();
    // Rooms laid out again on purpose after their release, with the version that did it (2.219: « Le danger aux trousses »
    // in the whole room, the player's remark on r-6_34, in every room of that type): what a save older than that names
    // there keeps its name, its type and its room, not its place.
    const std::map<std::string, std::string> relaid = {{"r-6_34", "2.219.0"}, {"r6_34", "2.219.0"}, {"r8_12", "2.219.0"}, {"r0_13", "2.219.0"},
                                                       {"r-8_14", "2.219.0"}, {"r3_31", "2.219.0"}, {"r2_35", "2.219.0"}, {"r0_46", "2.219.0"}};
    auto older = [](const std::string& a, const std::string& b) {
        int x[3] = {0, 0, 0}, y[3] = {0, 0, 0};
        std::sscanf(a.c_str(), "%d.%d.%d", &x[0], &x[1], &x[2]);
        std::sscanf(b.c_str(), "%d.%d.%d", &y[0], &y[1], &y[2]);
        return std::lexicographical_compare(x, x + 3, y, y + 3);
    };
    int witnesses = 0, exact = 0;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path(COSMIC_SOURCE_DIR) / "tests" / "data", ec)) {
        const std::string name = entry.path().filename().string();
        if (!name.starts_with("outremonde_temoin_") || entry.path().extension() != ".json") continue;
        const std::string version = entry.path().stem().string().substr(std::string("outremonde_temoin_").size());
        const auto file = FileUtil::loadJson(entry.path());
        CHECK(file.has_value());
        if (!file) continue;
        ++witnesses;
        // A witness made afterwards from the history (« histoire »: 2.191, 2.192) says what a save of that version names.
        // Later versions moved a guardian and changed the creatures, which no save holds: where things stood exactly is
        // asked of the witnesses made on the day (the world before it grows), not of those.
        const bool history = file->contains("histoire");
        exact += !history;
        const Json then = jfield(*file, "monde");
        const Json roomsThen = jfield(then, "salles"), namesThen = jfield(then, "noms");
        int faults = 0;
        auto fault = [&](const std::string& what) {
            if (++faults <= 12) std::printf("  %s : %s\n", name.c_str(), what.c_str());
        };
        auto rectOf = [](const Json& a) { return Rect{a[0].get<float>(), a[1].get<float>(), a[2].get<float>(), a[3].get<float>()}; };
        auto same = [](const Rect& a, const Rect& b) {
            return std::abs(a.x - b.x) < 0.5f && std::abs(a.y - b.y) < 0.5f && std::abs(a.w - b.w) < 0.5f && std::abs(a.h - b.h) < 0.5f;
        };
        auto fromSeuil = [&](Rect r) { return Rect{r.x - origin.x, r.y - origin.y, r.w, r.h}; };
        // The rooms: each still there, the same size, at the same place from the Seuil.
        for (const auto& [id, at] : roomsThen.items()) {
            const outremonde::Room* room = nullptr;
            for (const outremonde::Room& r : lay.rooms)
                if (r.id == id) room = &r;
            if (!room) fault("salle disparue : " + id);
            else if (!same(fromSeuil(room->rect), rectOf(at))) fault("salle déplacée ou agrandie : " + id);
        }
        // What is kept: each name still there, of the same type, in the same room, where it stood (a room released changes
        // by the passage added to it only: tools/levelgen/outremonde.py, « passe »).
        int shards = 0, hearts = 0;
        for (const auto& [id, was] : namesThen.items()) {
            const LevelObject* o = level.findObject(id);
            const std::string type = jstr(was, "type");
            if (!o || o->type != type) {
                fault("nom perdu : " + id + " (" + type + ")");
                continue;
            }
            const int at = lay.roomAt(o->rect.center());
            if (at < 0 || lay.rooms[static_cast<size_t>(at)].id != jstr(was, "salle")) fault("passé dans une autre salle : " + id);
            const auto again = relaid.find(jstr(was, "salle"));
            const bool laidAgain = again != relaid.end() && older(version, again->second);
            if (!history && !laidAgain && !same(fromSeuil(o->rect), rectOf(jfield(was, "place")))) fault("déplacé : " + id + " (" + type + ")");
            shards += type == "shard";
            if (type == "heart_container") hearts += std::max(1, o->prop<int>("hearts", 1));
        }
        // The file, as the game reads it: every room counted, everything taken gone and counted, Nova back at her balise.
        Save s = Save::fromJson(jfield(*file, "save"));
        s.poser(outremonde::origineOf(level));  // as GameScene::outremondePrepare: the places kept, into this file's frame
        CHECK(!s.newer);
        CHECK(s.visitedOf(lay) == static_cast<int>(roomsThen.size()));
        LevelData visit = level;
        const outremonde::Start st = outremonde::apply(visit, s);
        // The creatures of the rooms released: each still there, the same, where it stood — or, since 2.222, its thorn of the
        // Racines in its place, on the same feet, and since 2.225 one of the third wave (tools/levelgen/outremonde.py, RONCES,
        // NOUVELLES and poser_ronces), since 2.227 one of the fourth, since 2.231 one of the fifth.
        static const std::multimap<std::string, std::string> ronces{
            {"bogue", "epinette"}, {"akene", "epinette"}, {"souchard", "ronceau"}, {"marcotte", "ronceau"}, {"samarelle", "murelle"},
            {"phyllie", "murelle"}, {"radicelle", "glandin"}, {"bogue", "strobile"}, {"bogue", "glandin"}, {"aubier", "crosselle"},
            {"akene", "chardonne"}, {"marcotte", "morillon"}, {"souchard", "tracante"}, {"lumignon", "vesseloup"},
            {"baliveau", "rossolis"}, {"samarelle", "lucelle"}, {"samarelle", "eventaille"}, {"phyllie", "cetoine"},
            {"phyllie", "pollinelle"}, {"radicelle", "ortille"}, {"bogue", "bardane"}, {"akene", "gousset"},
            {"marcotte", "lierrette"}, {"souchard", "ecussonne"}, {"lumignon", "resinelle"}, {"samarelle", "meandrine"},
            {"samarelle", "bourdonne"}, {"phyllie", "libelline"}, {"phyllie", "brumille"}, {"akene", "bulbille"},
            {"akene", "impatiente"}, {"akene", "drageonne"}, {"bogue", "virevolte"}, {"bogue", "grillonne"},
            {"marcotte", "belladone"}, {"marcotte", "cuscute"}, {"souchard", "noyelle"}, {"souchard", "nepenthe"},
            {"phyllie", "guepine"},
            // 2.236: the mounts of L'Outremonde, in places left free (tools/levelgen/outremonde.py, NOUVELLES)
            {"aubier", "cerfrene"}, {"aubier", "grimpaud"}, {"samarelle", "cirrelle"},
            // the new creatures of the Lacs du dessous, and their Tirecoques and Tufarques (tools/levelgen/outremonde_lacs_boss.py, nouvelles)
            {"affleurine", "vasard"}, {"affleurine", "ecrevine"}, {"affleurine", "grenouve"}, {"affleurine", "limnette"},
            {"affleurine", "bouillonne"}, {"affleurine", "tirecoque"}, {"souffleau", "tirecoque"}, {"buvonde", "tufarque"},
            {"larmiere", "alevine"}, {"larmiere", "medusette"}, {"larmiere", "lampriole"}, {"larmiere", "anguillette"},
            {"larmiere", "nacrelle"}, {"larmiere", "leurrine"}};
        const Json creaturesThen = history ? Json::array() : jfield(then, "creatures");
        CHECK((history || creaturesThen.size() > 0));
        for (const Json& c : creaturesThen) {
            const Rect was{c[1].get<float>(), c[2].get<float>(), c[3].get<float>(), c[4].get<float>()};
            const auto [first, last] = ronces.equal_range(c[0].get<std::string>());
            bool found = false;
            for (const LevelObject& o : level.objects) {
                if (o.type != "enemy") continue;
                const Rect r = fromSeuil(o.rect);
                if (o.propStr("enemy") == c[0].get<std::string>() && same(r, was)) found = true;
                if (std::any_of(first, last, [&](const auto& e) { return o.propStr("enemy") == e.second; }) &&
                    std::abs(r.center().x - was.center().x) < 0.5f && std::abs(r.bottom() - was.bottom()) < 0.5f)
                    found = true;
            }
            if (!found) fault("créature partie ou déplacée : " + c[0].get<std::string>() + " (" + std::to_string(static_cast<int>(was.x)) + ", " + std::to_string(static_cast<int>(was.y)) + " depuis le Seuil)");
        }
        CHECK(st.shards == shards);
        CHECK(st.hearts == hearts);
        for (const std::string& id : s.taken)
            if (const LevelObject* o = visit.findObject(id); o && !outremonde::resteVisible(*o) && o->type != "enemy") fault("pris, et pourtant là : " + id);
        for (const LevelObject& o : level.objects)  // the tablets of that version (one added since is still to be read)
            if (o.type == "power_unlock" && namesThen.contains(o.id)) CHECK(std::find(visit.startPowers.begin(), visit.startPowers.end(), o.propStr("power")) != visit.startPowers.end());
        const LevelObject* balise = level.findObject(s.balise);
        CHECK(balise != nullptr);
        CHECK(st.spawn.has_value());
        if (balise && st.spawn) CHECK(std::abs(st.spawn->x - balise->rect.center().x) < 0.5f && std::abs(st.spawn->y - balise->rect.bottom()) < 0.5f);
        // The portable balise and the bag dropped are pixels of the world: the same room as then, the same place from the Seuil
        // (the world grows on any side: « origine » says where the file's corner sits, and Save::poser follows it), room for
        // Nova and a floor under her feet.
        const outremonde::Etat etat = outremonde::Etat::fromJson(s.objets, st.shards);
        CHECK(etat.camp);
        CHECK(etat.chutes.size() == 1);
        auto stands = [&](const char* what, Vec2 feet) {
            const Json was = jfield(then, what), from = jfield(was, "depuis_le_seuil");
            const int at = lay.roomAt({feet.x, feet.y - 8.0f});
            if (at < 0 || lay.rooms[static_cast<size_t>(at)].id != jstr(was, "salle")) fault(std::string(what) + " : dans une autre salle qu'alors (ou dans aucune)");
            if (std::abs(feet.x - origin.x - from[0].get<float>()) > 0.5f || std::abs(feet.y - origin.y - from[1].get<float>()) > 0.5f)
                fault(std::string(what) + " : le monde a glissé sous ce point (enregistré en pixels)");
            const Rect body{feet.x - 5.0f, feet.y - 22.0f, 10.0f, 21.0f}, under{feet.x - 5.0f, feet.y, 10.0f, 4.0f};
            bool inWall = false, floor = false;
            for (const LevelObject& o : level.objects) {
                if (o.type != "solid" || !o.prop<bool>("collision", true)) continue;
                inWall = inWall || o.rect.intersects(body);
                floor = floor || o.rect.intersects(under);
            }
            if (inWall) fault(std::string(what) + " : dans la roche");
            if (!floor) fault(std::string(what) + " : plus de sol dessous");
        };
        if (etat.camp) stands("camp", {etat.campX, etat.campY});
        if (!etat.chutes.empty()) stands("sac", {etat.chutes[0].x, etat.chutes[0].y});
        // The map seen, laid in this world as GameScene does: every cell of then, at its place in the world, and no other.
        const Vec2 corner = level.bounds.pos() + s.repere;
        auto laid = [&](const Save& k) {
            ExploredMap m;
            m.reset(level.bounds);
            if (!m.place(k.map, k.mapCols, k.mapRows, Vec2{static_cast<float>(k.mapX), static_cast<float>(k.mapY)}, corner)) fault("la carte vue ne tient pas dans ce monde");
            return m;
        };
        const ExploredMap seen = laid(s);
        const int dc = static_cast<int>(std::lround((static_cast<float>(s.mapX) - corner.x) / seen.cell)), dr = static_cast<int>(std::lround((static_cast<float>(s.mapY) - corner.y) / seen.cell));
        int wrong = 0;
        for (int row = 0; row < seen.rows; ++row)
            for (int c = 0; c < seen.cols; ++c) {
                const int oc = c - dc, orow = row - dr;
                const bool then_ = oc >= 0 && orow >= 0 && oc < s.mapCols && orow < s.mapRows && s.map[static_cast<size_t>(orow * s.mapCols + oc)] != 0;
                wrong += then_ != (seen.seen[static_cast<size_t>(row * seen.cols + c)] == 1);
            }
        CHECK(wrong == 0);
        // Written again from this world and read back: the same places of the world, to the pixel and to the cell.
        Save again = s;
        again.mapCols = seen.cols;
        again.mapRows = seen.rows;
        again.map = seen.seenOnly();
        again.mapX = static_cast<int>(std::lround(corner.x));
        again.mapY = static_cast<int>(std::lround(corner.y));
        const Json written = again.toJson();
        const Json was = jfield(jfield(*file, "save"), "objets"), now = jfield(written, "objets");
        CHECK(jfield(now, "camp") == jfield(was, "camp"));
        CHECK(jfield(now, "chutes") == jfield(was, "chutes"));
        Save back = Save::fromJson(written);
        back.poser(outremonde::origineOf(level));
        CHECK(laid(back).seen == seen.seen);
        CHECK(back.visited == s.visited);
        CHECK(back.taken == s.taken);
        CHECK(faults == 0);
    }
    CHECK(witnesses >= 3);  // tests/data/outremonde_temoin_2.191.0.json, 2.192.0 (from the history), 2.194.0
    CHECK(exact >= 1);      // 2.194.0: the world as it stood before it grew
}

TEST_CASE("outremonde: a visit starts from what was found — taken things gone, powers carried, the last balise") {
    LevelData l = LevelData::makeEmpty("test_outremonde", "Test", "sylvanox");
    l.startPowers = {"dash"};
    l.objects.push_back(obj("a", "shard", {100, 100, 16, 16}));
    l.objects.push_back(obj("b", "shard", {140, 100, 16, 16}));
    l.objects.push_back(obj("h", "heart_container", {180, 100, 16, 16}, Json{{"hearts", 2}}));
    l.objects.push_back(obj("t", "power_unlock", {220, 100, 24, 24}, Json{{"power", "triple_jump"}}));
    l.objects.push_back(obj("g", "enemy", {300, 100, 60, 64}, Json{{"enemy", "mycelia"}, {"boss", true}}));
    l.objects.push_back(obj("g2", "enemy", {360, 100, 60, 64}, Json{{"enemy", "mycelia"}, {"boss", true}}));
    l.objects.push_back(obj("z", "combat_zone", {250, 0, 200, 200}, Json{{"waves", "g"}}));
    l.objects.push_back(obj("z2", "combat_zone", {250, 0, 200, 200}, Json{{"waves", "g;g2"}}));
    l.objects.push_back(obj("e", "enemy", {500, 100, 16, 16}, Json{{"enemy", "sporeflower"}}));
    l.objects.push_back(obj("o", "health_orb", {540, 100, 16, 16}));
    l.objects.push_back(obj("c", "checkpoint", {600, 80, 24, 48}));
    for (const char* g : {"g", "g2"}) {  // each guardian shows her reward when beaten
        const std::string reward = std::string("r") + g;
        l.objects.push_back(obj(reward.c_str(), "heart_container", {320, 100, 16, 16}, Json{{"hidden", true}}));
        LevelEvent shows;
        shows.source = g;
        shows.trigger = "bossDefeated";
        shows.actions.push_back({"spawn", reward});
        l.events.push_back(shows);
    }
    const size_t before = l.objects.size();
    // Nothing found: the level as built.
    LevelData fresh = l;
    const outremonde::Start none = outremonde::apply(fresh, Save{});
    CHECK(fresh.objects.size() == before);
    CHECK(!none.spawn && none.hearts == 0 && none.shards == 0);
    CHECK(fresh.startPowers == std::vector<std::string>({"dash"}));
    // A visit after finds: the creatures and the orbs come back, what was taken does not.
    Save s;
    s.taken = {"a", "h", "g", "e", "o", "nowhere"};
    s.powers = {"dash", "triple_jump"};
    s.balise = "c";
    LevelData next = l;
    const outremonde::Start st = outremonde::apply(next, s);
    CHECK(next.findObject("a") == nullptr);
    CHECK(next.findObject("b") != nullptr);
    CHECK(next.findObject("h") == nullptr);
    CHECK(next.findObject("t") != nullptr);  // its power is carried, the tablet itself was not taken
    CHECK(next.findObject("g") == nullptr);
    CHECK(next.findObject("z") == nullptr);   // its guardian beaten: no fight to start again
    CHECK(next.findObject("z2") != nullptr);  // one of its two guardians is left
    CHECK(next.findObject("g2") != nullptr);
    // A reward left where its guardian fell is still there (she and her event are gone), the other one still hidden.
    CHECK(fresh.findObject("rg")->prop<bool>("hidden", false));
    CHECK(!next.findObject("rg")->prop<bool>("hidden", true));
    CHECK(next.findObject("rg2")->prop<bool>("hidden", false));
    CHECK(next.findObject("e") != nullptr);
    CHECK(next.findObject("o") != nullptr);
    CHECK(st.hearts == 2);
    CHECK(st.shards == 1);
    CHECK(next.startPowers == std::vector<std::string>({"dash", "triple_jump"}));
    CHECK(st.spawn.has_value());
    if (st.spawn) {
        CHECK_NEAR(st.spawn->x, 612.0f, 0.01f);
        CHECK_NEAR(st.spawn->y, 128.0f, 0.01f);
    }
    // A balise the world no longer has, or that is not one: the Seuil.
    s.balise = "gone";
    LevelData again = l;
    CHECK(!outremonde::apply(again, s).spawn);
    s.balise = "b";
    again = l;
    CHECK(!outremonde::apply(again, s).spawn);
    // A tablet noted taken stays to take until its power is kept; a power no tablet of this world gives is not carried.
    s.taken.insert("t");
    s.powers = {"glide"};
    again = l;
    outremonde::apply(again, s);
    CHECK(again.findObject("t") != nullptr);
    CHECK(again.startPowers == std::vector<std::string>({"dash"}));
    s.powers = {"glide", "triple_jump"};
    again = l;
    outremonde::apply(again, s);
    CHECK(again.findObject("t") == nullptr);
    CHECK(again.startPowers == std::vector<std::string>({"dash", "triple_jump"}));
    // A room done: what its card says is gone or changed, and nothing else; names and values it cannot use are passed over.
    l.objects.push_back(obj("porte", "door", {700, 0, 16, 200}, Json{{"open", false}}));
    l.objects.push_back(obj("mur", "cracked_wall", {740, 0, 32, 200}));
    l.objects.push_back(obj("zone", "combat_zone", {800, 0, 200, 200}, Json{{"waves", "v1"}}));
    l.objects.push_back(obj("v1", "enemy", {900, 100, 16, 16}, Json{{"enemy", "sporeflower"}, {"dormant", true}}));
    l.objects.push_back(obj("levier", "lever", {680, 100, 16, 16}, Json{{"targets", "porte"}, {"oneShot", false}}));
    l.objects.push_back(obj("prix", "heart_container", {1100, 100, 16, 16}, Json{{"hidden", true}, {"hearts", 1}}));
    const Json changes{{"porte", nullptr}, {"mur", nullptr}, {"zone", nullptr}, {"v1", nullptr}, {"prix", {{"hidden", false}}},
                       {"levier", {{"used", true}, {"oneShot", true}}}, {"nowhere", nullptr}, {"nowhere2", {{"x", 1}}}, {"b", 7}};
    l.metadata["outremonde"] = {{"regions", Json::array()},
                                {"rooms", Json::array({Json{{"id", "r1_1"}, {"region", "r"}, {"kind", "salle"}, {"rect", {600, 0, 600, 200}},
                                                            {"reussie", {{"source", "zone"}, {"trigger", "cleared"}, {"objets", changes}}}},
                                                       Json{{"id", "r2_1"}, {"region", "r"}, {"kind", "salle"}, {"rect", {1200, 0, 600, 200}}}})}};
    const Layout lay = Layout::of(l);
    CHECK(lay.reussiePar("zone", "cleared") == &lay.rooms[0]);
    CHECK(!lay.reussiePar("zone", "start") && !lay.reussiePar("v1", "cleared") && !lay.reussiePar("", ""));
    again = l;
    outremonde::apply(again, Save{});
    const size_t undone = again.objects.size();
    for (const LevelObject& o : l.objects) CHECK(again.findObject(o.id) && again.findObject(o.id)->props == o.props);
    Save won;
    won.reussies = {"r1_1", "r2_1", "nowhere"};
    again = l;
    CHECK(outremonde::apply(again, won).hearts == 0);
    for (const char* id : {"porte", "mur", "zone", "v1"}) CHECK(again.findObject(id) == nullptr);
    CHECK(again.objects.size() == undone - 4);
    CHECK(!again.findObject("prix")->prop<bool>("hidden", true) && again.findObject("prix")->prop<int>("hearts", 0) == 1);
    CHECK(again.findObject("levier")->prop<bool>("used", false) && again.findObject("levier")->propStr("targets") == "porte");
    CHECK(again.findObject("b")->props == l.findObject("b")->props);
    won.taken = {"prix"};  // its reward taken: gone, and counted
    again = l;
    CHECK(outremonde::apply(again, won).hearts == 1);
    CHECK(again.findObject("prix") == nullptr);
}

// 2.220, le mode admin « Rejouer »: the guardian of the room asked is there again with her fight and the room as before;
// nothing else of the save changes, and the save itself is not touched.
TEST_CASE("outremonde: a boss replayed from the admin mode is fought again, the save keeps it beaten") {
    LevelData l = LevelData::makeEmpty("test_rejouer", "Test", "sylvanox");
    l.objects.push_back(obj("g", "enemy", {300, 100, 60, 64}, Json{{"enemy", "mycelia"}, {"boss", true}}));
    l.objects.push_back(obj("z", "combat_zone", {250, 0, 200, 200}, Json{{"waves", "g"}}));
    l.objects.push_back(obj("rg", "heart_container", {320, 100, 16, 16}, Json{{"hidden", true}}));
    l.objects.push_back(obj("porte", "door", {460, 0, 16, 200}, Json{{"open", false}}));
    l.objects.push_back(obj("g2", "enemy", {900, 100, 60, 64}, Json{{"enemy", "mycelia"}, {"boss", true}}));
    LevelEvent shows;
    shows.source = "g";
    shows.trigger = "bossDefeated";
    shows.actions.push_back({"spawn", "rg"});
    l.events.push_back(shows);
    l.metadata["outremonde"] = {{"regions", Json::array()},
                                {"rooms", Json::array({Json{{"id", "antre"}, {"region", "r"}, {"kind", "gardien"}, {"rect", {200, 0, 400, 200}},
                                                            {"reussie", {{"source", "g"}, {"trigger", "bossDefeated"}, {"objets", {{"porte", nullptr}}}}}},
                                                       Json{{"id", "autre"}, {"region", "r"}, {"kind", "gardien"}, {"rect", {800, 0, 400, 200}}}})}};
    Save s;
    s.taken = {"g", "g2", "rg"};
    s.reussies = {"antre"};
    const Save keep = s;
    LevelData usual = l;
    CHECK(outremonde::apply(usual, s).hearts == 1);
    for (const char* id : {"g", "z", "porte", "g2", "rg"}) CHECK(usual.findObject(id) == nullptr);
    LevelData again = l;
    CHECK(outremonde::apply(again, s, "antre").hearts == 1);  // her reward stays taken: nothing more to win
    CHECK(again.findObject("g") != nullptr);
    CHECK(again.findObject("z") != nullptr);      // her fight starts again
    CHECK(again.findObject("porte") != nullptr);  // the room as it was before she fell
    CHECK(again.findObject("rg") == nullptr);
    CHECK(again.findObject("g2") == nullptr);     // another room's guardian stays beaten
    CHECK(s.taken == keep.taken);
    CHECK(s.reussies == keep.reussies);
    // The order and the mark: given back with the visit's state, gone once arrived.
    const outremonde::Commande k = outremonde::Commande::unpack(outremonde::Commande::admin(300, true).pack());
    CHECK(k.ordre == outremonde::Ordre::Admin);
    CHECK(k.a == 1);
    CHECK((k.b << 8 | k.c) == 300);
    CHECK(outremonde::Commande::admin(300).a == 0);
    outremonde::Etat e;
    e.admin = 300;
    e.rejouer = true;
    const outremonde::Etat back = outremonde::Etat::fromJson(e.toJson(), 0);
    CHECK(back.admin == 300);
    CHECK(back.rejouer);
    e.admin = -1;
    CHECK(!outremonde::Etat::fromJson(e.toJson(), 0).rejouer);
}

// 2.222: the site's setting of a creature for a band (Admin › Config › Créatures selon la distance): its health and
// blows apart, its attacks, with its band written once its force no longer tells it; never a boss; `{}`: the world's.
TEST_CASE("outremonde: each creature by distance takes the site's health, blows and attacks for its band") {
    LevelData l = LevelData::makeEmpty("test_creatures", "Test", "sylvanox");
    l.objects.push_back(obj("pres", "enemy", {100, 100, 16, 16}, Json{{"enemy", "souchard"}}));
    l.objects.push_back(obj("loin", "enemy", {200, 100, 16, 16}, Json{{"enemy", "souchard"}, {"force", 1.75}}));
    l.objects.push_back(obj("autre", "enemy", {300, 100, 16, 16}, Json{{"enemy", "akene"}, {"force", 1.75}}));
    l.objects.push_back(obj("boss", "enemy", {400, 100, 60, 64}, Json{{"enemy", "souchard"}, {"boss", true}, {"force", 1.75}}));
    outremonde::setForces(Json::object());
    outremonde::setCreatures(Json{{"creatures", {{"souchard", {{"3", {{"pv", 50}, {"coups", 400}, {"attaques", {"souche_tremblante"}}}},
                                                                 {"0", {{"coups", 20}}}}}}}});
    LevelData set = l;
    outremonde::appliquerForces(set);
    const LevelObject& loin = *set.findObject("loin");
    CHECK(loin.prop<int>("bande", -1) == 3);
    CHECK_NEAR(loin.prop<float>("forcePv", 0.0f), 1.5f, 1e-5f);
    CHECK(!loin.props.contains("forceCoups"));  // 400 %: more than 300, the band's
    CHECK(loin.props["attaques"] == Json::array({"souche_tremblante"}));
    CHECK(loin.prop<float>("force", 0.0f) == 1.75f);
    const LevelObject& pres = *set.findObject("pres");
    CHECK(pres.prop<int>("bande", -1) == 0);
    CHECK_NEAR(pres.prop<float>("forceCoups", 0.0f), 1.2f, 1e-5f);
    CHECK(set.findObject("autre")->props == l.findObject("autre")->props);
    CHECK(set.findObject("boss")->props == l.findObject("boss")->props);
    outremonde::setCreatures(Json::object());
    LevelData same = l;
    outremonde::appliquerForces(same);
    for (const LevelObject& o : l.objects) CHECK(same.findObject(o.id)->props == o.props);
}

// 2.220: the site's force by distance (Admin › Config › Force selon la distance) replaces the world's for a band of
// rooms, never for a boss; `{}` gives the world's back.
TEST_CASE("outremonde: the force of the creatures by distance is the site's when it sets one") {
    LevelData l = LevelData::makeEmpty("test_forces", "Test", "sylvanox");
    l.objects.push_back(obj("pres", "enemy", {100, 100, 16, 16}, Json{{"enemy", "sporeflower"}}));
    l.objects.push_back(obj("loin", "enemy", {200, 100, 16, 16}, Json{{"enemy", "sporeflower"}, {"force", 1.5}}));
    l.objects.push_back(obj("tres", "enemy", {300, 100, 16, 16}, Json{{"enemy", "sporeflower"}, {"force", 2.0}}));
    l.objects.push_back(obj("boss", "enemy", {400, 100, 60, 64}, Json{{"enemy", "mycelia"}, {"boss", true}}));
    outremonde::setForces(Json::object());
    LevelData same = l;
    outremonde::appliquerForces(same);
    for (const LevelObject& o : l.objects) CHECK(same.findObject(o.id)->props == o.props);
    CHECK(outremonde::forceReglee(1.75f) == 1.75f);
    // Band 0 at +10 %, band 2 at +5 %, band 4 at 300 %; out of range or not a whole number: the world's.
    outremonde::setForces(Json{{"forces", {{"0", 10}, {"2", 5}, {"4", 300}, {"1", 301}, {"3", 12.5}}}});
    CHECK_NEAR(outremonde::forceReglee(1.0f), 1.1f, 1e-5f);
    CHECK(outremonde::forceReglee(1.25f) == 1.25f);
    CHECK_NEAR(outremonde::forceReglee(1.5f), 1.05f, 1e-5f);
    CHECK(outremonde::forceReglee(1.75f) == 1.75f);
    CHECK_NEAR(outremonde::forceReglee(2.0f), 4.0f, 1e-5f);
    LevelData set = l;
    outremonde::appliquerForces(set);
    CHECK_NEAR(set.findObject("pres")->prop<float>("force", 0.0f), 1.1f, 1e-5f);
    CHECK_NEAR(set.findObject("loin")->prop<float>("force", 0.0f), 1.05f, 1e-5f);
    CHECK_NEAR(set.findObject("tres")->prop<float>("force", 0.0f), 4.0f, 1e-5f);
    CHECK(set.findObject("boss")->props == l.findObject("boss")->props);
    outremonde::setForces(Json{{"forces", {{"2", 0}}}});
    CHECK(outremonde::forceReglee(1.5f) == 1.0f);  // +0 %: as strong as near the Seuil
    outremonde::setForces(Json::object());
    CHECK(outremonde::forceReglee(1.5f) == 1.5f);
}

// In play: the way through a room done is open, its lever is shown pulled and no longer offered.
TEST_CASE("outremonde: a room done stays done (levers, doors, Nova walks through)") {
    LevelData l = LevelData::makeEmpty("test_reussie", "Test", "sylvanox");
    l.objects = {obj("sol", "solid", {0, 400, 2400, 100}), obj("start", "player_start", {40, 352, 24, 48}),
                 obj("porte", "door", {300, 0, 16, 400}, Json{{"open", false}}),
                 obj("levier", "lever", {200, 384, 16, 16}, Json{{"targets", "porte"}, {"oneShot", false}})};
    l.metadata["outremonde"]["rooms"] = Json::array(
        {Json{{"id", "r1_1"}, {"rect", {0, 0, 2400, 500}},
              {"reussie", {{"source", "levier"}, {"trigger", "activate"},
                           {"objets", {{"porte", nullptr}, {"levier", {{"used", true}, {"oneShot", true}}}}}}}}});
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    WorldServices sv{res, audio, content(), nullptr, 0.0f, 1.0f};
    for (const bool done : {false, true}) {
        Save s;
        if (done) s.reussies = {"r1_1"};
        LevelData visit = l;
        outremonde::apply(visit, s);
        GameWorld w(sv, WorldMode::Play);
        CHECK(w.load(visit));
        w.setTraining(true);
        const LevelEntity* lever = w.entity("levier");
        CHECK(lever && lever->interactable() == !done);
        w.startAt({40, 400});
        PlayerInput right;
        right.move.x = 1.0f;
        for (int i = 0; i < 480; ++i) w.fixedUpdate(right, kDt);
        CHECK((w.player().center().x > 400.0f) == done);
    }
}

TEST_CASE("outremonde: Nova lands on her feet at the Seuil and at every balise, unharmed") {
    const LevelData level = world();
    if (level.objects.empty()) return;
    const Layout lay = Layout::of(level);
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    WorldServices sv{res, audio, content(), nullptr, 0.0f, 1.0f};
    GameWorld w(sv, WorldMode::Play);
    CHECK(w.load(level));
    w.setTraining(true);
    std::vector<const LevelObject*> places;
    for (const LevelObject& o : level.objects)
        if (o.type == "checkpoint" || o.type == "player_start") places.push_back(&o);
    for (const LevelObject* o : places) {
        w.startAt(feet(*o));
        for (int i = 0; i < 240; ++i) w.fixedUpdate(PlayerInput{}, kDt);
        const Player& p = w.player();
        const int room = lay.roomAt(p.center());
        const bool ok = p.alive() && p.grounded() && p.health == p.maxHealth() && room >= 0 && room == lay.roomAt(o->rect.center()) &&
                        std::abs(p.center().x - o->rect.center().x) < 24.0f;
        if (!ok)
            std::printf("  %s : en vie %d, au sol %d, cœurs %d / %d, à (%.0f, %.0f) pour (%.0f, %.0f)\n", o->id.c_str(), p.alive(), p.grounded(),
                        p.health, p.maxHealth(), p.center().x, p.center().y, o->rect.center().x, o->rect.bottom());
        CHECK(ok);
    }
}

// 2.193: the Onde énergétique came after the players: a save that holds the two other powers and knows its room.
TEST_CASE("outremonde: the Onde énergétique waits in a room already visited, and is a third power") {
    LevelData level = world();
    const LevelObject* wave = firstOf(level, "power_unlock", "wave");
    CHECK(wave != nullptr);
    if (!wave) return;
    const std::string id = wave->id;
    const Vec2 at = feet(*wave);
    const Layout lay = Layout::of(level);
    const int room = lay.roomAt(wave->rect.center());
    CHECK(room >= 0 && lay.rooms[static_cast<size_t>(room)].id == "r2_1");
    Save s;
    s.visited = {"seuil", "r0_1", "r1_1", "r2_1"};
    s.powers = {"dash", "triple_jump"};
    for (const LevelObject& o : level.objects)
        if (o.type == "power_unlock" && o.id != id) s.taken.insert(o.id);
    outremonde::apply(level, s);
    CHECK(level.startPowers == s.powers);
    CHECK(level.findObject(id) != nullptr);
    CHECK(firstOf(level, "power_unlock", "dash") == nullptr && firstOf(level, "power_unlock", "triple_jump") == nullptr);
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    WorldServices sv{res, audio, content(), nullptr, 0.0f, 1.0f};
    GameWorld w(sv, WorldMode::Play);
    CHECK(w.load(level));
    w.setTraining(true);
    w.startAt(at);
    for (int i = 0; i < 120; ++i) w.fixedUpdate(PlayerInput{}, kDt);
    CHECK(w.player().powers().size() == 3);  // no slot to free: given at once, without a choice
    for (const char* p : {"dash", "triple_jump", "wave"}) CHECK(w.player().hasPower(p));
}

// The model of LevelAnalyzer (generous: what it calls out of reach is out of reach): the Onde énergétique is found with
// nothing and opens nothing, the Ruée opens the crystal walls, the Triple saut is behind one of them, and with all three
// nothing kept is out of reach.
TEST_CASE("outremonde: the powers open the world in order, and nothing kept is out of reach") {
    const LevelData level = world();
    if (level.objects.empty()) return;
    const LevelObject* start = firstOf(level, "player_start");
    const LevelObject* dash = firstOf(level, "power_unlock", "dash");
    const LevelObject* triple = firstOf(level, "power_unlock", "triple_jump");
    const LevelObject* wave = firstOf(level, "power_unlock", "wave");
    CHECK(start && dash && triple && wave);
    if (!start || !dash || !triple || !wave) return;
    // Without its tablets the model knows only the powers given.
    LevelData bare = level;
    std::erase_if(bare.objects, [](const LevelObject& o) { return o.type == "power_unlock"; });
    const std::vector<Vec2> tablets{dash->rect.center(), triple->rect.center(), wave->rect.center()};
    const std::vector<float> none = routesFrom(bare, content(), feet(*start), tablets);
    CHECK(std::isfinite(none[0]));   // the Ruée is found with nothing
    CHECK(!std::isfinite(none[1]));  // the Triple saut waits behind a crystal wall
    CHECK(std::isfinite(none[2]));   // the Onde énergétique is found with nothing
    LevelAnalyzerOptions withWave;
    withWave.extraPowers = {"wave"};
    CHECK(!std::isfinite(routesFrom(bare, content(), feet(*start), tablets, withWave)[1]));  // and opens no crystal wall
    LevelAnalyzerOptions withDash;
    withDash.extraPowers = {"dash"};
    CHECK(std::isfinite(routesFrom(bare, content(), feet(*start), tablets, withDash)[1]));
    // Everything kept, every balise, with the powers of the world.
    std::vector<Vec2> targets;
    std::vector<const LevelObject*> what;
    const std::vector<Rect> behind = formPassages(level);
    for (const LevelObject& o : level.objects)
        if (outremonde::keptOnceTaken(o) || o.type == "checkpoint") {
            if (within(behind, o)) continue;
            targets.push_back(o.rect.center());
            what.push_back(&o);
        }
    const std::vector<float> all = routesFrom(withCarriers(level), content(), feet(*start), targets);
    int lost = 0;
    for (size_t i = 0; i < all.size(); ++i)
        if (!std::isfinite(all[i])) {
            if (++lost <= 12) std::printf("  hors d'atteinte : %s (%s) à (%.0f, %.0f)\n", what[i]->id.c_str(), what[i]->type.c_str(), targets[i].x, targets[i].y);
        }
    CHECK(lost == 0);
}

namespace {
// Who says what (GameWorld::emit); a door, a circuit, a tide or a laser says nothing.
const std::map<std::string, std::set<std::string>> says{
    {"lever", {"activate", "deactivate"}}, {"receptor", {"activate", "deactivate"}}, {"pressure_plate", {"pressed", "released"}},
    {"combat_zone", {"start", "cleared"}}, {"trigger", {"enter", "exit"}},           {"enemy", {"killed", "bossDefeated"}},
    {"shard", {"collected"}},              {"relic", {"collected"}},                 {"heart_container", {"collected"}},
    {"health_orb", {"collected"}},         {"energy_orb", {"collected"}},            {"power_unlock", {"collected"}},
    {"om_coffre", {"collected"}},          {"om_objet", {"collected"}},              {"color_key", {"collect"}},
    {"key_door", {"open"}},                {"cracked_wall", {"break"}},              {"bomb", {"activate"}},
    {"power_gate", {"activate"}},          {"portal", {"activate"}},                 {"checkpoint", {"checkpoint"}},
    {"hit_block", {"activate", "break"}},  {"pipe", {"activate"}},                   {"cannon", {"activate"}},
    {"bounce_pad", {"activate"}},          {"boost_pad", {"activate"}},              {"color_switch", {"activate"}}};
/// This object says this event: « deactivate » on a timer only, an arena that has waves (or enemies inside) only.
bool emits(const LevelData& level, const LevelObject& o, const std::string& trigger) {
    const auto said = says.find(o.type);
    if (said == says.end() || !said->second.contains(trigger)) return false;
    if (o.type == "combat_zone") return CombatZoneEntity::countWaves(o, level) > 0;
    return trigger != "deactivate" || o.prop<float>("duration", 0.0f) > 0.0f;
}

/// What Nova reaches in the model of LevelAnalyzer when closed doors, key doors and cracked walls are walls: at first,
/// and once everything reached has opened what it commands (levers, plates, circuits, keys, bombs, arenas, events).
/// Generous like the model: what is out of reach here is out of reach; what is reached proves nothing.
/// shortcut: nothing closes (a lever closing an open door, a timer, an inverted circuit) and one key opens every door of
/// its colour; follow the states when a room needs it. A receptor answers once the Onde énergétique's tablet is reached.
struct Access {
    std::set<std::string> first, all;  // ids of objects
    std::vector<size_t> away;          // the places not reached at first
};

Access accessOf(const LevelData& level, const std::vector<Vec2>& places = {}) {
    Access out;
    const LevelObject* start = firstOf(level, "player_start");
    CHECK(start != nullptr);
    const Layout lay = Layout::of(level);
    LevelData now = level;
    for (LevelObject& o : now.objects)
        if (!o.prop<bool>("hidden", false) &&  // hidden: not in the game yet
            ((o.type == "door" && !o.prop<bool>("open", false)) || o.type == "key_door" || o.type == "cracked_wall")) {
            o.type = "solid";
            o.props = Json::object();
        }
    std::set<std::string> opened;
    std::map<std::string, std::set<std::string>> inputs;  // a circuit's
    std::function<void(const std::string&, const std::string&)> open;
    const LevelObject* wave = firstOf(level, "power_unlock", "wave");
    auto use = [&](const LevelObject& o) {
        if (o.type == "lever" && o.prop<bool>("used", false)) return;
        if (o.type == "receptor" && !(wave && out.all.contains(wave->id))) return;
        if (o.type == "pressure_plate") {  // the crate of its room, when there is one, has to be reached too
            bool crate = false, reached = false;
            for (const LevelObject& b : level.objects)
                if ((b.type == "carry_block" || b.type == "push_block") && lay.roomAt(b.rect.center()) == lay.roomAt(o.rect.center())) {
                    crate = true;
                    reached = reached || out.all.contains(b.id);
                }
            if (crate && !reached) return;
        }
        for (const char* key : {"targets", "doors"})
            for (const std::string& t : split(o.propStr(key))) open(t, o.id);
        for (const LevelEvent& e : level.events) {
            if (e.source != o.id || e.trigger == "start" || !emits(level, o, e.trigger)) continue;
            for (const EventAction& a : e.actions)
                if (a.type == "open" || a.type == "spawn" || a.type == "activate" || a.type == "enable" || a.type == "toggle" || a.type == "break")
                    for (const std::string& t : split(a.target)) open(t, jstr(a.params, "by", o.id));
        }
        for (const LevelObject& w : level.objects) {
            if (o.type == "color_key" && w.type == "key_door" && w.propStr("color", "red") == o.propStr("color", "red")) open(w.id, o.id);
            if (o.type != "bomb" || w.type != "cracked_wall") continue;
            const Vec2 c = o.rect.center();  // BombEntity::blow
            const Vec2 d{std::max({w.rect.x - c.x, 0.0f, c.x - w.rect.right()}), std::max({w.rect.y - c.y, 0.0f, c.y - w.rect.bottom()})};
            if (d.length() <= std::max(8.0f, o.prop<float>("radius", 64.0f))) open(w.id, o.id);
        }
    };
    open = [&](const std::string& id, const std::string& by) {
        const LevelObject* o = level.findObject(id);
        if (!o || opened.contains(id)) return;
        if (o->type == "circuit") {
            inputs[id].insert(by);
            if (static_cast<int>(inputs[id].size()) < std::max(1, o->prop<int>("need", 2))) return;
        }
        opened.insert(id);
        const bool way = o->type == "door" || o->type == "key_door" || o->type == "cracked_wall" || o->type == "power_gate";
        if (way) {
            std::erase_if(now.objects, [&](const LevelObject& w) { return w.id == id; });
            out.all.insert(id);  // reached: what opens it is
        }
        if (way || o->type == "circuit" || o->type == "bomb") use(*o);  // what these command in turn
    };
    for (size_t before = 0, turn = 0; turn == 0 || opened.size() != before; ++turn) {
        before = opened.size();
        std::vector<Vec2> targets = places;
        std::vector<const LevelObject*> what;
        for (const LevelObject& o : level.objects) {
            if (o.type == "door" || o.type == "key_door" || o.type == "cracked_wall" || o.type == "circuit") continue;  // opened, never used
            if (out.all.contains(o.id) || (o.prop<bool>("hidden", false) && !opened.contains(o.id))) continue;
            // An arena, a trigger: reached by any part of it. Something small: its centre alone.
            for (float y = o.rect.y + std::min(24.0f, o.rect.h * 0.5f); y < o.rect.bottom(); y += 48.0f)
                for (float x = o.rect.x + std::min(24.0f, o.rect.w * 0.5f); x < o.rect.right(); x += 48.0f) {
                    targets.push_back({x, y});
                    what.push_back(&o);
                }
        }
        const std::vector<float> d = routesFrom(withCarriers(now), content(), feet(*start), targets);
        for (size_t i = 0; i < d.size(); ++i) {
            if (i < places.size()) {
                if (turn == 0 && !std::isfinite(d[i])) out.away.push_back(i);
            } else if (std::isfinite(d[i])) {
                out.all.insert(what[i - places.size()]->id);
            }
        }
        if (turn == 0) out.first = out.all;
        for (const LevelObject& o : level.objects)
            if (out.all.contains(o.id)) use(o);
    }
    return out;
}

/// The rooms Nova walks: without the recoins, a form's (test_outremonde_formes.cpp).
Layout novaRooms(const LevelData& level) {
    Layout lay = Layout::of(level);
    // 2.245: a hidden room hung on (outremonde_secrets.amenager) is reached by a form's passage alone (its « salle »), never
    // by an opening: like the recoins, not a room Nova walks into.
    std::set<std::string> parForme;
    if (const Json ps = jfield(jfield(level.metadata, "outremonde"), "passages"); ps.is_array())
        for (const Json& p : ps)
            if (const std::string s = jstr(p, "salle"); !s.empty()) parForme.insert(s);
    std::erase_if(lay.rooms, [&](const outremonde::Room& r) { return r.id.starts_with("recoin_") || parForme.contains(r.id); });
    return lay;
}

/// The openings between two rooms (nothing solid where Nova would cross the border; a door there counts as an opening):
/// for each, a point on either side.
std::vector<Vec2> passagesOf(const LevelData& level) {
    const Layout lay = novaRooms(level);
    std::vector<Vec2> out;
    for (size_t i = 0; i < lay.rooms.size(); ++i)
        for (size_t k = 0; k < lay.rooms.size(); ++k) {
            const Rect a = lay.rooms[i].rect, b = lay.rooms[k].rect;
            for (const bool beside : {true, false}) {  // b to the right of a, b under a
                if (std::abs(beside ? a.right() - b.x : a.bottom() - b.y) > 1.0f) continue;
                const float lo = beside ? std::max(a.y, b.y) : std::max(a.x, b.x), hi = beside ? std::min(a.bottom(), b.bottom()) : std::min(a.right(), b.right());
                float from = -1.0f;
                for (float at = lo + 12.0f; at <= hi; at += 8.0f) {
                    const Vec2 c = beside ? Vec2{b.x, at} : Vec2{at, b.y};
                    const Rect nova{c.x - 8.0f, c.y - 12.0f, 16.0f, 24.0f};
                    const bool wall = at + 8.0f > hi || std::any_of(level.objects.begin(), level.objects.end(), [&](const LevelObject& o) {
                                          return o.type == "solid" && o.prop<bool>("collision", true) && o.rect.intersects(nova);
                                      });
                    if (!wall && from < 0.0f) from = at;
                    if (!wall || from < 0.0f) continue;
                    const float mid = (from + at - 8.0f) * 0.5f;
                    for (const float side : {-24.0f, 24.0f}) out.push_back(beside ? Vec2{b.x + side, mid} : Vec2{mid, b.y + side});
                    from = -1.0f;
                }
            }
        }
    return out;
}

/// A puzzle keeps a treasure, never the way: every balise and passage reached with nothing opened, everything kept once
/// what is reached has opened the rest. The faults, told.
int accessFaults(const LevelData& level) {
    const std::vector<Vec2> places = passagesOf(level);
    CHECK(places.size() >= 2 * (novaRooms(level).rooms.size() - 1));
    const std::vector<Rect> behind = formPassages(level);
    const Access a = accessOf(level, places);
    int faults = 0;
    for (const size_t i : a.away)
        if (++faults <= 12) std::printf("  passage derrière une porte : à (%.0f, %.0f)\n", places[i].x, places[i].y);
    for (const LevelObject& o : level.objects) {
        const bool balise = o.type == "checkpoint";
        if (!(balise ? !a.first.contains(o.id) : outremonde::keptOnceTaken(o) && !a.all.contains(o.id))) continue;
        if (within(behind, o)) continue;
        if (++faults <= 12)
            std::printf("  %s : %s (%s) à (%.0f, %.0f)\n", balise ? "derrière une porte" : "hors d'atteinte", o.id.c_str(), o.type.c_str(), o.rect.x, o.rect.y);
    }
    return faults;
}
}  // namespace

TEST_CASE("outremonde: behind closed doors — what is reached opens the rest, no puzzle bars the way") {
    // A corridor cut by a wall-high door at x = 600 and another at x = 1000, a shard at the end.
    auto reaches = [](std::vector<LevelObject> more, std::vector<LevelEvent> events = {}) {
        LevelData l = LevelData::makeEmpty("test_acces", "Test", "sylvanox");
        l.bounds = {0, 0, 1400, 240};
        l.objects = {obj("sol", "solid", {0, 200, 1400, 40}), obj("start", "player_start", {40, 152, 24, 48}), obj("fin", "shard", {1300, 176, 16, 16})};
        l.objects.insert(l.objects.end(), more.begin(), more.end());
        l.events = std::move(events);
        return accessOf(l).all.contains("fin");
    };
    const LevelObject door = obj("p1", "door", {600, 0, 16, 200}, Json{{"open", false}});
    const LevelObject second = obj("p2", "door", {1000, 0, 16, 200}, Json{{"open", false}});
    auto lever = [](const char* id, float x, const char* targets) { return obj(id, "lever", {x, 184, 16, 16}, Json{{"targets", targets}}); };
    CHECK(reaches({}));
    CHECK(!reaches({door}));                                                            // nothing opens it
    CHECK(reaches({door, lever("l1", 300, "p1")}));
    CHECK(!reaches({door, lever("l1", 800, "p1")}));                                    // the lever behind its own door
    CHECK(reaches({door, second, lever("l1", 300, "p1"), lever("l2", 800, "p2")}));     // one after the other
    CHECK(!reaches({door, second, lever("l1", 300, "p2"), lever("l2", 1200, "p1")}));   // each behind the other's
    const LevelObject circuit = obj("c", "circuit", {500, 100, 64, 24}, Json{{"need", 2}, {"targets", "p1"}});
    CHECK(reaches({door, circuit, lever("l1", 300, "c"), lever("l2", 400, "c")}));
    CHECK(!reaches({door, circuit, lever("l1", 300, "c"), lever("l2", 800, "c")}));     // one of the two inputs only
    const LevelObject lock = obj("p1", "key_door", {600, 0, 16, 200}, Json{{"color", "blue"}});
    CHECK(reaches({lock, obj("k", "color_key", {300, 176, 16, 16}, Json{{"color", "blue"}})}));
    CHECK(!reaches({lock, obj("k", "color_key", {300, 176, 16, 16}, Json{{"color", "red"}})}));
    const LevelObject wall = obj("p1", "cracked_wall", {600, 0, 32, 200});
    CHECK(reaches({wall, obj("b", "bomb", {550, 184, 16, 16}, Json{{"radius", 64}})}));
    CHECK(!reaches({wall, obj("b", "bomb", {450, 184, 16, 16}, Json{{"radius", 64}})}));  // too far from the wall
    const LevelObject plate = obj("d", "pressure_plate", {500, 192, 32, 8}, Json{{"targets", "p1"}});
    CHECK(reaches({door, plate, obj("caisse", "carry_block", {300, 176, 24, 24})}));
    CHECK(!reaches({door, plate, obj("caisse", "carry_block", {800, 176, 24, 24})}));   // its crate behind the door
    LevelEvent cleared;
    cleared.source = "z";
    cleared.trigger = "cleared";
    cleared.actions.push_back({"open", "p1"});
    const Json waves{{"waves", "e"}};
    CHECK(reaches({door, obj("z", "combat_zone", {200, 40, 300, 160}, waves)}, {cleared}));
    CHECK(!reaches({door, obj("z", "combat_zone", {700, 40, 200, 160}, waves)}, {cleared}));
    CHECK(!reaches({door, obj("z", "combat_zone", {200, 40, 300, 160})}, {cleared}));   // no wave: it never starts
    CHECK(!reaches({door, obj("z", "lever", {300, 184, 16, 16})}, {cleared}));          // a lever never says « cleared »
    CHECK(reaches({obj("p1", "door", {600, 0, 16, 200}, Json{{"open", false}, {"hidden", true}})}));  // not there yet
    const LevelObject eye = obj("r", "receptor", {300, 120, 16, 16}, Json{{"targets", "p1"}});
    auto tablet = [](float x) { return obj("t", "power_unlock", {x, 176, 24, 24}, Json{{"power", "wave"}}); };
    CHECK(!reaches({door, eye}));                                                       // no shot
    CHECK(reaches({door, eye, tablet(200)}));
    CHECK(!reaches({door, eye, tablet(800)}));                                          // the shot behind the door
    // The world as built.
    const LevelData level = world();
    if (level.objects.empty()) return;
    CHECK(accessFaults(level) == 0);
}

// The memory of the rooms done (metadata « reussie »): each end can happen, what it changes exists and stays right.
TEST_CASE("outremonde: the rooms done, as built") {
    const LevelData level = world();
    if (level.objects.empty()) return;
    const Layout lay = Layout::of(level);
    Save s;
    for (const outremonde::Room& r : lay.rooms) s.reussies.insert(r.id);
    LevelData done = level;
    outremonde::apply(done, s);
    const std::set<std::string> reached = accessOf(level).all;
    int faults = 0;
    auto fault = [&](const std::string& room, const std::string& what) {
        ++faults;
        std::printf("  %s : %s\n", room.c_str(), what.c_str());
    };
    for (const outremonde::Room& r : lay.rooms) {
        if (r.finSource.empty()) continue;
        // 1, 2: the end and the objects exist; the source says that event (« deactivate »: on a timer only).
        const LevelObject* source = level.findObject(r.finSource);
        if (!source) fault(r.id, "fin sans source : " + r.finSource);
        else if (!emits(level, *source, r.finTrigger)) fault(r.id, source->type + " n'émet pas « " + r.finTrigger + " »");
        else if (!reached.contains(r.finSource)) fault(r.id, "fin hors d'atteinte : " + r.finSource);
        // « Reached » is a place nearby: something walled in is another matter.
        for (const LevelObject& o : level.objects)
            if (source && source != &o && o.type == "solid" && o.prop<bool>("collision", true) && o.rect.containsRect(source->rect))
                fault(r.id, "fin enfermée dans un mur : " + r.finSource);
        // An ambush over never comes back, and leaves no creature asleep.
        if (source && source->type == "combat_zone" && r.finTrigger == "cleared")
            for (const std::string& id : split(source->propStr("waves") + " " + source->id))
                if (done.findObject(id)) fault(r.id, "embuscade finie, mais « " + id + " » reste");
        for (const auto& [id, props] : r.fait.items()) {
            const LevelObject* o = level.findObject(id);
            if (!o) {
                fault(r.id, "objet inconnu : " + id);
                continue;
            }
            // 3: a door kept open is closed again by what still commands it: it has to go instead.
            if (o->type == "door" && jget<bool>(props, "open", false)) {
                for (const LevelObject& by : done.objects)
                    for (const std::string& t : split(by.propStr("targets") + " " + by.propStr("doors")))
                        if (t == id) fault(r.id, by.id + " commande encore la porte gardée ouverte " + id);
                for (const LevelEvent& e : level.events)
                    for (const EventAction& a : e.actions)
                        for (const std::string& t : split(a.target))
                            if (t == id && (a.type == "toggle" || a.type == "close" || a.type == "activate") && done.findObject(e.source))
                                fault(r.id, "un événement de " + e.source + " commande encore la porte gardée ouverte " + id);
            }
            // 5: a lever shown pulled is not offered any more.
            if (const LevelObject* l = done.findObject(id); l && l->prop<bool>("used", false) && !l->prop<bool>("oneShot", true))
                fault(r.id, "levier « used » sans « oneShot » : " + id);
        }
    }
    // 4 (a hidden reward has its « hidden: false », shown by that same event): « the world as built ».
    CHECK(faults == 0);
    // Every room done, everything kept is still there (a guardian apart: beaten) and still reached, as every way.
    for (const LevelObject& o : level.objects)
        if (outremonde::keptOnceTaken(o) && o.type != "enemy" && !done.findObject(o.id)) fault(o.id, "retiré par une salle réussie");
    CHECK(faults == 0);
    CHECK(accessFaults(done) == 0);
}

// The real game loop (headless): what Nova finds is written at once, and the next visit starts from it.
TEST_CASE("outremonde: what is found is kept from a visit to the next (headless game loop)") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    std::error_code ec;
    std::filesystem::remove(Save::file(), ec);
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 960;
    cfg.height = 540;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        std::string shard, heart, balise;
        int rooms = 0, hearts = 0;
        {
            std::unique_ptr<Scene> scene = makeOutremonde(g);
            CHECK(scene != nullptr);
            if (!scene) {
                app.shutdown();
                return;
            }
            GameScene* game = static_cast<GameScene*>(scene.get());
            app.pushScene(std::move(scene));
            app.runFrames(20);
            GameWorld* w = game->world();
            CHECK(game->inOutremonde());
            CHECK(w && w->training());  // nothing of it counts elsewhere (records, statistics of the campaign)
            if (!w) {
                app.shutdown();
                return;
            }
            rooms = game->exploration().total;
            CHECK(rooms >= 50);
            CHECK(game->exploration().visited == 1);
            CHECK(Save::load().visited == std::set<std::string>({"seuil"}));  // written on arrival
            hearts = w->player().maxHealth();
            // A shard, a crystal heart, the Ruée, then a balise far from the Seuil: each written when found.
            const LevelObject* s = firstOf(w->level(), "shard");
            const LevelObject* h = firstOf(w->level(), "heart_container");
            const LevelObject* t = firstOf(w->level(), "power_unlock", "dash");
            const LevelObject* c = nullptr;
            for (const LevelObject& o : w->level().objects)
                if (o.type == "checkpoint" && o.propStr("label") != "Balise du Seuil") c = &o;
            CHECK(s && h && t && c);
            if (s && h && t && c) {
                shard = s->id;
                heart = h->id;
                balise = c->id;
                const Vec2 at[] = {feet(*s), feet(*h), feet(*t)};
                for (const Vec2 p : at) {
                    w->startAt(p + Vec2{0.0f, 4.0f});
                    app.runFrames(40);
                }
                CHECK(w->player().maxHealth() == hearts + 1);
                CHECK(w->player().hasPower("dash"));
                Save now = Save::load();
                CHECK(now.taken.contains(shard));
                CHECK(now.taken.contains(heart));
                CHECK(now.taken.contains(t->id));
                CHECK(now.powers == std::vector<std::string>({"dash"}));
                CHECK(game->exploration().shardsBefore == 0);
                w->startAt(feet(*c));
                app.runFrames(40);
                now = Save::load();
                CHECK(now.balise == balise);
                CHECK(now.visited.size() >= 2);  // the rooms she was put in count as entered
                CHECK(now.mapCols > 0 && !now.map.empty());
                CHECK(game->exploration().visited == static_cast<int>(now.visited.size()));
            }
            app.popScene();
            app.runFrames(3);
        }
        if (!balise.empty()) {
            std::unique_ptr<Scene> scene = makeOutremonde(g);
            CHECK(scene != nullptr);
            if (scene) {
                GameScene* game = static_cast<GameScene*>(scene.get());
                app.pushScene(std::move(scene));
                app.runFrames(20);
                GameWorld* w = game->world();
                CHECK(w != nullptr);
                if (w) {
                    CHECK(w->level().findObject(shard) == nullptr);
                    CHECK(w->level().findObject(heart) == nullptr);
                    CHECK(firstOf(w->level(), "power_unlock", "dash") == nullptr);
                    CHECK(w->player().hasPower("dash"));
                    CHECK(w->player().maxHealth() == hearts + 1);
                    CHECK(w->player().health == w->player().maxHealth());
                    CHECK(game->exploration().shardsBefore == 1);
                    CHECK(game->exploration().total == rooms);
                    CHECK(game->exploration().visited >= 2);
                    const LevelObject* c = w->level().findObject(balise);
                    CHECK(c != nullptr);
                    if (c) CHECK(std::abs(w->player().center().x - c->rect.center().x) < 24.0f && std::abs(w->player().center().y - c->rect.center().y) < 48.0f);
                    if (c) {
                        // A fall: the scene made again from the save, Nova alive at that balise with all her hearts and
                        // everything found. `game` and `w` are gone with the scene that fell.
                        const Vec2 at = c->rect.center();
                        w->player().kill(*w);
                        app.runFrames(240);
                        GameScene* back = dynamic_cast<GameScene*>(app.topScene());
                        GameWorld* bw = back ? back->world() : nullptr;
                        CHECK(bw != nullptr);
                        if (bw) {
                            const Player& p = bw->player();
                            CHECK(bw->stats().deaths == 0);  // another world, not that one going on
                            CHECK(p.alive() && p.health == p.maxHealth() && p.maxHealth() == hearts + 1);
                            CHECK(std::abs(p.center().x - at.x) < 24.0f && std::abs(p.center().y - at.y) < 48.0f);
                            CHECK(p.hasPower("dash"));
                            CHECK(bw->level().findObject(shard) == nullptr);
                            CHECK(Save::load().balise == balise);
                            // Leaving while she falls (« Retour à la carte ») leaves: the fall brings nobody back here.
                            bw->player().kill(*bw);
                            app.runFrames(55);
                            back->quitToMenu();
                            app.runFrames(150);
                            CHECK(app.topScene() != nullptr && dynamic_cast<GameScene*>(app.topScene()) == nullptr);
                        }
                    }
                }
                app.popScene();
                app.runFrames(3);
            }
        }
    }
    app.shutdown();
    std::filesystem::remove(Save::file(), ec);
}

// GameScene::outremondeEvent: the end of a room is written at once, never by a Nova who falls, and holds after « Recommencer ».
TEST_CASE("outremonde: a room's end is kept by the game loop, not while Nova falls") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    std::error_code ec;
    std::filesystem::remove(Save::file(), ec);
    LevelData l = LevelData::makeEmpty("test_reussie", "Test", "sylvanox");
    l.objects = {obj("sol", "solid", {0, 400, 2400, 100}), obj("start", "player_start", {40, 352, 24, 48}),
                 obj("porte", "door", {300, 0, 16, 400}, Json{{"open", false}}),
                 obj("levier", "lever", {200, 384, 16, 16}, Json{{"targets", "porte"}})};
    l.metadata["outremonde"]["rooms"] = Json::array(
        {Json{{"id", "r1_1"}, {"rect", {0, 0, 2400, 500}},
              {"reussie", {{"source", "levier"}, {"trigger", "activate"}, {"objets", {{"porte", nullptr}}}}}}});
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 960;
    cfg.height = 540;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        PlayOptions opt;
        opt.level = l;
        opt.outremonde = true;
        app.pushScene(makeGameScene(g, "test_reussie", std::move(opt)));
        app.runFrames(20);
        GameScene* game = dynamic_cast<GameScene*>(app.topScene());
        CHECK(game && game->world());
        if (game && game->world()) {
            GameWorld& w = *game->world();
            CHECK(w.level().findObject("porte") != nullptr);
            w.emit("levier", "deactivate");  // another event of the same lever
            CHECK(Save::load().reussies.empty());
            w.player().kill(w);
            w.emit("levier", "activate");
            CHECK(Save::load().reussies.empty());
            app.runFrames(240);  // the scene made again
            game = dynamic_cast<GameScene*>(app.topScene());
            CHECK(game && game->world() && game->world()->player().alive());
        }
        if (game && game->world()) {
            game->world()->emit("levier", "activate");
            CHECK(Save::load().reussies == std::set<std::string>({"r1_1"}));
            game->restart();
            app.runFrames(120);
            game = dynamic_cast<GameScene*>(app.topScene());
            CHECK(game && game->world() && game->world()->level().findObject("porte") == nullptr);
        }
        while (app.topScene()) {
            app.popScene();
            app.runFrames(2);
        }
    }
    app.shutdown();
    std::filesystem::remove(Save::file(), ec);
}
