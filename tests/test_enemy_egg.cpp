// 2.107, « L'œuf » (docs/ENEMY_FORMAT.md § 2.3, game/enemies/EnemyEgg.cpp): at its first death an enemy may leave
// an egg (its own small health, its clip of cracks, a countdown) that hatches once into its rage form unless it is
// broken in time. And the two entities of Pyralis made to be imported (tools/assetgen/enemy_packages.py, their
// fixtures tests/data/enemies/*.cenemy): « mini_rapace » and the « mini_phenix » the egg was made for.
//   * the packages are their generator's, pass every rule of the import (in their order of publication: the
//     mini-phénix calls mini-rapaces), and their sheets show what their clips promise;
//   * the format's rules of the egg (never on a boss, never hatching into itself, its clips);
//   * a fight, end to end, with both packages installed as entities made online: the egg left at its first death
//     (no reward yet), broken in time (its real end, rewards once, its creatures vanishing with it), or not broken
//     (it hatches once into its rage, which never lays again; its end in rage is its real end), or hatching into
//     another entity (the same enemy for the level: its uid, its object);
//   * deterministic: the same fight twice gives the same digests at every step (replays, records, the TAS).

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyPackage.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/EnemyRevisions.h"
#include "packaging/Sha256.h"
#include "tests/TestFramework.h"

#ifdef _WIN32
#define COSMIC_EGG_NULL " > NUL 2>&1"
#else
#define COSMIC_EGG_NULL " > /dev/null 2>&1"
#endif

using namespace cosmic;

// A check that ends the test case when it fails (what follows needs it).
#define REQUIRE(cond)        \
    do {                     \
        CHECK(cond);         \
        if (!(cond)) return; \
    } while (0)

namespace {

constexpr float kDt = 1.0f / 120.0f;

fs::path fixture(const char* name) { return Paths::dataDir().parent_path() / "tests" / "data" / "enemies" / name; }

std::optional<EnemyFiles> package(const char* name) {
    std::string err;
    auto f = readEnemyPackage(fixture(name), &err);
    if (!f) std::cout << "       " << name << " : " << err << "\n";
    return f;
}

bool okOr(const EnemyCheck& c) {
    if (!c.ok()) std::cout << "       " << c.summary(20) << "\n";
    return c.ok();
}

bool says(const EnemyCheck& c, const std::string& part) {
    for (const EnemyProblem& p : c.problems)
        if ((p.file + " : " + p.text).find(part) != std::string::npos) return true;
    std::cout << "       expected « " << part << " » in:\n" << c.summary(20) << "\n";
    return false;
}

std::string with(const std::string& text, const std::vector<std::string>& path, const Json& v) {
    Json j = Json::parse(text);
    Json* at = &j;
    for (size_t i = 0; i + 1 < path.size(); ++i) at = &(*at)[path[i]];
    if (v.is_null()) at->erase(path.back());
    else (*at)[path.back()] = v;
    return j.dump(2);
}

/// The sheet's pixels (RGBA, row by row).
struct Sheet {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
    uint8_t alpha(int x, int y) const { return px[(static_cast<size_t>(y) * w + x) * 4 + 3]; }
    uint32_t rgba(int x, int y) const {
        const size_t i = (static_cast<size_t>(y) * w + x) * 4;
        return (uint32_t(px[i]) << 24) | (uint32_t(px[i + 1]) << 16) | (uint32_t(px[i + 2]) << 8) | px[i + 3];
    }
};

std::optional<Sheet> decode(const std::string& png) {
    SDL_IOStream* io = SDL_IOFromConstMem(png.data(), png.size());
    SDL_Surface* s = io ? IMG_Load_IO(io, true) : nullptr;
    if (!s) return std::nullopt;
    SDL_Surface* c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (!c) return std::nullopt;
    Sheet out;
    out.w = c->w;
    out.h = c->h;
    out.px.resize(static_cast<size_t>(c->w) * c->h * 4);
    for (int y = 0; y < c->h; ++y)
        std::memcpy(&out.px[static_cast<size_t>(y) * c->w * 4], static_cast<const uint8_t*>(c->pixels) + static_cast<size_t>(y) * c->pitch, static_cast<size_t>(c->w) * 4);
    SDL_DestroySurface(c);
    return out;
}

/// The opaque pixels of one frame, and how many pixels two frames differ by.
int opaque(const Sheet& s, int fw, int fh, int row, int col) {
    int n = 0;
    for (int y = 0; y < fh; ++y)
        for (int x = 0; x < fw; ++x) n += s.alpha(col * fw + x, row * fh + y) > 0 ? 1 : 0;
    return n;
}
int differ(const Sheet& s, int fw, int fh, int ra, int ca, int rb, int cb) {
    int n = 0;
    for (int y = 0; y < fh; ++y)
        for (int x = 0; x < fw; ++x) n += s.rgba(ca * fw + x, ra * fh + y) != s.rgba(cb * fw + x, rb * fh + y) ? 1 : 0;
    return n;
}

/// Installs a package as an entity made online (its files checked and kept as a downloaded one is: the paths of
/// its own animation and sheet under <user>/online/enemy_assets, where every game reads them).
bool install(ContentDatabase& content, EnemyRevisionStore& store, EnemyRefs& refs, const EnemyFiles& pkg, const std::string& id) {
    EnemyFiles f = onlineForm(pkg, id);
    EnemyRevisionFile rev;
    rev.enemyId = id;
    rev.revision = 1;
    rev.sha256 = Sha256::hex(f.enemy);
    rev.size = static_cast<int64_t>(f.enemy.size());
    rev.created = true;
    rev.animation = jstr(Json::parse(f.enemy), "animation");
    const std::string tex = jstr(Json::parse(f.animation), "texture");
    std::map<std::string, EnemyAssetFile> manifest;
    manifest[rev.animation] = {rev.animation, "animation", Sha256::hex(f.animation), static_cast<int64_t>(f.animation.size()), "/api/v1/enemies/assets/a", tex};
    manifest[tex] = {tex, "sprite", Sha256::hex(f.sprite), static_cast<int64_t>(f.sprite.size()), "/api/v1/enemies/assets/s", ""};
    refs.enemies.insert(id);
    CreatedEnemyCheck c = EnemyRevisionStore::checkCreated(refs, rev, f.enemy, {{rev.animation, f.animation}, {tex, f.sprite}}, manifest, store.assetsDir());
    if (!c.ok) {
        std::cout << "       " << id << " : " << c.error << "\n";
        return false;
    }
    std::vector<EnemyAssetFile> list;
    for (const auto& [k, v] : manifest) list.push_back(v);
    store.noteAssets(list);
    std::string err;
    return store.keepCreated(content, rev, f.enemy, std::move(c.def), &err);
}

/// The game's content with the two entities of Pyralis installed (and a test entity hatching into a mini-rapace).
ContentDatabase& pyralis() {
    static ContentDatabase* c = nullptr;
    if (c) return *c;
    c = new ContentDatabase();
    c->reload();
    static EnemyRevisionStore store(Paths::userDir() / "egg_test" / "enemies");
    store.setAssetsDir(Paths::userDir() / "online" / "enemy_assets");
    EnemyRefs refs = EnemyRefs::ofGame(*c);
    auto rapace = package("mini_rapace.cenemy");
    auto phenix = package("mini_phenix.cenemy");
    if (rapace && phenix) {
        CHECK(install(*c, store, refs, *rapace, "mini_rapace"));
        CHECK(install(*c, store, refs, *phenix, "mini_phenix"));
        // An entity whose egg hatches into another one (a mini-rapace): the rapace's sheet, its idle as its egg.
        EnemyFiles layer = *rapace;
        layer.enemy = with(rapace->enemy, {"id"}, "egg_test_layer");
        layer.enemy = with(layer.enemy, {"egg"}, Json{{"hatchSeconds", 2}, {"hp", 2}, {"anim", "idle"}, {"rageId", "mini_rapace"},
                                                      {"rage", {{"hp", 3}, {"scaleMultiplier", 1.5}}}});
        CHECK(install(*c, store, refs, layer, "egg_test_layer"));
    }
    return *c;
}

/// A closed room: floor at y 800, the player far away (out of every enemy's sight).
struct Room {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    Room() {
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_egg", "Test", "pyralis");
        l.intro.steps.clear();
        for (auto& o : l.objects)
            if (o.type == "solid") o.rect = {0, 800, 2400, 160};
        WorldServices s{res, audio, pyralis(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->seedGameplay(11);
        w->load(l);
        w->silent = true;
        w->player().spawn(*w, {120, 800}, false, false);
        for (int i = 0; i < 10; ++i) step();
    }
    void step() { w->fixedUpdate(PlayerInput{}, kDt); }
    void steps(int n) {
        for (int i = 0; i < n; ++i) step();
    }
    Enemy* spawn(const std::string& id, Vec2 feet, const std::string& object = {}) {
        Enemy* e = w->spawnEnemy(id, feet, true, object);
        step();
        return e;
    }
    /// One blow of 1 from the player; then the steps of its invulnerability.
    bool hit(Enemy* e, float amount = 1.0f) {
        DamageInfo d;
        d.amount = amount;
        d.type = DamageType::Melee;
        d.source = e->center() + Vec2{-12.0f, 0.0f};
        d.knockback = 0.0f;
        d.fromPlayer = true;
        const bool landed = e->takeDamage(*w, d);
        steps(20);
        return landed;
    }
    int alive(const std::string& id) const {
        int n = 0;
        for (const auto& e : w->enemies())
            if (e->def().id == id && e->alive()) ++n;
        return n;
    }
};

}  // namespace

TEST_CASE("Enemy egg: the two packages of Pyralis are their generator's and pass every rule of the import") {
    // As the other generators' checks: skipped where python3 + Pillow are missing (the Windows runner).
    if (std::system("python3 -c \"import PIL, numpy\"" COSMIC_EGG_NULL) == 0)
        CHECK(std::system("python3 tools/assetgen/enemy_packages.py --check" COSMIC_EGG_NULL) == 0);
    else
        std::printf("  (python3 + Pillow absents : vérification des paquets de Pyralis sautée)\n");
    ContentDatabase content;
    content.reload();
    EnemyRefs refs = EnemyRefs::ofGame(content);
    auto rapace = package("mini_rapace.cenemy");
    auto phenix = package("mini_phenix.cenemy");
    REQUIRE(rapace && phenix);
    // The rapace first (the mini-phénix calls it: published before it, or refused with its reason).
    CHECK(says(checkEnemyPackage(refs, *phenix), "attacks[1].summonId : entité « mini_rapace » inconnue"));
    const EnemyCheck rc = checkEnemyPackage(refs, *rapace);
    CHECK(okOr(rc));
    CHECK(rc.def.id == "mini_rapace" && rc.def.flying && rc.def.attacks.size() == 1 && rc.def.attacks[0].type == AttackType::Lunge);
    CHECK(rc.frameW == 32 && rc.frameH == 32 && rc.sheetW == rc.columns * 32 && rc.sheetH == rc.rows * 32);
    refs.enemies.insert("mini_rapace");
    const EnemyCheck pc = checkEnemyPackage(refs, *phenix);
    CHECK(okOr(pc));
    // The review's corrections: its summon is the rapace and hurts nobody, 4 health, its egg wired to its clips.
    const EnemyDefinition& d = pc.def;
    CHECK(d.id == "mini_phenix" && d.hp == 4.0f && d.flying && !d.isBoss);
    const AttackDef* call = d.attack("raptor_hatch");
    REQUIRE(call != nullptr);
    CHECK(call->type == AttackType::Summon && call->summonId == "mini_rapace" && call->damage == 0.0f && call->maxSummoned == 2);
    REQUIRE(d.egg.has_value());
    CHECK(d.egg->hatchSeconds == 6.0f && d.egg->hp == 3.0f && d.egg->anim == "egg" && d.egg->rageId.empty() && d.egg->rage.anim == "rage");
    CHECK(pc.clipsNeeded.count("egg") && pc.clipsNeeded.count("rage"));
    CHECK(pc.frameW == 40 && pc.frameH == 40 && pc.sheetW == pc.columns * 40 && pc.sheetH == pc.rows * 40);
    // Its description says what happens (its egg, its rage), not what does not.
    CHECK(d.description.find("œuf") != std::string::npos && d.description.find("rage") != std::string::npos);
    // The sheets show what their clips promise.
    for (const auto* pkg : {&*rapace, &*phenix}) {
        const Json anim = Json::parse(pkg->animation);
        const int fw = anim["frameWidth"].get<int>(), fh = anim["frameHeight"].get<int>();
        auto sheet = decode(pkg->sprite);
        REQUIRE(sheet.has_value());
        auto clip = [&](const char* name) { return std::pair<int, int>{anim["clips"][name]["row"].get<int>(), anim["clips"][name]["count"].get<int>()}; };
        const auto [idleRow, idleN] = clip("idle");
        int idleMax = 0;
        for (int k = 0; k < idleN; ++k) idleMax = std::max(idleMax, opaque(*sheet, fw, fh, idleRow, k));
        // every frame drawn but the last of its death, which is empty (it broke into embers)
        for (const auto& [name, c] : anim["clips"].items()) {
            const int row = c["row"].get<int>(), n = c["count"].get<int>();
            for (int k = 0; k < n; ++k) {
                const bool last = name == "death" && k == n - 1;
                if (last) CHECK(opaque(*sheet, fw, fh, row, k) == 0);
                else if (opaque(*sheet, fw, fh, row, k) == 0) {
                    std::cout << "       " << name << " " << k << " empty\n";
                    CHECK(false);
                }
            }
        }
        // its wings beat: every frame of idle and move differs from the next by many pixels
        for (const char* name : {"idle", "move"}) {
            const auto [row, n] = clip(name);
            for (int k = 0; k < n; ++k) CHECK(differ(*sheet, fw, fh, row, k, row, (k + 1) % n) > fw * fh / 20);
        }
        // its telegraph stands out from its rest; its hurt is a flash over it, no shape bigger than itself
        CHECK(differ(*sheet, fw, fh, clip("telegraph").first, clip("telegraph").second - 1, idleRow, 0) > fw * fh / 8);
        const auto [hurtRow, hurtN] = clip("hurt");
        for (int k = 0; k < hurtN; ++k) CHECK(opaque(*sheet, fw, fh, hurtRow, k) <= idleMax * 5 / 4);
    }
}

TEST_CASE("Enemy egg: the format's rules (never on a boss, never into itself, its clips), and its round trip") {
    ContentDatabase content;
    content.reload();
    EnemyRefs refs = EnemyRefs::ofGame(content);
    refs.enemies.insert("mini_rapace");
    auto phenix = package("mini_phenix.cenemy");
    REQUIRE(phenix.has_value());
    auto checkEnemy = [&](const std::string& text) {
        EnemyFiles f = *phenix;
        f.enemy = text;
        return checkEnemyPackage(refs, f);
    };
    const std::string good = phenix->enemy;
    CHECK(says(checkEnemy(with(good, {"boss"}, Json{{"phases", Json::array()}})), "egg : un boss ne laisse pas d'œuf"));
    CHECK(says(checkEnemy(with(good, {"egg", "rageId"}, "mini_phenix")), "egg.rageId : une entité ne peut pas éclore en elle-même"));
    CHECK(says(checkEnemy(with(good, {"egg", "rageId"}, "nope")), "egg.rageId : entité « nope » inconnue"));
    CHECK(says(checkEnemy(with(good, {"egg", "anim"}, "shell")), "clip « shell » manquant"));
    CHECK(says(checkEnemy(with(good, {"egg", "hatchSeconds"}, 0.5)), "egg.hatchSeconds : 0,5 hors de [1 ; 60]"));
    CHECK(says(checkEnemy(with(good, {"egg", "colour"}, "red")), "egg.colour : champ inconnu"));
    CHECK(says(checkEnemy(with(good, {"egg", "rage", "speedMultiplier"}, 9)), "egg.rage.speedMultiplier : 9 hors de"));
    // Its rage's clip is needed when it hatches into itself, not when it hatches into another entity (its own sheet).
    {
        EnemyFiles f = *phenix;
        Json a = Json::parse(f.animation);
        a["clips"]["fury"] = a["clips"]["rage"];  // the rage clip renamed (its row and the sheet unchanged)
        a["clips"].erase("rage");
        f.animation = a.dump(2);
        CHECK(says(checkEnemyPackage(refs, f), "clip « rage » manquant"));
        f.enemy = with(good, {"egg", "rageId"}, "mini_rapace");
        CHECK(okOr(checkEnemyPackage(refs, f)));
    }
    // Its round trip: the definition read, written and read again keeps its egg; an enemy without one writes none
    // (the definitions of before and the fingerprints of their levels unchanged).
    const EnemyCheck c = checkEnemyPackage(refs, *phenix);
    REQUIRE(c.def.egg.has_value());
    const EnemyDefinition back = EnemyDefinition::fromJson(c.def.toJson());
    REQUIRE(back.egg.has_value());
    CHECK(back.egg->toJson() == c.def.egg->toJson());
    CHECK(back.egg->rage.hp == 5.0f && back.egg->rage.score == 300 && back.egg->rage.hasLight && back.egg->rage.scaleMultiplier == 1.15f);
    EnemyCheck again;
    checkEnemyDefinition(refs, c.def.toJson().dump(2), again, enemyformat::kAnimationFile);
    CHECK(okOr(again));
    for (const EnemyDefinition* d : content.enemies()) {  // 2.231: the Noyelle of the Racines; the Cocondre of the Galeries;
        if (d->id == "noyelle" || d->id == "cocondre" || d->id == "scorpillon") continue;  // 2.248: the Scorpillon of the Sables
        CHECK(!d->egg.has_value());
        CHECK(!d->toJson().contains("egg"));
    }
    // The server keeps the rules of the egg too (its copy, written from the game's).
    const Json rules = enemyFormatRules(refs);
    CHECK(rules["objects"]["enemy"].contains("egg") && rules["objects"]["egg"]["rageId"]["type"] == "enemy" &&
          rules["objects"]["rage"]["anim"]["type"] == "clip");
}

TEST_CASE("Enemy egg: broken in time, the egg is its real end (rewards once, its creatures with it)") {
    Room r;
    Enemy* e = r.spawn("mini_phenix", {1400, 700}, "phenix_1");
    REQUIRE(e != nullptr);
    CHECK(e->maxHp() == 4.0f && !e->inEgg() && e->eggStage() == 0);
    // Its call first: two mini-rapaces (its creatures).
    CHECK(e->forceAttack(*r.w, "raptor_hatch"));
    r.steps(150);
    CHECK(r.alive("mini_rapace") == 2);
    // Four blows: its first death leaves its egg, nothing more (no score, no kill, its creatures still there).
    for (int i = 0; i < 4; ++i) CHECK(r.hit(e));
    CHECK(e->inEgg() && e->alive() && e->eggStage() == 1);
    CHECK(e->hp() == 3.0f && e->maxHp() == 3.0f);
    CHECK(e->box.w == 12.0f && e->box.h == 14.0f);
    CHECK(r.w->stats().kills == 0 && r.w->stats().scoreBonus == 0);
    CHECK(r.alive("mini_rapace") == 2);
    CHECK(!e->forceAttack(*r.w, "ember_shot"));  // an egg never attacks
    // It falls to the floor (a flyer's egg too) and lies there, its countdown running.
    r.steps(150);
    CHECK(std::abs(e->box.bottom() - 800.0f) < 0.5f && !e->flies());
    CHECK(e->eggLeft() > 4.0f && e->eggLeft() < 5.0f && e->eggProgress() > 0.2f);
    // Three blows break it in time: its real end, rewarded once; its creatures vanish with it.
    for (int i = 0; i < 3; ++i) CHECK(r.hit(e));
    CHECK(!e->alive() && !e->hatched());
    CHECK(r.w->stats().kills == 1 && r.w->stats().scoreBonus == 250);
    r.steps(2);
    CHECK(r.alive("mini_rapace") == 0);
    // It never hatches afterwards, and is gone.
    r.steps(1000);
    CHECK(r.alive("mini_phenix") == 0 && r.w->stats().kills == 1 && r.w->stats().scoreBonus == 250);
}

TEST_CASE("Enemy egg: not broken, it hatches once into its rage, whose end is its real end") {
    Room r;
    Enemy* e = r.spawn("mini_phenix", {1400, 700}, "phenix_2");
    REQUIRE(e != nullptr);
    const uint32_t uid = e->uid();
    const float speed = e->def().speed;
    for (int i = 0; i < 4; ++i) CHECK(r.hit(e));
    REQUIRE(e->inEgg());
    // A blow on it (past the guard of a fresh egg), not enough: it hatches when its 6 seconds are over.
    r.steps(20);
    CHECK(r.hit(e));
    int stepsToHatch = 0;
    while (e->inEgg() && stepsToHatch < 2000) {
        r.step();
        ++stepsToHatch;
    }
    const int laidSteps = 20 + 20 + 20 + stepsToHatch;  // laid by the 4th blow: its 20 steps, the wait, the 5th blow
    CHECK(laidSteps >= 6 * 120 - 2 && laidSteps <= 6 * 120 + 2);
    CHECK(e->alive() && e->hatched() && e->eggStage() == 2 && !e->inEgg() && e->uid() == uid);
    // Its rage: its own health in rage, faster, bigger, its own light; no egg any more, nothing rewarded yet.
    CHECK(e->hp() == 5.0f && e->maxHp() == 5.0f);
    CHECK(std::abs(e->def().speed - speed * 1.35f) < 0.01f);
    CHECK(std::abs(e->def().scale - 1.15f) < 0.001f && e->lightColor() == Color::fromHex("#ffd23c"));
    CHECK(!e->def().egg.has_value());
    CHECK(e->box.w == 18.0f && e->box.h == 20.0f && e->flies());
    CHECK(r.w->stats().kills == 0 && r.w->stats().scoreBonus == 0);
    // Its end in rage: no second egg, its real end with its rage's score.
    r.steps(60);
    for (int i = 0; i < 5 && e->alive(); ++i) CHECK(r.hit(e));
    CHECK(!e->alive() && !e->inEgg());
    CHECK(r.w->stats().kills == 1 && r.w->stats().scoreBonus == 300);
    r.steps(400);
    CHECK(r.alive("mini_phenix") == 0 && r.w->stats().kills == 1);
}

TEST_CASE("Enemy egg: hatching into another entity, it stays the same enemy for its level") {
    Room r;
    Enemy* e = r.spawn("egg_test_layer", {1400, 700}, "layer_1");
    REQUIRE(e != nullptr);
    const uint32_t uid = e->uid();
    CHECK(r.hit(e));  // its 1 health: its egg
    REQUIRE(e->inEgg());
    CHECK(e->hp() == 2.0f);
    r.steps(2 * 120 + 10);
    CHECK(!e->inEgg() && e->hatched() && e->alive());
    // A mini-rapace now (its definition, its sheet), with the overrides of its rage, the same uid and object.
    CHECK(e->def().id == "mini_rapace" && e->uid() == uid && e->objectId() == "layer_1");
    CHECK(e->hp() == 3.0f && std::abs(e->def().scale - 1.5f) < 0.001f);
    CHECK(e->animator().has("idle") && !e->animator().has("egg"));
    r.steps(60);  // past the guard of its hatching
    for (int i = 0; i < 5 && e->alive(); ++i) r.hit(e);
    CHECK(!e->alive() && r.w->stats().kills == 1 && r.w->stats().scoreBonus == 60);
}

TEST_CASE("Enemy egg: an enemy without one dies at once, as before") {
    Room r;
    Enemy* e = r.spawn("mini_rapace", {1400, 700}, "rapace1");  // a level's enemy (2.180: only those count)
    REQUIRE(e != nullptr);
    CHECK(r.hit(e));
    CHECK(!e->alive() && e->eggStage() == 0 && r.w->stats().kills == 1);
}

TEST_CASE("Enemy egg: the same fight twice, the same digests at every step") {
    auto run = []() {
        Room r;
        std::vector<uint64_t> digests;
        Enemy* e = r.spawn("mini_phenix", {1400, 700});
        if (!e) return digests;
        for (int i = 0; i < 4; ++i) r.hit(e);
        for (int i = 0; i < 6 * 120 + 300; ++i) {
            r.step();
            if (i == 200) r.hit(e);
            digests.push_back(simulationStateHash(*r.w));
        }
        return digests;
    };
    const auto a = run(), b = run();
    REQUIRE(!a.empty());
    CHECK(a == b);
}
