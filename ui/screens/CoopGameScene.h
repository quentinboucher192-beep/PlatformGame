#pragma once

// 2.62: cooperation (docs/COOP.md): the lobby and the game of a team — every level since 2.121.

#include <memory>
#include <optional>
#include <string>

#include "engine/core/Scene.h"
#include "game/coop/CoopLink.h"
#include "game/coop/CoopProtocol.h"

namespace cosmic {

class GameServices;
class NetCoopLink;
class Texture;

/// 2.146: the sheet a seat's Nova wears — `look`, its player's suit (theirs online, this computer's own), when it is not
/// the default one; else the seat's colours (player 1: Nova's own sheet, nullptr). The lobby's cards and the game the same.
std::shared_ptr<Texture> coopSeatSkin(GameServices& g, int seat, const std::string& look);

/// The game of a team: `link` gives the team frames (LocalCoopLink on one PC).
std::unique_ptr<Scene> makeCoopGame(GameServices& g, CoopSetup setup, std::unique_ptr<CoopLink> link);
/// The lobby (« COOPÉRATION »): the level, the team, the rules; `previous` keeps the team and
/// the level of the game just played; `level` (2.63.5): the level to show first (a community
/// level from NIVEAUX EN LIGNE: « Jouer en coop »).
std::unique_ptr<Scene> makeCoopLobby(GameServices& g, std::optional<CoopSetup> previous = std::nullopt, const std::string& level = {});
/// 0305: the lobby joining at once the online room `roomId` a friend invited this player to (the pause's « Invitation
/// reçue »: the run left for it).
std::unique_ptr<Scene> makeCoopRoomJoin(GameServices& g, const std::string& roomId);
/// 2.145 (tests): what the lobby shows — its levels read, the level chosen (its key, coopLevelKey), where the team plays
/// (0 this PC, 1 the local network, 2 online), the level picker open and the level looked at in it. Nothing when `scene`
/// is not the lobby.
struct CoopLobbyView {
    bool loaded = false;
    std::string chosen;
    int mode = 0;
    bool picking = false;
    std::string looked;
};
std::optional<CoopLobbyView> coopLobbyView(const Scene& scene);
/// 2.144 (docs/COOP.md « Partie suspendue »): the network game this computer left (« Quitter », a lost link) is kept with
/// its world for its rejoin window: whether it is the game of relay `key` ("online:<room>", "lan:<address>") on `seat`,
/// still in its window, and what its link back asks (`ask`: the steps from its world's step only).
bool keptCoopGame(GameServices& g, const std::string& key, int seat, coopnet::ResumeAsk* ask);
/// The kept game back with `link` (its GO came with RESUME): the scene to show, nullptr when there is none.
std::unique_ptr<Scene> resumeCoopGame(GameServices& g, std::unique_ptr<NetCoopLink> link);

}  // namespace cosmic
