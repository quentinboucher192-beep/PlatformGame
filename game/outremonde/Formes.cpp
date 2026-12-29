#include "game/outremonde/Formes.h"

#include <algorithm>
#include <cmath>

#include "game/gameplay/GameWorld.h"
#include "game/player/Player.h"

namespace cosmic::outremonde {

namespace {

constexpr float kDiag = 0.70710678f;

// The order of the enum (the wheel, clockwise from the top). Texts: the validated mock-up's (table FM).
const FormeInfo kInfos[kFormes] = {
    {"nova", "Nova", "Elle-même : ses pouvoirs, son attaque, son saut.", "", "", true, {0, 0}, true, true, true, 1},
    {"mini", "Mini", "Passe dans les tuyaux et les fissures d'une case, marche sur les fils.", "Saute moins haut ; un coup lui coûte 2 cœurs.",
     "L'Aïeule-Racine", true, {0, -1}, true, true, true, 2},
    {"foreuse", "Foreuse", "Creuse la terre meuble et le sable : ouvre les salles enterrées.", "Lente hors de la terre, ne saute pas.",
     "Le Ver des conduits", true, {1, 0}, false, false, true, 1},
    {"boule", "Boule", "Roule très vite, monte les pentes et les loopings, rebondit sur les murs.", "N'attaque pas, ne s'arrête pas net.",
     "La Reine des sables", true, {0, 1}, true, false, true, 1},
    {"geante", "Géante", "Brise les murs et sols fissurés en marchant, écrase les petits ennemis, ouvre les barrages.",
     "Lente, saute peu, ne passe pas les passages étroits.", "Le Fondeur", true, {-1, 0}, true, true, false, 1},
    {"poisson", "Poisson", "Nage vite sous l'eau, sans limite d'air, remonte les courants.", "Hors de l'eau, ne fait que de petits bonds.",
     "Le Léviathan pâle", true, {kDiag, -kDiag}, true, false, true, 1},
    {"ressort", "Ressort", "Charge un très grand saut, rebondit de mur en mur.", "Ne court pas : avance par bonds.", "L'Horloge sans aiguilles", true,
     {kDiag, kDiag}, true, false, true, 1},
    {"ombre", "Ombre", "Traverse les grilles et les rideaux, les ennemis ne la voient pas quand elle avance lentement.",
     "Ne ramasse rien, n'ouvre pas les coffres, fond à la lumière.", "Le Jardinier renversé", true, {-kDiag, kDiag}, true, false, true, 1},
    {"helico", "Hélicoptère géant", "Vole lentement vers le haut, emporte une caisse au crochet, souffle les nuages de poussière.",
     "Rotor limité (barre d'endurance), ne peut pas attaquer.",
     "Le Berger des lunes", true, {-kDiag, -kDiag}, true, false, true, 1},
};

}  // namespace

uint16_t formesJouables() {
    uint16_t bits = 0;
    for (int i = 1; i < kFormes; ++i)
        if (kInfos[i].ready) bits |= formeBit(static_cast<Forme>(i));
    return bits;
}

const FormeInfo& formeInfo(Forme f) {
    const int i = static_cast<int>(f);
    return kInfos[i >= 0 && i < kFormes ? i : 0];
}

Forme formeFromId(const std::string& id) {
    for (int i = 0; i < kFormes; ++i)
        if (id == kInfos[i].id) return static_cast<Forme>(i);
    return Forme::Count;
}

PlayerConfig formeConfig(const PlayerConfig& base, Forme f) {
    PlayerConfig c = base;
    switch (f) {
        case Forme::Mini: {
            // Under half her size: a passage of one tile (16 px) leaves her room to walk and to hop. Her jump reaches
            // about half of Nova's, with the same gravity (the time to its top follows its height).
            const float k = 30.0f / std::max(1.0f, base.jumpHeight);
            c.size = {6.0f, 10.0f};
            c.slideSize = c.size;  // nothing lower to slide under
            c.jumpHeight = base.jumpHeight * k;
            c.doubleJumpHeight = base.doubleJumpHeight * k;
            c.timeToApex = base.timeToApex * std::sqrt(k);
            c.wallJumpVelocity = {base.wallJumpVelocity.x * 0.8f, base.wallJumpVelocity.y * std::sqrt(k)};
            c.maxRunSpeed = base.maxRunSpeed * 0.85f;
            c.walkSpeed = base.walkSpeed * 0.85f;
            c.slideSpeed = c.maxRunSpeed;
            c.attackRange = {14.0f, 12.0f};
            c.knockback = {base.knockback.x * 0.8f, base.knockback.y * 0.75f};
            break;
        }
        case Forme::Foreuse:
            // Out of the earth: a slow machine that never leaves the ground by itself.
            c.size = {14.0f, 12.0f};
            c.slideSize = c.size;
            c.maxRunSpeed = 52.0f;
            c.walkSpeed = 36.0f;
            c.slideSpeed = c.maxRunSpeed;
            c.airJumps = 0;
            c.airControl = 0.5f;
            c.knockback = {base.knockback.x * 0.6f, base.knockback.y * 0.6f};
            break;
        case Forme::Boule: {
            // A ball of 14 px: twice Nova's pace once it is launched (Player::stepRoll gives it its momentum), one
            // short jump, nothing lower to slide under.
            const float k = 40.0f / std::max(1.0f, base.jumpHeight);
            c.size = {14.0f, 14.0f};
            c.slideSize = c.size;
            c.maxRunSpeed = base.maxRunSpeed * 2.0f;
            c.walkSpeed = base.walkSpeed * 2.0f;
            c.slideSpeed = c.maxRunSpeed;
            c.jumpHeight = base.jumpHeight * k;
            c.timeToApex = base.timeToApex * std::sqrt(k);
            c.airJumps = 0;
            break;
        }
        case Forme::Poisson: {
            // A fish out of the water: small hops under Nova's gravity (the time to their top follows their height),
            // slow, no second jump, a flick off a wall but never a climb. Under water she swims (Player::stepFish).
            const float k = kPoissonHop / std::max(1.0f, base.jumpHeight);
            c.size = {14.0f, 10.0f};
            c.slideSize = c.size;
            c.maxRunSpeed = base.maxRunSpeed * 0.4f;
            c.walkSpeed = base.walkSpeed * 0.4f;
            c.slideSpeed = c.maxRunSpeed;
            c.jumpHeight = base.jumpHeight * k;
            c.timeToApex = base.timeToApex * std::sqrt(k);
            c.airJumps = 0;
            c.wallJumpVelocity = {base.wallJumpVelocity.x * 0.4f, 0.0f};
            c.climbSpeed = base.climbSpeed * 0.4f;
            c.swimSpeed = kPoissonSwim;
            break;
        }
        case Forme::Helico: {
            // A cabin wider than Nova, low: her rotor (Player::stepRotor) lifts her; on the ground she taxis.
            c.size = {18.0f, 16.0f};
            c.slideSize = c.size;
            c.maxRunSpeed = kHelicoSpeed;
            c.walkSpeed = kHelicoSpeed;
            c.slideSpeed = kHelicoSpeed;
            c.airJumps = 0;
            break;
        }
        case Forme::Ressort: {
            // A spring: she never runs, she hops (Player::stepSpring), at Nova's gravity; no second jump, no wall to
            // hold (a wall she meets springs her off).
            c.size = {10.0f, 18.0f};
            c.slideSize = c.size;
            c.maxRunSpeed = kRessortStride;
            c.walkSpeed = kRessortStride;
            c.slideSpeed = kRessortStride;
            c.airJumps = 0;
            c.climbSpeed = base.climbSpeed * 0.5f;
            break;
        }
        case Forme::Geante: {
            // Twice her size: a passage of two tiles stops her. Heavy: slow to start and to turn, a short jump under
            // Nova's gravity (the time to its top follows its height), no second jump, blows that push her less.
            const float k = kGeanteJump / std::max(1.0f, base.jumpHeight);
            c.size = {base.size.x * 2.0f, base.size.y * 2.0f};
            c.slideSize = {base.slideSize.x * 2.0f, base.slideSize.y * 2.0f};
            c.maxRunSpeed = base.maxRunSpeed * 0.6f;
            c.walkSpeed = base.walkSpeed * 0.6f;
            c.slideSpeed = c.maxRunSpeed;
            c.groundAcceleration = base.groundAcceleration * 0.6f;
            c.turnAcceleration = base.turnAcceleration * 0.5f;
            c.jumpHeight = base.jumpHeight * k;
            c.timeToApex = base.timeToApex * std::sqrt(k);
            c.airJumps = 0;
            c.wallJumpVelocity = {base.wallJumpVelocity.x * 0.6f, base.wallJumpVelocity.y * std::sqrt(k)};
            c.climbSpeed = base.climbSpeed * 0.6f;
            c.swimSpeed = base.swimSpeed * 0.6f;
            c.attackRange = {base.attackRange.x * 1.8f, base.attackRange.y * 1.8f};
            c.attackDamage = base.attackDamage * 2.0f;
            c.knockback = {base.knockback.x * 0.4f, base.knockback.y * 0.4f};
            break;
        }
        default: break;
    }
    return c;
}

Forme wheelPoint(float x, float y) {
    const bool l = x < -0.5f, r = x > 0.5f, u = y < -0.5f, d = y > 0.5f;
    if (u && r) return Forme::Poisson;
    if (d && r) return Forme::Ressort;
    if (d && l) return Forme::Ombre;
    if (u && l) return Forme::Helico;
    if (u) return Forme::Mini;
    if (r) return Forme::Foreuse;
    if (d) return Forme::Boule;
    if (l) return Forme::Geante;
    return Forme::Nova;
}

Json FormesSave::toJson() const {
    Json list = Json::array();
    for (int i = 1; i < kFormes; ++i)
        if (owned & formeBit(static_cast<Forme>(i))) list.push_back(kInfos[i].id);
    Json j{{"owned", std::move(list)}, {"current", kInfos[static_cast<int>(current)].id}};
    if (annonce & owned) {
        Json told = Json::array();
        for (int i = 1; i < kFormes; ++i)
            if (annonce & owned & formeBit(static_cast<Forme>(i))) told.push_back(kInfos[i].id);
        j["annonce"] = std::move(told);
    }
    return j;
}

FormesSave FormesSave::fromJson(const Json& j) {
    FormesSave s;
    if (!j.is_object()) return s;
    if (const Json a = jfield(j, "owned"); a.is_array())
        for (const Json& v : a) {
            if (!v.is_string()) continue;
            const Forme f = formeFromId(v.get<std::string>());
            if (f != Forme::Count && f != Forme::Nova && formeInfo(f).ready) s.owned |= formeBit(f);
        }
    const Forme cur = formeFromId(jstr(j, "current"));
    if (cur != Forme::Count && cur != Forme::Nova && (s.owned & formeBit(cur))) s.current = cur;
    if (const Json a = jfield(j, "annonce"); a.is_array())
        for (const Json& v : a) {
            if (!v.is_string()) continue;
            const Forme f = formeFromId(v.get<std::string>());
            if (f != Forme::Count && f != Forme::Nova && (s.owned & formeBit(f))) s.annonce |= formeBit(f);
        }
    return s;
}

Forme formeOfRoom(const Json& metadata, const std::string& roomId) {
    // Read in place (grand monde, step 1): copying the rooms at each call was 70 % of the loading of a large world.
    if (roomId.empty() || !metadata.is_object()) return Forme::Count;
    const auto om = metadata.find("outremonde");
    if (om == metadata.end() || !om->is_object()) return Forme::Count;
    const auto rooms = om->find("rooms");
    if (rooms == om->end() || !rooms->is_array()) return Forme::Count;
    for (const Json& r : *rooms)
        if (r.is_object() && jstr(r, "id") == roomId) {
            const Forme f = formeFromId(jstr(r, "forme"));
            return f != Forme::Count && f != Forme::Nova && formeInfo(f).ready ? f : Forme::Count;
        }
    return Forme::Count;
}

}  // namespace cosmic::outremonde

// ------------------------------------------------------------------------------------------------- the player's side
namespace cosmic {

using outremonde::Forme;
using outremonde::formeBit;
using outremonde::formeConfig;
using outremonde::formeInfo;

namespace {
/// Soft earth carries the drill at this speed, in every direction (px/s): three times its pace on the ground.
constexpr float kDigSpeed = 150.0f;
constexpr float kDigAccel = 1400.0f;
}  // namespace

void Player::setFormeSheets(const outremonde::FormeSheets& sheets) {
    formeSheets_ = sheets;
    if (!formeSheets_[0]) formeSheets_[0] = baseAnim_;
    if (const AnimationSetPtr& s = formeSheets_[formes_.forme]; s && anim.set() != s) anim.setSet(s);
}

void Player::grantForme(Forme f) {
    if (f != Forme::Nova && f != Forme::Count && formeInfo(f).ready) formes_.owned |= formeBit(f);
}

void Player::setFormes(GameWorld& w, uint16_t owned, Forme current) {
    formes_.owned = 0;
    for (int i = 1; i < outremonde::kFormes; ++i)
        if ((owned & formeBit(static_cast<Forme>(i))) && formeInfo(static_cast<Forme>(i)).ready) formes_.owned |= formeBit(static_cast<Forme>(i));
    formes_.wheel = false;
    formes_.point = 0;
    if (!formes_.owns(current) || !takeForme(w, current, true)) takeForme(w, Forme::Nova, true);
}

bool Player::takeForme(GameWorld& w, Forme f, bool quiet) {
    if (f == Forme::Count || !formeInfo(f).ready) return false;
    if (f == formes_.current()) return true;
    const PlayerConfig before = cfg_;
    const Rect boxBefore = box;
    const uint8_t formeBefore = formes_.forme;
    formes_.forme = static_cast<uint8_t>(f);
    formes_.charge = 0.0f;
    formes_.melt = 0.0f;
    formes_.rotor = 0.0f;
    formes_.spinning = false;
    cfg_ = formeConfig(baseCfg_, f);
    setHitbox(cfg_.size);
    // Room for its box here (what this form passes through is not in its way): on her feet, or a little to a side when
    // it is wider than the one she leaves.
    const MoveOptions o = moveOptions();
    bool fits = !w.physics().overlapsSolid(box, o);
    if (!fits) {
        const float grow = std::max(0.0f, (box.w - boxBefore.w) * 0.5f) + 0.01f;
        for (float dx : {grow, -grow}) {
            const Rect moved = box.translated({dx, 0.0f});
            if (!w.physics().overlapsSolid(moved, o)) {
                box = moved;
                fits = true;
                break;
            }
        }
    }
    if (!fits) {
        formes_.forme = formeBefore;
        cfg_ = before;
        box = boxBefore;
        if (!quiet) {
            formes_.refused = 0.6f;
            w.playSound("sounds/ui_error.wav", center(), 0.7f);
        }
        return false;
    }
    crouchBox_ = false;
    slideTimer_ = 0.0f;
    attackTimer_ = 0.0f;
    formes_.inEarth = false;
    leaveRail();
    if (state_ == PlayerState::Slide || state_ == PlayerState::Crouch || state_ == PlayerState::Climb || state_ == PlayerState::WallSlide)
        state_ = grounded_ ? PlayerState::Idle : PlayerState::Fall;
    airJumpsLeft_ = std::min(airJumpsLeft_, airJumpCount());
    if (const AnimationSetPtr& s = formeSheets_[formes_.forme]; s && anim.set() != s) {
        anim.setSet(s);
        anim.play("idle", true);
    }
    if (!quiet) {
        formes_.morph = outremonde::kMorphTime;
        formes_.from = formeBefore;
        w.playSound("sounds/shadow_step.wav", center(), 0.8f, f == Forme::Nova ? 0.9f : 1.2f);
        w.particles().emit("reform", center(), 1.0f);
        w.emit(formeInfo(f).id, "forme");  // the scene keeps it (the save's current form)
    }
    return true;
}

bool Player::renderMorph(RenderContext& ctx, Vec2 feet, bool flip) const {
    if (formes_.morph <= 0.0f || mount_ || orbiting_ || gdir_ < 0.0f || pipeHold_ > 0.0f || formes_.inEarth) return false;
    const AnimationSetPtr& now = anim.set();
    const AnimationSetPtr& old = formeSheets_[formes_.from < formeSheets_.size() ? formes_.from : 0];
    if (!now || !now->texture) return false;
    // First the form she leaves gathers into a ball of light, then the one she takes unfolds from it (a little past
    // its size, then back). Both stand on her feet.
    constexpr float kTurn = 0.42f;
    const float t = std::clamp(1.0f - formes_.morph / outremonde::kMorphTime, 0.0f, 1.0f);
    const bool leaving = t < kTurn && old && old->texture && old->clip("idle");
    const float k = t < kTurn ? t / kTurn : (t - kTurn) / (1.0f - kTurn);
    const float ease = k * k * (3.0f - 2.0f * k);
    const AnimationSet& sheet = leaving ? *old : *now;
    const bool nova = (leaving ? formes_.from : formes_.forme) == 0;
    const Texture& tex = skin && nova ? *skin : *sheet.texture;
    const Rect src = leaving ? sheet.frameRect(*sheet.clip("idle"), 0) : anim.sourceRect();
    // The ball: a third of the taller of the two.
    const float tall = static_cast<float>(std::max(now->frameHeight, old ? old->frameHeight : now->frameHeight));
    const float ball = tall * 0.34f / static_cast<float>(sheet.frameHeight);
    float sx = 1.0f, sy = 1.0f;
    if (t < kTurn) {
        sx = 1.0f + (ball * 1.15f - 1.0f) * ease;
        sy = 1.0f + (ball * 0.85f - 1.0f) * ease;
    } else {
        const float over = std::sin(ease * 3.1415927f) * 0.16f;  // display only
        sx = ball * 1.15f + (1.0f - ball * 1.15f) * ease - over * 0.5f;
        sy = ball * 0.85f + (1.0f - ball * 0.85f) * ease + over;
    }
    const float px = flip ? static_cast<float>(sheet.frameWidth) - sheet.pivot.x : sheet.pivot.x;
    const Rect dst{feet.x - px * sx, feet.y - sheet.pivot.y * sy, static_cast<float>(sheet.frameWidth) * sx, static_cast<float>(sheet.frameHeight) * sy};
    const float light = 1.0f - std::abs(t - kTurn) / std::max(kTurn, 1.0f - kTurn);  // full at the turn
    const Vec2 mid{feet.x, feet.y - dst.h * 0.5f};
    ctx.r.drawWorldGlow(mid, 10.0f + 16.0f * light, Color{57, 240, 216, static_cast<uint8_t>(150.0f * light)});
    ctx.r.drawWorldTexture(tex, &src, dst, Color::white(), BlendMode::Alpha, flip);
    for (int i = 0; i < 2; ++i)  // twice: nearly white at the turn
        ctx.r.drawWorldTexture(tex, &src, dst, Color{200, 255, 250, static_cast<uint8_t>(255.0f * light)}, BlendMode::Additive, flip);
    ctx.lights.add(mid, 60.0f + 50.0f * light, {57, 240, 216, 255});
    return true;
}

bool Player::formeWheelAllowed() const {
    return controlEnabled && !mount_ && !orbiting_ && pipeHold_ <= 0.0f && state_ != PlayerState::Dash && state_ != PlayerState::Hurt &&
           state_ != PlayerState::Dead && state_ != PlayerState::Respawn && state_ != PlayerState::Victory && state_ != PlayerState::Hidden &&
           !movementPower();
}

void Player::takeRail(const outremonde::Rail& r, float s, float v) {
    if (!rolling() || formes_.rail || !alive()) return;
    formes_.rail = &r;
    formes_.railKey = r.railKey();
    formes_.railMark = true;
    formes_.railS = std::clamp(s, 0.0f, r.length());
    formes_.railV = v;
}

void Player::stepFormes(GameWorld& w, PlayerInput& in, float dt) {
    formes_.refused = std::max(0.0f, formes_.refused - dt);
    formes_.morph = std::max(0.0f, formes_.morph - dt);
    formes_.spinning = false;  // her rotor lifts her only in her own step (Player::stepRotor), as the Hélico
    formes_.bounce = std::max(0.0f, formes_.bounce - dt);
    // The Ressort's charge is held only standing as a spring: a blow, the water, the saddle or another form loses it.
    if (formes_.charge > 0.0f && (formes_.current() != Forme::Ressort || state_ == PlayerState::Hurt || !alive() || mount_ || inWater))
        formes_.charge = 0.0f;
    // A gutter carries the Boule only while she rolls by herself: a blow, a dash, a power that moves her, the saddle
    // or another form, and it lets her go. So does a gutter that no longer answers (gone from the world).
    if (formes_.rail && (!formes_.railMark || !rolling() || !alive() || state_ == PlayerState::Hurt || state_ == PlayerState::Dash || state_ == PlayerState::Respawn ||
                         state_ == PlayerState::Victory || state_ == PlayerState::Hidden || movementPower() || pipeHold_ > 0.0f || orbiting_))
        leaveRail();
    formes_.railMark = false;
    // The Ombre melts in the core of a light (LightEntity marks her `lit` before her step): Nova again after kOmbreMelt s.
    if (formes_.current() == Forme::Ombre && lit && alive()) {
        formes_.melt += dt;
        if (formes_.melt >= outremonde::kOmbreMelt) {
            takeForme(w, Forme::Nova);
            w.hint("L'Ombre a fondu à la lumière.", 2.5f);
        }
    } else {
        formes_.melt = 0.0f;
    }
    lit = false;
    formes_.inEarth = formes_.earthMark && formes_.current() == Forme::Foreuse;
    formes_.earthMark = false;

    // The wheel: Form held opens it, a direction points a form she owns, Form let go takes what is pointed (nothing
    // pointed: Nova). While it is open she does nothing else: the directions are the wheel's.
    const bool held = in.isHeld(Action::Form);
    const bool can = formeWheelAllowed();
    const bool wasOpen = formes_.wheel;
    if (!formes_.wheel && held && can && formes_.any()) {
        formes_.wheel = true;
        formes_.point = formes_.idle = 0;
    } else if (!formes_.wheel && !can && formes_.any() && in.isPressed(Action::Form) && (mount_ || !held) && controlEnabled && alive() &&
               state_ != PlayerState::Respawn && state_ != PlayerState::Victory) {
        // Asked where it will not open: in the saddle, or by a click (pressed, not held) during a blow or a dash —
        // the refusal shows (display only). The key held through a blow or a dash is no refusal: the wheel opens
        // as soon as it may.
        formes_.refused = 0.6f;
        w.playSound("sounds/ui_error.wav", center(), 0.7f);
    }
    if (formes_.wheel) {
        if (!can) {
            formes_.wheel = false;  // a blow closes it: nothing changes
        } else {
            if (wasOpen && in.isPressed(Action::Form)) formes_.point = formes_.idle = 0;  // pressed again: its centre
            const Forme p = outremonde::wheelPoint(in.move.x, in.move.y);
            if (p != Forme::Nova) {
                // A form she does not own points nothing (the screen says « Forme inconnue »).
                formes_.point = formes_.owns(p) ? static_cast<uint8_t>(p) : uint8_t{0};
                formes_.idle = 0;
            } else if (formes_.point != 0 && ++formes_.idle >= outremonde::kWheelGrace) {
                formes_.point = formes_.idle = 0;
            }
            if (!held) {
                formes_.wheel = false;
                takeForme(w, static_cast<Forme>(formes_.point));
            }
        }
        in = PlayerInput{};
    }
    // What this form cannot do never reaches her moves.
    if (formes_.forme != 0) {
        const outremonde::FormeInfo& info = formeInfo(formes_.current());
        auto drop = [&](Action a) {
            const int i = static_cast<int>(a);
            in.held[i] = in.pressed[i] = in.released[i] = false;
        };
        if (!info.jump) drop(Action::Jump);
        if (!info.attack) drop(Action::Attack);
    }
}

void Player::stepRoll(GameWorld& w, const PlayerInput& in, float dt) {
    if (formes_.rail) {
        stepRail(w, in, dt);
        return;
    }
    // Its momentum: slow to launch, long to stop by itself, a real brake only when pushed the other way.
    const float mx = std::abs(in.move.x) > 0.3f ? in.move.x : 0.0f;
    float top = cfg_.maxRunSpeed * speedMultiplier;
    if (slowTimer_ > 0.0f) top *= slowMultiplier_;
    const float target = mx * top;
    float accel = outremonde::kRollFriction;
    if (mx != 0.0f) {
        if (vel.x != 0.0f && signf(mx) != signf(vel.x))
            accel = outremonde::kRollBrake;
        else if (std::abs(target) > std::abs(vel.x))
            accel = outremonde::kRollAccel;
    }
    if (grounded_) {
        if (groundFriction < 0.999f) accel *= std::max(0.08f, groundFriction);  // ice: less grip still
    } else {
        accel *= mx != 0.0f ? 0.6f : 0.25f;  // in the air it hardly slows
    }
    vel.x = approach(vel.x, target, accel * dt);
    if (std::abs(vel.x) > 20.0f)
        facing = signf(vel.x);
    else if (mx != 0.0f)
        facing = signf(mx);

    // Gravity and its one jump, as Nova's (her fall, her short jump when the button is let go).
    float g = cfg_.gravity();
    if (vel.y > 0.0f)
        g *= cfg_.fallGravityMultiplier;
    else if (std::abs(vel.y) < cfg_.apexThreshold && in.isHeld(Action::Jump))
        g *= cfg_.apexGravityMultiplier;
    const float maxFall = (in.move.y > 0.5f && controlEnabled) ? cfg_.fastFallSpeed : cfg_.maxFallSpeed;
    vel.y = std::min(vel.y + g * dt, maxFall);
    if (updraft > 0.0f && vel.y > 70.0f) vel.y = approach(vel.y, 70.0f, 900.0f * dt);
    if (jumpCutAvailable_ && !in.isHeld(Action::Jump) && vel.y < 0.0f) {
        vel.y *= cfg_.jumpCutMultiplier;
        jumpCutAvailable_ = false;
    }
    if (vel.y >= 0.0f) jumpCutAvailable_ = false;
    wallDir_ = 0;
    dropThrough(w, in);
    if (jumpBufferTimer_ > 0.0f && controlEnabled && (grounded_ || coyoteTimer_ > 0.0f)) takeOff(w, -cfg_.jumpVelocity() * curseSpeed());

    // A wall met with speed sends it back (moveAndCollide stops her against it).
    const float before = vel.x;
    moveAndCollide(w, dt);
    if (vel.x == 0.0f && std::abs(before) >= outremonde::kBounceMin &&
        w.physics().overlapsSolid(box.translated({signf(before) * 1.5f, 0.0f}), moveOptions())) {
        vel.x = -before * outremonde::kBounceKeep;
        facing = signf(vel.x);
        formes_.bounce = 0.14f;
        w.playSound("sounds/bounce.wav", center(), 0.6f, 1.2f);
        w.particles().emit("wall_dust", {before > 0.0f ? box.right() : box.x, box.center().y}, 1.2f);
    }
    if (state_ == PlayerState::WallSlide || state_ == PlayerState::Climb || state_ == PlayerState::Slide || state_ == PlayerState::Crouch) state_ = PlayerState::Fall;
    settleMoveState(w, dt);
    formes_.roll += vel.x * dt;
}

void Player::stepRail(GameWorld& w, const PlayerInput& in, float dt) {
    const outremonde::Rail& r = *formes_.rail;
    const float len = r.length();
    const Vec2 t = r.tangent(formes_.railS);
    float& v = formes_.railV;
    // The weight along the gutter (a slope is climbed with momentum, or rolled back down), and her push where it
    // carries her from under (its line runs left to right there): up the side of a ring and over its top, a
    // direction means nothing.
    v += cfg_.gravity() * outremonde::kRailGravity * t.y * dt;
    const float mx = std::abs(in.move.x) > 0.3f && t.x > 0.35f ? signf(in.move.x) : 0.0f;
    const float top = cfg_.maxRunSpeed * speedMultiplier;
    if (mx != 0.0f) {
        if (v != 0.0f && signf(mx) != signf(v))
            v = approach(v, 0.0f, outremonde::kRollBrake * dt);
        else if (std::abs(v) < top)
            v = approach(v, mx * top, outremonde::kRailPush * dt);
    }
    v = std::clamp(v, -top * 1.4f, top * 1.4f);
    vel = t * v;
    if (std::abs(vel.x) > 20.0f) facing = signf(vel.x);
    grounded_ = false;
    groundId_ = 0;
    wallDir_ = 0;
    coyoteTimer_ = 0.0f;
    state_ = PlayerState::Run;
    formes_.roll += v * dt;

    // Jump: she leaves it, with the speed it gave her.
    if (jumpBufferTimer_ > 0.0f && controlEnabled) {
        leaveRail();
        takeOff(w, std::min(vel.y, 0.0f) - cfg_.jumpVelocity() * curseSpeed());
        moveAndCollide(w, dt);
        return;
    }
    const float s = formes_.railS + v * dt;
    const bool end = s <= 0.0f || s >= len;
    const Vec2 c = r.at(std::clamp(s, 0.0f, len));
    const Rect next{c.x - box.w * 0.5f, c.y - box.h * 0.5f, box.w, box.h};
    if (w.physics().overlapsSolid(next, moveOptions())) {
        v = -v * 0.5f;  // something closes the gutter: back the way she came
        vel = t * v;
        formes_.bounce = 0.14f;
        return;
    }
    box = next;
    formes_.railS = std::clamp(s, 0.0f, len);
    if (end) {  // its end: she goes on by herself, with the speed and the way it gave her
        vel = r.tangent(formes_.railS) * v;
        leaveRail();
        state_ = vel.y < 0.0f ? PlayerState::Jump : PlayerState::Fall;
    }
}

void Player::stepDig(GameWorld& w, const PlayerInput& in, float dt) {
    Vec2 d{std::abs(in.move.x) > 0.3f ? in.move.x : 0.0f, std::abs(in.move.y) > 0.3f ? in.move.y : 0.0f};
    if (d.length() > 1.0f) d = d.normalized();
    const Vec2 target = d * kDigSpeed * speedMultiplier;
    vel.x = approach(vel.x, target.x, kDigAccel * dt);
    vel.y = approach(vel.y, target.y, kDigAccel * dt);
    if (std::abs(d.x) > 0.1f) facing = signf(d.x);
    if (d.length() > 0.1f) formes_.digAngle = std::atan2(d.y, std::abs(d.x)) * 57.29578f;
    coyoteTimer_ = 0.0f;
    jumpBufferTimer_ = 0.0f;
    restoreAirJumps();
    moveAndCollide(w, dt);
    grounded_ = false;  // carried by the earth, not standing on anything
    state_ = vel.length() > 8.0f ? PlayerState::Run : PlayerState::Idle;
}

}  // namespace cosmic
