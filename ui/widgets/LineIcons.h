#pragma once

// Line icons: the entries of ADMINISTRATION's side panel, its dashboard's cards and its « Aller à… » search.
// Each one is a white frame of ui/line_icons.png (tools/assetgen/line_icons.py, ×4 beside for the site), tinted
// and drawn in the largest centred square of its box. Unknown ids draw nothing.
//
//   dashboard, players, clans, gifts, campaign, enemies, creations, assets, films, calendar, raids, log,
//   backups, reports, tas, shield (moderation), search, chevron_left, chevron_right, close, site (the management
//   site, 2.148); filled: play, pause, step_back, step_forward, music, sound.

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
/// The sheet the icons come from (one 64 px frame per id, in the order of ids()).
const char* sheetPath();

}  // namespace lineicon
}  // namespace cosmic
