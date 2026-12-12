// 2.143 (docs/PERFORMANCE.md « Écrans sans à-coup »): the menu screens open and scroll without a hitch.
//
// * Texts: TextRenderer::measureWrapped gives exactly the size drawWrapped draws (accents, long words, line breaks,
//   several widths, faces and sizes) without making a texture; the text textures are kept by time (seconds, whatever the
//   frame rate) and bounded in memory (the least recently drawn go first, never one of the frame that ends).
// * The catalogue's EXTRÊME flag (LevelEntry::extreme) is the level's own (`extreme && oneLife()`) on every level of the
//   game and on hand-made files.
// * The levels' previews (LevelThumbnails, CLASSEMENTS): read by a worker, one level drawn a frame at most, kept in the
//   cache folder and read back from it (nothing drawn), a bounded number kept in memory.
// * A level read ahead (LevelPreloader, the coop lobby) is what the content reads, reused while its file is unchanged and
//   read again once it changed.
// * The raid branches warmed off the main thread are the lists the main thread reads (never half-built).

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "engine/core/Scene.h"
#include "engine/core/Tasks.h"
#include "engine/rendering/Text.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/levels/LevelPreload.h"
#include "game/raid/RaidBranch.h"
#include "tests/TestFramework.h"
#include "ui/screens/Thumbnail.h"

using namespace cosmic;

namespace {

struct Blank : Scene {
    void render(float) override {}
};

struct Headless {
    Application app;
    Headless() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = 1280;
        cfg.height = 720;
        cfg.vsync = false;
        CHECK(app.init(cfg));
    }
    ~Headless() { app.shutdown(); }
};

std::string font(const char* f) { return Paths::toUtf8(Paths::assetsDir() / "fonts" / f); }

fs::path freshDir(const char* name) {
    const fs::path d = fs::temp_directory_path() / (std::string(name) + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    fs::remove_all(d, ec);
    return d;
}

}  // namespace

TEST_CASE("screen loading (2.143): measureWrapped is exactly the size drawWrapped draws, without a texture") {
    Headless h;
    TextRenderer t;
    CHECK(t.init(h.app.renderer(), font("Orbitron.ttf"), font("ChakraPetch-Regular.ttf"), font("ChakraPetch-SemiBold.ttf")));
    const std::vector<std::string> texts = {
        "Rien de nouveau pour l'instant.",
        "Évènement à côté : être là où ça se passe, déjà ôté, çà et là — « guillemets » et œuvre.",
        "Anticonstitutionnellementextraordinairementinterminablement un mot plus large que sa boîte",
        "Une ligne\nune autre\n\naprès une ligne vide\n",
        "   des espaces devant et derrière   ",
        "A",
        "Le Gouffre des Échos Infinis du Bord du Monde · version 12 · par Capitaine_Nebuleuse · classée au temps en Duo ou en Trio quand "
        "l'équipe finit le niveau. EXTRÊME : mêmes règles qu'en solo, aucune vie de plus ; classée à la progression.",
    };
    int compared = 0;
    for (const FontFace face : {FontFace::Body, FontFace::Bold, FontFace::Title})
        for (const float size : {11.0f, 18.0f, 24.5f, 40.0f})
            for (const float width : {1.0f, 37.0f, 120.0f, 333.3f, 1000.0f})
                for (const std::string& text : texts) {
                    const uint64_t made = t.texturesMade();
                    const Vec2 m = t.measureWrapped(text, face, size, width);
                    CHECK(t.texturesMade() == made);  // a measure makes no texture
                    TextStyle st;
                    st.face = face;
                    st.size = size;
                    const Vec2 d = t.drawWrapped(text, {0.0f, 0.0f}, width, st);
                    if (m.x != d.x || m.y != d.y)
                        std::printf("  « %s » face %d, %.1f px, largeur %.1f : mesuré %.0f x %.0f, dessiné %.0f x %.0f\n", text.c_str(),
                                    static_cast<int>(face), size, width, m.x, m.y, d.x, d.y);
                    CHECK(m.x == d.x && m.y == d.y);
                    // Measured again (its size kept, or its texture now made): the same.
                    const Vec2 again = t.measureWrapped(text, face, size, width);
                    CHECK(again.x == d.x && again.y == d.y);
                    ++compared;
                }
    CHECK(compared == 3 * 4 * 5 * static_cast<int>(texts.size()));
    // An empty text: nothing measured, nothing drawn.
    const Vec2 e = t.measureWrapped("", FontFace::Body, 18.0f, 200.0f);
    CHECK(e.x == 0.0f && e.y == 0.0f);
    // A long list measured each frame (NOTIFICATIONS): no texture, one size kept per card.
    const uint64_t before = t.texturesMade();
    const size_t sizes = t.cachedSizes();
    for (int frame = 0; frame < 3; ++frame)
        for (int card = 0; card < 200; ++card)
            t.measureWrapped("Notification n° " + std::to_string(card) + " : un créateur que vous suivez a publié un niveau.", FontFace::Body, 18.0f,
                             600.0f);
    CHECK(t.texturesMade() == before);
    CHECK(t.cachedSizes() == sizes + 200);
    t.shutdown();
}

TEST_CASE("screen loading (2.143): text textures kept by time whatever the frame rate, bounded in memory") {
    Headless h;
    TextRenderer t;
    CHECK(t.init(h.app.renderer(), font("Orbitron.ttf"), font("ChakraPetch-Regular.ttf"), font("ChakraPetch-SemiBold.ttf")));
    TextRenderer::CachePolicy p;
    p.keepSeconds = 10.0;
    p.maxBytes = size_t{64} << 20;
    t.setCachePolicy(p);
    TextStyle st;
    st.size = 24.0f;
    double now = 1000.0;
    t.endFrameAt(now);
    t.draw("Classements", {0, 0}, st);
    CHECK(t.cachedTextures() == 1u);
    // 250 images per second for 5 s without drawing it (1250 frames: 180 frames evicted it before 2.143): still there.
    for (int i = 0; i < 1250; ++i) t.endFrameAt(now += 0.004);
    CHECK(t.cachedTextures() == 1u);
    const uint64_t made = t.texturesMade();
    t.draw("Classements", {0, 0}, st);  // drawn again: the same texture
    CHECK(t.texturesMade() == made);
    // Not drawn for more than 10 s: released (its memory too).
    t.endFrameAt(now += 5.0);
    CHECK(t.cachedTextures() == 1u);
    t.endFrameAt(now += 5.5);
    t.endFrameAt(now += 1.0);
    CHECK(t.cachedTextures() == 0u);
    CHECK(t.cachedBytes() == 0u);
    // The sizes measured: the same rule.
    t.measureWrapped("Une carte de notification", FontFace::Body, 18.0f, 300.0f);
    CHECK(t.cachedSizes() == 1u);
    t.endFrameAt(now += 11.0);
    t.endFrameAt(now += 1.0);
    CHECK(t.cachedSizes() == 0u);

    // Bounded in memory: one text a frame, the bound about three textures; the least recently drawn go, never the one just
    // drawn, and the textures kept never weigh more than the bound once a frame ended.
    t.draw("Texte 0", {0, 0}, st);
    const size_t one = t.cachedBytes();
    CHECK(one > 0u);
    p.maxBytes = one * 3;
    p.keepSeconds = 1000.0;
    t.setCachePolicy(p);
    for (int i = 1; i < 12; ++i) {
        t.endFrameAt(now += 0.01);
        t.draw("Texte " + std::to_string(i), {0, 0}, st);
        t.endFrameAt(now += 0.01);
        CHECK(t.cachedBytes() <= p.maxBytes);
        CHECK(t.cachedTextures() >= 1u);
    }
    {
        const uint64_t m = t.texturesMade();
        t.draw("Texte 11", {0, 0}, st);  // the last one drawn: kept
        CHECK(t.texturesMade() == m);
        t.draw("Texte 1", {0, 0}, st);  // one of the first: released, made again
        CHECK(t.texturesMade() == m + 1);
    }
    // The sizes measured, bounded by their count.
    p.maxSizes = 8;
    t.setCachePolicy(p);
    for (int i = 0; i < 40; ++i) t.measureWrapped("Mesure " + std::to_string(i), FontFace::Body, 18.0f, 300.0f);
    t.endFrameAt(now += 0.01);
    CHECK(t.cachedSizes() <= 8u);
    t.shutdown();
}

TEST_CASE("screen loading (2.145): a text measured once a frame is kept; one drawn wholly transparent is not rasterised until it shows; the main menu's texts are kept longer") {
    Headless h;
    TextRenderer t;
    CHECK(t.init(h.app.renderer(), font("Orbitron.ttf"), font("ChakraPetch-Regular.ttf"), font("ChakraPetch-SemiBold.ttf")));
    // Measured again and again (fitFont, elide): one size kept, the same each time.
    const size_t sizes = t.cachedSizes();
    const Vec2 a = t.measure("Objectif : vaincre le Forgeron", FontFace::Body, 18.0f);
    for (int i = 0; i < 50; ++i) {
        const Vec2 b = t.measure("Objectif : vaincre le Forgeron", FontFace::Body, 18.0f);
        CHECK(b.x == a.x && b.y == a.y);
    }
    CHECK(a.x > 0.0f);
    CHECK(t.cachedSizes() == sizes + 1);
    // Drawn at opacity 0 (a plate before it appears): nothing made, the size of the texture it will have.
    Renderer& r = h.app.renderer();
    TextStyle st;
    st.size = 18.0f;
    const uint64_t made = t.texturesMade();
    r.setOpacity(0.0f);
    const Vec2 hidden = t.draw("Campagne", {0, 0}, st);
    CHECK(t.texturesMade() == made);
    r.setOpacity(1.0f);
    const Vec2 shown = t.draw("Campagne", {0, 0}, st);
    CHECK(t.texturesMade() == made + 1);
    CHECK(hidden.x == shown.x && hidden.y == shown.y);
    // Once made, drawn as any other (nothing made again).
    r.setOpacity(0.0f);
    t.draw("Campagne", {0, 0}, st);
    r.setOpacity(1.0f);
    CHECK(t.texturesMade() == made + 1);

    // The main menu's texts (drawn under a KeepScope) are kept longer than the others: back from a long game, ready.
    TextRenderer::CachePolicy p;
    p.keepSeconds = 10.0;
    t.setCachePolicy(p);
    double now = 5000.0;
    t.endFrameAt(now);
    {
        TextRenderer::KeepScope keep(t, 600.0);
        t.draw("Coopération", {0, 0}, st);
        t.measure("2 ou 3 joueurs", FontFace::Body, 18.0f);
    }
    t.draw("Classements", {0, 0}, st);  // after the scope: the policy's 10 s
    const uint64_t before = t.texturesMade(), measured = t.cachedSizes();
    t.endFrameAt(now += 120.0);
    t.endFrameAt(now += 1.0);
    t.draw("Coopération", {0, 0}, st);
    CHECK(t.texturesMade() == before);  // kept
    CHECK(t.cachedSizes() >= 1u);
    t.draw("Classements", {0, 0}, st);
    CHECK(t.texturesMade() == before + 1);  // released after 10 s, made again
    t.endFrameAt(now += 700.0);
    t.endFrameAt(now += 1.0);
    CHECK(t.cachedTextures() == 0u);  // 600 s after its last draw: released too
    CHECK(t.cachedSizes() < measured);
    t.shutdown();
}

TEST_CASE("screen loading (2.143): the catalogue's EXTRÊME flag is the level's own") {
    ContentDatabase content;
    content.reload();
    int extreme = 0, plain = 0;
    for (const LevelEntry* e : content.levels()) {
        auto d = content.loadLevel(e->id);
        if (!d) continue;
        const bool own = d->extreme && d->oneLife();
        if (e->extreme != own) std::printf("  %s : catalogue %d, niveau %d\n", e->id.c_str(), e->extreme ? 1 : 0, own ? 1 : 0);
        CHECK(e->extreme == own);
        (own ? extreme : plain)++;
    }
    CHECK(extreme > 0);
    CHECK(plain > 0);
    // Hand-made files: one life by `lives`, or by the challenge mode without a death allowed.
    auto flag = [](const char* text) { return LevelData::extremeOneLifeIn(Json::parse(text)); };
    CHECK(flag(R"({"extreme": true, "lives": 1})"));
    CHECK(flag(R"({"extreme": true, "timer": {"mode": "challenge", "challengeMaxDeaths": 0}})"));
    CHECK(!flag(R"({"extreme": true, "timer": {"mode": "challenge", "challengeMaxDeaths": 2}})"));
    CHECK(!flag(R"({"extreme": true, "lives": 2})"));
    CHECK(!flag(R"({"extreme": true})"));
    CHECK(!flag(R"({"extreme": false, "lives": 1})"));
    CHECK(!flag(R"({"lives": 1})"));
    CHECK(!flag(R"([1, 2])"));
}

TEST_CASE("screen loading (2.143): level previews read off the main thread, one drawn a frame, kept on disk") {
    Headless h;
    const fs::path dir = freshDir("cosmic_thumbs");
    {
        GameServices g(h.app);
        g.loadAll();
        h.app.pushScene(std::make_unique<Blank>());
        h.app.runFrames(1);
        std::vector<std::string> ids;
        for (const PlanetData* p : g.content.campaignPlanets())
            for (const LevelEntry* e : g.content.levelsForPlanet(p->id))
                if (ids.size() < 3) ids.push_back(e->id);
        CHECK(ids.size() == 3u);
        {
            LevelThumbnails th(g, dir, 8);
            // Asked for: nothing at once (read by a worker).
            CHECK(th.get(ids[0]) == nullptr);
            CHECK(th.get(ids[1]) == nullptr);
            CHECK(th.state(ids[0]) == LevelThumbnails::State::Working);
            th.settle();
            // Both read: in one frame, one drawn only.
            TexturePtr a = th.get(ids[0]);
            TexturePtr b = th.get(ids[1]);
            CHECK(th.drawnHere() == 1);
            CHECK((a != nullptr) != (b != nullptr));
            h.app.runFrames(1);
            a = th.get(ids[0]);
            b = th.get(ids[1]);
            CHECK(th.drawnHere() == 2);
            CHECK(a && b);
            CHECK(a->width() == 480 && a->height() == 270);
            CHECK(th.state(ids[0]) == LevelThumbnails::State::Ready);
            CHECK(th.readFromCache() == 0);
            // An unknown level: no preview, said at once.
            CHECK(th.get("pas_un_niveau") == nullptr);
            CHECK(th.state("pas_un_niveau") == LevelThumbnails::State::Missing);
            th.settle();  // the pictures written
        }
        // On disk, by the level's bytes and the game's version.
        for (int i = 0; i < 2; ++i) {
            const auto bytes = FileUtil::readBinary(g.content.level(ids[static_cast<size_t>(i)])->path);
            CHECK(bytes.has_value());
            const std::string name = LevelThumbnails::fileName(ids[static_cast<size_t>(i)], *bytes);
            CHECK(fs::is_regular_file(dir / name));
            std::vector<uint8_t> changed = *bytes;
            changed.push_back(' ');
            CHECK(LevelThumbnails::fileName(ids[static_cast<size_t>(i)], changed) != name);
        }
        {
            // Another screen: read back from the folder, nothing drawn; only `keep` pictures kept in memory.
            LevelThumbnails th(g, dir, 1);
            CHECK(th.get(ids[0]) == nullptr);
            th.settle();
            TexturePtr a = th.get(ids[0]);
            CHECK(a && a->width() == 480 && a->height() == 270);
            CHECK(th.readFromCache() == 1);
            CHECK(th.drawnHere() == 0);
            h.app.runFrames(1);
            th.get(ids[1]);
            th.settle();
            TexturePtr b = th.get(ids[1]);
            CHECK(b != nullptr);
            CHECK(th.readFromCache() == 2);
            CHECK(th.drawnHere() == 0);
            CHECK(th.texturesKept() == 1u);
            CHECK(th.state(ids[0]) == LevelThumbnails::State::Unknown);  // let go: read again when it comes back
        }
        {
            // Without a folder: drawn here, its picture written nowhere.
            LevelThumbnails th(g, {}, 4);
            th.get(ids[2]);
            th.settle();
            CHECK(th.get(ids[2]) != nullptr);
            CHECK(th.drawnHere() == 1);
            th.settle();
            const auto bytes = FileUtil::readBinary(g.content.level(ids[2])->path);
            CHECK(bytes && !fs::exists(dir / LevelThumbnails::fileName(ids[2], *bytes)));
        }
    }
    std::error_code ec;
    fs::remove_all(dir, ec);
}

TEST_CASE("screen loading (2.143): a level read ahead is the content's, reused while its file is unchanged") {
    ContentDatabase content;
    content.reload();
    const LevelEntry* first = nullptr;
    for (const PlanetData* p : content.campaignPlanets())
        for (const LevelEntry* e : content.levelsForPlanet(p->id))
            if (!first) first = e;
    CHECK(first != nullptr);
    auto base = content.loadLevel(first->id);
    CHECK(base.has_value());
    LevelData mine = *base;
    mine.id = "essai_lecture_a_l_avance";
    mine.name = "Lecture à l'avance";
    CHECK(content.saveUserLevel(mine));
    const std::string id = mine.id;

    LevelPreloader pre(content);
    pre.want(id);
    CHECK(pre.ready(id) == nullptr);  // read by a worker
    pre.settle();
    pre.want(id);
    std::shared_ptr<const PreloadedLevel> got = pre.ready(id);
    CHECK(got != nullptr);
    CHECK(pre.ready(first->id) == nullptr);  // only the level wanted
    bool reused = false;
    auto played = loadLevelPreloaded(content, id, got.get(), nullptr, &reused);
    CHECK(reused);
    CHECK(played.has_value());
    CHECK(played->toJson() == content.loadLevel(id)->toJson());  // the same level as read on the spot

    // Another level wanted: this one let go; a preload of another id is never taken for this one.
    pre.want(first->id);
    CHECK(pre.ready(id) == nullptr);
    pre.settle();
    reused = true;
    loadLevelPreloaded(content, first->id, got.get(), nullptr, &reused);
    CHECK(!reused);

    // Its file changed since it was read: read again (the change is there).
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    mine.name = "Lecture à l'avance, version modifiée";
    CHECK(content.saveUserLevel(mine));
    reused = true;
    played = loadLevelPreloaded(content, id, got.get(), nullptr, &reused);
    CHECK(!reused);
    CHECK(played && played->name == mine.name);
    // Read ahead again: the new content.
    pre.reset();
    pre.want(id);
    pre.settle();
    pre.want(id);
    got = pre.ready(id);
    CHECK(got && got->data.name == mine.name);
    // A level the content does not have: nothing read, nothing kept.
    pre.want("pas_un_niveau");
    CHECK(pre.ready("pas_un_niveau") == nullptr);
    CHECK(content.deleteUserLevel(id));
}

TEST_CASE("screen loading (2.143): the raid branches warmed off the main thread are the ones the main thread reads") {
    std::future<size_t> warm = raid::Branch::warmUp();
    // Read at the same time on this thread: the lists wait for a reading under way, never half-built.
    const auto& testable = raid::Branch::testable();
    const auto& all = raid::Branch::all();
    const auto n = task::take(warm, "Branches des raids");
    CHECK(n.has_value());
    CHECK(*n == testable.size());
    CHECK(!all.empty());
    CHECK(testable.size() == all.size() + raid::Branch::trials().size());
    for (const raid::Branch* b : testable) {
        CHECK(b != nullptr);
        CHECK(!b->zones.empty());
        CHECK(b->levels.size() == b->zones.size());
    }
}
