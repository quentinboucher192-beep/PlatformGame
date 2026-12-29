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
    size_t salles = 0;
    for (size_t k = 0; k < f.tous.size(); ++k) {
        const LevelData &haut = f.tous[k], *bas = k + 1 < f.tous.size() ? &f.tous[k + 1] : nullptr;
        CHECK(coutures(haut).size() == (k > 0) + (bas != nullptr));  // up to the file before, down to the next: nothing else
        const outremonde::Layout lh = outremonde::Layout::of(haut);
        salles += lh.rooms.size();
        CHECK(static_cast<int>(lh.salles()) == f.monde->salles());  // the counts the player reads are the world's
        CHECK(lh.ailleurs.size() + lh.rooms.size() == static_cast<size_t>(f.monde->salles()));
        if (!bas) continue;
        const auto ca = coutures(haut, fs[k + 1].id), cb = coutures(*bas, fs[k].id);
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
