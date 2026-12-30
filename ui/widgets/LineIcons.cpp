#include "ui/widgets/LineIcons.h"

#include <algorithm>

#include "engine/core/Application.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::lineicon {

namespace {

/// The sheet made by tools/assetgen/line_icons.py: one 64 px white frame per id, in the order of ids().
constexpr const char* kSheet = "ui/line_icons.png";
constexpr float kFrame = 64.0f;

}  // namespace

const std::vector<std::string>& ids() {
    static const std::vector<std::string> v = {"dashboard", "players", "clans",   "gifts",   "campaign", "enemies",      "creations",
                                               "assets",    "films",   "calendar", "raids",   "log",      "backups",      "reports",
                                               "tas",       "shield",  "search",  "chevron_left", "chevron_right", "close", "site",
                                               "play",      "pause",   "step_back", "step_forward", "music", "sound"};
    return v;
}

bool known(const std::string& id) {
    const auto& v = ids();
    return std::find(v.begin(), v.end(), id) != v.end();
}

void draw(UIContext& ui, const std::string& id, const Rect& box, Color c) {
    const float side = std::min(box.w, box.h);
    if (side <= 1.0f) return;
    const auto& v = ids();
    const auto it = std::find(v.begin(), v.end(), id);
    if (it == v.end()) return;
    TexturePtr tex = ui.app().resources().texture(kSheet, false);
    if (!tex) return;
    const Rect src{kFrame * static_cast<float>(it - v.begin()), 0.0f, kFrame, kFrame};
    const Rect sq{box.center().x - side * 0.5f, box.center().y - side * 0.5f, side, side};
    ui.r().drawTexture(*tex, &src, sq, c);
}

const char* sheetPath() { return kSheet; }

}  // namespace cosmic::lineicon
