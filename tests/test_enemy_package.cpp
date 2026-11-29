// Entities made by an administrator (ADMINISTRATION › Ennemis, docs/ENEMY_FORMAT.md, game/enemies/EnemyPackage):
// the format's rules (each one refuses with its reason and, when it can, its line), the .cenemy package (round
// trip, exactly three files), three loose files told apart by their content, a copy independent of its original,
// the server's copy of the rules (server/src/enemyFormat.json), the download of the entities made online
// (game/online/EnemySync: checked, a refused file reported and the others installed, a stall or a failure
// offering « Jouer hors ligne », nothing installed during a level), and the layouts of the panel and the windows
// at 1280 × 720 and 1920 × 1080, in French and in English (nothing overlaps, every text holds in its room).

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <chrono>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <thread>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/core/Scene.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "editors/enemy_editor/EnemyEditAccess.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/EnemyPackage.h"
#include "game/online/EnemyPublication.h"
#include "game/online/EnemyRevisions.h"
#include "game/online/EnemySync.h"
#include "packaging/Sha256.h"
#include "packaging/ZipArchive.h"
#include "tests/TestFramework.h"
#include "ui/screens/AdminEnemies.h"
#include "ui/screens/ContentSyncScene.h"
#include "ui/widgets/CodeView.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

uint32_t crc32Of(const std::string& d, size_t from, size_t to) {
    uint32_t c = 0xffffffffu;
    for (size_t i = from; i < to; ++i) {
        c ^= static_cast<uint8_t>(d[i]);
        for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
    }
    return c ^ 0xffffffffu;
}

/// A PNG of `w` × `h` (RGBA, or its header saying RGB: colour type 2), as bytes.
std::string makePng(int w, int h, bool rgba = true) {
    SDL_Surface* s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    if (!s) return {};
    SDL_FillSurfaceRect(s, nullptr, SDL_MapSurfaceRGBA(s, 200, 80, 40, 255));
    const fs::path tmp = Paths::userDir() / "test_sheet.png";
    std::error_code ec;
    fs::create_directories(tmp.parent_path(), ec);
    IMG_SavePNG(s, Paths::toUtf8(tmp).c_str());
    SDL_DestroySurface(s);
    auto b = FileUtil::readBinary(tmp);
    std::string png = b ? std::string(b->begin(), b->end()) : std::string();
    if (!rgba && png.size() > 33) {
        png[25] = 2;
        const uint32_t c = crc32Of(png, 12, 29);
        for (int i = 0; i < 4; ++i) png[29 + i] = static_cast<char>((c >> (24 - 8 * i)) & 0xff);
    }
    return png;
}

const char* kAnimation = R"({
  "texture": "sprite.png",
  "frameWidth": 16,
  "frameHeight": 16,
  "pivot": [8, 16],
  "clips": {
    "idle": {"row": 0, "count": 4, "fps": 6, "loop": true},
    "walk": {"row": 1, "count": 6, "fps": 12, "loop": true},
    "telegraph": {"row": 2, "count": 2, "durations": [0.1, 0.12], "loop": false},
    "attack": {"row": 3, "count": 3, "fps": 12, "loop": false, "events": [{"frame": 1, "name": "hit"}]},
    "hurt": {"row": 4, "count": 2, "fps": 10, "loop": false},
    "death": {"row": 5, "count": 5, "fps": 10, "loop": false}
  }
}
)";

std::string enemyJson(const std::string& id = "test_mob", const std::string& extra = "") {
    return std::string("{\n") +
           "  \"format\": \"cosmic.enemy\",\n"
           "  \"id\": \"" + id + "\",\n"
           "  \"name\": \"Mob de test\",\n"
           "  \"family\": \"ground\",\n"
           "  \"animation\": \"animation.json\",\n"
           "  \"size\": [12, 12],\n"
           "  \"hp\": 3,\n"
           "  \"movement\": \"patrol\",\n"
           "  \"reaction\": \"chase\",\n" + extra +
           "  \"attacks\": [\n"
           "    {\"id\": \"bite\", \"name\": \"Morsure\", \"type\": \"melee\", \"damage\": 1, \"range\": 20}\n"
           "  ]\n"
           "}\n";
}

EnemyFiles validFiles(const std::string& id = "test_mob") {
    EnemyFiles f;
    f.enemy = enemyJson(id);
    f.animation = kAnimation;
    f.sprite = makePng(96, 96);
    return f;
}

/// The JSON text with `key` (a path "a.b") set to `v`, pretty.
std::string with(const std::string& text, const std::vector<std::string>& path, const Json& v) {
    Json j = Json::parse(text);
    Json* at = &j;
    for (size_t i = 0; i + 1 < path.size(); ++i) {
        const std::string& k = path[i];
        at = (!k.empty() && k[0] >= '0' && k[0] <= '9') ? &(*at)[static_cast<size_t>(std::stoi(k))] : &(*at)[k];
    }
    if (v.is_null()) at->erase(path.back());
    else (*at)[path.back()] = v;
    return j.dump(2);
}

bool says(const EnemyCheck& c, const std::string& part) {
    for (const EnemyProblem& p : c.problems)
        if ((p.file + " : " + p.text).find(part) != std::string::npos) return true;
    std::cout << "       expected « " << part << " » in:\n" << c.summary(20) << "\n";
    return false;
}

bool okOr(const EnemyCheck& c) {
    if (!c.ok()) std::cout << "       " << c.summary(20) << "\n";
    return c.ok();
}

struct Blank : Scene {
    void render(float) override {}
};

bool inside(const Rect& outer, const Rect& in) { return in.w <= 0.0f || outer.expanded(0.5f).containsRect(in); }
bool apart(const Rect& a, const Rect& b) {
    if (a.w <= 0.0f || b.w <= 0.0f || a.h <= 0.0f || b.h <= 0.0f) return true;
    return !a.expanded(-0.25f).intersects(b.expanded(-0.25f));
}
bool allApart(const std::vector<Rect>& rs) {
    for (size_t i = 0; i < rs.size(); ++i)
        for (size_t k = i + 1; k < rs.size(); ++k)
            if (!apart(rs[i], rs[k])) {
                std::cout << "       overlap " << i << " / " << k << "\n";
                return false;
            }
    return true;
}

}  // namespace

TEST_CASE("Enemy package: a valid package passes, and a .cenemy goes and comes back as it was") {
    ContentDatabase content;
    content.reload();
    const EnemyRefs refs = EnemyRefs::ofGame(content);
    CHECK(refs.projectiles.count("drone_bolt"));
    CHECK(refs.sounds.count("sounds/enemy_hurt.wav"));
    CHECK(refs.animations.count("animations/glowmite.json"));
    const EnemyFiles files = validFiles();
    const EnemyCheck c = checkEnemyPackage(refs, files);
    CHECK(okOr(c));
    CHECK(c.columns == 6 && c.rows == 6 && c.sheetW == 96 && c.sheetH == 96);
    CHECK(c.def.id == "test_mob" && c.def.attacks.size() == 1);
    const fs::path pkg = Paths::userDir() / "exports" / "test_mob.cenemy";
    std::string err;
    CHECK(writeEnemyPackage(files, pkg, &err));
    auto back = readEnemyPackage(pkg, &err);
    CHECK(back.has_value());
    CHECK(back->enemy == files.enemy && back->animation == files.animation && back->sprite == files.sprite);
    CHECK(okOr(checkEnemyPackage(refs, *back)));
    // A native of the game, exported (its animation and sheet, paths rewritten), imported back.
    ResourceManager res;
    res.init(nullptr, nullptr);
    const EnemyDefinition* glow = content.enemy("glowmite");
    CHECK(glow != nullptr);
    auto native = enemyFilesOf(*glow, res, &err);
    CHECK(native.has_value());
    const EnemyFiles nativePkg = packageForm(*native);
    CHECK(jstr(Json::parse(nativePkg.enemy), "animation") == "animation.json");
    CHECK(jstr(Json::parse(nativePkg.animation), "texture") == "sprite.png");
    CHECK(writeEnemyPackage(nativePkg, pkg, &err));
    auto nativeBack = readEnemyPackage(pkg, &err);
    CHECK(nativeBack.has_value());
    const EnemyCheck nc = checkEnemyPackage(refs, *nativeBack);
    CHECK(okOr(nc));
    CHECK(nc.def.hp == glow->hp && nc.def.attacks.size() == glow->attacks.size());
    // Every native a duplicate could start from follows the definition's rules (ranges, enums, names).
    for (const EnemyDefinition* d : content.enemies()) {
        if (!d->builtin || d->tutorial || !d->raid.empty()) continue;
        EnemyCheck dc;
        checkEnemyDefinition(refs, d->toJson().dump(2), dc);
        if (!dc.ok()) std::cout << "       " << d->id << "\n";
        CHECK(okOr(dc));
    }
}

TEST_CASE("Enemy package: each rule refuses with its reason, and its line when it has one") {
    ContentDatabase content;
    content.reload();
    const EnemyRefs refs = EnemyRefs::ofGame(content);
    const EnemyFiles good = validFiles();
    auto checkEnemy = [&](const std::string& enemy) {
        EnemyFiles f = good;
        f.enemy = enemy;
        return checkEnemyPackage(refs, f);
    };
    auto checkAnim = [&](const std::string& anim, const std::string& png = {}) {
        EnemyFiles f = good;
        f.animation = anim;
        if (!png.empty()) f.sprite = png;
        return checkEnemyPackage(refs, f);
    };
    // The definition.
    CHECK(says(checkEnemy("{ \"format\": "), "JSON invalide"));
    CHECK(says(checkEnemy(with(good.enemy, {"format"}, "cosmic.level")), "format : « cosmic.enemy » attendu"));
    CHECK(says(checkEnemy(with(good.enemy, {"id"}, "AB")), "id : 3 à 40 caractères"));
    CHECK(says(checkEnemy(with(good.enemy, {"id"}, std::string(41, 'a'))), "id : 3 à 40 caractères"));
    CHECK(says(checkEnemy(with(good.enemy, {"family"}, "dragon")), "family : valeur « dragon » inconnue"));
    CHECK(says(checkEnemy(with(good.enemy, {"movement"}, "teleporting")), "movement : valeur « teleporting » inconnue"));
    CHECK(says(checkEnemy(with(good.enemy, {"reaction"}, "sleep")), "reaction : valeur « sleep » inconnue"));
    CHECK(says(checkEnemy(with(good.enemy, {"attacks", "0", "type"}, "fireball")), "attacks[0].type : valeur « fireball » inconnue"));
    CHECK(says(checkEnemy(with(good.enemy, {"hp"}, 0)), "hp : 0 hors de [1 ; 10000]"));
    CHECK(says(checkEnemy(with(good.enemy, {"hp"}, 20000)), "hp : 20000 hors de"));
    CHECK(says(checkEnemy(with(good.enemy, {"attacks", "0", "count"}, 1.5)), "attacks[0].count : nombre entier attendu"));
    CHECK(says(checkEnemy(with(good.enemy, {"colour"}, "#ff0000")), "colour : champ inconnu"));
    CHECK(says(checkEnemy(with(good.enemy, {"name"}, nullptr)), "name : champ obligatoire manquant"));
    CHECK(says(checkEnemy(with(good.enemy, {"attacks", "0", "projectile"}, "nope")), "projectile « nope » introuvable"));
    CHECK(says(checkEnemy(with(good.enemy, {"attacks", "0", "hitEffect"}, "nope")), "effet « nope » introuvable"));
    CHECK(says(checkEnemy(with(good.enemy, {"sounds"}, Json{{"hurt", "sounds/nope.wav"}})), "son « sounds/nope.wav » introuvable"));
    CHECK(says(checkEnemy(with(good.enemy, {"attacks", "0", "summonId"}, "nope")), "entité « nope » inconnue"));
    CHECK(says(checkEnemy(with(good.enemy, {"tint"}, "red")), "couleur #rrggbb"));
    CHECK(says(checkEnemy(with(good.enemy, {"damageMultipliers"}, Json{{"lava", 2}})), "type de dégâts inconnu"));
    CHECK(says(checkEnemy(with(good.enemy, {"boss"}, Json{{"phases", Json::array({Json{{"attacks", Json::array({"nope"})}}})}})),
               "attaque « nope » absente"));
    CHECK(says(checkEnemy(with(good.enemy, {"animation"}, "animations/glowmite.json")), "animation : « animation.json » attendu"));
    CHECK(says(checkEnemy(with(good.enemy, {"raid"}, "asterion")), "champ inconnu"));
    // Its line: the field's own line in the file as written.
    {
        const std::string text = with(good.enemy, {"hp"}, -4);
        const auto lines = jsonLines(text);
        EnemyCheck c = checkEnemy(text);
        CHECK(!c.problems.empty() && c.problems.front().line == lines.at("hp") && c.problems.front().line > 1);
        const auto broken = checkEnemy("{\n  \"format\": \"cosmic.enemy\",\n  \"id\": \"x\"\n  \"hp\": 3\n}");
        CHECK(!broken.problems.empty() && broken.problems.front().line == 4);
    }
    // The clips it plays.
    CHECK(says(checkAnim(with(kAnimation, {"clips", "idle"}, nullptr)), "clip « idle » manquant"));
    CHECK(says(checkAnim(with(kAnimation, {"clips", "telegraph"}, nullptr)), "clip « telegraph » manquant"));
    CHECK(says(checkAnim(with(kAnimation, {"clips", "walk"}, nullptr)), "move, walk ou run"));
    CHECK(says(checkEnemy(with(good.enemy, {"attacks", "0", "attackAnim"}, "roar")), "clip « roar » manquant"));
    {
        EnemyFiles f = good;
        f.enemy = with(good.enemy, {"movement"}, "stationary");
        f.animation = with(kAnimation, {"clips", "walk"}, nullptr);
        f.sprite = makePng(80, 96);  // its largest clip is now death's 5 frames
        CHECK(okOr(checkEnemyPackage(refs, f)));  // a stationary entity needs no clip to move
    }
    // The animation and its sheet.
    CHECK(says(checkAnim(with(kAnimation, {"frameWidth"}, 300)), "frameWidth : 300 hors de [1 ; 256]"));
    CHECK(says(checkAnim(with(kAnimation, {"pivot"}, Json::array({20, 16}))), "pivot : [20, 16] hors de l'image"));
    CHECK(says(checkAnim(with(kAnimation, {"clips", "idle", "start"}, 1)), "start : non accepté"));
    CHECK(says(checkAnim(with(kAnimation, {"clips", "idle", "durations"}, Json::array({0.1}))), "1 durées pour 4 images"));
    CHECK(says(checkAnim(with(kAnimation, {"texture"}, "other.png")), "texture : « sprite.png » attendu"));
    CHECK(says(checkAnim(kAnimation, makePng(96, 96, false)), "image RGBA 8 bits attendue"));
    CHECK(says(checkAnim(kAnimation, makePng(95, 96)), "96 × 96 attendus"));
    CHECK(says(checkAnim(kAnimation, "not a png"), "ce n'est pas une image PNG"));
    {
        // 9 frames of 256: a sheet of 2304 pixels.
        std::string big = with(kAnimation, {"frameWidth"}, 256);
        big = with(big, {"clips", "walk", "count"}, 9);
        CHECK(says(checkAnim(big), "la planche ferait 2304 × 96 pixels (au plus 2048 × 2048)"));
    }
    // The package: exactly its three files.
    {
        ZipWriter z;
        z.add("enemy.json", good.enemy);
        z.add("animation.json", good.animation);
        z.add("sprite.png", good.sprite);
        z.add("readme.txt", std::string("hello"));
        const fs::path p = Paths::userDir() / "extra.cenemy";
        CHECK(z.save(p));
        std::string err;
        CHECK(!readEnemyPackage(p, &err) && err.find("readme.txt") != std::string::npos);
        ZipWriter z2;
        z2.add("enemy.json", good.enemy);
        z2.add("animation.json", good.animation);
        CHECK(z2.save(p));
        CHECK(!readEnemyPackage(p, &err) && err.find("sprite.png manque") != std::string::npos);
        CHECK(!readEnemyPackageBytes({1, 2, 3}, &err));
    }
    // Three loose files: told apart by their content, never their names.
    {
        const fs::path dir = Paths::userDir() / "loose";
        std::error_code ec;
        fs::create_directories(dir, ec);
        CHECK(FileUtil::writeTextAtomic(dir / "animation.json", good.sprite));  // the PNG
        CHECK(FileUtil::writeTextAtomic(dir / "sprite.png", good.enemy));       // the definition
        CHECK(FileUtil::writeTextAtomic(dir / "enemy.json", good.animation));   // the animation
        std::string err;
        auto f = sortLooseFiles({dir / "enemy.json", dir / "animation.json", dir / "sprite.png"}, &err);
        CHECK(f.has_value());
        CHECK(f->enemy == good.enemy && f->animation == good.animation && f->sprite == good.sprite);
        CHECK(FileUtil::writeTextAtomic(dir / "enemy.json", good.enemy));
        CHECK(!sortLooseFiles({dir / "enemy.json", dir / "animation.json", dir / "sprite.png"}, &err));
        CHECK(err.find("deux définitions") != std::string::npos);
        CHECK(!sortLooseFiles({dir / "enemy.json", dir / "animation.json"}, &err));
    }
    CHECK(validEnemyId("abc") && validEnemyId("mob_2") && !validEnemyId("ab") && !validEnemyId("Mob") && !validEnemyId("a-b"));
}

TEST_CASE("Enemy package: « Exporter » writes a package and a folder of its three files; the folder imports again as it is") {
    ContentDatabase content;
    content.reload();
    const EnemyRefs refs = EnemyRefs::ofGame(content);
    const EnemyFiles good = validFiles("export_mob");
    const fs::path dir = Paths::userDir() / "exports_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    const EnemyExport a = exportEnemyFiles(good, dir, "export_mob");
    CHECK(a.error.empty() && a.folderError.empty());
    CHECK(a.package == dir / "export_mob.cenemy" && a.folder == dir / "export_mob");
    for (int i = 0; i < 3; ++i) {
        auto bytes = FileUtil::readBinary(a.folder / enemySlotFile(i));
        CHECK(bytes.has_value());
        const std::string& want = i == 0 ? good.enemy : i == 1 ? good.animation : good.sprite;
        CHECK(bytes && std::string(bytes->begin(), bytes->end()) == want);  // exactly as the package has them
    }
    auto back = readEnemyPackage(a.package);
    CHECK(back && back->enemy == good.enemy && back->sprite == good.sprite);
    // Never over an older one: the package and the folder share the next free name.
    const EnemyExport b = exportEnemyFiles(good, dir, "export_mob");
    CHECK(b.package == dir / "export_mob_2.cenemy" && b.folder == dir / "export_mob_2");
    fs::create_directories(dir / "other_mob", ec);  // a folder alone takes the name too
    const EnemyExport c = exportEnemyFiles(good, dir, "other_mob");
    CHECK(c.package == dir / "other_mob_2.cenemy" && c.folder == dir / "other_mob_2");
    // The folder imports again: its files to their slots, the three files of the package, every rule passed.
    std::vector<fs::path> files, packages;
    CHECK(listEnemyFolder(a.folder, files, packages));
    CHECK(files.size() == 3 && packages.empty());
    EnemySlots s;
    for (const fs::path& p : files) CHECK(s.add(p) >= 0);
    CHECK(s.complete());
    CHECK(s.files().enemy == good.enemy && s.files().animation == good.animation && s.files().sprite == good.sprite);
    CHECK(okOr(checkEnemyPackage(refs, s.files())));
    // The exports folder itself: no loose file, its packages.
    files.clear();
    packages.clear();
    CHECK(listEnemyFolder(dir, files, packages));
    CHECK(files.empty() && packages.size() == 3);
}

TEST_CASE("Enemy package: the import's slots take files one at a time, in any order, told by their content") {
    const EnemyFiles good = validFiles("slot_mob");
    // Out of order, the names misleading: each to the slot its content says.
    EnemySlots s;
    std::string err;
    CHECK(s.offer("planche_finale.png", good.sprite, -1, &err) == 2);
    CHECK(s.count() == 1 && !s.complete() && s.slot[2].filled() && s.slot[0].empty());
    CHECK(s.offer("animation.json", good.enemy, -1, &err) == 0);  // a definition, whatever its name
    CHECK(s.count() == 2 && !s.complete());
    CHECK(s.offer("enemy.json", good.animation, -1, &err) == 1);
    CHECK(s.complete());
    CHECK(s.files().enemy == good.enemy && s.files().animation == good.animation && s.files().sprite == good.sprite);
    CHECK(s.names() == "animation.json · enemy.json · planche_finale.png");
    // Another sheet replaces the first; « Retirer » empties its slot.
    const std::string other = makePng(96, 96);
    CHECK(s.offer("autre.png", other, -1, &err) == 2 && s.slot[2].name == "autre.png");
    s.clear(1);
    CHECK(s.slot[1].empty() && s.count() == 2 && !s.complete());
    // A wrong file in a slot: refused there, with its reason.
    EnemySlots w;
    CHECK(w.offer("sprite.png", good.enemy, 2, &err) == -1);
    CHECK(!w.slot[2].filled() && w.slot[2].name == "sprite.png");
    CHECK(w.slot[2].error == "c'est la définition (format cosmic.enemy), pas la planche PNG");
    CHECK(err == "sprite.png : c'est la définition (format cosmic.enemy), pas la planche PNG");
    CHECK(w.offer("mob.png", good.sprite, 0, &err) == -1 && w.slot[0].error.find("c'est la planche PNG, pas la définition") == 0);
    CHECK(w.offer("mob.png", good.sprite, 2, &err) == 2 && w.slot[2].filled());  // the right one goes in
    // Nothing of the three: refused with why (in the slot named like it, if any).
    CHECK(w.offer("notes.json", "{\"titre\": 1}", -1, &err) == -1);
    CHECK(err == "notes.json : JSON ni de définition (format cosmic.enemy) ni d'animation (clips)");
    CHECK(w.slot[1].empty());
    CHECK(w.offer("enemy.json", "{\n  \"format\": \"cosmic.enemy\",\n  \"id\": \n}", -1, &err) == -1);
    CHECK(w.slot[0].error == "JSON illisible, ligne 4");
    CHECK(w.offer("lisez-moi.txt", "bonjour", -1, &err) == -1 && err.find("ni une image PNG") != std::string::npos);
    std::string big = good.animation;
    big.insert(big.size() - 2, std::string(70 * 1024, ' '));
    CHECK(w.offer("grosse.json", big, -1, &err) == -1 && w.slot[1].error == "fichier trop grand (au plus 64 Kio)");
    // A package is never a slot's file.
    const fs::path pkg = Paths::userDir() / "slot_mob.cenemy";
    CHECK(writeEnemyPackage(good, pkg));
    auto zip = FileUtil::readBinary(pkg);
    CHECK(zip && enemyFileKind(std::string(zip->begin(), zip->end())) == EnemyFileKind::Package);
    CHECK(w.offer("slot_mob.cenemy", std::string(zip->begin(), zip->end()), -1, &err) == -1 && err.find("paquet .cenemy") != std::string::npos);
}

TEST_CASE("Enemy package: a copy has its own id, its own animation and sheet; editing one never changes the other") {
    std::set<std::string> taken = {"glowmite", "glowmite_copie"};
    auto isTaken = [&](const std::string& id) { return taken.count(id) > 0; };
    CHECK(copyIdFor("glowmite", isTaken) == "glowmite_copie_2");
    CHECK(copyIdFor("bomber", isTaken) == "bomber_copie");
    CHECK(copyIdFor(std::string(40, 'a'), isTaken).size() <= 40);
    CHECK(freeIdFor("glowmite", isTaken) == "glowmite_2");

    ContentDatabase content;
    content.reload();
    const fs::path root = Paths::userDir() / "copies";
    EnemyRevisionStore store(root / "enemies");
    store.setAssetsDir(root / "enemy_assets");
    EnemyRefs refs = EnemyRefs::ofGame(content);
    // The original, then its copy: the same files, another id.
    auto install = [&](const EnemyFiles& pkg, const std::string& id, int revision) {
        EnemyFiles f = onlineForm(pkg, id);
        EnemyRevisionFile rev;
        rev.enemyId = id;
        rev.revision = revision;
        rev.sha256 = Sha256::hex(f.enemy);
        rev.size = static_cast<int64_t>(f.enemy.size());
        rev.created = true;
        rev.animation = jstr(Json::parse(f.enemy), "animation");
        const std::string tex = jstr(Json::parse(f.animation), "texture");
        std::map<std::string, EnemyAssetFile> manifest;
        manifest[rev.animation] = {rev.animation, "animation", Sha256::hex(f.animation), static_cast<int64_t>(f.animation.size()), "/api/v1/enemies/assets/x", tex};
        manifest[tex] = {tex, "sprite", Sha256::hex(f.sprite), static_cast<int64_t>(f.sprite.size()), "/api/v1/enemies/assets/y", ""};
        refs.enemies.insert(id);
        CreatedEnemyCheck c = EnemyRevisionStore::checkCreated(refs, rev, f.enemy, {{rev.animation, f.animation}, {tex, f.sprite}}, manifest, store.assetsDir());
        if (!c.ok) std::cout << "       " << c.error << "\n";
        CHECK(c.ok);
        std::vector<EnemyAssetFile> list;
        for (const auto& [k, v] : manifest) list.push_back(v);
        store.noteAssets(list);
        std::string err;
        CHECK(store.keepCreated(content, rev, f.enemy, std::move(c.def), &err));
        return f;
    };
    EnemyFiles original = validFiles("orig_mob");
    original.enemy = renamedDefinition(original.enemy, "orig_mob", "Original");
    const EnemyFiles a = install(packageForm(original), "orig_mob", 1);
    EnemyFiles copy = original;
    copy.enemy = renamedDefinition(original.enemy, "orig_mob_copie", "Original (copie)");
    const EnemyFiles b = install(packageForm(copy), "orig_mob_copie", 1);
    const EnemyDefinition* da = content.enemy("orig_mob");
    const EnemyDefinition* db = content.enemy("orig_mob_copie");
    CHECK(da && db && content.isCreatedEnemy("orig_mob") && content.isCreatedEnemy("orig_mob_copie"));
    CHECK(da->animation != db->animation);  // its own animation file…
    CHECK(jstr(Json::parse(a.animation), "texture") != jstr(Json::parse(b.animation), "texture"));  // …and its own sheet
    CHECK(fs::exists(store.assetsDir() / Paths::fromUtf8(db->animation)));
    // The copy edited (a revision 2 with another sheet): the original keeps its own.
    EnemyFiles edited = copy;
    edited.enemy = with(edited.enemy, {"hp"}, 9);
    edited.sprite = makePng(96, 96);
    {
        // Another colour: another file.
        SDL_Surface* s = SDL_CreateSurface(96, 96, SDL_PIXELFORMAT_RGBA32);
        SDL_FillSurfaceRect(s, nullptr, SDL_MapSurfaceRGBA(s, 10, 200, 90, 255));
        const fs::path tmp = Paths::userDir() / "other.png";
        IMG_SavePNG(s, Paths::toUtf8(tmp).c_str());
        SDL_DestroySurface(s);
        auto bytes = FileUtil::readBinary(tmp);
        edited.sprite.assign(bytes->begin(), bytes->end());
    }
    install(packageForm(edited), "orig_mob_copie", 2);
    CHECK(content.createdRevision("orig_mob_copie") == 2);
    CHECK(content.enemy("orig_mob_copie")->hp == 9);
    CHECK(content.enemy("orig_mob")->hp == 3);
    CHECK(content.enemy("orig_mob")->animation == da->animation);
    CHECK(content.enemy("orig_mob_copie")->animation != da->animation);
    // Read-only for the player, editable (published) in the administration; never saved over by the player.
    CHECK(enemyEditAccess(content, "orig_mob", false).readOnly());
    CHECK(enemyEditAccess(content, "orig_mob", true).publish);
    EnemyDefinition mine = *content.enemy("orig_mob");
    CHECK(!content.saveUserEnemy(mine));
    CHECK(content.isOnlineEnemy("orig_mob") && !content.isNativeEnemy("orig_mob"));
    // A campaign level revision bound to its revision 1 keeps it (records, replays); any other level plays the
    // current one (the copy's revision 2).
    {
        auto level = content.loadLevel("aethra_01");
        CHECK(level.has_value());
        LevelData bound = *level;
        setEnemyBinding(bound, {{"orig_mob_copie", 1}});
        CHECK(content.enemyBindingOf(bound).at("orig_mob_copie") == 1);
        CHECK(content.enemyFor("orig_mob_copie", bound)->hp == 3);
        CHECK(content.enemyFor("orig_mob_copie", *level)->hp == 9);
        CHECK(content.enemyFor("orig_mob_copie", std::map<std::string, int>{{"orig_mob_copie", 7}}) == nullptr);
    }
    // Kept: a game started again plays them, offline (store read back, files checked).
    CHECK(store.save());
    ContentDatabase again;
    again.reload();
    EnemyRevisionStore store2(root / "enemies");
    store2.setAssetsDir(root / "enemy_assets");
    store2.load();
    CHECK(store2.applyTo(again, "", "2.103.0") >= 3);
    CHECK(again.isCreatedEnemy("orig_mob") && again.createdRevision("orig_mob_copie") == 2 && again.enemy("orig_mob_copie")->hp == 9);
}

TEST_CASE("Enemy package: the server keeps the game's rules (server/src/enemyFormat.json)") {
    ContentDatabase content;
    content.reload();
    const Json rules = enemyFormatRules(EnemyRefs::ofGame(content));
    const fs::path file = Paths::dataDir().parent_path() / "server" / "src" / "enemyFormat.json";
    if (std::getenv("COSMIC_WRITE_ENEMY_FORMAT")) CHECK(FileUtil::writeTextAtomic(file, rules.dump(1) + "\n"));
    if (!fs::exists(file)) return;  // an installation without the server's sources
    auto kept = FileUtil::loadJson(file);
    CHECK(kept.has_value());
    if (*kept != rules) std::cout << "       server/src/enemyFormat.json differs: COSMIC_WRITE_ENEMY_FORMAT=1 cosmic_tests \"server keeps\"\n";
    CHECK(*kept == rules);
    CHECK(rules["enums"]["attackType"].size() == static_cast<size_t>(AttackType::Count));
    CHECK(rules["refs"]["animation"].contains("animations/glowmite.json"));
}

TEST_CASE("Enemy package: the examples of docs/ENEMY_FORMAT.md follow every rule") {
    const fs::path doc = Paths::dataDir().parent_path() / "docs" / "ENEMY_FORMAT.md";
    if (!fs::exists(doc)) return;  // an installation without the documentation
    ContentDatabase content;
    content.reload();
    const EnemyRefs refs = EnemyRefs::ofGame(content);
    auto text = FileUtil::readText(doc);
    CHECK(text.has_value());
    if (!text) return;
    std::erase(*text, '\r');  // a Windows checkout writes CRLF (.gitattributes text=auto)
    std::vector<std::string> blocks;
    for (size_t at = text->find("```json\n"); at != std::string::npos; at = text->find("```json\n", at)) {
        at += 8;
        const size_t end = text->find("```", at);
        blocks.push_back(text->substr(at, end - at));
        at = end + 3;
    }
    int examples = 0;
    for (size_t i = 0; i + 1 < blocks.size(); ++i) {
        if (blocks[i].find("\"cosmic.enemy\"") == std::string::npos) continue;
        EnemyCheck c;
        checkEnemyDefinition(refs, blocks[i], c, enemyformat::kAnimationFile);
        checkEnemyAnimation(blocks[i + 1], c, enemyformat::kSpriteFile);
        CHECK(okOr(c));
        CHECK(c.columns * c.frameW <= enemyformat::kSheetMax && c.rows * c.frameH <= enemyformat::kSheetMax);
        ++examples;
    }
    CHECK(examples == 2);
}

namespace {

/// A manifest of two entities made online: one good, one whose definition breaks a rule.
struct NetFixture {
    std::map<std::string, std::string> files;  // server path -> bytes
    Json manifest;
    NetFixture() {
        manifest = {{"format", "cosmic.enemy_revisions"}, {"enemies", Json::array()}, {"assets", Json::array()}};
        add("net_mob_a", enemyJson("net_mob_a"));
        add("net_mob_b", with(enemyJson("net_mob_b"), {"hp"}, 0));
    }
    void add(const std::string& id, const std::string& enemy) {
        EnemyFiles f = validFiles(id);
        f.enemy = enemy;
        f = onlineForm(f, id);
        const std::string anim = jstr(Json::parse(f.enemy), "animation"), tex = jstr(Json::parse(f.animation), "texture");
        const std::string defUrl = "/api/v1/enemies/" + id + "/revisions/1/file";
        const std::string animUrl = "/api/v1/enemies/assets/animation/" + anim.substr(anim.rfind('/') + 1);
        const std::string texUrl = "/api/v1/enemies/assets/sprite/" + tex.substr(tex.rfind('/') + 1);
        files[defUrl] = f.enemy;
        files[animUrl] = f.animation;
        files[texUrl] = f.sprite;
        manifest["enemies"].push_back({{"enemy_id", id},
                                       {"current", 1},
                                       {"created", true},
                                       {"name", "Réseau " + id},
                                       {"revisions", Json::array({{{"revision", 1},
                                                                   {"sha256", Sha256::hex(f.enemy)},
                                                                   {"size", f.enemy.size()},
                                                                   {"min_game_version", "2.0.0"},
                                                                   {"path", defUrl},
                                                                   {"animation", anim}}})}});
        manifest["assets"].push_back(
            {{"path", anim}, {"kind", "animation"}, {"sha256", Sha256::hex(f.animation)}, {"size", f.animation.size()}, {"file", animUrl}, {"texture", tex}});
        manifest["assets"].push_back({{"path", tex}, {"kind", "sprite"}, {"sha256", Sha256::hex(f.sprite)}, {"size", f.sprite.size()}, {"file", texUrl}});
    }
};

std::vector<EnemySync::Job> jobsFor(EnemyRevisionStore& store, const std::vector<EnemyRevisionFile>& todo) {
    const auto assets = store.manifestAssets();
    std::set<std::string> missing, given;
    for (const EnemyAssetFile& a : store.missingAssets()) missing.insert(a.path);
    std::vector<EnemySync::Job> jobs;
    for (const EnemyRevisionFile& f : todo) {
        EnemySync::Job job;
        job.rev = f;
        std::vector<std::string> paths = {f.animation};
        if (auto a = assets.find(f.animation); a != assets.end()) paths.push_back(a->second.texture);
        for (const std::string& p : paths)
            if (auto a = assets.find(p); a != assets.end() && missing.count(p) && given.insert(p).second) job.assets.push_back(a->second);
        jobs.push_back(std::move(job));
    }
    return jobs;
}

}  // namespace

TEST_CASE("Entities made online: downloaded and checked, a refused file reported, the others installed") {
    ContentDatabase content;
    content.reload();
    const fs::path root = Paths::userDir() / "sync_ok";
    EnemyRevisionStore store(root / "enemies");
    store.setAssetsDir(root / "enemy_assets");
    NetFixture net;
    auto todo = store.applyManifest(net.manifest, "https://test", content, "2.103.0");
    CHECK(todo.size() == 2 && todo[0].created && !todo[0].animation.empty());
    CHECK(store.missingAssets().size() == 4);
    EnemySync sync;
    sync.assetsDir = store.assetsDir();
    int fetched = 0;
    sync.fetch = [&](const std::string& path, size_t, std::shared_ptr<std::atomic<size_t>> received, std::function<void(const HttpResponse&)> done) {
        ++fetched;
        HttpResponse h;
        auto it = net.files.find(path);
        h.status = it == net.files.end() ? 404 : 200;
        if (it != net.files.end()) h.body = it->second;
        if (received) received->store(h.body.size());
        done(h);
    };
    EnemyRefs refs = EnemyRefs::ofGame(content);
    for (const auto& f : todo) refs.enemies.insert(f.enemyId);
    std::string finished = "-";
    sync.begin(jobsFor(store, todo), refs, store.manifestAssets(), [&](const std::string& e) { finished = e; });
    CHECK(sync.filesTotal() == 6);
    // A level being played: nothing starts.
    sync.update(0.1f, false, content, store);
    CHECK(sync.state() == EnemySync::State::Waiting && fetched == 0 && !sync.wantsScreen());
    for (int i = 0; i < 600 && sync.state() != EnemySync::State::Finished; ++i) {
        sync.update(0.016f, true, content, store);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(sync.state() == EnemySync::State::Finished);
    CHECK(fetched == 6 && sync.filesDone() == 6);
    CHECK(content.isCreatedEnemy("net_mob_a"));
    CHECK(!content.isCreatedEnemy("net_mob_b"));  // hp 0: refused
    CHECK(sync.errors().size() == 1 && sync.errors()[0].find("net_mob_b") != std::string::npos && sync.errors()[0].find("hp") != std::string::npos);
    CHECK(finished.find("net_mob_b") != std::string::npos);
    CHECK(sync.wantsScreen() && sync.offlineAllowed());  // the failure is shown until read
    sync.acknowledge();
    CHECK(!sync.wantsScreen());
    // Usable at once: its animation and sheet are assets of the game now.
    const EnemyDefinition* a = content.enemy("net_mob_a");
    CHECK(a && a->animation.rfind("animations/online/net_mob_a_", 0) == 0);
    CHECK(fs::exists(store.assetsDir() / Paths::fromUtf8(a->animation)));
    CHECK(store.missingAssets().size() == 2);  // net_mob_b's files were never kept
}

TEST_CASE("Entities made online: a stalled download offers « Jouer hors ligne », a failed one too") {
    ContentDatabase content;
    content.reload();
    const fs::path root = Paths::userDir() / "sync_stall";
    EnemyRevisionStore store(root / "enemies");
    store.setAssetsDir(root / "enemy_assets");
    NetFixture net;
    auto todo = store.applyManifest(net.manifest, "https://test", content, "2.103.0");
    const EnemyRefs refs = EnemyRefs::ofGame(content);
    {
        // The server never answers: 30 s without progress, then « Jouer hors ligne ».
        EnemySync sync;
        sync.assetsDir = store.assetsDir();
        std::vector<std::function<void(const HttpResponse&)>> waiting;
        sync.fetch = [&](const std::string&, size_t, std::shared_ptr<std::atomic<size_t>>, std::function<void(const HttpResponse&)> done) {
            waiting.push_back(std::move(done));
        };
        bool finished = false;
        sync.begin(jobsFor(store, todo), refs, store.manifestAssets(), [&](const std::string&) { finished = true; });
        sync.update(0.0f, true, content, store);
        CHECK(sync.state() == EnemySync::State::Running && sync.wantsScreen() && waiting.size() == 1);
        for (int i = 0; i < 29; ++i) sync.update(1.0f, true, content, store);
        CHECK(!sync.stalled() && !sync.offlineAllowed());
        sync.update(1.5f, true, content, store);
        CHECK(sync.stalled() && sync.offlineAllowed());
        sync.playOffline();
        CHECK(finished && sync.state() == EnemySync::State::Finished && !sync.wantsScreen());
        // The answer arriving afterwards changes nothing.
        HttpResponse late;
        late.status = 200;
        waiting[0](late);
        CHECK(!content.isCreatedEnemy("net_mob_a"));
    }
    {
        // Every download fails: each reported, the screen offers « Jouer hors ligne ».
        EnemySync sync;
        sync.assetsDir = store.assetsDir();
        sync.fetch = [&](const std::string&, size_t, std::shared_ptr<std::atomic<size_t>>, std::function<void(const HttpResponse&)> done) {
            HttpResponse h;
            h.status = 500;
            done(h);
        };
        sync.begin(jobsFor(store, todo), refs, store.manifestAssets(), {});
        for (int i = 0; i < 10 && sync.state() != EnemySync::State::Finished; ++i) sync.update(0.016f, true, content, store);
        CHECK(sync.state() == EnemySync::State::Finished);
        CHECK(sync.errors().size() == 2 && sync.wantsScreen() && sync.offlineAllowed());
        CHECK(sync.errors()[0].find("téléchargement impossible (500)") != std::string::npos);
        sync.playOffline();
        CHECK(!sync.wantsScreen());
    }
}

TEST_CASE("Enemy package: the panel and the windows at 1280×720 and 1920×1080 (FR / EN), nothing overlaps") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        app.pushScene(std::make_unique<Blank>());
        std::string code;
        for (int i = 0; i < 80; ++i) code += "  \"field_" + std::to_string(i) + "\": \"une valeur assez longue pour être coupée en fin de ligne, numéro " + std::to_string(i) + "\",\n";
        code = "{\n" + code + "  \"end\": true\n}";
        const std::vector<std::string> problems = {
            "Ligne 12 · enemy.json : attacks[0].projectile : projectile « boule_de_feu_geante » introuvable dans le jeu",
            "Ligne 3 · enemy.json : hp : 0 hors de [1 ; 10000]", "enemy.json : family : valeur « dragon » inconnue (ground, robot, flying, turret, fast, heavy, caster, miniboss)",
            "animation.json : clip « telegraph » manquant (l'entité le joue)", "sprite.png : 95 × 96 pixels : 96 × 96 attendus (frameWidth × plus grand count, frameHeight × lignes utilisées)",
            "animation.json : la planche ferait 2304 × 96 pixels (au plus 2048 × 2048)"};
        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            if (lang == Language::English) {
                CHECK(i18n::tr("Créer nouveau") == "Create new");
                CHECK(i18n::tr("Jouer hors ligne") == "Play offline");
                CHECK(i18n::tr("Modifier le code") == "Edit the code");
            }
            for (const Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
                app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                app.renderer().refreshOutputSize();
                app.runFrames(1);
                app.renderer().refreshOutputSize();
                UIContext& ui = g.ui;
                ui.begin(app, 1.0f / 60.0f);
                const float W = ui.screenW(), H = ui.screenH();
                CHECK(W == size.x && H == size.y);
                const Rect screen{0, 0, W, H};
                // ADMINISTRATION's body (its tabs on a second line: the narrowest case).
                const float Wb = std::min(W - ui.s(96), ui.s(1760)), x0 = (W - Wb) * 0.5f;
                const float bodyY = ui.s(36) + ui.s(52) + ui.s(22) + ui.s(52) + ui.s(16);
                const Rect body{x0, bodyY, Wb, H - bodyY - ui.s(64)};
                const Rect inner{body.x + ui.s(22), body.y + ui.s(18), body.w - ui.s(44), body.h - ui.s(36)};
                // The row of buttons.
                const AdminEnemies::TopBar T = AdminEnemies::topBar(ui, inner);
                CHECK(T.buttons.size() == 5);
                for (size_t i = 0; i < T.buttons.size(); ++i) {
                    CHECK(inside(inner, T.buttons[i]));
                    CHECK(ui.text().measure(T.labels[i], FontFace::Bold, ui.s(T.fontSize)).x <= T.buttons[i].w - ui.s(20));
                }
                CHECK(allApart(T.buttons));
                // The code panel (right half), editing with its problems.
                const float y = inner.y + ui.s(46) + ui.s(14);
                const float lw = std::floor((inner.w - ui.s(20)) * 0.5f);
                const Rect side{inner.x + lw + ui.s(20), y, inner.w - lw - ui.s(20), inner.bottom() - y};
                const Rect pin{side.x + ui.s(16), side.y + ui.s(14), side.w - ui.s(32), side.h - ui.s(28)};
                for (const auto& labels : {std::vector<std::string>{"Appliquer", "Annuler", "Copier"}, std::vector<std::string>{"Copier", "Modifier le code"}}) {
                    const AdminEnemies::CodePanel P = AdminEnemies::codePanel(ui, pin, "Gardien des Cristaux Chantants de la Forêt", "Native · lecture seule", labels,
                                                                              "Révision 12 en ligne · entité native : lecture seule (son éditeur publie ses révisions)", problems);
                    std::vector<Rect> blocks = {P.title, P.pill, P.tabs, P.actions, P.note, P.problems, P.code};
                    for (const Rect& r : blocks) CHECK(inside(pin, r));
                    CHECK(allApart({P.title, P.pill}));
                    CHECK(allApart({P.tabs, P.actions, P.note, P.problems, P.code}));
                    CHECK(allApart(P.buttons));
                    for (size_t i = 0; i < P.buttons.size(); ++i) {
                        CHECK(inside(P.actions, P.buttons[i]));
                        CHECK(ui.text().measure(labels[i], FontFace::Bold, ui.s(P.buttonSize)).x <= P.buttons[i].w - ui.s(20));
                    }
                    CHECK(ui.text().measure(P.noteShown, FontFace::Body, ui.s(P.noteSize)).x <= P.note.w + 0.5f);
                    for (const auto& l : P.problemLines) CHECK(ui.text().measure(l, FontFace::Body, ui.s(P.problemSize)).x <= P.problems.w - ui.s(16) + 0.5f);
                    CHECK(P.code.h > ui.s(120));
                    // The code inside: its rows wrapped to the room, the numbers apart.
                    const CodeViewLayout C = codeViewLayout(ui, P.code, code);
                    CHECK(inside(P.code, C.text) && inside(P.code, C.gutter) && inside(P.code, C.bar));
                    CHECK(allApart({C.gutter, C.text, C.bar}));
                    CHECK(C.columns >= 24 && C.rows > 82);  // the long lines wrapped
                    CHECK(static_cast<float>(C.columns) * C.cell <= C.text.w + 0.5f);
                    {
                        i18n::Verbatim v;
                        for (const char* ch : {"m", "W", "@", "é", "«"}) CHECK(ui.text().measure(ch, FontFace::Body, C.fontPx).x <= C.cell * 1.2f);
                    }
                }
                // The windows.
                auto checkDialog = [&](const AdminEnemies::Dialog& d, const std::vector<std::string>& buttons) {
                    CHECK(inside(screen, d.panel));
                    CHECK(inside(d.panel, d.title));
                    for (const Rect& r : d.rows) CHECK(inside(d.panel, r));
                    std::vector<Rect> all = d.rows;
                    all.push_back(d.title);
                    for (size_t i = 0; i < d.buttons.size(); ++i) {
                        CHECK(inside(d.panel, d.buttons[i]));
                        CHECK(ui.text().measure(buttons[i], FontFace::Bold, ui.s(12)).x <= d.buttons[i].w);
                        all.push_back(d.buttons[i]);
                    }
                    CHECK(allApart(all));
                };
                {
                    const auto L = AdminEnemies::createLayout(ui, "Identifiant déjà pris : choisissez-en un autre.");
                    checkDialog(L.d, {"Créer et ouvrir l'éditeur", "Annuler"});
                    CHECK(allApart({L.nameLabel, L.nameField, L.idLabel, L.idField, L.animLabel, L.list, L.preview, L.message}));
                    CHECK(ui.text().measure("Identifiant", FontFace::Bold, ui.s(17)).x <= L.idLabel.w);
                    CHECK(L.list.h >= ui.s(150) && L.preview.w >= ui.s(120));
                }
                {
                    const auto L = AdminEnemies::importLayout(ui, 0, {}, false, "Paquet refusé : fichier inattendu dans le paquet : « readme.txt »");
                    checkDialog(L.d, {"Annuler"});
                    CHECK(L.sources.size() == 3 && allApart(L.sources));
                    const char* labels[] = {"Paquet .cenemy…", "Trois fichiers…", "Depuis le presse-papiers"};
                    for (size_t i = 0; i < 3; ++i) {
                        CHECK(inside(L.d.rows[3], L.sources[i]));
                        CHECK(ui.text().measure(labels[i], FontFace::Bold, ui.s(L.sourceSize)).x <= L.sources[i].w - ui.s(20));
                    }
                    // The drop zone and its two lines; the three slots, each its parts one under the other.
                    CHECK(allApart({L.intro, L.drop, L.d.rows[2], L.d.rows[3], L.message}));
                    CHECK(inside(L.drop, L.dropLine) && inside(L.drop, L.dropSub) && allApart({L.dropLine, L.dropSub}));
                    CHECK(ui.text().measure("Glissez ici un .cenemy, ou enemy.json + animation.json + sprite.png", FontFace::Bold, ui.s(L.dropSize)).x <=
                          L.dropLine.w + 0.5f);
                    CHECK(ui.text().measure("ou le dossier qui les contient ; chaque fichier va dans sa case", FontFace::Body, ui.s(L.dropSubSize)).x <=
                          L.dropSub.w + 0.5f);
                    CHECK(L.slots.size() == 3 && allApart(L.slots));
                    for (size_t i = 0; i < 3; ++i) {
                        CHECK(inside(L.d.rows[2], L.slots[i]));
                        for (const Rect& r : {L.slotTitle[i], L.slotName[i], L.slotState[i], L.slotChoose[i], L.slotClear[i]}) CHECK(inside(L.slots[i], r));
                        CHECK(allApart({L.slotTitle[i], L.slotName[i], L.slotState[i], L.slotChoose[i], L.slotClear[i]}));
                        CHECK(ui.text().measure("Choisir…", FontFace::Bold, ui.s(L.slotButtonSize)).x <= L.slotChoose[i].w - ui.s(20));
                        CHECK(ui.text().measure("Retirer", FontFace::Bold, ui.s(L.slotButtonSize)).x <= L.slotClear[i].w - ui.s(20));
                        i18n::Verbatim v;
                        CHECK(ui.text().measure("animation.json", FontFace::Bold, ui.s(16)).x <= L.slotTitle[i].w);
                    }
                }
                {
                    const auto L = AdminEnemies::importLayout(ui, 1, problems, true, "Refusée : corrigez le fichier, puis importez-le de nouveau.");
                    checkDialog(L.d, {"Importer", "Retour", "Annuler"});
                    CHECK(allApart({L.source, L.preview, L.clipPrev, L.clipName, L.clipNext, L.stats, L.problems, L.conflictText, L.renameField, L.replace, L.message}));
                    for (const Rect& r : {L.preview, L.clipPrev, L.clipName, L.clipNext, L.stats}) CHECK(inside(L.d.rows[1], r));
                    CHECK(L.preview.h >= ui.s(140) && L.stats.w >= ui.s(300));
                    CHECK(ui.text().measure("Remplacer", FontFace::Bold, ui.s(14)).x <= L.replace.w - ui.s(16));
                    for (const auto& l : L.problemLines) CHECK(ui.text().measure(l, FontFace::Body, ui.s(L.problemSize)).x <= L.problems.w - ui.s(16) + 0.5f);
                    CHECK(L.problemLines.size() == 6);
                }
                {
                    const std::vector<std::string> paths = {"/home/joueur/.local/share/CosmicStudio/CosmicPlatformer/exports/gardien_des_cristaux_copie_2.cenemy",
                                                            "/home/joueur/.local/share/CosmicStudio/CosmicPlatformer/exports/gardien_des_cristaux_copie_2"};
                    const auto L = AdminEnemies::exportLayout(ui, "Le paquet .cenemy, et un dossier de ses trois fichiers (enemy.json, animation.json, sprite.png) qui "
                                                             "s'importe tel quel, sont écrits dans le dossier des exports :", paths, 7, true);
                    checkDialog(L.d, {"Ouvrir le dossier", "Fermer"});
                    std::vector<Rect> parts = {L.head, L.warnings};
                    CHECK(L.pathBox.size() == 2);
                    for (size_t i = 0; i < 2; ++i) {
                        for (const Rect& r : {L.pathKind[i], L.pathBox[i], L.pathCopy[i]}) {
                            CHECK(inside(L.d.rows[1 + i], r));
                            parts.push_back(r);
                        }
                        CHECK(ui.text().measure("Dossier", FontFace::Bold, ui.s(L.kindSize)).x <= L.pathKind[i].w);
                        CHECK(ui.text().measure("Copier", FontFace::Bold, ui.s(L.copySize)).x <= L.pathCopy[i].w - ui.s(20));
                        CHECK(L.pathBox[i].w > ui.s(300));
                    }
                    CHECK(allApart(parts));
                    CHECK(L.warnings.h >= ui.s(22) * 7);
                }
                // « Nouveaux contenus »: downloading, then failed with its button.
                for (int stage = 0; stage < 2; ++stage) {
                    contentsync::Texts t;
                    t.status = stage == 0 ? "Téléchargement des ennemis… 3 / 7" : "Téléchargement terminé : 6 fichiers refusés";
                    t.current = "Gardien des Cristaux Chantants de la Forêt Profonde d'Aethra";
                    t.info = "Le serveur ne répond plus depuis 31 s. Vous pouvez attendre, ou jouer hors ligne avec les contenus déjà installés : le reste sera "
                             "téléchargé à la prochaine connexion.";
                    if (stage == 1)
                        for (const auto& p : problems) t.errors.push_back("Gardien des Cristaux : " + p);
                    t.button = "Jouer hors ligne";
                    t.fraction = 0.43f;
                    const contentsync::Layout S = contentsync::layout(ui, t);
                    CHECK(inside(screen, S.panel));
                    for (const Rect& r : {S.title, S.status, S.bar, S.current, S.info, S.errors, S.button}) CHECK(inside(S.panel, r));
                    CHECK(allApart({S.title, S.status, S.bar, S.current, S.info, S.errors, S.button}));
                    CHECK(ui.text().measure(t.title, FontFace::Bold, ui.s(S.titleSize)).x <= S.title.w + 0.5f);
                    CHECK(ui.text().measure(S.statusShown, FontFace::Body, ui.s(S.statusSize)).x <= S.status.w + 0.5f);
                    {
                        i18n::Verbatim v;
                        CHECK(ui.text().measure(S.currentShown, FontFace::Body, ui.s(S.currentSize)).x <= S.current.w + 0.5f);
                    }
                    CHECK(ui.text().measureWrapped(t.info, FontFace::Body, ui.s(S.infoSize), S.info.w).y <= S.info.h + 0.5f);
                    for (const auto& l : S.errorLines) CHECK(ui.text().measure(l, FontFace::Body, ui.s(S.errorSize)).x <= S.errors.w + 0.5f);
                    CHECK(ui.text().measure(t.button, FontFace::Bold, ui.s(S.buttonSize)).x <= S.button.w - ui.s(20));
                }
                ui.end();
            }
        }
        i18n::setLanguage(Language::French);
        // The tab drawn for real (offline: nothing is sent): a native's code, then a package dropped on the
        // window, read, checked and previewed; the blocking screen's drawing.
        app.setWindowSize(1280, 720);
        app.renderer().refreshOutputSize();
        UIContext& ui = g.ui;
        AdminEnemies tab(g, [](const std::string&, bool) {}, [](const ApiResult&) { return false; });
        const Rect inner{60, 200, 1160, 440};
        auto frame = [&] {
            app.runFrames(1);
            ui.begin(app, 1.0f / 60.0f);
            tab.draw(inner);
            if (tab.modal()) tab.drawModal();
            ui.end();
        };
        tab.select("glowmite");
        for (int i = 0; i < 3; ++i) frame();
        CHECK(ui.navigable("enemies/codedef") && ui.navigable("enemies/act0"));
        const fs::path pkg = Paths::userDir() / "dropped.cenemy";
        CHECK(writeEnemyPackage(validFiles("dropped_mob"), pkg));
        tab.dropFile(Paths::toUtf8(pkg));
        for (int i = 0; i < 3; ++i) frame();
        CHECK(tab.modal());
        CHECK(tab.importStep() == 1);
        CHECK(ui.navigable("enemiesimport/ok") && ui.navigable("enemiesimport/clipnext"));
        // Then its three files one at a time, the window open, over several frames: each to its slot (a lone
        // .json or .png is never read as a package), the check and the preview once the third is there.
        {
            const EnemyFiles f = validFiles("dropped_loose");
            const fs::path dir = Paths::userDir() / "dropped_loose";
            std::error_code ec;
            fs::create_directories(dir, ec);
            CHECK(FileUtil::writeTextAtomic(dir / "feuille.png", f.sprite));
            CHECK(FileUtil::writeTextAtomic(dir / "def.json", f.enemy));
            CHECK(FileUtil::writeTextAtomic(dir / "anim.json", f.animation));
            CHECK(FileUtil::writeTextAtomic(dir / "notes.json", std::string("{\"titre\": 1}")));
            tab.dropFile(Paths::toUtf8(dir / "feuille.png"));
            for (int i = 0; i < 2; ++i) frame();
            CHECK(tab.importStep() == 0 && tab.importMessage().empty());
            CHECK(tab.importSlots() && tab.importSlots()->slot[2].name == "feuille.png" && tab.importSlots()->count() >= 1);
            CHECK(ui.navigable("enemiesimport/slot0choose") && ui.navigable("enemiesimport/slot2clear") && ui.navigable("enemiesimport/src1"));
            tab.dropFile(Paths::toUtf8(dir / "notes.json"));  // nothing of the three: refused, said
            frame();
            CHECK(tab.importStep() == 0 && tab.importMessage().find("notes.json : JSON ni de définition") == 0);
            tab.dropFile(Paths::toUtf8(dir / "def.json"));
            frame();
            CHECK(tab.importStep() == 0 && tab.importSlots()->slot[0].filled());
            tab.dropFile(Paths::toUtf8(dir / "anim.json"));
            for (int i = 0; i < 2; ++i) frame();
            CHECK(tab.importStep() == 1);
            CHECK(ui.navigable("enemiesimport/ok") && ui.navigable("enemiesimport/back"));
            // A folder holding them (the export's): the same.
            const EnemyExport ex = exportEnemyFiles(validFiles("dropped_folder"), Paths::userDir() / "exports_drop", "dropped_folder");
            tab.dropFile(Paths::toUtf8(ex.folder));
            for (int i = 0; i < 2; ++i) frame();
            CHECK(tab.importStep() == 1);
            CHECK(tab.importSlots()->slot[0].name == "enemy.json" && tab.importSlots()->slot[2].name == "sprite.png");
            // A .cenemy dropped on the sources (a refused file brought them back): read at once.
            tab.dropFile(Paths::toUtf8(dir / "notes.json"));
            frame();
            CHECK(tab.importStep() == 0);
            tab.dropFile(Paths::toUtf8(pkg));
            for (int i = 0; i < 2; ++i) frame();
            CHECK(tab.importStep() == 1 && ui.navigable("enemiesimport/ok"));
        }
        contentsync::Texts t;
        t.status = "Téléchargement des ennemis… 1 / 3";
        t.button = "Jouer hors ligne";
        app.runFrames(1);
        ui.begin(app, 1.0f / 60.0f);
        CHECK(!contentsync::draw(ui, t));
        ui.end();
    }
    app.shutdown();
}
