#pragma once

#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "engine/core/Scene.h"
#include "game/achievements/Achievements.h"
#include "ui/screens/OutremondePouvoirs.h"
#include "ui/screens/OutremondeScreens.h"
#include "ui/screens/PauseMenu.h"

namespace cosmic {

class GameServices;
class GameScene;
class UIContext;

/// The solo pause (2.113: the redesigned menu, ui/screens/PauseMenu.h): REPRENDRE, RECOMMENCER (in a section
/// training: « Segment » or « Startpos »), QUITTER (its label and its confirmation as each mode had them); the tabs
/// « Partie » (or « Segment » in a section training), « Carte », « Réglages ».
class PauseScene : public Scene {
public:
    PauseScene(GameServices& g, GameScene& game) : g_(g), game_(game) {}
    void onEnter() override;
    void onExit() override;
    /// Back from a screen opened over it (Succès…): the focus goes back to where it was.
    void onResume() override;
    void handleEvent(const SDL_Event& e) override;
    void update(float dt) override;
    void render(float alpha) override;
    bool isOverlay() const override { return true; }

    /// The tabs of this run, in order (their French labels): tests and the documentation.
    std::vector<std::string> tabs() const;
    const PauseMenu& menu() const { return menu_; }
    const OutremondeBestiaireVue& bestiaire() const { return omBest_; }  // tests

private:
    void drawRunTab();       // « Partie »: the run's numbers, the route, « Succès suivis »
    void drawSegmentTab();   // « Segment » (a section training): the segment, its attempts, its tools
    void drawMapTab();       // « Carte »: what was explored
    void drawSettingsTab();  // « Réglages »
    void drawBestiaireTab(); // « Bestiaire » (L'Outremonde)
    void drawRoute();
    /// « Succès suivis »: the achievements followed, measured into what the tab has left.
    void drawTracked();
    /// The StartPos a « Startpos » restart starts from (the one in use, else the first usable), 0 when none.
    int startPosChoice() const;

    GameServices& g_;
    GameScene& game_;
    float t_ = 0.0f;
    PauseMenu menu_;
    OutremondeSacVue omSac_;     // 2.192: the tab « Sac » of L'Outremonde
    OutremondePouvoirsVue omPouvoirs_;  // the tab « Pouvoirs » of L'Outremonde
    OutremondeBestiaireVue omBest_;  // the tab « Bestiaire » of L'Outremonde (no tab when its list is empty)
    bool omCarte_ = false, omPartait_ = false;  // the large map is open over the pause; the visit was leaving already
    bool omLeave_ = false;       // … whose object used takes Nova elsewhere: the pause closes
    int restartChoice_ = 0;      // a section training: 0 « Segment », 1 « Startpos »
    float mapPan_ = 0.0f;        // world units the map was scrolled by
    bool mapPannable_ = false;   // the map was wider than its frame (its hint)
    bool keysOpened_ = false;    // automated screenshots: « Touches de ce niveau » opened once
    std::string resumeFocus_;    // the focus to give back when a screen opened over it closes
    // The achievements' counters with this run's progress, and what their conditions read.
    AchievementStats liveStats_;
    AchievementInputs achInputs_;
};

}  // namespace cosmic
