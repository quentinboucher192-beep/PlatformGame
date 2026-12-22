#pragma once

// L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova »): what the screen shows of Nova's forms — the badge of
// the form she is in, and the wheel while it is open — and what the mouse asks of them. Nothing here changes a form:
// the wheel is the simulation's (Player::stepFormes), driven by the frame's Form bit and its directions. The mouse only
// writes those into the frames that follow (frame()): Form held while the wheel is kept open, then the direction of
// the form clicked and Form let go. A visit replayed from its frames takes the same forms.

#include <vector>

#include "engine/input/InputManager.h"
#include "game/gameplay/InputFrame.h"
#include "game/outremonde/Formes.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

class Player;
class ResourceManager;

class FormesHud {
public:
    /// The sheets of the forms the game can play (animations/nova_<id>.json), for the player and for the wheel.
    static outremonde::FormeSheets loadSheets(ResourceManager& res);
    void setSheets(const outremonde::FormeSheets& s) { sheets_ = s; }

    /// This step's frame: the Form key of `in`, and what the mouse asked (see above).
    InputFrame frame(InputFrame f, const PlayerInput& in, const Player& p);
    /// Drops what the mouse asked (the scene left, a pause).
    void reset() { sticky_ = false, mute_ = false, phase_ = Phase::None; }

    /// The badge (once a form is owned) and the wheel (while it is open); the mouse on them. `taken`: what the HUD
    /// drew this frame, which the badge keeps off. `allowed`: the game is being played (no pause, no cinematic).
    void draw(UIContext& ui, const Player& p, const std::vector<Rect>& taken, bool allowed);
    /// Where the badge was drawn (empty: not drawn).
    const Rect& badge() const { return badge_; }
    bool wheelShown() const { return wheelShown_; }

    /// The wheel's places on a screen of this size (tests: nothing overlaps, everything fits).
    struct Layout {
        Rect panel, title, name, opens, limit, keys;
        Vec2 centre;
        float cell = 0.0f;                               // radius of a form's disc
        std::array<Vec2, outremonde::kFormes> at{};      // centre of each form's disc (Nova: the wheel's centre)
        float titleFont = 0.0f, nameFont = 0.0f;
        Rect sheet;         // the papyrus between its two rollers (the rollers span the panel)
        float zoom = 1.0f;  // screen pixels for one of the scroll's
    };
    static Layout layout(UIContext& ui, outremonde::Forme shown, bool owned, const std::string& keysText);
    /// The texts of the wheel's lower panel for a form (`owned` false: what is still to win).
    static std::string nameOf(outremonde::Forme f, bool owned);
    static std::string opensOf(outremonde::Forme f, bool owned);
    static std::string limitOf(outremonde::Forme f, bool owned);

private:
    enum class Phase { None, Point, Release };
    void drawForme(UIContext& ui, outremonde::Forme f, Vec2 c, float radius, bool owned, bool lit, float alpha);
    outremonde::FormeSheets sheets_{};
    bool sticky_ = false;  // the mouse keeps the wheel open (Form held in the frames)
    bool mute_ = false;    // the key is ignored until it is let go
    Phase phase_ = Phase::None;
    outremonde::Forme pick_ = outremonde::Forme::Nova;  // the form clicked
    Rect badge_;
    bool wheelShown_ = false;
    float time_ = 0.0f;
};

}  // namespace cosmic
