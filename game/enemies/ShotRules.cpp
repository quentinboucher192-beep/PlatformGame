#include "game/enemies/ShotRules.h"

#include <algorithm>

namespace cosmic {

namespace {
constexpr const char* kTrails[] = {"", "fire", "ice", "poison"};
}  // namespace

const char* shotTrailId(ShotTrail t) { return kTrails[static_cast<int>(t)]; }

ShotTrail shotTrailFromId(const std::string& id) {
    for (int i = 1; i < 4; ++i)
        if (id == kTrails[i]) return static_cast<ShotTrail>(i);
    return ShotTrail::None;
}

bool ShotRules::any() const { return fuse > 0.0f; }

void ShotRules::write(Json& j) const {
    // Only what is set: the attacks of before keep their JSON (and the fingerprints of the levels).
    if (fuse > 0.0f) j["fuse"] = fuse;
}

void ShotRules::read(const Json& j) {
    fuse = std::clamp(jget<float>(j, "fuse", 0.0f), 0.0f, 10.0f);
}

}  // namespace cosmic
