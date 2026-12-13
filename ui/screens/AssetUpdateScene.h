#pragma once
// The update modal (2.149 « Nouvelles textures », 2.150 « Nouvelles entités natives »; docs/ASSET_OVERRIDES.md,
// docs/online/ENEMY_REVISIONS.md § 6): the blocking modal of an update of the textures replaced from the management
// site (game/online/AssetOverrideSync.h) and of the entities changed online (game/online/EnemySync.h), one or both.
// Opened by openAssetUpdateIfDue() (main.cpp) at a « moment sûr » only (a menu of assetovr::safeScreens, nothing under way), never
// in a level, a raid, a coop game, a replay, a film, the TAS or an editor, nor on the results of a level (the world
// still runs under them). Nothing under it reacts.
//
//   · both kinds: two tabs (« Entités », « Textures »), each its card and its list; one bar, one footer;
//   · an entity: its name, category (« Ennemis · Sylvanox »), state (a tick, or its percentage); the one chosen shows
//     « CE QUI CHANGE » (hit points, speed, each attack's damage and recharge, before → after; the unchanged values
//     dim, left out when they do not fit) and the records choice of its levels;
//   · a file: a thumbnail, the name, what changes, its state; the one chosen shown before and after on a checkerboard;
//   · the bytes downloaded on one bar, then checked and installed; « Continuer » once everything is here; after a
//     failure or a stall « Réessayer » or « Jouer avec l'ancienne version » (the game stays playable offline and tries
//     again later).
// Keyboard (arrows, Q / E, Entrée, Échap), gamepad (D-pad, LB / RB, A, B) and mouse.

#include <memory>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "engine/core/Scene.h"

namespace cosmic {

class GameServices;
class UIContext;

namespace assetupdate {

/// One line of the list (a file, or an entity), as written.
struct Row {
    std::string name;       // a file's name or an entity made online's: drawn as written (`verbatim`); a native's: translated
    bool verbatim = true;
    std::string sub;        // what changes (« Modifiée »…), or the entity's category (« Ennemis · Sylvanox »)
    std::string state;      // « En attente », « 45 % », « Copié »… ("" with `tick`)
    bool tick = false;      // installed: a check mark (drawn: the font has none)
    int tone = 0;           // the state's colour: 0 dim, 1 accent, 2 success, 3 danger
    bool thumbnail = true;  // a picture at its left (the files)
};

/// One line of « CE QUI CHANGE ».
struct Stat {
    std::string label;          // French (« Points de vie », « Frappe sismique : recharge »)
    std::string before, after;  // numbers as the game writes them (« — »: absent)
    bool changed = false;
};

/// The card of the entity chosen.
struct EntityCard {
    std::string name;
    bool verbatim = false;  // an entity made online: its name as written
    std::string category;
    std::string heading = "CE QUI CHANGE", before = "AVANT", after = "APRÈS";
    std::vector<Stat> stats;
    bool comparable = true;  // there is a « before » (false: every value new, none left out as unchanged)
    std::string message;     // above the values (or instead of them): waiting, new entity, refused…
    bool messageDanger = false;
    std::string other;       // « D'autres réglages changent aussi… »
    std::string recordsHead, recordsValue, recordsTail;  // "" head: no records line
    bool recordsReset = false;                           // the value in the warm colour (else the success one)
};

enum class Body { Textures, Entities };

/// What the modal says (French, translated when drawn).
struct Texts {
    std::string title = "Nouvelles textures";
    std::string subtitle;
    std::vector<std::string> tabs;  // empty: one kind only
    std::vector<int> tabBadges;     // a plain count each (negative: UIContext::tabs)
    int tab = 0;
    Body body = Body::Textures;
    // The textures' card.
    std::string counter;  // « 2 sur 3 · nova.png · Modifiée »
    std::string before = "Avant", after = "Après";
    std::string caption;  // under the pictures: the path and size, or why it was refused
    bool captionDanger = false;
    // The entities' card.
    EntityCard entity;
    std::string note;  // under the card and the list: what the update does not change
    std::string step;  // « Téléchargement de nova.png… », « Terminé : 3 textures mises à jour »
    bool stepDanger = false;
    std::string amount;  // « 1,2 Mo / 3,4 Mo · 45 % »
    std::string footer;  // « Ne ferme pas le jeu : l'installation se termine dans un instant. »
    std::vector<Row> rows;
    std::vector<std::string> buttons;  // « Continuer », or « Réessayer » and « Jouer avec l'ancienne version »
    int selected = 0;
    float fraction = 0.0f;
};

/// One row of the list as placed.
struct RowLayout {
    int index = 0;
    Rect box, thumb, name, sub, state;  // `thumb` empty without a picture
    std::string nameShown, subShown;
    float nameSize = 15, subSize = 13, stateSize = 13;
};

/// One line of « CE QUI CHANGE » as placed.
struct StatLayout {
    int index = 0;  // in EntityCard::stats
    Rect label, before, arrow, after;
    std::string labelShown;
};

/// Where everything goes, measured (tests: nothing overlaps, every text holds in its room).
struct Layout {
    Rect panel, icon, title, subtitle;
    float titleSize = 24, subtitleSize = 15;
    Rect tabs;  // empty with one kind only
    Rect card, list;
    // The textures' card.
    Rect counter, beforeLabel, afterLabel, beforeBox, afterBox, arrow, caption;
    std::string counterShown, captionShown;
    float counterSize = 15, labelSize = 12, captionSize = 13;
    // The entities' card.
    Rect entName, entCategory;
    std::string entNameShown, entCategoryShown;
    float entNameSize = 19, entCategorySize = 13;
    Rect heading, colBefore, colAfter;  // « CE QUI CHANGE », « AVANT », « APRÈS » (the columns empty without values)
    float headingSize = 12;
    Rect message;
    float messageSize = 14;
    std::vector<StatLayout> stats;
    float statSize = 15;
    bool unchangedHidden = false;  // the unchanged values left out (they did not fit)
    int statsHidden = 0;           // values not shown (unchanged left out, or changes past the room)
    Rect more;                     // « … et 4 autres changements » (empty when everything is shown)
    std::string moreText, moreShown;
    Rect other;
    float otherSize = 13;
    Rect recordsHead, recordsValue, recordsTail;  // the value after the head on its line, or under it
    std::string recordsHeadShown, recordsValueShown;
    float recordsSize = 13, recordsTailSize = 13;
    // The list.
    float rowH = 52;
    int firstRow = 0, visibleRows = 0;
    std::vector<RowLayout> rows;
    // Under them.
    Rect note;
    float noteSize = 13;
    Rect step, amount, bar;
    std::string stepShown;
    float stepSize = 16, amountSize = 15;
    Rect footer;
    float footerSize = 14;
    std::vector<Rect> buttons;
    float buttonSize = 17;
};

/// `firstRow`: the first row shown (kept so that the selected one is visible; -1: from the selection).
Layout layout(UIContext& ui, const Texts& t, int firstRow = -1);

}  // namespace assetupdate

std::unique_ptr<Scene> makeAssetUpdate(GameServices& g);
/// 2.150: the modal pushed when an update (textures, entities) waits and it is a « moment sûr »
/// (GameServices::atSafeMoment), nothing being typed and the modal not shown yet. True when it was pushed.
bool openAssetUpdateIfDue(GameServices& g);

}  // namespace cosmic
