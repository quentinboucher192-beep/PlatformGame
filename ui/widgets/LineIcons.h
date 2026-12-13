#pragma once

// Line icons drawn with the renderer's shapes (no texture): the entries of ADMINISTRATION's side panel, its
// dashboard's cards and its « Aller à… » search. Each icon fills a square box, in one colour, with strokes that
// follow the box's size (crisp at any scale). Unknown ids draw nothing.
//
//   dashboard, players, clans, gifts, campaign, enemies, creations, assets, films, calendar, raids, log,
//   backups, reports, tas, shield (moderation), search, chevron_left, chevron_right, close, site (the management
//   site, 2.148).

#include <string>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {

class UIContext;

namespace lineicon {

/// Draws the icon `id` in `box` (its largest centred square) in `c`.
void draw(UIContext& ui, const std::string& id, const Rect& box, Color c);
/// Whether `id` is one of the icons above.
bool known(const std::string& id);
/// Every id (tests).
const std::vector<std::string>& ids();

}  // namespace lineicon
}  // namespace cosmic
