#pragma once

#include <cstdint>

#include "engine/core/Scene.h"
#include "engine/input/InputTypes.h"

namespace cosmic {

class GameServices;
class GameWorld;
struct PowerKeyMap;

/// 2.75: what asks the choice (a level, GameScene; a raid's armory, RaidGameScene; a team, CoopGameScene): its
/// world, the power keys shown, and where the answer goes (the next input frame of the player offered).
class PowerChoiceHost {
public:
    virtual ~PowerChoiceHost() = default;
    virtual GameWorld* world() = 0;
    virtual const PowerKeyMap& powerKeys() const = 0;
    virtual void answerPowerOffer(uint8_t choice) = 0;
    /// 2.95: the AI plays this player's seat (a raid test, the administrator AFK): it answers the offer
    /// itself, through its frame; the window closes (it never waits for a choice nobody gives).
    virtual bool offerAnsweredByAi() const { return false; }
    /// The player of the team whose offer this window answers (GameWorld::powerOfferFor); -1 (alone): the
    /// world's offer (GameWorld::powerOffer).
    virtual int offerSeat() const { return -1; }
    /// Rules of cooperation 5 (a team, a raid): the world goes on for the others while this player chooses, set
    /// aside: the scene below keeps stepping (its frames sent, the game drawn) and the window says so.
    virtual bool worldGoesOn() const { return false; }
    /// One PC with several players: what the pad of the player offered pressed this frame, the only device that
    /// drives the window then (true; the keyboard, the mouse and the other pads do nothing in it). False: the
    /// menus' usual input.
    struct PadNav {
        bool prev = false, next = false, confirm = false, back = false;
        GamepadStyle style = GamepadStyle::Xbox;  // its glyphs
    };
    virtual bool padDriven(PadNav& /*nav*/) { return false; }
};

/// Shown over the level when a power tablet is touched with every power slot taken: the
/// player replaces one of the carried powers (the new one takes its slot; each power keeps
/// its own key, 2.31) or leaves the new one on its tablet. Each card shows the power's key, or
/// — dashed gold frame — the move or « passif » of a power that has none. Alone, the game
/// waits meanwhile; in a team of the rules of cooperation 5 (and a raid) only this player waits,
/// set aside, the others play on. The answer goes into the next input frame, so the replay of the
/// run contains it. The same window everywhere (solo, cooperation, raids).
class PowerChoiceScene : public Scene {
public:
    PowerChoiceScene(GameServices& g, PowerChoiceHost& game) : g_(g), game_(game) {}
    void onEnter() override;
    void onExit() override;
    void update(float dt) override { t_ += dt; }
    void render(float alpha) override;
    bool isOverlay() const override { return true; }
    /// Rules of cooperation 5: the game under it goes on (PowerChoiceHost::worldGoesOn).
    bool updatesSceneBelow() const override { return game_.worldGoesOn(); }

    /// The footers of the window (tests: measured, translated).
    static const char* waitText();
    static const char* goesOnText();

private:
    void answer(uint8_t choice);

    GameServices& g_;
    PowerChoiceHost& game_;
    float t_ = 0.0f;
    bool answered_ = false;
    int padIndex_ = -1;  // driven by one player's pad: the card it is on (the powers, then « Laisser … ici »)
};

}  // namespace cosmic
