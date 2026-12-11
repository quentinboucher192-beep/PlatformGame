#pragma once
// Raid « L'Horloger » (docs/HORLOGER.md « La Montée, l'Horloger et l'Innommé »): the films of its end, written by
// tools/levelgen/raid_montee.py (data/raids/horloger_innomme_*.json and their scenes), drawn with the Horloger's own film
// drawings (assets/animations/stories/horloger_*) and the Innommé's sheet:
//
// * « La révélation »: the Horloger in his workshop turns round, then opens the window on the silhouette behind the six worlds;
// * « L'apparition »: the entity out of time comes out of the dome;
// * « L'Innommé repoussé »: the victory (pushed back behind the watch, never destroyed), then « Après le générique »: the
//   Horloger alone, a pocket watch with a seventh hand, « Tic. Tac. À SUIVRE. ».
//
// Played over the raid's combat (which keeps running) for everyone of the instance at the step its victory is known; they
// stay in the Collection (« Films ») and in ADMINISTRATION › Films. Display only: no simulation, no replay depends on them.

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace cosmic {

class GameServices;
class Scene;
struct BossStory;

namespace horlogerfilm {

/// The films of the end, by id (« horloger_innomme_revelation », « …_apparition », « …_victoire », « …_generique »), read once
/// (nullptr when its files cannot be read).
std::shared_ptr<const BossStory> film(const std::string& id);
/// Their ids, in the order they are told.
const std::vector<std::string>& ids();
/// The victory, then the scene after the credits, then `then` (also when the films cannot be read, or in an automated run).
/// Both are then in this player's Collection.
void playVictory(GameServices& g, bool overRaid, std::function<void()> then);
/// The arrival in the workshop: the revelation, then the apparition, at this player's first entry (Progression::horlogerFilms;
/// noted at once: a reconnection does not play them again). `overRaid`: the raid keeps running under them (online); a local
/// test waits. Whether a film was pushed.
bool playArrival(GameServices& g, bool overRaid);
/// The bit of `id` in Progression::horlogerFilms (0 when unknown).
int bit(const std::string& id);
/// One of them as a replay (it may be left); nullptr without its files.
std::unique_ptr<Scene> make(GameServices& g, const std::string& id);

}  // namespace horlogerfilm

}  // namespace cosmic
