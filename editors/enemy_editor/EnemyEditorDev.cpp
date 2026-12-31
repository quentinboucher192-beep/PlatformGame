// The enemy editor's « <dev> » tab (docs/EDITORS.md): the entity's files as they are, next to the form.
//   - enemy.json and animation.json as text (the game's code view: monospace cells, line numbers, scroll,
//     selection, Ctrl+C / V / X / A, and Ctrl+Z here), checked live with the format's real rules (EnemyPackage:
//     checkEnemyDefinition, checkEnemyAnimation, checkEnemySprite): each problem with its line, a click (or A /
//     Entrée on it) goes there. « Appliquer » loads the text into the editor (the form shows it at once); it is
//     greyed while the text has a problem the entity did not already have (a native boss's sheet larger than the
//     format allows does not block its definition). « Annuler les modifications » goes back to the editor's. The
//     form edited, the text follows when it has no change of its own.
//   - sprite.png, the whole sheet: zoom (nearest pixels), pan, the frame grid and the clip of each row; « Remplacer
//     le PNG… » (a file window, or a .png dropped on the window), checked first (RGBA, exactly the size the animation
//     says); « Exporter le PNG » (the exports folder); small retouches (pencil, eraser, picker, undo: the Studio's
//     pixel tools).
// Nothing is written here: « Enregistrer » writes the entity, its animation and its sheet (a player's own entity:
// its sheet under its own name, sprites/enemies/user/<id>_<sha12>.png); in ADMINISTRATION « Publier… » publishes the
// definition. A native, and an entity made online for a player, stay read-only (EnemyEditAccess); their sheet and
// clips are never changed here (an entity made online: replaced by an import).

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <cmath>

#include "editors/enemy_editor/EnemyEditorScene.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/cosmetics/CreationImages.h"
#include "packaging/Sha256.h"
#include "ui/studio/StudioImage.h"
#include "ui/widgets/CodeView.h"
#include "ui/widgets/FileDialogs.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

struct EnemyEditorScene::Dev {
    Dev() = default;  // not an aggregate: MSVC refuses `Dev{}` as aggregate initialization (C2512)
    std::string forId;      // the entity its texts were read for
    int file = 0;           // 0 enemy.json, 1 animation.json, 2 sprite.png
    std::string text[2];    // as edited
    std::string base[2];    // as the editor has them
    CodeViewState view[2];
    std::vector<std::string> undo[2];
    std::vector<EnemyProblem> problems;  // of the texts as edited (and of the sheet)
    std::set<std::string> baseline;      // those the entity already had (never blocking)
    std::string checked[3];              // what the problems were computed for
    EnemyRefs refs;
    // The sheet.
    std::string png;        // its PNG: the editor's, or the one replacing it / retouched
    std::string pngFor;     // the texture it was read for
    studio::PixelImage px;
    bool sheetChanged = false;  // replaced or retouched, not written yet
    bool retouched = false;     // px holds pixels newer than png
    TexturePtr tex;
    bool texDirty = false;
    float zoom = 0.0f;  // 0: the whole sheet in view
    Vec2 pan{};
    bool panning = false;
    Vec2 panFrom{}, panStart{};
    int tool = 0;  // 0 move, 1 pencil, 2 eraser, 3 picker
    studio::Px color{255, 255, 255, 255};
    studio::ImageHistory history;
    bool stroking = false;
    studio::PixelImage before;
    int lastX = -1, lastY = -1;
    std::string message;
    bool messageError = false;
    int dialog = 0;
};

namespace {

std::string key(const EnemyProblem& p) { return p.file + "|" + p.text; }

std::string pretty(const Json& j) { return j.dump(2) + "\n"; }

/// Problems of the three files (the definition first: the animation is checked against the clips it plays).
std::vector<EnemyProblem> problemsOf(const EnemyRefs& refs, const std::string& def, const std::string& anim, const std::string& png) {
    EnemyCheck c;
    const Json d = Json::parse(def, nullptr, false);
    checkEnemyDefinition(refs, def, c, d.is_object() ? jstr(d, "animation") : std::string());
    if (!anim.empty()) {
        const Json a = Json::parse(anim, nullptr, false);
        checkEnemyAnimation(anim, c, a.is_object() ? jstr(a, "texture") : std::string());
        if (!png.empty() && c.frameW > 0) checkEnemySprite(png, c, false);
    }
    return c.problems;
}

/// Its pixels as a texture (nearest pixels).
TexturePtr textureOf(Renderer& r, const studio::PixelImage& px) {
    if (px.empty()) return nullptr;
    SDL_Surface* s = SDL_CreateSurfaceFrom(px.w(), px.h(), SDL_PIXELFORMAT_RGBA32, const_cast<uint8_t*>(px.data().data()), px.w() * 4);
    if (!s) return nullptr;
    TexturePtr t = r.textureFromSurface(s, "dev-sheet", true);
    SDL_DestroySurface(s);
    return t;
}

}  // namespace

EnemyEditorScene::Dev& EnemyEditorScene::dev() {
    if (!dev_) dev_ = std::make_shared<Dev>();
    Dev& d = *dev_;
    const std::string model[2] = {pretty(work_.toJson()), anim_ ? pretty(anim_->toJson()) : std::string()};
    bool needBaseline = false;
    if (d.forId != selectedId_) {
        // Another entity: everything read again, and the problems it already has kept as the baseline.
        const int file = d.file;
        d = Dev{};
        d.file = file;
        d.forId = selectedId_;
        d.refs = EnemyRefs::ofGame(g_.content, &g_.app.resources());
        for (int i = 0; i < 2; ++i) d.text[i] = d.base[i] = model[i];
        needBaseline = true;
    }
    // The form edited: the text follows when it has no change of its own.
    for (int i = 0; i < 2; ++i) {
        if (d.text[i] == d.base[i]) d.text[i] = model[i];
        d.base[i] = model[i];
    }
    // The sheet the editor shows (unless one replaces it here).
    if (!d.sheetChanged && anim_ && d.pngFor != anim_->texturePath) {
        d.pngFor = anim_->texturePath;
        d.png.clear();
        d.px = {};
        d.history.clear();
        std::optional<std::vector<uint8_t>> bytes;
        if (!anim_->textureFile.empty()) bytes = FileUtil::readBinary(Paths::fromUtf8(anim_->textureFile));
        if (!bytes)
            if (auto at = g_.app.resources().resolve(anim_->texturePath)) bytes = FileUtil::readBinary(*at);
        if (bytes) {
            d.png.assign(bytes->begin(), bytes->end());
            int w = 0, h = 0;
            std::vector<uint8_t> rgba;
            if (decodeImage(bytes->data(), bytes->size(), w, h, rgba)) d.px = studio::PixelImage::fromRgba(w, h, std::move(rgba));
        }
        d.tex = anim_->texture;
        d.texDirty = false;
    }
    if (needBaseline)
        for (const EnemyProblem& p : problemsOf(d.refs, model[0], model[1], d.png)) d.baseline.insert(key(p));
    // Checked again when a text or the sheet changed.
    const std::string pngKey = d.retouched ? std::string("retouched") : Sha256::hex(d.png).substr(0, 16);
    if (d.checked[0] != d.text[0] || d.checked[1] != d.text[1] || d.checked[2] != pngKey) {
        d.checked[0] = d.text[0];
        d.checked[1] = d.text[1];
        d.checked[2] = pngKey;
        d.problems = problemsOf(d.refs, d.text[0], d.text[1], d.retouched ? std::string() : d.png);
    }
    return d;
}

std::string EnemyEditorScene::devText(int file) { return dev().text[std::clamp(file, 0, 1)]; }

void EnemyEditorScene::devEdit(int file, const std::string& text) {
    Dev& d = dev();
    const int f = std::clamp(file, 0, 1);
    if (d.text[f] == text) return;
    d.undo[f].push_back(d.text[f]);
    if (d.undo[f].size() > 200) d.undo[f].erase(d.undo[f].begin());
    d.text[f] = text;
    dev();  // checked at once
}

std::vector<EnemyProblem> EnemyEditorScene::devProblems(int file) {
    Dev& d = dev();
    const char* names[] = {enemyformat::kEnemyFile, enemyformat::kAnimationFile, enemyformat::kSpriteFile};
    std::vector<EnemyProblem> out;
    for (const EnemyProblem& p : d.problems)
        if (file < 0 || p.file == names[std::clamp(file, 0, 2)]) out.push_back(p);
    return out;
}

bool EnemyEditorScene::devApply(std::string* error) {
    Dev& d = dev();
    auto fail = [&](const std::string& why) {
        d.message = why;
        d.messageError = true;
        if (error) *error = why;
        return false;
    };
    const EnemyEditAccess acc = access();
    if (!acc.fields) return fail("Lecture seule : « Dupliquer pour modifier » crée votre copie.");
    for (const EnemyProblem& p : d.problems)
        if (!d.baseline.count(key(p))) return fail("Corrigez d'abord les erreurs de la liste.");
    const bool defEdited = d.text[0] != d.base[0], animEdited = d.text[1] != d.base[1];
    if (animEdited && !acc.animation)
        return fail("Les clips de cette entité restent ceux de sa planche ici (une entité native : ceux du jeu ; créée en ligne : un import les remplace).");
    if (defEdited) {
        const Json j = Json::parse(d.text[0], nullptr, false);
        if (!j.is_object()) return fail("enemy.json : JSON invalide.");
        EnemyDefinition def = EnemyDefinition::fromJson(j);
        if (!acc.id && def.id != work_.id) return fail("L'identifiant reste « " + work_.id + " » ici.");
        def.builtin = work_.builtin;
        def.assetRoot = work_.assetRoot;
        def.sourcePath = work_.sourcePath;
        const bool otherAnimation = def.animation != work_.animation;
        work_ = std::move(def);
        if (otherAnimation) loadAnimation();
    }
    if (animEdited) {
        const Json a = Json::parse(d.text[1], nullptr, false);
        auto set = a.is_object() ? AnimationSet::fromJson(a, animPath_) : nullptr;
        if (!set) return fail("animation.json : animation illisible.");
        if (anim_ && set->texturePath == anim_->texturePath) {
            set->texture = anim_->texture;
            set->textureFile = anim_->textureFile;
        } else {
            set->texture = g_.app.resources().texture(set->texturePath);
        }
        if (d.sheetChanged && d.tex) set->texture = d.tex;
        anim_ = set;
        previewAnim_.setSet(anim_);
        const auto clips = clipNames();
        previewClip_ = 0;
        if (!clips.empty()) previewAnim_.play(clips.front(), true);
        animDirty_ = true;
        dirty_ = true;
    }
    changed();
    arenaDirty_ = true;
    // The texts as the editor writes them now (the form shows the same).
    d.text[0] = d.base[0] = pretty(work_.toJson());
    if (anim_) d.text[1] = d.base[1] = pretty(anim_->toJson());
    d.message = "Appliqué : les onglets de l'éditeur le montrent. « Enregistrer » l'écrit.";
    d.messageError = false;
    dev();
    return true;
}

void EnemyEditorScene::devRevert() {
    Dev& d = dev();
    for (int i = 0; i < 2; ++i)
        if (d.text[i] != d.base[i]) {
            d.undo[i].push_back(d.text[i]);
            d.text[i] = d.base[i];
        }
    d.message = "Modifications du texte annulées.";
    d.messageError = false;
    dev();
}

bool EnemyEditorScene::devReplaceSheet(const std::string& png, std::string* error) {
    Dev& d = dev();
    auto fail = [&](const std::string& why) {
        d.message = why;
        d.messageError = true;
        if (error) *error = why;
        return false;
    };
    if (!access().animation)
        return fail("Lecture seule : la planche de cette entité reste la sienne ici (native : celle du jeu ; créée en ligne : un import la remplace).");
    if (!anim_) return fail("Cette entité n'a pas d'animation.");
    // Checked against the animation it plays: RGBA 8 bits, exactly the size of its frames and rows.
    EnemyCheck c;
    checkEnemyDefinition(d.refs, d.base[0], c, work_.animation);
    checkEnemyAnimation(d.base[1], c, anim_->texturePath);
    c.problems.clear();
    checkEnemySprite(png, c, true);
    if (!c.ok()) {
        std::string why = "PNG refusé : ";
        for (size_t i = 0; i < c.problems.size() && i < 3; ++i) why += (i ? " · " : "") + c.problems[i].text;
        return fail(why);
    }
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
    if (!decodeImage(reinterpret_cast<const uint8_t*>(png.data()), png.size(), w, h, rgba)) return fail("PNG refusé : illisible.");
    d.png = png;
    d.px = studio::PixelImage::fromRgba(w, h, std::move(rgba));
    d.history.clear();
    d.retouched = false;
    d.sheetChanged = true;
    d.tex = textureOf(g_.app.renderer(), d.px);
    // The editor plays it at once (its own copy of the animation: the cache keeps the original).
    anim_ = std::make_shared<AnimationSet>(*anim_);
    anim_->texture = d.tex;
    previewAnim_.setSet(anim_);
    const auto clips = clipNames();
    if (!clips.empty()) previewAnim_.play(clips[std::min<size_t>(previewClip_, clips.size() - 1)], true);
    animDirty_ = true;
    dirty_ = true;
    arenaDirty_ = true;
    d.message = "Planche remplacée (" + std::to_string(w) + " × " + std::to_string(h) + ") : « Enregistrer » l'écrit avec l'animation.";
    d.messageError = false;
    return true;
}

bool EnemyEditorScene::devWriteSheet() {
    if (!dev_ || !dev_->sheetChanged || !anim_) return true;
    Dev& d = *dev_;
    std::string png = d.png;
    if (d.retouched) {
        const std::vector<uint8_t> bytes = encodePng(d.px.w(), d.px.h(), d.px.data());
        if (bytes.empty()) return false;
        png.assign(bytes.begin(), bytes.end());
    }
    // Its own file, named after its bytes (never over another): the animation points at it.
    const std::string rel = "sprites/enemies/user/" + FileUtil::slugify(work_.id) + "_" + Sha256::hex(png).substr(0, 12) + ".png";
    if (!FileUtil::writeTextAtomic(Paths::userDir() / "assets" / Paths::fromUtf8(rel), png)) return false;
    anim_->texturePath = rel;
    d.png = png;
    d.retouched = false;
    d.sheetChanged = false;
    d.pngFor.clear();  // read again from the file written
    return true;
}

void EnemyEditorScene::handleEvent(const SDL_Event& e) {
    if (e.type != SDL_EVENT_DROP_FILE || !e.drop.data || tab_ != 7) return;
    const fs::path p = Paths::fromUtf8(e.drop.data);
    if (FileUtil::extensionLower(p) != ".png") {
        dev().message = "Seul un PNG se dépose ici : il remplace la planche.";
        dev().messageError = true;
        return;
    }
    auto bytes = FileUtil::readBinary(p);
    if (!bytes) return;
    dev().file = 2;
    devReplaceSheet(std::string(bytes->begin(), bytes->end()));
}

EnemyEditorScene::DevLayout EnemyEditorScene::devLayout(UIContext& ui, const Rect& r, int file, size_t problems, bool retouch) {
    DevLayout L;
    const Rect in{r.x + ui.s(12), r.y + ui.s(4), r.w - ui.s(24), r.h - ui.s(12)};
    L.files = {in.x, in.y, in.w, ui.s(40)};
    float y = L.files.bottom() + ui.s(10);
    const float bh = ui.s(44), gap = ui.s(8), half = (in.w - gap) * 0.5f;
    auto fitBoth = [&](const char* a, const char* b, float room) {
        return std::min(ui.fitFont(a, FontFace::Bold, 15, room - ui.s(24), 0.6f), ui.fitFont(b, FontFace::Bold, 15, room - ui.s(24), 0.6f));
    };
    if (file < 2) {
        L.buttonSize = fitBoth("Appliquer", "Annuler les modifications", half);
        const float by = in.bottom() - bh;
        L.apply = {in.x, by, half, bh};
        L.revert = {in.x + half + gap, by, half, bh};
        L.status = {in.x, by - ui.s(8) - ui.s(22), in.w, ui.s(22)};
        // The problems above it: as many rows as a third of the room takes (at most 6), scrolled.
        const float rowH = ui.s(30), room = L.status.y - ui.s(8) - y;
        size_t rows = std::min<size_t>(problems, 6);
        while (rows > 0 && rowH * static_cast<float>(rows) > room * 0.35f) --rows;
        L.problemRows = rows;
        const float ph = rowH * static_cast<float>(rows);
        L.problems = {in.x, L.status.y - ui.s(8) - ph, in.w, ph};
        L.code = {in.x, y, in.w, std::max(ui.s(80), (rows ? L.problems.y : L.status.y) - ui.s(8) - y)};
        return L;
    }
    L.buttonSize = fitBoth("Remplacer le PNG…", "Exporter le PNG", half);
    L.replace = {in.x, y, half, bh};
    L.exportPng = {in.x + half + gap, y, half, bh};
    y += bh + gap;
    L.zoomOut = {in.x, y, bh, bh};
    L.zoomIn = {in.x + bh + gap, y, bh, bh};
    const float fitW = std::min(in.w - 2 * (bh + gap), ui.text().measure("Tout voir", FontFace::Bold, ui.s(L.buttonSize)).x + ui.s(36));
    L.fit = {L.zoomIn.right() + gap, y, fitW, bh};
    y += bh + gap;
    if (retouch) {
        // Crayon, Gomme, Pipette, the colour (a square), Annuler: one row, equal letters.
        const char* labels[] = {"Crayon", "Gomme", "Pipette", "Annuler"};
        const float cw = (in.w - bh - 4 * gap) / 4.0f;
        L.toolSize = 14;
        for (const char* l : labels) L.toolSize = std::min(L.toolSize, ui.fitFont(l, FontFace::Bold, 14, cw - ui.s(20), 0.6f));
        float x = in.x;
        for (int i = 0; i < 5; ++i) {
            const float w = i == 3 ? bh : cw;
            L.tools.push_back({x, y, w, bh});
            x += w + gap;
        }
        y += bh + gap;
    }
    L.message = {in.x, in.bottom() - ui.s(40), in.w, ui.s(40)};
    L.sheet = {in.x, y, in.w, std::max(ui.s(60), L.message.y - ui.s(8) - y)};
    return L;
}

void EnemyEditorScene::drawDev(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    Dev& d = dev();
    const EnemyEditAccess acc = access();
    const bool retouch = acc.animation && !d.px.empty();
    // A file window answered (« Remplacer le PNG… »).
    if (d.dialog) {
        if (auto res = FileDialogs::result(d.dialog)) {
            d.dialog = 0;
            if (!res->empty()) {
                if (auto bytes = FileUtil::readBinary(Paths::fromUtf8(*res))) devReplaceSheet(std::string(bytes->begin(), bytes->end()));
                else {
                    d.message = "Lecture du fichier impossible.";
                    d.messageError = true;
                }
            }
        }
    }
    ui.pushId("dev");
    const DevLayout L = devLayout(ui, r, d.file, d.file < 2 ? devProblems(d.file).size() : 0, retouch);
    {
        i18n::Verbatim names;  // file names
        std::vector<std::string> files = {enemyformat::kEnemyFile, enemyformat::kAnimationFile, enemyformat::kSpriteFile};
        ui.tabs("files", L.files, files, d.file);
    }
    if (d.file < 2) {
        const int f = d.file;
        const bool editable = f == 0 ? acc.fields : acc.fields && acc.animation;
        std::string text = d.text[f];
        const std::string name = f == 0 ? "codedef" : "codeanim";
        if (codeView(ui, name, L.code, text, d.view[f], editable)) devEdit(f, text);
        // Ctrl+Z while the text is being edited: the text as it was before its last change (otherwise the editor's own
        // Ctrl+Z takes back the form's last change, and the text follows it).
        InputManager& in = ui.input();
        if (in.ctrl() && in.shortcutPressed(SDLK_Z) && d.view[f].editing && !d.undo[f].empty()) {
            d.text[f] = d.undo[f].back();
            d.undo[f].pop_back();
            d.view[f].caret = d.view[f].anchor = std::min(d.view[f].caret, d.text[f].size());
            dev();
        }
        // Its problems: each row goes to its line.
        const std::vector<EnemyProblem> mine = devProblems(f);
        if (L.problems.h > 0) {
            art.panel(L.problems, ui.s(6), ui.theme().danger.withAlpha(30));
            const float rowH = ui.s(30);
            ui.beginScroll("problems", L.problems, rowH * static_cast<float>(mine.size()));
            float y = L.problems.y - ui.scrollOffset();
            for (size_t i = 0; i < mine.size(); ++i) {
                const Rect row{L.problems.x, y, L.problems.w - ui.s(14), rowH};
                y += rowH;
                bool hovered = false;
                if (ui.hotspot("problem" + std::to_string(i), row, &hovered) && mine[i].line > 0) {
                    d.view[f].scrollTo = mine[i].line;
                    d.view[f].markLine = mine[i].line;
                }
                if (hovered || ui.focused("problem" + std::to_string(i))) art.panel(row, ui.s(4), ui.theme().danger.withAlpha(50));
                const bool old = d.baseline.count(key(mine[i])) > 0;
                const std::string t = (mine[i].line > 0 ? "Ligne " + std::to_string(mine[i].line) + " : " : std::string()) + mine[i].text +
                                      (old ? std::string(" (déjà présent)") : std::string());
                ui.label(ui.elide(t, FontFace::Body, 14, row.w - ui.s(16)), {row.x + ui.s(8), row.center().y}, 14, old ? ui.theme().textDim : ui.theme().danger,
                         Align::Left, FontFace::Body, VAlign::Middle);
            }
            ui.endScroll();
        }
        // Where it stands.
        size_t blocking = 0;
        for (const EnemyProblem& p : d.problems) blocking += d.baseline.count(key(p)) ? 0 : 1;
        const bool edited = d.text[0] != d.base[0] || d.text[1] != d.base[1];
        std::string status = !d.message.empty() ? d.message
                             : !editable        ? std::string("Lecture seule : ce fichier se lit et se copie ici.")
                             : blocking > 0     ? std::to_string(blocking) + (blocking > 1 ? " erreurs à corriger avant « Appliquer »" : " erreur à corriger avant « Appliquer »")
                             : edited           ? std::string("Vérifié : « Appliquer » le donne à l'éditeur.")
                                                : std::string("Identique à l'éditeur.");
        const Color sc = (!d.message.empty() && d.messageError) || (d.message.empty() && blocking > 0) ? ui.theme().danger : ui.theme().textDim;
        const float fs = ui.fitFont(status, FontFace::Body, 14, L.status.w, 0.8f);
        ui.label(ui.elide(status, FontFace::Body, fs, L.status.w), {L.status.x, L.status.center().y}, fs, sc, Align::Left, FontFace::Body, VAlign::Middle);
        if (edited && !d.message.empty() && d.message.rfind("Appliqué", 0) == 0) d.message.clear();
        UIContext::ButtonStyle ap;
        ap.small = true;
        ap.primary = edited;
        ap.fontSize = L.buttonSize;
        ap.enabled = edited && blocking == 0 && acc.fields;
        if (ui.button("apply", L.apply, "Appliquer", ap)) devApply();
        UIContext::ButtonStyle rv;
        rv.small = true;
        rv.fontSize = L.buttonSize;
        rv.enabled = edited;
        if (ui.button("revert", L.revert, "Annuler les modifications", rv)) devRevert();
        ui.popId();
        return;
    }
    // ---- the sheet
    UIContext::ButtonStyle bs;
    bs.small = true;
    bs.fontSize = L.buttonSize;
    bs.enabled = acc.animation && d.dialog == 0;
    if (ui.button("replace", L.replace, "Remplacer le PNG…", bs))
        d.dialog = FileDialogs::openFile(g_.app.window(), "Planche (sprite.png)", "png", Paths::toUtf8(Paths::exportsDir()));
    bs.enabled = !d.png.empty() || !d.px.empty();
    if (ui.button("export", L.exportPng, "Exporter le PNG", bs)) {
        std::string png = d.png;
        if (d.retouched) {
            const std::vector<uint8_t> b = encodePng(d.px.w(), d.px.h(), d.px.data());
            png.assign(b.begin(), b.end());
        }
        std::error_code ec;
        fs::create_directories(Paths::exportsDir(), ec);
        const std::string base = FileUtil::slugify(work_.id.empty() ? std::string("entite") : work_.id) + "_sprite";
        fs::path out = Paths::exportsDir() / Paths::fromUtf8(base + ".png");
        for (int n = 2; fs::exists(out, ec) && n < 1000; ++n) out = Paths::exportsDir() / Paths::fromUtf8(base + "_" + std::to_string(n) + ".png");
        const bool ok = !png.empty() && FileUtil::writeTextAtomic(out, png);
        d.message = ok ? "PNG exporté : " + Paths::toUtf8(out) : std::string("Export impossible.");
        d.messageError = !ok;
    }
    UIContext::ButtonStyle zs;
    zs.small = true;
    zs.fontSize = L.buttonSize;
    zs.enabled = !d.px.empty();
    const float fitZoom = d.px.empty() ? 1.0f : std::max(0.05f, std::min(L.sheet.w / d.px.w(), L.sheet.h / d.px.h()));
    const float zoom = d.zoom > 0 ? d.zoom : fitZoom;
    if (ui.button("zoomout", L.zoomOut, "-", zs)) d.zoom = std::max(0.25f, zoom / 2.0f);
    if (ui.button("zoomin", L.zoomIn, "+", zs)) d.zoom = std::min(32.0f, zoom * 2.0f);
    if (ui.button("fit", L.fit, "Tout voir", zs)) {
        d.zoom = 0;
        d.pan = {};
    }
    if (retouch) {
        const char* labels[] = {"Crayon", "Gomme", "Pipette", "", "Annuler"};
        for (int i = 0; i < 5; ++i) {
            const Rect& c = L.tools[static_cast<size_t>(i)];
            if (i == 3) {  // the colour: picked with the picker
                art.panel(c.expanded(-ui.s(6)), ui.s(4), Color{d.color.r, d.color.g, d.color.b, 255});
                art.rim(c.expanded(-ui.s(6)), ui.s(4), ui.theme().border, ui.s(1.5f));
                continue;
            }
            UIContext::ButtonStyle ts;
            ts.small = true;
            ts.fontSize = L.toolSize;
            ts.selected = i < 3 && d.tool == i + 1;
            ts.enabled = i < 3 || d.history.canUndo();
            if (!ui.button("tool" + std::to_string(i), c, labels[i], ts)) continue;
            if (i < 3) d.tool = d.tool == i + 1 ? 0 : i + 1;
            else if (d.history.undo(d.px)) {
                d.retouched = d.sheetChanged = true;
                d.texDirty = true;
            }
        }
    }
    // The sheet: nearest pixels, its frame grid, the clip of each row.
    art.panel(L.sheet, ui.s(6), Color{6, 9, 20, 255});
    if (d.texDirty) {
        d.tex = textureOf(g_.app.renderer(), d.px);
        d.texDirty = false;
        if (anim_ && d.tex) {
            if (anim_ == g_.app.resources().animation(animPath_)) anim_ = std::make_shared<AnimationSet>(*anim_);  // never the cache's
            anim_->texture = d.tex;
            previewAnim_.setSet(anim_);
            animDirty_ = true;
            dirty_ = true;
        }
    }
    if (!d.px.empty() && d.tex) {
        const float sw = d.px.w() * zoom, sh = d.px.h() * zoom;
        const Vec2 origin{L.sheet.center().x - sw * 0.5f + d.pan.x, L.sheet.center().y - sh * 0.5f + d.pan.y};
        ui.r().pushClip(L.sheet);
        const Rect src{0, 0, static_cast<float>(d.px.w()), static_cast<float>(d.px.h())};
        ui.r().drawTexture(*d.tex, &src, {origin.x, origin.y, sw, sh});
        if (anim_ && anim_->frameWidth > 0 && anim_->frameHeight > 0) {
            const float fw = anim_->frameWidth * zoom, fh = anim_->frameHeight * zoom;
            const Color grid = ui.theme().accent.withAlpha(90);
            if (fw >= 3)
                for (float x = origin.x; x <= origin.x + sw + 0.5f; x += fw) art.line({x, origin.y}, {x, origin.y + sh}, 1.0f, grid);
            if (fh >= 3)
                for (float y = origin.y; y <= origin.y + sh + 0.5f; y += fh) art.line({origin.x, y}, {origin.x + sw, y}, 1.0f, grid);
            // The clip of each row, at its left (when the row is tall enough to read it).
            if (fh >= ui.s(16)) {
                i18n::Verbatim clipNamesAsThey;
                for (const auto& [n, c] : anim_->clips) {
                    const float ly = origin.y + c.row * fh;
                    const float fs = std::min(13.0f, fh / ui.scale() * 0.7f);
                    const float tw = ui.text().measure(n, FontFace::Bold, ui.s(fs)).x;
                    art.flat({origin.x + ui.s(2), ly + ui.s(2), tw + ui.s(8), ui.s(fs) + ui.s(4)}, 0.0f, Color{0, 0, 0, 170});
                    ui.label(n, {origin.x + ui.s(6), ly + ui.s(4)}, fs, ui.theme().warm, Align::Left, FontFace::Bold);
                }
            }
        }
        ui.r().popClip();
        // The mouse: the wheel zooms, a drag pans (or draws with a tool).
        InputManager& in = ui.input();
        const Vec2 m = in.mousePos();
        const bool over = ui.acceptsInput() && L.sheet.contains(m);
        if (over) {
            ui.claimWheel(L.sheet);
            if (in.wheel() != 0) d.zoom = std::clamp(zoom * (in.wheel() > 0 ? 1.25f : 0.8f), 0.25f, 32.0f);
        }
        const int px = static_cast<int>(std::floor((m.x - origin.x) / zoom)), py = static_cast<int>(std::floor((m.y - origin.y) / zoom));
        if (d.tool == 0 || !retouch) {
            if (over && in.mousePressed(SDL_BUTTON_LEFT)) {
                d.panning = true;
                d.panFrom = m;
                d.panStart = d.pan;
            }
            if (d.panning && in.mouseDown(SDL_BUTTON_LEFT)) d.pan = d.panStart + (m - d.panFrom);
            else d.panning = false;
        } else if (d.tool == 3) {
            if (over && in.mousePressed(SDL_BUTTON_LEFT) && d.px.bounds().contains(px, py)) {
                d.color = d.px.get(px, py);
                d.color.a = 255;
                d.tool = 1;
            }
        } else {
            if (over && in.mousePressed(SDL_BUTTON_LEFT) && d.px.bounds().contains(px, py)) {
                d.stroking = true;
                d.before = d.px;
                d.lastX = px;
                d.lastY = py;
            }
            if (d.stroking && in.mouseDown(SDL_BUTTON_LEFT)) {
                studio::Canvas cv{d.px, d.px.bounds()};
                const studio::Px c = d.tool == 2 ? studio::Px{0, 0, 0, 0} : d.color;
                if (!studio::drawLine(cv, d.lastX, d.lastY, px, py, c).empty()) d.texDirty = true;
                d.lastX = px;
                d.lastY = py;
            } else if (d.stroking) {
                d.stroking = false;
                if (d.history.record(d.tool == 2 ? "Gomme" : "Crayon", d.before, d.px)) {
                    d.retouched = d.sheetChanged = true;
                    d.message = "Planche retouchée : « Enregistrer » l'écrit avec l'animation.";
                    d.messageError = false;
                }
            }
        }
    } else {
        ui.labelWrapped("Pas de planche lisible pour cette entité.", {L.sheet.x + ui.s(12), L.sheet.y + ui.s(12)}, L.sheet.w - ui.s(24), 15, ui.theme().textDim);
    }
    const std::string note = !d.message.empty() ? d.message
                             : acc.animation   ? std::string("Molette : zoom · glisser : déplacer · un .png déposé sur la fenêtre remplace la planche.")
                                               : std::string("Lecture seule : sa planche reste la sienne ici (native : celle du jeu ; créée en ligne : un import la remplace).");
    const Color nc = !d.message.empty() && d.messageError ? ui.theme().danger : ui.theme().textDim;
    if (ui.text().measureWrapped(note, FontFace::Body, ui.s(14), L.message.w).y <= L.message.h + 0.5f)
        ui.labelWrapped(note, {L.message.x, L.message.y}, L.message.w, 14, nc);
    else
        ui.label(ui.elide(note, FontFace::Body, 14, L.message.w), {L.message.x, L.message.center().y}, 14, nc, Align::Left, FontFace::Body, VAlign::Middle);
    ui.popId();
}

}  // namespace cosmic
