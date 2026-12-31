// Level editor tools: minimap, read-only banner (campaign levels), history panel and the
// validation panel (local checks + shortcut detector and difficulty, on a worker thread).

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <set>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "game/GameServices.h"
#include "game/levels/ObjectTypes.h"

namespace cosmic {

namespace {
std::vector<std::string> splitIds(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ',' || c == ';' || c == ' ') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}
}  // namespace

// ------------------------------------------------------------------ minimap

void LevelEditorScene::drawMinimap(const Rect& vp) {
    minimapRect_ = {};
    if (!minimapOn_ || level_.bounds.w <= 0 || level_.bounds.h <= 0) return;
    if (chatRect_.w > 0.0f) return;  // the chat panel takes that side of the view meanwhile
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    Renderer& r = ui.r();
    const Rect& b = level_.bounds;
    float w = std::min(ui.s(360), vp.w * 0.35f);
    float k = w / b.w;
    float h = std::min(b.h * k, vp.h * 0.3f);
    k = std::min(k, h / b.h);
    w = b.w * k;
    h = b.h * k;
    Rect m{vp.right() - w - ui.s(14), vp.bottom() - h - ui.s(14), w, h};
    minimapRect_ = m.expanded(ui.s(4));
    art.panel(minimapRect_, ui.s(6), Color{6, 9, 20, 225});
    art.rim(minimapRect_, ui.s(6), ui.theme().border, ui.s(1.2f));
    auto toMap = [&](const Rect& wr) {
        return Rect{m.x + (wr.x - b.x) * k, m.y + (wr.y - b.y) * k, std::max(1.0f, wr.w * k), std::max(1.0f, wr.h * k)};
    };
    for (const auto& o : level_.objects) {
        const LevelLayer* l = level_.findLayer(o.layer);
        if (l && !l->visible) continue;
        Color c{};
        if (o.type == "solid") c = {120, 132, 160, 230};
        else if (o.type == "oneway" || o.type == "moving_platform" || o.type == "crumble_platform") c = {180, 160, 110, 230};
        else if (o.type == "liquid") c = o.propStr("kind", "acid") == "water" || o.propStr("kind") == "icewater" ? Color{70, 140, 255, 200}
                                                                                                                 : Color{255, 80, 60, 210};
        else if (o.type == "spikes" || o.type == "laser" || o.type == "damage_zone") c = {255, 77, 109, 230};
        else continue;
        Rect mr = toMap(o.rect);
        if (std::abs(o.rotation) > 45.0f && std::abs(o.rotation) < 135.0f) mr = Rect::fromCenter(mr.center(), {mr.h, mr.w});
        art.flat(mr, 0.0f, c);
    }
    auto dot = [&](Vec2 p, Color c, float s) { art.flat(Rect::fromCenter({m.x + (p.x - b.x) * k, m.y + (p.y - b.y) * k}, {s, s}), 0.0f, c); };
    for (const auto& o : level_.objects) {
        if (o.type == "enemy") dot(o.rect.center(), o.prop<bool>("boss", false) ? Color{255, 60, 200, 255} : Color{255, 90, 90, 255},
                                   ui.s(o.prop<bool>("boss", false) ? 6 : 3));
        else if (o.type == "checkpoint") dot(o.rect.center(), {120, 230, 140, 255}, ui.s(5));
        else if (o.type == "player_start") dot(o.rect.center(), {57, 240, 216, 255}, ui.s(6));
        else if (o.type == "exit") dot(o.rect.center(), {255, 217, 138, 255}, ui.s(6));
    }
    for (const auto& id : selection_)
        if (const LevelObject* o = level_.findObject(id)) art.rim(toMap(o->rect).expanded(1.5f), 0.0f, ui.theme().accent, 1.0f);
    // The part of the level the viewport shows.
    WorldView view = cam_.view(vp);
    Vec2 tl = view.toWorld({vp.x, vp.y}), br = view.toWorld({vp.right(), vp.bottom()});
    Rect seen = toMap({tl.x, tl.y, br.x - tl.x, br.y - tl.y});
    r.pushClip(m);
    art.rim(seen, 0.0f, Color{255, 255, 255, 220}, 1.5f);
    r.popClip();
    // Click or drag: centre the view there.
    InputManager& in = g_.app.input();
    if (modal_ == Modal::None && in.mouseDown(SDL_BUTTON_LEFT) && m.contains(in.mousePos()) && drag_ == Drag::None) {
        Vec2 mp = in.mousePos();
        cam_.center = {b.x + (mp.x - m.x) / k, b.y + (mp.y - m.y) / k};
    }
    ui.label("Carte (M)", {minimapRect_.x + ui.s(6), minimapRect_.y - ui.s(10)}, 13, ui.theme().textDim, Align::Left, FontFace::Body,
             VAlign::Middle);
}

// ------------------------------------------------------------ read-only banner

void LevelEditorScene::drawReadOnlyBanner(const Rect& vp) {
    bannerRect_ = {};
    if (!readOnly_) return;
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    Rect bar{vp.x + ui.s(16), vp.y + ui.s(14), std::min(vp.w - ui.s(32), ui.s(900)), ui.s(58)};
    bar.x = vp.center().x - bar.w * 0.5f;
    bannerRect_ = bar;
    art.panel(bar, ui.s(10), Color{40, 26, 10, 235});
    art.rim(bar, ui.s(10), ui.theme().warm, ui.s(1.5f));
    if (live_) {
        // Live editing of a project, as a reader or a tester: watching only.
        std::string role = liveRole_ == "tester" ? "testeur" : "lecteur";
        ui.label("Projet en direct — lecture seule", {bar.x + ui.s(18), bar.y + ui.s(19)}, 19, ui.theme().warm, Align::Left, FontFace::Bold, VAlign::Middle);
        std::string why = "Vous êtes " + role + " de ce projet : vous voyez les modifications des éditeurs au fur et à mesure.";
        ui.label(why, {bar.x + ui.s(18), bar.y + ui.s(41)}, ui.fitFont(why, FontFace::Body, 15, bar.w - ui.s(36)), ui.theme().textDim, Align::Left,
                 FontFace::Body, VAlign::Middle);
        return;
    }
    std::string what = readOnlySource_.empty() ? "Niveau de la campagne" : "Niveau importé";
    ui.label(what + " — lecture seule", {bar.x + ui.s(18), bar.y + ui.s(19)}, 19, ui.theme().warm, Align::Left, FontFace::Bold,
             VAlign::Middle);
    ui.label("Vous pouvez l'explorer et le tester ; pour le modifier, faites-en votre copie.", {bar.x + ui.s(18), bar.y + ui.s(41)}, 15,
             ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    UIContext::ButtonStyle p;
    p.primary = true;
    p.small = true;
    if (ui.button("dupedit", {bar.right() - ui.s(270), bar.y + ui.s(9), ui.s(256), bar.h - ui.s(18)}, "Dupliquer pour modifier", p))
        duplicateForEditing();
}

// ------------------------------------------------------------------ history

void LevelEditorScene::drawHistory(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    // The explanation takes the height it needs; the steps start below it.
    Vec2 hs = ui.labelWrapped("Cliquez sur une étape pour y revenir. Ctrl+Z / Ctrl+Y : un pas en arrière / en avant.", {r.x, r.y}, r.w, 16,
                              ui.theme().textDim);
    const float top = r.y + hs.y + ui.s(10);
    Rect list{r.x, top, r.w, r.bottom() - top};
    const float rh = ui.s(50), gap = ui.s(5);
    size_t n = history_.size();
    ui.beginScroll("history", list, static_cast<float>(n) * (rh + gap));
    float y = list.y - ui.scrollOffset();
    for (size_t i = 0; i < n; ++i) {
        size_t idx = n - 1 - i;  // newest first
        Rect row{list.x, y, list.w - ui.s(12), rh};
        y += rh + gap;
        if (row.bottom() < list.y || row.y > list.bottom()) continue;
        const bool cur = idx == history_.index(), undone = idx > history_.index();
        UIContext::ButtonStyle st;
        st.selected = cur;
        st.small = true;
        if (ui.button("h" + std::to_string(idx), row, "", st) && !cur && !readOnly_) applyJson(history_.jump(idx));
        // Number, then what was done, then its state; each in its own place.
        std::string num = std::to_string(idx + 1);
        float nw = std::max(ui.s(30), ui.text().measure(num, FontFace::Bold, ui.s(15)).x + ui.s(14));
        Rect badge{row.x + ui.s(8), row.center().y - ui.s(13), nw, ui.s(26)};
        Color tone = cur ? ui.theme().accent : undone ? ui.theme().textDim : ui.theme().text;
        art.panel(badge, ui.s(13), tone.withAlphaF(cur ? 0.25f : 0.12f));
        ui.label(num, badge.center(), 15, tone, Align::Center, FontFace::Bold, VAlign::Middle);
        std::string tag = cur ? "actuelle" : undone ? "annulée" : "";
        float tw = tag.empty() ? 0.0f : ui.text().measure(tag, FontFace::Body, ui.s(14)).x + ui.s(10);
        if (!tag.empty())
            ui.label(tag, {row.right() - ui.s(8), row.center().y}, 14, cur ? ui.theme().accent : ui.theme().textDim, Align::Right, FontFace::Body,
                     VAlign::Middle);
        float lx = badge.right() + ui.s(8), room = row.right() - ui.s(8) - tw - lx;
        std::string text = history_.label(idx);
        float fs = ui.fitFont(text, FontFace::Body, 18, room, 0.8f);
        ui.label(ui.elide(text, FontFace::Body, fs, room), {lx, row.center().y}, fs, undone ? ui.theme().textDim : ui.theme().text, Align::Left,
                 FontFace::Body, VAlign::Middle);
    }
    ui.endScroll();
}

// --------------------------------------------------------------- validation

void LevelEditorScene::runChecks() {
    checksDirty_ = false;
    issues_.clear();
    auto add = [&](std::string text, std::string id = {}, bool error = false) { issues_.push_back({std::move(text), std::move(id), error}); };
    int starts = 0, exits = 0, checkpoints = 0, bosses = 0;
    std::set<std::string> ids;
    for (const auto& o : level_.objects) ids.insert(o.id);
    const Rect& b = level_.bounds;
    for (const auto& o : level_.objects) {
        if (o.type == "player_start") ++starts;
        if (o.type == "exit") ++exits;
        if (o.type == "checkpoint") ++checkpoints;
        if (!ObjectTypes::find(o.type)) add("Type d'objet inconnu : " + o.type, o.id, true);
        if (!o.rect.intersects(b)) add(o.id + " est hors des limites du niveau", o.id, true);
        if (o.type == "enemy") {
            const EnemyDefinition* d = g_.content.enemy(o.propStr("enemy"));
            if (!d) add(o.id + " : ennemi « " + o.propStr("enemy") + " » introuvable", o.id, true);
            else if (d->isBoss || o.prop<bool>("boss", false)) ++bosses;
        }
        for (const char* key : {"targets", "doors", "waves", "master", "loop", "second"})  // Horlogerie: its links too
            for (auto ref : splitIds(o.propStr(key))) {
                if (const size_t at = ref.find('@'); at != std::string::npos) ref = ref.substr(0, at);  // an hour clock's « porte@3-5 »
                if (!ids.count(ref)) add(o.id + " : la référence « " + ref + " » n'existe pas", o.id, true);
            }
        if (o.type == "nova_echo" && o.propStr("loop").empty()) add(o.id + " : écho de Nova sans boucle (il ne rejoue rien)", o.id);
        if (o.type == "winding_key" && o.propStr("targets").empty()) add(o.id + " ne remonte aucun mécanisme", o.id);
        if ((o.type == "lever" || o.type == "receptor") && o.propStr("targets").empty()) add(o.id + " ne commande aucun objet", o.id);
        if (o.type == "moving_platform" && o.prop<float>("dx", 0.0f) == 0.0f && o.prop<float>("dy", 0.0f) == 0.0f)
            add(o.id + " : plateforme mobile immobile (déplacement nul)", o.id);
    }
    for (const auto& e : level_.events) {
        if (e.source != "level" && !ids.count(e.source) && !g_.content.power(e.source))
            add("Événement « " + (e.name.empty() ? e.id : e.name) + " » : source « " + e.source + " » introuvable", {}, true);
        for (const auto& a : e.actions)
            if (!a.target.empty() && !ids.count(a.target))
                add("Événement « " + (e.name.empty() ? e.id : e.name) + " » : cible « " + a.target + " » introuvable", {}, true);
    }
    if (starts == 0) add("Aucun départ du joueur", {}, true);
    if (starts > 1) add(std::to_string(starts) + " départs du joueur (un seul est utilisé)");
    if (exits == 0) add("Aucune sortie : le niveau ne peut pas être terminé", {}, true);
    if (checkpoints == 0) add("Aucun point de passage : une erreur renvoie au départ");
    if (bosses == 0) add("Pas de boss (facultatif)");
    // Shortcut detector and difficulty: on the worker thread.
    g_.ratings.requestDraft(level_);
}

void LevelEditorScene::drawValidation(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    if (checksDirty_) runChecks();
    UIContext::ButtonStyle st;
    st.small = true;
    if (ui.button("recheck", {r.x, r.y, r.w, ui.s(40)}, "Vérifier à nouveau", st)) runChecks();
    float y = r.y + ui.s(50);
    const auto& dr = g_.ratings.draft();
    bool pending = g_.ratings.draftPending();
    std::string head = pending ? "Analyse du parcours…" : dr ? (dr->reachable ? "Sortie atteignable · difficulté " + dr->label() : "SORTIE INACCESSIBLE")
                                                             : "Analyse du parcours…";
    ui.label(head, {r.x, y + ui.s(10)}, 17, !pending && dr && !dr->reachable ? ui.theme().danger : ui.theme().accent, Align::Left, FontFace::Bold,
             VAlign::Middle);
    y += ui.s(28);
    if (dr && !pending) {
        Vec2 sz = ui.labelWrapped(dr->summary(), {r.x, y}, r.w, 14, ui.theme().textDim);
        y += sz.y + ui.s(8);
    }
    std::vector<Issue> all = issues_;
    if (dr && !pending)
        for (const auto& p : dr->problems) all.push_back({"Raccourci : " + p, {}, true});
    int errors = 0;
    for (const auto& i : all) errors += i.error ? 1 : 0;
    ui.label(all.empty() ? "Aucun problème trouvé." : std::format("{} erreur(s), {} remarque(s)", errors, all.size() - errors), {r.x, y + ui.s(10)}, 16,
             all.empty() ? ui.theme().success : (errors ? ui.theme().danger : ui.theme().warm), Align::Left, FontFace::Body, VAlign::Middle);
    y += ui.s(30);
    Rect list{r.x, y, r.w, r.bottom() - y};
    float rh = ui.s(54), gap = ui.s(4);
    ui.beginScroll("issues", list, static_cast<float>(all.size()) * (rh + gap));
    float iy = list.y - ui.scrollOffset();
    for (size_t i = 0; i < all.size(); ++i) {
        const Issue& is = all[i];
        Rect row{list.x, iy, list.w - ui.s(12), rh};
        if (iy > list.y - rh && iy < list.bottom()) {
            art.panel(row, ui.s(6), Color{16, 24, 46, 200});
            art.flat({row.x, row.y, ui.s(4), row.h}, 0.0f, is.error ? ui.theme().danger : ui.theme().warm);
            ui.r().pushClip(row);
            ui.labelWrapped(is.text, {row.x + ui.s(12), row.y + ui.s(6)}, row.w - ui.s(20), 14, ui.theme().text);
            ui.r().popClip();
            if (!is.objectId.empty() && ui.acceptsInput() && ui.mouseClicked(row))
                if (const LevelObject* o = level_.findObject(is.objectId)) {
                    selection_ = {o->id};
                    cam_.center = o->rect.center();
                }
        }
        iy += rh + gap;
    }
    ui.endScroll();
}

}  // namespace cosmic
