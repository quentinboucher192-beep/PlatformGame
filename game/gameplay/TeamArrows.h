#pragma once

// 2.131: the arrows toward the teammates out of view (docs/COOP.md « Les flèches vers les coéquipiers »): a team on one
// PC, online or on the local network (Hud::drawTeamLabels), and the raids (RaidGameScene). One arrow per teammate on
// the screen's border, turned toward it and tinted in its colour (assets/ui/teammate_arrow.png,
// tools/assetgen/teammate_arrow.py), its name and distance beside it; a teammate down has the ghostly arrow with the
// revival's cross, pulsing, toward its soul. Placed by EnemyArrows::layout: never under the HUD nor another arrow nor
// a label (slid along the border; no room for the label: the arrow alone; no room at all: not shown). Display only:
// Paramètres › Jeu › « Flèches vers les coéquipiers ».

#include <string>
#include <vector>

#include "engine/rendering/Renderer.h"
#include "game/gameplay/EnemyArrows.h"

namespace cosmic {

class GameWorld;
class ResourceManager;
class UIContext;

namespace TeamArrows {

constexpr const char* kTexture = "ui/teammate_arrow.png";
/// The sheet's cells (128 px squares in a row): a teammate in play, a teammate down, the revival's cross.
enum Cell { Ally = 0, Soul = 1, Cross = 2 };

struct Mate {
    int seat = -1;
    Rect box;           // screen pixels: the teammate's body, or its soul
    Color color;        // the arrow's tint
    std::string label;  // « Lyra · 42 m », « Lyra à terre · 42 m » (French: translated when drawn)
    bool down = false;  // its soul: the ghostly arrow with the cross, pulsing
};

/// « Lyra · 42 m », « Lyra à terre · 42 m » (16 px a metre); without the distance when `pixels` < 0.
std::string label(const std::string& name, bool down, float pixels);

/// The teammates of `w` that `view` does not show (`screen`: the whole screen): each player in play or choosing a
/// power (its body; hidden: none), each player down (its soul), but `self` while in play (-1: none; down, its own soul
/// is pointed at too). Their distance from `self` (its soul when down), else from the view's centre. `names` and
/// `colors` by seat (missing: « Joueur N », white). 2.192: none for a teammate in play that is too far, out of `reach`
/// (screen pixels; null: any distance — EnemyArrows::around for the setting); a teammate down keeps its arrow at any
/// distance: its soul has to be found to be revived.
std::vector<Mate> gather(GameWorld& w, const WorldView& view, const Rect& screen, int self, const std::vector<std::string>& names,
                         const std::vector<Color>& colors, const Rect* reach = nullptr);

/// Draws an arrow per mate out of `l.screen` (a mate on it, even partly: none), in order, each never under `l.keepOut`
/// nor under those drawn before it; `areas` (may be null) gets what each covers (arrow and label). `time`: seconds (the
/// pulse of a soul's arrow).
void draw(UIContext& ui, ResourceManager& res, EnemyArrows::Layout l, const std::vector<Mate>& mates, float time, std::vector<Rect>* areas);

}  // namespace TeamArrows

}  // namespace cosmic
