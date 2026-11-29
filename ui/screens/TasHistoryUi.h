#pragma once

// « Historique des TAS » (docs/TAS.md « Historique des TAS »): every revision of a level's TAS (the machine's
// run published again and again by the administrators, ui/screens/TasRevisions.h), per category: its time, its
// date, its gain over the previous one, what this game can do with it, and « Regarder » / « Comparer » for
// the ones played again here. Opened from the TAS sheet (« Historique… ») and from the rankings (NIVEAU).

#include <memory>
#include <string>

#include "engine/core/Scene.h"
#include "game/online/OnlineTypes.h"
#include "game/online/Replay.h"
#include "ui/screens/TasRevisions.h"

namespace cosmic {

class GameServices;

namespace tasui {

std::unique_ptr<Scene> makeHistory(GameServices& g, const std::string& levelId, RunCategory c);
/// Opens it when the level has a TAS or a history in `c` (else in another category that has one); false when none.
bool openHistory(GameServices& g, const std::string& levelId, RunCategory c);
/// Whether the level has anything to show there (a TAS here, or a revision in its history).
bool hasHistory(GameServices& g, const std::string& levelId);
/// A revision played again here, in the replay viewer from `at` seconds (its gap: the other revisions,
/// my record…). False when it is not playable.
bool watchRevision(GameServices& g, const tas::Revision& r, double at = 0.0);
/// « Comparer deux replays » with the revision as A, and as B the current TAS (the previous revision when it
/// is the current one, else my record): both can be changed there.
void compareRevision(GameServices& g, const tas::Revision& r);

}  // namespace tasui

/// The replay viewer on a revision's replay (ui/screens/ReplayScene.cpp): « TAS n°3 · 1:13,250 · 28/11 · ANY% ».
std::unique_ptr<Scene> makeTasRevisionViewer(GameServices& g, ReplayData replay, const tas::Revision& r, double at);

}  // namespace cosmic
