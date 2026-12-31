// Enemy editor: the menu bar (Fichier, Édition, Affichage, Entité, Tester, Aide: every item calls the editor's own
// function and shows its real shortcut), the top bar around it, the tabs of the entities open, the status bar, the
// view with no entity open and the command palette's entries (docs/EDITORS.md « Éditeur d'ennemis »).

#include <algorithm>
#include <cmath>
#include <format>

#include "editors/enemy_editor/EnemyEditorScene.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/input/InputManager.h"
#include "game/GameServices.h"
#include "game/enemies/Enemy.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

void EnemyEditorScene::setTab(int tab, bool parts) {
    tab_ = std::clamp(tab, 0, 7);
    if (tab_ == 6) bossParts_ = parts && hasHitParts();
    layout_.setShown("props", true);
}

std::vector<shell::Menu> EnemyEditorScene::buildMenus() {
    using shell::command;
    using shell::separator;
    using shell::toggle;
    const bool doc = hasDoc();
    const bool multi = multiDoc();
    const EnemyEditAccess acc = access();
    std::vector<shell::Menu> menus;
    auto openPalette = [this] { shell_.palette.open(g_.ui, g_.app.input().lastDevice() != InputDevice::Gamepad); };

    // ---- Fichier
    {
        shell::Menu m{"file", "Fichier", {}};
        if (multi) {
            m.items.push_back(command("new", "Nouvelle entité", "Ctrl+N", [this] { newEnemy(false); }));
            m.items.push_back(command("open", "Ouvrir…", "Ctrl+O", [this] { focusExplorer(); }));
            m.items.push_back(separator());
            m.items.push_back(command("save", "Enregistrer", "Ctrl+S", [this] { saveEnemy(); }, doc && acc.save && dirty_));
            m.items.push_back(command("saveall", "Tout enregistrer", "Ctrl+Maj+S", [this] { saveAll(); }, anyDirty()));
            m.items.push_back(command("dup", acc.save || !doc ? "Dupliquer" : "Dupliquer pour modifier", "Ctrl+D",
                                      [this] { duplicateEntity(selectedId_); }, doc));
            m.items.push_back(command("export", "Exporter…", "", [this] { exportEntity(selectedId_); }, doc && acc.save && !exporting_.valid()));
            m.items.push_back(command("show", "Afficher dans le dossier", "", [this] { showInFolder(folderOf(selectedId_)); },
                                      doc && !folderOf(selectedId_).empty() && !opener_.pending()));
            m.items.push_back(separator());
            shell::MenuItem del = command("delete", "Supprimer…", "", [this] { askDelete(selectedId_); }, doc && acc.remove);
            del.danger = true;
            m.items.push_back(del);
            m.items.push_back(separator());
            m.items.push_back(command("close", "Fermer l'onglet", "Ctrl+W", [this] { closeDoc(activeDoc_); }, doc));
            m.items.push_back(command("levels", "Éditeur de niveaux", "", [this] { leave([this] { g_.app.switchScene(makeLevelEditor(g_, "")); }); }));
            shell::MenuItem q = command("quit", "Quitter", "Échap", [this] { quit(); });
            q.danger = true;
            m.items.push_back(q);
        } else {
            // ADMINISTRATION › Ennemis: one entity, published online.
            m.items.push_back(command("publish", "Publier…", "Ctrl+S", [this] { openPublish(); }, doc && acc.publish && dirty_));
            if (acc.parts) m.items.push_back(command("parts", "Enregistrer les parties", "", [this] { saveParts(); }, partsDirty_));
            m.items.push_back(command("revert", "Annuler les modifications", "", [this] {
                select(selectedId_);
                flash("Modifications annulées");
            }, doc && dirty_));
            m.items.push_back(separator());
            m.items.push_back(command("quit", "Retour", "Échap", [this] { quit(); }));
        }
        menus.push_back(std::move(m));
    }
    // ---- Édition (the history of the entity shown; a read-only one has none)
    {
        shell::Menu m{"edit", "Édition", {}};
        // "\x1F" "édition|Annuler": « Annuler » here is Undo, not Cancel (engine/core/I18n.cpp).
        m.items.push_back(command("undo", "\x1F" "édition|Annuler", "Ctrl+Z", [this] { undo(); }, doc && acc.fields && history_.canUndo()));
        m.items.push_back(command("redo", "Rétablir", "Ctrl+Y", [this] { redo(); }, doc && acc.fields && history_.canRedo()));
        menus.push_back(std::move(m));
    }
    // ---- Affichage
    {
        shell::Menu m{"view", "Affichage", {}};
        if (multi) {
            m.items.push_back(toggle("explorer", "Explorateur", "", layout_.shown("explorer", true),
                                     [this] { layout_.setShown("explorer", !layout_.shown("explorer", true)); }));
            m.items.push_back(toggle("info", "Fiche de l'entité", "", layout_.shown("info", true),
                                     [this] { layout_.setShown("info", !layout_.shown("info", true)); }, layout_.shown("explorer", true)));
        }
        m.items.push_back(toggle("props", "Propriétés", "", layout_.shown("props", true), [this] { layout_.setShown("props", !layout_.shown("props", true)); }));
        m.items.push_back(toggle("arena", "Arène de test", "", layout_.shown("arena", true), [this] { layout_.setShown("arena", !layout_.shown("arena", true)); }));
        m.items.push_back(toggle("ranges", "Afficher hitbox et portées", "", showRanges_, [this] { showRanges_ = !showRanges_; }));
        m.items.push_back(separator());
        m.items.push_back(command("palette", "Palette de commandes…", "Ctrl+Maj+P", openPalette));
        m.items.push_back(command("reset", "Réinitialiser la disposition", "", [this] {
            layout_.reset();
            flash("Disposition d'origine rétablie.");
        }));
        menus.push_back(std::move(m));
    }
    // ---- Entité: the sections of its properties
    {
        shell::Menu m{"entity", "Entité", {}};
        static const char* names[] = {"Général", "IA", "Attaques", "Pouvoirs", "Résistances", "Butin"};
        for (int i = 0; i < 6; ++i)
            m.items.push_back(toggle("t" + std::to_string(i), names[i], "", tab_ == i, [this, i] { setTab(i); }, doc));
        const bool parts = doc && hasHitParts();
        m.items.push_back(toggle("t6", parts ? "Boss › Phases et réglages" : "Boss", "", tab_ == 6 && !(parts && bossParts_), [this] { setTab(6, false); }, doc));
        if (parts) m.items.push_back(toggle("t6p", "Boss › Parties (où frapper)", "", tab_ == 6 && bossParts_, [this] { setTab(6, true); }));
        m.items.push_back(toggle("t7", "<dev>", "", tab_ == 7, [this] { setTab(7); }, doc));
        if (multi && doc && acc.readOnly()) {
            m.items.push_back(separator());
            m.items.push_back(command("dupedit", "Dupliquer pour modifier", "", [this] { duplicateToEdit(); }));
        }
        menus.push_back(std::move(m));
    }
    // ---- Tester: the arena and the preview
    {
        shell::Menu m{"test", "Tester", {}};
        const bool arena = doc && layout_.shown("arena", true);
        m.items.push_back(toggle("play", "Jouer dans l'arène", "", controlPlayer_, [this] { controlPlayer_ = true; }, arena && !controlPlayer_));
        m.items.push_back(command("reset", "Réinitialiser l'arène", "", [this] { arenaDirty_ = true; }, arena));
        m.items.push_back(toggle("god", "Joueur invulnérable", "", godMode_, [this] { godMode_ = !godMode_; }, arena));
        if (doc && !work_.attacks.empty()) {
            m.items.push_back(separator());
            for (size_t i = 0; i < work_.attacks.size() && i < 12; ++i)
                m.items.push_back(command("a" + std::to_string(i), "Tester : " + work_.attacks[i].name, "", [this, i] {
                    selectedAttack_ = static_cast<int>(i);
                    testAttack();
                }, arena && arena_ != nullptr));
        }
        m.items.push_back(separator());
        m.items.push_back(toggle("anim", "Lecture de l'animation", "", previewPlaying_, [this] { previewPlaying_ = !previewPlaying_; }, doc));
        m.items.push_back(command("replay", "Rejouer l'animation", "", [this] {
            const auto clips = clipNames();
            if (!clips.empty()) previewAnim_.play(clips[static_cast<size_t>(std::clamp(previewClip_, 0, static_cast<int>(clips.size()) - 1))], true);
        }, doc && anim_ != nullptr));
        menus.push_back(std::move(m));
    }
    // ---- Aide
    {
        shell::Menu m{"help", "Aide", {}};
        m.items.push_back(command("keys", "Raccourcis clavier…", "", [this] { showShortcuts(); }));
        m.items.push_back(command("guide", "Guide des pouvoirs", "", [this] { g_.app.pushScene(makePowerGuide(g_)); }));
        m.items.push_back(command("palette", "Palette de commandes…", "Ctrl+Maj+P", openPalette));
        menus.push_back(std::move(m));
    }
    return menus;
}

void EnemyEditorScene::showShortcuts() {
    // Each line a sentence of its own (translated line by line); only the keys this editor really reads.
    const std::string text = i18n::tr("Ctrl+N : nouvelle entité · Ctrl+O : ouvrir (le filtre de l'explorateur)") + "\n" +
                             i18n::tr("Ctrl+S : enregistrer · Ctrl+Maj+S : tout enregistrer · Ctrl+D : dupliquer") + "\n" +
                             i18n::tr("Ctrl+Z / Ctrl+Y : annuler / rétablir") + "\n" +
                             i18n::tr("Ctrl+Tab : onglet suivant · Ctrl+W : fermer l'onglet") + "\n" +
                             i18n::tr("Explorateur : Entrée ou double clic ouvre, clic du milieu dans un nouvel onglet, F2 renomme, Suppr supprime") +
                             "\n" + i18n::tr("F10 ou Alt : les menus · Ctrl+Maj+P : la palette de commandes") + "\n" +
                             i18n::tr("Touche Menu, Maj+F10 ou Y de la manette : le menu de la ligne choisie") + "\n" +
                             i18n::tr("Arène : un clic dedans pilote Nova, Échap rend la main");
    std::vector<shell::ConfirmButton> b;
    b.push_back({"Fermer", {}, true, false, true});
    shell_.confirm.open(i18n::tr("Raccourcis de l'éditeur d'entités"), text, std::move(b), true);
}

std::vector<shell::PaletteEntry> EnemyEditorScene::paletteEntries() {
    std::vector<shell::PaletteEntry> out;
    if (!multiDoc()) return out;
    for (const explorer::Item& it : items_) {
        if (it.section == "recent") continue;
        shell::PaletteEntry e;
        e.label = it.name;
        e.verbatim = it.verbatim;
        e.detail = it.section == "mine" ? "Mes entités" : it.section == "online" ? "Créées en ligne" : "Natives";
        const std::string ref = it.ref;
        e.action = [this, ref] { openEntity(ref, false); };
        out.push_back(std::move(e));
    }
    return out;
}

// ------------------------------------------------------------------ top bar

void EnemyEditorScene::drawTopBar(const Rect& r, const std::vector<shell::Menu>& menus, bool back) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.gradientV(r, {18, 26, 50, 255}, {12, 16, 32, 255});
    art.flat({r.x, r.bottom() - 1, r.w, 1}, 0.0f, ui.theme().border);
    ui.pushId("ee");
    const float y = r.y + ui.s(7), h = r.h - ui.s(14);
    float x = r.x + ui.s(14);
    // The brand, as in the level editor: the two editors are one program.
    {
        const std::string brand = "COSMIC STUDIO";
        const float brandW = ui.s(146);
        const float bs = ui.fitFont(brand, FontFace::Title, 15, brandW);
        ui.label(brand, {x, r.center().y}, bs, ui.theme().accent, Align::Left, FontFace::Title, VAlign::Middle);
        shellLayout_.texts.push_back({brand, {x, r.y, brandW, r.h}, ui.s(bs), FontFace::Title, false});
        x += brandW + ui.s(6);
    }
    UIContext::ButtonStyle st;
    st.small = true;
    st.fontSize = 16;
    auto width = [&](const std::string& label, float pad) { return ui.text().measure(label, FontFace::Bold, ui.s(st.fontSize)).x + ui.s(pad); };
    // From the right edge: « Quitter » (« Retour » in the administration), then the main action.
    float right = r.right() - ui.s(12);
    const std::string quitLabel =
        admin_ ? (confirmQuit_ ? (dirty_ ? "Quitter sans publier" : "Quitter sans enregistrer") : "Retour") : "Quitter";
    const float qw = std::max(ui.s(96), width(quitLabel, 30));
    const Rect quitR{right - qw, y, qw, h};
    right = quitR.x - ui.s(8);
    const EnemyEditAccess acc = access();
    std::string mainLabel;
    UIContext::ButtonStyle p = st;
    if (hasDoc() && acc.publish) {
        mainLabel = "Publier…";
        p.primary = dirty_;
        p.enabled = dirty_;
    } else if (hasDoc() && acc.save) {
        mainLabel = dirty_ ? "Enregistrer*" : "Enregistrer";
        p.primary = dirty_;
    }  // a read-only native: « Dupliquer pour modifier » is on its banner (as in the level editor)
    Rect mainR;
    if (!mainLabel.empty()) {
        const float mw = std::max(ui.s(120), std::max(width("Enregistrer*", 30), width(mainLabel, 30)));
        mainR = {right - mw, y, mw, h};
        right = mainR.x - ui.s(8);
    }
    // The light tools after the menus: Annuler, Rétablir (when the entity can change).
    const bool tools = hasDoc() && acc.fields;
    const char* toolLabels[] = {"\x1F" "édition|Annuler", "Rétablir"};
    float toolW[2] = {std::max(ui.s(62), width(toolLabels[0], 24)), std::max(ui.s(62), width(toolLabels[1], 24))};
    const float toolsW = tools ? ui.s(14) + toolW[0] + ui.s(4) + toolW[1] : 0.0f;
    const float menusEnd = shell_.menuBar.draw(ui, r, x, menus, std::max(x + ui.s(60), right - toolsW - ui.s(12)));
    shellLayout_.menus = {x, r.y, menusEnd - x, r.h};
    x = menusEnd + ui.s(12);
    if (tools && x + toolsW <= right + 0.5f) {
        x += ui.s(2);
        for (int i = 0; i < 2; ++i) {
            UIContext::ButtonStyle b = st;
            b.enabled = i == 0 ? history_.canUndo() : history_.canRedo();
            const Rect tr{x, y, toolW[i], h};
            shellLayout_.barButtons.push_back(tr);
            if (ui.button(i == 0 ? "undo" : "redo", tr, toolLabels[i], b)) {
                if (i == 0) undo();
                else redo();
            }
            x += toolW[i] + ui.s(4);
        }
    }
    // The administration says where it is, in the room left.
    if (admin_) {
        const std::string tag = "ADMINISTRATION";
        const float room = right - x - ui.s(16);
        const float ts = ui.fitFont(tag, FontFace::Bold, 15, std::max(1.0f, room), 0.8f);
        const float tw = ui.text().measure(tag, FontFace::Bold, ui.s(ts)).x;
        if (tw <= room) {
            ui.label(tag, {x + ui.s(8), r.center().y}, ts, ui.theme().warm, Align::Left, FontFace::Bold, VAlign::Middle);
            shellLayout_.texts.push_back({tag, {x + ui.s(8), r.y + ui.s(8), tw, r.h - ui.s(16)}, ui.s(ts), FontFace::Bold, false});
        }
    }
    if (!mainLabel.empty()) {
        shellLayout_.barButtons.push_back(mainR);
        if (ui.button("save", mainR, mainLabel, p)) {
            if (acc.publish) openPublish();
            else saveEnemy();
        }
    }
    UIContext::ButtonStyle q = st;
    q.danger = !admin_ || confirmQuit_;
    shellLayout_.barButtons.push_back(quitR);
    if (ui.button("quit", quitR, quitLabel, q) || (back && !controlPlayer_)) quit();
    ui.popId();
}

// ------------------------------------------------------------------ tabs

void EnemyEditorScene::drawDocTabs(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.flat(r, 0.0f, {10, 14, 30, 255});
    art.flat({r.x, r.bottom() - 1, r.w, 1}, 0.0f, ui.theme().border);
    if (docs_.empty()) return;
    std::vector<shell::DocTab> tabs;
    for (int k = 0; k < docCount(); ++k) {
        const std::string id = docId(k);
        const bool readOnly = enemyEditAccess(g_.content, id, false).readOnly();
        tabs.push_back({docName(k), docDirty(k), readOnly, !readOnly});
    }
    const shell::DocTabs::Result res = docTabs_.draw(ui, {r.x + ui.s(4), r.y + ui.s(3), r.w - ui.s(8), r.h - ui.s(4)}, tabs, activeDoc_);
    if (res.close >= 0) closeDoc(res.close);
    else if (res.activate >= 0) switchDoc(res.activate);
}

// ------------------------------------------------------------------ status

void EnemyEditorScene::drawStatus(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.flat(r, 0.0f, {6, 9, 20, 255});
    art.flat({r.x, r.y, r.w, 1}, 0.0f, ui.theme().border);
    std::vector<shell::StatusItem> left, right;
    if (!hasDoc()) {
        left.push_back({"Aucune entité ouverte"});
        shell::statusBar(ui, r, left, right, 15.0f);
        return;
    }
    const bool native = g_.content.isNativeEnemy(selectedId_), online = g_.content.isCreatedEnemy(selectedId_);
    {
        shell::StatusItem name;
        name.text = work_.name.empty() ? selectedId_ : work_.name;
        name.bold = true;
        name.color = ui.theme().text;
        name.verbatim = !native && !online;
        left.push_back(name);
    }
    {
        shell::StatusItem id;
        id.text = selectedId_;
        id.verbatim = true;  // an identifier
        left.push_back(id);
    }
    left.push_back({std::string(familyLabel(work_.family)) + (work_.isBoss ? " · Boss" : "")});
    // What may be done with it.
    if (admin_) {
        left.push_back({adminBase_ > 0 ? "Administration · révision " + std::to_string(adminBase_) : std::string("Administration · définition du jeu"),
                        ui.theme().warm});
    } else if (native) {
        left.push_back({"Native · lecture seule", ui.theme().warm});
    } else if (online) {
        left.push_back({"Créée en ligne · lecture seule", ui.theme().warm});
    } else {
        left.push_back({"Votre entité"});
    }
    // The arena.
    {
        shell::StatusItem a;
        bool alive = false;
        if (arena_)
            for (const auto& e : arena_->enemies()) alive |= e->alive();
        if (!layout_.shown("arena", true)) a.text = "Arène masquée";
        else if (controlPlayer_) {
            a.text = "Arène : Nova pilotée (Échap rend la main)";
            a.color = ui.theme().accent;
        } else if (arena_ && !alive) a.text = "Arène : ennemi vaincu, il revient";
        else a.text = godMode_ ? std::string("Arène prête · joueur invulnérable") : std::string("Arène prête");
        right.push_back(a);
    }
    // Saved or not.
    shell::StatusItem state;
    if (admin_) {
        if (dirty_) {
            state.text = "Modifications non publiées";
            state.color = ui.theme().warm;
        } else if (partsDirty_) {
            state.text = "Parties non enregistrées";
            state.color = ui.theme().warm;
        } else {
            state.text = "Rien à publier";
        }
    } else if (access().readOnly()) {
        state.text = "Lecture seule";
    } else if (dirty_) {
        state.text = "Modifications non enregistrées";
        state.color = ui.theme().warm;
    } else if (lastSaved_.size() >= 16) {
        // Today: its time; another day: its date.
        state.text = lastSaved_.compare(0, 10, FileUtil::nowString(), 0, 10) == 0 ? "Enregistré à " + lastSaved_.substr(11, 5)
                                                                                    : "Enregistré le " + lastSaved_.substr(0, 10);
    } else {
        state.text = "Enregistré";
    }
    right.push_back(state);
    shell::statusBar(ui, r, left, right, 15.0f);
}

// ------------------------------------------------------------------ no entity open

void EnemyEditorScene::drawEmpty(const Rect& c, const Rect& props) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    arenaRect_ = {};
    if (props.w > 0.0f) {
        art.flat(props, 0.0f, {12, 16, 32, 245});
        art.flat({props.x, props.y, 1, props.h}, 0.0f, ui.theme().border);
        const std::string t = "Les propriétés de l'entité ouverte s'affichent ici.";
        const float w = props.w - ui.s(40);
        const float th = ui.text().measureWrapped(t, FontFace::Body, ui.s(16), w).y;
        ui.labelWrapped(t, {props.x + ui.s(20), props.y + ui.s(24)}, w, 16, ui.theme().textDim);
        shellLayout_.texts.push_back({t, {props.x + ui.s(20), props.y + ui.s(24), w, th}, ui.s(16), FontFace::Body, false});
    }
    // In the middle: what to do, then « Nouvelle entité » and « Ouvrir… » (one under the other, measured).
    const std::string title = "Aucune entité ouverte";
    const std::string text = multiDoc() ? "Ouvrez une entité dans l'explorateur (double clic, Entrée ou A), ou créez-en une."
                                        : "Cette entité n'est pas dans ce jeu.";
    const float w = std::min(c.w - ui.s(48), ui.s(620));
    const float ts = ui.fitFont(title, FontFace::Bold, 26, w, 0.7f);
    const float titleH = ui.text().measure(title, FontFace::Bold, ui.s(ts)).y;
    const float textH = ui.text().measureWrapped(text, FontFace::Body, ui.s(17), w).y;
    const float bh = ui.s(52), gap = ui.s(12);
    const float total = titleH + ui.s(14) + textH + (multiDoc() ? ui.s(24) + bh : 0.0f);
    const float x = c.center().x - w * 0.5f;
    float y = std::max(c.y + ui.s(20), c.center().y - total * 0.5f);
    ui.label(ui.elide(title, FontFace::Bold, ts, w), {x, y}, ts, ui.theme().text, Align::Left, FontFace::Bold);
    shellLayout_.texts.push_back({title, {x, y, w, titleH}, ui.s(ts), FontFace::Bold, false});
    y += titleH + ui.s(14);
    ui.labelWrapped(text, {x, y}, w, 17, ui.theme().textDim);
    shellLayout_.texts.push_back({text, {x, y, w, textH}, ui.s(17), FontFace::Body, false});
    y += textH + ui.s(24);
    if (!multiDoc()) return;
    UIContext::ButtonStyle p;
    p.small = true;
    p.primary = true;
    const float bw = (w - gap) * 0.5f;
    if (ui.button("empty.new", {x, y, bw, bh}, "Nouvelle entité", p)) newEnemy(false);
    UIContext::ButtonStyle o;
    o.small = true;
    if (ui.button("empty.open", {x + bw + gap, y, bw, bh}, "Ouvrir…", o)) focusExplorer();
}

// ------------------------------------------------------------------ leaving

void EnemyEditorScene::leave(std::function<void()> go) {
    if (!anyDirty()) {
        go();
        return;
    }
    int n = 0;
    for (int k = 0; k < docCount(); ++k) n += docDirty(k) ? 1 : 0;
    if (docs_.empty() && dirty_) n = 1;
    const std::string text = n > 1 ? std::to_string(n) + " entités ont des modifications non enregistrées." : std::string("Une entité a des modifications non enregistrées.");
    std::vector<shell::ConfirmButton> b;
    b.push_back({"Tout enregistrer", [this, go] {
                     saveAll();
                     if (!anyDirty()) go();
                 },
                 true, false, false});
    b.push_back({"Ne pas enregistrer", [this, go] {
                     // Nothing written; the timings changed in the shared cache are given back when the editor closes.
                     for (Doc& d : docs_) d.dirty = false;
                     dirty_ = false;
                     go();
                 },
                 false, true, false});
    b.push_back({"Annuler", {}, false, false, true});
    shell_.confirm.open(i18n::tr("Quitter l'éditeur ?"), i18n::tr(text), std::move(b), true);
}

}  // namespace cosmic
