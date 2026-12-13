#pragma once
// « Nouvelles textures » (2.149, docs/ASSET_OVERRIDES.md): the blocking modal of an update of the textures replaced
// from the management site (game/online/AssetOverrideSync.h). Opened by main.cpp at a « moment sûr » only (a menu of
// assetovr::safeScreens, nothing under way), never in a level, a raid, a coop game, a replay, a film, the TAS or an
// editor. Nothing under it reacts.
//
//   · the files of the update listed (a thumbnail, the name, what changes, its state), the one chosen shown before and
//     after on a checkerboard (an animation's sheet: its first frame);
//   · the bytes and the files downloaded on a bar, then copied (checked) into the player's folder and drawn at once;
//   · « Continuer » once every file is here and drawn; after a failure (no Internet, a server in trouble) « Réessayer »
//     or « Jouer avec l'ancienne version » (nothing changes; the game tries again later);
//   · « Essai de textures » when it is only an administrator's trial, visible in their own game only.
// Keyboard (arrows, Entrée, Échap), gamepad (D-pad, A, B) and mouse.

#include <memory>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "engine/core/Scene.h"

namespace cosmic {

class GameServices;
class UIContext;

namespace assetupdate {

/// One file of the list, as written.
struct Row {
    std::string name;   // the file's name (« nova.png »), drawn as written
    std::string sub;    // what changes (« Modifiée », « Essai »…)
    std::string state;  // « En attente », « 45 % », « Copié »…
    int tone = 0;       // the state's colour: 0 dim, 1 accent, 2 success, 3 danger
};

/// What the modal says (French, translated when drawn).
struct Texts {
    std::string title = "Nouvelles textures";
    std::string subtitle;
    std::string counter;  // « 2 sur 3 · nova.png · Modifiée »
    std::string before = "Avant", after = "Après";
    std::string caption;  // under the pictures: the path and size, or why it was refused
    bool captionDanger = false;
    std::string note = "Affichage seulement : tes records et tes replays ne changent pas.";
    std::string step;     // « Téléchargement de nova.png… », « Terminé : 3 textures mises à jour »
    bool stepDanger = false;
    std::string amount;   // « 1,2 Mo / 3,4 Mo · 45 % »
    std::string footer;   // « Ne ferme pas le jeu : la copie se termine dans un instant. »
    std::vector<Row> rows;
    std::vector<std::string> buttons;  // « Continuer », or « Réessayer » and « Jouer avec l'ancienne version »
    bool buttonsEnabled = true;
    int selected = 0;
    float fraction = 0.0f;
};

/// One row of the list as placed.
struct RowLayout {
    int index = 0;
    Rect box, thumb, name, sub, state;
    std::string nameShown, subShown;
    float nameSize = 15, subSize = 13, stateSize = 13;
};

/// Where everything goes, measured (tests: nothing overlaps, every text holds in its room).
struct Layout {
    Rect panel, icon, title, subtitle;
    float titleSize = 24, subtitleSize = 15;
    Rect card, counter, beforeLabel, afterLabel, beforeBox, afterBox, arrow, caption;
    std::string counterShown, captionShown;
    float counterSize = 15, labelSize = 12, captionSize = 13;
    Rect list, note;
    float noteSize = 13, rowH = 52;
    int firstRow = 0, visibleRows = 0;
    std::vector<RowLayout> rows;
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

}  // namespace cosmic
