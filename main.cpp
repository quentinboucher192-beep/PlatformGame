// Cosmic Platformer - entry point.
//
// Command line (all optional):
//   --level <id>            start directly in a level
//   --spawn <x>,<y>         with --level: start at this position (pixels), skipping the intro
//   --pause                 with --level (or --raid-test, 2.113): open the pause menu once playing (screenshots)
//   --boss-attack <id>      with --level: the active boss uses this attack whenever it can (screenshots)
//   --ride <enemy id>       with --level: Nova starts riding this tameable creature (screenshots; never counts)
//   --editor [<id>]         start in the level editor (--editor-help: with its help open)
//   --outremonde-carte <id> with --outremonde-didacticiel: that card of Bip at once (captures)
//   --tutorial              start the tutorial of the first launch at once (--tutorial-welcome: its welcome)
//   --enemy-editor          start in the enemy editor (--enemy-parts: Boss › Parties open, 2.76.2)
//   --planets               start on the planet selection map
//   --level-select <planet> start on the levels of a planet (the last level played selected)
//   --hud-editor            open the HUD editor (place and size of the HUD elements)
//   --settings-tab <n>      open the settings on a tab (0 graphics ... 4 game)
//   --power-guide [--guide-page <n>]
//                           open the power guide of the help (animated demo of every power)
//   --windowed / --fullscreen
//   --headless              hidden window, fixed 60 Hz frames (automated checks)
//   --frames <n>            quit after n frames
//   --shot <frame>:<file>   save a screenshot at a given frame (repeatable)
//   --realtime              headless: frames paced at real time (checks against a server)
//   --perf-report <file>    2.145: at the end, the performance monitor's report (frames, phases, actions) written
//                           to that JSON file (headless measurements, docs/PERFORMANCE.md)
//   --click <frame>:<x>,<y> left click at a screen position at a given frame (repeatable;
//                           automated checks of the menus)
//   --rclick <frame>:<x>,<y> the same with the right button (context menus in screenshots, 2.184)
//   --hover <frame>:<x>,<y> the mouse moved there without a click (tooltips in screenshots)
//   --drag <frame>:<x1>,<y1>:<x2>,<y2>[:<frames>]
//                           press, move and release the left button (scroll bars, sliders)
//   --input <script>        scripted gameplay input, e.g. "0:right;90:right,jump;120:"
//   --user-dir <path>       use another folder for saves and user content
//   --lang <fr|en>          language of the texts (as the setting « Langue / Language »)
//   --import <file.cplanet> open the import screen with this package (also: file as argument)
//   --export <level> <file.cplanet> [--author <name>]
//                           export a level and all its dependencies without opening a window
//   --admin [dashboard|players[:<search>[:confirm]]|calendar[:<YYYY-MM>[:<challenge id>[:objectif]]]|log|
//            campaign[:<level id>]|creations[:new|:<kind>[:new|:<id>]]|<section id>]
//                           open ADMINISTRATION on a section (ui/screens/AdminNav.cpp: dashboard, players,
//                           clans, gifts, campaign, enemies, creations, assets, films, calendar « Défis », raids,
//                           log, backups, reports, tas; none: the section opened last, else the dashboard)
//                           with an admin account (calendar: that month, that period in the
//                           editor, its tab « Objectif et paliers »; campaign: that level's history;
//                           creations: a kind's list (suit, trail, frame, victory), a new one, one
//                           creation by its id; 2.61 creations:studio[:new:<kind>|:import[:<file>]|
//                           :<draft>]: the Studio, a new creation, the import of a PNG, a draft;
//                           reports[:<file>|:generate]: ADMINISTRATION › Rapports, that report selected, or a
//                           performance report generated once 2 s of frames are measured)
//   --raid-sim <players>[:<speed>[:<panel>]]
//                           2.77, headless only: « Simuler un raid complet » (local, nothing sent)
//   --raid-sim-menu         2.77, headless only: its settings (ADMINISTRATION › Raids › Tester Asterion)
//   --raid-contrib          2.78, with --raid-test: the contributions table opens at the first zone finished
//   --horloger-dome         raid 2, headless only: LE DÔME of « L'Horloger » in the administrators' local test (no account;
//                           nothing is sent); --horloger-state <part>=<mask>[,…] gives worlds a state first (missions
//                           done: the bits of their catalog), also to a --raid-test of a world (« horloger_serre »);
//                           « six » marks the six guardians fallen (the test state: the final route open, « horloger_montee »)
//   --rule-seed <n>         with --raid-test of « horloger_cadran »: the seed that deals the rules of its unstable rooms
//                           (0 or none: the generator's order; docs/HORLOGER.md §19)
//   --stats [<section>]     open the player's statistics (0 overview ... 5 data and saves)
//   --stats-day <YYYY-MM-DD>
//                           count the runs of this session on that day (automated checks of the
//                           statistics: real runs spread over several days)
//   --event-intro <kind>               an event's introduction (star_shower, festival, eclipse…) over the main menu
//   --year-review [<card>[:YYYY[-MM]]]  open « Ton année » or « Ton mois » on a card (0 the first; past the last: the summary)
//   --story <boss>[:<shot>|:titre|@<seconds>]
//                           tell the story of a giga boss over the main menu (from that shot,
//                           1 = the first, its line typed; « titre »: the title card revealed;
//                           @12.5: from that moment, as it plays then)
//   --asterion-film [<seconds>]
//                           play Asterion's film (2.68) over the main menu as its first viewing
//                           (nothing skips it), from that moment of it (screenshots)
//   --asterion-balancier [<seconds>] / --asterion-tour [<seconds>] / --asterion-ensemble [<seconds>]
//                           play « Le Balancier » / « Encore un tour » (2.82, the teasers of raid 2)
//                           or the Balancier as watched together after the fall, its end card with
//                           the clans' generic text (§43), over the main menu, from that moment of it
//                           (screenshots)
//   --boss-stats [<boss>[:<clip>][:fiche][:attaques][:attaque=<attack>|:tout][:frapper[=<clip>]]]
//                           open the boss statistics (that boss, that clip of its animation;
//                           « fiche »: its sheet; « attaques »: its list of attacks; that attack
//                           unfolded with its example, or every attack unfolded; 2.76.0
//                           « frapper »: its « Où frapper » tab, its parts on that pose)
//   --hit-view <zoom>[:<part>[:<frame>]]
//                           2.77.1: the next « Où frapper » diagram at that zoom (0,5 to 6), around that
//                           part with its tooltip shown, paused on that frame (1-based; screenshots)
//   --raid-sheets [<sheet>[:<tab>][:frapper=<n>[:pose=<attack>]][:attaque=<id>]]
//                           2.73: the raid sheets (asterion, skullmaw…) over the main menu, on
//                           that tab (0, 1, 2), that attack (or mechanism « m:<id> ») unfolded
//   --boss-training <boss> [--boss-training-go] [--boss-training-spawn <where>[:pick]]
//                           open the settings of a boss training (and enter its arena);
//                           <where>: usual | suggested | <x>,<y> (« Lieu d'apparition »),
//                           :pick (or « pick » alone) opens the map of the arena
//   --challenges [day|week|month|calendar[:<YYYY-MM>|:<id>]]
//                           open the challenges (Jour, Semaine, Mois, or the Calendrier on a
//                           month or on a challenge's card)
//   --challenge-start <id>[:practice]
//                           open the screen before a challenge run (cached in saves/challenges)
//   --challenge-play <id>[:practice]
//                           start a challenge run at once (with --input / --save-replay: checks)
//   --online [<level>]      start on the ONLINE RANKING screen
//   --online-focus <name>   with --online: select the globe marker of this player
//   --online-open <what>    with --online: open register | login | settings |
//                           profile:<name> | replay:<name> (automated screenshots)
//                           (with --level --pause: powerkeys | mountguide)
//   --online-server <url>   Cosmic Online server to use (else data/online/config.json)
//   --clans [<clan id>]     open ONLINE › CLANS (on that clan's page)
//   --raid-event <id>       with --clans (screenshots): the sheet of that raid event over it
//   --race <kind:level[:version]>
//                           the « course à la vérification » of an EXTRÊME level, over
//                           ONLINE RANKING (official) or ONLINE LEVELS (community)
//   --replay <file.cprz>    play a replay file (exact replays are re-simulated)
//   --compare <a.cprz>,<b.cprz>
//                           compare two replay files (A played, B as a ghost)
//   --compare-setup <level> open « Comparer deux replays » for a level
//   --replay-view <options> with --replay / --compare (screenshots): at=<s>,offset=<ms>,
//                           align=<row>,cam=<0..2>,pause, ref=pb|sob, unit=dist (2.91)
//   --watch-tas <level>[@<s>]
//                           2.126: « Regarder le TAS » of that level (ANY%), from that moment,
//                           over the main menu (screenshots of its loading screen)
//   --tas-root <dir>        with --watch-tas: the TAS read from that folder (as data/tas)
//   --analyze-levels <dir>  shortcut detector on the campaign levels (report + PPM maps)
//   --seal-levels <dir>     add gates against the shortcuts found (tools/levelgen/seals)
//   --plan-power-keys <dir> the keys of the powers of every campaign level, for
//                           tools/levelgen (tools/levelgen/power_keys)
//   --save-replay <file.cprz>
//                           with --level: save the replay of the run when the level is completed
//   --online-manifest <file.json>
//                           write the ranking manifest of the built-in levels (server seed)
//   --asset-catalog <file.json>
//                           write the catalogue of the installed assets (ADMINISTRATION › Assets) as JSON, without a
//                           window, for tools/assets/pack_assets.py (the management site's asset pack, docs/ASSET_PACK.md)
//   --keep-records <id,id…> before tools/levelgen changes these levels without a major change:
//                           their current fingerprints go to data/levels/kept_records.json
//                           (their records stay valid on the next version, 2.50)

#include <algorithm>
#include "CosmicVersion.h"
#include <cstdio>
#include <map>
#include <SDL3/SDL_main.h>
#include <SDL3_image/SDL_image.h>

#include <cstdlib>
#include <ctime>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "engine/rendering/HudArt.h"
#include "engine/core/SystemStats.h"
#include "engine/core/Application.h"
#include "engine/core/DiagState.h"
#include "engine/core/Diagnostics.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "game/levels/DifficultyRating.h"
#include "game/levels/LevelAnalyzer.h"
#include "game/online/Replay.h"
#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "engine/core/PerfReport.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/AssetCatalog.h"
#include "game/content/AssetCatalogJson.h"
#include "game/content/ContentDatabase.h"
#include "game/online/LevelFingerprint.h"
#include "game/powers/PowerKeys.h"
#include "packaging/PackageExporter.h"
#include "ui/online/OnlineToasts.h"
#include "game/online/LiveEvents.h"
#include "game/tutorial/Tutorial.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/HitPartsView.h"
#include "ui/screens/ReplayCompareNav.h"
#include "ui/screens/TasCatalog.h"
#include "ui/screens/TasUi.h"
#include "ui/screens/AssetUpdateScene.h"
#include "ui/screens/AsterionFilm.h"
#include "ui/screens/HorlogerDome.h"
#include "ui/screens/HorlogerFilm.h"
#include "ui/screens/OutremondeFilm.h"
#include "game/raid/Horloger.h"
#include "game/raid/RaidBranch.h"
#include "ui/screens/CosmeticFx.h"
#include "ui/screens/TutorialScenes.h"
#include "ui/screens/BossStoryScene.h"

using namespace cosmic;

namespace {
/// `--export <level> <file>`: same exporter as the content manager, without a window.
int exportFromCommandLine(const std::string& levelId, const std::string& file, const std::string& author) {
    ContentDatabase content;
    content.reload();
    ResourceManager res;
    res.init(nullptr, nullptr);
    std::string err;
    auto level = content.loadLevel(levelId, &err);
    if (!level) {
        Log::error("Export: niveau '{}' introuvable ({})", levelId, err);
        return 2;
    }
    PackageExporter exporter(content, res);
    ExportOptions opt;
    opt.author = author.empty() ? level->author : author;
    opt.destination = Paths::fromUtf8(file);
    ExportPlan plan = exporter.plan(*level, opt);
    for (const auto& w : plan.warnings) Log::warn("Export: {}", w);
    if (!plan.ok() || !exporter.write(*level, plan, opt, &err)) {
        for (const auto& m : plan.missing) Log::error("Export: dépendance manquante: {}", m);
        Log::error("Export impossible: {}", err.empty() ? "dépendances manquantes" : err);
        return 3;
    }
    Log::info("Export: {} -> {} ({} fichiers, {} octets)", levelId, file, plan.items.size(), plan.totalSize);
    return 0;
}

/// `--online-manifest <file>`: fingerprints and measures of the built-in levels, used by
/// server/scripts/seed-levels.mjs to register the level revisions on the server.
int manifestFromCommandLine(const std::string& file) {
    ContentDatabase content;
    content.reload();
    std::string err;
    Json manifest = buildOnlineManifest(content, &err);
    if (manifest.is_null()) {
        Log::error("Manifeste en ligne impossible : {}", err);
        return 2;
    }
    if (!FileUtil::saveJson(Paths::fromUtf8(file), manifest)) {
        Log::error("Écriture impossible : {}", file);
        return 3;
    }
    Log::info("Manifeste en ligne : {} niveaux -> {}", manifest["levels"].size(), file);
    return 0;
}
/// `--asset-catalog <file>`: the catalogue of the installed assets (game/content/AssetCatalogJson.h), read on this thread
/// (no window, no frame to keep), for tools/assets/pack_assets.py.
int assetCatalogFromCommandLine(const std::string& file) {
    ContentDatabase content;
    content.reload();
    const AssetCatalog cat = AssetCatalog::build(Paths::assetsDir(), Paths::dataDir(), content);
    if (cat.assets().empty()) {
        Log::error("Catalogue des assets vide : aucun fichier sous {}", Paths::toUtf8(Paths::assetsDir()));
        return 2;
    }
    std::ostringstream out;
    if (!writeAssetCatalogJson(cat, out, COSMIC_VERSION_STRING) || !FileUtil::writeTextAtomic(Paths::fromUtf8(file), out.str())) {
        Log::error("Écriture impossible : {}", file);
        return 3;
    }
    Log::info("Catalogue des assets : {} fichiers, {} dossiers -> {}", cat.assets().size(), cat.folders().size(), file);
    return 0;
}

/// `--keep-records <id,id…>`: the current fingerprints (gameplay and ranked) of these campaign
/// levels, added to data/levels/kept_records.json: their records stay valid on the version that
/// tools/levelgen writes next (to run BEFORE regenerating them; the server links the same
/// rankings with `node scripts/levels-migration.mjs manifest.json --keep <id,id…>`).
int keepRecordsFromCommandLine(const std::string& ids) {
    ContentDatabase content;
    content.reload();
    const fs::path file = Paths::dataDir() / "levels" / "kept_records.json";
    Json j = FileUtil::loadJson(file).value_or(Json::object());
    if (!j.is_object()) j = Json::object();
    j["format"] = "cosmic.kept_records";
    j["comment"] = "Earlier versions of campaign levels whose records count on the shipped version (CosmicPlatformer --keep-records; game/records/KeptRecords.h).";
    if (!j.contains("levels") || !j["levels"].is_object()) j["levels"] = Json::object();
    LevelFingerprints fingerprints;  // keeps the fingerprints it returns
    size_t start = 0;
    int added = 0;
    while (start <= ids.size()) {
        size_t comma = ids.find(',', start);
        std::string id = ids.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
        start = comma == std::string::npos ? ids.size() + 1 : comma + 1;
        if (id.empty()) continue;
        auto level = content.loadLevel(id);
        const LevelEntry* e = content.level(id);
        if (!level || !e || e->source != ContentSource::Builtin) {
            Log::error("Niveau de la campagne inconnu : {}", id);
            return 2;
        }
        const LevelFingerprint* fp = fingerprints.get(content, id);
        const std::string gameplay = fingerprintGameplay(content, *level), ranked = fp ? fp->hash : std::string();
        Json& list = j["levels"][id];
        if (!list.is_array()) list = Json::array();
        bool known = false;
        for (const Json& v : list) known = known || (v.value("gameplay", std::string()) == gameplay && v.value("ranked", std::string()) == ranked);
        if (known) continue;
        list.push_back({{"gameplay", gameplay}, {"ranked", ranked}, {"version", fp ? fp->version : 0}, {"until", COSMIC_VERSION_STRING}});
        ++added;
        Log::info("Records gardés : {} révision {} ({} / {})", id, fp ? fp->version : 0, gameplay.substr(0, 12), ranked.substr(0, 12));
    }
    if (!FileUtil::saveJson(file, j)) {
        Log::error("Écriture impossible : {}", Paths::toUtf8(file));
        return 3;
    }
    Log::info("{} version(s) ajoutée(s) à {}", added, Paths::toUtf8(file));
    return 0;
}

/// `--analyze-levels <folder>`: shortcut detector on the campaign levels (report + maps).
int analyzeFromCommandLine(const std::string& folder) {
    ContentDatabase content;
    content.reload();
    std::error_code ec;
    fs::create_directories(Paths::fromUtf8(folder), ec);
    int failures = 0;
    for (const LevelEntry* e : content.levels()) {
        if (e->source != ContentSource::Builtin) continue;
        auto level = content.loadLevel(e->id);
        if (!level) continue;
        LevelAnalysis a = analyzeLevel(*level, content);
        std::printf("%-14s route %6.0f px / prévue %6.0f px (%3.0f %%)  montée %3.0f px  air %4.0f px  %s\n", e->id.c_str(), a.shortestRoute,
                    a.intendedRoute, a.ratio * 100.0f, a.maxRise, a.airReach, a.ok() ? "OK" : "PROBLÈMES");
        for (const auto& p : a.problems) std::printf("    - %s\n", p.c_str());
        writeAnalysisImage(*level, content, a, Paths::toUtf8(Paths::fromUtf8(folder) / (e->id + ".ppm")));
        failures += a.ok() ? 0 : 1;
    }
    return failures == 0 ? 0 : 1;
}
/// `--power-needs`: for every campaign level, which powers are indispensable (the exit or
/// a checkpoint can no longer be reached without them), to plan the power slots.
int powerNeedsFromCommandLine() {
    ContentDatabase content;
    content.reload();
    for (const LevelEntry* e : content.levels()) {
        if (e->source != ContentSource::Builtin) continue;
        auto level = content.loadLevel(e->id);
        if (!level) continue;
        std::set<std::string> all(level->startPowers.begin(), level->startPowers.end());
        for (const auto& o : level->objects)
            if (o.type == "power_unlock") all.insert(o.propStr("power"));
        std::printf("%-14s", e->id.c_str());
        for (const auto& p : all) {
            LevelData l = *level;
            l.startPowers.clear();
            for (const auto& q : all)
                if (q != p) l.startPowers.push_back(q);
            l.objects.erase(std::remove_if(l.objects.begin(), l.objects.end(),
                                           [&](const LevelObject& o) { return o.type == "power_unlock" && o.propStr("power") == p; }),
                            l.objects.end());
            LevelAnalysis a = analyzeLevel(l, content);
            std::string first;
            for (const auto& prob : a.problems)
                if (first.empty() && prob.find("inaccessible") != std::string::npos) first = prob;
            bool needed = !a.reachable || !first.empty();
            std::printf("  %s%s", p.c_str(), needed ? "*" : "");
            if (needed && !first.empty()) std::printf("(%s)", first.substr(0, 60).c_str());
        }
        std::printf("\n");
    }
    return 0;
}

/// `--plan-stations <dir>`: power slots plan of every campaign level (PowerSection list as
/// JSON, read by tools/levelgen to place the power stations).
int planStationsFromCommandLine(const std::string& folder) {
    ContentDatabase content;
    content.reload();
    std::error_code ec;
    fs::create_directories(Paths::fromUtf8(folder), ec);
    for (const LevelEntry* e : content.levels()) {
        if (e->source != ContentSource::Builtin) continue;
        auto level = content.loadLevel(e->id);
        if (!level) continue;
        // The stations of the previous plan are not part of the level's route (as prepareCampaignRevision):
        // left in, their tablets would count as offered and the plan would drop them every other run.
        std::erase_if(level->objects, [](const LevelObject& o) {
            return (o.type == "power_unlock" && o.prop<bool>("station", false)) || (o.type == "sign" && o.id.rfind("station_sign_", 0) == 0);
        });
        std::vector<std::string> preferred = level->startPowers;
        if (level->metadata.contains("corePowers"))
            for (const auto& p : level->metadata["corePowers"]) preferred.insert(preferred.begin(), p.get<std::string>());
        auto sections = powerSections(*level, content, preferred);
        Json j = {{"level", e->id}, {"sections", Json::array()}};
        std::printf("%s\n", e->id.c_str());
        for (const auto& s : sections) {
            Json needs = Json::array();
            std::string txt;
            for (const auto& alt : s.needs) {
                needs.push_back(alt);
                txt += " " + alt.front() + (alt.size() > 1 ? "|" + alt[1] : "");
            }
            std::string mv;
            for (const auto& p : s.movement) mv += " +" + p;
            std::printf("   %-26s needs:%s%s%s\n", s.label.empty() ? "(départ)" : s.label.c_str(), txt.c_str(), mv.c_str(),
                        s.reachable ? "" : "  !! INATTEIGNABLE");
            j["sections"].push_back({{"label", s.label}, {"pos", {s.pos.x, s.pos.y}}, {"needs", needs}, {"movement", s.movement},
                                     {"reachable", s.reachable}});
        }
        Json st = Json::array();
        for (const auto& ps : planPowerStations(*level, content)) {
            Json tabs = Json::array();
            std::string txt;
            for (const auto& [p, c] : ps.tablets) {
                tabs.push_back({{"power", p}, {"center", {c.x, c.y}}});
                txt += " " + p;
            }
            st.push_back({{"section", ps.section}, {"mid", ps.midSection}, {"sign", {ps.sign.x, ps.sign.y}}, {"tablets", tabs},
                          {"upcoming", ps.upcoming}});
            std::printf("   STATION %s%s :%s\n", ps.section.empty() ? "(départ)" : ps.section.c_str(), ps.midSection ? " (milieu)" : "", txt.c_str());
        }
        j["stations"] = st;
        j["slots"] = level->powerSlots();
        FileUtil::saveJson(Paths::fromUtf8(folder) / (e->id + ".json"), j);
    }
    return 0;
}

/// `--plan-power-keys <dir>`: the keys of the powers of every campaign level (2.31), written by
/// tools/levelgen/levelkit.py into the level (`powerKeys`): each power's suggestion, conflicts
/// resolved as for a level without its own choice, so that a power has the same key in every
/// level whenever possible (the report says when it does not).
int planPowerKeysFromCommandLine(const std::string& folder) {
    ContentDatabase content;
    content.reload();
    std::error_code ec;
    fs::create_directories(Paths::fromUtf8(folder), ec);
    std::map<std::string, std::map<std::string, int>> used;  // power -> its keys ("key / pad") -> levels
    for (const LevelEntry* e : content.levels()) {
        if (e->source != ContentSource::Builtin) continue;
        auto level = content.loadLevel(e->id);
        if (!level) continue;
        Json keys = planLevelPowerKeys(*level, content);
        std::printf("%-14s", e->id.c_str());
        for (const auto& [power, k] : keys.items()) {
            std::string both = jstr(k, "key") + " / " + (k.contains("pad") ? k["pad"].dump() : std::string("-"));
            std::printf("  %s=%s", power.c_str(), both.c_str());
            ++used[power][both];
        }
        std::printf("\n");
        FileUtil::saveJson(Paths::fromUtf8(folder) / (e->id + ".json"), Json{{"level", e->id}, {"powerKeys", keys}});
    }
    int split = 0;
    for (const auto& [power, keys] : used)
        if (keys.size() > 1) {
            ++split;
            std::printf("!! %s n'a pas la même touche partout :", power.c_str());
            for (const auto& [k, n] : keys) std::printf("  %s (%d)", k.c_str(), n);
            std::printf("\n");
        }
    std::printf("%zu pouvoirs, %d sans touche commune\n", used.size(), split);
    return 0;
}

/// `--rate-levels [file]`: computes the difficulty of every campaign level (breakdown on the
/// console); with a file, writes them as data/levels/ratings.json does.
int rateFromCommandLine(const std::string& file) {
    ContentDatabase content;
    content.reload();
    Json out = {{"format", "cosmic.level_ratings"}, {"version", DifficultyRating::kRatingVersion}, {"levels", Json::object()}};
    std::printf("%-14s %5s %6s | %5s %5s %5s %5s %5s %5s %5s %5s | sauts(vide) pièges ennemis cp-max soin/100\n", "niveau", "note", "brut",
                "saut", "piège", "enn.", "boss", "cp", "soin", "temps", "long");
    for (const LevelEntry* e : content.levels()) {
        if (e->source != ContentSource::Builtin) continue;
        auto level = content.loadLevel(e->id);
        if (!level) continue;
        DifficultyRating r = rateDifficulty(*level, content);
        std::printf("%-14s %5.1f %6.2f | %5.2f %5.2f %5.2f %5.2f %5.2f %5.2f %5.2f %5.2f | %3d(%2d) %4d %4d %6.0f %5.1f\n", e->id.c_str(), r.score,
                    r.raw, r.jumps, r.hazards, r.enemies, r.boss, r.checkpoints, r.healing, r.timer, r.length, r.preciseJumps, r.deadlyJumps,
                    r.hazardCount, r.enemyCount, r.longestCheckpointGap, r.healPer100);
        out["levels"][e->id] = r.toJson();
    }
    if (!file.empty() && file != "1") {
        std::string text = out.dump(2) + "\n";
        if (!FileUtil::writeTextAtomic(Paths::fromUtf8(file), text)) return 1;
    }
    return 0;
}
/// `--seal-levels <folder>`: for each campaign level whose checkpoints can be bypassed, adds
/// suggested gates to <folder>/<level>.json (read by tools/levelgen/levelkit.py).
int sealFromCommandLine(const std::string& folder) {
    ContentDatabase content;
    content.reload();
    std::error_code ec;
    fs::create_directories(Paths::fromUtf8(folder), ec);
    int added = 0;
    for (const LevelEntry* e : content.levels()) {
        if (e->source != ContentSource::Builtin) continue;
        auto level = content.loadLevel(e->id);
        if (!level) continue;
        LevelAnalysis a = analyzeLevel(*level, content);
        auto gates = suggestGates(*level, a);
        if (gates.empty()) continue;
        // Material of the level's terrain (most common one).
        std::map<std::string, int> count;
        for (const auto& o : level->objects)
            if (o.type == "solid") ++count[o.propStr("material", "ruin_stone")];
        std::string material = "ruin_stone";
        int best = 0;
        for (const auto& [m, n] : count)
            if (n > best) {
                best = n;
                material = m;
            }
        fs::path file = Paths::fromUtf8(folder) / (e->id + ".json");
        Json list = Json::array();
        if (auto j = FileUtil::loadJson(file); j && j->is_array()) list = *j;
        for (const auto& g : gates) {
            bool known = false;
            for (const auto& e : list)
                if (e.contains("rect") && e["rect"][0].get<float>() == g.x && e["rect"][3].get<float>() == g.h) known = true;
            if (known) continue;
            list.push_back({{"rect", {g.x, g.y, g.w, g.h}}, {"material", material}});
            std::printf("%-14s porte x=%.0f  hauteur %.0f px\n", e->id.c_str(), g.x, g.h);
            ++added;
        }
        FileUtil::saveJson(file, list);
    }
    std::printf("%d porte(s) ajoutée(s)\n", added);
    return 0;
}
}  // namespace

int main(int argc, char** argv) {
    // 2.143.1 (docs/PERFORMANCE.md « Mémoire et chargements »): a block of 1 Mo or more returned to the system when freed.
    sysinfo::tuneHeap();
    std::vector<std::string> args(argv + 1, argv + argc);
    auto has = [&](const char* f) {
        for (const auto& a : args)
            if (a == f) return true;
        return false;
    };
    auto value = [&](const char* f) -> std::string {
        for (size_t i = 0; i + 1 < args.size(); ++i)
            if (args[i] == f && args[i + 1].rfind("--", 0) != 0) return args[i + 1];
        return {};
    };
    // 2.70, captures for the documentation (--raid-test, --coop-test): the script of each seat
    // (--input for seat 1, --input2 … --input8) and where each appears (--spawns "x,y;x,y;;x,y",
    // an empty place keeping the level's).
    auto captureScripts = [&](int seats) {
        std::vector<std::string> s(static_cast<size_t>(seats));
        s[0] = value("--input");
        for (int k = 2; k <= seats; ++k) s[static_cast<size_t>(k - 1)] = value(("--input" + std::to_string(k)).c_str());
        return s;
    };
    auto captureSpawns = [&] {
        std::vector<std::optional<Vec2>> out;
        const std::string sp = value("--spawns");
        for (size_t a = 0, b; a < sp.size(); a = b + 1) {
            b = sp.find(';', a);
            if (b == std::string::npos) b = sp.size();
            const std::string one = sp.substr(a, b - a);
            const size_t c = one.find(',');
            if (c == std::string::npos) out.emplace_back(std::nullopt);
            else out.emplace_back(Vec2{static_cast<float>(std::atof(one.substr(0, c).c_str())), static_cast<float>(std::atof(one.substr(c + 1).c_str()))});
        }
        return out;
    };

    Paths::init(value("--user-dir"));
    Log::init(Paths::toUtf8(Paths::logFile()));
    Log::info("Cosmic Platformer {} — data: {} — user: {}", COSMIC_VERSION_STRING, Paths::toUtf8(Paths::installDir()),
              Paths::toUtf8(Paths::userDir()));

    for (size_t i = 0; i < args.size(); ++i) {
        if (args[i] != "--export") continue;
        if (i + 2 >= args.size()) {
            Log::error("Usage: --export <niveau> <fichier.cplanet> [--author <nom>]");
            return 2;
        }
        int rc = exportFromCommandLine(args[i + 1], args[i + 2], value("--author"));
        Log::shutdown();
        return rc;
    }

    if (std::string dir = value("--analyze-levels"); !dir.empty()) {
        int rc = analyzeFromCommandLine(dir);
        Log::shutdown();
        return rc;
    }

    if (std::string dir = value("--plan-stations"); !dir.empty()) {
        int rc = planStationsFromCommandLine(dir);
        Log::shutdown();
        return rc;
    }

    if (std::string dir = value("--plan-power-keys"); !dir.empty()) {
        int rc = planPowerKeysFromCommandLine(dir);
        Log::shutdown();
        return rc;
    }

    if (has("--power-needs")) {
        int rc = powerNeedsFromCommandLine();
        Log::shutdown();
        return rc;
    }

    if (has("--rate-levels")) {
        int rc = rateFromCommandLine(value("--rate-levels"));
        Log::shutdown();
        return rc;
    }

    if (std::string dir = value("--seal-levels"); !dir.empty()) {
        int rc = sealFromCommandLine(dir);
        Log::shutdown();
        return rc;
    }

    if (std::string k = value("--keep-records"); !k.empty()) {
        int rc = keepRecordsFromCommandLine(k);
        Log::shutdown();
        return rc;
    }

    if (std::string m = value("--online-manifest"); !m.empty()) {
        int rc = manifestFromCommandLine(m);
        Log::shutdown();
        return rc;
    }

    if (has("--asset-catalog")) {
        const std::string f = value("--asset-catalog");
        int rc = 2;
        if (f.empty()) {
            Log::error("Usage : --asset-catalog <fichier.json>");
        } else {
            rc = assetCatalogFromCommandLine(f);
        }
        Log::shutdown();
        return rc;
    }

    // docs/PERFORMANCE.md: the performance monitor on this thread, the crash reports of the sessions
    // that ended badly, this session's marker and crash handlers, the watchdog (a real window only:
    // the automated checks may hold a frame on purpose).
    diag::Options diagOptions;
    diagOptions.watchdog = !has("--headless");
    const std::vector<fs::path> crashReports = diag::start(diagOptions);

    Settings initial = SettingsStore::load();
    // 2.146.1: « Surveillance des performances » (off by default): the watchdog and the « lenteur » report with it only;
    // the crash reports above stay on whatever it says.
    diag::setMonitoring(initial.graphics.perfMonitoring);
    applyInstallerLanguage(initial, Paths::installDir() / "language.ini");  // saved by loadAll
    i18n::setLanguage(settingsLanguage(initial));
    const std::optional<Language> langArg = i18n::parse(value("--lang"));
    if (langArg) i18n::setLanguage(*langArg);
    // 2.76.2: --i18n-audit <file>: every text shown that is left in the other language, one JSON
    // line each (docs/I18N.md). Off without it: nothing is checked.
    if (std::string f = value("--i18n-audit"); !f.empty()) i18n::startAudit(f);
    AppConfig cfg;
    cfg.headless = has("--headless");
    // Screenshots without a screen: 1600×900 unless --width / --height say otherwise.
    auto sizeArg = [&](const char* name, int def) {
        std::string v = value(name);
        int n = v.empty() ? def : std::atoi(v.c_str());
        return std::clamp(n, 640, 3840);
    };
    cfg.width = cfg.headless ? sizeArg("--width", 1600) : initial.graphics.windowWidth;
    cfg.height = cfg.headless ? sizeArg("--height", 900) : initial.graphics.windowHeight;
    cfg.fullscreen = !has("--windowed") && (initial.graphics.fullscreen || has("--fullscreen"));
    cfg.vsync = initial.graphics.fpsLimit == kFpsVSync;
    cfg.fpsLimit = initial.graphics.fpsLimit;  // « Images par seconde » (docs/PERFORMANCE.md)

    Application app;
    if (!app.init(cfg)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Cosmic Platformer",
                                 i18n::tr("Impossible d'initialiser le jeu. Consultez cosmic.log dans le dossier utilisateur.").c_str(),
                                 nullptr);
        diag::finish(false);  // said by the message and the log: not a crash
        return 1;
    }
    {
        // What the reports say of this computer (nothing personal).
        reports::SystemInfo sys;
        if (const char* name = SDL_GetRendererName(app.renderer().sdl())) sys.renderer = name;
        sys.display = std::to_string(app.renderer().width()) + " × " + std::to_string(app.renderer().height());
        sys.cores = SDL_GetNumLogicalCPUCores();
        sys.ramMb = SDL_GetSystemRAM();
        sys.fpsLimit = cfg.fpsLimit;
        diag::describeSystem(sys);
        // 2.132: the rules of the simulation this build plays by (a report tells which runs it can replay).
        diag::setContext("sim_version", static_cast<int64_t>(kSimulationVersion));
        diag::setContext("ranking_generation", static_cast<int64_t>(kRankingGeneration));
    }
    // 2.143.1 (docs/PERFORMANCE.md « Écritures sans à-coup »): the saves written by a thread of their own in the game (the
    // automated checks write them at once).
    FileUtil::setWriteBehind(!cfg.headless);
    GameServices game(app);
    game.loadAll();
    // 2.74 (phase 6): the generated sheets some cosmetics draw (« Supernova d'Asterion », « Cœur d'Asterion »); lot D of
    // the textures: their soft shapes (the white frames of a « _soft » sheet, the avatar frames' pieces of HudArt) with linear
    // filtering.
    setCosmeticTextures([&app](const std::string& path) {
        return app.resources().texture(path, path.find("_soft") == std::string::npos && path != HudArt::texturePath());
    });
    setTutorialResources(&app.resources());  // Bip and the « z » of the sleeping creatures (lot D of the textures)
    HudArt::setShared(app.resources().texture(HudArt::texturePath(), false));  // for the drawings that have the renderer alone
    if (!cfg.headless) {
        // The window as it really is (--fullscreen / --windowed, or the saved setting): the
        // settings follow it, and a toggle by F11 / Alt+Entrée is saved too.
        if (app.fullscreen() != cfg.fullscreen) app.setFullscreen(cfg.fullscreen);
        game.settings.graphics.fullscreen = cfg.fullscreen;
        app.onFullscreenToggled = [&game](bool on) {
            game.settings.graphics.fullscreen = on;
            game.saveSettings();
        };
    }
    if (langArg) {
        game.settings.language = i18n::code(*langArg);
        game.applySettings();
    }
    // 2.54, automated checks: the day the statistics count this session's runs on.
    if (std::string sd = value("--stats-day"); sd.size() == 10) {
        int y = std::atoi(sd.substr(0, 4).c_str()), mo = std::atoi(sd.substr(5, 2).c_str()), d = std::atoi(sd.substr(8, 2).c_str());
        if (y > 1970 && mo >= 1 && mo <= 12 && d >= 1 && d <= 31) game.playStats.dayOverride = daysFromCivil(y, mo, d);
    }
    game.inputScript = value("--input");
    game.saveReplayPath = value("--save-replay");
    game.onlineFocus = value("--online-focus");
    game.onlineOpen = value("--online-open");
    game.online.init(game.settings.online, value("--online-server"));
    // 2.47: local and online. What is played logged out (local mode) is summed up at the next
    // login, and copies of the progression go to the account.
    game.online.onSessionStarted = [&game] { game.noteSessionStarted(); };
    game.online.onLoggedOut = [&game] { game.noteLoggedOut(); };
    game.noteStartedLocal();
    // 2.45: the campaign revisions published online (kept ones at once, offline too; the
    // manifest read when Cosmic Online is on and the window is real).
    game.startCampaignRevisions(!has("--headless") || has("--realtime"));
    // The suits created on Cosmic Online by an administrator (their colours: the list kept on
    // this computer at once, read again from the server like the campaign revisions).
    game.startServerSuits(!has("--headless") || has("--realtime"));
    // 2.149 (docs/ASSET_OVERRIDES.md): the textures replaced from the management site. What this computer holds is checked
    // on a worker and drawn at once (offline too, without an account); the server's list read when Cosmic Online is on and
    // the window is real. An update waits for a « moment sûr » (below) and its modal.
    {
        AssetOverrideSync::Hooks hooks;
        hooks.online = &game.online;
        hooks.resources = &app.resources();
        hooks.reloaded = [&game, &app](const std::vector<std::string>& paths) {
            for (const std::string& p : paths) {
                // What keeps pixels of its own reads them again: the suits made online (from Nova's sheet), the window's icon.
                if (p == "sprites/player/nova.png") game.suitTextures.reset();
                if (p == "ui/app_icon.png" && app.window())
                    if (auto file = app.resources().resolveDisplay(p))
                        if (SDL_Surface* icon = IMG_Load(Paths::toUtf8(*file).c_str())) {
                            SDL_SetWindowIcon(app.window(), icon);
                            SDL_DestroySurface(icon);
                        }
            }
        };
        game.assetOverrides.start(Paths::userDir() / "asset_overrides", Paths::assetsDir(), std::move(hooks),
                                  !has("--headless") || has("--realtime"));
    }
    // Daily challenges: the cached ones at once (offline), the current one asked for when
    // Cosmic Online is on (public, nothing personal sent).
    game.challenges.init(game.online, Paths::savesDir() / "challenges");
    game.challengeRewardsChanged(false);  // 2.34: the rewards of the challenges kept on this computer are worn too
    game.updates.init(game.online, game.news, COSMIC_VERSION_STRING);
    if (!has("--headless") || has("--realtime")) game.challenges.refresh();
    OnlineToasts toasts;
    game.checkForUpdate();
    if (!crashReports.empty() && !cfg.headless)
        game.online.notify(OnlineService::Notification::Kind::Warning, "Fermeture inattendue",
                           "Le jeu s'est fermé de façon inattendue la dernière fois. Un rapport a été enregistré sur cet ordinateur "
                           "(rien n'est envoyé).");
    // Scripted mouse clicks (automated checks): moved, pressed, released two frames later.
    struct Click {
        int frame;
        float x, y;
        bool right = false;
    };
    std::vector<Click> clicks, hovers;
    for (size_t i = 0; i + 1 < args.size(); ++i) {
        if (args[i] != "--click" && args[i] != "--rclick" && args[i] != "--hover") continue;
        const std::string& s = args[i + 1];
        size_t c = s.find(':'), k = s.find(',');
        if (c != std::string::npos && k != std::string::npos && k > c)
            (args[i] == "--hover" ? hovers : clicks)
                .push_back({std::atoi(s.substr(0, c).c_str()), std::strtof(s.substr(c + 1, k - c - 1).c_str(), nullptr),
                            std::strtof(s.substr(k + 1).c_str(), nullptr), args[i] == "--rclick"});
    }
    // --drag <frame>:<x1>,<y1>:<x2>,<y2>[:<frames>] (screenshots): the left button pressed at
    // (x1, y1) on that frame, the pointer moved to (x2, y2) over <frames> frames (default 30),
    // then released.
    struct Drag {
        int frame = 0, frames = 30;
        float x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    };
    std::vector<Drag> drags;
    for (size_t i = 0; i + 1 < args.size(); ++i) {
        if (args[i] != "--drag") continue;
        Drag d;
        if (std::sscanf(args[i + 1].c_str(), "%d:%f,%f:%f,%f:%d", &d.frame, &d.x1, &d.y1, &d.x2, &d.y2, &d.frames) >= 5) drags.push_back(d);
    }
    // Presence for friends: a real window, or a headless run against a server (--realtime).
    const bool sendPresence = !has("--headless") || has("--realtime");
    // Live spectating (2.36): the same (a headless check streams only against a server).
    game.spectate.setAllowed(sendPresence);
    // 2.143 (docs/PERFORMANCE.md « Écrans sans à-coup »): the raid branches read on a worker a few seconds after the start
    // (ADMINISTRATION, a raid test's invitation: ready, never read in one frame); kept until the game closes (waited for).
    std::future<size_t> raidBranches;
    float warmUpIn = cfg.headless ? -1.0f : 4.0f;
    app.onUpdate = [&game, &toasts, &app, clicks, hovers, drags, sendPresence, &raidBranches, &warmUpIn](float dt) {
        if (warmUpIn > 0.0f && (warmUpIn -= dt) <= 0.0f) raidBranches = raid::Branch::warmUp();
        int f = static_cast<int>(app.frameIndex());
        for (const auto& d : drags) {
            int n = std::max(1, d.frames);
            if (f < d.frame || f > d.frame + n + 1) continue;
            float t = std::clamp(static_cast<float>(f - d.frame) / static_cast<float>(n), 0.0f, 1.0f);
            SDL_Event e{};
            e.type = SDL_EVENT_MOUSE_MOTION;
            e.motion.x = d.x1 + (d.x2 - d.x1) * t;
            e.motion.y = d.y1 + (d.y2 - d.y1) * t;
            e.motion.state = SDL_BUTTON_LMASK;
            SDL_PushEvent(&e);
            if (f == d.frame || f == d.frame + n + 1) {
                SDL_Event b{};
                b.type = f == d.frame ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
                b.button.down = f == d.frame;
                b.button.button = SDL_BUTTON_LEFT;
                b.button.x = e.motion.x;
                b.button.y = e.motion.y;
                SDL_PushEvent(&b);
            }
        }
        for (const auto& h : hovers) {
            if (f != h.frame) continue;
            SDL_Event e{};
            e.type = SDL_EVENT_MOUSE_MOTION;
            e.motion.x = h.x;
            e.motion.y = h.y;
            SDL_PushEvent(&e);
        }
        for (const auto& c : clicks) {
            if (f != c.frame && f != c.frame + 2) continue;
            SDL_Event e{};
            if (f == c.frame) {
                e.type = SDL_EVENT_MOUSE_MOTION;
                e.motion.x = c.x;
                e.motion.y = c.y;
                SDL_PushEvent(&e);
                e = SDL_Event{};
                e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
                e.button.down = true;
            } else {
                e.type = SDL_EVENT_MOUSE_BUTTON_UP;
            }
            e.button.button = c.right ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
            e.button.x = c.x;
            e.button.y = c.y;
            SDL_PushEvent(&e);
        }
        game.ratings.poll();
        game.news.poll(game.content, game.records, COSMIC_VERSION_STRING);
        game.online.update(dt);
        // 2.144: the coop game kept for its rejoin window is freed once the window is over (its relay went on without it).
        if (game.keptGame && SDL_GetTicks() >= game.keptGameUntil) game.keptGame.reset();
        // 2.132: the state of Cosmic Online for the reports, once a second (DiagState.h; no account name, no address).
        if (static uint64_t onlineAt = 0; SDL_GetTicksNS() - onlineAt >= 1'000'000'000ull) {
            onlineAt = SDL_GetTicksNS();
            static constexpr const char* kStates[] = {"disabled", "not_configured", "unsupported", "idle", "connecting", "online", "offline"};
            const int s = static_cast<int>(game.online.state());
            diag::setContext("online", std::string(s >= 0 && s < 7 ? kStates[s] : "?") + (game.online.loggedIn() ? " signed_in" : ""));
        }
        game.updateProgressCopy(dt);  // 2.47: copies of the progression
        game.replayDownloads.update();
        game.challenges.update(dt);
        game.updateCampaignRevisions(dt);
        // 2.149 / 2.150: the update modal (« Nouvelles textures », « Nouvelles entités natives », ui/screens/AssetUpdateScene)
        // only at a « moment sûr »: every scene of the stack a menu of assetovr::safeScreens (never a level, even paused, nor
        // its results, a raid, a coop game or its rejoin window, a replay, a film, the TAS, an editor), nothing being typed.
        game.assetOverrides.update();
        openAssetUpdateIfDue(game);
        openEventIntroIfDue(game);  // 2.170: a new event of Cosmic Online, at a menu or at the end of a run
        game.updateServerSuits(dt);
        game.updates.update();
        // The installer of a newer version started (Windows answered its permission window): the game closes for it.
        if (game.updates.takeLaunched()) app.quit();
        if (sendPresence) game.updateReleaseCheck(dt);  // a new version announced live
        if (sendPresence) game.updatePresence(dt);
        game.spectate.update(dt);
        asterionfilm::updateParty(game, dt);  // 2.81, §43: « Le Balancier » with the clans of the fall, at its time
        toasts.update(game, dt);
    };
    app.onOverlay = [&game, &toasts] { toasts.render(game); };
    // A scene under another one (a profile over a leaderboard...) never reacts to input.
    app.onSceneRender = [&game](bool covered) { game.ui.sceneInput = !covered; };

    if (std::string f = value("--frames"); !f.empty()) app.maxFrames = std::atoi(f.c_str());
    // 2.77.1 (captures): --hit-view <zoom>[:<part>[:<frame>]]: the next « Où frapper » diagram drawn at that zoom
    // (around that part, its tooltip shown), paused on that frame (1-based).
    if (std::string hv = value("--hit-view"); !hv.empty()) {
        const size_t c1 = hv.find(':');
        const size_t c2 = c1 == std::string::npos ? std::string::npos : hv.find(':', c1 + 1);
        const std::string part = c1 == std::string::npos ? std::string() : hv.substr(c1 + 1, c2 == std::string::npos ? std::string::npos : c2 - c1 - 1);
        HitStage::requestCapture(static_cast<float>(std::atof(hv.substr(0, c1).c_str())), part,
                                 c2 == std::string::npos ? 0 : std::atoi(hv.substr(c2 + 1).c_str()));
    }
    app.headlessRealtime = has("--realtime");  // headless at 60 frames per second (server checks)
    for (size_t i = 0; i + 1 < args.size(); ++i) {
        if (args[i] != "--shot") continue;
        const std::string& s = args[i + 1];
        size_t c = s.find(':');
        if (c != std::string::npos) app.scheduledScreenshots.push_back({std::atoi(s.substr(0, c).c_str()), s.substr(c + 1)});
    }

    // A .cplanet given on the command line (file association) opens the import screen.
    std::string importFile = value("--import");
    for (const auto& a : args)
        if (a.size() > 8 && a.substr(a.size() - 8) == ".cplanet") importFile = a;

    // A project invitation link (cosmic://rejoindre/<clé>, registered by the installer) opens
    // PROJETS with the key ready: joining stays the player's choice.
    std::string joinLink;
    for (const auto& a : args)
        if (a.size() > 9 && (a.rfind("cosmic://", 0) == 0 || a.rfind("COSMIC://", 0) == 0)) joinLink = a.substr(0, 200);

    // Raid 2 (captures): --horloger-state <part>=<mask>[,…]: the worlds' states of the local test (missions done).
    if (std::string hs = value("--horloger-state"); !hs.empty() && cfg.headless)
        for (size_t a = 0, b; a < hs.size(); a = b + 1) {
            b = hs.find(',', a);
            if (b == std::string::npos) b = hs.size();
            const std::string item = hs.substr(a, b - a);
            const size_t eq = item.find('=');
            if (eq != std::string::npos) raid::localMasks()[item.substr(0, eq)] = static_cast<uint32_t>(std::strtoul(item.c_str() + eq + 1, nullptr, 0));
            else if (item == "six")
                if (const raid::Horloger* h = raid::Horloger::builtin()) raid::markSixFallen(*h);  // the final route open (a test state)
        }

    std::string level = value("--level");
    if (!importFile.empty() || has("--workshop")) {
        app.pushScene(makeContentManager(game, importFile));
    } else if (!joinLink.empty()) {
        game.onlineOpen = "join-key:" + joinLink;
        app.pushScene(makeProjects(game));
    } else if (!level.empty()) {
        PlayOptions opt;
        if (std::string sp = value("--spawn"); !sp.empty()) {
            size_t c = sp.find(',');
            if (c != std::string::npos)
                opt.spawn = Vec2{static_cast<float>(std::atof(sp.substr(0, c).c_str())),
                                 static_cast<float>(std::atof(sp.substr(c + 1).c_str()))};
        }
        opt.openPause = has("--pause") || has("--pause-after");
        opt.pauseAfter = static_cast<float>(std::atof(value("--pause-after").c_str()));
        opt.forceBossAttack = value("--boss-attack");
        opt.rideMount = value("--ride");
        opt.forceBossPhase = std::atoi(value("--boss-phase").c_str());
        // --training-from <checkpoint>: a section training from that checkpoint (automated checks;
        // "start" = from the level's start to its first checkpoint).
        if (std::string tf = value("--training-from"); !tf.empty()) {
            opt.training = true;
            if (tf != "start") opt.trainingCheckpoint = tf;
            if (std::string te = value("--training-to"); !te.empty()) opt.trainingEnd = te == "exit" ? std::string{} : te;
            // 2.117: --training-launch <boundary>: a launched start (the segment before starts there,
            // "start" = the level's start), as « Répéter un segment » launches segment 2 and after.
            if (std::string tl = value("--training-launch"); !tl.empty() && tf != "start") opt.trainingLaunchFrom = tl == "start" ? std::string{} : tl;
        }
        app.pushScene(makeGameScene(game, level, opt));
    } else if (has("--tutorial") || has("--tutorial-welcome")) {
        // 2.64: the tutorial of the first launch at once, or its welcome (checks, captures).
        std::unique_ptr<Scene> run = has("--tutorial") ? makeTutorialRun(game) : makeTutorialWelcome(game, has("--outremonde-didacticiel"));  // with it: the Otherworld's welcome
        app.pushScene(run ? std::move(run) : makeMainMenu(game));
    } else if (has("--outremonde-didacticiel")) {
        // L'Antichambre at once, the Outremonde's entrance tutorial (checks, captures): nothing of it is saved.
        PlayOptions opt;
        opt.openPause = has("--pause") || has("--pause-after");
        opt.pauseAfter = static_cast<float>(std::atof(value("--pause-after").c_str()));
        std::unique_ptr<Scene> run = makeOutremondeEssai(game, opt);
        // --outremonde-carte <id> (captures): that card of Bip at once (om_vif, om_seuil…).
        if (GameScene* trial = dynamic_cast<GameScene*>(run.get()); trial && tutorial::card(value("--outremonde-carte"))) trial->showTutorialCard(value("--outremonde-carte"));
        app.pushScene(run ? std::move(run) : makeMainMenu(game));
    } else if (has("--outremonde")) {
        // 2.191: L'Outremonde at once, from its save (checks, captures).
        PlayOptions opt;
        opt.openPause = has("--pause") || has("--pause-after");
        opt.pauseAfter = static_cast<float>(std::atof(value("--pause-after").c_str()));
        std::unique_ptr<Scene> run = makeOutremonde(game, opt);
        app.pushScene(run ? std::move(run) : makeMainMenu(game));
    } else if (has("--editor")) {
        if (has("--editor-help")) app.pushScene(makeLevelEditorHelp(game, value("--editor")));
        else app.pushScene(makeLevelEditor(game, value("--editor")));
    } else if (has("--enemy-editor")) {
        if (std::string at = value("--enemy-attack"); !at.empty()) game.onlineOpen = "attack:" + at;
        if (has("--enemy-parts")) game.onlineOpen = "parts";  // 2.76.2: Boss › Parties
        app.pushScene(makeEnemyEditor(game, value("--enemy-editor"), std::atoi(value("--enemy-tab").c_str())));
    } else if (std::string ls = value("--level-select"); !ls.empty()) {
        app.pushScene(makeLevelSelect(game, ls));
    } else if (has("--planets")) {
        app.pushScene(makePlanetMap(game));
    } else if (std::string et = value("--editor-test"); !et.empty()) {
        // Automated checks: the editor's test run of a player level (completion replay).
        PlayOptions opt;
        opt.level = game.content.loadLevel(et);
        opt.editorTest = true;
        if (opt.level) app.pushScene(makeGameScene(game, et, opt));
        else app.pushScene(makeSplashScene(game));
    } else if (std::string pub = value("--publish"); !pub.empty()) {
        app.pushScene(makeCommunityPublish(game, pub));
    } else if (has("--projects")) {
        app.pushScene(makeProjects(game, value("--projects")));
    } else if (has("--online-levels")) {
        app.pushScene(makeOnlineLevels(game, value("--online-levels")));
    } else if (std::string st = value("--settings-tab"); !st.empty()) {
        game.onlineOpen = "settings-tab:" + st;
        app.pushScene(makeSettingsScene(game, false));
    } else if (has("--hud-editor")) {
        app.pushScene(makeHudEditor(game, game.settings.gameplay));
    } else if (has("--power-guide")) {
        std::string page = value("--guide-page");
        app.pushScene(makePowerGuide(game, page.empty() ? 0 : std::atoi(page.c_str()) - 1));
    } else if (has("--notifications")) {
        app.pushScene(makeNotifications(game, value("--notifications") == "online" ? 1 : 0));
    } else if (std::string gs = value("--ghost-setup"); !gs.empty()) {
        app.pushScene(makeMainMenu(game));
        app.pushScene(makeGhostSetup(game, gs));
    } else if (has("--achievements")) {
        if (std::string a = value("--achievements"); !a.empty())
            game.onlineOpen = a == "list"          ? "ach-list"
                              : a == "suggestions" ? "ach-suggestions"  // 2.52: the Suggestions tab
                              : a.rfind("visit", 0) == 0 ? "ach-" + a   // 2.153: a visit (visit:<id>: next to that moon)
                              : a.rfind("zoom:", 0) == 0 ? "ach-" + a
                                                         : "ach:" + a;
        app.pushScene(makeAchievements(game));
    } else if (has("--collection")) {
        // --collection [0-4][:detail] (tabs: Vestiaire, Route, Musiques, Galerie, Replays; details such as
        // col-cat:<0-5> (5: Badges du profil) or col-badge:<achievement id>)
        std::string c = value("--collection");
        int tab = c.empty() ? 0 : std::atoi(c.c_str());
        if (auto colon = c.find(':'); colon != std::string::npos) game.onlineOpen = c.substr(colon + 1);
        app.pushScene(makeMainMenu(game));
        app.pushScene(makeCollection(game, tab));
    } else if (has("--new-rewards")) {
        app.pushScene(makeMainMenu(game));
        app.pushScene(makeNewRewards(game));
    } else if (has("--admin")) {
        // --admin [players[:<search>[:confirm]] | calendar[:<YYYY-MM>[:<id>[:objectif]]] | log]:
        // ADMINISTRATION (an admin account's session).
        app.pushScene(makeMainMenu(game));
        app.pushScene(makeAdmin(game, value("--admin")));
    } else if (has("--stats")) {
        // --stats [<section>[:<what>]]: the player's statistics on a section (screenshots).
        std::string st = value("--stats");
        if (auto colon = st.find(':'); colon != std::string::npos) game.onlineOpen = "stats:" + st.substr(colon + 1);
        app.pushScene(makeMainMenu(game));
        app.pushScene(makeStatistics(game, st.empty() ? 0 : std::atoi(st.c_str())));
    } else if (std::string kind = value("--event-intro"); !kind.empty()) {
        // --event-intro <kind> (screenshots): an event's introduction over the main menu, with example words.
        app.pushScene(makeMainMenu(game));
        LiveEvent e;
        e.id = "capture", e.kind = kind, e.rewardCosmetic = "mirage";
        e.title = "Événement « " + kind + " »", e.body = "Un exemple de texte écrit sur le site de gestion, sur deux lignes au plus, pour voir la place qu'il prend.";
        e.startsAt = static_cast<int64_t>(std::time(nullptr)), e.endsAt = e.startsAt + 3 * 86400 + 600;
        app.pushScene(makeEventIntro(game, e));
    } else if (has("--year-review")) {
        // --year-review [<card>]: « Ton année » over the main menu, on a card (screenshots).
        app.pushScene(makeMainMenu(game));
        int year = 0, month = 0;
        const std::string v = value("--year-review");
        if (const auto c = v.find(':'); c != std::string::npos) std::sscanf(v.c_str() + c + 1, "%d-%d", &year, &month);
        app.pushScene(makeYearReview(game, std::atoi(v.c_str()), year, month));
    } else if (std::string st = value("--story"); !st.empty()) {
        // --story <boss>[:<shot>|:titre] (screenshots): the story over the main menu.
        std::string boss = st.substr(0, st.find_first_of(":@"));
        int at = -1;
        float seconds = -1.0f;
        if (size_t c = st.find('@'); c != std::string::npos) seconds = std::max(0.0f, static_cast<float>(std::atof(st.c_str() + c + 1)));
        else if (size_t c = st.find(':'); c != std::string::npos) {
            std::string w = st.substr(c + 1);
            at = w == "titre" || w == "title" ? 1000 : std::max(0, std::atoi(w.c_str()) - 1);
            if (const BossStory* s = game.stories.find(boss); s && at > static_cast<int>(s->shots.size())) at = static_cast<int>(s->shots.size());
        }
        app.pushScene(makeMainMenu(game));
        if (auto story = makeBossStory(game, boss, at, seconds)) app.pushScene(std::move(story));
        else Log::error("Pas d'histoire pour le boss '{}'", boss);
    } else if (has("--asterion-film")) {
        // --asterion-film [<seconds>] (screenshots): Asterion's film over the main menu, locked.
        const std::string at = value("--asterion-film");
        app.pushScene(makeMainMenu(game));
        if (auto film = asterionfilm::make(game, true, at.empty() ? -1.0f : std::max(0.0f, static_cast<float>(std::atof(at.c_str())))))
            app.pushScene(std::move(film));
        else Log::error("Film d'Asterion illisible");
    } else if (has("--asterion-ensemble")) {
        // §43, --asterion-ensemble [<seconds>] (screenshots): the Balancier watched together, its end card's generic text.
        const std::string at = value("--asterion-ensemble");
        app.pushScene(makeMainMenu(game));
        FilmPlay play;
        play.startAt = at.empty() ? -1.0f : std::max(0.0f, static_cast<float>(std::atof(at.c_str())));
        if (auto film = makeFilmPlay(game, asterionfilm::partyFilm(), std::move(play))) app.pushScene(std::move(film));
        else Log::error("Film « Le Balancier » illisible");
    } else if (has("--asterion-balancier") || has("--asterion-tour")) {
        // 2.82, --asterion-balancier / --asterion-tour [<seconds>] (screenshots): a transition film over the main menu.
        const bool tourFilm = has("--asterion-tour");
        const std::string at = value(tourFilm ? "--asterion-tour" : "--asterion-balancier");
        app.pushScene(makeMainMenu(game));
        if (auto film = asterionfilm::makeTeaser(game, tourFilm ? asterionfilm::Teaser::Tour : asterionfilm::Teaser::Balancier,
                                                 at.empty() ? -1.0f : std::max(0.0f, static_cast<float>(std::atof(at.c_str())))))
            app.pushScene(std::move(film));
        else Log::error("Film de transition illisible");
    } else if (has("--outremonde-film")) {
        // --outremonde-film [<seconds>] (screenshots): the Otherworld's film (ui/screens/OutremondeFilm) over the main menu.
        const std::string at = value("--outremonde-film");
        app.pushScene(makeMainMenu(game));
        FilmPlay play;
        play.startAt = at.empty() ? -1.0f : std::max(0.0f, static_cast<float>(std::atof(at.c_str())));
        auto film = outremondefilm::film();
        if (auto s = film ? makeFilmPlay(game, film, std::move(play)) : nullptr) app.pushScene(std::move(s));
        else Log::error("Film de l'Outremonde illisible");
    } else if (std::string hf = value("--horloger-film"); !hf.empty()) {
        // 2.134, --horloger-film <revelation|apparition|victoire|generique>[:<seconds>] (screenshots): a film of raid 2's end
        // (ui/screens/HorlogerFilm) over the main menu.
        const size_t colon = hf.find(':');
        app.pushScene(makeMainMenu(game));
        FilmPlay play;
        play.startAt = colon == std::string::npos ? -1.0f : std::max(0.0f, static_cast<float>(std::atof(hf.substr(colon + 1).c_str())));
        auto film = horlogerfilm::film("horloger_innomme_" + hf.substr(0, colon));
        if (auto s = film ? makeFilmPlay(game, film, std::move(play)) : nullptr) app.pushScene(std::move(s));
        else Log::error("Film de l'Horloger illisible : {}", hf);
    } else if (has("--raid-sheets")) {
        // --raid-sheets [<sheet>[:<tab>][:frapper=<n>[:pose=<attack>]][:attaque=<id>]] (screenshots): the raid sheets over the menu.
        const std::string v = value("--raid-sheets");
        std::vector<std::string> parts;
        for (size_t from = 0;;) {
            const size_t c = v.find(':', from);
            parts.push_back(v.substr(from, c == std::string::npos ? std::string::npos : c - from));
            if (c == std::string::npos) break;
            from = c + 1;
        }
        int tab = 0;
        std::string hit, pose;  // 2.75.2: frapper=<n> (the n-th phase and state of « Où frapper »), pose=<attack>
        for (size_t i = 1; i < parts.size(); ++i) {
            if (parts[i].rfind("frapper=", 0) == 0) hit = parts[i].substr(8);
            if (parts[i].rfind("pose=", 0) == 0) pose = parts[i].substr(5);
            if (!hit.empty()) game.onlineOpen = "sheet-hit:" + hit + ":" + pose;
            if (parts[i].rfind("attaque=", 0) == 0) {
                // The rest of the value (a mechanism « m:<id> » holds a colon).
                game.onlineOpen = "sheet-unfold:" + v.substr(v.find("attaque=") + 8);
                break;
            }
            if (!parts[i].empty() && parts[i][0] >= '0' && parts[i][0] <= '2') tab = parts[i][0] - '0';
        }
        app.pushScene(makeMainMenu(game));
        app.pushScene(makeRaidSheets(game, parts.front().empty() ? std::string("asterion") : parts.front(), tab, true));  // captures: every raid's
    } else if (std::string rt = value("--raid-test"); !rt.empty() && cfg.headless) {
        // 2.70, captures for the documentation (headless only, docs/BUILDING.md):
        // --raid-test <branch>:<zone>[:<players>[:<phase>[:<invincible 0|1>]]] — the administrators'
        // raid test (solo, local, never reported), seat k played by --input / --input<k+1>,
        // appearing where --spawns says.
        RaidTestSetup t;
        std::vector<std::string> f;
        for (size_t a = 0, b; a <= rt.size(); a = b + 1) {
            b = rt.find(':', a);
            if (b == std::string::npos) b = rt.size();
            f.push_back(rt.substr(a, b - a));
        }
        t.branch = f[0];
        t.zone = f.size() > 1 ? std::max(1, std::atoi(f[1].c_str())) : 8;
        if (f.size() > 1 && f[1] == "vestiaire") t.zone = -1;  // 2.76.2: the branch's armory (raid::RaidRun::kArmory)
        t.players = f.size() > 2 ? std::clamp(std::atoi(f[2].c_str()), 2, 8) : 2;
        // (2.134: up to 7, the seven phases of the Innommé; the others stop at their last phase.)
        t.startPhase = f.size() > 3 ? std::clamp(std::atoi(f[3].c_str()), 1, 7) : 1;
        t.invincible = f.size() <= 4 || f[4] != "0";
        t.capture = true;
        t.openContrib = has("--raid-contrib");  // 2.78: the contributions table at the first zone finished
        // 2.113: the pause opened once the test has played a little (--pause) or that long (--pause-after <s>).
        if (has("--pause") || has("--pause-after")) t.pauseAfter = std::max(0.5f, static_cast<float>(std::atof(value("--pause-after").c_str())));
        t.scripts = captureScripts(8);
        t.spawns = captureSpawns();
        t.adminBot = has("--raid-bot");  // raid « L'Horloger »: seat 0 played by the AI from the start (captures)
        // Le Cadran Central: the seed that deals the rules of its rooms (--rule-seed <n>; 0 or none: the generator's order).
        t.ruleSeed = static_cast<uint32_t>(std::strtoul(value("--rule-seed").c_str(), nullptr, 10));
        app.pushScene(makeMainMenu(game));
        app.pushScene(makeRaidTest(game, t));
    } else if (has("--horloger-dome") && cfg.headless) {
        // Raid 2, captures (headless only): the Dôme in the administrators' local test, nothing launched.
        app.pushScene(makeMainMenu(game));
        HorlogerDomeSetup s;
        s.test.capture = true;
        s.test.players = 8;
        app.pushScene(makeHorlogerDome(game, s));
    } else if (has("--raid-sim-menu") && cfg.headless) {
        // 2.77, captures (headless only): the settings of « Simuler un raid complet » (nothing is launched).
        app.pushScene(makeMainMenu(game));
        app.pushScene(makeRaidSimMenu(game));
    } else if (std::string sim = value("--raid-sim"); !sim.empty() && cfg.headless) {
        // 2.77, captures (headless only, docs/BUILDING.md): --raid-sim <players>[:<speed 1|2|4>[:<panel 0-6>]] — the whole
        // clan raid simulated in local (no account; nothing is ever sent), this computer in group 1. §41 (titan 16): its 14
        // to 56 players over seven groups.
        RaidSimSetup s;
        std::vector<std::string> f;
        for (size_t a = 0, b; a <= sim.size(); a = b + 1) {
            b = sim.find(':', a);
            if (b == std::string::npos) b = sim.size();
            f.push_back(sim.substr(a, b - a));
        }
        s.players = std::clamp(std::atoi(f[0].c_str()), 14, 56);
        s.background = f.size() > 1 ? std::clamp(std::atoi(f[1].c_str()), 1, 4) : 1;
        s.panel = f.size() > 2 ? std::clamp(std::atoi(f[2].c_str()), -1, 6) : -1;  // §42: the menu's sections too (4 to 6)
        s.capture = true;
        app.pushScene(makeMainMenu(game));
        app.pushScene(makeRaidSim(game, s));
    } else if (std::string rs = value("--raid-screen"); !rs.empty()) {
        // 2.70: --raid-screen <event|titan|branch|results|world>:<event id>[:<branch>] (captures): that
        // screen of a raid event over CLANS, as opened from CLANS › RAIDS (the account's own data).
        const size_t c1 = rs.find(':');
        const std::string what = rs.substr(0, c1), rest = c1 == std::string::npos ? std::string{} : rs.substr(c1 + 1);
        const size_t c2 = rest.find(':');
        const std::string id = rest.substr(0, c2), part = c2 == std::string::npos ? std::string{"bras_droit"} : rest.substr(c2 + 1);
        app.pushScene(makeMainMenu(game));
        app.pushScene(makeClans(game));
        if (what == "titan") app.pushScene(makeRaidTitan(game, id));
        else if (what == "branch") app.pushScene(makeRaidBranch(game, id, part));
        else if (what == "results") app.pushScene(makeRaidResults(game, id));
        else if (what == "world") app.pushScene(makeRaidWorld(game, id));
        else app.pushScene(makeRaidEvent(game, id));
    } else if (std::string ct = value("--coop-test"); !ct.empty() && cfg.headless) {
        // 2.70, captures for the documentation (headless only): --coop-test <level>[:<players>] — a
        // team on one PC, seat k played by --input / --input<k+1>, appearing where --spawns says;
        // 2.131, --coop-view <k>: seat k's screen as a team online shows it (its camera alone).
        CoopCapture c;
        const size_t colon = ct.find(':');
        c.levelId = ct.substr(0, colon);
        c.players = colon == std::string::npos ? 3 : std::clamp(std::atoi(ct.c_str() + colon + 1), 2, 3);
        c.scripts = captureScripts(3);
        c.spawns = captureSpawns();
        if (std::string v = value("--coop-view"); !v.empty()) c.view = std::clamp(std::atoi(v.c_str()) - 1, 0, c.players - 1);
        app.pushScene(makeMainMenu(game));
        app.pushScene(makeCoopCapture(game, c));
    } else if (has("--boss-stats")) {
        // --boss-stats [<boss id>[:<clip>]]: that boss selected (and that clip of its animation).
        if (std::string b = value("--boss-stats"); !b.empty()) game.onlineOpen = "boss:" + b;
        app.pushScene(makeBossStats(game));
    } else if (has("--challenges")) {
        // --challenges [day | week | month | calendar[:<YYYY-MM> | :<challenge id>]] (2.32's
        // « today » and « archives[:<id>] » still work: the day, the calendar).
        std::string c = value("--challenges");
        auto colon = c.find(':');
        std::string what = c.substr(0, colon), arg = colon == std::string::npos ? std::string{} : c.substr(colon + 1);
        int tab = what == "week" ? 1 : what == "month" ? 2 : (what == "calendar" || what == "archives") ? 3 : 0;
        app.pushScene(makeChallenges(game, tab, tab == 3 ? arg : std::string{}));
    } else if (std::string cs = value("--challenge-start"); !cs.empty()) {
        // --challenge-start <challenge id>[:practice]: the screen before a challenge run (over
        // its kind's tab, or the calendar on its card once it is over).
        auto colon = cs.find(':');
        bool practice = colon != std::string::npos && cs.substr(colon + 1) == "practice";
        app.pushScene(makeChallengesOn(game, cs.substr(0, colon)));
        app.pushScene(makeChallengeStart(game, cs.substr(0, colon), practice));
    } else if (std::string cp = value("--challenge-play"); !cp.empty()) {
        // --challenge-play <challenge id>[:practice]: a challenge run straight away (with --input).
        auto colon = cp.find(':');
        auto run = makeChallengeRun(game, cp.substr(0, colon), colon != std::string::npos && cp.substr(colon + 1) == "practice");
        if (run) app.pushScene(std::move(run));
        else app.pushScene(makeChallenges(game));
    } else if (std::string bt = value("--boss-training"); !bt.empty()) {
        // The settings of a boss training; --boss-training-go: enters its arena once it is found;
        // --boss-training-spawn: the « Lieu d'apparition » chosen (and its map opened).
        if (has("--boss-training-go")) game.onlineOpen = "train-go";
        if (std::string sp = value("--boss-training-spawn"); !sp.empty()) {
            if (game.onlineOpen.empty()) game.onlineOpen = "train";
            game.onlineOpen += ";spawn=" + sp;
        }
        app.pushScene(makeBossTraining(game, bt));
    } else if (std::string race = value("--race"); !race.empty()) {
        auto c1 = race.find(':');
        std::string kind = race.substr(0, c1), rest = c1 == std::string::npos ? std::string{} : race.substr(c1 + 1);
        auto c2 = rest.find(':');
        std::string lid = rest.substr(0, c2);
        int ver = c2 == std::string::npos ? 0 : std::atoi(rest.c_str() + c2 + 1);
        if (kind == "community") app.pushScene(makeOnlineLevels(game, lid));
        else app.pushScene(makeOnlineRanking(game, lid));
        app.pushScene(makeRaceBoard(game, kind, lid, ver));
    } else if (std::string pid = value("--profile"); !pid.empty()) {
        app.pushScene(makePlayerProfile(game, pid));
    } else if (has("--social")) {
        app.pushScene(makeSocial(game, value("--social")));
    } else if (has("--clans")) {
        app.pushScene(makeClans(game, value("--clans")));
        // 2.77.4, captures: --raid-event <id> opens the sheet of that raid event (its reviews) over CLANS › RAIDS.
        if (std::string re = value("--raid-event"); !re.empty()) app.pushScene(makeRaidEvent(game, re));
    } else if (has("--online")) {
        app.pushScene(makeOnlineRanking(game, value("--online")));
    } else if (std::string cf = value("--compare"); !cf.empty()) {
        // Two replay files side by side (automated screenshots and checks).
        if (std::string v = value("--replay-view"); !v.empty()) game.onlineOpen = "rview:" + v;
        ReplayChoice ab[2];
        size_t comma = cf.find(',');
        std::string files[2] = {cf.substr(0, comma), comma == std::string::npos ? std::string{} : cf.substr(comma + 1)};
        for (int i = 0; i < 2; ++i) {
            std::string err;
            if (auto bytes = FileUtil::readBinary(Paths::fromUtf8(files[i]))) {
                if (auto rep = ReplayData::decode(*bytes, &err)) {
                    ab[i].meta.source = "file";
                    ab[i].meta.label = Paths::toUtf8(Paths::fromUtf8(files[i]).stem());
                    ab[i].meta.levelId = rep->levelId;
                    ab[i].meta.levelHash = rep->levelHash;
                    ab[i].meta.timeMs = rep->durationMs;
                    ab[i].replay = std::make_shared<const ReplayData>(std::move(*rep));
                }
            }
            if (!ab[i].valid()) Log::error("Replay {} : {}", files[i], err.empty() ? "lecture impossible" : err);
        }
        if (ab[0].valid() && ab[1].valid()) app.pushScene(makeReplayCompare(game, ab[0].replay->levelId, ab[0], ab[1]));
        else app.pushScene(makeSplashScene(game));
    } else if (std::string cs = value("--compare-setup"); !cs.empty()) {
        app.pushScene(makeMainMenu(game));
        ReplayCompareRequest req;
        req.levelId = cs;
        app.pushScene(makeReplayCompareSetup(game, std::move(req)));
    } else if (std::string wt = value("--watch-tas"); !wt.empty()) {
        // 2.126: the TAS's replay viewer as its button opens it (its loading screen first).
        if (std::string root = value("--tas-root"); !root.empty()) tas::catalog().setRoot(Paths::fromUtf8(root));
        const size_t atSign = wt.find('@');
        const std::string level = wt.substr(0, atSign);
        const double at = atSign == std::string::npos ? 0.0 : std::atof(wt.c_str() + atSign + 1);
        app.pushScene(makeMainMenu(game));
        const tas::TasRun* t = tas::catalog().tasFor(game, level, RunCategory::AnyPercent);
        if (!t || !tasui::watch(game, *t, at)) Log::error("Pas de TAS de cette version pour {}", level);
    } else if (std::string rf = value("--replay"); !rf.empty()) {
        if (std::string v = value("--replay-view"); !v.empty()) game.onlineOpen = "rview:" + v;
        std::string err;
        std::optional<ReplayData> rep;
        if (auto bytes = FileUtil::readBinary(Paths::fromUtf8(rf))) rep = ReplayData::decode(*bytes, &err);
        else err = "lecture impossible";
        if (!rep) {
            Log::error("Replay {} : {}", rf, err);
            app.pushScene(makeSplashScene(game));
        } else {
            app.pushScene(makeLocalReplayViewer(game, std::move(*rep), Paths::toUtf8(Paths::fromUtf8(rf).filename())));
        }
    } else {
        app.pushScene(makeSplashScene(game));
    }

    // « Retour » from a screen that replaced the main menu never closes the game.
    app.setRootScene([&game] { return makeMainMenu(game); });
    app.run();
    if (std::string pr = value("--perf-report"); !pr.empty() && perf::onMainThread()) {
        // 2.145: the monitor's report of this run (headless measurements: what each action cost per frame).
        const Json report = perf::reportJson(perf::monitor().snapshot(perf::nowNs()), reports::Kind::Performance, "manual");
        if (!FileUtil::writeTextAtomic(Paths::fromUtf8(pr), report.dump(1))) Log::error("Rapport de performance : écriture impossible ({})", pr);
    }
    app.logMemory("fin de la session", true);  // 2.143.1: where the memory was at the end (the reports keep the log)
    game.playStats.flush();  // 2.54: the statistics written by their worker, before the game closes
    game.progression.save();
    game.records.save();
    game.presenceOffline();  // friends see « hors ligne » at once (else after 150 s)
    // ADMINISTRATION › TAS: every training stopped, every lease given back (others see the pairs free at once).
    game.tasTraining.shutdown();
    game.online.shutdown();
    // 2.143.1: the saves asked of the writing thread written before the game closes (FileUtil::writeTextAtomicSoon).
    if (const size_t n = FileUtil::flushWrites()) Log::info("Écritures en attente terminées : {}", n);
    // The watchdog stopped, a « lenteur » report when the session had stalls (a real window only),
    // this session's marker removed: a clean end.
    diag::finish(!cfg.headless);
    app.shutdown();
    if (i18n::auditing()) Log::info("Vérification des langues : {} texte(s) relevé(s)", i18n::auditFindings().size());
    Log::info("Bye");
    Log::shutdown();
    return 0;
}
