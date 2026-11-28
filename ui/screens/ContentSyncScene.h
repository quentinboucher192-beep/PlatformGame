#pragma once
// « Nouveaux contenus » (game/online/EnemySync.h): the blocking screen shown while the game downloads the
// entities it misses (natives edited online, entities made online). Over whatever menu is open: nothing under
// it reacts, Échap does nothing; « Jouer hors ligne » closes it after a failure or 30 s without any progress.
// Never during a level (the download waits for the player to leave it).

#include <memory>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "engine/core/Scene.h"

namespace cosmic {

class GameServices;
class UIContext;

namespace contentsync {

/// What the screen says.
struct Texts {
    std::string title = "Nouveaux contenus";
    std::string status;               // « Téléchargement des ennemis… 3 / 7 »
    std::string current;              // the entity under way (its name), "" for none
    std::string info;                 // why the game waits
    std::vector<std::string> errors;  // the files refused
    std::string button;               // « Jouer hors ligne », "" while it is not offered
    float fraction = 0.0f;
};

/// Where everything goes, measured (tests: nothing overlaps, every text holds in its room).
struct Layout {
    Rect panel, title, status, bar, current, info, errors, button;
    float titleSize = 30, statusSize = 20, currentSize = 17, infoSize = 16, errorSize = 15, buttonSize = 18;
    std::vector<std::string> errorLines;  // the errors as drawn (elided to the room, at most a few)
    std::string statusShown, currentShown;
};

Layout layout(UIContext& ui, const Texts& t);
/// Draws it; true when « Jouer hors ligne » was chosen. Its button is « sync/offline ».
bool draw(UIContext& ui, const Texts& t);

}  // namespace contentsync

std::unique_ptr<Scene> makeContentSync(GameServices& g);

}  // namespace cosmic
