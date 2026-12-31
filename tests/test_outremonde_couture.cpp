// L'Outremonde, grand monde step 5 (docs/OUTREMONDE_GRAND_MONDE.md, « La couture »): the world in several files, one pair
// of pipes between each and the next, and what the player owns (powers, crystal hearts, shards, forms, dens beaten) counted in both.

#include <algorithm>
#include <cmath>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/BlackHole.h"
#include "game/levels/LevelAnalyzer.h"
#include "game/outremonde/FormesMonde.h"
#include "game/outremonde/Monde.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;

struct Files {
    std::optional<outremonde::Monde> monde;
    std::optional<LevelData> a, b;
    std::vector<LevelData> tous;  // 2.235: every file of the world, in the index's order
    explicit Files(bool all = false) {
        if (const auto j = FileUtil::loadJson(Paths::dataDir() / outremonde::kMondeFile)) monde = outremonde::Monde::fromJson(*j);
        if (!monde || monde->fichiers.size() < 2) return;
        std::string err;
        a = outremonde::loadLevel(&err, monde->fichiers[0].fichier.c_str());
        b = outremonde::loadLevel(&err, monde->fichiers[1].fichier.c_str());
        for (size_t k = 0; all && k < monde->fichiers.size(); ++k)
            if (auto l = outremonde::loadLevel(&err, monde->fichiers[k].fichier.c_str())) tous.push_back(std::move(*l));
    }
    bool ok() const { return a && b && (tous.empty() || tous.size() == monde->fichiers.size()); }
};

std::vector<const LevelObject*> coutures(const LevelData& l, const std::string& vers = {}) {
    std::vector<const LevelObject*> out;
    for (const LevelObject& o : l.objects)
        if (o.type == "pipe" && !o.propStr("fichier").empty() && (vers.empty() || o.propStr("fichier") == vers)) out.push_back(&o);
    return out;
}

PlayerInput down() {
    PlayerInput in;
    in.held[static_cast<int>(Action::MoveDown)] = true;
    in.move.y = 1;
    return in;
}

void run(GameWorld& w, int frames, PlayerInput in = {}) {
    for (int i = 0; i < frames; ++i) w.fixedUpdate(in, kDt);
}
}  // namespace

TEST_CASE("outremonde couture: each file is reached from the one before by one pair of standing pipes, each the other's way out") {
    const Files f(true);
    CHECK(f.ok());
    if (!f.ok()) return;
    const std::vector<outremonde::Monde::Fichier>& fs = f.monde->fichiers;
    // 800 salles par région: the file before is the one it is reached from, not always the one before it in the index (a
    // suite under the whole world is reached from its region's file, the coudre_loin of the generator). From the Seuil's
    // file, every pair of files that share pipes is one way down: each file reached once, by one pair, and no other pipe.
    std::vector<int> avant(f.tous.size(), -1);
    std::vector<size_t> ordre{0};
    for (size_t q = 0; q < ordre.size(); ++q)
        for (size_t j = 0; j < f.tous.size(); ++j)
            if (j != ordre[q] && j != 0 && avant[j] < 0 && !coutures(f.tous[ordre[q]], fs[j].id).empty()) {
                avant[j] = static_cast<int>(ordre[q]);
                ordre.push_back(j);
            }
    CHECK(ordre.size() == f.tous.size());  // every file is reached
    size_t salles = 0;
    for (size_t k = 0; k < f.tous.size(); ++k) {
        const LevelData& haut = f.tous[k];
        const size_t enfants = static_cast<size_t>(std::count(avant.begin(), avant.end(), static_cast<int>(k)));
        CHECK(coutures(haut).size() == (k > 0) + enfants);  // up to the file before, down to the next ones: nothing else
        const outremonde::Layout lh = outremonde::Layout::of(haut);
        salles += lh.rooms.size();
        CHECK(static_cast<int>(lh.salles()) == f.monde->salles());  // the counts the player reads are the world's
        CHECK(lh.ailleurs.size() + lh.rooms.size() == static_cast<size_t>(f.monde->salles()));
    }
    for (size_t j = 1; j < f.tous.size(); ++j) {
        if (avant[j] < 0) continue;
        const size_t k = static_cast<size_t>(avant[j]);
        const LevelData &haut = f.tous[k], *bas = &f.tous[j];
        const outremonde::Layout lh = outremonde::Layout::of(haut);
        const auto ca = coutures(haut, fs[j].id), cb = coutures(*bas, fs[k].id);
        CHECK(ca.size() == 1);
        CHECK(cb.size() == 1);
        if (ca.size() != 1 || cb.size() != 1) continue;
        CHECK(ca[0]->propStr("vers") == cb[0]->id);
        CHECK(cb[0]->propStr("vers") == ca[0]->id);
        CHECK(ca[0]->propStr("link").empty());  // no pipe of its own file: the scene opens the other one
        CHECK(ca[0]->propStr("dir") != "down");
        // The file below starts standing on its pipe; its room has a balise (a halte: no ambush closes the way back).
        const LevelObject* start = nullptr;
        for (const LevelObject& o : bas->objects)
            if (o.type == "player_start") start = &o;
        CHECK(start != nullptr);
        if (start) {
            CHECK(std::abs(start->rect.center().x - cb[0]->rect.center().x) < 2.0f);
            CHECK(std::abs(start->rect.bottom() - cb[0]->rect.y) < 2.0f);
        }
        const outremonde::Layout lb = outremonde::Layout::of(*bas);
        const int room = lb.roomAt(cb[0]->rect.center());
        CHECK(room >= 0);
        CHECK(lh.roomAt(ca[0]->rect.center()) >= 0);
        CHECK(std::any_of(bas->objects.begin(), bas->objects.end(), [&](const LevelObject& o) { return o.type == "checkpoint" && lb.roomAt(o.rect.center()) == room; }));
    }
    CHECK(salles == static_cast<size_t>(f.monde->salles()));
}

TEST_CASE("outremonde couture: a balise names its file, read from any other file (the way back after a fall)") {
    const Files f(true);
    CHECK(f.ok());
    if (!f.ok() || f.tous.size() < 2) return;
    const std::vector<outremonde::Monde::Fichier>& fs = f.monde->fichiers;
    for (size_t j = 0; j < f.tous.size(); ++j) {
        const auto b = std::find_if(f.tous[j].objects.begin(), f.tous[j].objects.end(),
                                    [](const LevelObject& o) { return o.type == "checkpoint" && o.id.starts_with("balise_"); });
        CHECK(b != f.tous[j].objects.end());
        if (b == f.tous[j].objects.end()) continue;
        for (size_t k = 0; k < f.tous.size(); ++k) {
            const outremonde::Monde::Fichier* chez = f.monde->fichierDeBalise(b->id, f.tous[k]);
            CHECK(chez != nullptr);
            if (chez) CHECK(chez->id == fs[j].id);
        }
    }
    CHECK(f.monde->fichierDeBalise("balise_12", f.tous[0]) == nullptr);
    CHECK(f.monde->fichierDeBalise("balise_1_2x", f.tous[0]) == nullptr);
    CHECK(f.monde->fichierDeBalise("rt_balise_1_2", f.tous[0]) == nullptr);
}

TEST_CASE("outremonde couture: the powers, crystal hearts, shards, forms and dens of the first file count in the second") {
    const Files f;
    CHECK(f.ok());
    if (!f.ok()) return;
    outremonde::Save s;  // everything kept of the first file taken
    int coeurs = 0, fragments = 0;
    for (const LevelObject& o : f.a->objects) {
        if (o.type == "power_unlock" && std::find(s.powers.begin(), s.powers.end(), o.propStr("power")) == s.powers.end()) {
            s.taken.insert(o.id);
            s.powers.push_back(o.propStr("power"));
        }
        if (o.type == "heart_container") {
            s.taken.insert(o.id);
            coeurs += std::max(1, o.prop<int>("hearts", 1));
        }
        if (o.type == "shard" && o.id.starts_with("fragment_")) {
            s.taken.insert(o.id);
            ++fragments;
        }
        if (o.type == "enemy" && o.prop<bool>("boss", false)) s.taken.insert(o.id);
    }
    CHECK(!s.powers.empty());
    CHECK(coeurs > 0);
    CHECK(fragments > 0);
    LevelData a = *f.a, b = *f.b;
    const outremonde::Start sa = outremonde::apply(a, s), sb = outremonde::apply(b, s);
    CHECK(sb.trouves == s.powers);  // carried in the second file as in the first
    CHECK(sa.trouves == s.powers);
    CHECK(sb.hearts == coeurs);
    CHECK(sa.hearts == coeurs);
    CHECK(sb.shards == fragments);
    CHECK(sa.shards == fragments);
    for (const std::string& p : s.powers) CHECK(std::find(b.startPowers.begin(), b.startPowers.end(), p) != b.startPowers.end() || b.maxPowers > 0);
    // The forms the first file gives are offered in the second (a save owning one keeps it there).
    const uint16_t fa = outremonde::formesOffered(*f.a);
    CHECK(fa != 0);
    CHECK((outremonde::formesOffered(*f.b) & fa) == fa);
    // A den of the first file beaten: the travel opens and the hearts' cap rises in the second as in the first.
    const outremonde::Layout la = outremonde::Layout::of(*f.a), lb = outremonde::Layout::of(*f.b);
    outremonde::Partie pa, pb, neuve;
    pa.lireReseau(*f.a, la, s);
    pb.lireReseau(*f.b, lb, s);
    neuve.lireReseau(*f.b, lb, outremonde::Save{});
    CHECK(pa.voyageGagne());
    CHECK(pb.voyageGagne());
    CHECK(pb.plafondCoeurs() == pa.plafondCoeurs());
    CHECK(pb.plafondCoeurs() > outremonde::kCoeursMax);
    CHECK(!neuve.voyageGagne());
    CHECK(neuve.plafondCoeurs() == outremonde::kCoeursMax);
    CHECK(pb.regionOuverte("racines"));
}

TEST_CASE("outremonde couture: the save names the file she is in; the first file's save is the save of before, to the key") {
    outremonde::Save s;
    s.visited = {"r0_0"};
    CHECK(!s.toJson().contains("fichier"));
    s.fichier = "profondeurs";
    const Json j = s.toJson();
    CHECK(jstr(j, "fichier") == "profondeurs");
    CHECK(outremonde::Save::fromJson(j).fichier == "profondeurs");
    Json other = j;
    other["fichier"] = 3;
    CHECK(outremonde::Save::fromJson(other).fichier.empty());
    s.fichier.clear();
    CHECK(!s.toJson().contains("fichier"));  // back in the first file: the key goes
    // The rooms entered are counted over the world: those of the other files too, when no kind is asked.
    outremonde::Layout l;
    l.rooms.push_back({"a", "racines", "salle", Rect{0, 0, 10, 10}});
    l.ailleurs = {"b", "c"};
    outremonde::Save v;
    v.visited = {"a", "c", "z"};
    CHECK(v.visitedOf(l) == 2);
    CHECK(v.visitedOf(l, "salle") == 1);
    CHECK(l.salles() == 3);
}

TEST_CASE("outremonde couture: Down on a couture's pipe asks the scene for the other file once; untaken, she comes back out") {
    ContentDatabase content;
    content.reload();
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    LevelData l = LevelData::makeEmpty("test_couture", "Test", "sylvanox");
    l.intro.steps.clear();
    LevelObject p;
    p.id = "couture_a";
    p.type = "pipe";
    p.layer = "gameplay";
    p.rect = {200, 768, 32, 32};
    p.props = {{"fichier", "profondeurs"}, {"vers", "couture_b"}};
    l.objects.push_back(p);
    WorldServices sv{res, audio, content, nullptr, 1.0f, 1.0f};
    GameWorld w(sv, WorldMode::Arena);
    w.load(l);
    w.player().teleportTo({216, 760});
    run(w, 30);
    CHECK(w.player().grounded());
    CHECK(!w.takeCouture());
    run(w, 20, down());
    CHECK(w.player().inPipe());
    CHECK(!w.takeCouture());  // still going in
    run(w, 50, down());       // past its sinking
    const auto c = w.takeCouture();
    CHECK(c.has_value());
    if (c) {
        CHECK(c->fichier == "profondeurs");
        CHECK(c->vers == "couture_b");
    }
    CHECK(!w.takeCouture());  // asked once
    CHECK(w.player().inPipe());
    run(w, 150);  // no scene opened the other file: back out on its mouth
    CHECK(!w.player().inPipe());
    CHECK(std::abs(w.player().box.center().x - 216.0f) < 2.0f);
    CHECK(!w.takeCouture());
}

// 2.238, the player's rule (« le sol n'est pas un vrai trou noir »): in every room of the Mer de nuages the black hole goes
// from wall to wall, but for the well of a trapdoor (a cloud as wide as the hole, at the floor). A balise stands on a cloud
// over it: Nova lands there on her feet, and a fall into the black hole brings her back onto that cloud, a heart less.
TEST_CASE("outremonde couture: the Mer de nuages has no floor; its balises stand on clouds, a fall comes back onto them") {
    const Files f(true);
    CHECK(f.ok());
    if (!f.ok()) return;
    const LevelData* nuages = nullptr;
    for (size_t k = 0; k < f.tous.size(); ++k)
        if (f.monde->fichiers[k].id == "nuages") nuages = &f.tous[k];
    CHECK(nuages != nullptr);
    if (!nuages) return;
    const outremonde::Layout lay = outremonde::Layout::of(*nuages);
    int salles = 0;
    for (const outremonde::Room& r : lay.rooms) {
        if (r.region != "nuages") continue;
        ++salles;
        const float x0 = r.rect.x + 32.0f, x1 = r.rect.right(), sol = r.rect.bottom();
        // What covers the bottom of the room: the black hole's pieces, and the trapdoors of its wells.
        std::vector<std::pair<float, float>> pris;
        for (const LevelObject& o : nuages->objects) {
            const bool ici = o.rect.right() > x0 && o.rect.x < x1;
            if (ici && o.type == "black_hole" && std::abs(o.rect.bottom() - sol) < 1.0f) pris.push_back({o.rect.x, o.rect.right()});
            if (ici && o.type == "oneway" && std::abs(o.rect.y - sol) < 1.0f && o.rect.w == 96.0f) pris.push_back({o.rect.x, o.rect.right()});
        }
        std::sort(pris.begin(), pris.end());
        float bout = x0;
        for (const auto& [a, b] : pris)
            if (a <= bout + 0.5f) bout = std::max(bout, b);
        if (bout < x1 - 0.5f) std::printf("  %s : du sol nu à partir de x = %.0f\n", r.id.c_str(), bout);
        CHECK(bout >= x1 - 0.5f);
        // Nothing stands on the floor any more (but the trapdoors and the black hole).
        for (const LevelObject& o : nuages->objects) {
            if (o.type == "black_hole" || o.type == "camera_zone" || o.type == "emitter" || o.type == "light" || o.type == "decor" ||
                o.type == "combat_zone" || o.type == "dark_zone" || o.type == "updraft" || o.type == "current" || o.type == "oneway" ||
                o.rect.center().x < x0 || o.rect.center().x > x1 || o.rect.y < r.rect.y)  // 2.239: the storm and the winds are zones
                continue;
            const bool pose = std::abs(o.rect.bottom() - sol) < 1.0f && o.rect.x >= x0 && o.rect.right() <= x1;
            if (pose) std::printf("  %s : %s %s posé sur le sol\n", r.id.c_str(), o.type.c_str(), o.id.c_str());
            CHECK(!pose);
        }
    }
    CHECK(salles >= 40);
    ContentDatabase content;
    content.reload();
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    WorldServices sv{res, audio, content, nullptr, 0.0f, 1.0f};
    GameWorld w(sv, WorldMode::Play);
    CHECK(w.load(*nuages));
    w.setTraining(true);
    int balises = 0;
    for (const LevelObject& o : nuages->objects) {
        if (o.type != "checkpoint") continue;
        ++balises;
        const Vec2 pied{o.rect.center().x, o.rect.bottom()};
        const int room = lay.roomAt(o.rect.center());
        CHECK(room >= 0);
        if (room < 0) continue;
        CHECK(pied.y <= lay.rooms[static_cast<size_t>(room)].rect.bottom() - 48.0f);  // on a cloud over the black hole
        w.startAt(pied);
        run(w, 240);
        Player& p = w.player();
        const bool debout = p.alive() && p.grounded() && p.health == p.maxHealth() && std::abs(p.feet().y - pied.y) < 1.0f &&
                            std::abs(p.feet().x - pied.x) < 24.0f;
        if (!debout) std::printf("  %s : en vie %d, au sol %d, à (%.0f, %.0f) pour (%.0f, %.0f)\n", o.id.c_str(), p.alive(), p.grounded(), p.feet().x, p.feet().y, pied.x, pied.y);
        CHECK(debout);
        CHECK(w.respawnPoint().y == pied.y);  // the balise lit: a death brings her back here
        // Straight down into the black hole under her cloud.
        const Vec2 la = p.feet();
        const int coeurs = p.health;
        p.teleportTo({la.x, lay.rooms[static_cast<size_t>(room)].rect.bottom() - 2.0f});
        run(w, static_cast<int>(BlackHoleEntity::kSwallow / kDt) + 30);
        CHECK(p.alive());
        CHECK(p.health == coeurs - 1);
        run(w, 200);
        const bool revenue = p.grounded() && std::abs(p.feet().y - la.y) < 1.0f && std::abs(p.feet().x - la.x) < 2.0f;
        if (!revenue) std::printf("  %s : revenue à (%.0f, %.0f) pour (%.0f, %.0f)\n", o.id.c_str(), p.feet().x, p.feet().y, la.x, la.y);
        CHECK(revenue);
        p.health = p.maxHealth();
    }
    CHECK(balises >= 9);
}

// 2.238: with the floor gone, every balise and everything kept in the Mer de nuages is still reached from its pipe, with
// the powers Nova has there (the Dash and the Triple saut: the Nuages ask for them) — in the model of LevelAnalyzer, the
// clouds that move taken where they rest (the clouds that lift Nova to shards high above are the solver's: left out).
TEST_CASE("outremonde couture: in the Mer de nuages, the balises and what is kept are reached without a floor") {
    const Files f(true);
    CHECK(f.ok());
    if (!f.ok()) return;
    const LevelData* nuages = nullptr;
    for (size_t k = 0; k < f.tous.size(); ++k)
        if (f.monde->fichiers[k].id == "nuages") nuages = &f.tous[k];
    CHECK(nuages != nullptr);
    if (!nuages) return;
    ContentDatabase content;
    content.reload();
    LevelData l = *nuages;
    std::vector<std::string> monte;  // the ids of what a lifting cloud carries
    std::vector<LevelObject> tirs;   // 2.239: a cannon's shot straight up, climbed like a ladder (outremonde_preuve.py does the same)
    for (LevelObject& o : l.objects)
        if (o.type == "moving_platform") {
            const float dy = o.prop<float>("dy", 0.0f);
            if (dy < 0.0f) monte.push_back(o.id);
            o.type = "oneway";  // where it rests
        } else if (o.type == "beat_platform") {
            o.type = "oneway";  // 2.239: there half of the time: there
        } else if (o.type == "cannon" && o.propStr("dir", "up") == "up") {
            LevelObject e = o;
            const float range = o.prop<float>("range", 240.0f);
            e.type = "ladder";
            e.rect = {o.rect.center().x - 8.0f, o.rect.bottom() - range, 16.0f, range};
            tirs.push_back(e);
        }
    l.objects.insert(l.objects.end(), tirs.begin(), tirs.end());
    const LevelObject* start = nullptr;
    std::vector<Vec2> cibles;
    std::vector<const LevelObject*> quoi;
    for (const LevelObject& o : l.objects) {
        if (o.type == "player_start") start = &o;
        if (!outremonde::keptOnceTaken(o) && o.type != "checkpoint") continue;
        if (o.prop<bool>("hidden", false)) continue;  // the Berger's heart: his to give, once beaten
        // 2.243: behind a door only a form passes (metadata.outremonde.passages): Nova never reaches it, the form does
        // (cosmic_tests "secrets").
        bool forme = false;
        if (const Json ps = jfield(jfield(nuages->metadata, "outremonde"), "passages"); ps.is_array())
            for (const Json& p : ps)
                if (const Json r = jfield(p, "rect"); r.is_array() && r.size() == 4 &&
                    Rect{r[0].get<float>(), r[1].get<float>(), r[2].get<float>(), r[3].get<float>()}.contains(o.rect.center()))
                    forme = true;
        if (forme) continue;
        // Over a lifting cloud: the solver's (it rides it); in the air, high above.
        bool haut = false;
        for (const LevelObject& m : nuages->objects)
            if (m.type == "moving_platform" && m.prop<float>("dy", 0.0f) < 0.0f && o.rect.center().x >= m.rect.x - 8.0f &&
                o.rect.center().x <= m.rect.right() + 8.0f && o.rect.y < m.rect.y)
                haut = true;
        if (haut) continue;
        cibles.push_back(o.rect.center());
        quoi.push_back(&o);
    }
    CHECK(start != nullptr);
    if (!start) return;
    LevelAnalyzerOptions opt;
    opt.extraPowers = {"dash", "triple_jump"};
    const std::vector<float> d = routesFrom(l, content, {start->rect.center().x, start->rect.bottom()}, cibles, opt);
    int perdus = 0, balises = 0;
    for (size_t i = 0; i < d.size(); ++i) {
        balises += quoi[i]->type == "checkpoint";
        if (std::isfinite(d[i])) continue;
        if (++perdus <= 16) std::printf("  hors d'atteinte : %s (%s) à (%.0f, %.0f)\n", quoi[i]->id.c_str(), quoi[i]->type.c_str(), cibles[i].x, cibles[i].y);
    }
    std::printf("  Mer de nuages : %zu cibles, %d balises, %d hors d'atteinte\n", d.size(), balises, perdus);
    CHECK(balises >= 9);
    CHECK(perdus == 0);
}
