// Level editor, a room of L'Outremonde touched up (2.228, docs/OUTREMONDE_VOYAGE.md « Éditer une salle »): opened from
// the game's admin mode on the room Nova stands in (outremonde::salleAEditer), edited alone and tested alone, then sent
// to Cosmic Online (POST /outremonde/retouches) instead of being saved as a player level. The server checks it again
// (outremondeRetouches.ts); the generator puts it back in the world (tools/levelgen/outremonde.py).

#include "CosmicVersion.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/outremonde/Retouche.h"
#include "ui/screens/Navigation.h"

namespace cosmic {

std::unique_ptr<Scene> makeLevelEditorRetouche(GameServices& g, LevelData room) {
    auto s = std::make_unique<LevelEditorScene>(g, std::string{});
    s->goRetouche(std::move(room));
    return s;
}

void LevelEditorScene::goRetouche(LevelData room) {
    retouche_ = std::make_unique<RetoucheEdit>();
    retouche_->room = std::move(room);
}

void LevelEditorScene::sendRetouche() {
    if (!retouche_) return;
    if (retouche_->sending) {
        flash("Envoi en cours…");
        return;
    }
    autosave();  // the draft stays on this computer whatever the answer
    if (const std::vector<std::string> hors = outremonde::horsDeLaSalle(level_); !hors.empty()) {
        // Another room's then: never sent. Selected, to be put back.
        selection_.clear();
        selection_.insert(hors.begin(), hors.end());
        flash(i18n::tr("Hors de la salle, à remettre dedans :") + " " + i18n::keep(std::to_string(hors.size())), true);
        return;
    }
    Json body = outremonde::retoucheDe(level_);
    body["version"] = COSMIC_VERSION_STRING;
    retouche_->sending = true;
    flash("Envoi de la retouche…");
    g_.online.send("POST", "/api/v1/outremonde/retouches", body, OnlineService::guard(life_, [this](const ApiResult& r) {
                       if (!retouche_) return;
                       retouche_->sending = false;
                       if (r.ok) {
                           retouche_->sent = true;
                           dirty_ = false;
                           std::error_code ec;  // the server keeps it now: no draft offered again
                           fs::remove(Paths::autosaveDir() / (FileUtil::slugify(level_.id) + ".json"), ec);
                           autosaveAvailable_ = false;
                           flash("Retouche envoyée : le site la montre (Admin › Config › Retouches des salles).");
                       } else {
                           flash(i18n::tr("Pas envoyée :") + " " + i18n::tr(r.message), true);  // the server's words, translated when known
                       }
                   }));
}

}  // namespace cosmic
