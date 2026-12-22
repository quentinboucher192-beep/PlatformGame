// 2.191: L'Outremonde (docs/OUTREMONDE.md) — the world as tools/levelgen/outremonde.py builds it, what the save keeps
// from a visit to the next, and what can be reached with which power.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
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
#include "game/levels/LevelAnalyzer.h"
#include "game/outremonde/Outremonde.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"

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
}  // namespace

TEST_CASE("outremonde: the save comes back as written, a damaged one gives what can be read") {
    Save s;
    s.visited = {"seuil", "r0_1"};
    s.taken = {"fragment_10_20", "coeur_-3_4"};
    s.powers = {"dash", "triple_jump"};
    s.balise = "balise_1168_616";
    s.mapCols = 5;
    s.mapRows = 3;
    s.map = {1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0};  // starts with cells seen: an empty first run
    const Save b = Save::fromJson(Json::parse(s.toJson().dump()));  // through the text of a file
    CHECK(b.visited == s.visited);
    CHECK(b.taken == s.taken);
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
    CHECK(guardians == lay.count("gardien"));
    // Nothing hidden stays hidden for ever: a guardian's defeat shows it (her reward is not taken over her head).
    int rewards = 0;
    for (const LevelObject& o : level.objects) {
        if (!o.prop<bool>("hidden", false)) continue;
        bool shown = false;
        for (const LevelEvent& e : level.events) {
            const LevelObject* by = e.trigger == "bossDefeated" ? level.findObject(e.source) : nullptr;
            for (const EventAction& a : e.actions) shown = shown || (by && a.type == "spawn" && a.target == o.id);
        }
        if (!shown) std::printf("  objet caché que rien ne montre : %s\n", o.id.c_str());
        CHECK(shown);
        ++rewards;
    }
    CHECK(rewards >= guardians);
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
        bool ok = !reach.empty() && reach.size() <= 9;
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
    for (const LevelObject& o : level.objects)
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
    // (What only a form of Nova reaches — metadata « passages », étape 3 — is walked in test_outremonde_formes.cpp.)
    std::vector<Rect> behind;
    if (const Json ps = jfield(jfield(level.metadata, "outremonde"), "passages"); ps.is_array())
        for (const Json& p : ps)
            if (const Json r = jfield(p, "rect"); r.is_array() && r.size() == 4)
                behind.push_back({r[0].get<float>(), r[1].get<float>(), r[2].get<float>(), r[3].get<float>()});
    for (const LevelObject& o : level.objects)
        if (outremonde::keptOnceTaken(o) || o.type == "checkpoint") {
            if (std::any_of(behind.begin(), behind.end(), [&](const Rect& r) { return r.contains(o.rect.center()); })) continue;
            targets.push_back(o.rect.center());
            what.push_back(&o);
        }
    const std::vector<float> all = routesFrom(level, content(), feet(*start), targets);
    int lost = 0;
    for (size_t i = 0; i < all.size(); ++i)
        if (!std::isfinite(all[i])) {
            if (++lost <= 12) std::printf("  hors d'atteinte : %s (%s) à (%.0f, %.0f)\n", what[i]->id.c_str(), what[i]->type.c_str(), targets[i].x, targets[i].y);
        }
    CHECK(lost == 0);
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
