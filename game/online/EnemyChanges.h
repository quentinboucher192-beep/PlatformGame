#pragma once
// 2.150 (docs/online/ENEMY_REVISIONS.md § 6): what the update modal says of an entity downloaded from Cosmic Online
// (ui/screens/AssetUpdateScene): « CE QUI CHANGE » between the definition this game played and the new one, the records
// choice of the campaign levels it republished, its category. Pure functions (no network, no screen): tested alone.
// Nothing here is a rule of the simulation: the numbers are read from the definitions, never computed or guessed.

#include <string>
#include <vector>

#include "game/online/EnemyRevisions.h"

namespace cosmic {

class ContentDatabase;
struct EnemyDefinition;

namespace enemychanges {

/// A number as the game writes it in French: at most `decimals` decimals, the trailing zeros dropped, a decimal comma
/// (« 12 », « 2,8 », « 0,35 »). The dictionary writes it with a point in English.
std::string number(float v, int decimals = 2);
/// Seconds: « 2,8 s ».
std::string seconds(float v);

/// One line of « CE QUI CHANGE »: its label (French), the value before and after (« — »: absent on that side).
struct Line {
    std::string label;
    std::string before, after;
    bool changed = false;
};

/// Two definitions of an entity compared: its hit points, its speed (px/s), then each attack's damage and recharge
/// (seconds), the attacks matched by their id (in the new definition's order, those removed after). `before` null:
/// nothing to compare with (an entity made online, new to this game): every « before » is « — », nothing is marked
/// changed and `hasBefore` says so.
struct Comparison {
    std::vector<Line> lines;
    bool hasBefore = false;
    /// Something else differs too (behaviour, look, phases, drops…): said by the modal, not detailed.
    bool otherChanges = false;
    int changedCount() const;
};
Comparison compare(const EnemyDefinition* before, const EnemyDefinition& after);

/// The records choice of the campaign levels an update republished, in a few words (French).
struct Records {
    bool known = false;  // the server said (a server before 2.150 does not: nothing is shown)
    int reset = 0, keep = 0;
    std::string head;   // « Records des niveaux où il apparaît : »
    std::string value;  // « remis à zéro », « gardés », « remis à zéro dans 2 niveaux sur 5 », « inchangés »
    std::string tail;   // « (choix de l'administrateur). Les anciens records restent archivés. »
};
Records records(const std::vector<EnemyLevelRecords>& levels, bool known);
/// The choices of several revisions of one entity merged into `into`: a level reset by any of them is reset.
void mergeLevels(std::vector<EnemyLevelRecords>& into, const std::vector<EnemyLevelRecords>& more);

/// « Ennemis · Sylvanox », « Boss · Glacior, Pyralis », « Ennemis · 3 planètes », or « Ennemis » / « Boss » alone (no
/// planet known). `planets`: their names (French, translated when drawn).
std::string category(bool boss, const std::vector<std::string>& planets);
/// The names of the planets of `levels` (the campaign levels of the content), in the campaign's order, each once.
std::vector<std::string> planetsOf(const ContentDatabase& content, const std::vector<EnemyLevelRecords>& levels);

}  // namespace enemychanges

}  // namespace cosmic
