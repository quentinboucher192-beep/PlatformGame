#pragma once
// 2.146 (docs/COOP.md § 18, « Le salon d'attente »): a player's Nova on its card of the coop lobby — it walks, jumps
// (a double jump), crouches and spins on a small platform; the player of this computer moves theirs, the others' come
// from the relay (POSE). Display only: never a step of a game, nothing of the simulation.

#include <cstdint>

namespace cosmic {

class LobbyNova {
public:
    /// Where it stands on its platform: -1 (left end) .. 1 (right end), and its height above it, in its own heights.
    float x = 0.0f;
    float y = 0.0f;
    bool left = false;
    bool crouched = false;

    /// This computer's player (each frame): `move` -1..1, `jump` / `spin` pressed this frame, `crouch` held.
    void control(float move, bool jump, bool crouch, bool spin);
    /// Another seat's POSE (from the relay: bounded here, never trusted).
    void remote(uint8_t flags, int8_t px, uint8_t event);
    /// `ceiling`: the most its feet may rise (in its heights), the card's room over the platform.
    void update(float dt, float ceiling);
    /// A whole turn on itself (its player said « Prêt », or pressed its key).
    void spin();

    bool airborne() const { return y > 0.0f || vy_ > 0.0f; }
    bool spinning() const { return spin_ > 0.0f; }
    /// How far the turn is: 0 .. 1 (0 when not spinning).
    float spinPhase() const { return spin_ > 0.0f ? 1.0f - spin_ / kSpinTime : 0.0f; }
    bool walking() const { return walking_; }
    /// Jumps since it left the platform (2: the double jump).
    int jumps() const { return jumps_; }
    /// The clip to show: idle, run, jump, double_jump, fall, crouch.
    const char* clip() const;

    /// What this computer's Nova tells the others now, if anything changed enough (or an event happened), at most
    /// kSendEvery apart (events at once).
    bool poseToSend(float now, uint8_t& flags, int8_t& px, uint8_t& event);
    /// Seconds since its last move (a remote one: since its last POSE that moved it).
    float idleFor(float now) const { return now - movedAt_; }
    void touch(float now) { movedAt_ = now; }

    static constexpr float kWalkSpeed = 1.15f;  // platform half-widths per second
    static constexpr float kJumpSpeed = 2.7f;   // its heights per second
    static constexpr float kGravity = 7.5f;
    static constexpr float kSpinTime = 0.55f;
    static constexpr float kSendEvery = 0.08f;

private:
    float vy_ = 0.0f;
    float move_ = 0.0f;
    float target_ = 0.0f;
    bool remote_ = false;
    bool walking_ = false;
    int jumps_ = 0;
    float spin_ = 0.0f;
    uint8_t pending_ = 0;  // the event not sent yet (kPoseJump, kPoseSpin)
    uint8_t sentFlags_ = 0;
    int8_t sentX_ = 0;
    float sentAt_ = -1.0f;
    float movedAt_ = -100.0f;  // never moved: « idle » from the start
    void jump();
};

}  // namespace cosmic
