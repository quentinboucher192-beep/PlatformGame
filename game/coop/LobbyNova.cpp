#include "game/coop/LobbyNova.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "game/coop/CoopProtocol.h"

namespace cosmic {

using namespace coopnet;

void LobbyNova::jump() {
    if (!airborne()) jumps_ = 0;
    if (jumps_ >= 2) return;  // the double jump was the last one
    ++jumps_;
    vy_ = kJumpSpeed * (jumps_ == 2 ? 0.85f : 1.0f);
    crouched = false;
}

void LobbyNova::spin() { spin_ = kSpinTime; }

void LobbyNova::control(float move, bool jumpNow, bool crouch, bool spinNow) {
    remote_ = false;
    move_ = std::clamp(move, -1.0f, 1.0f);
    crouched = crouch && !airborne();
    if (crouched) move_ = 0.0f;
    if (jumpNow) {
        jump();
        pending_ = kPoseJump;
    }
    if (spinNow) {
        spin();
        pending_ = kPoseSpin;
    }
}

void LobbyNova::remote(uint8_t flags, int8_t px, uint8_t event) {
    remote_ = true;
    target_ = std::clamp(static_cast<float>(px) / 100.0f, -1.0f, 1.0f);
    left = (flags & kPoseLeft) != 0;
    crouched = (flags & kPoseCrouch) != 0 && !airborne();
    if (event == kPoseJump) jump();
    else if (event == kPoseSpin) spin();
}

void LobbyNova::update(float dt, float ceiling) {
    dt = std::clamp(dt, 0.0f, 0.1f);
    if (remote_) {
        // Towards where its player put it, at its walking pace (a late POSE never teleports it).
        const float d = target_ - x;
        const float step = kWalkSpeed * dt;
        walking_ = std::fabs(d) > 0.01f;
        x = std::fabs(d) <= step ? target_ : x + (d > 0.0f ? step : -step);
    } else {
        walking_ = std::fabs(move_) > 0.15f;
        if (walking_) left = move_ < 0.0f;
        x = std::clamp(x + move_ * kWalkSpeed * dt, -1.0f, 1.0f);
    }
    if (airborne()) {
        vy_ -= kGravity * dt;
        y += vy_ * dt;
        const float top = std::max(0.0f, ceiling);
        if (y > top) {  // the card's top: it bumps and falls back
            y = top;
            vy_ = std::min(vy_, 0.0f);
        }
        if (y <= 0.0f) {
            y = 0.0f;
            vy_ = 0.0f;
            jumps_ = 0;
        }
    }
    if (spin_ > 0.0f) spin_ = std::max(0.0f, spin_ - dt);
}

const char* LobbyNova::clip() const {
    if (airborne()) return vy_ > 0.0f ? (jumps_ >= 2 ? "double_jump" : "jump") : "fall";
    if (crouched) return "crouch";
    return walking_ ? "run" : "idle";
}

bool LobbyNova::poseToSend(float now, uint8_t& flags, int8_t& px, uint8_t& event) {
    flags = static_cast<uint8_t>((crouched ? kPoseCrouch : 0) | (left ? kPoseLeft : 0));
    px = static_cast<int8_t>(std::lround(std::clamp(x, -1.0f, 1.0f) * 100.0f));
    event = pending_;
    const bool changed = flags != sentFlags_ || std::abs(px - sentX_) >= 3 || (px != sentX_ && !walking_);
    if (event == 0 && (!changed || (sentAt_ >= 0.0f && now - sentAt_ < kSendEvery))) return false;
    pending_ = 0;
    sentFlags_ = flags;
    sentX_ = px;
    sentAt_ = now;
    movedAt_ = now;
    return true;
}

}  // namespace cosmic
