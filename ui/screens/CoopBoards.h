#pragma once

// 2.121: the Duo and Trio boards of a level as the cooperation reads them (docs/COOP.md § 6, § 13): an EXTRÊME
// level's are by progression (GET /coop/board, the « course à la vérification »), every other level's by time
// (GET /coop/times/board) — per team size, never mixed with solo, per version of the level. Shared by the end
// of a team's game, the time board's own screen, CLASSEMENTS and a community level's page.

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "engine/core/Json.h"

namespace cosmic {

class GameServices;
class Scene;
struct CoopSetup;
struct LevelData;

namespace coopboard {

/// A level's Duo or Trio board.
struct Ref {
    bool extreme = false;   // by progression (EXTRÊME), else by time
    std::string kind;       // « official » (campaign) or « community »
    std::string levelId;    // the campaign's id, or the community level's online id
    std::string levelHash;  // official: the revision played (its fingerprint); "" : the current one
    int version = 0;        // community: the version played; 0 : the current one
    int size = 2;           // 2 Duo, 3 Trio
    std::string title;      // the level's name, shown on the board's screen
};

/// The board of a team's game: its level (campaign or community, its version), its team size.
Ref of(const CoopSetup& setup, const LevelData& level, const std::string& levelHash, int teamSize);
/// The request of a board (GET /coop/board or GET /coop/times/board).
std::string query(const Ref& r);
/// « Classement Duo » / « Classement Trio ».
std::string label(int size);
/// The best team of a board's answer, or that there is none: « Classement Duo : 1re équipe Nova + Lyra · 1:23.456 ».
std::string bestLine(const Ref& r, const Json& data);
/// A board's answer, a team's names: « Nova · Lyra ».
std::string teamNames(const Json& entry);
/// The replay of a team's time (an entry of GET /coop/times/board), downloaded then played; `status` says
/// how it goes (« Téléchargement du replay… », why it cannot be watched, "" once shown).
void watchTime(GameServices& g, const Json& entry, int size, std::weak_ptr<int> life, std::function<void(const std::string&)> status);

}  // namespace coopboard

/// 2.121: the Duo / Trio TIME board of a level that is not EXTRÊME, over the current screen (Duo and Trio
/// tabs; each team's best time, its date, its replay; the player's own place and attempts waiting).
std::unique_ptr<Scene> makeCoopTimeBoard(GameServices& g, coopboard::Ref ref);

}  // namespace cosmic
