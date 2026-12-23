#pragma once

// L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova »): what the screen shows of Nova's forms — the badge of
// the form she is in, and the wheel while it is open — and what the mouse asks of them. Nothing here changes a form:
// the wheel is the simulation's (Player::stepFormes), driven by the frame's Form bit and its directions. The mouse only
// writes those into the frames that follow (frame()): Form held while the wheel is kept open, the direction of the
// form under the pointer or clicked (Form pressed again for its centre), and Form let go once the simulation's own
// state shows that form pointed — never sooner: a step the world did not play (an impact's stop) loses nothing.
// A visit replayed from its frames takes the same forms.

#include <memory>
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
    /// The sheets to draw, and the parchment loadSheets just read: held here for as long as this HUD draws it.
    void setSheets(const outremonde::FormeSheets& s);

    /// This step's frame: the Form key of `in`, and what the mouse asked (see above).
    InputFrame frame(InputFrame f, const PlayerInput& in, const Player& p);
    /// Drops what the mouse asked (the scene left).
    void reset() { sticky_ = opened_ = mute_ = tap_ = keysAimed_ = false, phase_ = Phase::None, hover_ = -1; }
    /// The game stops being played under an open wheel (a pause, another screen): it closes on the form she is in
    /// when the game goes on — written in the frames, as everything else.
    void interrupt(const Player& p);

    /// The badge (once a form is owned) and the wheel (while it is open); the mouse on them. `taken`: what the HUD
    /// drew this frame, which the badge keeps off. `allowed`: the game is being played (no pause, no cinematic).
    /// `badgeShown`: false in « Mode concentré » and during a film (the wheel still opens with its command).
    void draw(UIContext& ui, const Player& p, const std::vector<Rect>& taken, bool allowed, bool badgeShown = true);
    /// Where the badge was drawn (empty: not drawn).
    const Rect& badge() const { return badge_; }
    bool wheelShown() const { return wheelShown_; }
    /// The sizes of its small texts (the last line, the badge's second) and of its running texts, in the interface's
    /// units: never under 11.5 px on screen, whatever the window.
    static float petit(const UIContext& ui);
    static float courant(const UIContext& ui);
    /// The parchment's texture as loaded by the last loadSheets, while a HUD or the resources hold it (tests: the one
    /// of the Application that plays).
    static const Texture* scrollTexture();
    /// The wheel's parchment as drawn at the last frame (empty: closed).
    const Rect& panel() const { return panel_; }
    /// The mouse's pointer is to be seen: the wheel is open, or the mouse just moved and a form is owned (the
    /// badge and the wheel are aimed with it; a visit hides it otherwise).
    bool pointerWanted() const { return wheelShown_ || pointer_ > 0.0f; }
    /// What the mouse asks (draw() calls them; nothing changes but the frames that follow).
    /// A click on the badge: opens the wheel and keeps it open, or closes it as it was; where the wheel cannot open
    /// (in the saddle, during a blow) nothing is armed and the simulation shows its refusal.
    void askBadge(const Player& p);
    /// A click on a form of the open wheel (Nova: its centre): closed on it, if she owns it.
    void askForme(const Player& p, outremonde::Forme f);
    /// A click outside the wheel the badge opened: closed as it was.
    void askOutside(const Player& p);
    /// The disc under the pointer (-1: none): pointed in the frames while the wheel is open.
    void setHover(int forme) { hover_ = forme; }
    /// The mouse moved (draw() tells it): its pointer counts again after a direction pointed.
    void mouseMoved() { keysAimed_ = false; }
    /// The mouse holds the wheel open, or is closing it.
    bool mouseHolds() const { return sticky_ || phase_ != Phase::None; }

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
    /// Its last line: how to take a form with the command (`byMouse` false) or with the mouse (the wheel the badge opened).
    static std::string keysOf(const InputManager& in, bool byMouse);

private:
    enum class Phase { None, Point };
    void drawForme(UIContext& ui, outremonde::Forme f, Vec2 c, float radius, bool owned, bool lit, float alpha);
    void close(outremonde::Forme on);  // the wheel closed on `on`, through the frames
    outremonde::FormeSheets sheets_{};
    bool sticky_ = false;  // the mouse keeps the wheel open (Form held in the frames)
    bool opened_ = false;  // … and the simulation has opened it since
    bool mute_ = false;    // the key is ignored until it is let go
    bool tap_ = false;     // Form pressed alone in the next frame: the simulation shows its refusal
    Phase phase_ = Phase::None;
    outremonde::Forme pick_ = outremonde::Forme::Nova;  // the form to close on
    int wait_ = 0;         // steps since it was asked (given up after a second)
    int hover_ = -1;       // the disc under the pointer at the last frame drawn
    outremonde::Forme aim_ = outremonde::Forme::Nova;  // where the directions pointed at the last step (display)
    bool keysAimed_ = false;  // a direction pointed since the wheel opened: the pointer counts again once the mouse moves
    std::shared_ptr<Texture> scrollTex_;  // the parchment (the static only knows where it is, never owns it)
    Rect badge_;
    Rect panel_;
    bool wheelShown_ = false;
    float time_ = 0.0f;
    float pointer_ = 0.0f;  // s left of the pointer shown after a move of the mouse
    bool pointerSeen_ = false;
    Vec2 lastMouse_{};
};

}  // namespace cosmic
