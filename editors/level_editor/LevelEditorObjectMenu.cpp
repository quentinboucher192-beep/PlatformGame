// 2.184: the object's menu (a right click on the view or on a row of the Structure list, the Menu key, Maj+F10 or the
// gamepad's Y). Adapted to the object: « Aller à » each object its links name and each object that names it, « Choisir
// dans la vue » for each link, its card (the library's), then the Édition menu's own commands.

#include <algorithm>
#include <cmath>
#include <format>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/input/InputManager.h"
#include "game/GameServices.h"
#include "ui/widgets/UIContext.h"
#include "game/levels/ObjectTypes.h"

namespace cosmic {

std::vector<std::string> LevelEditorScene::refIds(const std::string& list) {
    std::vector<std::string> ids;
    size_t start = 0;
    while (start <= list.size()) {
        const size_t comma = list.find(',', start);
        std::string part = list.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
        if (const size_t at = part.find('@'); at != std::string::npos) part.resize(at);  // Horlogerie: « porte@3-5 »
        part.erase(0, part.find_first_not_of(' '));
        if (const size_t end = part.find_last_not_of(' '); end != std::string::npos) part.resize(end + 1);
        if (!part.empty()) ids.push_back(part);
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    return ids;
}

void LevelEditorScene::openObjectMenu(Vec2 at, Vec2 w, bool keyboard) {
    std::vector<shell::MenuItem> items;
    const bool editable = !readOnly_;
    const LevelObject* p = selection_.size() == 1 ? primary() : nullptr;
    const auto typeName = [](const std::string& type) {
        const ObjectTypeInfo* t = ObjectTypes::find(type);
        return t ? t->name : type;
    };
    const auto goTo = [this](const std::string& id) {
        if (const LevelObject* o = level_.findObject(id)) {
            selection_ = {id};
            cam_.center = o->rect.center();
            entityOpen_ = true;
        }
    };
    items.push_back(shell::command("props", "Propriétés", "", [this] { entityOpen_ = true; }, !selection_.empty()));
    if (p) {
        const std::string id = p->id;
        items.push_back(shell::command("center", "Centrer la vue", "", [this, id] {
            if (const LevelObject* o = level_.findObject(id)) cam_.center = o->rect.center();
        }));
        if (p->type == "moving_platform" && !p->prop<bool>("orbit", false)) {
            // 2.187: a stop of its route where the menu was opened (its centre there, on the 8-px grid), or the last one off.
            const std::string path = p->propStr("path");
            items.push_back(shell::command("stop", "Ajouter un arrêt ici", "", [this, id, w] {
                LevelObject* o = level_.findObject(id);
                if (!o) return;
                const Vec2 d = w - o->rect.center();
                const std::string old = o->propStr("path");
                o->props["path"] = (old.empty() ? "" : old + "; ") + std::format("{0},{1}", std::lround(d.x / 8.0f) * 8, std::lround(d.y / 8.0f) * 8);
                markChanged("Arrêt ajouté");
            }, editable));
            items.push_back(shell::command("unstop", "Retirer le dernier arrêt", "", [this, id] {
                LevelObject* o = level_.findObject(id);
                if (!o) return;
                const std::string old = o->propStr("path");
                const size_t semi = old.rfind(';');
                o->props["path"] = semi == std::string::npos ? std::string() : old.substr(0, semi);
                markChanged("Arrêt retiré");
            }, editable && !path.empty()));
        }
        // Its card: the library's (an enemy's own when it is one).
        int palette = -1;
        const auto& pal = ObjectTypes::palette();
        for (size_t i = 0; i < pal.size() && palette < 0; ++i)
            if (pal[i].type == p->type) palette = static_cast<int>(i);
        const std::string enemy = p->type == "enemy" ? p->propStr("enemy") : std::string();
        if (palette >= 0 || !enemy.empty())
            items.push_back(shell::command("card", std::format("Fiche : {0}", enemy.empty() ? typeName(p->type) : enemy), "",
                                           [this, palette, enemy] { openLibInfo(enemy.empty() ? palette : -1, enemy); }));
        // Its links: each object named, then a pick in the view for each link.
        std::vector<shell::MenuItem> links, picks, from;
        if (const ObjectTypeInfo* t = ObjectTypes::find(p->type))
            for (const auto& pd : t->props) {
                if (pd.type != PropType::ObjectRef) continue;
                for (const std::string& target : refIds(p->propStr(pd.key.c_str()))) {
                    const LevelObject* o = level_.findObject(target);
                    links.push_back(shell::command("ref" + target, o ? std::format("Aller à {0} ({1})", target, typeName(o->type)) : std::format("{0} : introuvable", target),
                                                   "", [goTo, target] { goTo(target); }, o != nullptr));
                }
                const std::string key = pd.key;
                picks.push_back(shell::command("pick" + key, std::format("Choisir dans la vue : {0}", pd.label), "", [this, key] {
                    pickTarget_ = key;
                    flash("Choisissez l'objet à lier : un clic dans la vue, ou sa ligne dans Structure · Échap ou B : annuler");
                }, editable));
            }
        for (const auto& other : level_.objects) {
            if (other.id == id) continue;
            const ObjectTypeInfo* ot = ObjectTypes::find(other.type);
            if (!ot) continue;
            for (const auto& pd : ot->props) {
                if (pd.type != PropType::ObjectRef) continue;
                const auto ids = refIds(other.propStr(pd.key.c_str()));
                if (std::find(ids.begin(), ids.end(), id) == ids.end()) continue;
                const std::string oid = other.id;
                from.push_back(shell::command("from" + oid, std::format("Aller à {0} ({1}, le cite)", oid, ot->name), "", [goTo, oid] { goTo(oid); }));
                break;
            }
            if (from.size() >= 8) break;  // shortcut: 8 at most in a menu, the panel's « Relations » lists them all
        }
        for (auto* group : {&links, &from, &picks})
            if (!group->empty()) {
                items.push_back(shell::separator());
                for (auto& it : *group) items.push_back(std::move(it));
            }
    }
    items.push_back(shell::separator());
    const std::vector<shell::Menu> menus = buildMenus();
    const auto copyOf = [&](const char* menu, const char* id) {
        for (const shell::Menu& m : menus)
            if (m.id == menu)
                for (const shell::MenuItem& it : m.items)
                    if (it.id == id) items.push_back(it);
    };
    for (const char* id : {"cut", "copy"}) copyOf("edit", id);
    items.push_back(shell::command("pastehere", "Coller ici", "", [this, w] { paste(w); }, !clipboard_.empty() && editable));
    for (const char* id : {"dup", "delete"}) copyOf("edit", id);
    items.push_back(shell::separator());
    for (const char* id : {"rotate", "flip", "group", "ungroup"}) copyOf("edit", id);
    items.push_back(shell::separator());
    items.push_back(shell::command("testhere", "Tester d'ici", "", [this, w] { testFrom(w); }));
    shell_.context.open(at, std::move(items), keyboard);
}

void LevelEditorScene::objectRowMenu(const LevelObject& o, const Rect& row) {
    UIContext& ui = g_.ui;
    InputManager& in = g_.app.input();
    if (!ui.inputEnabled) return;
    const bool mouse = in.mousePressed(SDL_BUTTON_RIGHT) && row.contains(in.mousePos());
    if (!mouse && !(shell_.contextKeyPressed() && ui.focused("O" + o.id))) return;
    if (!selection_.count(o.id)) selection_ = {o.id};
    openObjectMenu(mouse ? in.mousePos() : Vec2{row.x + ui.s(24), row.bottom()}, o.rect.center(), !mouse);
}

}  // namespace cosmic
