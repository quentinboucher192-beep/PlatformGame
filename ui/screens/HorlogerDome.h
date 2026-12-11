#pragma once
// Raid 2 « L'HORLOGER » (docs/HORLOGER.md): LE DÔME, the hub of the raid. The centre of the watch: its six worlds laid out as
// the hours of a dial, each with its state of repair and the state of its boss (asleep, awake, fallen) — since §23 a living
// mechanism drawn with textures and animations (ui/screens/DomeArt.h), the list of the worlds beside it; a world chosen, its
// panel (its law of time, its repair, its missions and who did them, its boss, the groups in it) and « Entrer dans le
// monde ». A world without a map yet is closed, its reason said; the final route and l'Innommé in the dial's centre, sealed
// until the six bosses fell (then « Gravir la Montée »; l'Innommé « scellé », « ouvert » or « repoussé », its phases in the
// order the worlds were repaired). Keyboard (arrows, Entrée, Échap), gamepad (stick, A, B) and mouse; every text measured.
// The local test has « Marquer les six gardiens tombés (test) » on the centre's panel (a test state only, never online).
//
// Two ways in: the administrators' local test (ADMINISTRATION › Raids › « L'Horloger »: the worlds' states kept for the
// session, the world played as « Tester le raid » plays a zone: raid::TestSession, its simulated players; nothing is sent)
// and an event of the server (GET /raids/events/{id}/horloger; « Entrer » asks POST …/horloger/worlds/{part}/join).

#include <memory>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/raid/Horloger.h"
#include "ui/screens/Navigation.h"

namespace cosmic {

class GameServices;
class Scene;
class UIContext;

struct HorlogerDomeSetup {
    std::string eventId;  // "": the administrators' local test
    RaidTestSetup test;   // the local test: its settings (the world and its zone are set by the Dôme)
};
std::unique_ptr<Scene> makeHorlogerDome(GameServices& g, HorlogerDomeSetup setup);
/// The hub of a raid by its catalogue's « hub » (ADMINISTRATION › Raids opens it without naming a raid): « dome », the Dôme
/// in the administrators' local test; null for another one.
std::unique_ptr<Scene> makeRaidHub(GameServices& g, const std::string& hub, RaidTestSetup test);

namespace horlogerdome {

/// Where everything of the Dôme goes on a screen of W × H (measured: nothing overlaps, everything inside the screen).
struct Layout {
    Rect title, note;
    Vec2 centre;
    float radius = 0.0f;
    std::vector<Rect> nodes;   // each world's portal (its box: pointed at, chosen), in the order of the hours
    std::vector<Rect> labels;  // beside it: its name and its line (repair, boss)
    Rect core;                 // the dial's centre: the final route and l'Innommé (la Montée, its box)
    Rect panel;                // the list of the worlds, then the card of the one chosen
    std::vector<Rect> rows;    // the card's lines as drawn
    Rect enter, back;
    Rect contrib;              // 2.142: « Contributions » at the right of the title (the board of every boss and player)
    Rect admin;                // the centre in the local test: « Marquer les six gardiens tombés (test) » (empty otherwise)
    Rect keys;
    // §23: the living mechanism (ui/screens/DomeArt.h). The stage, its unit (pixels a unit of the maquette's 888 × 740), the
    // label of the centre (inside `core`), the list of the six worlds and la Montée (the panel's top), the card of the one
    // chosen (its lines `rows`, its buttons), the labels' font sizes (unscaled, as UIContext::label takes them).
    Rect stage;
    float unit = 1.0f;
    Rect coreLabel;
    std::vector<Rect> items;  // the worlds, then la Montée
    Rect detail;
    float plateTitle = 12.5f, plateSub = 11.5f;
};
/// The centre (the final route and l'Innommé) is chosen as the index after the worlds.
inline int coreIndex(const raid::DomeState& d) { return static_cast<int>(d.worlds.size()); }
Layout layout(UIContext& ui, const raid::DomeState& d, int selected, float W, float H);
/// The lines of the panel of world `k` (French; translated as they are drawn), for the tests; k == coreIndex: the centre's.
std::vector<std::string> panelLines(const raid::DomeState& d, int k);
/// The short state of the list's line `k` (« réparé à 40 % », « gardien éveillé », « gardien tombé », « fermé »; the
/// centre: « scellée · 2 / 6 », « ouverte », « repoussé »).
std::string itemStatus(const raid::DomeState& d, int k);

}  // namespace horlogerdome

}  // namespace cosmic
