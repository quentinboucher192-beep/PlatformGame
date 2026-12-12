#pragma once

// 2.72: the HUD of the clan raids (docs/RAIDS.md §15), shared by the combat (RaidGameScene) and the
// HUD editor's « Raids » layout (HudEditorScene, its example of 8 players): where each element goes
// (RaidHudLayout: the default places around the game's own HUD, or the player's), and how each one
// is drawn from plain data, every text measured into its box (fit, wrap, « … et N de plus »):
//
// * the group panel (8 rows), the objectives, the alerts, the danger band, the contributions, the
//   network line or the « TEST ADMIN » badge;
// * the minimap and the large map (Action::RaidMap): the zone's terrain baked once into a texture
//   from the generated tiles (tools/assetgen/environment/raid_visuals.py: rock, its lit edge, the
//   one-way ledges, lava, the area the magma floods), the marks as icons (this player, the allies in
//   their colours, the enemies, the boss, the objectives, the passages open or locked, the doors,
//   the checkpoints, the co-op plates, the gigaboss's vents) and a legend measured into its room;
//   Allies down (docs/RAIDS.md): the allies down (« À TERRE », awaiting their revival) at their soul, blinking in their colour,
//   an arrow at the map's edge toward them when they are out of its window (docs/RAIDS.md « Les alliés à
//   terre sur les cartes »).
//
// Display only: nothing here takes part in the simulation.

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "engine/rendering/Renderer.h"
#include "engine/rendering/Texture.h"
#include "saves/RaidHudLayout.h"
#include "ui/widgets/PowerLabels.h"

namespace cosmic {

class GameWorld;
class ResourceManager;
class UIContext;
struct GameplaySettings;

namespace raidhud {

/// What the game's HUD covers at its raid places: this computer's vitals and powers, the gigaboss's bar.
struct HudAreas {
    Rect vitals, powers, boss;
};

/// The area of an element on this screen: its default place (around `hud`), or the player's
/// (top-left corner, fractions of the screen), sized by its scale. Vitals, Powers, Boss: from `hud`.
Rect area(UIContext& ui, const RaidHudLayout& l, RaidHudElement e, const HudAreas& hud);
/// The scale an element is drawn at (0.5 to 2).
float scaleOf(const RaidHudLayout& l, RaidHudElement e);
/// 2.95: the chat's measures at scale `k`: its padding, the height and font of a line, the field's row and the gap
/// above it. Its box (chatSize): `lines` rows of lines then the field's row, its settings' width.
struct ChatMetrics {
    float pad = 0.0f, lineH = 0.0f, font = 15.0f, rowH = 0.0f, gap = 0.0f;
};
ChatMetrics chatMetrics(UIContext& ui, float k);
Vec2 chatSize(UIContext& ui, const RaidChatSettings& s, float k);
/// The settings the game's HUD (Hud) is drawn with in a raid: its vitals, powers and gigaboss bar
/// at the raid layout's places (shown or not), the focus mode off (the raids have their own layout).
GameplaySettings hudSettings(const GameplaySettings& base);

// ---------------------------------------------------------------- the panels, from plain data

struct GroupRow {
    std::string name;
    Color color;
    float health = 0.0f;  // 0..1
    int hearts = 0, maxHearts = 0;  // the solo HUD's hearts (icons_hud) when they fit in the row, else the bar of `health`
    bool vacant = false;
    bool playing = false;
    std::string state;
    Color stateColor;
};
struct Group {
    std::string title;
    std::vector<GroupRow> rows;
    std::string footer;
};
void drawGroup(UIContext& ui, const Rect& r, float k, const Group& g);

struct Line {
    std::string mark, text;
    Color color;
};
/// 2.81.2: what a co-op mechanism says while an ambush of its zone before it is still to beat.
inline constexpr const char* kAmbushFirst = "Embuscade à vaincre d'abord";
/// 2.81.2: the pill over a co-op plate (`plate`: its rectangle on the screen): « 1 / 3 », or kAmbushFirst while
/// `ambush`; measured (its font smaller when the screen is narrow), above the plate, inside [0, screenW].
struct Pill {
    Rect box;
    std::string text;
    float font = 13.0f;
};
/// Titan 12: while `ambushLeft` of its `ambushTotal` ambushes are still to beat, « Embuscades restantes : 1 sur 2 ».
Pill coopPill(UIContext& ui, const Rect& plate, int on, int need, int ambushLeft, int ambushTotal, float screenW);
/// Titan 12: the pill over a shut ambush gate's door (`over`: its rectangle on the screen): « Embuscades restantes : 1 sur
/// 2 », measured, above it, inside [0, screenW].
Pill ambushPill(UIContext& ui, const Rect& over, int left, int total, float screenW);
/// 2.129: the card of a gigaboss's arena while its whole is shown (bw x bh), never over the gigaboss's title waking at the
/// same time (`titles`: its name and its description, as the HUD measured them) nor a panel of the HUD: at 30 % of the
/// screen's height, else just over the titles, else just under them; nullopt when no place is free (the title says it).
std::optional<Rect> arenaIntroBox(float screenW, float screenH, float bw, float bh, float gap, const std::vector<Rect>& titles,
                                  const std::vector<Rect>& panels);
/// 2.142.2: the mark of a line already done (« OK »): the panels of what is left to do never show it.
inline constexpr const char* kDoneMark = "OK";
/// 2.142.2, « Objectifs » and « Ce qu'il reste à faire »: only what is not finished (a line marked kDoneMark goes), the
/// lines of the zone the player is in (`here`) first, then the others (`after`: where the group is, the branch's other
/// zones); nothing left: one line, `allDone`. Display only.
std::vector<Line> unfinished(const std::vector<Line>& here, const std::vector<Line>& after, const std::string& allDone);
/// Titan 22 / Horloger 5 (docs/RAIDS.md « Les portes se passent avec Interagir »): the prompt over a passage that changes
/// zone, while this player stands in it: the key bound to « Interagir » (keyboard or pad, as in use) and `text`, measured
/// (smaller when the screen is narrow, never past it), over the passage (`over`: on the screen), else under it, never over
/// `avoid` (the HUD's panels); its box (empty: no room, not drawn).
Rect drawPassagePrompt(UIContext& ui, const Rect& over, const std::string& text, const std::vector<Rect>& avoid);
/// The objectives: each line wrapped (3 lines at most), what does not fit counted in a last line.
void drawObjectives(UIContext& ui, const Rect& r, float k, const std::string& title, const std::vector<Line>& lines);
/// The alerts from the top of `r` (2 lines each); the boxes drawn (for the arrows to keep clear).
std::vector<Rect> drawAlerts(UIContext& ui, const Rect& r, float k, const std::vector<Line>& alerts);
void drawDanger(UIContext& ui, const Rect& r, float k, const std::string& text);
/// Titan 13 (« des décomptes, pas des chronomètres ») : the raid's clock. With a deadline (the event's end, or in a test
/// its format's length from its start), the time LEFT, counting down; without one, the time since the start (labelled).
/// Display only: never the simulation's.
struct RaidClock {
    bool deadline = false;  // the end is known
    float end = 0.0f;       // the raid's second (its simulation's steps) at which it ends
    float now = 0.0f;       // the raid's second now
    float left() const { return std::max(0.0f, end - now); }
    /// Its last minute: drawn red, pulsing.
    bool urgent() const { return deadline && end - now < 60.0f; }
    /// « 47:30 » left at the raid's second `at` (a line of the journal), else the time since the start then.
    std::string at(float raidSeconds) const;
};
/// The clock's colour: `normal`, or red and pulsing (`time`: the interface's seconds) in its last minute.
Color clockColor(const RaidClock& c, Color normal, float time);
/// The raid's clock, in the style of the levels' timer: the time left (or, without a deadline, since the start), and
/// under it what it is (« Reste du raid ») with the zone's time (since this zone began: zones have no limit).
void drawTimer(UIContext& ui, const Rect& r, float k, const RaidClock& raid, float zoneSeconds);
/// A line in a rounded box (the network, the contributions); `test`: the « TEST ADMIN » badge's look.
void drawLineBox(UIContext& ui, const Rect& r, float k, const std::string& text, Color textColor, bool test);

/// 2.74 (phase 6): the Cœur d'Asterion's shared health (docs/RAIDS.md §16): what is left for every
/// group (gold), this group's part (green) and the other groups' (violet) at its right, the shared
/// phases' marks (75 / 50 / 25 %), a title and its phase on the top row, a line under the bar.
struct HeartBar {
    float left = 1.0f, own = 0.0f, others = 0.0f;  // fractions of its health
    std::string title, phase, sub;
    bool fallen = false;
};
void drawHeartBar(UIContext& ui, const Rect& r, float k, const HeartBar& h);

/// 2.78: the distance to the lair's passage (the zone before the lair): « Passage vers l'antre : 124 m »,
/// an arrow toward where to go (along the route), and its state (« fermé — embuscades restantes : 2 sur 4 »,
/// « ouvert »). Both lines measured into the box.
struct LairPassage {
    std::string title, state;
    bool open = false;
    Vec2 dir{1.0f, 0.0f};
};
void drawLairPassage(UIContext& ui, const Rect& r, float k, const LairPassage& p);
/// Its two lines as drawn (the first one fitted, the state wrapped), for the tests.
struct LairPassageLayout {
    Rect arrow, title, state;
};
LairPassageLayout layoutLairPassage(UIContext& ui, const Rect& r, float k);

/// A box of the HUD (its rounded panel).
void hudBox(UIContext& ui, const Rect& r);

/// 2.75: the « Tableau des contributions » of a zone (docs/RAIDS.md §19): one row per player (what the
/// simulation counted, the same on every computer), its share of the damage dealt to the zone's boss
/// and mini-bosses (of the zone's damage when it had none) as a bar and a percentage, then damage,
/// support, mechanisms and objectives. Shown at the end of the zone and in « Résultats du raid ».
struct ZoneRow {
    std::string name;
    Color color = Color::white();
    bool me = false;
    int bossDamage = 0, damage = 0, support = 0, mechanisms = 0, objectives = 0;  // damage in hearts (tenths / 10)
};
struct ZoneTable {
    std::string title, sub;
    std::vector<ZoneRow> rows;
};
/// The six columns of a table `width` wide (x from its left): player, share, damage, support,
/// mechanisms, objectives; `header` their titles (the share's says whose damage it counts).
struct ZoneColumns {
    float x[6] = {}, w[6] = {};
    std::string header[6];
};
ZoneColumns zoneColumns(const ZoneTable& t, float width);
/// Each row's share (0..1): of the boss damage when anyone hurt a boss, else of the damage.
std::vector<float> zoneShares(const ZoneTable& t);
/// The table in `r` (title, sub-title, header, rows; « … et N de plus » when they do not fit).
void drawZoneTable(UIContext& ui, const Rect& r, float k, const ZoneTable& t);
/// 2.75.5: the height drawZoneTable needs to show every row of `t` at `width` (the raid's menu).
float zoneTableHeight(UIContext& ui, const ZoneTable& t, float width, float k);

// --------------------------------------------------------------------------------- the maps

enum class Icon {
    Me, Ally, AllyDown, Enemy, Boss, Objective, ObjectiveDone, ObjectiveOptional, Exit, ExitLocked, Door, Checkpoint, CheckpointOn,
    Plate, PlateDone, Vent, VentClosed, Magma, Count
};
const char* iconCell(Icon i);   // its cell in ui/raids/minimap.json
const char* iconLabel(Icon i);  // its name in the legend

struct Mark {
    Icon icon = Icon::Enemy;
    Vec2 at;                     // world
    Color tint = Color::white();  // the allies: their seat's colour
};

/// Allies down (docs/RAIDS.md): the group's marks of `w` for the seat `local` (this player not among them): an ally playing where it is
/// (Icon::Ally), an ally down (« À TERRE », awaiting its revival) at its soul (Icon::AllyDown), each `tint(seat)`; the
/// others (absent, gone, choosing a power, free seats) none. Display only.
void addTeamMarks(const GameWorld& w, int local, const std::function<Color(int)>& tint, std::vector<Mark>& out);

/// Allies down (docs/RAIDS.md): where a mark at `at` (world) is drawn on a map `dst` showing the world's `win`, `size` pixels: its rect, or,
/// out of the window, `edge` true and a rect at the map's edge (inside it, `size` from its border) on the side of the
/// mark, `dir` the way to it (a unit vector). Display only.
struct MarkPlace {
    Rect rect;
    bool edge = false;
    Vec2 dir;
};
MarkPlace markPlace(const Rect& dst, const Rect& win, Vec2 at, float size);

/// Allies down (docs/RAIDS.md): the small map's top row in `r` at scale `k`: the legend's items at the right (as many as fit in 62 % of the
/// row; « À terre » after « Groupe » when `down`), each its icon and label, and the room left for the title at the
/// left. Measured, never one over another (tests/test_raid_minimap_down.cpp).
struct LegendItem {
    Icon icon = Icon::Me;
    Rect iconRect, labelRect;
};
struct SmallTop {
    std::vector<LegendItem> items;
    Rect title;  // the room of the title (its text fitted into it)
};
SmallTop smallTop(UIContext& ui, const Rect& r, float k, bool down);
/// Allies down (docs/RAIDS.md): the large map's legend: every icon in rows measured to `width` from (x, top), `lineH` each.
std::vector<LegendItem> largeLegend(UIContext& ui, float x, float top, float width, float lineH);
struct MagmaArea {
    Rect rect;       // world: the area it floods
    bool active = false;
    bool warning = false;
};
/// A zone of the branch on the large map (its name and state).
struct ZoneChip {
    std::string name, state;
    Color color;
    bool here = false;
    std::string missing;  // 2.75: what it still misses (its second line), "" when finished
};

class Minimap {
public:
    /// The zone changed (or the screen's device): its terrain is baked again on the next draw.
    void invalidate() { world_ = nullptr; }
    /// The small map in `r` (title at the left, legend at the right of its top row): the whole zone
    /// when it fits, else a window around `focus`.
    void drawSmall(UIContext& ui, ResourceManager& res, const GameWorld& w, const Rect& r, float k, const std::string& title,
                   const std::vector<Mark>& marks, const std::vector<MagmaArea>& magma, Vec2 focus);
    /// The large map over most of the screen: the zone (and an overview of it when it is wider than
    /// the view), the branch's zones, the whole legend, how to close it; `header` at the right of the
    /// title (the danger now). `pan`: world pixels the player dragged it by.
    /// 2.113 `framed` false: inside a frame drawn by the caller (the pause's tab « Carte »): no veil, no panel, no title,
    /// the danger at the top, `closeHint` at the bottom.
    void drawLarge(UIContext& ui, ResourceManager& res, const GameWorld& w, const Rect& r, const std::string& title, const std::string& header,
                   Color headerColor, const std::vector<Mark>& marks, const std::vector<MagmaArea>& magma, Vec2 focus, float pan,
                   const std::vector<ZoneChip>& zones, const std::string& closeHint, bool framed = true);
    /// The world pixels per screen pixel the large map last used (dragging it).
    float largeScale() const { return largeScale_; }

private:
    bool ensure(UIContext& ui, ResourceManager& res, const GameWorld& w);
    void drawTerrain(UIContext& ui, const GameWorld& w, const Rect& dst, const Rect& win, const std::vector<MagmaArea>& magma);
    void drawMarks(UIContext& ui, const Rect& dst, const Rect& win, const std::vector<Mark>& marks, float size);
    /// The legend's items (icons tinted like their marks, labels measured).
    void drawLegend(UIContext& ui, const std::vector<LegendItem>& items, float labelSize);
    const GameWorld* world_ = nullptr;
    TexturePtr terrain_;  // the zone baked at 1/kTexel
    TexturePtr atlas_;
    std::vector<Rect> cells_;  // by Icon
    Rect magmaCell_;
    Rect bounds_;
    float largeScale_ = 1.0f;
};

/// 2.77: in a raid's armory, the name of each power over its tablet (read in data/powers), its icon and
/// its energy cost under it when there is room, whatever the tablet's state (an armory's tablet keeps its
/// power for everyone). Display only. 2.81.2: shared with every level (ui/widgets/PowerLabels.h).
using ArmoryLabel = PowerLabel;
inline std::vector<ArmoryLabel> armoryLabels(UIContext& ui, const GameWorld& w, const WorldView& view) { return powerLabels(ui, w, view, true); }
inline void drawArmoryLabels(UIContext& ui, const std::vector<ArmoryLabel>& labels) { drawPowerLabels(ui, labels); }

}  // namespace raidhud

}  // namespace cosmic
