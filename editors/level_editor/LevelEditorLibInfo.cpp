// Level editor, 2.183: the card of an item of the library, opened by a right click on its row (or the Menu key, Maj+F10,
// the gamepad's Y while the row has the focus): what it is (its help), its size, its settings, and an example of it in
// the campaign, opened in a tab with the object selected and framed. The campaign's files are read once, off the main
// thread, the first time a card opens.

#include <algorithm>
#include <format>
#include <set>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/core/Tasks.h"
#include "engine/core/WorkerResult.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Text.h"
#include "game/GameServices.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/BossBadge.h"
#include "game/levels/DecorAtlas.h"
#include "game/levels/ObjectTypes.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

std::string number(float v) {
    return v == static_cast<float>(static_cast<int>(v)) ? std::to_string(static_cast<int>(v)) : std::format("{:.1f}", v);
}

}  // namespace

void LevelEditorScene::openLibInfo(int palette, const std::string& enemy) {
    libInfoPalette_ = enemy.empty() ? palette : -1;
    libInfoEnemy_ = enemy;
    modal_ = Modal::LibInfo;
    if (examplesRead_ || examplesJob_.valid()) return;
    // The campaign's levels (the game's own files): per type, how many hold it and the first one with its object.
    std::vector<std::pair<std::string, fs::path>> files;
    for (const LevelEntry* e : g_.content.levels())
        if (e->source == ContentSource::Builtin) files.emplace_back(e->id, e->path);
    examplesJob_ = COSMIC_ASYNC([files]() {
        std::map<std::string, Example> out;
        for (const auto& [id, path] : files) {
            const auto text = FileUtil::readText(path);
            if (!text) continue;
            const Json j = Json::parse(*text, nullptr, false);
            if (!j.is_object() || !j.contains("objects") || !j["objects"].is_array()) continue;
            std::set<std::string> seen;
            for (const Json& o : j["objects"]) {
                if (!o.is_object() || !o.contains("type") || !o["type"].is_string()) continue;
                std::string key = o["type"].get<std::string>();
                if (key == "enemy" && o.contains("props") && o["props"].is_object() && o["props"].contains("enemy") &&
                    o["props"]["enemy"].is_string())
                    key = "enemy:" + o["props"]["enemy"].get<std::string>();
                if (!seen.insert(key).second) continue;
                Example& ex = out[key];
                ++ex.levels;
                if (ex.level.empty() && o.contains("id") && o["id"].is_string()) {
                    ex.level = id;
                    ex.object = o["id"].get<std::string>();
                }
            }
        }
        return out;
    });
}

TexturePtr LevelEditorScene::libraryPicture(int i, Rect& src) {
    const auto& pal = ObjectTypes::palette();
    const ObjectTypeInfo* t = i >= 0 && i < static_cast<int>(pal.size()) ? ObjectTypes::find(pal[static_cast<size_t>(i)].type) : nullptr;
    if (!t) return nullptr;
    TexturePtr tex;
    if (t->id == "player_start")  // a marker of the editor: Nova, as the view shows the start
        if (auto anim = g_.app.resources().animation("animations/nova.json"); anim && anim->texture)
            if (const AnimationClip* c = anim->clip("idle")) {
                src = anim->frameRect(*c, 0);
                return anim->texture;
            }
    if (!ObjectTypes::drawnFromAtlas(*t))  // a sheet of tiles: a part of it, not a picture of the object
        for (const auto& a : t->assets)
            if (a.ends_with(".png")) {
                tex = g_.app.resources().texture(a);
                break;
            }
    if (!tex) {  // drawn by the game: its picture made once (null while it is made, or when the game draws nothing)
        if (const auto made = libIcons_.find(i); made != libIcons_.end()) tex = made->second;
        else libIconsWanted_.insert(i);
    }
    if (tex) {
        const bool strip = tex->width() > 2 * tex->height();  // animation strips: the first frame
        src = {0, 0, static_cast<float>(strip ? tex->height() : tex->width()), static_cast<float>(tex->height())};
    }
    return tex;
}

void LevelEditorScene::drawPicture(const std::string& type, const Json& props, int palette, const Rect& box, Color tint) {
    Renderer& r = g_.app.renderer();
    if (type == "enemy") {
        if (const EnemyDefinition* d = g_.content.enemy(jstr(props, "enemy"))) BossBadge::drawPortrait(r, g_.app.resources(), *d, box, tint);
        return;
    }
    Rect src;
    TexturePtr tex;
    if (type == "decor") {
        if (const DecorSprite* s = DecorAtlas::shared(g_.app.resources()).find(jstr(props, "sprite")); s && s->texture) {
            src = {s->rect.x, s->rect.y, s->rect.w, s->rect.h};
            tex = s->texture;
        }
    } else {
        // The item of its type whose properties it has, the most of them (a tileset, a colour…), else its type's first.
        const auto& pal = ObjectTypes::palette();
        int first = -1, best = -1, most = -1;
        for (size_t i = 0; palette < 0 && i < pal.size(); ++i) {
            if (pal[i].type != type) continue;
            if (first < 0) first = static_cast<int>(i);
            bool all = true;
            for (const auto& [k, v] : pal[i].props.items()) all = all && props.contains(k) && props[k] == v;
            if (all && static_cast<int>(pal[i].props.size()) > most) {
                most = static_cast<int>(pal[i].props.size());
                best = static_cast<int>(i);
            }
        }
        if (palette < 0) palette = best >= 0 ? best : first;
        tex = libraryPicture(palette, src);
    }
    if (!tex || src.w <= 0 || src.h <= 0) return;
    const float k = std::min(box.w / src.w, box.h / src.h);
    r.drawTexture(*tex, &src, Rect::fromCenter(box.center(), {src.w * k, src.h * k}), tint);
}

void LevelEditorScene::modalLibInfo(const Rect& c) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const auto& pal = ObjectTypes::palette();
    const PaletteEntry* entry = libInfoPalette_ >= 0 && libInfoPalette_ < static_cast<int>(pal.size()) ? &pal[static_cast<size_t>(libInfoPalette_)] : nullptr;
    const EnemyDefinition* enemy = libInfoEnemy_.empty() ? nullptr : g_.content.enemy(libInfoEnemy_);
    const ObjectTypeInfo* t = entry ? ObjectTypes::find(entry->type) : nullptr;
    if ((!entry || !t) && !enemy) {
        modal_ = Modal::None;
        return;
    }
    if (examplesJob_.valid()) {
        if (auto r = takeIfReady(examplesJob_, "exemples de la bibliothèque")) {
            examples_ = std::move(*r);
            examplesRead_ = true;
        } else if (!examplesJob_.valid()) {
            examplesRead_ = true;  // the worker failed (reported): no example
        }
    }

    // ---- head: the picture, the name, the kind
    const float pic = ui.s(84);
    const Rect box{c.x, c.y, pic, pic};
    art.panel(box, ui.s(8), Color{6, 9, 20, 255});
    TexturePtr tex;
    Rect src;
    if (enemy) {
        if (AnimationSetPtr anim = g_.app.resources().animation(enemy->animation); anim && anim->texture) {
            const AnimationClip* clip = anim->clip("idle");
            if (!clip && !anim->clips.empty()) clip = &anim->clips.begin()->second;
            tex = anim->texture;
            src = clip ? anim->frameRect(*clip, static_cast<int>(time_ * 8) % std::max(1, clip->frameCount()))
                       : Rect{0, 0, static_cast<float>(anim->frameWidth), static_cast<float>(anim->frameHeight)};
        }
    } else {
        tex = libraryPicture(libInfoPalette_, src);
    }
    if (tex && src.w > 0 && src.h > 0) {
        const float k = std::min((box.w - ui.s(10)) / src.w, (box.h - ui.s(10)) / src.h);
        ui.r().drawTexture(*tex, &src, Rect::fromCenter(box.center(), {src.w * k, src.h * k}));
    } else {
        art.panel(box.expanded(-ui.s(18)), ui.s(5), t ? t->editorColor : Color{255, 77, 109, 255});
    }
    const float tx = box.right() + ui.s(16), tw = c.right() - tx;
    const std::string name = enemy ? enemy->name : entry->label;
    const float nameSize = ui.fitFont(i18n::tr(name), FontFace::Bold, 28, tw);
    ui.label(name, {tx, box.y + ui.s(4)}, nameSize, ui.theme().text, Align::Left, FontFace::Bold);
    const std::string kind = enemy ? std::string("Ennemi") : categoryLabel(t->category);
    ui.label(kind, {tx, box.y + ui.s(48)}, 18, ui.theme().textDim);

    // ---- the buttons, at the bottom (measured), then the text in the room left above them
    UIContext::ButtonStyle st;
    st.small = true;
    st.fontSize = 17;
    const auto width = [&](const char* label) { return ui.text().measure(i18n::tr(label), FontFace::Bold, ui.s(st.fontSize)).x + ui.s(34); };
    const float bh = ui.s(46), by = c.bottom() - bh;

    const std::string key = enemy ? "enemy:" + enemy->id : entry->type;
    const auto ex = examples_.find(key);
    const bool hasExample = ex != examples_.end() && !ex->second.level.empty() && multiDoc();

    float y = box.bottom() + ui.s(18);
    const float room = by - ui.s(16);
    // Each block at its size, or smaller when the card is short, never past the buttons.
    const auto block = [&](const std::string& text, float size, Color col) {
        if (text.empty() || y >= room) return;
        const std::string shown = i18n::tr(text);
        float s = size;
        while (s > 13.0f && y + ui.text().measureWrapped(shown, FontFace::Body, ui.s(s), c.w).y > room) s -= 1.0f;
        i18n::Verbatim words;  // translated above
        y += ui.labelWrapped(ui.text().measureWrapped(shown, FontFace::Body, ui.s(s), c.w).y > room - y ? ui.elide(shown, FontFace::Body, s, c.w) : shown,
                             {c.x, y}, c.w, s, col).y + ui.s(12);
    };
    if (enemy) {
        block(enemy->description, 19, ui.theme().text);
        block(std::format("Points de vie : {} · Dégâts au contact : {}", number(enemy->hp), number(enemy->contactDamage)), 17, ui.theme().textDim);
    } else {
        block(t->help, 19, ui.theme().text);
        const Vec2 size = entry->size.lengthSq() > 0 ? entry->size : t->defaultSize;
        block(std::format("Taille par défaut : {} × {} px", number(size.x), number(size.y)), 17, ui.theme().textDim);
        if (!t->props.empty()) {
            std::string list = i18n::tr("Réglages :");
            for (size_t i = 0; i < t->props.size(); ++i) list += (i ? ", " : " ") + i18n::tr(t->props[i].label);
            block(list, 17, ui.theme().textDim);
        }
    }
    // The example: the first campaign level that holds it.
    std::string exText;
    if (!examplesRead_) {
        exText = "Exemple : recherche dans la campagne…";
    } else if (ex == examples_.end() || ex->second.level.empty()) {
        exText = "Exemple : pas encore utilisé dans la campagne.";
    } else {
        // A model with slots (data/i18n/en.json): the level's name already in the player's language.
        const LevelEntry* le = g_.content.level(ex->second.level);
        const std::string lname = le && !le->name.empty() ? i18n::tr(le->name) : ex->second.level;
        exText = ex->second.levels > 1 ? std::format("Exemple : dans {} niveaux de la campagne, dont « {} ».", ex->second.levels, lname)
                                       : std::format("Exemple : dans le niveau « {} » de la campagne.", lname);
    }
    block(exText, 18, ui.theme().text);

    // ---- buttons: « Voir l'exemple » (a tab on that level, the object selected and framed), « Placer », « Fermer »
    float bx = c.x;
    UIContext::ButtonStyle see = st;
    see.primary = true;
    see.enabled = hasExample;
    const float sw = width("Voir l'exemple");
    if (ui.button("libex", {bx, by, sw, bh}, "Voir l'exemple", see) && hasExample) {
        const Example e = ex->second;
        modal_ = Modal::None;
        if (openInTab(e.level, true))
            if (const LevelObject* o = level_.findObject(e.object)) {
                selection_ = {o->id};
                cam_.center = o->rect.center();
                cam_.zoom = std::max(cam_.zoom, 1.0f);
            }
        return;
    }
    bx += sw + ui.s(12);
    UIContext::ButtonStyle place = st;
    place.enabled = !readOnly_;
    const float pw = width("Placer");
    if (ui.button("libplace", {bx, by, pw, bh}, "Placer", place) && !readOnly_) {
        if (enemy) {
            placeEnemy_ = enemy->id;
        } else {
            paletteIndex_ = libInfoPalette_;
            placeEnemy_.clear();
        }
        placeDecor_.clear();
        tool_ = Tool::Place;
        modal_ = Modal::None;
        if (!ui.usingPointer()) placeAtViewCentre();  // keyboard, gamepad: no click will come
        else flash("Cliquez dans la vue pour le placer");
        return;
    }
    const float cw = width("Fermer");
    if (ui.button("libclose", {c.right() - cw, by, cw, bh}, "Fermer", st) || ui.backPressed()) modal_ = Modal::None;
}

}  // namespace cosmic
