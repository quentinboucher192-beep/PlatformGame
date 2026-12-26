#include "ui/screens/PauseScene.h"

#include <algorithm>

#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/achievements/AchievementSuggestions.h"
#include "game/ghost/GhostRace.h"
#include "game/ghost/StartPosStore.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Base.h"
#include "game/outremonde/Partie.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/LevelPowerKeysScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondeArmure.h"
#include "ui/screens/OutremondeCarte.h"
#include "ui/screens/PauseLayout.h"
#include "ui/screens/PauseMap.h"
#include "ui/widgets/CosmicStyle2.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

constexpr Color kCyan{94, 224, 255, 255};
constexpr Color kGold{255, 205, 110, 255};
constexpr Color kViolet{190, 150, 255, 255};
constexpr Color kGreen{110, 225, 150, 255};
constexpr Color kAmber{255, 180, 74, 255};

/// « Guide de la monture » (2.157): the creature she rides first, then the ones left standing, then the level's tameable ones.
std::vector<EnemyDefinition> mountDefs(const GameWorld* w) {
    std::vector<EnemyDefinition> out;
    if (!w) return out;
    auto add = [&](const EnemyDefinition& d) {
        if (!d.mount) return;
        for (const auto& m : out)
            if (m.id == d.id) return;
        out.push_back(d);
    };
    if (const Mount* m = w->player().mount()) add(*m->def);
    for (const auto& p : w->parkedMounts()) add(*p.def);
    for (const auto& e : w->enemies()) add(e->def());
    return out;
}

float readable(UIContext& ui, float ref) { return std::max(ref, 11.5f / ui.scale()); }

}  // namespace

void PauseScene::onEnter() {
    g_.app.audio().setMusicDuck(0.35f);
    g_.uiSound("ui_confirm", 0.5f);
    game_.dropMapPicture();
    g_.ui.pushId("pause");
    menu_.open(g_.ui, 0.0f);
    g_.ui.popId();
    // A section training: RECOMMENCER from the StartPos in use when there is one (as R / Vue in the run does).
    restartChoice_ = 0;
    if (game_.sectionTraining()) {
        const std::string key = game_.levelKey();
        const int active = key.empty() ? 0 : g_.startPositions.activeId(key);
        if (const StartPosEntry* e = active > 0 ? g_.startPositions.find(key, active) : nullptr; e && game_.trainingSession().startPosUsable(*e))
            restartChoice_ = 1;
    }
    // « Succès suivis » (2.52): the counters with this run's progress, read once (nothing moves while paused; the
    // inputs scan the user folders).
    omBest_ = {};
    omBest_.fiches = game_.outremondeBestiaire();  // read once: the world waits under the pause
    liveStats_ = game_.liveAchievementStats();
    achInputs_ = g_.achievementInputs();
    achInputs_.stats = &liveStats_;
}

void PauseScene::onExit() {
    g_.app.audio().setMusicDuck(1.0f);
    game_.dropMapPicture();
}

void PauseScene::handleEvent(const SDL_Event& e) {
    // Only the scene on top is told: the game under the pause has targets of its own to draw again.
    if (e.type == SDL_EVENT_RENDER_TARGETS_RESET || e.type == SDL_EVENT_RENDER_DEVICE_RESET) game_.handleEvent(e);
}

void PauseScene::onResume() {
    // A travel asked on the large map: the pause closes with it. Not a departure already under way when it opened (Nova
    // falling): the pause stays, as it does when any other screen closes over it.
    omLeave_ = omLeave_ || (omCarte_ && !omPartait_ && game_.outremondeLeaving());
    omCarte_ = false;
    game_.dropMapPicture();  // the screen closed may have changed the settings, or been told of a reset in its place
    omSac_.avis = -1;        // what the panel « Armure » answered was read there: not again under the bag
    omPouvoirs_.avis = -1;   // … nor under the powers
    if (resumeFocus_.empty()) return;
    g_.ui.setFocus(resumeFocus_);
    resumeFocus_.clear();
}

void PauseScene::update(float dt) {
    t_ += dt;
    // Automated screenshots: --pause --online-open powerkeys[:…] opens « Touches de ce niveau ».
    if (!keysOpened_ && g_.onlineOpen.rfind("powerkeys", 0) == 0) {
        keysOpened_ = true;
        g_.app.pushScene(makeLevelPowerKeys(g_, game_.powerKeyLevel(), game_.powerKeyExtra(), game_.carriedPowers()));
    }
    // … --online-open bestiaire the tab « Bestiaire » of L'Outremonde, where the run has one …
    if (!keysOpened_ && g_.onlineOpen == "bestiaire") {
        keysOpened_ = true;
        const std::vector<std::string> all = tabs();
        if (const auto it = std::find(all.begin(), all.end(), std::string(kOutremondeBestiaireTab)); it != all.end()) menu_.setTab(static_cast<int>(it - all.begin()));
    }
    // … --online-open carte the tab « Carte », --online-open grandecarte the large map of L'Outremonde over it …
    if (!keysOpened_ && (g_.onlineOpen == "carte" || g_.onlineOpen == "grandecarte")) {
        keysOpened_ = true;
        menu_.setTab(1);  // PauseMenu::Spec::mapTab
        if (g_.onlineOpen == "grandecarte" && game_.inOutremonde() && !game_.outremondeEssai() && game_.outremondePartie()) {
            resumeFocus_ = "pause/grandecarte";
            omCarte_ = true;
            omPartait_ = game_.outremondeLeaving();
            g_.app.pushScene(makeOutremondeCarte(g_, game_));
        }
    }
    // … and --online-open mountguide the « Guide de la monture » (2.157).
    if (!keysOpened_ && g_.onlineOpen == "mountguide") {
        keysOpened_ = true;
        if (auto m = mountDefs(game_.world()); !m.empty()) g_.app.pushScene(makeMountGuide(g_, std::move(m)));
    }
}

std::vector<std::string> PauseScene::tabs() const {
    std::vector<std::string> t;
    t.push_back(game_.sectionTraining() ? "Segment" : "\x1F" "onglet|Partie");
    if (game_.world()) t.push_back("Carte");
    if (game_.outremondePartie()) t.push_back(kOutremondeSacTab);  // 2.192: after the map (PauseMenu::Spec::mapTab stays 1)
    if (game_.outremondePartie()) t.push_back(kOutremondePouvoirsTab);  // after the bag (docs/OUTREMONDE_POUVOIRS.md)
    if (!omBest_.fiches.empty()) t.push_back(kOutremondeBestiaireTab);  // L'Outremonde: its creatures, just before « Réglages »
    t.push_back("Réglages");
    return t;
}

int PauseScene::startPosChoice() const {
    const std::string key = game_.levelKey();
    if (!game_.sectionTraining() || key.empty()) return 0;
    TrainingSession& session = game_.trainingSession();
    const int active = g_.startPositions.activeId(key);
    if (const StartPosEntry* e = active > 0 ? g_.startPositions.find(key, active) : nullptr; e && session.startPosUsable(*e)) return e->id;
    for (const StartPosEntry& e : g_.startPositions.list(key))
        if (session.startPosUsable(e)) return e.id;
    return 0;
}

void PauseScene::render(float /*alpha*/) {
    UIContext& ui = g_.ui;
    const float dt = g_.app.frameTime() / 1000.0f;
    ui.begin(g_.app, dt);
    GameWorld* world = game_.world();
    const bool training = game_.sectionTraining() || game_.bossTraining() || (world && world->practiceRespawn());
    // The header: the mode, the level, the run's clock, the gap to the record when there is one here.
    PauseMenu::Spec spec;
    PauseMenu::Header& h = spec.header;
    if (training) {
        h.chip = game_.invincible() ? "Entraînement · non classé" : "Entraînement";
        h.chipColor = kAmber;
    } else if (game_.tutorial() || game_.outremondeEssai()) {
        h.chip = "Didacticiel";
    } else if (game_.inOutremonde()) {
        h.chip = "Outremonde";
    } else if (game_.editorTest()) {
        h.chip = "Test de l'éditeur";
    } else if (game_.challenge()) {
        h.chip = "Défi";
        h.chipColor = kGold;
    } else if (game_.workshop()) {
        h.chip = "Atelier";
    } else {
        h.chip = "Campagne";
    }
    if (world) {
        h.level = world->level().name;
        // A level made in the editor or imported: its name as written (the Outremonde, of no planet either, is the game's own).
        h.levelVerbatim = game_.workshop() && !game_.inOutremonde();
        if (!game_.inOutremonde()) h.clock = LevelTimer::format(world->timer().elapsed());  // 2.191: no run to time there
        float d = 0.0f;
        if (game_.recordSplitDelta(d)) {
            h.hasDelta = true;
            h.delta = d;
        }
    }
    spec.tabs = tabs();
    spec.restart = true;
    spec.mapTab = world ? 1 : -1;
    // The bestiary is walked region by region (Page préc. / Page suiv., the pad's triggers): said in the hints.
    if (const auto it = std::find(spec.tabs.begin(), spec.tabs.end(), std::string(kOutremondeBestiaireTab)); it != spec.tabs.end()) {
        spec.pagesTab = static_cast<int>(it - spec.tabs.begin());
        spec.pagesHint = "Régions";
    }
    const cstyle::Motion mo = cstyle::Motion::from(g_.settings.graphics.particleQuality, g_.settings.graphics.screenShake);
    ui.pushId("pause");
    menu_.begin(ui, g_.app.input(), spec, t_, dt, mo);
    // The actions.
    menu_.resume(game_.inOutremonde() ? "L'exploration reprend où elle s'est arrêtée" : "Le chrono repart où il s'est arrêté");
    {
        std::vector<std::string> choices;
        const int sp = startPosChoice();
        if (sp > 0) choices = {"Segment", "Startpos"};
        else restartChoice_ = 0;
        const outremonde::Partie* om = game_.outremondePartie();  // where « Recommencer » really leads
        const std::string help = game_.sectionTraining() ? "Nouvel essai, depuis le début du segment"
                                 : game_.bossTraining()  ? "Le combat reprend depuis le début"
                                 : game_.outremondeEssai() ? "Repart du début"
                                 : om && om->etat.camp   ? "À la balise portable posée (elle ne sert qu'une fois)"
                                 : om && om->base && om->base->reveil() ? "À ta base, dans ton lit, avec tout ce qui a été trouvé"
                                 : game_.inOutremonde()  ? "À la dernière balise, avec tout ce qui a été trouvé"
                                                         : "Le chrono repart de zéro, au début du niveau";
        if (menu_.restart(help, choices, restartChoice_)) {
            g_.app.popScene();
            if (game_.sectionTraining()) game_.restartFrom(restartChoice_ == 1 ? sp : 0);
            else game_.restart();
        }
    }
    {
        // QUITTER: its label as each mode had it; confirmed in place where it was.
        std::string label, armed, consequence;
        if (game_.editorTest()) {
            label = "Retour à l'éditeur";
            consequence = "Le test s'arrête ici";
        } else if (game_.sectionTraining()) {
            label = "Retour à l'entraînement";  // its setup, same segment
            consequence = "Même segment, mêmes réglages";
        } else if (game_.tutorialReplay()) {
            label = "Retour à l'administration";  // 2.81: an administrator's replay (nothing kept)
            consequence = "Rien n'est gardé";
        } else if (game_.outremondeEssai()) {
            label = "Passer le didacticiel";  // the Antichambre: on to the real visit
            armed = "Confirmer : passer le didacticiel";
            consequence = "Refaisable depuis la pause";
        } else if (game_.inOutremonde()) {
            label = "Retour à la carte";  // 2.191: saved as it goes, nothing to confirm
            consequence = "Tout ce qui a été trouvé est gardé";
        } else if (game_.tutorial()) {
            label = "Passer le didacticiel";  // 2.64
            armed = "Confirmer : passer le didacticiel";
            consequence = "Il ne sera plus proposé";
        } else {
            label = "Retour au menu";
            armed = "Confirmer : quitter le niveau";
            consequence = game_.bossTraining() ? "Retour à la fiche du boss" : game_.challenge() ? "Retour aux défis" : "Cet essai s'arrête, sans record";
        }
        if (menu_.quit(label, armed, consequence)) {
            g_.app.popScene();
            game_.quitToMenu();
        }
    }
    {
        // 0305: an invitation waiting (a raid's test, a friend's room, a clan's raid): answered from here, the run left only
        // when joining (never from an editor's test nor the tutorial: joining waits for their end).
        std::string label, sub;
        if (invitationRow(g_, label, sub) && menu_.invitation(label, sub)) {
            resumeFocus_ = "pause/invitation";
            std::function<void(std::unique_ptr<Scene>)> leave;
            if (!game_.editorTest() && !game_.tutorial()) leave = [&game = game_](std::unique_ptr<Scene> next) { game.leaveFor(std::move(next)); };
            g_.app.pushScene(makeInvitationsReceived(g_, std::move(leave)));
        }
    }
    // The tab.
    const std::string tab = spec.tabs[static_cast<size_t>(std::clamp(menu_.tab(), 0, static_cast<int>(spec.tabs.size()) - 1))];
    // The answers of the game (Partie::avis) are read by the tab that asked: the bag's never under the powers, nor theirs under the bag.
    if (tab == kOutremondePouvoirsTab) omSac_.avis = -1;
    else omPouvoirs_.avis = -1;
    if (tab == "Segment") drawSegmentTab();
    else if (tab == "Carte") {
        // L'Outremonde (docs/OUTREMONDE_VOYAGE.md): under the map, the row of the large map — its tools are won by
        // exploring, the line says what the first one still asks for. Not in the trial, which keeps nothing.
        const bool carte = game_.inOutremonde() && !game_.outremondeEssai() && game_.outremondePartie();
        const bool admin = carte && g_.online.isAdmin();  // 2.212, le mode admin: an administrator's account only
        if (carte) menu_.reserveRows(admin ? 2 : 1, menu_.layout().blockGap);  // the gap take() leaves under the map
        drawMapTab();
        if (carte && menu_.row({"grandecarte", "Grande carte", game_.outremondeCarteLigne(), "campaign", kCyan})) {
            resumeFocus_ = "pause/grandecarte";
            omCarte_ = true;
            omPartait_ = game_.outremondeLeaving();
            g_.app.pushScene(makeOutremondeCarte(g_, game_));
        }
        if (admin && menu_.row({"omadmin", "Mode admin", "Aller tout de suite dans une salle, devant un boss", "campaign", kCyan})) {
            resumeFocus_ = "pause/omadmin";
            omCarte_ = true;
            omPartait_ = game_.outremondeLeaving();
            g_.app.pushScene(makeOutremondeAdmin(g_, game_));
        }
    }
    else if (tab == "Réglages") drawSettingsTab();
    else if (tab == kOutremondeSacTab) omLeave_ = drawOutremondeSac(g_, game_, menu_, omSac_);
    else if (tab == kOutremondePouvoirsTab) drawOutremondePouvoirs(g_, game_, menu_, omPouvoirs_);
    else if (tab == kOutremondeBestiaireTab) drawBestiaireTab();
    else drawRunTab();
    if (omSac_.armure) {
        omSac_.armure = false;
        resumeFocus_ = "pause/sacarmure";
        g_.app.pushScene(makeOutremondeArmure(g_, game_));
    }
    const bool resume = menu_.end() || omLeave_;
    ui.popId();
    if (resume) g_.app.popScene();
    ui.end();
}

void PauseScene::drawBestiaireTab() {
    // The creatures met since the tab was last drawn show their colours there, once (asked for until it is drawn).
    if (omBest_.depuis < 0.0f) omBest_.neuves.merge(game_.outremondePrendreNeuves());
    drawOutremondeBestiaire(g_, menu_, omBest_);
}

void PauseScene::drawRoute() {
    PauseMenu::Route r;
    if (game_.pauseRoute(r.checkpoints, r.passed, r.at)) menu_.route(r);
}

void PauseScene::drawRunTab() {
    GameWorld* world = game_.world();
    // « Succès suivis » (not in a training nor in the Outremonde: they record nothing): its title line and its button keep their room.
    const bool tracked = !game_.inOutremonde() && !game_.sectionTraining() && !game_.bossTraining() && !(world && world->practiceRespawn());
    if (tracked) menu_.reserveRows(0, menu_.sectionHeight() + menu_.layout().blockGap);
    // L'Outremonde: its entrance tutorial again, from the real visit only (the player's game stays as it is).
    const bool essai = game_.inOutremonde() && !game_.outremondeEssai();
    if (essai) menu_.reserveRows(1);
    if (world) {
        const RunStats& s = world->stats();
        std::vector<PauseMenu::Chip> chips;
        const Hud::Exploration& ex = game_.exploration();  // 2.191: L'Outremonde (nothing elsewhere)
        if (ex.total > 0) chips.push_back({10, Color{120, 230, 140, 255}, std::to_string(ex.visited) + "/" + std::to_string(ex.total), "salles"});
        if (s.totalShards + ex.shardsBefore > 0)
            chips.push_back({3, Color::white(), std::to_string(s.shards + ex.shardsBefore) + "/" + std::to_string(s.totalShards + ex.shardsBefore), "éclats"});
        if (s.totalRelics > 0)  // 2.174
            chips.push_back({4, Color{255, 217, 138, 255}, std::to_string(s.relics) + "/" + std::to_string(s.totalRelics), "reliques"});
        chips.push_back({5, Color{190, 150, 255, 255}, std::to_string(s.deaths), s.deaths > 1 ? "morts" : "mort"});
        chips.push_back({7, Color::white(), std::to_string(s.kills), s.kills > 1 ? "ennemis vaincus" : "ennemi vaincu"});
        if (int lives = world->level().livesAllowed(); lives > 0)
            chips.push_back({0, Color::white(), std::to_string(std::max(0, lives - s.deaths)) + "/" + std::to_string(lives), "vies"});
        menu_.chips(chips);
    }
    if (!game_.outremondeEssai()) drawRoute();  // « ni chrono, ni ligne d'arrivée »: no way to a portal in the trial
    if (game_.inOutremonde() && !game_.outremondeEssai()) game_.outremondePause(menu_);  // étape 5: the companion's role (none in the trial)
    if (tracked) drawTracked();
    const outremonde::Partie* partie = game_.outremondePartie();
    const char* garde = partie && partie->etat.camp                      ? "Ta partie est gardée : tu la reprendras à ta balise portable"
                        : partie && partie->base && partie->base->reveil() ? "Ta partie est gardée : tu la reprendras à ta base, dans ton lit"
                                                                           : "Ta partie est gardée : tu la reprendras à ta dernière balise";
    if (essai && menu_.row({"omessai", "Refaire le didacticiel", garde, "achievements", kViolet})) {
        if (auto again = makeOutremondeEssai(g_)) {
            g_.app.popScene();
            game_.leaveFor(std::move(again));
        } else {
            g_.uiSound("ui_error");  // unreadable: the visit goes on
        }
    }
}

void PauseScene::drawTracked() {
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    std::vector<const AchievementDef*> rows;
    bool note = false;
    for (const std::string& id : g_.achievements.tracked())
        if (const AchievementDef* a = g_.achievementCatalog.find(id); a && !g_.achievements.unlocked(id)) {
            rows.push_back(a);
            note = note || !achievementMovesDuringRun(a->condition);
        }
    const int n = static_cast<int>(rows.size());
    const std::string count = std::to_string(n) + " / " + std::to_string(AchievementBook::kMaxTracked);
    // Its button: « Suivre un succès » while places are free, « Modifier » once all five are taken (Succès opens over
    // the run, to tick or untick; the focus comes back here).
    if (menu_.section("Succès suivis", count, "trackedit", n < static_cast<int>(AchievementBook::kMaxTracked) ? "Suivre un succès" : "Modifier",
                      "pause.tracked_achievements")) {
        resumeFocus_ = "pause/trackedit";
        g_.app.pushScene(makeAchievementsFromPause(g_));
    }
    const float u = ui.scale();
    const PauseTrackedFit fit = pauseTrackedFit(n, note, menu_.room(), u);
    const Rect area = menu_.take(fit.height - fit.headerH);
    if (area.empty()) return;
    float y = area.y;
    const float fs = readable(ui, 19.5f), dfs = readable(ui, 16.5f);
    if (n == 0) {
        const std::string invite = "Cochez jusqu'à 5 succès dans Succès pour suivre leur avancée ici.";
        const float f = std::max(ui.fitFont(invite, FontFace::Body, dfs, area.w, 0.85f), 11.5f / u);
        ui.label(ui.elide(invite, FontFace::Body, f, area.w), {area.x, y + fit.emptyH * 0.5f}, f, th.textDim, Align::Left, FontFace::Body, VAlign::Middle);
        return;
    }
    const float barH = std::max(3.0f, 7.0f * u);
    for (int i = 0; i < fit.rows; ++i) {
        const AchievementDef& a = *rows[static_cast<size_t>(i)];
        const Rect row{area.x, y, area.w, fit.rowH};
        y += fit.rowH;
        const AchievementProgress p = AchievementBook::progress(a, achInputs_);
        const bool live = achievementMovesDuringRun(a.condition);
        const AchievementCategory* k = g_.achievementCatalog.category(a.category);
        const Color col = p.done() ? th.success : k ? k->color : th.accent;
        // The name at the left, the numbers at the right (the name gives way), the description under them, the bar.
        const float nameH = ui.text().measure("0", FontFace::Bold, ui.s(fs)).y;
        const float descH = fit.description ? ui.text().measure("0", FontFace::Body, ui.s(dfs)).y : 0.0f;
        const std::string nums = achievementProgressText(a, p) + (live ? "" : " *");
        const float nw = ui.text().measure(nums, FontFace::Bold, ui.s(fs)).x;
        const float ny = row.y + nameH * 0.5f + 3.0f * u;
        ui.label(nums, {row.right(), ny}, fs, live ? th.text : th.textDim, Align::Right, FontFace::Bold, VAlign::Middle);
        ui.label(ui.elide(a.name, FontFace::Bold, fs, std::max(0.0f, row.w - nw - 21.0f * u)), {row.x, ny}, fs, th.text, Align::Left, FontFace::Bold,
                 VAlign::Middle);
        float by = row.y + 3.0f * u + nameH;
        if (fit.description) {
            ui.label(ui.elide(a.description, FontFace::Body, dfs, row.w), {row.x, by + descH * 0.5f}, dfs, th.textDim, Align::Left, FontFace::Body,
                     VAlign::Middle);
            by += descH;
        }
        const float f = std::clamp(static_cast<float>(p.value) / static_cast<float>(std::max<int64_t>(1, p.target)), 0.0f, 1.0f);
        const Rect bar{row.x, by + 4.0f * u, row.w, barH};
        if (bar.bottom() <= row.bottom() + 0.5f) {
            ui.r().fillRoundedRect(bar, barH * 0.5f, Color{29, 39, 66, 255});
            if (f > 0.0f) ui.r().fillRoundedRect({bar.x, bar.y, std::max(bar.h, bar.w * f), bar.h}, barH * 0.5f, col);
        }
    }
    const float lineH = 27.0f * u;
    if (fit.more) {
        const int rest = n - fit.rows;
        const std::string t = "+ " + std::to_string(rest) + (rest > 1 ? " autres succès suivis" : " autre succès suivi");
        ui.label(ui.elide(t, FontFace::Body, dfs, area.w), {area.x, y + lineH * 0.5f}, dfs, th.textDim, Align::Left, FontFace::Body, VAlign::Middle);
        y += lineH;
    }
    if (note) {
        const std::string t = "* compté après la partie, pas pendant";
        ui.label(ui.elide(t, FontFace::Body, dfs, area.w), {area.x, y + fit.noteH * 0.5f}, dfs, th.textDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
}

void PauseScene::drawSegmentTab() {
    // A section training: its segment, this attempt, its best (real data only), then its tools.
    const GameScene::TrainingPauseInfo info = game_.trainingPauseInfo();
    const bool ghosts = game_.hasGhosts();
    const bool marks = !game_.levelKey().empty();
    const bool invincible = game_.invincibleAllowed();
    menu_.reserveRows((marks ? 1 : 0) + (ghosts ? 1 : 0) + (invincible ? 1 : 0));
    std::vector<PauseMenu::Chip> chips;
    chips.push_back({8, kGold, i18n::keep(i18n::tr(info.from) + " → " + i18n::tr(info.to)), "segment"});
    if (info.attempt > 0) chips.push_back({10, kCyan, std::to_string(info.attempt), info.attempt > 1 ? "essais" : "essai"});
    if (info.best > 0.0f) chips.push_back({6, kGreen, formatGhostTime(info.best), "meilleur"});
    menu_.chips(chips);
    drawRoute();
    if (marks) {
        // 2.91: the StartPos and the measure points of this level version.
        const std::string key = game_.levelKey();
        const int sp = static_cast<int>(g_.startPositions.list(key).size());
        const int pairs = static_cast<int>(g_.measures.list(key).size());
        const std::string desc = std::to_string(sp) + " startpos · " + std::to_string(pairs) + (pairs > 1 ? " paires de mesure" : " paire de mesure");
        if (menu_.row({"marks", "Startpos et mesures", desc, "stats", kGold})) {
            resumeFocus_ = "pause/marks";
            g_.app.pushScene(makeTrainingMarks(g_, game_));
        }
    }
    if (ghosts && menu_.row({"ghosts", "Fantômes", "Opacité, noms, écarts et couleurs", "coop", kViolet})) {
        resumeFocus_ = "pause/ghosts";
        g_.app.pushScene(makeGhostOptions(g_, &game_));
    }
    if (invincible) {
        // 2.51, administrators: no damage in this training run, a fall goes back to solid ground; never ranked.
        const bool on = game_.invincible();
        if (menu_.switchRow({"invincible", "Invincible (admin)", "Aucun dégât, une chute ramène au sol", "admin", kGreen, "pause.invincible"}, on, true))
            game_.setInvincible(!on);
    }
}

void PauseScene::drawMapTab() {
    UIContext& ui = g_.ui;
    GameWorld* world = game_.world();
    if (!world) return;
    const float u = ui.scale();
    const Rect area = menu_.take(menu_.room());
    if (area.empty()) return;
    // From the bottom up: the line under the map, the legend (measured, wrapped: each entry keeps its marker and its
    // words together), the map in the rest.
    struct Entry {
        Color c;
        int shape;  // 0 dot, 1 square, 2 diamond, 3 flag, 4 ring, 5 triangle, 6 chest, 7 key, 8 known from a map
        const char* text;
    };
    std::vector<Entry> entries = {{ui.theme().accent, 4, "Vous"},
                                  {ui.theme().success, 3, "Point de passage"},
                                  {Color{255, 206, 84, 255}, 1, "Sortie"},
                                  {Color{190, 110, 255, 255}, 2, "Pouvoir à reprendre"},
                                  {Color{255, 230, 120, 255}, 0, "Objet au sol"}};
    // 2.192: a bag waits where the last life was lost.
    if (const outremonde::Partie* p = game_.outremondePartie(); p && !p->etat.chutes.empty()) entries.push_back({Color{255, 112, 92, 255}, 5, "Ton sac"});
    if (game_.outremondePartie()) {  // 2.193: a chest and its key share one colour (bronze here, silver or crystal too)
        entries.push_back({mapKeyColor("clebronze"), 6, "Coffre fermé"});
        entries.push_back({mapKeyColor("clebronze"), 7, "Clé"});
    }
    // A region's map read: its rooms she has not been to yet are darker.
    if (game_.outremondePartie() && game_.explored().anyKnownOnly()) entries.push_back({Color{150, 160, 180, 255}, 8, "Vue sur une carte"});
    const float lfs = readable(ui, 16.5f);
    const float lineH = std::max(27.0f * u, ui.text().measure("0", FontFace::Body, ui.s(lfs)).y + 6.0f * u), marker = 16.0f * u;
    std::vector<std::pair<float, float>> pos;
    float lx = 0.0f;
    int lines = 1;
    for (const Entry& e : entries) {
        const float ew = marker + 8.0f * u + ui.text().measure(e.text, FontFace::Body, ui.s(lfs)).x;
        if (lx > 0.0f && lx + ew > area.w) {
            lx = 0.0f;
            ++lines;
        }
        pos.push_back({lx, static_cast<float>(lines - 1)});
        lx += ew + 22.0f * u;
    }
    const float hintH = lineH;
    const float legendTop = area.bottom() - hintH - 6.0f * u - lines * lineH;
    for (size_t i = 0; i < pos.size(); ++i) {
        const Entry& e = entries[i];
        const Vec2 m{area.x + pos[i].first + marker * 0.5f, legendTop + pos[i].second * lineH + lineH * 0.5f};
        Renderer& r = ui.r();
        const float s = marker * 0.32f;
        if (e.shape == 4) r.drawRing(m, s * 1.6f, 2.0f, e.c);
        else if (e.shape == 0) r.fillCircle(m, s * 1.2f, e.c);
        else if (e.shape == 1) r.fillRect({m.x - s * 1.2f, m.y - s * 1.2f, s * 2.4f, s * 2.4f}, e.c);
        else if (e.shape == 2) {
            r.fillTriangle({m.x, m.y - s * 1.6f}, {m.x + s * 1.6f, m.y}, {m.x - s * 1.6f, m.y}, e.c);
            r.fillTriangle({m.x - s * 1.6f, m.y}, {m.x + s * 1.6f, m.y}, {m.x, m.y + s * 1.6f}, e.c);
        } else if (e.shape == 5) r.fillTriangle({m.x - s * 1.6f, m.y - s * 1.3f}, {m.x + s * 1.6f, m.y - s * 1.3f}, {m.x, m.y + s * 1.6f}, e.c);
        else if (e.shape == 8) {  // a piece of map under its veil, framed
            const Rect q{m.x - s * 1.4f, m.y - s * 1.4f, s * 2.8f, s * 2.8f};
            r.fillRect(q, e.c);
            r.fillRect(q, kMapKnownVeil);
            r.drawRect(q, e.c, 1.0f);
        } else if (e.shape == 6) drawMapChest(r, m, marker * 0.22f, e.c);
        else if (e.shape == 7) drawMapKey(r, m, marker * 0.22f, e.c);
        else r.fillRect({m.x - s, m.y - s * 1.5f, s * 2, s * 3}, e.c);
        ui.label(e.text, {area.x + pos[i].first + marker + 8.0f * u, m.y}, lfs, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
    {
        // What the map shows, and how to scroll it when it is wider than its frame.
        const outremonde::Partie* om = game_.outremondePartie();
        const std::string hint = om && !om->etat.cartes.empty()
                                     ? (mapPannable_ ? "Ce que tu as exploré, et les régions dont tu as lu la carte · glisser, molette ou ← → pour la faire défiler"
                                                     : "Ce que tu as exploré, et les régions dont tu as lu la carte")
                                     : (mapPannable_ ? "Seulement ce que vous avez déjà exploré · glisser, molette ou ← → pour la faire défiler"
                                                     : "Seulement ce que vous avez déjà exploré");
        const float f = ui.fitFont(hint, FontFace::Body, lfs, area.w, 0.85f);
        ui.label(ui.elide(hint, FontFace::Body, f, area.w), {area.x, area.bottom() - hintH * 0.5f}, f, ui.theme().textDim, Align::Left, FontFace::Body,
                 VAlign::Middle);
    }
    const Rect mapArea{area.x, area.y, area.w, legendTop - 9.0f * u - area.y};
    if (mapArea.h < 40.0f * u) return;
    const PauseMapView v = drawPauseMap(ui, *world, game_.explored(), mapArea,
                                        [this](const Rect& dst, const Rect& win, const Rect& box, float scale) { game_.renderMapView(dst, win, box, scale); }, mapPan_);
    mapPannable_ = v.maxPan > v.minPan;
    if (!mapPannable_) return;
    InputManager& in = g_.app.input();
    const float step = 220.0f / std::max(0.01f, v.scale) * u;
    if (ui.acceptsInput() && ui.mouseOver(v.dst)) {
        if (in.mouseDown(SDL_BUTTON_LEFT)) mapPan_ -= in.mouseDelta().x / v.scale;
        if (in.wheel() != 0.0f) mapPan_ -= in.wheel() * step * 0.5f;
    }
    // ← → held (titan 13: not a direction held since the pause opened).
    mapPan_ += menu_.panAxis() * step * 2.0f * g_.app.frameTime() / 1000.0f;
    mapPan_ = std::clamp(mapPan_, v.minPan, v.maxPan);
}

void PauseScene::drawSettingsTab() {
    const bool ghosts = game_.hasGhosts();
    // « Touches de ce niveau » (2.31): when the level has powers used with a key of their own.
    const bool keys = !game_.powerKeys().powers.empty();
    const bool ghostOptions = ghosts && !game_.sectionTraining();  // a section training has them in « Segment »
    std::vector<EnemyDefinition> mounts = mountDefs(game_.world());
    menu_.reserveRows(1 + (ghosts ? 1 : 0) + (ghostOptions ? 1 : 0) + (keys ? 1 : 0) + (mounts.empty() ? 0 : 1) + 2);
    {
        // « Mode concentré »: the reduced HUD (also T / Partage in game). Its « › » (→ on the row, or a click) opens the
        // HUD editor on its « Mode concentré » tab, where the elements it keeps are chosen.
        bool hud = false;
        const bool on = g_.settings.gameplay.focusMode;
        const bool toggled = menu_.switchRow({"focus", "Mode concentré", "HUD réduit à l'essentiel · → pour le personnaliser", "stats", kCyan}, on, false, &hud);
        if (hud) {
            resumeFocus_ = "pause/focus";  // back on this row afterwards, its switch as the editor left it
            g_.app.pushScene(makeHudEditor(g_, g_.settings.gameplay, 1));
        } else if (toggled) {
            g_.settings.gameplay.focusMode = !on;
            g_.saveSettings();
        }
    }
    if (ghosts) {
        // 2.113: kept (« Afficher les fantômes »): the next attempts and runs start as left here.
        const bool on = game_.ghostsVisible();
        if (menu_.switchRow({"ghostsvisible", "Fantômes visibles", "Votre choix est gardé pour les prochaines parties", "coop", kViolet}, on))
            game_.setGhostsVisible(!on);
    }
    if (ghostOptions && menu_.row({"ghosts", "Fantômes", "Opacité, noms, écarts et couleurs", "coop", kViolet})) {
        resumeFocus_ = "pause/ghosts";
        g_.app.pushScene(makeGhostOptions(g_, &game_));
    }
    if (keys && menu_.row({"levelkeys", "Touches de ce niveau", "Chaque pouvoir garde sa touche dans ce niveau", "settings", kCyan, "pause.level_keys"})) {
        resumeFocus_ = "pause/levelkeys";
        g_.app.pushScene(makeLevelPowerKeys(g_, game_.powerKeyLevel(), game_.powerKeyExtra(), game_.carriedPowers()));
    }
    if (!mounts.empty() && menu_.row({"mountguide", "Guide de la monture", "Ses attaques, ses touches et son déplacement", "achievements", kViolet})) {
        resumeFocus_ = "pause/mountguide";
        g_.app.pushScene(makeMountGuide(g_, std::move(mounts)));
    }
    // « NOUVEAU » on the guide when cards of it changed (2.25), on the settings (menu.settings).
    if (menu_.row({"guide", "Guide des pouvoirs", "Chaque pouvoir expliqué, avec sa démonstration", "achievements", kViolet, "powers.guide"})) {
        resumeFocus_ = "pause/guide";
        g_.app.pushScene(makePowerGuide(g_));
    }
    if (menu_.row({"settings", "Tous les paramètres", "Graphismes, audio, clavier, manette, jeu", "settings", kCyan, "menu.settings"})) {
        resumeFocus_ = "pause/settings";
        g_.app.pushScene(makeSettingsScene(g_, true));
    }
}

}  // namespace cosmic
