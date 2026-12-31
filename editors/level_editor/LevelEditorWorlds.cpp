// 2.184: the worlds of a level (LevelData::worlds, simulation 33): tabs at the right of the level tabs, « + » adds one
// (a floor ready, kWorldGap of void after the last), a right click (or the Menu key) on a tab opens its settings: its
// name, its width, « Supprimer ce monde ». The world shown is the one under the view's centre: the others are veiled
// and cannot be chosen; portals link the worlds (the second placed links itself to the first).

#include <algorithm>
#include <format>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "engine/rendering/Text.h"
#include "game/GameServices.h"
#include "game/levels/ObjectTypes.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {
constexpr float kNewWorldWidth = 1920.0f;
constexpr float kWidthStep = 256.0f;

std::string tabLabel(const LevelData& l, size_t i) {
    return l.worlds.empty() ? std::string("Monde 1") : l.worlds[i].name.empty() ? std::format("Monde {0}", i + 1) : l.worlds[i].name;
}
}  // namespace

int LevelEditorScene::activeWorld() const { return level_.worldAt(cam_.center); }

bool LevelEditorScene::inActiveWorld(const LevelObject& o) const {
    const int w = activeWorld();
    return w < 0 || level_.worldAt(o.rect.center()) == w;
}

float LevelEditorScene::worldTabsWidth() const {
    UIContext& ui = g_.ui;
    const size_t n = std::max<size_t>(1, level_.worlds.size());
    float w = ui.s(8);
    for (size_t i = 0; i < n; ++i)
        w += std::min(ui.s(150), ui.text().measure(i18n::tr(tabLabel(level_, i)), FontFace::Bold, ui.s(14)).x + ui.s(26)) + ui.s(4);
    return w + ui.text().measure(i18n::tr("+ Monde"), FontFace::Bold, ui.s(14)).x + ui.s(26) + ui.s(8);
}

void LevelEditorScene::goToWorld(size_t i) {
    if (level_.worlds.empty()) return fitLevel();
    const Rect r = level_.worldRect(i);
    const float base = viewport_.h / 270.0f;
    cam_.zoom = std::clamp(std::min(viewport_.w / (base * r.w), viewport_.h / (base * r.h)) * 0.95f, 0.05f, 8.0f);
    cam_.center = r.center();
    selection_.clear();
}

void LevelEditorScene::drawWorldTabs(const Rect& r) {
    UIContext& ui = g_.ui;
    InputManager& in = g_.app.input();
    const size_t n = std::max<size_t>(1, level_.worlds.size());
    const int active = std::max(0, activeWorld());
    float x = r.x + ui.s(8);
    const float h = r.h - ui.s(8), y = r.y + ui.s(4);
    UIContext::ButtonStyle st;
    st.small = true;
    st.fontSize = 14;
    for (size_t i = 0; i < n; ++i) {
        const std::string label = tabLabel(level_, i);
        const float w = std::min(ui.s(150), ui.text().measure(i18n::tr(label), FontFace::Bold, ui.s(14)).x + ui.s(26));
        const Rect tab{x, y, w, h};
        st.selected = static_cast<int>(i) == active;
        {
            i18n::Verbatim own(!level_.worlds.empty() && !level_.worlds[i].name.empty());  // the author's words
            if (ui.button("world" + std::to_string(i), tab, ui.elide(i18n::tr(label), FontFace::Bold, 14, w - ui.s(14)), st)) goToWorld(i);
        }
        if (ui.inputEnabled && ((in.mousePressed(SDL_BUTTON_RIGHT) && tab.contains(in.mousePos())) ||
                                (shell_.contextKeyPressed() && ui.focused("world" + std::to_string(i))))) {
            goToWorld(i);
            worldEdit_ = static_cast<int>(i);
            modal_ = Modal::World;
        }
        x += w + ui.s(4);
    }
    st.selected = false;
    st.enabled = !readOnly_ && level_.worlds.size() < LevelData::kMaxWorlds;
    const float pw = ui.text().measure(i18n::tr("+ Monde"), FontFace::Bold, ui.s(14)).x + ui.s(26);
    if (ui.button("worldadd", {x, y, pw, h}, "+ Monde", st) && st.enabled) addWorld();
}

void LevelEditorScene::addWorld() {
    if (readOnly_ || level_.worlds.size() >= LevelData::kMaxWorlds) return;
    if (level_.worlds.empty()) level_.worlds.push_back({"w1", "", level_.bounds.x, level_.bounds.w});  // no name: « Monde 1 » stays translated
    const LevelWorld& last = level_.worlds.back();
    LevelWorld w;
    w.x = last.x + last.w + LevelData::kWorldGap;
    w.w = kNewWorldWidth;
    for (int k = static_cast<int>(level_.worlds.size()) + 1;; ++k) {
        w.id = "w" + std::to_string(k);
        if (std::none_of(level_.worlds.begin(), level_.worlds.end(), [&](const LevelWorld& o) { return o.id == w.id; })) break;
    }
    level_.bounds.w = w.x + w.w - level_.bounds.x;
    level_.worlds.push_back(w);
    // A floor to stand on: the world is ready to be built.
    LevelObject floor;
    floor.id = newObjectId();
    floor.type = "solid";
    if (const ObjectTypeInfo* t = ObjectTypes::find("solid")) floor.props = t->defaultProps();
    floor.layer = level_.findLayer("terrain") && layerEditable("terrain") ? "terrain" : activeLayer_;
    floor.rect = {w.x, level_.bounds.bottom() - 64.0f, w.w, 64.0f};
    level_.objects.push_back(floor);
    markChanged("Ajouter un monde");
    goToWorld(level_.worlds.size() - 1);
    flash(std::format("{0} créé : posez un portail dans chaque monde, ils se relient tout seuls", i18n::tr(tabLabel(level_, level_.worlds.size() - 1))));
}

bool LevelEditorScene::resizeWorld(size_t i, float delta) {
    if (readOnly_ || i >= level_.worlds.size()) return false;
    LevelWorld& w = level_.worlds[i];
    const float right = w.x + w.w, nw = w.w + delta;
    if (nw < 480.0f) return false;
    if (delta < 0)
        for (const auto& o : level_.objects)
            if (level_.worldAt(o.rect.center()) == static_cast<int>(i) && o.rect.right() > w.x + nw) {
                flash("Des objets dépassent : déplacez-les d'abord", true);
                return false;
            }
    for (auto& o : level_.objects)
        if (o.rect.center().x >= right) o.rect.x += delta;  // the worlds after it move with it
    for (size_t k = i + 1; k < level_.worlds.size(); ++k) level_.worlds[k].x += delta;
    w.w = nw;
    level_.bounds.w += delta;
    markChanged("Largeur du monde");
    return true;
}

void LevelEditorScene::deleteWorld(size_t i) {
    if (readOnly_ || level_.worlds.size() < 2 || i >= level_.worlds.size()) return;
    const LevelWorld gone = level_.worlds[i];
    const float shift = gone.w + LevelData::kWorldGap;
    std::erase_if(level_.objects, [&](const LevelObject& o) { return level_.worldAt(o.rect.center()) == static_cast<int>(i); });
    for (auto& o : level_.objects)
        if (o.rect.center().x > gone.x) o.rect.x -= shift;
    level_.worlds.erase(level_.worlds.begin() + static_cast<std::ptrdiff_t>(i));
    for (size_t k = i; k < level_.worlds.size(); ++k) level_.worlds[k].x -= shift;
    level_.bounds.w -= shift;
    if (level_.worlds.size() < 2) level_.worlds.clear();  // one world left: the whole level
    selection_.clear();
    markChanged("Supprimer un monde");
    goToWorld(std::min(i, level_.worlds.empty() ? size_t{0} : level_.worlds.size() - 1));
    flash("Monde supprimé (Ctrl+Z pour annuler)");
}

void LevelEditorScene::modalWorld(const Rect& c) {
    UIContext& ui = g_.ui;
    if (worldEdit_ < 0 || static_cast<size_t>(worldEdit_) >= std::max<size_t>(1, level_.worlds.size())) {
        modal_ = Modal::None;
        return;
    }
    const size_t i = static_cast<size_t>(worldEdit_);
    float y = c.y;
    ui.label("Réglages du monde", {c.x, y}, 26, ui.theme().text, Align::Left, FontFace::Bold);
    y += ui.s(46);
    if (level_.worlds.empty()) {
        ui.labelWrapped("Ce niveau n'a qu'un monde. « + Monde » en ajoute un autre, à relier par des portails.", {c.x, y}, c.w, 18, ui.theme().textDim);
    } else {
        LevelWorld& w = level_.worlds[i];
        ui.label("Nom", {c.x, y}, 16, ui.theme().textDim, Align::Left);
        y += ui.s(26);
        std::string name = w.name;
        if (ui.textField("wname", {c.x, y, c.w, ui.s(40)}, name) && !readOnly_) {
            w.name = name.substr(0, 40);
            markChanged("Renommer le monde");
        }
        y += ui.s(56);
        const std::string width = std::format("Largeur : {0} px", static_cast<int>(w.w));
        ui.label(width, {c.x, y + ui.s(20)}, 18, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
        UIContext::ButtonStyle st;
        st.small = true;
        st.fontSize = 16;
        st.enabled = !readOnly_;
        const float bw = ui.s(64), bx = c.right() - 2 * bw - ui.s(8);
        if (ui.button("wless", {bx, y, bw, ui.s(40)}, "-", st)) resizeWorld(i, -kWidthStep);
        if (ui.button("wmore", {bx + bw + ui.s(8), y, bw, ui.s(40)}, "+", st)) resizeWorld(i, kWidthStep);
        y += ui.s(56);
        ui.labelWrapped("Les mondes se relient par des portails : posez-en un dans chaque monde, le second se relie tout seul au premier.", {c.x, y},
                        c.w, 16, ui.theme().textDim);
    }
    const float bh = ui.s(44), by = c.bottom() - bh;
    UIContext::ButtonStyle del;
    del.danger = true;
    del.enabled = !readOnly_ && level_.worlds.size() >= 2;
    const float dw = ui.text().measure(i18n::tr("Supprimer ce monde"), FontFace::Bold, ui.s(16)).x + ui.s(36);
    if (ui.button("wdelete", {c.x, by, dw, bh}, "Supprimer ce monde", del) && del.enabled) {
        modal_ = Modal::None;
        deleteWorld(i);
        return;
    }
    UIContext::ButtonStyle close;
    close.primary = true;
    const float cw = ui.text().measure(i18n::tr("Fermer"), FontFace::Bold, ui.s(16)).x + ui.s(36);
    if (ui.button("wclose", {c.right() - cw, by, cw, bh}, "Fermer", close) || ui.backPressed()) modal_ = Modal::None;
}

void LevelEditorScene::drawWorldVeil(const WorldView& view, const Rect& vp) {
    HudArt art(g_.app.renderer(), g_.app.resources());
    const int a = activeWorld();
    if (a < 0) return;
    const Rect w = level_.worldRect(static_cast<size_t>(a));
    const Vec2 tl = view.toScreen({w.x, w.y}), br = view.toScreen({w.right(), w.bottom()});
    const Color veil{6, 8, 18, 200};
    if (tl.x > vp.x) art.flat({vp.x, vp.y, std::min(tl.x, vp.right()) - vp.x, vp.h}, 0.0f, veil);
    if (br.x < vp.right()) art.flat({std::max(br.x, vp.x), vp.y, vp.right() - std::max(br.x, vp.x), vp.h}, 0.0f, veil);
    art.rim({tl.x, tl.y, br.x - tl.x, br.y - tl.y}, 0.0f, Color{94, 224, 255, 140}, 2.0f);
}

}  // namespace cosmic
