#pragma once

// L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova »): the forms Nova takes there, won on the guardians.
// A form is a set of limits and of passages: its own size, speeds and jump (a PlayerConfig made from Nova's), what it
// may do (jump, attack), what a blow costs it, and what it passes (a crack, a wire, soft earth).
//
// Everything here is the simulation's: the wheel is driven by the recorded inputs only (the Form bit of the frame and
// the directions, InputFrame::kFormBit), so a visit replayed from its frames takes the same forms at the same steps.
// A player who owns no form (every level of the campaign) is never touched: Player::fixedUpdate skips it all.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "game/player/PlayerConfig.h"

namespace cosmic {
struct PlayerInput;
}

namespace cosmic::outremonde {

/// In the order of the wheel's sectors, clockwise from the top; the four first on the four directions of a keyboard.
enum class Forme : uint8_t {
    Nova,     // herself (the wheel's centre)
    Mini,     // up
    Foreuse,  // right
    Boule,    // down
    Geante,   // left
    Poisson,  // up-right
    Ressort,  // down-right
    Ombre,    // down-left
    Helico,   // up-left
    Count
};
inline constexpr int kFormes = static_cast<int>(Forme::Count);

struct FormeInfo {
    const char* id;        // the save's and the sheets' (« mini »: animations/nova_mini.json)
    const char* name;      // French, translated where it is drawn
    const char* opens;     // what it opens
    const char* limit;     // what it costs
    const char* guardian;  // who gives it
    bool ready;            // the game knows how to play it (the others cannot be owned yet)
    Vec2 dir;              // its place on the wheel (unit vector, y down); Nova: none
    // Rules.
    bool jump, attack;
    bool mount;  // it rides the creatures (her powers stay hers in every form; the Géante is too big to ride)
    int hurtFactor;  // a blow costs it this many times its hearts
};
const FormeInfo& formeInfo(Forme f);
/// Forme::Count for an id the game does not know.
Forme formeFromId(const std::string& id);
inline constexpr uint16_t formeBit(Forme f) { return static_cast<uint16_t>(1u << static_cast<int>(f)); }
/// 2.232: every form the game knows how to play (ready), Nova's own bit aside: what the admin mode's trial gives.
uint16_t formesJouables();

/// Nova's configuration as this form plays it (her size, her speeds, her jump); Nova: `base` itself.
PlayerConfig formeConfig(const PlayerConfig& base, Forme f);

/// The form the directions point on the wheel (Forme::Nova: none held, the centre). `x`, `y`: the frame's move
/// (-1..1, y down), past half of its travel.
Forme wheelPoint(float x, float y);

/// A form pointed stays pointed this many steps after the direction is let go (0.2 s: the direction and Form are
/// rarely let go at the very same step); then the wheel points its centre again — « sans direction : Nova ».
/// Form pressed again while the wheel is open (a frame the mouse writes) points the centre at once.
inline constexpr int kWheelGrace = 24;

/// How long a change of form shows (the old one gathers into light, the new one unfolds). Display only.
inline constexpr float kMorphTime = 0.42f;

/// The forms of a player, in the simulation (hashed while she owns one: simulationStateHash).
struct FormeState {
    uint8_t forme = 0;    // Forme
    uint16_t owned = 0;   // formeBit of each form won
    bool wheel = false;   // the wheel is open (Form held)
    uint8_t point = 0;    // the form pointed (0: none — the centre, Nova when it closes)
    uint8_t idle = 0;     // steps without a direction since a form was pointed (kWheelGrace: back to the centre)
    bool inEarth = false; // Foreuse: in soft earth at this step (marked by the earth before her step)
    bool earthMark = false;
    // Display only.
    float refused = 0.0f;  // s left of the wheel's « no room here »
    float morph = 0.0f;    // s left of the change shown (kMorphTime)
    uint8_t from = 0;      // the form she leaves, while it shows
    float digAngle = 0.0f; // Foreuse: where its drill points (degrees)

    Forme current() const { return static_cast<Forme>(forme); }
    bool owns(Forme f) const { return f == Forme::Nova || (owned & formeBit(f)) != 0; }
    bool any() const { return owned != 0; }
};

/// The forms kept in the save (key « formes » of outremonde.json): `{"owned": ["mini"], "current": "mini"}`.
/// A key absent, damaged or naming a form this game cannot play gives the start: no form, Nova.
struct FormesSave {
    uint16_t owned = 0;
    Forme current = Forme::Nova;
    /// Forms won whose title was not shown yet (optional list « annonce »): told at the next quiet moment, even
    /// in a later visit.
    uint16_t annonce = 0;
    Json toJson() const;
    static FormesSave fromJson(const Json& j);
    bool operator==(const FormesSave&) const = default;
};

/// The form a guardian's room gives (metadata.outremonde.rooms[].forme, set by the generator), Forme::Count: none.
/// The reward hangs on the room, never on the boss' id (a guardian may be replaced by another creature).
Forme formeOfRoom(const Json& levelMetadata, const std::string& roomId);

/// The animation sheets of the forms (display): animations/nova_<id>.json, loaded by the scene that plays.
using FormeSheets = std::array<AnimationSetPtr, kFormes>;

}  // namespace cosmic::outremonde
