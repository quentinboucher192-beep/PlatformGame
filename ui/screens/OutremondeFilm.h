#pragma once
// The Otherworld's film, « L'OUTREMONDE » (docs/OUTREMONDE_ANTICHAMBRE.md § 4): 31 s in five shots, written by
// tools/levelgen/outremonde_film.py (data/outremonde/film_seuil.json and its scenes), drawn with the drawings of
// tools/assetgen/environment/story_outremonde.py (assets/stories/outremonde: the world in section, its luminous sap, its
// vault of roots) and the game's own sheets (Nova, Lumen's stall, a beacon, a crystal chest, the creatures of the roots).
//
// Played once at the end of the Otherworld's entrance tutorial (the Antechamber), before the Threshold; then it stays in
// Collection › Galerie › Films and in ADMINISTRATION › Films. It may always be skipped or left (never locked). Display
// only: no simulation, no replay depends on it; nothing is written by playing it.

#include <functional>
#include <memory>

namespace cosmic {

class GameServices;
class Scene;
struct BossStory;

namespace outremondefilm {

/// The film, read once (nullptr when its files cannot be read: a warning in the log, the game goes on without it).
std::shared_ptr<const BossStory> film();
/// It as a replay (it may be left); nullptr without its files.
std::unique_ptr<Scene> make(GameServices& g);
/// Plays it over the current scene, then `then` once it is closed, whether it was watched to its end, skipped or left
/// (at once when it cannot be read, or in an automated run).
void play(GameServices& g, std::function<void()> then);

}  // namespace outremondefilm

}  // namespace cosmic
