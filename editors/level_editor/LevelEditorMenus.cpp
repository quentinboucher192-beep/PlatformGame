// Level editor: the menu bar (Fichier, Édition, Affichage, Niveau, Tester, Aide: every item calls the editor's own
// function and shows its real shortcut), the light toolbar beside it, the command palette's files and the status bar.

#include <algorithm>
#include <cmath>
#include <format>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/input/InputManager.h"
#include "game/GameServices.h"
#include "game/levels/ObjectTypes.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

std::string LevelEditorScene::keyText(Action a) const {
    const SDL_Scancode k = g_.app.input().bindings().keyOf(a);
    return k != SDL_SCANCODE_UNKNOWN ? keyName(k) : std::string{};
}

void LevelEditorScene::fitLevel() {
    const float base = viewport_.h / 270.0f;
    const float zx = viewport_.w / (base * std::max(1.0f, level_.bounds.w)), zy = viewport_.h / (base * std::max(1.0f, level_.bounds.h));
    cam_.zoom = std::clamp(std::min(zx, zy) * 0.95f, 0.05f, 8.0f);
    cam_.center = level_.bounds.center();
}

std::vector<shell::Menu> LevelEditorScene::buildMenus() {
    using shell::command;
    using shell::separator;
    using shell::toggle;
    const bool multi = multiDoc();
    const bool editable = !readOnly_;
    const bool sel = !selection_.empty();
    std::vector<shell::Menu> menus;
    const LevelEntry* entry = g_.content.level(level_.id);

    // ---- Fichier
    {
        shell::Menu m{"file", "Fichier", {}};
        m.items.push_back(command("new", "Nouveau niveau…", "Ctrl+N", [this] {
            openNewDialog();
            newFolderTarget_.clear();
        }, multi));
        m.items.push_back(command("open", "Ouvrir…", "Ctrl+O", [this] { focusExplorer(); }, multi));
        m.items.push_back(separator());
        if (campaignMode_) m.items.push_back(command("save", "Publier la révision…", "Ctrl+S", [this] { save(); }));
        else if (retouche_) m.items.push_back(command("save", "Envoyer la retouche", "Ctrl+S", [this] { save(); }));
        else m.items.push_back(command("save", "Enregistrer", "Ctrl+S", [this] { save(); }, editable && dirty_));
        m.items.push_back(command("saveall", "Tout enregistrer", "Ctrl+Maj+S", [this] { saveAll(); }, multi && anyDirty()));
        m.items.push_back(command("copy", readOnly_ ? "Dupliquer pour modifier" : "Enregistrer une copie", "", [this] {
            duplicateForEditing();
            itemsDirty_ = true;
            revealedFile_ = "mine:" + level_.id;
        }, multi));
        m.items.push_back(command("restore", "Restaurer la sauvegarde automatique", "", [this] { restoreAutosave(); }, autosaveAvailable_ && editable));
        m.items.push_back(separator());
        m.items.push_back(command("thumb", "Capturer la vignette", "", [this] { captureThumbnail(); }, editable && !campaignMode_ && !retouche_));
        const fs::path folder = entry ? entry->path.parent_path() : fs::path{};
        m.items.push_back(command("show", "Afficher dans le dossier", "", [this, folder] { showInFolder(folder); }, entry != nullptr));
        m.items.push_back(separator());
        m.items.push_back(command("close", "Fermer l'onglet", "Ctrl+W", [this] { closeDoc(activeDoc_); }, multi));
        shell::MenuItem quit = command("quit", "Quitter l'éditeur", "", [this] { requestQuit(); });
        quit.danger = true;
        m.items.push_back(quit);
        menus.push_back(std::move(m));
    }
    // ---- Édition
    {
        shell::Menu m{"edit", "Édition", {}};
        // "\x1F" "contexte|texte": « Annuler » here is Undo, not Cancel (engine/core/I18n.cpp).
        m.items.push_back(command("undo", "\x1F" "édition|Annuler", "Ctrl+Z", [this] { applyJson(history_.undo()); }, history_.canUndo()));
        m.items.push_back(command("redo", "Rétablir", "Ctrl+Y", [this] { applyJson(history_.redo()); }, history_.canRedo()));
        m.items.push_back(separator());
        m.items.push_back(command("cut", "Couper", "Ctrl+X", [this] { cutSelection(); }, sel && editable));
        m.items.push_back(command("copy", "Copier", "Ctrl+C", [this] { copySelection(); }, sel));
        m.items.push_back(command("paste", "Coller", "Ctrl+V", [this] { paste(cam_.center); }, !clipboard_.empty() && editable));
        m.items.push_back(command("dup", "Dupliquer", "Ctrl+D", [this] { duplicateSelection(); }, sel && editable));
        m.items.push_back(command("delete", "Supprimer", "Suppr", [this] { deleteSelection(); }, sel && editable));
        m.items.push_back(separator());
        m.items.push_back(command("all", "Tout sélectionner", "Ctrl+A", [this] {
            selection_.clear();
            for (const auto& o : level_.objects)
                if (layerEditable(o.layer)) selection_.insert(o.id);
        }, !level_.objects.empty()));
        m.items.push_back(command("none", "Désélectionner", "Échap", [this] { selection_.clear(); }, sel));
        m.items.push_back(separator());
        m.items.push_back(command("group", "Grouper", "Ctrl+G", [this] { groupSelection(true); }, selection_.size() >= 2 && editable));
        m.items.push_back(command("ungroup", "Dégrouper", "Ctrl+Maj+G", [this] { groupSelection(false); }, sel && editable));
        m.items.push_back(command("align", "Aligner et répartir…", "", [this] {
            // A second menu where the first one was: the eight ways (the same as ENTITÉ's buttons).
            static const char* names[] = {"Aligner à gauche", "Centrer horizontalement", "Aligner à droite", "Aligner en haut",
                                          "Centrer verticalement", "Aligner en bas", "Répartir horizontalement", "Répartir verticalement"};
            std::vector<shell::MenuItem> a;
            for (int i = 0; i < 8; ++i) {
                if (i == 3 || i == 6) a.push_back(shell::separator());
                a.push_back(shell::command("a" + std::to_string(i), names[i], "", [this, i] { alignSelection(i); }));
            }
            UIContext& ui = g_.ui;
            const Vec2 at = ui.usingPointer() ? ui.input().mousePos() : Vec2{ui.s(260), ui.s(56)};
            shell_.context.open(at, std::move(a), !ui.usingPointer());
        }, selection_.size() >= 2 && editable));
        m.items.push_back(separator());
        m.items.push_back(command("rotate", "Tourner", keyText(Action::EditorRotate), [this] { rotateSelection(15.0f); }, sel && editable));
        m.items.push_back(command("flip", "Retourner", keyText(Action::EditorFlip), [this] {
            for (auto& o : level_.objects)
                if (selection_.count(o.id)) o.flipX = !o.flipX;
            markChanged("Retourner");
        }, sel && editable));
        m.items.push_back(separator());
        m.items.push_back(toggle("toolsel", "Outil Sélection", keyText(Action::EditorSelect), tool_ == Tool::Select, [this] { tool_ = Tool::Select; }));
        m.items.push_back(toggle("toolpan", "Outil Main", keyText(Action::EditorPan), tool_ == Tool::Pan, [this] { tool_ = Tool::Pan; }));
        menus.push_back(std::move(m));
    }
    // ---- Affichage
    {
        shell::Menu m{"view", "Affichage", {}};
        m.items.push_back(toggle("v.explorer", "Explorateur", "", multi && layout_.shown("panel.explorer", true),
                                 [this] { layout_.setShown("panel.explorer", !layout_.shown("panel.explorer", true)); }, multi));
        m.items.push_back(toggle("v.structure", "Structure", "", layout_.shown("panel.structure", true),
                                 [this] { layout_.setShown("panel.structure", !layout_.shown("panel.structure", true)); }));
        m.items.push_back(toggle("library", "Bibliothèque", "", libraryOpen_, [this] { libraryOpen_ = !libraryOpen_; }));
        m.items.push_back(toggle("props", "Propriétés", "", entityOpen_, [this] { entityOpen_ = !entityOpen_; }));
        m.items.push_back(toggle("map", "Carte", keyText(Action::EditorMinimap), minimapOn_, [this] { minimapOn_ = !minimapOn_; }));
        m.items.push_back(separator());
        m.items.push_back(toggle("grid", "Grille", "", gridOn_, [this] { gridOn_ = !gridOn_; }));
        m.items.push_back(toggle("snap", "Aimanter", keyText(Action::EditorSnap), snapOn_, [this] { snapOn_ = !snapOn_; }));
        m.items.push_back(toggle("links", "Liens", "", overlayLinks_, [this] { overlayLinks_ = !overlayLinks_; }));
        m.items.push_back(toggle("zones", "Zones", "", overlayZones_, [this] { overlayZones_ = !overlayZones_; }));
        m.items.push_back(toggle("coll", "Collisions", "", overlayCollisions_, [this] { overlayCollisions_ = !overlayCollisions_; }));
        m.items.push_back(separator());
        m.items.push_back(command("zin", "Zoom avant", "", [this] { cam_.zoomAt(viewport_, viewport_.center(), 1.25f); }));
        m.items.push_back(command("zout", "Zoom arrière", "", [this] { cam_.zoomAt(viewport_, viewport_.center(), 1.0f / 1.25f); }));
        m.items.push_back(command("z100", "Zoom 100 %", keyText(Action::EditorZoomReset), [this] { cam_.zoom = 1.0f; }));
        m.items.push_back(command("fit", "Tout le niveau", "", [this] { fitLevel(); }));
        m.items.push_back(separator());
        m.items.push_back(command("palette", "Palette de commandes…", "Ctrl+Maj+P", [this] { shell_.palette.open(g_.ui, g_.app.input().lastDevice() != InputDevice::Gamepad); }));
        m.items.push_back(command("reset", "Réinitialiser la disposition", "", [this] {
            layout_.reset();
            libraryOpen_ = entityOpen_ = true;
            layerSettingsOpen_ = false;
            flash("Disposition d'origine rétablie.");
        }));
        menus.push_back(std::move(m));
    }
    // ---- Niveau
    {
        shell::Menu m{"level", "Niveau", {}};
        m.items.push_back(command("settings", "Paramètres du niveau…", "", [this] {
            modal_ = Modal::Settings;
            g_.ratings.requestDraft(level_);  // computed on a worker thread, shown in the dialog
        }));
        m.items.push_back(command("events", "Événements…", "", [this] { modal_ = Modal::Events; }));
        m.items.push_back(command("cine", "Cinématiques…", "", [this] { modal_ = Modal::Cinematics; }));
        m.items.push_back(command("keys", "Touches des pouvoirs…", "", [this] { modal_ = Modal::PowerKeys; }));
        m.items.push_back(separator());
        m.items.push_back(toggle("cycle", "Aperçu du cycle", keyText(Action::EditorCycle), cycleOpen_, [this] { setCycleOpen(!cycleOpen_); },
                                 levelHasClockwork()));
        m.items.push_back(command("check", "Vérifier le niveau", "", [this] {
            leftTab_ = LeftTab::Check;
            layout_.setShown("panel.structure", true);
        }));
        if (campaignMode_) {
            m.items.push_back(separator());
            m.items.push_back(command("publish", "Publier la révision…", "Ctrl+S", [this] { openPublish(); }));
        }
        menus.push_back(std::move(m));
    }
    // ---- Tester
    {
        shell::Menu m{"test", "Tester", {}};
        const std::string key = keyText(Action::EditorTest);
        m.items.push_back(command("start", "Depuis le début", key, [this] { testPlay(false); }));
        m.items.push_back(command("view", "Depuis la vue…", key.empty() ? std::string{} : "Maj+" + key, [this] { testPlay(true); }));
        m.items.push_back(command("sel", "Depuis la sélection", "", [this] {
            if (LevelObject* po = primary())
                testFrom(po->type == "solid" || po->type == "oneway" ? Vec2{po->rect.center().x, po->rect.y} : po->rect.bottomCenter());
        }, primary() != nullptr));
        menus.push_back(std::move(m));
    }
    // ---- Aide
    {
        shell::Menu m{"help", "Aide", {}};
        m.items.push_back(command("keys", "Raccourcis et aide", keyText(Action::EditorHelp), [this] { modal_ = Modal::Help; }));
        m.items.push_back(command("guide", "Guide des pouvoirs", "", [this] { g_.app.pushScene(makePowerGuide(g_)); }));
        m.items.push_back(command("palette", "Palette de commandes…", "Ctrl+Maj+P", [this] { shell_.palette.open(g_.ui, g_.app.input().lastDevice() != InputDevice::Gamepad); }));
        menus.push_back(std::move(m));
    }
    return menus;
}

std::vector<shell::PaletteEntry> LevelEditorScene::paletteFiles() {
    std::vector<shell::PaletteEntry> out;
    if (!multiDoc()) return out;
    if (itemsDirty_) rebuildItems();
    for (const explorer::Item& it : items_) {
        if (it.section != "mine" && it.section != "campaign" && it.section != "imported") continue;
        shell::PaletteEntry e;
        e.label = it.name;
        e.verbatim = it.verbatim;
        e.detail = it.section == "mine" ? "Mes niveaux" : it.section == "campaign" ? "Campagne" : "Importés";
        const std::string ref = it.ref;
        e.action = [this, ref] { openInTab(ref, false); };
        out.push_back(std::move(e));
    }
    return out;
}

// ------------------------------------------------------------------ top bar

void LevelEditorScene::drawToolbar(const Rect& r, const std::vector<shell::Menu>& menus) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.gradientV(r, {18, 26, 50, 255}, {12, 16, 32, 255});
    art.flat({r.x, r.bottom() - 1, r.w, 1}, 0.0f, ui.theme().border);
    ui.pushId("tb");
    const float y = r.y + ui.s(7), h = r.h - ui.s(14);
    float x = r.x + ui.s(14);
    // The brand.
    const float brandW = ui.s(146);
    ui.label("COSMIC STUDIO", {x, r.center().y}, ui.fitFont("COSMIC STUDIO", FontFace::Title, 15, brandW), ui.theme().accent, Align::Left,
             FontFace::Title, VAlign::Middle);
    x += brandW + ui.s(6);
    UIContext::ButtonStyle st;
    st.small = true;
    st.fontSize = 16;
    auto width = [&](const std::string& label, float pad) { return ui.text().measure(label, FontFace::Bold, ui.s(st.fontSize)).x + ui.s(pad); };
    // From the right edge: « Tester (F5) », then « Publier… » for a campaign revision.
    float right = r.right() - ui.s(12);
    const std::string testKey = keyText(Action::EditorTest);
    const std::string testLabel = testKey.empty() ? std::string("Tester") : "Tester (" + testKey + ")";
    const float tw = std::clamp(width(testLabel, 30), ui.s(96), ui.s(190));
    const Rect testR{right - tw, y, tw, h};
    right = testR.x - ui.s(8);
    Rect pubR;
    const char* pubLabel = retouche_ ? "Envoyer la retouche" : "Publier…";  // 2.228: a room of L'Outremonde is sent
    if (campaignMode_ || retouche_) {
        const float pw = width(pubLabel, 30);
        pubR = {right - pw, y, pw, h};
        right = pubR.x - ui.s(8);
    }
    // « Enregistrer » at hand (lit while the level holds changes); a campaign revision has « Publier… », a live project
    // is saved by its room.
    Rect saveR;
    if (!campaignMode_ && !retouche_ && !live_) {
        const float sw = width("Enregistrer", 28);
        saveR = {right - sw, y, sw, h};
        right = saveR.x - ui.s(8);
    }
    // The light tools after the menus: Annuler, Rétablir · Sélection, Main.
    struct QuickTool {
        const char* id;
        const char* label;
        float w;
    };
    std::vector<QuickTool> tools = {{"undo", "\x1F" "édition|Annuler", 0}, {"redo", "Rétablir", 0}, {"sel", "Sélection", 0}, {"pan", "Main", 0}};
    float toolsW = ui.s(10);
    for (QuickTool& t : tools) {
        t.w = std::max(ui.s(62), width(t.label, 24));
        toolsW += t.w + ui.s(4);
    }
    const float liveW = live_ ? std::min(ui.s(420), std::max(0.0f, right - x) * 0.4f) : 0.0f;
    const float menusEnd = shell_.menuBar.draw(ui, r, x, menus, std::max(x + ui.s(60), right - toolsW - liveW - ui.s(12)));
    x = menusEnd + ui.s(12);
    if (x + toolsW <= right - liveW + 0.5f) {
        x += ui.s(4);
        for (size_t i = 0; i < tools.size(); ++i) {
            if (i == 2) x += ui.s(10);
            UIContext::ButtonStyle b = st;
            b.enabled = i == 0 ? history_.canUndo() : i == 1 ? history_.canRedo() : true;
            b.selected = (i == 2 && tool_ == Tool::Select) || (i == 3 && tool_ == Tool::Pan);
            if (ui.button(tools[i].id, {x, y, tools[i].w, h}, tools[i].label, b)) {
                if (i == 0) applyJson(history_.undo());
                else if (i == 1) applyJson(history_.redo());
                else if (i == 2) tool_ = Tool::Select;
                else tool_ = Tool::Pan;
            }
            x += tools[i].w + ui.s(4);
        }
    }
    if (live_ && right - x > ui.s(140)) {
        // A live project: the chat (with its unread counter), then the members.
        const float px = x + ui.s(10);
        const float cw = std::min(ui.s(160), (right - px) * 0.4f);
        drawChatToggle({px, y, cw, h});
        drawPresence({px + cw + ui.s(12), r.y + ui.s(4), right - px - cw - ui.s(12), r.h - ui.s(8)});
    }
    if (campaignMode_ || retouche_) {
        UIContext::ButtonStyle p = st;
        p.primary = true;
        if (ui.button("publish", pubR, pubLabel, p)) {
            if (retouche_) sendRetouche();
            else openPublish();
        }
    }
    if (saveR.w > 0.0f) {
        UIContext::ButtonStyle b = st;
        b.enabled = !readOnly_ && dirty_;
        b.selected = b.enabled;
        if (ui.button("save", saveR, "Enregistrer", b)) save();
    }
    {
        UIContext::ButtonStyle p = st;
        p.primary = true;
        p.fontSize = ui.fitFont(testLabel, FontFace::Bold, 16, tw - ui.s(16), 0.6f);
        if (ui.button("test", testR, ui.elide(testLabel, FontFace::Bold, p.fontSize, tw - ui.s(16)), p)) testPlay(false);
    }
    ui.popId();
}

// ------------------------------------------------------------------ status

void LevelEditorScene::drawStatus(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.flat(r, 0.0f, {6, 9, 20, 255});
    art.flat({r.x, r.y, r.w, 1}, 0.0f, ui.theme().border);
    const Vec2 world = cam_.view(viewport_).toWorld(g_.app.input().mousePos());
    std::vector<shell::StatusItem> left, right;
    {
        shell::StatusItem name;
        name.text = level_.name.empty() ? level_.id : level_.name;
        name.bold = true;
        name.color = ui.theme().text;
        name.verbatim = !(builtinSource_ && readOnlySource_.empty());
        left.push_back(name);
    }
    const size_t n = level_.objects.size();
    left.push_back({std::to_string(n) + (n > 1 ? " objets" : " objet")});
    if (!selection_.empty())
        left.push_back({std::to_string(selection_.size()) + (selection_.size() > 1 ? " sélectionnés" : " sélectionné"), ui.theme().accent});
    left.push_back({std::format("x {:.0f}  y {:.0f}  (tuile {}, {})", world.x, world.y, static_cast<int>(std::floor(world.x / 16)),
                                static_cast<int>(std::floor(world.y / 16)))});
    left.push_back({std::format("Zoom {:.0f} %", cam_.zoom * 100.0f)});
    if (const LevelLayer* l = level_.findLayer(activeLayer_)) left.push_back({"Calque : " + l->name});
    // 2.176: what the mouse does here, now (shortened first when the bar is short).
    {
        const auto& pal = ObjectTypes::palette();
        const bool band = placeEnemy_.empty() && placeDecor_.empty() && paletteIndex_ >= 0 &&
                          paletteIndex_ < static_cast<int>(pal.size()) && rubberBand(pal[paletteIndex_].type);
        // Without the mouse (the last input was a key or the gamepad): what the keys or the gamepad do.
        const bool pad = !ui.usingPointer() && g_.app.input().lastDevice() == InputDevice::Gamepad;
        const bool keys = !ui.usingPointer() && !pad;
        const char* help = placeNova_               ? "Clic, Entrée ou A : tester d'ici · Échap ou B : annuler"  // (the message of its start lasts 4 s)
                           : !pickTarget_.empty()   ? "Clic, ou sa ligne dans Structure : choisir la cible · Échap ou B : annuler"
                           : drag_ == Drag::Create  ? "Relâchez pour poser"
                           : drag_ == Drag::Move    ? (dragCopied_ ? "Relâchez pour poser la copie" : "Relâchez pour déposer · Alt : copier")
                           : drag_ == Drag::Stop || drag_ == Drag::Radius || drag_ == Drag::Tip ? "Relâchez pour régler · Ctrl+Z : annuler"
                           : handleHover_           ? "Glisser la poignée : régler à la souris"
                           : tool_ == Tool::Place && !pad && !keys ? (band ? "Glisser : tracer sa taille · Échap ou bouton Sélection : arrêter de poser"
                                                            : "Clic : poser · Échap ou bouton Sélection : arrêter de poser")
                           : pad                    ? "A : choisir, ou poser au centre de la vue · Y : menu · B : annuler · Stick droit : vue · Gâchettes : zoom"
                           : keys && viewKeys_ && !ui.hasFocus() && tool_ != Tool::Place && pickWave_ < 0  // (there, Échap stops placing or closes the choice)
                               ? (selection_.empty() ? "Les flèches déplacent la vue · Échap : les rendre aux panneaux" : "Les flèches déplacent la vue · Échap : désélectionner")
                           : keys                   ? "Entrée sur un élément de la bibliothèque : le poser au centre de la vue · F10 : menus"
                           : tool_ == Tool::Pan     ? "Glisser : déplacer la vue · Molette : zoom"
                           : !hovered_.empty()      ? "Clic : choisir · Glisser : déplacer · Suppr : effacer"
                                                    : "Glisser : sélectionner une zone · Clic droit : déplacer la vue · Molette : zoom";
        statusHelp_ = help;
        left.push_back({help, ui.theme().accent});
    }
    // Problems found by the checks: a click shows them.
    if (!issues_.empty()) {
        int errors = 0;
        for (const auto& is : issues_) errors += is.error ? 1 : 0;
        shell::StatusItem w;
        w.text = std::to_string(issues_.size()) + (issues_.size() > 1 ? " avertissements" : " avertissement");
        w.onClick = [this] {
            leftTab_ = LeftTab::Check;
            layout_.setShown("panel.structure", true);
        };
        w.danger = errors > 0;
        right.push_back(w);
    }
    shell::StatusItem state;
    if (!pickTarget_.empty()) {
        state.text = "Choisissez un objet cible…";
        state.color = ui.theme().accent;
    } else if (live_) {
        state.text = "En direct · révision " + std::to_string(live_->revision()) + " · opération " + std::to_string(live_->seq()) +
                     (readOnly_ ? " · lecture seule (" + std::string(liveRole_ == "tester" ? "testeur" : "lecteur") + ")" : "");
    } else if (dirty_) {
        state.text = "Modifications non enregistrées";
        state.color = ui.theme().warm;
    } else if (readOnly_) {
        state.text = "Lecture seule";
    } else if (lastSaved_.size() >= 16) {
        // Today: its time; another day: its date.
        state.text = lastSaved_.compare(0, 10, FileUtil::nowString(), 0, 10) == 0 ? "Enregistré à " + lastSaved_.substr(11, 5)
                                                                                    : "Enregistré le " + lastSaved_.substr(0, 10);
    }
    if (!state.text.empty()) right.push_back(state);
    shell::statusBar(ui, r, left, right, 15.0f);
}

}  // namespace cosmic
