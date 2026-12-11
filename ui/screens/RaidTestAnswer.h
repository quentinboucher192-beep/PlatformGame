#pragma once

// 2.121: answering an administrator's invitation to a test of a raid (docs/RAIDS.md « Tester avec des
// joueurs invités »), the same from its window (RaidTestInviteScene, opened from NOTIFICATIONS) and from the
// co-op lobby's « Invitations reçues », where players look for their invitations.

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "engine/core/Json.h"
#include "ui/screens/Navigation.h"

namespace cosmic {

class GameServices;

namespace raidtest {

/// What the test is, from its settings (the raid, the branch and zone named from this game's data; a whole raid: its
/// players and groups as the test builds them).
std::string describe(const Json& invitation);
/// 0305: « Test d'Asterion » or « Test de L'Horloger » (the raid the test plays: raids::horlogerTest).
std::string testTitle(const Json& invitation);

/// The state of an invitation at `now` (seconds, UTC): « acceptée » (only to come back while the test lasts),
/// « expire dans 2:31 », or « expirée »; `open`: whether it can still be answered (or come back to).
std::string stateText(const Json& invitation, int64_t now, bool* open = nullptr);

/// « Accepter et rejoindre » (`yes`: the server checks this game's fingerprint: the same version and rules as
/// the test) or « Refuser ». `done(error, join)`: the server's message when it failed ("" when answered) and,
/// accepted, the test to join (makeRaidTestJoin). Nothing is called once `life` is gone.
void answer(GameServices& g, const std::shared_ptr<int>& life, const Json& invitation, bool yes,
            std::function<void(const std::string& error, std::optional<RaidTestJoin> join)> done);

}  // namespace raidtest
}  // namespace cosmic
