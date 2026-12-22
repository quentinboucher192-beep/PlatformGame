#pragma once

#include <cstdint>
#include <unordered_set>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {

/// 2.52: arrows on the border of the screen towards the enemies already met that are out of
/// view, one per pack (with « ×N » when it holds several). Display only: the simulation never
/// sees them (GameScene draws them; Paramètres › Jeu turns them off). The boss has its own
/// arrow (GameScene::drawBossArrow).
namespace EnemyArrows {

/// Where the arrows may go and their sizes (screen pixels; the defaults are the game's at 1080p).
struct Layout {
    Rect screen;                   // the whole screen
    float inset = 41.0f;           // from the screen's border to the centre of an arrow
    float arrowSize = 54.0f;       // side of an arrow's square
    Vec2 badgeSize{56.0f, 32.0f};  // the widest count (« ×N »), next to its arrow on the inner side
    float gap = 6.0f;              // kept free around an arrow and its count
    /// Along the border: enemies whose directions (from the screen's centre) meet it closer
    /// than `packGap` form one pack, a pack covering at most `packSpan` of it.
    float packGap = 120.0f;
    float packSpan = 360.0f;
    std::vector<Rect> keepOut;     // HUD elements, the boss arrow…: never under an arrow nor a count
    /// 2.131: the badge beside a single target's arrow too (TeamArrows writes a teammate's name and distance there,
    /// `badgeSize` measured for it).
    bool badgeAlways = false;
};

struct Arrow {
    Vec2 pos;            // centre of the arrow, `inset` inside the border
    float angle = 0.0f;  // radians (0: right, y down), from the arrow towards the pack's centre
    int count = 0;       // enemies of the pack
    Vec2 target;         // centre of the pack (barycentre of its enemies), screen pixels
    Rect box;            // the arrow's square
    Rect badge;          // where its count is written (empty for a single enemy, unless Layout::badgeAlways)
    Rect area;           // all it covers (arrow, count and the gap around them)
};

/// The arrows towards the enemies whose boxes (screen pixels) are `enemies`. None for an enemy
/// on screen, even partly. The others form packs by where their direction from the screen's
/// centre meets the border; one arrow per pack, on that border where the line towards the
/// pack's barycentre meets it, turned towards that barycentre. An arrow (with its count) over
/// a keep-out area slides along the border to the nearest free place (none: not shown); two
/// arrows that would touch become one, for both packs. Sorted clockwise from the top left.
std::vector<Arrow> layout(const Layout& l, const std::vector<Rect>& enemies);

/// 2.62.2: how the arrow of an enemy out of view looks. An enemy of the ambush being fought
/// has the ambush's (violet, the colour of its counter in the HUD), met or not; any other
/// enemy keeps the usual one (amber, once met), during an ambush too.
struct Look {
    const char* texture;  // the arrow's image
    Color count;          // the frame and the text of its « ×N »
};
Look look(bool ofActiveAmbush);
constexpr Color kAmbushColor{196, 140, 255, 255};
constexpr Color kUsualColor{255, 179, 71, 255};  // the theme's « warm »

/// 2.192: how far an arrow reaches (Paramètres › Jeu, GameplaySettings::enemyArrowReach and teamArrowReach):
/// `screen` and `rooms` screens around it.
constexpr Rect around(const Rect& screen, int rooms) {
    const float n = static_cast<float>(rooms);
    return {screen.x - n * screen.w, screen.y - n * screen.h, (2.0f * n + 1.0f) * screen.w, (2.0f * n + 1.0f) * screen.h};
}

/// The enemies already met during this attempt: seen on screen (alive, awake) at least once.
/// A dead enemy, or one no longer in the level, is forgotten: back, it has to be seen again.
class Tracker {
public:
    struct Enemy {
        uint32_t uid = 0;
        Rect box;           // screen pixels
        bool shown = true;  // alive, awake and not a boss (the boss has its own arrow)
    };
    /// Notes the enemies on screen now; returns the boxes of those met that are out of it and (2.192) within
    /// `reach`: touching one of its boxes (screen pixels; null: any distance). Too far, an enemy stays met: its
    /// arrow is back as soon as it is within reach again.
    std::vector<Rect> update(const Rect& screen, const std::vector<Enemy>& enemies, const std::vector<Rect>* reach = nullptr);
    bool met(uint32_t uid) const { return met_.count(uid) > 0; }
    size_t size() const { return met_.size(); }
    void reset() { met_.clear(); }

private:
    std::unordered_set<uint32_t> met_;
};

}  // namespace EnemyArrows

}  // namespace cosmic
