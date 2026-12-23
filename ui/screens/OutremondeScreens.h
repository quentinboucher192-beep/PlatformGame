#pragma once

// L'Outremonde, étape 2 (docs/OUTREMONDE.md « Vies et objets »): its screens — the bag, a tab of the pause, and a shop.
// Nothing here changes the visit by itself: every choice is an order given to the game (GameScene::outremondeOrder),
// which reaches the world through an input of the visit (InputFrame::command).

#include <memory>
#include <string>

#include "engine/core/Math.h"
#include "engine/core/Scene.h"
#include "engine/rendering/Text.h"

namespace cosmic {

namespace outremonde {
class Catalogue;
struct Pile;
}  // namespace outremonde
class UIContext;

class GameServices;
class GameScene;
class PauseMenu;

/// What the pause keeps of the bag while it is open.
struct OutremondeSacVue {
    int col = 0;      // the column the keys are on, in the row that has the focus
    int choisi = 0;   // the slot described under the grid
    int tenu = -1;    // the slot picked up, waiting for where it goes (-1: none)
    int avis = -1;    // Partie::avisCompte() when the tab was first drawn: only a newer notice is shown
    bool armure = false;  // the row « Armure » was chosen: the pause opens its panel (makeOutremondeArmure)
};

/// The name of the tab (PauseScene::tabs).
inline constexpr const char* kOutremondeSacTab = "Sac";
/// The tab « Sac » of the pause, in the room left of the tab. True when the pause has to close (the object used takes
/// Nova elsewhere: a stone of return).
bool drawOutremondeSac(GameServices& g, GameScene& game, PauseMenu& menu, OutremondeSacVue& vue);

/// The pieces these screens are drawn with, for the other screens of this world (étape 4: ui/screens/OutremondeBase.cpp):
/// a slot of a container (its frame, the object's icon, how many), one line fitted then shortened to `room` pixels
/// (its middle at `pos.y`), a button whose label is fitted to it (true when pressed while enabled).
void outremondeCase(UIContext& ui, const outremonde::Catalogue& cat, const outremonde::Pile& pile, const Rect& r, bool choisi, bool tenu, bool rapide,
                    float time);
void outremondeLigne(UIContext& ui, const std::string& t, Vec2 pos, float size, float room, Color c, FontFace face = FontFace::Body, Align a = Align::Left);
bool outremondeBouton(UIContext& ui, const std::string& id, const Rect& r, const std::string& text, bool enabled, float size);

/// A shop of the catalogue (its place in Catalogue::boutiques), over the game: the world waits under it.
std::unique_ptr<Scene> makeOutremondeBoutique(GameServices& g, GameScene& game, int boutique);

}  // namespace cosmic
