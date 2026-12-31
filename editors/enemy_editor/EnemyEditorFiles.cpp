// Enemy editor: the entities open in tabs (each keeping its whole state while another one is shown) and the explorer of
// the entities (« Mes entités » in the player's folders, « Natives » and « Créées en ligne » by family, « Récents »), with
// the card of the one selected, its context menu, and what it does: rename, duplicate, export, delete, show in its
// folder (docs/EDITORS.md « Éditeur d'ennemis »).

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>

#include "editors/enemy_editor/EnemyEditorScene.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/core/Tasks.h"
#include "engine/core/WorkerResult.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "ui/widgets/FolderList.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

std::string quotedName(const std::string& n) { return i18n::language() == Language::French ? "« " + n + " »" : "\"" + n + "\""; }

/// When the file was last written, as FileUtil::nowString() writes a time ("" : unknown).
std::string fileStamp(const fs::path& p) {
    std::error_code ec;
    const auto ft = fs::last_write_time(p, ec);
    if (ec) return {};
    const auto sys = std::chrono::time_point_cast<std::chrono::system_clock::duration>(ft - fs::file_time_type::clock::now() +
                                                                                       std::chrono::system_clock::now());
    const std::time_t t = std::chrono::system_clock::to_time_t(sys);
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M", &tmv);
    return buf;
}

/// Hit points as the editor shows them: whole when they are, else with one decimal.
std::string hpText(float hp) {
    const float r = std::round(hp);
    if (std::fabs(hp - r) < 0.05f) return std::to_string(static_cast<int>(r));
    char buf[24];
    std::snprintf(buf, sizeof buf, "%.1f", static_cast<double>(hp));
    std::string s = buf;
    if (i18n::language() == Language::French) std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

/// « Natives », « Créées en ligne », « Mes entités »: where an entity is listed.
const char* sectionOf(const ContentDatabase& c, const std::string& id) {
    if (c.isNativeEnemy(id)) return "native";
    if (c.isCreatedEnemy(id)) return "online";
    return "mine";
}

}  // namespace

// ============================================================ the tabs

std::string EnemyEditorScene::docId(int k) const {
    if (k < 0 || k >= docCount()) return {};
    return k == activeDoc_ ? selectedId_ : docs_[static_cast<size_t>(k)].id;
}

bool EnemyEditorScene::docDirty(int k) const {
    if (k < 0 || k >= docCount()) return false;
    return k == activeDoc_ ? dirty_ : docs_[static_cast<size_t>(k)].dirty;
}

std::string EnemyEditorScene::docName(int k) const {
    if (k < 0 || k >= docCount()) return {};
    const EnemyDefinition& d = k == activeDoc_ ? work_ : docs_[static_cast<size_t>(k)].work;
    return d.name.empty() ? docId(k) : d.name;
}

int EnemyEditorScene::docOf(const std::string& id) const {
    if (id.empty()) return -1;
    for (int k = 0; k < docCount(); ++k)
        if (docId(k) == id) return k;
    return -1;
}

const EnemyDefinition* EnemyEditorScene::docDefinition(const std::string& id) const {
    if (const int k = docOf(id); k >= 0) return k == activeDoc_ ? &work_ : &docs_[static_cast<size_t>(k)].work;
    if (!docs_.empty() || id != selectedId_) return g_.content.enemy(id);
    return hasDoc() ? &work_ : g_.content.enemy(id);  // the administration's one entity (no tabs)
}

bool EnemyEditorScene::anyDirty() const {
    if (dirty_ && hasDoc()) return true;
    for (int k = 0; k < docCount(); ++k)
        if (docDirty(k)) return true;
    return false;
}

void EnemyEditorScene::stashDoc() {
    if (docs_.empty() || activeDoc_ < 0 || activeDoc_ >= docCount()) return;
    Doc& d = docs_[static_cast<size_t>(activeDoc_)];
    d.id = selectedId_;
    d.work = work_;
    d.dirty = dirty_;
    d.history = history_;
    d.animDirty = animDirty_;
    d.animPath = animPath_;
    d.animMount = animMount_;
    // Timings changed in the shared animation cache (the « Images / s » slider): the edited set kept here, the cache read
    // again from its file, so that the entity shown next (another one using the same sheet) sees its own timings.
    d.animInCache = animDirty_ && anim_ && anim_ == cachedAnimation();
    d.anim = anim_;
    d.previewClip = previewClip_;
    d.previewPlaying = previewPlaying_;
    d.previewSpeed = previewSpeed_;
    d.tab = tab_;
    d.bossParts = bossParts_;
    d.selectedAttack = selectedAttack_;
    d.selectedPhase = selectedPhase_;
    d.dev = dev_;
    d.lastSaved = lastSaved_;
    if (d.animInCache) discardAnimationEdits();
    animDirty_ = false;
    dev_.reset();
    controlPlayer_ = false;
}

void EnemyEditorScene::restoreDoc(int k) {
    if (k < 0 || k >= docCount()) return;
    activeDoc_ = k;
    Doc& d = docs_[static_cast<size_t>(k)];
    g_.ui.stopEditing();
    work_ = d.work;
    selectedId_ = d.id;
    dirty_ = d.dirty;
    history_ = d.history;
    animPath_ = d.animPath;
    animMount_ = d.animMount;
    animDirty_ = d.animDirty;
    if (d.animInCache) {
        // Its timings put back into the cache (the arena reads the sheet from there).
        AnimationSetPtr fresh = cachedAnimation();
        if (fresh && d.anim) {
            fresh->clips = d.anim->clips;
            anim_ = fresh;
        } else {
            anim_ = d.anim;
        }
    } else if (d.animDirty) {
        anim_ = d.anim;  // its own set (« <dev> »: a sheet replaced, clips applied)
    } else {
        anim_ = cachedAnimation();
    }
    previewAnim_.setSet(anim_);
    const auto clips = clipNames();
    previewClip_ = clips.empty() ? 0 : std::clamp(d.previewClip, 0, static_cast<int>(clips.size()) - 1);
    if (!clips.empty()) previewAnim_.play(clips[static_cast<size_t>(previewClip_)], true);
    previewPlaying_ = d.previewPlaying;
    previewSpeed_ = d.previewSpeed;
    tab_ = d.tab;
    bossParts_ = d.bossParts;
    selectedAttack_ = d.selectedAttack;
    selectedPhase_ = d.selectedPhase;
    dev_ = d.dev;
    lastSaved_ = d.lastSaved;
    d.anim.reset();
    d.dev.reset();
    // Read again for it: its hit parts, its arena.
    partsFor_.clear();
    partsSheet_ = partsPose_ = 0;
    partsStage_.reset();
    partsChosen_.clear();
    controlPlayer_ = false;
    confirmQuit_ = false;
    arenaDirty_ = true;
}

void EnemyEditorScene::switchDoc(int k) {
    if (k < 0 || k >= docCount() || k == activeDoc_) return;
    stashDoc();
    restoreDoc(k);
    explorer_.store().touchRecent(selectedId_);
    explorer_.save();
    revealId_ = selectedId_;
}

bool EnemyEditorScene::openEntity(const std::string& id, bool newTab, bool reveal) {
    if (admin_ || !g_.content.enemy(id)) return false;
    explorer_.store().touchRecent(id);
    explorer_.save();
    if (reveal) revealId_ = id;
    if (const int k = docOf(id); k >= 0) {
        switchDoc(k);
        return true;
    }
    if (docs_.empty() || !hasDoc()) {
        docs_.assign(1, Doc{});
        activeDoc_ = 0;
    } else if (newTab || dirty_) {
        // The tab shown keeps its changes: the entity opens beside it.
        if (docs_.size() >= kMaxDocs) {
            flash("Huit entités sont déjà ouvertes : fermez un onglet pour en ouvrir une autre.", true);
            return false;
        }
        stashDoc();
        docs_.emplace_back();
        activeDoc_ = docCount() - 1;
    } else {
        // The tab shown holds no change: the entity takes its place (its own state put aside first).
        dev_.reset();
    }
    tab_ = std::clamp(tab_, 0, 7);
    select(id);
    docs_[static_cast<size_t>(activeDoc_)].id = id;
    return true;
}

void EnemyEditorScene::closeDoc(int k) {
    if (k < 0 || k >= docCount()) return;
    if (!docDirty(k)) {
        closeDocNow(k);
        return;
    }
    const std::string id = docId(k), name = docName(k);
    std::vector<shell::ConfirmButton> b;
    b.push_back({"Enregistrer", [this, id] { saveAndClose(id); }, true, false, false});
    b.push_back({"Ne pas enregistrer", [this, id] { discardAndClose(id); }, false, true, false});
    b.push_back({"Annuler", {}, false, false, true});
    shell_.confirm.open(i18n::tr("Enregistrer les modifications ?"),
                        quotedName(name) + "\n" + i18n::tr("Cette entité a des modifications non enregistrées."), std::move(b), true);
}

void EnemyEditorScene::saveAndClose(const std::string& id) {
    const int k = docOf(id);
    if (k < 0) return;
    switchDoc(k);
    saveEnemy();
    if (!dirty_) closeDocNow(activeDoc_);  // not written (a message says why): the tab stays open
}

void EnemyEditorScene::discardAndClose(const std::string& id) {
    if (const int k = docOf(id); k >= 0) closeDocNow(k);
}

void EnemyEditorScene::closeDocNow(int k) {
    if (k < 0 || k >= docCount()) return;
    if (k == activeDoc_) {
        discardAnimationEdits();
        dev_.reset();
        if (docs_.size() <= 1) {
            docs_.clear();
            activeDoc_ = 0;
            clearDoc();
            focusExplorer();
            return;
        }
        docs_.erase(docs_.begin() + k);
        restoreDoc(std::min(k, docCount() - 1));
    } else {
        docs_.erase(docs_.begin() + k);
        if (k < activeDoc_) --activeDoc_;
    }
}

void EnemyEditorScene::clearDoc() {
    g_.ui.stopEditing();
    selectedId_.clear();
    work_ = EnemyDefinition{};
    dirty_ = false;
    history_.reset(work_.toJson());
    anim_.reset();
    previewAnim_.setSet(nullptr);
    animDirty_ = false;
    animPath_.clear();
    animMount_.clear();
    arena_.reset();
    arenaDirty_ = true;
    controlPlayer_ = false;
    partsFor_.clear();
    partsChosen_.clear();
    lastSaved_.clear();
}

void EnemyEditorScene::saveAll() {
    if (!multiDoc()) {
        if (hasDoc() && dirty_) saveMain();
        return;
    }
    const int shown = activeDoc_;
    // The others first (each shown in turn for its own way of saving, quietly: no tab nor recent list changes), then
    // the one shown again.
    for (int k = 0; k < docCount(); ++k) {
        if (k == activeDoc_ || !docDirty(k)) continue;
        if (!enemyEditAccess(g_.content, docId(k), false).save) continue;  // a native: nothing to write
        stashDoc();
        restoreDoc(k);
        saveEnemy();
    }
    if (activeDoc_ != shown) {
        stashDoc();
        restoreDoc(shown);
    }
    if (dirty_ && access().save) saveEnemy();
}

// ============================================================ the explorer's items

std::vector<explorer::Section> EnemyEditorScene::sections() const {
    std::vector<explorer::Section> out;
    {
        explorer::Section s;
        s.id = "mine";
        s.title = "Mes entités";
        s.userFolders = true;
        s.empty = "Aucune pour l'instant (Ctrl+N)";
        out.push_back(s);
    }
    bool online = false;
    for (const explorer::Item& it : items_) online = online || it.section == "online";
    if (online) {
        explorer::Section s;
        s.id = "online";
        s.title = "Créées en ligne";
        s.folderOrder = folders::enemyFolderOrder();
        out.push_back(s);
    }
    {
        explorer::Section s;
        s.id = "native";
        s.title = "Natives";
        s.folderOrder = folders::enemyFolderOrder();
        s.foldersStartOpen = false;
        out.push_back(s);
    }
    {
        explorer::Section s;
        s.id = "recent";
        s.title = "Récents";
        s.ordered = true;
        s.empty = "Aucune entité ouverte récemment";
        out.push_back(s);
    }
    return out;
}

void EnemyEditorScene::rebuildItems() {
    items_.clear();
    const UITheme& th = g_.ui.theme();
    auto fill = [&](explorer::Item& it, const EnemyDefinition& d) {
        const std::string sec = sectionOf(g_.content, d.id);
        it.ref = d.id;
        it.name = d.name.empty() ? d.id : d.name;
        it.verbatim = sec == "mine";  // the player's own words; the game's names are translated
        it.readOnly = sec != "mine";
        std::string detail = i18n::tr(familyLabel(d.family));
        if (d.isBoss) detail += " · " + i18n::tr("Boss");
        detail += " · " + i18n::tr(hpText(d.hp) + " PV");
        it.detail = detail;
        it.search = d.id;
        it.marked = docOf(d.id) >= 0;
        it.accent = d.isBoss ? th.danger : (sec == "mine" ? th.warm : th.accent);
    };
    for (const EnemyDefinition* d : g_.content.enemies()) {
        explorer::Item it;
        const std::string sec = sectionOf(g_.content, d->id);
        fill(it, *d);
        it.id = sec + ":" + d->id;
        it.section = sec;
        if (sec != "mine") it.folder = folders::enemyFolder(*d);
        items_.push_back(std::move(it));
    }
    // Récents: the entities last opened that are still there, the newest first.
    for (const std::string& ref : explorer_.store().recent()) {
        const EnemyDefinition* d = g_.content.enemy(ref);
        if (!d) continue;
        explorer::Item it;
        fill(it, *d);
        it.id = "recent:" + ref;
        it.section = "recent";
        items_.push_back(std::move(it));
    }
}

TexturePtr EnemyEditorScene::firstFrame(const EnemyDefinition& d, Rect& src) {
    ResourceManager& res = g_.app.resources();
    if (!d.assetRoot.empty()) res.pushMount(d.assetRoot);
    AnimationSetPtr a = d.animation.empty() ? nullptr : res.animation(d.animation);  // the sheet decoded behind (2.143)
    if (!d.assetRoot.empty()) res.popMount();
    if (!a || !a->texture) return nullptr;
    const AnimationClip* c = a->clip("idle");
    if (!c) {
        // Else the first row of the sheet.
        for (const auto& [name, clip] : a->clips)
            if (!c || clip.row < c->row) c = &clip;
    }
    src = c ? a->frameRect(*c, 0) : Rect{0, 0, static_cast<float>(a->frameWidth), static_cast<float>(a->frameHeight)};
    return a->texture;
}

std::string EnemyEditorScene::savedAt(const std::string& id) const {
    const EnemyDefinition* d = g_.content.enemy(id);
    if (!d || d->builtin || d->sourcePath.empty() || g_.content.isOnlineEnemy(id)) return {};
    return fileStamp(Paths::fromUtf8(d->sourcePath));
}

fs::path EnemyEditorScene::folderOf(const std::string& id) const {
    // Asked at every frame by the menus: never the disk here (showInFolder makes the folder when it is missing).
    const EnemyDefinition* d = g_.content.enemy(id);
    if (!d) return {};
    if (!d->sourcePath.empty()) return Paths::fromUtf8(d->sourcePath).parent_path();
    if (std::string(sectionOf(g_.content, id)) == "mine") return Paths::userEnemiesDir();
    return {};
}

void EnemyEditorScene::showInFolder(const fs::path& folder) {
    if (folder.empty() || opener_.pending()) return;  // the one asked before is still opening
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (opener_.open(UrlOpener::fileUrl(folder))) flash("Ouverture du dossier…");
}

void EnemyEditorScene::focusExplorer() {
    if (admin_) return;
    layout_.setShown("explorer", true);
    explorer_.focusFilter();
}

// ============================================================ the left column

void EnemyEditorScene::drawLeftColumn(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    if (r.w <= 0.0f) return;
    art.flat(r, 0.0f, {12, 16, 32, 245});
    art.flat({r.right() - 1, r.y, 1, r.h}, 0.0f, ui.theme().border);
    const Rect inner{r.x + ui.s(10), r.y + ui.s(8), r.w - ui.s(20), r.h - ui.s(10)};
    // The explorer above, the card of the entity selected under it, a handle between them (its height kept).
    const float total = inner.h / ui.scale(), minEx = 200.0f, minInfo = 150.0f, band = 12.0f;
    const bool card = layout_.shown("info", true) && total >= minEx + minInfo + band;
    if (!card) {
        drawExplorer(inner);
        return;
    }
    const float maxInfo = std::max(minInfo, total - minEx - band);
    float h = layout_.size("info", 230.0f, minInfo, maxInfo);
    const Rect infoR{inner.x, inner.bottom() - ui.s(h), inner.w, ui.s(h)};
    const Rect bandR{inner.x, infoR.y - ui.s(band), inner.w, ui.s(band)};
    drawExplorer({inner.x, inner.y, inner.w, bandR.y - inner.y});
    if (shell_.splitter(ui, "info", bandR, false, h, minInfo, maxInfo, -1.0f)) layout_.setSize("info", h);
    drawInfo(infoR);
}

void EnemyEditorScene::drawExplorer(const Rect& r) {
    UIContext& ui = g_.ui;
    rebuildItems();
    if (!revealId_.empty()) {
        const std::string sec = sectionOf(g_.content, revealId_);
        explorer_.reveal(sec + ":" + revealId_, items_);
        revealId_.clear();
    }
    shellLayout_.explorer = r;
    ui.pushId("files");
    // Two commands in sight (also in the context menus and in Fichier).
    const float bh = ui.s(32), gap = ui.s(6);
    {
        const float bw = (r.w - gap) * 0.5f;
        UIContext::ButtonStyle st;
        st.small = true;
        st.fontSize = std::min(ui.fitFont("Nouvelle entité", FontFace::Bold, 15, bw - ui.s(14), 0.6f),
                               ui.fitFont("Nouveau dossier", FontFace::Bold, 15, bw - ui.s(14), 0.6f));
        const Rect a{r.x, r.y, bw, bh}, b{r.x + bw + gap, r.y, bw, bh};
        if (ui.button("newentity", a, ui.elide("Nouvelle entité", FontFace::Bold, st.fontSize, bw - ui.s(14)), st)) newEnemy(false);
        if (ui.button("newfolder", b, ui.elide("Nouveau dossier", FontFace::Bold, st.fontSize, bw - ui.s(14)), st)) {
            shell::MenuItem cmd = explorer_.newFolderCommand("mine", "");
            if (cmd.action) cmd.action();
        }
    }
    ui.popId();
    const Rect tree{r.x, r.y + bh + gap, r.w, std::max(0.0f, r.h - bh - gap)};
    explorer::View::Callbacks cb;
    cb.open = [this](const explorer::Item& it, bool newTab) { openEntity(it.ref, newTab, false); };
    cb.menu = [this](const explorer::Row& row, const explorer::Item* it, std::vector<shell::MenuItem>& m) { explorerMenu(row, it, m); };
    cb.rename = [this](const explorer::Item& it, const std::string& name) { return renameEntity(it.ref, name); };
    cb.thumbnailPart = [this](const explorer::Item& it, Rect& src) -> TexturePtr {
        const EnemyDefinition* d = g_.content.enemy(it.ref);
        return d ? firstFrame(*d, src) : nullptr;
    };
    cb.notify = [this](const std::string& m) { flash(m, true); };
    const std::vector<explorer::Section> secs = sections();
    explorer_.draw(ui, shell_, tree, secs, items_, cb);
    // The card follows the selection (a folder selected: the entity shown).
    const explorer::Item* sel = explorer_.selectedItem(items_);
    infoId_ = sel ? sel->ref : std::string{};
}

void EnemyEditorScene::drawInfo(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    shellLayout_.info = r;
    art.panel(r, ui.s(8), Color{16, 24, 48, 240});
    art.rim(r, ui.s(8), ui.theme().border, std::max(1.0f, ui.s(1)));
    const std::string id = !infoId_.empty() && g_.content.enemy(infoId_) ? infoId_ : selectedId_;
    // The working definition when it is open (its changes shown), else the saved one.
    const EnemyDefinition* d = docDefinition(id);
    const float pad = ui.s(10);
    if (!d) {
        const std::string t = "Sélectionnez une entité dans l'explorateur.";
        const float room = r.w - 2.0f * pad;
        const float fs = ui.fitFont(t, FontFace::Body, 14, room, 0.6f);
        const std::string shown = ui.elide(t, FontFace::Body, fs, room);
        ui.label(shown, r.center(), fs, ui.theme().textDim, Align::Center, FontFace::Body, VAlign::Middle);
        shellLayout_.texts.push_back({shown, Rect::fromCenter(r.center(), {ui.text().measure(i18n::tr(shown), FontFace::Body, ui.s(fs)).x, ui.s(fs)}),
                                      ui.s(fs), FontFace::Body, false});
        return;
    }
    // Its picture: the first frame of its animation, as large as the card allows (at most 40 % of its width).
    const float side = std::min(r.h - 2.0f * pad, r.w * 0.4f);
    float x = r.x + pad;
    if (side >= ui.s(48)) {
        const Rect pic{r.x + pad, r.y + pad, side, side};
        shellLayout_.infoLines.push_back(pic);
        art.panel(pic, ui.s(6), Color{6, 10, 22, 255});
        Rect src{};
        if (TexturePtr tex = firstFrame(*d, src); tex && src.w > 0.0f && src.h > 0.0f) {
            const float k = std::min((pic.w - ui.s(8)) / src.w, (pic.h - ui.s(8)) / src.h);
            const float w = src.w * k, h = src.h * k;
            ui.r().drawTexture(*tex, &src, {pic.center().x - w * 0.5f, pic.center().y - h * 0.5f, w, h}, d->tint);
        } else {
            art.panel(pic.expanded(-ui.s(10)), ui.s(4), (d->isBoss ? ui.theme().danger : ui.theme().accent).withAlphaF(0.18f));
        }
        art.rim(pic, ui.s(6), ui.theme().border, std::max(1.0f, ui.s(1)));
        x = pic.right() + ui.s(10);
    }
    const float room = r.right() - pad - x;
    if (room < ui.s(60)) return;
    // Its facts, one line each, already in the player's language (drawn as they are).
    const std::string sep = i18n::language() == Language::French ? " : " : ": ";
    const std::string sec = sectionOf(g_.content, d->id);
    struct Line {
        std::string text;
        bool bold;
        Color color;
    };
    std::vector<Line> lines;
    lines.push_back({sec == "mine" ? d->name : i18n::tr(d->name), true, ui.theme().text});
    lines.push_back({i18n::tr("Identifiant") + sep + d->id, false, ui.theme().textDim});
    lines.push_back({i18n::tr(familyLabel(d->family)) + (d->isBoss ? " · " + i18n::tr("Boss") : std::string{}), false, ui.theme().textDim});
    lines.push_back({i18n::tr("Points de vie") + sep + hpText(d->hp), false, ui.theme().textDim});
    lines.push_back({i18n::tr("Attaques") + sep + std::to_string(d->attacks.size()), false, ui.theme().textDim});
    if (d->isBoss && !d->phases.empty()) lines.push_back({i18n::tr("Phases") + sep + std::to_string(d->phases.size()), false, ui.theme().textDim});
    lines.push_back({i18n::tr(sec == "native" ? "Native · lecture seule" : sec == "online" ? "Créée en ligne · lecture seule" : "Votre entité"), false,
                     sec == "mine" ? ui.theme().warm : ui.theme().accent});
    if (const int k = docOf(d->id); k >= 0)
        lines.push_back({i18n::tr(docDirty(k) ? "Ouverte · modifications non enregistrées" : "Ouverte dans un onglet"), false,
                         docDirty(k) ? ui.theme().warm : ui.theme().textDim});
    else {
        // When its file was written: read again when the card shows another entity, else every two seconds.
        if (stampId_ != d->id || time_ - stampTime_ > 2.0f) {
            stampId_ = d->id;
            stamp_ = savedAt(d->id);
            stampTime_ = time_;
        }
        if (!stamp_.empty()) lines.push_back({i18n::tr("Modifiée le") + " " + stamp_, false, ui.theme().textDim});
    }
    float y = r.y + pad;
    i18n::Verbatim shown;
    for (const Line& l : lines) {
        const float size = l.bold ? 16.0f : 13.0f;
        const float lh = ui.s(l.bold ? 24.0f : 20.0f);
        if (y + lh > r.bottom() - pad + 0.5f) break;  // no room for it: the lines after it are not shown
        const FontFace face = l.bold ? FontFace::Bold : FontFace::Body;
        const std::string t = ui.elide(l.text, face, size, room);
        ui.label(t, {x, y + lh * 0.5f}, size, l.color, Align::Left, face, VAlign::Middle);
        const float tw = ui.text().measure(t, face, ui.s(size)).x;
        shellLayout_.texts.push_back({t, {x, y, room, lh}, ui.s(size), face, true});
        shellLayout_.infoLines.push_back({x, y, tw, lh});
        y += lh;
    }
}

// ============================================================ the context menu and its commands

void EnemyEditorScene::explorerMenu(const explorer::Row& row, const explorer::Item* item, std::vector<shell::MenuItem>& m) {
    using Kind = explorer::Row::Kind;
    if (!item) {
        if (row.section == "mine" && (row.kind == Kind::Section || row.kind == Kind::Folder)) {
            const std::string folder = row.kind == Kind::Folder ? row.folder : std::string{};
            std::vector<shell::MenuItem> front;
            front.push_back(shell::command("newhere", "Nouvelle entité ici", "", [this, folder] { newEnemy(false, folder); }));
            front.push_back(shell::separator());
            m.insert(m.begin(), front.begin(), front.end());
        }
        if (row.section == "recent" && row.kind == Kind::Section) {
            const bool any = !explorer_.store().recent().empty();
            m.push_back(shell::command("clearrecent", "Vider la liste", "", [this] {
                const std::vector<std::string> refs = explorer_.store().recent();
                for (const std::string& ref : refs) explorer_.store().forgetRecent(ref);
                explorer_.save();
            }, any));
        }
        return;
    }
    const EnemyDefinition* d = g_.content.enemy(item->ref);
    if (!d) return;
    const std::string id = d->id;
    const bool user = std::string(sectionOf(g_.content, id)) == "mine";
    const bool open = docOf(id) >= 0;
    m.push_back(shell::command("open", "Ouvrir", "Entrée", [this, id] { openEntity(id, false, false); }));
    m.push_back(shell::command("opentab", "Ouvrir dans un nouvel onglet", "", [this, id] { openEntity(id, true, false); },
                               open || docs_.size() < kMaxDocs));
    m.push_back(shell::separator());
    if (user) {
        m.push_back(explorer_.renameCommand("i:" + item->id));
        m.push_back(shell::command("duplicate", "Dupliquer", "", [this, id] { duplicateEntity(id); }));
        m.push_back(shell::command("export", "Exporter…", "", [this, id] { exportEntity(id); }, !exporting_.valid()));
        if (item->section == "mine") m.push_back(explorer_.moveToCommand(shell_, *item));
    } else {
        m.push_back(shell::command("duplicate", "Dupliquer pour modifier", "", [this, id] { duplicateEntity(id); }));
    }
    if (item->section == "recent")
        m.push_back(shell::command("forget", "Retirer des récents", "", [this, id] {
            explorer_.store().forgetRecent(id);
            explorer_.save();
        }));
    const fs::path folder = folderOf(id);
    if (!folder.empty()) {
        m.push_back(shell::separator());
        m.push_back(shell::command("show", "Afficher dans le dossier", "", [this, folder] { showInFolder(folder); }, !opener_.pending()));
    }
    if (user) {
        m.push_back(shell::separator());
        shell::MenuItem del = shell::command("delete", "Supprimer…", "Suppr", [this, id] { askDelete(id); });
        del.danger = true;
        m.push_back(del);
    }
    if (item->section == "mine") {
        const std::string f = explorer_.store().folderOf("mine", item->id);
        m.push_back(shell::separator());
        m.push_back(shell::command("newhere", "Nouvelle entité ici", "", [this, f] { newEnemy(false, f); }));
        m.push_back(explorer_.newFolderCommand("mine", f));
    }
}

bool EnemyEditorScene::renameEntity(const std::string& id, const std::string& name) {
    std::string n = name;
    while (!n.empty() && std::isspace(static_cast<unsigned char>(n.front()))) n.erase(n.begin());
    while (!n.empty() && std::isspace(static_cast<unsigned char>(n.back()))) n.pop_back();
    const EnemyDefinition* saved = g_.content.enemy(id);
    if (n.empty() || !saved || !enemyEditAccess(g_.content, id, false).save) return false;
    if (n == saved->name) return true;
    // Its file written at once with the new name (only its name: its identifier and its other changes stay); an open
    // tab takes the name without its own changes being saved.
    EnemyDefinition d = *saved;
    d.name = n;
    if (!g_.content.saveUserEnemy(d)) {
        flash("Échec de l'enregistrement", true);
        return false;
    }
    g_.ratings.contentChanged();
    if (const int k = docOf(id); k >= 0) {
        const bool active = k == activeDoc_;
        EnemyDefinition& w = active ? work_ : docs_[static_cast<size_t>(k)].work;
        EditorHistory& h = active ? history_ : docs_[static_cast<size_t>(k)].history;
        const bool dirty = active ? dirty_ : docs_[static_cast<size_t>(k)].dirty;
        w.name = n;
        if (dirty) h.commit(w.toJson(), "Renommer");
        else h.reset(w.toJson());
        if (active) {
            lastSaved_ = FileUtil::nowString();
            arenaDirty_ = true;
        } else {
            docs_[static_cast<size_t>(k)].lastSaved = FileUtil::nowString();
        }
    }
    flash("Renommée : " + n);
    return true;
}

void EnemyEditorScene::askDelete(const std::string& id) {
    const EnemyDefinition* d = g_.content.enemy(id);
    if (!d || d->builtin || !enemyEditAccess(g_.content, id, false).remove) {
        flash("Les ennemis officiels ne peuvent pas être supprimés", true);
        return;
    }
    const int k = docOf(id);
    std::string text = quotedName(d->name.empty() ? id : d->name) + " (" + id + ")\n" +
                       i18n::tr("Son fichier est supprimé. Les niveaux qui la placent ne la font plus apparaître.");
    if (k >= 0 && docDirty(k)) text += "\n" + i18n::tr("Ses modifications non enregistrées sont perdues.");
    std::vector<shell::ConfirmButton> b;
    b.push_back({"Supprimer", [this, id] { deleteEntityNow(id); }, false, true, false});
    b.push_back({"Annuler", {}, true, false, true});
    shell_.confirm.open(i18n::tr("Supprimer l'entité ?"), text, std::move(b), true);
}

void EnemyEditorScene::deleteEntityNow(const std::string& id) {
    const EnemyDefinition* d = g_.content.enemy(id);
    if (!d || d->builtin || !enemyEditAccess(g_.content, id, false).remove) return;
    if (!ContentDatabase::isUserEnemyFile(d->sourcePath)) {  // 2.165: an installed package's entity goes with its package
        flash("Cette entité vient d'un paquet installé : elle part avec lui (COSMIC ONLINE › ATELIER)", true);
        return;
    }
    if (const int k = docOf(id); k >= 0) closeDocNow(k);  // asked already: its changes go with it
    g_.content.deleteUserEnemy(id);
    g_.ratings.contentChanged();
    explorer_.store().forget("mine", "mine:" + id);
    explorer_.store().forgetRecent(id);
    explorer_.save();
    flash("Supprimé : " + id);
    if (g_.content.enemy(id)) openEntity(id, false);  // another definition of that identifier (a native) is back
}

void EnemyEditorScene::exportEntity(const std::string& id) {
    if (exporting_.valid()) return;
    const EnemyDefinition* d = g_.content.enemy(id);
    if (!d || !enemyEditAccess(g_.content, id, false).save) return;
    // Its saved version: where its animation and its sheet are is read here (the mounts are the main thread's), the
    // files themselves read and written behind.
    ResourceManager& res = g_.app.resources();
    if (!d->assetRoot.empty()) res.pushMount(d->assetRoot);
    const std::optional<fs::path> animFile = res.resolve(d->animation);
    const AnimationSetPtr set = res.animation(d->animation);
    if (!d->assetRoot.empty()) res.popMount();
    const std::string definition = d->toJson().dump(2) + "\n";
    const fs::path sheet = set && !set->textureFile.empty() ? Paths::fromUtf8(set->textureFile) : fs::path{};
    const std::string animation = d->animation;
    const fs::path dir = Paths::exportsDir();
    exporting_ = COSMIC_ASYNC([definition, animFile, sheet, animation, id, dir]() -> EnemyExport {
        EnemyExport out;
        EnemyFiles f;
        f.enemy = definition;
        auto anim = animFile ? FileUtil::readText(*animFile) : std::nullopt;
        if (!anim) {
            out.error = "animation introuvable : " + animation;
            return out;
        }
        f.animation = *anim;
        auto png = sheet.empty() ? std::nullopt : FileUtil::readBinary(sheet);
        if (!png) {
            out.error = "planche introuvable : " + animation;
            return out;
        }
        f.sprite.assign(png->begin(), png->end());
        return exportEnemyFiles(packageForm(f), dir, id);
    });
    flash("Export en cours…");
}

void EnemyEditorScene::updateExport() {
    auto done = takeIfReady(exporting_, "export d'une entité");
    if (!done) {
        if (!exporting_.valid()) exporting_ = {};
        return;
    }
    exporting_ = {};
    if (done->package.empty()) {
        flash("Export impossible : " + done->error, true);
        return;
    }
    std::string text = i18n::tr("Le paquet de l'entité (à importer dans un autre jeu) :") + "\n" + Paths::toUtf8(done->package);
    if (!done->folder.empty()) text += "\n" + i18n::tr("Ses trois fichiers :") + "\n" + Paths::toUtf8(done->folder);
    if (!done->folderError.empty()) text += "\n" + i18n::tr("Le dossier de ses fichiers n'a pas pu être écrit :") + " " + done->folderError;
    const fs::path where = done->package.parent_path();
    std::vector<shell::ConfirmButton> b;
    b.push_back({"Afficher dans le dossier", [this, where] { showInFolder(where); }, false, false, false});
    b.push_back({"Fermer", {}, true, false, true});
    shell_.confirm.open(i18n::tr("Entité exportée"), text, std::move(b), true);
    g_.uiSound("ui_confirm");
}

}  // namespace cosmic
