// Level editor viewport: camera, tools (select, move, resize, box select, place,
// rubber-band creation), keyboard shortcuts and overlays.

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/GameServices.h"
#include "game/gameplay/LevelZones.h"
#include "game/levels/DecorAtlas.h"

namespace cosmic {

namespace {

/// 2.188: the prop of a vertical course and its way (1 down, -1 up): a snowflake's fall, a rewind stone's drop, a
/// tide's rise (its liquid's top, drawn from its own), a suspended page's fall or flight; null for another object.
std::pair<const PropDef*, float> verticalCourse(const LevelObject& o) {
    const char* key = o.type == "snowflake" ? "fall" : o.type == "rewind_stone" ? "drop" : o.type == "tide" ? "rise"
                      : o.type == "suspended_page" ? "distance" : nullptr;
    const float way = o.type == "tide" || (o.type == "suspended_page" && o.propStr("drift", "fall") == "fly") ? -1.0f : 1.0f;
    if (const ObjectTypeInfo* t = key ? ObjectTypes::find(o.type) : nullptr)
        for (const PropDef& d : t->props)
            if (d.key == key) return {&d, way};
    return {nullptr, 1.0f};
}
float courseOf(const LevelObject& o, const PropDef& d) { return o.prop<float>(d.key.c_str(), d.def.is_number() ? d.def.get<float>() : 96.0f); }

/// 2.187: the stops of a moving platform's route that the view lets drag (its own place apart), or none; a
/// carrying bubble has one, the end of its way (dx, dy).
std::vector<Vec2> draggableStops(const LevelObject& o) {
    if (o.type == "bubble") return {{0.0f, 0.0f}, {o.prop<float>("dx", 128.0f), o.prop<float>("dy", 0.0f)}};
    if (o.type == "thorn_wall") return {{0.0f, 0.0f}, {o.prop<float>("dx", 640.0f), o.prop<float>("dy", 0.0f)}};  // 2.188: the end of its course
    if (const auto [d, way] = verticalCourse(o); d) return {{0.0f, 0.0f}, {0.0f, way * courseOf(o, *d)}};
    if (o.type == "escapement") {  // 2.188: each notch (EscapementEntity), the one dragged sets the step
        const Vec2 step{o.prop<float>("dx", 0.0f), o.prop<float>("dy", -16.0f)};
        std::vector<Vec2> v;
        for (int k = 0, n = std::clamp(o.prop<int>("steps", 4), 1, 64); k <= n; ++k) v.push_back(step * static_cast<float>(k));
        return v;
    }
    if (o.type != "moving_platform" || o.prop<bool>("orbit", false)) return {};
    return LevelZones::routePoints(o);
}

/// 2.188: the prop that sets how far an object reaches around its centre (a circle in the view, its handle on the right
/// dragged to change it), or null.
const PropDef* radiusProp(const LevelObject& o) {
    const char* key = o.type == "mini_planet" ? "core"
                      : (o.type == "bomb" || o.type == "light" || o.type == "bud" || o.type == "frozen_hourglass") ? "radius"
                                                                                                                       : nullptr;
    const ObjectTypeInfo* t = key ? ObjectTypes::find(o.type) : nullptr;
    if (t)
        for (const PropDef& d : t->props)
            if (d.key == key) return &d;
    return nullptr;
}

float radiusOf(const LevelObject& o, const PropDef& d) { return o.prop<float>(d.key.c_str(), d.def.is_number() ? d.def.get<float>() : 64.0f); }

/// 2.188: the directions a « dir » prop can name (a cannon's aim: CannonEntity::aim).
constexpr float kDiag = 0.70710678f;
const std::pair<const char*, Vec2> kDirs[] = {{"up", {0.0f, -1.0f}},    {"up_right", {kDiag, -kDiag}}, {"up_left", {-kDiag, -kDiag}},
                                              {"right", {1.0f, 0.0f}},  {"left", {-1.0f, 0.0f}},     {"down", {0.0f, 1.0f}}};
Vec2 dirVec(const std::string& d) {
    for (const auto& [name, v] : kDirs)
        if (d == name) return v;
    return kDirs[0].second;
}
/// 2.188: the « dir » prop of a conveyor, booster, current, zipline, pipe, cannon or rising lava (an arrow in the view,
/// dragged to turn it), or null.
const PropDef* dirProp(const LevelObject& o) {
    if (o.type == "damage_zone" && o.propStr("style", "toxic") != "rising") return nullptr;
    if (const ObjectTypeInfo* t = ObjectTypes::find(o.type))
        for (const PropDef& d : t->props)
            if (d.key == "dir" && !d.options.empty()) return &d;
    return nullptr;
}
std::string dirOf(const LevelObject& o, const PropDef& d) { return o.propStr("dir", d.def.is_string() ? d.def.get<std::string>() : d.options[0]); }
Vec2 cannonAim(const LevelObject& o) { return dirVec(o.propStr("dir", "up")); }
bool hasTip(const LevelObject& o) { return o.type == "clock_hand" || dirProp(o); }
/// 2.188: the tip dragged with the mouse: a clock hand's at its start (0° = noon, clockwise: ClockHandEntity) sets its
/// length and angle, a cannon's shot end without obstacle sets its range and direction, another arrow its direction.
Vec2 tipOf(const LevelObject& o) {
    if (o.type == "cannon") return o.rect.center() + cannonAim(o) * o.prop<float>("range", 240.0f);
    if (const PropDef* d = dirProp(o)) {
        const Vec2 v = dirVec(dirOf(o, *d));
        return o.rect.center() + v * (std::abs(v.x) * o.rect.w * 0.5f + std::abs(v.y) * o.rect.h * 0.5f + 48.0f);
    }
    const float a = o.prop<float>("angle", 90.0f) * 3.14159265f / 180.0f;
    const float len = o.prop<float>("length", 160.0f);
    return o.rect.center() + Vec2{std::sin(a) * len, -std::cos(a) * len};
}

// Handle order: 0 TL, 1 T, 2 TR, 3 R, 4 BR, 5 B, 6 BL, 7 L
Vec2 handlePos(const Rect& r, int i) {
    switch (i) {
        case 0: return {r.x, r.y};
        case 1: return {r.center().x, r.y};
        case 2: return {r.right(), r.y};
        case 3: return {r.right(), r.center().y};
        case 4: return {r.right(), r.bottom()};
        case 5: return {r.center().x, r.bottom()};
        case 6: return {r.x, r.bottom()};
        default: return {r.x, r.center().y};
    }
}
}  // namespace

// The types placed by tracing their size (LevelEditorScene.h).
bool rubberBand(const std::string& type) {
    return type == "solid" || type == "oneway" || type == "liquid" || type == "trigger" || type == "combat_zone" ||
           type == "camera_zone" || type == "secret_area" || type == "damage_zone" || type == "slow_zone" ||
           type == "ladder" || type == "spikes" || type == "emitter" || type == "power_gate" ||
           type == "dark_zone" || type == "current" || type == "gravity_zone" || type == "mini_planet";
}

bool LevelEditorScene::placeFromLibrary(Vec2 world, float grid, bool dropped) {
    PaletteEntry entry;
    Rect at;
    if (!placement(world, grid, entry, at)) return false;
    if (rubberBand(entry.type) && !dropped) {
        drag_ = Drag::Create;
        return true;
    }
    selection_ = {createObject(entry, at)};
    return true;
}

bool LevelEditorScene::placement(Vec2 world, float grid, PaletteEntry& entry, Rect& at) {
    const auto& pal = ObjectTypes::palette();
    if (!placeEnemy_.empty())
        entry = {"", "enemy", {{"enemy", placeEnemy_}}, {}};
    else if (!placeDecor_.empty())
        entry = {"", "decor", {{"sprite", placeDecor_}}, {}};
    else if (paletteIndex_ >= 0 && paletteIndex_ < static_cast<int>(pal.size()))
        entry = pal[paletteIndex_];
    else
        return false;
    const ObjectTypeInfo* t = ObjectTypes::find(entry.type);
    Vec2 size = entry.size.lengthSq() > 0 ? entry.size : (t ? t->defaultSize : Vec2{16, 16});
    if (entry.type == "enemy") {
        if (const EnemyDefinition* d = g_.content.enemy(placeEnemy_)) size = d->size;
    }
    if (entry.type == "decor") {
        if (const DecorSprite* s = DecorAtlas::shared(g_.app.resources()).find(placeDecor_)) size = {s->rect.w, s->rect.h};
    }
    float sg = snapOn_ ? std::min(grid, t ? std::max(1.0f, t->snap) : grid) : 1.0f;
    Vec2 p = snapPoint(world - size * 0.5f, sg);
    at = {p.x, p.y, size.x, size.y};
    return true;
}

bool LevelEditorScene::placeKeyPressed() const {
    const InputManager& in = g_.app.input();
    // Not the Entrée that answers « Placez Nova » or belongs to a link being chosen (the view used it).
    if (keyUsed_ || placeNova_ || !pickTarget_.empty()) return false;
    return in.keyPressed(SDL_SCANCODE_RETURN) || in.keyPressed(SDL_SCANCODE_KP_ENTER) || in.padPressed(Action::MenuConfirm);
}

void LevelEditorScene::placeAtViewCentre() {
    if (readOnly_) {
        flash("Lecture seule : « Dupliquer pour modifier » d'abord", true);
        tool_ = Tool::Select;
        return;
    }
    const float grid = snapOn_ ? (gridIndex_ == 0 ? 8.0f : gridIndex_ == 1 ? 16.0f : 32.0f) : 1.0f;
    message_.clear();
    if (!placeFromLibrary(cam_.center, grid, true)) return;
    tool_ = Tool::Select;
    entityOpen_ = true;
    // (A portal or a pipe just said what it is linked to: that message stays.)
    if (message_.empty()) flash("Posé au centre de la vue : sa place et sa taille se règlent dans ENTITÉ.");
}

void LevelEditorScene::placeForTest(const std::string& type) {
    const auto& pal = ObjectTypes::palette();
    for (size_t i = 0; i < pal.size(); ++i)
        if (pal[i].type == type) {
            paletteIndex_ = static_cast<int>(i);
            placeEnemy_.clear();
            placeDecor_.clear();
            tool_ = Tool::Place;
            placeAtViewCentre();
            return;
        }
}

void LevelEditorScene::handleViewport(const Rect& vp) {
    UIContext& ui = g_.ui;
    InputManager& in = g_.app.input();
    WorldView view = cam_.view(vp);
    Vec2 mouse = in.mousePos();
    Vec2 world = view.toWorld(mouse);
    // The minimap and the read-only banner sit over the viewport: clicks there are theirs.
    bool inside = vp.contains(mouse) && !(minimapOn_ && minimapRect_.contains(mouse)) && !(readOnly_ && bannerRect_.contains(mouse)) &&
                  !chatRect_.contains(mouse) && !cycleRect_.contains(mouse);  // Horlogerie: the cycle preview's panel
    float grid = snapOn_ ? (gridIndex_ == 0 ? 8.0f : gridIndex_ == 1 ? 16.0f : 32.0f) : 1.0f;
    // 2.181: an item dragged from the library and let go over the view is placed there, then selected (the
    // Selection tool back: the next click chooses, it does not place another one).
    if (libDrag_ && !in.mouseDown(SDL_BUTTON_LEFT)) {
        libDrag_ = false;
        if (inside && drag_ == Drag::None) {
            if (readOnly_) {
                flash("Lecture seule : « Dupliquer pour modifier » d'abord", true);
            } else if (placeFromLibrary(world, grid, true)) {
                tool_ = Tool::Select;
            }
        }
    }

    // ---- camera: wheel zoom, middle / right drag, keyboard & gamepad pan
    if (inside && in.wheel() != 0.0f && !ui.editingText()) cam_.zoomAt(vp, mouse, in.wheel() > 0 ? 1.15f : 1.0f / 1.15f);
    bool panButton = in.mouseDown(SDL_BUTTON_MIDDLE) || in.mouseDown(SDL_BUTTON_RIGHT) ||
                     (tool_ == Tool::Pan && in.mouseDown(SDL_BUTTON_LEFT)) || (in.keyDown(SDL_SCANCODE_SPACE) && in.mouseDown(SDL_BUTTON_LEFT));
    if (panButton && (inside || drag_ == Drag::Pan)) {
        if (drag_ == Drag::None) drag_ = Drag::Pan;
        if (drag_ == Drag::Pan) cam_.center -= in.mouseDelta() / view.scale;
    } else if (drag_ == Drag::Pan) {
        drag_ = Drag::None;
    }
    keyUsed_ = false;
    // A click in the view: no widget of a panel keeps the focus (its keys — D, the arrows, Espace — are the view's alone).
    if (inside && (in.mousePressed(SDL_BUTTON_LEFT) || (!ui.editingText() && (in.mousePressed(SDL_BUTTON_RIGHT) || in.mousePressed(SDL_BUTTON_MIDDLE))))) {
        ui.clearFocus();  // (only a LEFT press ends a text being typed)
        viewKeys_ = true;  // (a click without a move too: Alt + arrow after it takes no button)
    }
    // The keys go where the keyboard is: the mouse moved over the view, a hover left behind on a panel holds nothing.
    // (Not while the file explorer holds the keyboard: its row stays shown chosen, Suppr and F2 stay its own — a
    // click in the view takes them.)
    if (inside && ui.usingPointer() && in.mouseMovedThisFrame() && !ui.editingText() && !explorer_.ownsKeys()) {
        ui.clearFocus();
        viewKeys_ = true;
    }
    // Nova being placed without the mouse: the arrows move the view (she stands at its centre), no button takes them,
    // and Entrée or A, which starts the test, presses none. (Only while she is placed: the keys go back where they
    // were once the test is started or given up.)
    const bool novaKeys = placeNova_ && !ui.usingPointer() && !ui.editingText();
    if (novaKeys) ui.clearFocus();
    // A button reached with the keyboard or the gamepad keeps the arrows and ZQSD (they go from button to button):
    // the view stays still, where both moved at once before.
    const bool widgetKeys = ui.hasFocus() && !ui.usingPointer();
    const bool padNav = in.padPressed(Action::MenuUp) || in.padPressed(Action::MenuDown) || in.padPressed(Action::MenuLeft) || in.padPressed(Action::MenuRight);
    if (padNav && !placeNova_) viewKeys_ = false;  // the cross and the left stick go to the panels (the right stick moves the view)
    // Was the focus reached with the keys (not left by a hover of the mouse)? Échap then gives it up first.
    const bool nav = in.menuPressed(Action::MenuUp) || in.menuPressed(Action::MenuDown) || in.menuPressed(Action::MenuLeft) || in.menuPressed(Action::MenuRight);
    if (nav && !(viewKeys_ && !ui.hasFocus())) keyFocus_ = true;
    else if (!ui.hasFocus() || (ui.usingPointer() && in.mouseMovedThisFrame())) keyFocus_ = false;
    // The view has the keys (the mouse over it, or Échap): they take no button of a panel — nor does a shortcut whose
    // key is also an arrow of the menus (Alt + arrow, Ctrl+S, Ctrl+D, Ctrl+Z on an AZERTY keyboard…).
    // (A link being chosen: the mouse over the view, the keys still move it — the target may be out of sight —; the
    // mouse elsewhere, the arrows reach its row in Structure, which the message promises.)
    if ((novaKeys || (viewKeys_ && (pickTarget_.empty() || inside))) && !ui.hasFocus() && !ui.editingText()) ui.consumeNavigation(true, true);
    if (!ui.editingText()) {
        // The gamepad: the right stick moves the view (the left one goes from button to button), the triggers zoom.
        const float dt = g_.app.frameTime() / 1000.0f;
        cam_.center += in.rightStick() * (600.0f / cam_.zoom * dt);
        if (const float z = in.rightTrigger() - in.leftTrigger(); std::abs(z) > 0.2f) cam_.zoomAt(vp, vp.center(), std::pow(2.2f, z * dt));
    }
    // (Alt + arrows moves the selection, not the view too. The explorer keeps the arrows only — `arrows` below —: ZQSD
    // still move the view while it holds the keyboard, as before.)
    viewPans_ = !ui.editingText() && !in.ctrl() && !in.alt() && (!widgetKeys || explorer_.ownsKeys());
    if (viewPans_) {
        float speed = 600.0f / cam_.zoom * (g_.app.frameTime() / 1000.0f) * (in.shift() ? 2.5f : 1.0f);
        // The arrows (and the stick) are the file explorer's while it is focused: they move in its tree.
        const bool arrows = !explorer_.ownsKeys();
        if ((arrows && in.keyDown(SDL_SCANCODE_LEFT)) || in.keyDown(SDL_SCANCODE_A)) cam_.center.x -= speed;
        if ((arrows && in.keyDown(SDL_SCANCODE_RIGHT)) || in.keyDown(SDL_SCANCODE_D)) cam_.center.x += speed;
        if ((arrows && in.keyDown(SDL_SCANCODE_UP)) || in.keyDown(SDL_SCANCODE_W)) cam_.center.y -= speed;
        if ((arrows && in.keyDown(SDL_SCANCODE_DOWN)) || in.keyDown(SDL_SCANCODE_S)) cam_.center.y += speed;
    }

    // ---- 2.182: « Depuis la vue… »: Nova on the ground under the cursor (the view's centre with the keyboard or the
    // gamepad, moved with the camera); the click, Entrée or A tests from there, Échap, B or a right click cancel.
    if (placeNova_) {
        // Échap, Retour arrière, B, Entrée, A: the test's alone (the selection stays); the other keys (Ctrl+S, F1…) go on.
        // (Not Espace: Espace + drag moves the view.)
        const bool confirm = !ui.editingText() && in.menuPressed(Action::MenuConfirm) && !in.keyPressed(SDL_SCANCODE_SPACE);
        // (Entrée after the mouse tests from where the mouse put her: the key itself ends the pointer's turn.)
        if (!ui.usingPointer() && !confirm) novaFeet_ = groundBelow(cam_.center);
        else if (ui.usingPointer() && inside) novaFeet_ = groundBelow(world);
        const bool back = ui.backPressed();
        if ((inside && in.mousePressed(SDL_BUTTON_LEFT)) || confirm) {
            placeNova_ = false;
            testFrom(novaFeet_);
        } else if (back || (inside && in.mousePressed(SDL_BUTTON_RIGHT))) {
            placeNova_ = false;
            flash("Test annulé");
        }
        keyUsed_ = confirm || back;
        return;
    }

    // ---- 2.182: a right click on the view (a right drag still pans), the Menu key, Maj+F10 or the gamepad's Y: the
    // view's menu, at the cursor. The object under it is selected first; the commands are the Édition menu's own.
    if (inside && in.mousePressed(SDL_BUTTON_RIGHT)) {
        rightDownAt_ = mouse;
        rightClick_ = true;
    }
    if (rightClick_ && (mouse - rightDownAt_).lengthSq() > 16.0f) rightClick_ = false;
    const bool clicked = rightClick_ && in.mouseReleased(SDL_BUTTON_RIGHT);
    if (in.mouseReleased(SDL_BUTTON_RIGHT)) rightClick_ = false;
    const bool keyMenu = !clicked && shell_.contextKeyPressed() && !explorer_.ownsKeys() && !ui.hasFocus() && drag_ == Drag::None && pickTarget_.empty();
    if ((clicked && inside && pickTarget_.empty()) || keyMenu) {  // a link being chosen: no menu takes it away
        Vec2 at = mouse, w = world;
        if (clicked) {
            const std::string hit = objectAt(world);
            if (!hit.empty() && !selection_.count(hit)) selection_ = {hit};
            // On nothing: the menu is the place's, not that of an object elsewhere — but a moving platform keeps its
            // « Ajouter un arrêt ici », which is asked on the empty spot of the new stop.
            const LevelObject* sel = selection_.size() == 1 ? primary() : nullptr;
            if (hit.empty() && !(sel && sel->type == "moving_platform" && !sel->prop<bool>("orbit", false))) selection_.clear();
        } else {
            if (LevelObject* p = primary()) w = p->rect.center();
            else w = cam_.center;
            at = view.toScreen(w);
        }
        openObjectMenu(at, w, keyMenu);  // 2.184: adapted to the object (LevelEditorObjectMenu.cpp)
    }

    hovered_ = inside && drag_ == Drag::None ? objectAt(world) : hovered_;
    if (!inside && drag_ == Drag::None) hovered_.clear();
    if (hovered_ != hoverShown_ || drag_ != Drag::None || in.mouseDelta().lengthSq() > 4.0f) {
        hoverShown_ = hovered_;
        hoverTime_ = 0.0f;
    } else {
        hoverTime_ += g_.app.frameTime() / 1000.0f;
    }

    // ---- 2.162.1: an arena's wave, its enemies clicked one by one (LevelEditorWaves.cpp)
    if (pickWave_ >= 0 && (!primary() || primary()->id != pickWaveZone_)) pickWave_ = -1;
    if (pickWave_ >= 0 && inside && pickArenaWave(world)) return;

    // ---- object picking for ObjectRef properties
    if (!pickTarget_.empty()) {
        // Échap or B gives up the choice alone: the object being set stays selected.
        keyUsed_ = ui.backPressed();  // Échap, Retour arrière, B: the choice's alone; Ctrl+S, F1… go on
        if (keyUsed_ && !in.keyPressed(SDL_SCANCODE_BACKSPACE)) {
            pickTarget_.clear();
            flash("Choix annulé");
        }
        if (inside && in.mousePressed(SDL_BUTTON_LEFT)) linkPicked(objectAt(world));
        return;
    }

    // 2.187/2.188: the orange handle of the selected object under the mouse (a stop of its route, its reach, its tip),
    // pressed to drag it; also the bar's hint.
    int stopHit = -1;
    const Drag handle = [&] {
        LevelObject* p = primary();
        if (!inside || !p || drag_ != Drag::None || tool_ != Tool::Select || readOnly_ || !layerEditable(p->layer)) return Drag::None;
        const std::vector<Vec2> stops = draggableStops(*p);  // its square first (an escapement's ghosts overlap), else its ghost
        for (size_t k = stops.size(); k-- > 1 && stopHit < 0;)
            if (distance(view.toScreen(p->rect.center() + stops[k]), mouse) < ui.s(9)) stopHit = static_cast<int>(k);
        for (size_t k = stops.size(); k-- > 1 && stopHit < 0;)
            if (p->rect.translated(stops[k]).contains(world)) stopHit = static_cast<int>(k);
        if (stopHit > 0) return Drag::Stop;
        if (const PropDef* d = radiusProp(*p); d && distance(view.toScreen(p->rect.center() + Vec2{radiusOf(*p, *d), 0.0f}), mouse) < ui.s(9))
            return Drag::Radius;
        if (hasTip(*p) && distance(view.toScreen(tipOf(*p)), mouse) < ui.s(9)) return Drag::Tip;
        return Drag::None;
    }();
    handleHover_ = handle != Drag::None;

    // ---- left button
    if (inside && in.mousePressed(SDL_BUTTON_LEFT) && drag_ == Drag::None && !in.keyDown(SDL_SCANCODE_SPACE)) {
        dragStartWorld_ = world;
        dragStartScreen_ = mouse;
        dragAccum_ = {};
        dragCopied_ = false;
        // Resize handle of the single selection?
        if (LevelObject* p = primary(); p && tool_ == Tool::Select && !readOnly_) {
            const ObjectTypeInfo* t = ObjectTypes::find(p->type);
            if (t && t->resizable && layerEditable(p->layer)) {
                for (int i = 0; i < 8; ++i) {
                    Vec2 hp = view.toScreen(handlePos(p->rect, i));
                    if (distance(hp, mouse) < ui.s(9)) {
                        drag_ = Drag::Resize;
                        resizeHandle_ = i;
                        resizeStart_ = p->rect;
                        break;
                    }
                }
            }
        }
        if (drag_ == Drag::None && handle != Drag::None) {
            drag_ = handle;
            dragStop_ = stopHit;
        }
        if (drag_ == Drag::None && tool_ == Tool::Place && readOnly_) {
            flash("Lecture seule : « Dupliquer pour modifier » d'abord", true);
            tool_ = Tool::Select;
        } else if (drag_ == Drag::None && tool_ == Tool::Place) {
            placeFromLibrary(world, grid, false);
        } else if (drag_ == Drag::None) {
            std::string hit = objectAt(world);
            if (std::string who = hit.empty() ? std::string{} : lockHolder(hit); !who.empty()) {
                // Live editing: another member works on it (temporary lock).
                flash(who + " modifie cet objet : attendez qu'il le relâche.", true);
                return;
            }
            if (hit.empty()) {
                if (!in.shift()) selection_.clear();
                drag_ = Drag::BoxSelect;
            } else {
                if (in.shift()) {
                    if (selection_.count(hit)) selection_.erase(hit);
                    else selection_.insert(hit);
                } else if (!selection_.count(hit)) {
                    selection_ = {hit};
                }
                if (!in.alt()) expandToGroups();  // Alt+clic : un seul objet d'un groupe
                if (selection_.count(hit) && !readOnly_) drag_ = Drag::Move;
            }
        }
    }

    // ---- dragging
    // A click that does not leave its place moves nothing (the guides would stick the object to a neighbour).
    const bool still = dragAccum_.lengthSq() == 0 && !dragCopied_ && (mouse - dragStartScreen_).lengthSq() < ui.s(4) * ui.s(4);
    if (drag_ == Drag::Move && in.mouseDown(SDL_BUTTON_LEFT) && !still) {
        Vec2 total = world - dragStartWorld_;
        LevelObject* ref = level_.findObject(*selection_.begin());
        float sg = ref ? snapFor(*ref) : grid;
        Vec2 snapped = sg > 1 ? Vec2{std::round(total.x / sg) * sg, std::round(total.y / sg) * sg} : total;
        // 2.189: Alt held at the first step: the selection is copied where it stands and the copies move (one change).
        if (in.alt() && !dragCopied_ && (snapped - dragAccum_).lengthSq() > 0) {
            std::vector<LevelObject> objs;
            for (const auto& o : level_.objects)
                if (selection_.count(o.id) && layerEditable(o.layer)) objs.push_back(o);
            dragSelection_ = selection_;  // given back when the gesture is given up
            addCopies(std::move(objs), {});
            dragCopied_ = true;
        }
        // 2.189: alignment guides. An edge or the centre of the selection brought within 8 px (on the screen) of an edge or
        // the centre of another object in the view sticks to it rather than to the grid (terrain only on its grid), and a
        // guide shows each line they share.
        guides_.clear();
        Rect moved;
        bool first = true, terrain = false;
        for (const auto& o : level_.objects)
            if (selection_.count(o.id)) {
                moved = first ? o.rect : moved.united(o.rect);
                first = false;
                terrain = terrain || o.type == "solid" || o.type == "oneway" || o.type == "liquid";
            }
        std::vector<const LevelObject*> others;
        const Rect vis = view.visibleWorld();
        for (const auto& o : level_.objects)
            if (const LevelLayer* l = level_.findLayer(o.layer);
                !selection_.count(o.id) && l && l->visible && inActiveWorld(o) && vis.intersects(o.rect))
                others.push_back(&o);
        const auto lines = [](float a, float size) { return std::array<float, 3>{a, a + size * 0.5f, a + size}; };
        for (const bool vertical : {true, false}) {
            float& s = vertical ? snapped.x : snapped.y;
            const float raw = vertical ? total.x : total.y;
            const float base = (vertical ? moved.x : moved.y) - (vertical ? dragAccum_.x : dragAccum_.y);  // where it stood
            const float size = vertical ? moved.w : moved.h;
            float best = ui.s(8) / view.scale;
            for (const LevelObject* o : others)
                for (const float m : lines(base + raw, size))
                    for (const float t : lines(vertical ? o->rect.x : o->rect.y, vertical ? o->rect.w : o->rect.h))
                        if (const float d = t - m; std::abs(d) < best && (!terrain || sg <= 1.0f || std::fmod(std::abs(raw + d), sg) < 0.01f)) {
                            best = std::abs(d);
                            s = raw + d;
                        }
            std::map<float, std::pair<float, float>> shared;  // each line shared: its extent across both objects
            const Rect at = moved.translated(snapped - dragAccum_);
            for (const LevelObject* o : others)
                for (const float m : lines(vertical ? at.x : at.y, size))
                    for (const float t : lines(vertical ? o->rect.x : o->rect.y, vertical ? o->rect.w : o->rect.h))
                        if (std::abs(t - m) < 0.5f) {
                            const float lo = std::min(vertical ? at.y : at.x, vertical ? o->rect.y : o->rect.x);
                            const float hi = std::max(vertical ? at.bottom() : at.right(), vertical ? o->rect.bottom() : o->rect.right());
                            auto [it, fresh] = shared.try_emplace(m, lo, hi);
                            it->second = {std::min(it->second.first, lo), std::max(it->second.second, hi)};
                        }
            for (const auto& [m, ext] : shared)
                guides_.push_back(vertical ? std::pair{Vec2{m, ext.first}, Vec2{m, ext.second}} : std::pair{Vec2{ext.first, m}, Vec2{ext.second, m}});
        }
        Vec2 step = snapped - dragAccum_;
        if (step.lengthSq() > 0) {
            moveSelection(step);
            dragAccum_ = snapped;
        }
    } else if (drag_ == Drag::Stop && in.mouseDown(SDL_BUTTON_LEFT)) {
        if (LevelObject* p = primary()) {
            const Vec2 d = world - p->rect.center();
            if (const auto [vc, way] = verticalCourse(*p); vc) {  // its course along its way, on the prop's steps
                const float step = std::max(1.0f, vc->step);
                p->props[vc->key] = std::clamp(std::round(way * d.y / step) * step, vc->min, vc->max);
            } else if (p->type == "escapement") {  // notch k at k steps: the step is its place / k, on the props' 8 px grid
                const float k = static_cast<float>(std::max(1, dragStop_));
                p->props["dx"] = std::clamp(std::round(d.x / k / 8.0f) * 8.0f, -512.0f, 512.0f);
                p->props["dy"] = std::clamp(std::round(d.y / k / 8.0f) * 8.0f, -512.0f, 512.0f);
            } else {
                LevelZones::setRouteStop(*p, dragStop_, {std::round(d.x / 8.0f) * 8.0f, std::round(d.y / 8.0f) * 8.0f});
            }
        }
    } else if (drag_ == Drag::Radius && in.mouseDown(SDL_BUTTON_LEFT)) {
        if (LevelObject* p = primary())
            if (const PropDef* d = radiusProp(*p)) {
                const float step = std::max(1.0f, d->step);
                p->props[d->key] = std::clamp(std::round(distance(world, p->rect.center()) / step) * step, d->min, d->max);
            }
    } else if (drag_ == Drag::Tip && in.mouseDown(SDL_BUTTON_LEFT)) {
        if (LevelObject* p = primary()) {
            const Vec2 d = world - p->rect.center();
            if (const PropDef* dp = dirProp(*p)) {  // the nearest of its directions; a cannon's range along it, 16 px steps
                const auto along = [&](Vec2 a) { return d.x * a.x + d.y * a.y; };
                std::string best = dp->options[0];
                for (const std::string& o : dp->options)
                    if (along(dirVec(o)) > along(dirVec(best))) best = o;
                p->props["dir"] = best;
                if (p->type == "cannon") p->props["range"] = std::clamp(std::round(along(dirVec(best)) / 16.0f) * 16.0f, 32.0f, 1200.0f);
            } else {
                p->props["length"] = std::clamp(std::round(d.length() / 8.0f) * 8.0f, 32.0f, 1200.0f);
                const float deg = std::round(std::atan2(d.x, -d.y) * 180.0f / 3.14159265f / 5.0f) * 5.0f;  // the props' 5° steps
                p->props["angle"] = std::fmod(deg + 360.0f, 360.0f);
            }
        }
    } else if (drag_ == Drag::Resize && in.mouseDown(SDL_BUTTON_LEFT)) {
        if (LevelObject* p = primary()) {
            float sg = snapFor(*p);
            Vec2 w = snapPoint(world, sg);
            Rect r = resizeStart_;
            float minS = std::max(4.0f, sg);
            int h = resizeHandle_;
            if (h == 0 || h == 6 || h == 7) { float right = r.right(); r.x = std::min(w.x, right - minS); r.w = right - r.x; }
            if (h == 2 || h == 3 || h == 4) r.w = std::max(minS, w.x - r.x);
            if (h == 0 || h == 1 || h == 2) { float bottom = r.bottom(); r.y = std::min(w.y, bottom - minS); r.h = bottom - r.y; }
            if (h == 4 || h == 5 || h == 6) r.h = std::max(minS, w.y - r.y);
            p->rect = r;
        }
    }
    if (in.mouseReleased(SDL_BUTTON_LEFT)) {
        if (drag_ == Drag::Move && dragCopied_) markChanged("Dupliquer");
        else if (drag_ == Drag::Move && dragAccum_.lengthSq() > 0) markChanged("Déplacer");
        dragCopied_ = false;
        guides_.clear();
        if (drag_ == Drag::Resize) markChanged("Redimensionner");
        if (drag_ == Drag::Stop) markChanged("Déplacer un arrêt");
        if (drag_ == Drag::Radius) markChanged("Régler le rayon");
        if (drag_ == Drag::Tip) markChanged(primary() && primary()->type == "cannon" ? "Régler le tir"
                                                                     : primary() && dirProp(*primary()) ? "Changer le sens"
                                                                                                        : "Régler l'aiguille");
        if (drag_ == Drag::BoxSelect) {
            Rect box{std::min(dragStartWorld_.x, world.x), std::min(dragStartWorld_.y, world.y),
                     std::abs(world.x - dragStartWorld_.x), std::abs(world.y - dragStartWorld_.y)};
            if (box.w > 2 && box.h > 2)
                for (const auto& o : level_.objects)
                    if (layerEditable(o.layer) && inActiveWorld(o) && box.intersects(o.rect) && lockHolder(o.id).empty()) selection_.insert(o.id);
        }
        if (drag_ == Drag::Create) {
            const auto& pal = ObjectTypes::palette();
            if (paletteIndex_ >= 0 && paletteIndex_ < static_cast<int>(pal.size())) {
                const PaletteEntry& entry = pal[paletteIndex_];
                const ObjectTypeInfo* t = ObjectTypes::find(entry.type);
                float sg = (entry.type == "solid" || entry.type == "oneway" || entry.type == "liquid") ? std::max(grid, 16.0f) : grid;
                Vec2 a = snapPoint(dragStartWorld_, sg), b = snapPoint(world, sg);
                Rect r{std::min(a.x, b.x), std::min(a.y, b.y), std::abs(b.x - a.x), std::abs(b.y - a.y)};
                Vec2 def = entry.size.lengthSq() > 0 ? entry.size : (t ? t->defaultSize : Vec2{16, 16});
                if (r.w < sg) r.w = def.x;
                if (r.h < sg) r.h = def.y;
                if (entry.type == "oneway") r.h = 16;
                std::string id = createObject(entry, r);
                selection_ = {id};
            }
        }
        drag_ = Drag::None;
    }
}

bool LevelEditorScene::linkPicked(const std::string& hit) {
    LevelObject* p = primary();
    const std::string key = pickTarget_;
    pickTarget_.clear();
    if (key.empty() || hit.empty() || !p || hit == p->id) return false;
    const std::string cur = p->propStr(key.c_str());
    p->props[key] = cur.empty() ? hit : cur + "," + hit;
    markChanged("Lier " + hit);
    flash("Objet " + hit + " ajouté");
    return true;
}

void LevelEditorScene::handleShortcuts() {
    UIContext& ui = g_.ui;
    InputManager& in = g_.app.input();
    if (ui.editingText() || keyUsed_) return;
    // A gesture of the mouse under way (a move, a size, a handle): Échap or Ctrl+Z gives it up — the level as it was
    // before it, the history untouched (the gesture is written only when the button is let go).
    // An item dragged out of the library: given up too, nothing is placed.
    if (libDrag_ && (in.keyPressed(SDL_SCANCODE_ESCAPE) || (in.ctrl() && in.shortcutPressed(SDLK_Z)))) {
        libDrag_ = false;
        tool_ = Tool::Select;
        flash("Geste annulé");
        return;
    }
    // (A shape being traced or a zone being selected is given up the same way: nothing is created, nothing selected.)
    if (drag_ != Drag::None && drag_ != Drag::Pan && (in.keyPressed(SDL_SCANCODE_ESCAPE) || (in.ctrl() && in.shortcutPressed(SDLK_Z)))) {
        if (auto l = LevelData::fromJson(history_.current())) level_ = *l;
        if (dragCopied_) selection_ = dragSelection_;  // Alt+glisser: the copies are gone, the objects copied are selected again
        for (auto it = selection_.begin(); it != selection_.end();) it = level_.findObject(*it) ? std::next(it) : selection_.erase(it);
        drag_ = Drag::None;
        dragCopied_ = false;
        guides_.clear();
        previewDirty_ = true;
        flash("Geste annulé");
        return;
    }
    if (in.ctrl()) {
        // (Nothing to undo: nothing changes, the level is not marked as changed.)
        if (in.shortcutPressed(SDLK_Z)) {
            if (in.shift()) {
                if (history_.canRedo()) applyJson(history_.redo());
            } else if (history_.canUndo()) {
                applyJson(history_.undo());
            }
        }
        if (in.shortcutPressed(SDLK_Y) && history_.canRedo()) applyJson(history_.redo());
        if (in.shortcutPressed(SDLK_S)) {
            if (in.shift() && multiDoc()) saveAll();  // « Tout enregistrer »
            else save();
        }
        // The files (Fichier): a new level, the explorer's filter to open one; the tabs (Ctrl+Tab, Ctrl+Maj+Tab, Ctrl+W).
        if (in.shortcutPressed(SDLK_N)) openNewDialog();
        if (in.shortcutPressed(SDLK_O)) focusExplorer();
        if (multiDoc()) {
            const shell::DocTabs::Result tabs = shell::DocTabs::keys(ui, static_cast<int>(docs_.size()), activeDoc_);
            if (tabs.close >= 0) closeDoc(tabs.close);
            else if (tabs.activate >= 0) switchDoc(tabs.activate);
        }
        if (in.shortcutPressed(SDLK_X)) cutSelection();
        if (in.shortcutPressed(SDLK_C)) copySelection();
        // Under the mouse when it is over the view, else at the view's centre (never out of sight, under a panel).
        if (in.shortcutPressed(SDLK_V))
            paste(viewport_.contains(in.mousePos()) ? cam_.view(viewport_).toWorld(in.mousePos()) : cam_.center);
        if (in.shortcutPressed(SDLK_D)) duplicateSelection();
        if (in.shortcutPressed(SDLK_G)) groupSelection(!in.shift());
        if (in.shortcutPressed(SDLK_A)) {
            selection_.clear();
            for (const auto& o : level_.objects)
                if (layerEditable(o.layer)) selection_.insert(o.id);
        }
        return;
    }
    // The file explorer, focused, takes Suppr (its folders and levels) and the arrows.
    if ((in.keyPressed(SDL_SCANCODE_DELETE) || in.keyPressed(SDL_SCANCODE_BACKSPACE)) && !explorer_.ownsKeys()) deleteSelection();
    // Échap, or the gamepad's B (Start too): stop placing, else deselect; with nothing left to give up, the gamepad
    // opens « Fichier » (where « Quitter l'éditeur » is: no key of a gamepad leaves the editor).
    const bool padBack = in.padPressed(Action::MenuBack) && ui.backPressed();
    if (in.keyPressed(SDL_SCANCODE_ESCAPE) || padBack) {
        if (pickWave_ >= 0) pickWave_ = -1;  // 2.162.1: the wave's enemies chosen (the arena stays selected)
        else if (tool_ == Tool::Place) tool_ = Tool::Select;
        else if (!padBack && keyFocus_ && ui.hasFocus()) {
            // A button reached with the keys (an item of the library just placed with Entrée…): Échap hands the arrows
            // back to the view first, the selection kept; the next one deselects.
            viewKeys_ = true;
            keyFocus_ = false;
            ui.clearFocus();
            flash(selection_.empty() ? "Les flèches déplacent la vue · Échap : les rendre aux panneaux" : "Les flèches déplacent la vue · Échap : désélectionner");
        } else if (!selection_.empty()) {
            selection_.clear();
            if (!padBack && viewKeys_ && !ui.hasFocus()) flash("Les flèches déplacent la vue · Échap : les rendre aux panneaux");
        } else if (padBack) shell_.menuBar.openMenu(0, true);
        else {
            // Nothing left to give up: Échap hands the arrows to the view (the explorer's row let go too), or back to
            // the panels.
            viewKeys_ = ui.hasFocus() || !viewKeys_;
            ui.clearFocus();
            flash(viewKeys_ ? "Les flèches déplacent la vue · Échap : les rendre aux panneaux" : "Les flèches vont de bouton en bouton · Échap : les rendre à la vue");
        }
    }
    // 2.93: the player's keys (Paramètres › Contrôles › « Éditeur de niveaux », docs/CONTROLES.md); a key
    // the system repeats while held repeats its shortcut, as before. Maj with them stays fixed.
    auto key = [&](Action a) { return in.keyPressedFor(a, true); };
    if (key(Action::EditorRotate)) rotateSelection(in.shift() ? -15.0f : 15.0f);
    if (key(Action::EditorFlip)) {
        for (auto& o : level_.objects)
            if (selection_.count(o.id)) o.flipX = !o.flipX;
        if (!selection_.empty()) markChanged("Retourner");
    }
    if (key(Action::EditorSnap)) snapOn_ = !snapOn_;
    if (key(Action::EditorMinimap)) minimapOn_ = !minimapOn_;
    if (key(Action::EditorTest)) testPlay(in.shift());
    if (key(Action::EditorHelp)) modal_ = Modal::Help;
    if (key(Action::EditorSelect)) tool_ = Tool::Select;
    if (key(Action::EditorPan)) tool_ = Tool::Pan;
    if (key(Action::EditorZoomReset)) cam_.zoom = 1.0f;
    // Horlogerie: the cycle preview (open / close, play / pause, back, forward; Maj: a whole second).
    if (key(Action::EditorCycle) && levelHasClockwork()) setCycleOpen(!cycleOpen_);
    if (cycleOpen_) {
        if (key(Action::EditorCyclePlay)) cyclePlay_ = !cyclePlay_;
        if (key(Action::EditorCycleBack)) stepCycle(in.shift() ? -1.0f : -0.1f);
        if (key(Action::EditorCycleForward)) stepCycle(in.shift() ? 1.0f : 0.1f);
    }
    // Nudge with Alt + arrows
    if (in.alt()) {
        Vec2 d;
        if (in.keyPressed(SDL_SCANCODE_LEFT)) d.x = -1;
        if (in.keyPressed(SDL_SCANCODE_RIGHT)) d.x = 1;
        if (in.keyPressed(SDL_SCANCODE_UP)) d.y = -1;
        if (in.keyPressed(SDL_SCANCODE_DOWN)) d.y = 1;
        if (d.lengthSq() > 0 && !selection_.empty() && !readOnly_) {
            const LevelObject* ref = level_.findObject(*selection_.begin());
            moveSelection(d * (ref ? snapFor(*ref) : 1.0f));  // the step of the grid chosen (the mouse's own)
            markChanged("Déplacer");
        }
    }
}

void LevelEditorScene::drawViewport(const Rect& vp, float alpha) {
    HudArt art(g_.app.renderer(), g_.app.resources());
    Renderer& r = g_.app.renderer();
    r.pushClip(vp);
    if (world_) {
        WorldView view = cam_.view(vp);
        RenderOptions opt;
        opt.editor = true;
        opt.lighting = g_.settings.graphics.dynamicLighting;
        renderer_.render(r, g_.app.resources(), *world_, view, alpha, opt);
    }
    drawOverlays(vp);
    drawArenaWaveTags(cam_.view(vp));  // 2.162.1
    drawLiveOverlay(vp);
    r.setView(WorldView{});
    if (!g_.ui.usingPointer() && !readOnly_ && modal_ == Modal::None) {
        // Keyboard and gamepad: where « the centre of the view » is (an item of the library is placed there).
        const Vec2 c = vp.center();
        const float a = g_.ui.s(9), t = std::max(1.0f, g_.ui.s(2));
        const Color col = g_.ui.theme().accent.withAlpha(200);
        art.flat({c.x - a, c.y - t * 0.5f, a * 2, t}, 0.0f, col);
        art.flat({c.x - t * 0.5f, c.y - a, t, a * 2}, 0.0f, col);
    }
    drawMinimap(vp);
    drawCyclePanel(vp);  // Horlogerie: « Aperçu du cycle » (LevelEditorCycle.cpp)
    drawReadOnlyBanner(vp);
    r.popClip();
}

void LevelEditorScene::drawOverlays(const Rect& vp) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    Renderer& r = ui.r();
    WorldView view = cam_.view(vp);
    r.setView(view);
    InputManager& in = g_.app.input();
    Vec2 world = view.toWorld(in.mousePos());
    drawWorldVeil(view, vp);  // 2.184: the other worlds dimmed, the one shown outlined

    // Grid
    float grid = gridIndex_ == 0 ? 8.0f : gridIndex_ == 1 ? 16.0f : 32.0f;
    if (gridOn_ && grid * view.scale >= 6.0f) {
        Rect vis = view.visibleWorld();
        Color gc{255, 255, 255, 30};
        for (float x = std::floor(vis.x / grid) * grid; x < vis.right(); x += grid) {
            Color c = std::fmod(std::abs(x), grid * 8) < 0.5f ? Color{255, 255, 255, 40} : gc;
            r.drawWorldLine({x, vis.y}, {x, vis.bottom()}, c, 1.0f);
        }
        for (float y = std::floor(vis.y / grid) * grid; y < vis.bottom(); y += grid) {
            Color c = std::fmod(std::abs(y), grid * 8) < 0.5f ? Color{255, 255, 255, 40} : gc;
            r.drawWorldLine({vis.x, y}, {vis.right(), y}, c, 1.0f);
        }
    }
    // Zones, collisions and links between objects (overlays of the header above the view).
    drawLinks(vp);
    r.setView(view);
    // Level bounds & kill line
    r.drawWorldRect(level_.bounds, {57, 240, 216, 160}, 2.0f);
    float ky = level_.effectiveKillY();
    r.drawWorldLine({level_.bounds.x, ky}, {level_.bounds.right(), ky}, {255, 77, 109, 120}, 1.0f);

    // Nova standing with her feet at `f` (the player's start, and the one placed by « Depuis la vue… »).
    const auto drawNova = [&](Vec2 f, bool fl, Color tint) {
        auto anim = g_.app.resources().animation("animations/nova.json");
        if (!anim || !anim->texture) return;
        if (const AnimationClip* c = anim->clip("idle")) {
            Rect src = anim->frameRect(*c, static_cast<int>(time_ * 8) % c->frameCount());
            Rect dst{f.x - (fl ? anim->frameWidth - anim->pivot.x : anim->pivot.x), f.y - anim->pivot.y,
                     static_cast<float>(anim->frameWidth), static_cast<float>(anim->frameHeight)};
            r.drawWorldTexture(*anim->texture, &src, dst, tint, BlendMode::Alpha, fl);
        }
    };
    // Objects without visuals in the preview
    for (const auto& o : level_.objects) {
        const LevelLayer* l = level_.findLayer(o.layer);
        if (l && !l->visible) continue;
        if (o.type == "player_start") {
            drawNova(o.rect.bottomCenter(), o.prop<bool>("faceLeft", false), Color::white());
            r.drawWorldRect(o.rect.expanded(3), {57, 240, 216, 200}, 1.5f);
        } else if (o.type == "solid" && !o.prop<bool>("collision", true)) {
            r.drawWorldRect(o.rect, {255, 255, 255, 60}, 1.0f);
        }
        // 2.183: the sides of a wall without grip, marked in the editor only (no slide, no wall jump there).
        if (o.type == "solid" && o.prop<bool>("collision", true) && !o.prop<bool>("grip", true)) {
            const Color c{255, 138, 61, 200};
            r.drawWorldLine({o.rect.x, o.rect.y}, {o.rect.x, o.rect.bottom()}, c, 3.0f);
            r.drawWorldLine({o.rect.right(), o.rect.y}, {o.rect.right(), o.rect.bottom()}, c, 3.0f);
        }
    }

    if (placeNova_) {
        drawNova(novaFeet_, false, Color{255, 255, 255, 200});
        r.drawWorldRect(Rect::fromBottomCenter(novaFeet_, {10, 22}).expanded(3), {255, 211, 107, 230}, 1.5f);
    }

    // Hover / selection
    if (!hovered_.empty() && !selection_.count(hovered_))
        if (const LevelObject* o = level_.findObject(hovered_)) r.drawWorldRect(o->rect.expanded(1), {255, 255, 255, 120}, 1.0f);
    for (const auto& id : selection_) {
        const LevelObject* o = level_.findObject(id);
        if (!o) continue;
        float pulse = 0.7f + 0.3f * std::sin(time_ * 6.0f);
        r.drawWorldRect(o->rect.expanded(1), Color{57, 240, 216, 255}.withAlphaF(pulse), 2.0f);
        if (const LevelObject* p = selection_.size() == 1 ? o : nullptr) {
            const ObjectTypeInfo* t = ObjectTypes::find(p->type);
            if (t && t->resizable)
                for (int i = 0; i < 8; ++i) {
                    Vec2 hp = view.toScreen(handlePos(p->rect, i));
                    art.flat(Rect::fromCenter(hp, {ui.s(10), ui.s(10)}), 0.0f, {8, 12, 24, 255});
                    art.rim(Rect::fromCenter(hp, {ui.s(10), ui.s(10)}), 0.0f, {57, 240, 216, 255}, 2.0f);
                }
            // 2.187: its route as the props say now (live while a stop is dragged), each stop a handle to drag.
            const std::vector<Vec2> stops = draggableStops(*p);
            for (size_t k = 1; k < stops.size(); ++k) {
                const Vec2 a = view.toScreen(p->rect.center() + stops[k - 1]), b = view.toScreen(p->rect.center() + stops[k]);
                art.line(a, b, 2.0f, {57, 240, 216, 200});
                art.flat(Rect::fromCenter(b, {ui.s(12), ui.s(12)}), 0.0f, {8, 12, 24, 255});
                art.rim(Rect::fromCenter(b, {ui.s(12), ui.s(12)}), 0.0f, {255, 179, 71, 255}, 2.0f);
            }
            if (stops.size() > 2 && p->prop<bool>("loop", false))
                art.line(view.toScreen(p->rect.center() + stops.back()), view.toScreen(p->rect.center()), 2.0f, {57, 240, 216, 200});
            // 2.188: its reach (bomb, light, bud, frozen hourglass, mini planet), the handle on its right to drag.
            if (const PropDef* d = radiusProp(*p)) {
                const float rad = radiusOf(*p, *d);
                r.drawWorldCircle(p->rect.center(), rad, {255, 179, 71, 220}, 1.5f);
                const Vec2 hp = view.toScreen(p->rect.center() + Vec2{rad, 0.0f});
                art.flat(Rect::fromCenter(hp, {ui.s(12), ui.s(12)}), 0.0f, {8, 12, 24, 255});
                art.rim(Rect::fromCenter(hp, {ui.s(12), ui.s(12)}), 0.0f, {255, 179, 71, 255}, 2.0f);
            }
            if (hasTip(*p)) {  // 2.188: the hand at its start, a cannon's shot or a direction's arrow, its tip a handle
                const Vec2 tp = view.toScreen(tipOf(*p)), from = view.toScreen(p->rect.center());
                art.line(from, tp, 2.0f, {255, 179, 71, 220});
                if (const PropDef* d = dirProp(*p)) {  // its arrowhead
                    const Vec2 v = dirVec(dirOf(*p, *d)), n{-v.y, v.x}, back = tp - v * ui.s(16);
                    art.line(tp, back + n * ui.s(8), 2.0f, {255, 179, 71, 220});
                    art.line(tp, back - n * ui.s(8), 2.0f, {255, 179, 71, 220});
                }
                art.flat(Rect::fromCenter(tp, {ui.s(12), ui.s(12)}), 0.0f, {8, 12, 24, 255});
                art.rim(Rect::fromCenter(tp, {ui.s(12), ui.s(12)}), 0.0f, {255, 179, 71, 255}, 2.0f);
            }
            TextStyle st;
            st.size = ui.s(16);
            st.color = {57, 240, 216, 255};
            st.shadow = true;
            Vec2 lp = view.toScreen(p->rect.pos());
            ui.text().draw(p->id + " · " + i18n::tr(t ? t->name : p->type), {lp.x, lp.y - ui.s(22)}, st);
        }
    }
    // A small dark bubble of lines at `at` (kept inside the view: moved left / up when it would leave it).
    const auto bubble = [&](const std::vector<std::string>& lines, Vec2 at) {
        const float size = ui.s(17), pad = ui.s(8), lh = ui.s(22);
        float w = 0.0f;
        for (const std::string& l : lines) w = std::max(w, ui.text().measure(l, FontFace::Body, size).x);
        w = std::min(w, vp.w - 4.0f * pad);
        Rect b{at.x, at.y, w + 2.0f * pad, lh * static_cast<float>(lines.size()) + 2.0f * pad - ui.s(4)};
        if (b.right() > vp.right() - pad) b.x = std::max(vp.x + pad, at.x - b.w - ui.s(24));
        if (b.bottom() > vp.bottom() - pad) b.y = std::max(vp.y + pad, at.y - b.h - ui.s(24));
        art.panel(b, ui.s(6), {8, 12, 24, 235});
        art.rim(b, 0.0f, {57, 240, 216, 160}, 1.0f);
        TextStyle st;
        st.size = size;
        st.color = ui.theme().text;
        st.valign = VAlign::Middle;
        float y = b.y + pad + lh * 0.5f - ui.s(2);
        for (size_t i = 0; i < lines.size(); ++i) {
            st.color = i == 0 ? Color{57, 240, 216, 255} : ui.theme().textDim;
            ui.text().draw(ui.elide(lines[i], FontFace::Body, 17, w), {b.x + pad, y}, st);
            y += lh;
        }
        return b;
    };
    // 2.189: the alignment guides of the move; where the selection stands (its top left) beside the cursor, a copy said.
    for (const auto& [a, b] : guides_) r.drawWorldLine(a, b, {255, 92, 205, 230}, 1.0f);
    if (drag_ == Drag::Move && dragAccum_.lengthSq() > 0) {
        Rect moved;
        bool first = true;
        for (const auto& o : level_.objects)
            if (selection_.count(o.id)) {
                moved = first ? o.rect : moved.united(o.rect);
                first = false;
            }
        // 2.190: the gap to the nearest object on each side, facing it across the other axis (a jump's length, read as it
        // is made): a line from edge to edge, its length in pixels on it.
        float gap[4] = {1e9f, 1e9f, 1e9f, 1e9f};  // left, right, above, below
        Rect near[4];
        const Rect vis = view.visibleWorld();
        for (const auto& o : level_.objects) {
            const LevelLayer* l = level_.findLayer(o.layer);
            if (selection_.count(o.id) || !l || !l->visible || !inActiveWorld(o) || !vis.intersects(o.rect)) continue;
            const Rect& q = o.rect;
            const bool row = q.y < moved.bottom() && q.bottom() > moved.y, col = q.x < moved.right() && q.right() > moved.x;
            const float d[4] = {row ? moved.x - q.right() : -1.0f, row ? q.x - moved.right() : -1.0f, col ? moved.y - q.bottom() : -1.0f,
                                col ? q.y - moved.bottom() : -1.0f};
            for (int k = 0; k < 4; ++k)
                if (d[k] >= 0.5f && d[k] < gap[k]) {
                    gap[k] = d[k];
                    near[k] = q;
                }
        }
        struct Tag {
            Vec2 at;      // the gap's middle on the screen
            float span;   // its length on the screen
            bool across;  // along x
            std::string text;
        };
        std::vector<Tag> tags;
        for (int k = 0; k < 4; ++k) {
            if (gap[k] > 1e8f) continue;
            const bool across = k < 2;  // a gap along x
            const float mid = across ? (std::max(moved.y, near[k].y) + std::min(moved.bottom(), near[k].bottom())) * 0.5f
                                     : (std::max(moved.x, near[k].x) + std::min(moved.right(), near[k].right())) * 0.5f;
            const Vec2 a = across ? Vec2{k == 0 ? near[k].right() : moved.right(), mid} : Vec2{mid, k == 2 ? near[k].bottom() : moved.bottom()};
            const Vec2 b = across ? Vec2{a.x + gap[k], mid} : Vec2{mid, a.y + gap[k]};
            const Vec2 tick = across ? Vec2{0.0f, ui.s(5) / view.scale} : Vec2{ui.s(5) / view.scale, 0.0f};
            r.drawWorldLine(a, b, {255, 179, 71, 230}, 1.0f);
            r.drawWorldLine(a - tick, a + tick, {255, 179, 71, 230}, 1.0f);
            r.drawWorldLine(b - tick, b + tick, {255, 179, 71, 230}, 1.0f);
            tags.push_back({view.toScreen((a + b) * 0.5f), gap[k] * view.scale, across, std::to_string(static_cast<int>(std::lround(gap[k])))});
        }
        std::vector<std::string> lines{std::format("x {} · y {}", static_cast<int>(std::lround(moved.x)), static_cast<int>(std::lround(moved.y)))};
        if (dragCopied_) lines.push_back(i18n::tr("Copie"));
        std::vector<Rect> taken{bubble(lines, in.mousePos() + Vec2{ui.s(18), ui.s(18)})};
        // Its length on each gap, unless the gap is too short on the screen for it or it would cover another label.
        for (const Tag& g : tags) {
            const Vec2 sz = ui.text().measure(g.text, FontFace::Bold, ui.s(14));
            const Rect tag = Rect::fromCenter(g.at, {sz.x + ui.s(10), ui.s(20)});
            if ((g.across ? tag.w : tag.h) + ui.s(4) > g.span) continue;
            if (std::any_of(taken.begin(), taken.end(), [&](const Rect& o) { return o.intersects(tag); })) continue;
            taken.push_back(tag);
            art.panel(tag, ui.s(4), {255, 179, 71, 240});
            TextStyle st;
            st.face = FontFace::Bold;
            st.size = ui.s(14);
            st.color = {8, 12, 24, 255};
            st.align = Align::Center;
            st.valign = VAlign::Middle;
            ui.text().draw(g.text, tag.center(), st);
        }
    }
    Rect sizeTag;
    // Box select / creation rectangles
    if (drag_ == Drag::BoxSelect || drag_ == Drag::Create) {
        Rect box{std::min(dragStartWorld_.x, world.x), std::min(dragStartWorld_.y, world.y), std::abs(world.x - dragStartWorld_.x),
                 std::abs(world.y - dragStartWorld_.y)};
        if (drag_ == Drag::Create) {
            float sg = std::max(grid, 16.0f);
            Vec2 a = snapPoint(dragStartWorld_, sg), b = snapPoint(world, sg);
            box = {std::min(a.x, b.x), std::min(a.y, b.y), std::abs(b.x - a.x), std::abs(b.y - a.y)};
        }
        r.fillWorldRect(box, {57, 240, 216, 35});
        r.drawWorldRect(box, {57, 240, 216, 200}, 1.5f);
        if (drag_ == Drag::Create) sizeTag = box;
    }
    if (drag_ == Drag::Resize)
        if (const LevelObject* p = primary()) sizeTag = p->rect;
    // 2.184: the size traced or resized, in pixels, beside the cursor.
    if (sizeTag.w > 0.0f || sizeTag.h > 0.0f) {
        const std::string s = std::format("{} × {}", static_cast<int>(std::lround(sizeTag.w)), static_cast<int>(std::lround(sizeTag.h)));
        bubble({s}, in.mousePos() + Vec2{ui.s(18), ui.s(18)});
    }
    if (drag_ == Drag::Stop)  // 2.188: where the dragged stop stands from the object's place, an escapement's step
        if (const LevelObject* p = primary()) {
            const std::vector<Vec2> stops = draggableStops(*p);
            const Vec2 v = p->type == "escapement" ? Vec2{p->prop<float>("dx", 0.0f), p->prop<float>("dy", -16.0f)}
                           : dragStop_ > 0 && dragStop_ < static_cast<int>(stops.size()) ? stops[static_cast<size_t>(dragStop_)]
                                                                                           : Vec2{};
            const int x = static_cast<int>(std::lround(v.x)), y = static_cast<int>(std::lround(v.y));
            if (const auto [vc, way] = verticalCourse(*p); vc)
                bubble({std::format("{} : {}", i18n::tr(vc->label), static_cast<int>(std::lround(courseOf(*p, *vc))))},
                       in.mousePos() + Vec2{ui.s(18), ui.s(18)});
            else if (p->type == "escapement")
                bubble({std::format("{} : {}", i18n::tr("Pas X (px)"), x), std::format("{} : {}", i18n::tr("Pas Y (px)"), y)},
                       in.mousePos() + Vec2{ui.s(18), ui.s(18)});
            else
                bubble({std::format("x {:+} · y {:+}", x, y)}, in.mousePos() + Vec2{ui.s(18), ui.s(18)});
        }
    if (drag_ == Drag::Radius)
        if (const LevelObject* p = primary())
            if (const PropDef* d = radiusProp(*p))
                bubble({std::format("{} : {}", i18n::tr(d->label), static_cast<int>(std::lround(radiusOf(*p, *d))))},
                       in.mousePos() + Vec2{ui.s(18), ui.s(18)});
    if (drag_ == Drag::Tip) {
        if (const LevelObject* p = primary(); p && dirProp(*p)) {
            const PropDef& d = *dirProp(*p);
            std::string dir = dirOf(*p, d);  // its label as the panel shows it
            for (size_t i = 0; i < d.options.size() && i < d.optionLabels.size(); ++i)
                if (d.options[i] == dir) dir = i18n::tr(d.optionLabels[i]);
            std::vector<std::string> lines{std::format("{} : {}", i18n::tr(d.label), dir)};
            if (p->type == "cannon")
                lines.push_back(std::format("{} : {}", i18n::tr("Portée (px)"), static_cast<int>(std::lround(p->prop<float>("range", 240.0f)))));
            bubble(lines, in.mousePos() + Vec2{ui.s(18), ui.s(18)});
        } else if (p) {
            bubble({std::format("{} : {}", i18n::tr("Longueur (px)"), static_cast<int>(std::lround(p->prop<float>("length", 160.0f)))),
                    std::format("{} : {}°", i18n::tr("Angle"), static_cast<int>(std::lround(p->prop<float>("angle", 90.0f))))},
                   in.mousePos() + Vec2{ui.s(18), ui.s(18)});
        }
    }
    // Placement ghost. 2.190: what a click would place, where it would stand, its picture in it (as in the library); a
    // traced type (a click starts its rectangle): a mark at the snapped point.
    if (tool_ == Tool::Place && viewport_.contains(in.mousePos()) && drag_ == Drag::None) {
        PaletteEntry entry;
        Rect at;
        if (placement(world, grid, entry, at) && !rubberBand(entry.type)) {
            const Rect box = view.toScreen(at);
            art.flat(box, 0.0f, {255, 217, 138, 40});
            drawPicture(entry.type, entry.props, placeEnemy_.empty() && placeDecor_.empty() ? paletteIndex_ : -1, box, {255, 255, 255, 170});
            art.rim(box, 0.0f, {255, 217, 138, 220}, 1.5f);
        } else {
            Vec2 p = snapPoint(world, snapOn_ ? grid : 1.0f);
            r.drawWorldRect(Rect::fromCenter(p, {16, 16}), {255, 217, 138, 200}, 1.5f);
        }
    }
    // 2.184: the object the cursor rests on (Selection tool, nothing held): what it is and what the mouse does.
    if (tool_ == Tool::Select && drag_ == Drag::None && pickTarget_.empty() && !placeNova_ && hoverTime_ > 0.45f && !hovered_.empty() &&
        viewport_.contains(in.mousePos()) && !shell_.overlayOpen() && modal_ == Modal::None)
        if (const LevelObject* o = level_.findObject(hovered_)) {
            const ObjectTypeInfo* t = ObjectTypes::find(o->type);
            std::string name = i18n::tr(t ? t->name : o->type);
            if (o->type == "enemy")
                if (const EnemyDefinition* e = g_.content.enemy(o->propStr("enemy"))) name = i18n::tr(e->name);
            std::vector<std::string> lines{name};
            if (o->type == "solid" && !o->prop<bool>("grip", true)) lines.push_back(i18n::tr("Sans prise sur les côtés"));
            lines.push_back(i18n::tr(readOnly_ ? "Clic : sélectionner · Clic droit : menu" : "Clic : sélectionner · Glisser : déplacer · Clic droit : menu"));
            bubble(lines, in.mousePos() + Vec2{ui.s(18), ui.s(22)});
        }
    if (!pickTarget_.empty()) {
        if (!hovered_.empty())
            if (const LevelObject* o = level_.findObject(hovered_)) r.drawWorldRect(o->rect.expanded(3), {255, 217, 138, 255}, 2.0f);
    }
}

}  // namespace cosmic
