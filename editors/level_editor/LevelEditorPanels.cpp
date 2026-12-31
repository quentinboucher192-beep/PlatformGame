// Level editor panels: the selected object's properties (ENTITÉ). The status bar is in LevelEditorMenus.cpp.

#include <algorithm>
#include <cmath>
#include <format>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/gameplay/BossBadge.h"
#include "game/levels/DecorAtlas.h"
#include "game/outremonde/Camouflage.h"
#include "ui/screens/Navigation.h"

namespace cosmic {

void LevelEditorScene::drawProperties(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.flat(r, 0.0f, {12, 16, 32, 245});
    art.flat({r.x, r.y, 1, r.h}, 0.0f, ui.theme().border);
    float x = r.x + ui.s(14), w = r.w - ui.s(28);
    float y = r.y + ui.s(12);
    ui.pushId("props");
    if (selection_.empty()) {
        ui.label("Propriétés", {x, y}, 24, ui.theme().text, Align::Left, FontFace::Bold);
        y += ui.s(40);
        // Measured: smaller letters when the panel is short, never past its bottom.
        const std::string text = "Sélectionnez un objet dans la vue, ou choisissez un élément dans la bibliothèque puis cliquez "
                                 "(ou tracez un rectangle) pour le placer.\n\n"
                                 "Sans souris : Entrée (A à la manette) sur un élément de la bibliothèque le pose au centre de la vue.\n\n" +
                                 actionKeyName(g_.app.input().bindings(), Action::EditorHelp) + " : liste des raccourcis.";
        float size = 19.0f;
        const float room = r.bottom() - ui.s(8) - y;
        while (size > 12.0f && ui.text().measureWrapped(text, FontFace::Body, ui.s(size), w).y > room) size -= 1.0f;
        if (ui.text().measureWrapped(text, FontFace::Body, ui.s(size), w).y <= room) ui.labelWrapped(text, {x, y}, w, size, ui.theme().textDim);
        ui.popId();
        return;
    }
    if (selection_.size() > 1) {
        ui.label(std::to_string(selection_.size()) + " objets sélectionnés", {x, y}, 22, ui.theme().text, Align::Left, FontFace::Bold);
        y += ui.s(50);
        ui.label("Aligner", {x, y}, 17, ui.theme().accent, Align::Left, FontFace::Bold);
        y += ui.s(28);
        static const char* labels[] = {"Gauche", "Centre H", "Droite", "Haut", "Centre V", "Bas"};
        UIContext::ButtonStyle sm;
        sm.small = true;
        sm.enabled = !readOnly_;
        float bw = (w - ui.s(12)) / 3.0f;
        for (int i = 0; i < 6; ++i)
            if (ui.button(std::string("al") + std::to_string(i), {x + (i % 3) * (bw + ui.s(6)), y + (i / 3) * ui.s(46), bw, ui.s(40)}, labels[i], sm))
                alignSelection(i);
        y += ui.s(98);
        sm.enabled = !readOnly_ && selection_.size() >= 3;
        if (ui.button("sph", {x, y, w * 0.49f, ui.s(40)}, "Répartir H", sm)) alignSelection(6);
        if (ui.button("spv", {x + w * 0.51f, y, w * 0.49f, ui.s(40)}, "Répartir V", sm)) alignSelection(7);
        y += ui.s(56);
        ui.label("Groupe", {x, y}, 17, ui.theme().accent, Align::Left, FontFace::Bold);
        y += ui.s(28);
        sm.enabled = !readOnly_;
        if (ui.button("grp", {x, y, w * 0.49f, ui.s(40)}, "Grouper (Ctrl+G)", sm)) groupSelection(true);
        if (ui.button("ungrp", {x + w * 0.51f, y, w * 0.49f, ui.s(40)}, "Dégrouper", sm)) groupSelection(false);
        y += ui.s(46);
        ui.labelWrapped("Un clic sur un objet groupé sélectionne tout son groupe (Alt+clic : l'objet seul).", {x, y}, w, 14, ui.theme().textDim);
        y += ui.s(50);
        UIContext::ButtonStyle d;
        d.danger = true;
        d.enabled = !readOnly_;
        if (ui.button("delmany", {x, y, w, ui.s(48)}, "Supprimer la sélection", d)) deleteSelection();
        y += ui.s(58);
        if (ui.button("dupmany", {x, y, w, ui.s(48)}, "Dupliquer (Ctrl+D)", sm)) duplicateSelection();
        ui.popId();
        return;
    }
    LevelObject* o = primary();
    if (!o) {
        ui.popId();
        return;
    }
    const ObjectTypeInfo* t = ObjectTypes::find(o->type);
    // 2.190: its picture before its name (as in the library and Structure), the name cut to the room left by its id.
    const Rect pic{x, y, ui.s(30), ui.s(30)};
    drawPicture(o->type, o->props, -1, pic);
    const float nx = pic.right() + ui.s(10), idW = ui.text().measure(o->id, FontFace::Body, ui.s(18)).x;
    ui.label(ui.elide(t ? t->name : o->type, FontFace::Bold, 24, x + w - idW - ui.s(12) - nx), {nx, y}, 24, t ? t->editorColor : ui.theme().text,
             Align::Left, FontFace::Bold);
    ui.label(o->id, {x + w, y + ui.s(6)}, 18, ui.theme().textDim, Align::Right);
    y += ui.s(40);
    Rect area{r.x, y, r.w, r.bottom() - y - ui.s(70)};
    float contentH = ui.s(60) * 6 + ui.s(56) * static_cast<float>((t ? t->props.size() : 0) + 3) + ui.s(120) + ui.s(38) * 8;
    if (camo::camouflable(o->type)) contentH += ui.s(110);
    if (o->type == "combat_zone") contentH += arenaWavesH_;  // 2.162.1: its waves' editor (last frame's height)
    if (o->type == "damage_zone") contentH += lavaSpeedsH_;
    ui.beginScroll("propscroll", area, contentH);
    float sy = y - ui.scrollOffset();
    bool changed = false;
    FieldRow row{ui, x, w - ui.s(10), (w - ui.s(10)) * 0.42f, sy};
    // Layer
    {
        std::vector<std::string> names, ids;
        int cur = 0;
        for (size_t i = 0; i < level_.layers.size(); ++i) {
            names.push_back(level_.layers[i].name);
            ids.push_back(level_.layers[i].id);
            if (level_.layers[i].id == o->layer) cur = static_cast<int>(i);
        }
        if (ui.cycle("layer", {x, sy, w - ui.s(10), ui.s(46)}, "Calque", cur, names)) {
            o->layer = ids[cur];
            changed = true;
        }
        sy += ui.s(54);
    }
    float step = snapFor(*o);
    changed |= ui.numberField("x", row.field("X"), o->rect.x, step, -1e5f, 1e6f, "%.0f");
    changed |= ui.numberField("y", row.field("Y"), o->rect.y, step, -1e5f, 1e6f, "%.0f");
    if (!t || t->resizable) {
        changed |= ui.numberField("w", row.field("Largeur"), o->rect.w, step, 1, 1e5f, "%.0f");
        changed |= ui.numberField("h", row.field("Hauteur"), o->rect.h, step, 1, 1e5f, "%.0f");
    }
    if (t && (t->rotatable || t->freeRotation)) changed |= ui.numberField("rot", row.field("Rotation (°)"), o->rotation, t->freeRotation ? 15.0f : 90.0f, -360, 360, "%.0f");
    float zf = static_cast<float>(o->z);
    if (ui.numberField("z", row.field("Ordre (z)"), zf, 1, -100, 100, "%.0f")) {
        o->z = static_cast<int>(zf);
        changed = true;
    }
    if (ui.toggle("flip", {x, sy, w - ui.s(10), ui.s(44)}, "Miroir horizontal", o->flipX)) changed = true;
    sy += ui.s(54);
    // Les passages cachés: what only a form passes may be camouflaged as the rock of its room (the generator sets it in
    // the Outremonde; L'Outremonde's own objects have no list of props here, so this one is shown on its own).
    if (camo::camouflable(o->type)) {
        bool camo = o->prop<bool>("camoufle", false);
        if (ui.toggle("camoufle", {x, sy, w - ui.s(10), ui.s(44)}, "Camouflé (dessiné comme la roche)", camo)) {
            if (camo) o->props["camoufle"] = true;
            else if (o->props.is_object()) o->props.erase("camoufle");
            changed = true;
        }
        sy += ui.s(50);
        sy += ui.labelWrapped("Invisible en jeu jusqu'à ce que sa forme le trouve ; un filet de poussière le trahit.", {x, sy}, w - ui.s(10), 17,
                              ui.theme().textDim).y + ui.s(8);
    }
    if (t) {
        ui.separator({x, sy}, w);
        sy += ui.s(12);
        if (o->type == "combat_zone") {  // 2.162.1: its waves chosen in the view, not typed (LevelEditorWaves.cpp)
            std::vector<PropDef> defs = t->props;
            std::erase_if(defs, [](const PropDef& d) { return d.key == "waves"; });
            changed |= props_.edit(g_, defs, o->props, x, sy, w - ui.s(10));
            sy += ui.s(6);
            changed |= drawArenaWaves(*o, x, sy, w - ui.s(10));
        } else if (o->type == "damage_zone") {  // 2.171.1: the rising lava's speeds in rows, not typed as « h:v,... »
            std::vector<PropDef> defs = t->props;
            std::erase_if(defs, [](const PropDef& d) { return d.key == "speeds"; });
            changed |= props_.edit(g_, defs, o->props, x, sy, w - ui.s(10));
            lavaSpeedsH_ = 0.0f;
            if (o->propStr("style") == "rising") {
                sy += ui.s(6);
                changed |= drawLavaSpeeds(*o, x, sy, w - ui.s(10));
            }
        } else {
            changed |= props_.edit(g_, t->props, o->props, x, sy, w - ui.s(10));
        }
        if (!t->help.empty()) {
            sy += ui.s(6);
            Vec2 hs = ui.labelWrapped(t->help, {x, sy}, w - ui.s(10), 17, ui.theme().textDim);
            sy += hs.y;
        }
        // Relations: the objects that point to this one and the events that use it.
        {
            auto listed = [](const std::string& list, const std::string& id) {
                size_t start = 0;
                while (start <= list.size()) {
                    size_t comma = list.find(',', start);
                    std::string part = list.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
                    part.erase(0, part.find_first_not_of(' '));
                    if (!part.empty()) part.erase(part.find_last_not_of(' ') + 1);
                    if (const size_t at = part.find('@'); at != std::string::npos) part = part.substr(0, at);  // Horlogerie: « porte@3-5 »
                    if (part == id) return true;
                    if (comma == std::string::npos) break;
                    start = comma + 1;
                }
                return false;
            };
            std::vector<std::pair<std::string, std::string>> from;  // id, label
            for (const auto& other : level_.objects) {
                if (other.id == o->id) continue;
                const ObjectTypeInfo* ot = ObjectTypes::find(other.type);
                if (!ot) continue;
                for (const auto& pd : ot->props)
                    if (pd.type == PropType::ObjectRef && listed(other.propStr(pd.key.c_str()), o->id)) {
                        from.push_back({other.id, "Activé par : " + ot->name + " · " + other.id});
                        break;
                    }
            }
            std::vector<std::pair<int, std::string>> evs;
            for (size_t i = 0; i < level_.events.size(); ++i) {
                const LevelEvent& ev = level_.events[i];
                std::string name = ev.name.empty() ? ev.id : ev.name;
                if (ev.source == o->id) evs.push_back({static_cast<int>(i), "Déclenche l'événement « " + name + " »"});
                else
                    for (const auto& a : ev.actions)
                        if (listed(a.target, o->id)) {
                            evs.push_back({static_cast<int>(i), "Utilisé par l'événement « " + name + " »"});
                            break;
                        }
            }
            if (!from.empty() || !evs.empty()) {
                sy += ui.s(10);
                ui.label("Relations", {x, sy}, 17, ui.theme().accent, Align::Left, FontFace::Bold);
                sy += ui.s(28);
                UIContext::ButtonStyle rs;
                rs.small = true;
                rs.fontSize = 14;
                rs.align = Align::Left;
                std::string pickId;
                for (const auto& [id, label] : from) {
                    if (ui.button("rel" + id, {x, sy, w - ui.s(10), ui.s(34)}, label, rs)) pickId = id;
                    sy += ui.s(38);
                }
                for (const auto& [i, label] : evs) {
                    if (ui.button("ev" + std::to_string(i), {x, sy, w - ui.s(10), ui.s(34)}, label, rs)) {
                        selectedEvent_ = i;
                        modal_ = Modal::Events;
                    }
                    sy += ui.s(38);
                }
                if (!pickId.empty()) {
                    if (const LevelObject* target = level_.findObject(pickId)) cam_.center = target->rect.center();
                    selection_ = {pickId};
                    ui.endScroll();
                    ui.popId();
                    return;
                }
            }
        }
        // Enemy: show the definition summary + shortcut to the enemy editor.
        if (o->type == "enemy") {
            if (const EnemyDefinition* d = g_.content.enemy(o->propStr("enemy"))) {
                sy += ui.s(10);
                ui.label(std::format("PV {:.0f} · vitesse {:.0f} · {}", d->hp, d->speed, movementLabel(d->movement)), {x, sy}, 17,
                         ui.theme().textDim);
                sy += ui.s(28);
                if (d->isBoss) {
                    // Its badge on the progress bar (Aspect, chosen in the enemy editor).
                    Rect pv{x, sy, ui.s(56), ui.s(56)};
                    art.panel(pv, ui.s(10), {6, 9, 20, 255});
                    BossBadge::draw(ui.r(), g_.app.resources(), *d, pv.center(), ui.s(18), false, ui.time());
                    ui.labelWrapped("Icône de ce boss sur la barre de progression (Aspect : éditeur d'ennemis, onglet Boss).",
                                    {pv.right() + ui.s(12), sy + ui.s(4)}, w - pv.w - ui.s(22), 15, ui.theme().textDim);
                    sy += ui.s(66);
                }
                o->rect.w = d->size.x;
                o->rect.h = d->size.y;
            }
        }
    }
    ui.endScroll();
    if (changed) markChanged("Propriétés");
    UIContext::ButtonStyle d;
    d.danger = true;
    d.small = true;
    d.enabled = !readOnly_;
    if (ui.button("delete", {x, r.bottom() - ui.s(60), w * 0.31f, ui.s(48)}, "Supprimer", d)) deleteSelection();
    UIContext::ButtonStyle s;
    s.small = true;
    s.enabled = !readOnly_;
    if (ui.button("dup", {x + w * 0.345f, r.bottom() - ui.s(60), w * 0.31f, ui.s(48)}, "Dupliquer", s)) duplicateSelection();
    UIContext::ButtonStyle tp;
    tp.small = true;
    tp.primary = true;
    // Play from this object (a checkpoint, a ledge, the boss arena...): feet on top of it.
    if (ui.button("testobj", {x + w * 0.69f, r.bottom() - ui.s(60), w * 0.31f, ui.s(48)}, "Tester ici", tp)) {
        LevelObject* po = primary();
        if (po) testFrom(po->type == "solid" || po->type == "oneway" ? Vec2{po->rect.center().x, po->rect.y} : po->rect.bottomCenter());
    }
    ui.popId();
}

}  // namespace cosmic
