// Enemy editor: the entity shown (its preview, its test arena, saving) and the window's layout: the menu bar, the
// tabs of the entities open, the explorer and the card on the left, the preview and the arena in the middle, the
// properties on the right, the status bar (docs/EDITORS.md « Éditeur d'ennemis »).

#include "editors/enemy_editor/EnemyEditorScene.h"

#include <algorithm>
#include <cmath>
#include <format>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/enemies/Enemy.h"
#include "game/powers/Power.h"
#include "ui/screens/Navigation.h"

namespace cosmic {

std::unique_ptr<Scene> makeEnemyEditor(GameServices& g, const std::string& enemyId, int tab) {
    return std::make_unique<EnemyEditorScene>(g, enemyId, tab);
}

std::unique_ptr<Scene> makeEnemyEditorAdmin(GameServices& g, const std::string& enemyId, int baseRevision) {
    return std::make_unique<EnemyEditorScene>(g, enemyId, 0, true, baseRevision);
}

void EnemyEditorScene::onEnter() {
    g_.app.audio().stopMusic(500);
    layout_.load();
    // Automated checks (--enemy-parts, tests): Boss › Parties open (2.76.2).
    if (g_.onlineOpen == "parts") {
        tab_ = 6;
        bossParts_ = true;
        g_.onlineOpen.clear();
    }
    if (admin_) {
        // One native, from the definition online (the revision this game downloaded).
        if (g_.content.isOnlineEnemy(startId_)) select(startId_);
        return;
    }
    explorer_.load();
    // The entity asked for, else the one opened last, else the first one.
    std::string first = startId_;
    if (first.empty() || !g_.content.enemy(first)) {
        first.clear();
        for (const std::string& ref : explorer_.store().recent())
            if (g_.content.enemy(ref)) {
                first = ref;
                break;
            }
    }
    if (first.empty()) {
        auto list = g_.content.enemies();
        if (!list.empty()) first = list.front()->id;
    }
    if (!first.empty()) openEntity(first, false);
    // Automated screenshots (--enemy-attack <id>): that attack selected in its tab.
    if (g_.onlineOpen.rfind("attack:", 0) == 0) {
        std::string id = g_.onlineOpen.substr(7);
        for (size_t i = 0; i < work_.attacks.size(); ++i)
            if (work_.attacks[i].id == id) selectedAttack_ = static_cast<int>(i);
        scrollTo_ = 1150.0f;
        g_.onlineOpen.clear();
    }
}

void EnemyEditorScene::onExit() {
    closePublish();
    discardAnimationEdits();  // the tabs behind hold none in the cache (stashDoc)
    g_.app.input().stopTextInput(g_.app.window());
    g_.app.input().clearPowerSlotKeys();
}

bool EnemyEditorScene::editingNative() const { return g_.content.isNativeEnemy(selectedId_); }

EnemyEditAccess EnemyEditorScene::access() const {
    EnemyEditAccess a = enemyEditAccess(g_.content, selectedId_, admin_);
    if (admin_ && adminMissing_) a = EnemyEditAccess{};  // the revision online is not in this game
    return a;
}

void EnemyEditorScene::duplicateToEdit() {
    if (selectedId_.empty() || admin_) return;
    duplicateEntity(selectedId_);
}

void EnemyEditorScene::quit() {
    if (admin_) {
        if ((dirty_ || partsDirty_) && !confirmQuit_) {  // changes not published (or parts not written): asked once more
            confirmQuit_ = true;
            return;
        }
        g_.app.popScene();  // back to ADMINISTRATION › Ennemis
        return;
    }
    leave([this] { g_.app.switchScene(makeContentManager(g_, {}, 4)); });
}

void EnemyEditorScene::discardAnimationEdits() {
    if (!animDirty_) return;
    if (!animMount_.empty()) g_.app.resources().pushMount(animMount_);
    g_.app.resources().invalidateAnimation(animPath_);
    if (!animMount_.empty()) g_.app.resources().popMount();
    animDirty_ = false;
    arenaDirty_ = true;
}

AnimationSetPtr EnemyEditorScene::cachedAnimation() {
    if (!animMount_.empty()) g_.app.resources().pushMount(animMount_);
    AnimationSetPtr a = g_.app.resources().animation(animPath_);
    if (!animMount_.empty()) g_.app.resources().popMount();
    return a;
}

void EnemyEditorScene::flash(const std::string& m, bool error) {
    message_ = m;
    messageError_ = error;
    messageTimer_ = 4.0f;
    if (error) g_.uiSound("ui_error");
}

void EnemyEditorScene::select(const std::string& id) {
    const EnemyDefinition* d = g_.content.enemy(id);
    if (!d) return;
    if (admin_ && adminBase_ > 0) {
        // The definition online: its revision, downloaded by this game.
        const EnemyDefinition* rev = g_.content.enemyRevision(id, adminBase_);
        adminMissing_ = rev == nullptr;
        if (rev) d = rev;
    }
    discardAnimationEdits();
    work_ = *d;
    selectedId_ = id;
    dirty_ = false;
    selectedAttack_ = 0;
    selectedPhase_ = 0;
    controlPlayer_ = false;
    // Its parts read again (Boss › Parties), from its first sheet, its first pose (2.76.2).
    partsFor_.clear();
    partsSheet_ = partsPose_ = 0;
    partsStage_.reset();
    partsChosen_.clear();
    history_.reset(work_.toJson());
    lastSaved_ = admin_ ? std::string{} : savedAt(id);
    loadAnimation();
    arenaDirty_ = true;
}

void EnemyEditorScene::loadAnimation() {
    animPath_ = work_.animation;
    animMount_ = work_.assetRoot;
    anim_ = cachedAnimation();
    previewAnim_.setSet(anim_);
    auto clips = clipNames();
    previewClip_ = 0;
    for (size_t i = 0; i < clips.size(); ++i)
        if (clips[i] == "idle") previewClip_ = static_cast<int>(i);
    if (!clips.empty()) previewAnim_.play(clips[previewClip_], true);
}

std::vector<std::string> EnemyEditorScene::clipNames() const {
    std::vector<std::string> v;
    if (!anim_) return v;
    // Keep the sheet row order (idle first...).
    std::vector<const AnimationClip*> clips;
    for (const auto& [k, c] : anim_->clips) clips.push_back(&c);
    std::sort(clips.begin(), clips.end(), [](const auto* a, const auto* b) { return a->row < b->row; });
    for (const auto* c : clips) v.push_back(c->name);
    return v;
}

void EnemyEditorScene::changed() {
    if (!access().fields) {  // read-only: nothing is kept, not even in the history
        if (const EnemyDefinition* d = g_.content.enemy(selectedId_); d && !admin_) work_ = *d;
        return;
    }
    confirmQuit_ = false;
    if (history_.commit(work_.toJson(), "Modification")) {
        dirty_ = true;
        arenaDirty_ = true;
    }
}

void EnemyEditorScene::newEnemy(bool duplicate, const std::string& folder) {
    if (admin_) return;
    if (duplicate) {
        if (hasDoc()) duplicateEntity(selectedId_);
        return;
    }
    // The model: a glowmite, named « Nouvel ennemi », under a free identifier.
    EnemyDefinition d = work_;
    if (const EnemyDefinition* t = g_.content.enemy("glowmite")) d = *t;
    d.name = "Nouvel ennemi";
    d.description = "";
    d.id = g_.content.freeEnemyId("ennemi");
    d.builtin = false;
    d.isBoss = false;
    d.assetRoot.clear();
    if (!g_.content.saveUserEnemy(d)) {
        flash("Échec de l'enregistrement", true);
        return;
    }
    g_.ratings.contentChanged();
    if (!folder.empty() && explorer_.store().setFolder("mine", "mine:" + d.id, folder)) explorer_.save();
    openEntity(d.id, false);
    flash("Ennemi créé : " + d.id);
}

void EnemyEditorScene::duplicateEntity(const std::string& id) {
    if (admin_) return;
    const EnemyDefinition* src = docDefinition(id);
    if (!src) return;
    const bool readOnly = enemyEditAccess(g_.content, id, false).readOnly();
    EnemyDefinition d = duplicateForEditing(g_.content, *src);
    d.assetRoot = src->assetRoot;  // a copy of an imported entity keeps its package's assets
    if (!g_.content.saveUserEnemy(d)) {
        flash("Échec de l'enregistrement", true);
        return;
    }
    g_.ratings.contentChanged();
    // Filed with the original when it is one of the player's (in a folder of « Mes entités »).
    if (const std::string f = explorer_.store().folderOf("mine", "mine:" + id); !f.empty() && explorer_.store().setFolder("mine", "mine:" + d.id, f))
        explorer_.save();
    openEntity(d.id, false);
    if (readOnly) flash("Votre copie modifiable : « " + d.name + " » (" + d.id + ")");
    else flash("Ennemi créé : " + d.id);
    g_.uiSound("ui_confirm");
}

void EnemyEditorScene::saveEnemy() {
    if (!hasDoc()) return;
    if (!access().save) {
        // A native entity is never saved (the administration publishes them online).
        if (!admin_)
            flash(g_.content.isCreatedEnemy(selectedId_) ? std::string("Entité créée en ligne, en lecture seule : « Dupliquer pour modifier » crée votre copie")
                                                         : std::string("Entité native en lecture seule : « Dupliquer pour modifier » crée votre copie"),
                  true);
        return;
    }
    if (work_.id.empty()) {
        flash("Identifiant vide", true);
        return;
    }
    work_.id = FileUtil::slugify(work_.id);
    // An identifier typed that is a native's: the entity is saved under a free one.
    bool copied = false;
    if (g_.content.isNativeEnemy(work_.id)) {
        if (const EnemyDefinition* native = g_.content.enemy(work_.id); native && work_.name == native->name)
            work_.name += " (perso)";
        work_.id = g_.content.freeEnemyId(work_.id + "_perso");
        copied = true;
    }
    // Another tab holding the entity of that identifier (the identifier typed here): this one would replace its file.
    if (const int other = docOf(work_.id); other >= 0 && other != activeDoc_) {
        flash("Une autre entité ouverte porte cet identifiant : fermez son onglet ou changez d'identifiant", true);
        return;
    }
    work_.builtin = false;
    if (animDirty_ && !saveAnimation()) {
        flash("Échec de l'enregistrement de l'animation", true);
        return;
    }
    if (g_.content.saveUserEnemy(work_)) {
        g_.ratings.contentChanged();
        if (work_.id != selectedId_) {
            // Saved under another identifier: the explorer files it with the one it was.
            if (const std::string f = explorer_.store().folderOf("mine", "mine:" + selectedId_); !f.empty())
                explorer_.store().setFolder("mine", "mine:" + work_.id, f);
            explorer_.store().touchRecent(work_.id);
            explorer_.save();
        }
        selectedId_ = work_.id;
        dirty_ = false;
        history_.reset(work_.toJson());
        lastSaved_ = FileUtil::nowString();
        if (copied)
            flash("Identifiant d'une entité native : votre entité est enregistrée sous « " + work_.id + " »");
        else
            flash("Enregistré dans " + Paths::toUtf8(Paths::userEnemiesDir() / (work_.id + ".json")));
        g_.uiSound("ui_confirm");
    } else {
        flash("Échec de l'enregistrement", true);
    }
}

bool EnemyEditorScene::saveAnimation() {
    if (!anim_) return true;
    std::string rel = work_.animation;
    std::error_code ec;
    if (rel.empty() || fs::is_regular_file(Paths::assetsDir() / Paths::fromUtf8(rel), ec))
        rel = "animations/user/" + FileUtil::slugify(work_.id) + ".json";
    fs::path p = Paths::userDir() / "assets" / Paths::fromUtf8(rel);
    if (!devWriteSheet()) return false;  // « <dev> »: a sheet replaced or retouched, written first (EnemyEditorDev.cpp)
    if (!FileUtil::saveJson(p, anim_->toJson())) return false;
    // Restore the original (possibly native) animation in the cache, then use the copy.
    discardAnimationEdits();
    work_.animation = rel;
    g_.app.resources().invalidateAnimation(rel);
    loadAnimation();
    arenaDirty_ = true;
    return true;
}

void EnemyEditorScene::resetArena() {
    LevelData l = LevelData::makeEmpty("enemy_arena", "Arène de test", "sylvanox");
    l.objects.clear();
    l.bounds = {0, 0, 960, 400};
    l.timerMode = TimerMode::Unlimited;
    auto add = [&](const char* type, Rect r, Json props) {
        LevelObject o;
        o.id = l.nextObjectId();
        o.type = type;
        o.layer = std::string(type) == "solid" || std::string(type) == "oneway" ? "terrain" : "gameplay";
        o.rect = r;
        o.props = std::move(props);
        l.objects.push_back(o);
    };
    add("solid", {0, 320, 960, 80}, {{"material", "ruin_stone"}});
    add("solid", {0, 0, 32, 320}, {{"material", "ancient_metal"}});
    add("solid", {928, 0, 32, 320}, {{"material", "ancient_metal"}});
    add("oneway", {240, 256, 96, 16}, {{"style", "tech_ledge"}});
    add("oneway", {620, 256, 96, 16}, {{"style", "tech_ledge"}});
    add("player_start", {155, 298, 10, 22}, Json::object());
    add("light", {472, 200, 16, 16}, {{"color", "#39f0d8"}, {"radius", 260}});
    l.ambientLight = {215, 220, 235, 255};
    WorldServices ws{g_.app.resources(), g_.app.audio(), g_.content, &g_.app.input(), g_.settings.graphics.screenShake, 1.0f};
    arena_ = std::make_unique<GameWorld>(ws, WorldMode::Arena);
    arena_->setKeysPerSlot(true);
    arena_->load(l);
    // Every power. The first six on the keys they had here before 2.24 (dash, wave, shield,
    // impulse, teleport, time slow: their suggested keys), then the other powers used with a key
    // of their own (slots 7 and 8 have a key; beyond: none), then the powers used with a move
    // or passive. Each power on its suggested key (2.31), set while the arena is played.
    std::vector<const PowerDefinition*> order;
    for (const char* id : {"dash", "wave", "shield", "impulse", "teleport", "time_slow"})
        if (const PowerDefinition* d = g_.content.power(id)) order.push_back(d);
    for (bool slotKey : {true, false})
        for (const auto* p : g_.content.powers())
            if ((powerTriggerInfo(*p).kind == PowerTrigger::SlotKey) == slotKey && std::find(order.begin(), order.end(), p) == order.end())
                order.push_back(p);
    for (const auto* p : order) arena_->player().grantPower(*p);
    {
        std::vector<std::string> ids;
        for (const auto* p : order) ids.push_back(p->id);
        arenaKeys_ = resolvePowerKeys(ids, g_.content, Json::object(), nullptr, g_.settings.input);
    }
    float y = work_.flying ? 250.0f : 320.0f;
    arena_->spawnEnemy(work_, {640, y}, true, "test", 120);
    arenaRenderer_.build(g_.app.renderer(), g_.app.resources(), *arena_);
    arena_->camera().setZoom(0.9f);
    arenaDirty_ = false;
}

void EnemyEditorScene::fixedUpdate(float dt) {
    // The arena runs while it is shown (Affichage › Arène de test) and an entity is open.
    if (!arena_ || !hasDoc() || !layout_.shown("arena", true)) return;
    applyPowerSlotKeys(g_.app.input(), arena_->player(), arenaKeys_);
    PlayerInput in = g_.app.input().consumePlayerInput();
    if (!controlPlayer_) in = PlayerInput{};
    if (godMode_) {
        arena_->player().setInvulnerable(0.1f);
        arena_->player().health = arena_->player().maxHealth();
    }
    arena_->fixedUpdate(in, dt);
    // Respawn the enemy a moment after it dies so tuning can continue.
    bool alive = false;
    for (const auto& e : arena_->enemies()) alive |= e->alive();
    if (!alive) {
        respawnTimer_ += dt;
        if (respawnTimer_ > 1.5f) {
            respawnTimer_ = 0.0f;
            arena_->spawnEnemy(work_, {640, work_.flying ? 250.0f : 320.0f}, true, "test", 120);
        }
    }
}

void EnemyEditorScene::undo() {
    if (!access().fields || !history_.canUndo()) return;
    work_ = EnemyDefinition::fromJson(history_.undo());
    dirty_ = arenaDirty_ = true;
}

void EnemyEditorScene::redo() {
    if (!access().fields || !history_.canRedo()) return;
    work_ = EnemyDefinition::fromJson(history_.redo());
    dirty_ = arenaDirty_ = true;
}

void EnemyEditorScene::saveMain() {
    const EnemyEditAccess acc = access();
    if (acc.parts && partsDirty_ && tab_ == 6 && bossParts_) saveParts();  // Boss › Parties (2.76.2)
    else if (acc.publish) openPublish();
    else saveEnemy();
}

void EnemyEditorScene::update(float dt) {
    time_ += dt;
    if (messageTimer_ > 0) messageTimer_ -= dt;
    // « Afficher dans le dossier »: the system's answer (off the main thread), said when it failed.
    if (const auto opened = opener_.poll(); opened && !*opened) flash("Impossible d'ouvrir le dossier : " + opener_.error(), true);
    updateExport();
    const bool arenaShown = layout_.shown("arena", true);
    if (!arenaShown) controlPlayer_ = false;
    if (hasDoc() && arenaShown) {
        if (arenaDirty_) resetArena();
        if (arena_) arena_->update(dt);
    }
    if (previewPlaying_) previewAnim_.update(dt * previewSpeed_);
    InputManager& in = g_.app.input();
    if (controlPlayer_ && (in.keyPressed(SDL_SCANCODE_ESCAPE) || in.rawPadButton(SDL_GAMEPAD_BUTTON_BACK))) {
        controlPlayer_ = false;
        releasedByBack_ = true;  // the same press must not also leave the editor (render reads « back » after this)
    }
    updatePublish();
    // The shortcuts the menus show (none while a menu, the palette or a question is open, nor while Nova is played).
    if (!g_.ui.editingText() && in.ctrl() && !publish_ && !controlPlayer_ && !shell_.overlayOpen()) {
        const EnemyEditAccess acc = access();
        if (in.shortcutPressed(SDLK_S)) {
            if (in.shift() && multiDoc()) saveAll();
            else if (hasDoc()) saveMain();
        }
        // Undo / redo: only where something can change (a read-only native has no history).
        if (acc.fields && in.shortcutPressed(SDLK_Z)) undo();
        if (acc.fields && in.shortcutPressed(SDLK_Y)) redo();
        if (multiDoc()) {
            if (in.shortcutPressed(SDLK_N)) newEnemy(false);
            if (in.shortcutPressed(SDLK_O)) focusExplorer();
            if (in.shortcutPressed(SDLK_D) && hasDoc()) duplicateEntity(selectedId_);
        }
    }
}

std::vector<Rect> EnemyEditorScene::arenaBarLayout(UIContext& ui, float x, float y, float w, float& height) {
    // Natural widths: the longest label each control shows, measured as the widgets draw them.
    auto button = [&](const std::string& t) { return ui.text().measure(t, FontFace::Bold, ui.s(20)).x + ui.s(44); };
    const float control = std::max(button("Jouer dans l'arène"), button("Contrôle : joueur (Échap)"));
    const float reset = std::max(ui.s(150), button("Réinitialiser"));
    const float god = ui.text().measure("Joueur invulnérable", FontFace::Body, ui.s(22)).x + ui.s(140);
    const float attack = ui.s(200);
    const float gap = ui.s(10), h = ui.s(48);
    std::vector<float> nat = {control, reset, god, attack};
    std::vector<Rect> out(4);
    auto row = [&](size_t a, size_t b, float ry) {
        float total = 0.0f;
        for (size_t i = a; i < b; ++i) total += nat[i];
        const float room = w - gap * static_cast<float>(b - a - 1);
        float cx = x;
        for (size_t i = a; i < b; ++i) {
            // Wider than needed: the room left goes to the last one (« Tester : … » holds the attack's name).
            float cw = total > room ? nat[i] * room / total : (i + 1 == b ? nat[i] + (room - total) : nat[i]);
            out[i] = {cx, ry, std::max(0.0f, cw), h};
            cx += cw + gap;
        }
    };
    const float one = control + reset + god + attack + 3.0f * gap;
    if (one <= w) {
        row(0, 4, y);
        height = h;
    } else {
        row(0, 2, y);
        row(2, 4, y + h + ui.s(8));
        height = 2.0f * h + ui.s(8);
    }
    return out;
}

void EnemyEditorScene::render(float alpha) {
    UIContext& ui = g_.ui;
    ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
    HudArt art(ui.r(), ui.app().resources());
    const float W = ui.screenW(), H = ui.screenH();
    art.flat({0, 0, W, H}, 0.0f, {8, 10, 20, 255});
    shellLayout_ = ShellLayout{};
    const bool modal = publish_ != nullptr;  // the publication dialog takes the input
    // The shell (docs/EDITORS.md): the menus built from the editor's state; F10 / Alt, the context-menu keys and the
    // palette read first, so that what they open takes this frame's input. While Nova is played in the arena, the
    // keyboard and the gamepad are hers alone (a click outside the arena gives them back).
    const std::vector<shell::Menu> menus = buildMenus();
    if (!modal && !controlPlayer_) shell_.beginFrame(ui, menus);
    const bool overlay = shell_.overlayOpen();
    ui.inputEnabled = !modal && !controlPlayer_ && !overlay;
    const bool back = ui.backPressed() && !releasedByBack_;
    releasedByBack_ = false;

    // The panels: the columns' widths are the player's (handles between them, kept in editor/layout.json).
    const float top = ui.s(50), status = ui.s(30);
    const float tabsH = multiDoc() ? ui.s(34) : 0.0f;
    const float units = W / ui.scale(), minCenter = 440.0f;
    const bool leftShown = admin_ || layout_.shown("explorer", true);
    const bool propsShown = layout_.shown("props", true);
    const float minRight = 420.0f, minLeft = 260.0f;
    const float rightU = propsShown ? layout_.size("right", 520.0f, minRight, std::max(minRight, units - minCenter - (leftShown ? minLeft : 0.0f))) : 0.0f;
    const float leftU = leftShown ? layout_.size("left", 340.0f, minLeft, std::max(minLeft, units - minCenter - rightU)) : 0.0f;
    const float left = ui.s(leftU), right = ui.s(rightU);
    const Rect bar{0, 0, W, top};
    const Rect tabsR{left, top, W - left, tabsH};
    const Rect leftR{0, top, left, H - top - status};
    const Rect center{left, top + tabsH, W - left - right, H - top - tabsH - status};
    const Rect propsR{W - right, top + tabsH, right, H - top - tabsH - status};
    const Rect statusR{0, H - status, W, status};
    shellLayout_.bar = bar;
    shellLayout_.tabs = tabsR;
    shellLayout_.left = leftR;
    shellLayout_.center = center;
    shellLayout_.props = propsR;
    shellLayout_.status = statusR;

    // Ctrl+Tab, Ctrl+Maj+Tab, Ctrl+W.
    if (multiDoc() && !modal && !overlay && !controlPlayer_) {
        const shell::DocTabs::Result k = shell::DocTabs::keys(ui, docCount(), activeDoc_);
        if (k.close >= 0) closeDoc(k.close);
        else if (k.activate >= 0) switchDoc(k.activate);
    }
    drawTopBar(bar, menus, back);
    if (multiDoc()) drawDocTabs(tabsR);
    if (leftShown) {
        if (admin_) drawAdminPanel(leftR);
        else drawLeftColumn(leftR);
    }

    if (hasDoc()) {
        // A native of the campaign, for the player: the level editor's read-only banner, with its
        // « Dupliquer pour modifier », above the preview.
        float y = center.y + ui.s(12);
        const bool createdOnline = !admin_ && g_.content.isCreatedEnemy(selectedId_);
        if (!admin_ && (editingNative() || createdOnline)) {
            Rect bn{0, y, std::min(center.w - ui.s(32), ui.s(900)), ui.s(58)};
            bn.x = center.x + center.w * 0.5f - bn.w * 0.5f;
            shellLayout_.banner = bn;
            art.panel(bn, ui.s(10), Color{40, 26, 10, 235});
            art.rim(bn, ui.s(10), ui.theme().warm, ui.s(1.5f));
            const std::string dup = "Dupliquer pour modifier";
            const float bw = std::min(bn.w * 0.4f, ui.text().measure(dup, FontFace::Bold, ui.s(18)).x + ui.s(48));
            const float room = bn.w - bw - ui.s(50);
            const std::string head = createdOnline ? std::string("Entité créée en ligne — lecture seule") : std::string("Entité native de la campagne — lecture seule");
            const std::string sub = "Vous pouvez l'explorer et la tester dans l'arène ; pour la modifier, faites-en votre copie.";
            const float hs = ui.fitFont(head, FontFace::Bold, 19, room), ss = ui.fitFont(sub, FontFace::Body, 15, room);
            ui.label(ui.elide(head, FontFace::Bold, hs, room), {bn.x + ui.s(18), bn.y + ui.s(19)}, hs, ui.theme().warm, Align::Left, FontFace::Bold,
                     VAlign::Middle);
            ui.label(ui.elide(sub, FontFace::Body, ss, room), {bn.x + ui.s(18), bn.y + ui.s(41)}, ss, ui.theme().textDim, Align::Left, FontFace::Body,
                     VAlign::Middle);
            UIContext::ButtonStyle dp;
            dp.primary = true;
            dp.small = true;
            if (ui.button("dupedit", {bn.right() - bw - ui.s(14), bn.y + ui.s(9), bw, bn.h - ui.s(18)}, dup, dp)) duplicateToEdit();
            y = bn.bottom() + ui.s(10);
        }
        const float x = center.x + ui.s(16), w = center.w - ui.s(32);
        const float bottom = center.bottom() - ui.s(12);
        if (layout_.shown("arena", true)) {
            // The preview above, a handle, the arena's bar and the arena below (its height kept).
            float barH = 0.0f;
            arenaBarLayout(ui, x, 0.0f, w, barH);
            const float availU = (bottom - y) / ui.scale();
            const float barU = barH / ui.scale() + 22.0f;  // the handle and the gaps around the bar
            const float minPreview = 190.0f, minArena = 150.0f;
            const float maxPreview = std::max(minPreview, availU - barU - minArena);
            float previewU = layout_.size("preview", 330.0f, minPreview, maxPreview);
            const Rect preview{x, y, w, ui.s(previewU)};
            drawPreview(preview);
            const Rect band{x, preview.bottom(), w, ui.s(14)};
            if (!modal && shell_.splitter(ui, "preview", band, false, previewU, minPreview, maxPreview)) layout_.setSize("preview", previewU);
            const Rect arenaBar{x, band.bottom(), w, barH};
            arenaRect_ = {x, arenaBar.bottom() + ui.s(8), w, std::max(ui.s(40), bottom - arenaBar.bottom() - ui.s(8))};
            drawArena(arenaBar, arenaRect_, alpha);
        } else {
            arenaRect_ = {};
            drawPreview({x, y, w, bottom - y});
        }
        if (propsShown) drawProperties(propsR);
    } else {
        drawEmpty(center, propsShown ? propsR : Rect{});
    }
    ui.inputEnabled = !modal && !controlPlayer_ && !overlay;
    // The handles between the columns (kept in editor/layout.json).
    if (leftShown && !modal) {
        float v = leftU;
        if (shell_.splitter(ui, "left", {left - ui.s(4), top, ui.s(8), H - top - status}, true, v, minLeft, std::max(minLeft, units - minCenter - rightU)))
            layout_.setSize("left", v);
    }
    if (propsShown && !modal) {
        float v = rightU;
        if (shell_.splitter(ui, "right", {W - right - ui.s(4), top + tabsH, ui.s(8), H - top - tabsH - status}, true, v, minRight,
                            std::max(minRight, units - minCenter - leftU), -1.0f))
            layout_.setSize("right", v);
    }
    drawStatus(statusR);
    partsStage_.drawTip(ui);  // 2.77.1: the tooltip of a part (Boss › Parties), over everything (only when drawn this frame)
    ui.inputEnabled = !modal;
    if (messageTimer_ > 0) drawToast(arenaRect_.w > 0.0f ? arenaRect_ : center);
    // Last, over everything: the open menu, the context menu, the palette, a question.
    if (!modal) shell_.drawOverlays(ui, menus, shell_.palette.isOpen() ? paletteEntries() : std::vector<shell::PaletteEntry>{});
    ui.inputEnabled = true;
    if (publish_) drawPublish();
    layout_.saveIfChanged(ui);  // the panels' sizes, written behind once the handle is let go
    ui.end();
}

void EnemyEditorScene::drawToast(const Rect& over) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    // A message over the bottom of the arena (or of the middle), on its own plate, measured to its room.
    const float room = std::max(ui.s(80), over.w - ui.s(40));
    const float fs = ui.fitFont(message_, FontFace::Body, 20, room - ui.s(28), 0.7f);
    const std::string shown = ui.elide(message_, FontFace::Body, fs, room - ui.s(28));
    const float tw = ui.text().measure(shown, FontFace::Body, ui.s(fs)).x;
    const Rect plate = Rect::fromCenter({over.center().x, over.bottom() - ui.s(34)}, {tw + ui.s(28), ui.s(40)});
    art.panel(plate, ui.s(10), {6, 10, 24, 232});
    art.rim(plate, ui.s(10), messageError_ ? ui.theme().danger.withAlphaF(0.7f) : ui.theme().border, std::max(1.0f, ui.s(1)));
    ui.label(shown, plate.center(), fs, messageError_ ? ui.theme().danger : ui.theme().text, Align::Center, FontFace::Body, VAlign::Middle);
}

void EnemyEditorScene::setPreviewFps(float fps) {
    if (!anim_ || !access().animation) return;
    const auto clips = clipNames();
    if (clips.empty()) return;
    auto it = anim_->clips.find(clips[static_cast<size_t>(std::clamp(previewClip_, 0, static_cast<int>(clips.size()) - 1))]);
    if (it == anim_->clips.end()) return;
    for (auto& d : it->second.durations) d = 1.0f / std::max(1.0f, fps);
    animDirty_ = dirty_ = true;
}

float EnemyEditorScene::previewFps() const {
    if (!anim_) return 0.0f;
    const auto clips = clipNames();
    if (clips.empty()) return 0.0f;
    auto it = anim_->clips.find(clips[static_cast<size_t>(std::clamp(previewClip_, 0, static_cast<int>(clips.size()) - 1))]);
    if (it == anim_->clips.end() || it->second.durations.empty()) return 0.0f;
    return 1.0f / it->second.durations[0];
}

void EnemyEditorScene::drawPreview(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    ui.panel(r, false, 12);
    ui.pushId("preview");
    shellLayout_.preview = r;
    auto clips = clipNames();
    Rect stage{r.x + ui.s(10), r.y + ui.s(10), r.w * 0.55f, r.h - ui.s(20)};
    shellLayout_.previewStage = stage;
    art.gradientV(stage, {20, 30, 56, 255}, {10, 14, 28, 255});
    if (anim_ && anim_->texture && !clips.empty()) {
        float scale = std::min((stage.h - ui.s(40)) / anim_->frameHeight, (stage.w - ui.s(40)) / anim_->frameWidth);
        scale = std::max(1.0f, std::floor(scale));
        Vec2 feet{stage.center().x, stage.bottom() - ui.s(20)};
        Rect src = previewAnim_.sourceRect();
        Rect dst{feet.x - anim_->pivot.x * scale, feet.y - anim_->pivot.y * scale, anim_->frameWidth * scale, anim_->frameHeight * scale};
        ui.r().pushClip(stage);
        art.flat({stage.x, feet.y, stage.w, ui.s(2)}, 0.0f, {57, 240, 216, 80});
        ui.r().drawTexture(*anim_->texture, &src, dst, work_.tint);
        if (showRanges_) {
            Rect hb = Rect::fromBottomCenter(feet, work_.size * scale * work_.scale);
            art.rim(hb, 0.0f, {255, 77, 109, 220}, 2.0f);
            art.rim(dst, 0.0f, {255, 255, 255, 40}, 1.0f);
        }
        ui.r().popClip();
        const std::string info = std::format("{}  ·  image {}/{}", previewAnim_.current(), previewAnim_.frame() + 1,
                                             anim_->clip(previewAnim_.current()) ? anim_->clip(previewAnim_.current())->frameCount() : 0);
        ui.label(ui.elide(info, FontFace::Body, 17, stage.w - ui.s(20)), {stage.x + ui.s(10), stage.y + ui.s(8)}, 17, ui.theme().textDim);
    }
    // The controls in the column at the right, scrolled when the preview is lower than they are.
    const float x = stage.right() + ui.s(16), w = r.right() - x - ui.s(10);
    const Rect column{x, r.y + ui.s(10), w + ui.s(4), r.h - ui.s(20)};
    shellLayout_.previewControls = column;
    if (!clips.empty()) {
        const float rowH = ui.s(52);
        const int rows = 4 + (anim_ ? 2 : 0);
        const float content = rowH * static_cast<float>(rows) - ui.s(8);
        const bool scrolls = content > column.h;
        const float cw = scrolls ? w - ui.s(14) : w;
        ui.beginScroll("controls", column, content);
        float y = column.y - ui.scrollOffset();
        previewClip_ = std::clamp(previewClip_, 0, static_cast<int>(clips.size()) - 1);
        if (ui.cycle("clip", {x, y, cw, ui.s(44)}, "Animation", previewClip_, clips)) previewAnim_.play(clips[previewClip_], true);
        y += rowH;
        UIContext::ButtonStyle st;
        st.small = true;
        if (ui.button("play", {x, y, cw * 0.48f, ui.s(44)}, previewPlaying_ ? "Pause" : "Lecture", st)) previewPlaying_ = !previewPlaying_;
        if (ui.button("replay", {x + cw * 0.52f, y, cw * 0.48f, ui.s(44)}, "Rejouer", st)) previewAnim_.play(clips[previewClip_], true);
        y += rowH;
        ui.slider("speed", {x, y, cw, ui.s(44)}, "Vitesse", previewSpeed_, 0.1f, 2.0f, 0.1f, "%.1fx");
        y += rowH;
        // Clip timing (saved as an animation override in the user folder). A native's sheets
        // and timings stay the game's (2.45): shown, never changed.
        const bool roBefore = ui.readOnly;
        ui.readOnly = !access().animation;
        if (anim_) {
            auto it = anim_->clips.find(clips[previewClip_]);
            if (it != anim_->clips.end()) {
                AnimationClip& c = it->second;
                float fps = c.durations.empty() ? 10.0f : 1.0f / c.durations[0];
                if (ui.slider("fps", {x, y, cw, ui.s(44)}, "Images / s", fps, 1.0f, 30.0f, 1.0f, "%.0f")) {
                    for (auto& d : c.durations) d = 1.0f / fps;
                    animDirty_ = dirty_ = true;
                }
                y += rowH;
                if (ui.toggle("loop", {x, y, cw, ui.s(44)}, "En boucle", c.loop)) {
                    animDirty_ = dirty_ = true;
                    previewAnim_.play(c.name, true);
                }
                y += rowH;
            }
        }
        ui.readOnly = roBefore;
        ui.toggle("ranges", {x, y, cw, ui.s(44)}, "Afficher hitbox et portées", showRanges_);
        ui.endScroll();
    }
    ui.popId();
}

void EnemyEditorScene::testAttack() {
    if (!arena_ || work_.attacks.empty()) return;
    selectedAttack_ = std::clamp(selectedAttack_, 0, static_cast<int>(work_.attacks.size()) - 1);
    for (auto& e : arena_->enemies())
        if (e->alive()) e->forceAttack(*arena_, work_.attacks[static_cast<size_t>(selectedAttack_)].id);
}

void EnemyEditorScene::drawArena(const Rect& barR, const Rect& r, float alpha) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    ui.pushId("arena");
    shellLayout_.arenaBar = barR;
    shellLayout_.arena = r;
    UIContext::ButtonStyle st;
    st.small = true;
    st.selected = controlPlayer_;
    bool en = ui.inputEnabled;
    float barH = 0.0f;
    const std::vector<Rect> cells = arenaBarLayout(ui, barR.x, barR.y, barR.w, barH);
    const Rect controlR = cells[0], resetR = cells[1], godR = cells[2], attackR = cells[3];
    shellLayout_.arenaButtons = {controlR, resetR, godR};
    bool started = false;
    // While Nova is played these buttons take no keyboard nor gamepad (the input is hers): drawn without input, their
    // clicks read below; behind the publication dialog, nothing.
    ui.inputEnabled = en && !publish_ && !controlPlayer_;
    if (ui.button("control", controlR, controlPlayer_ ? "Contrôle : joueur (Échap)" : "Jouer dans l'arène", st)) started = controlPlayer_ = true;
    ui.inputEnabled = en;
    if (ui.button("reset", resetR, "Réinitialiser", UIContext::ButtonStyle{false, false, true})) arenaDirty_ = true;
    ui.toggle("god", godR, "Joueur invulnérable", godMode_);
    if (!work_.attacks.empty()) {
        selectedAttack_ = std::clamp(selectedAttack_, 0, static_cast<int>(work_.attacks.size()) - 1);
        UIContext::ButtonStyle a;
        a.small = true;
        a.primary = true;
        shellLayout_.arenaButtons.push_back(attackR);
        if (ui.button("attack", attackR, "Tester : " + work_.attacks[static_cast<size_t>(selectedAttack_)].name, a)) testAttack();
    }
    // The mouse: a click in the arena gives it the keyboard and the gamepad (Nova played); while she is, the bar's
    // buttons still answer the mouse, and a click anywhere else gives the input back to the menus.
    if (!publish_ && !started && !shell_.overlayOpen() && g_.app.input().mousePressed(SDL_BUTTON_LEFT)) {
        const Vec2 m = g_.app.input().mousePos();
        if (!controlPlayer_) {
            if (r.contains(m) && ui.acceptsInput()) controlPlayer_ = true;
        } else if (resetR.contains(m)) {
            arenaDirty_ = true;
        } else if (godR.contains(m)) {
            godMode_ = !godMode_;
        } else if (attackR.contains(m) && !work_.attacks.empty()) {
            testAttack();
        } else if (!r.contains(m)) {
            controlPlayer_ = false;  // the « Contrôle » button too
        }
    }
    ui.popId();
    Renderer& rr = ui.r();
    rr.pushClip(r);
    if (arena_) {
        // Frame the whole arena (960 x 400 world pixels).
        EditorCamera cam;
        cam.center = {480.0f, 214.0f};
        cam.zoom = std::min((r.w / 960.0f) / (r.h / 270.0f), (r.h / 400.0f) / (r.h / 270.0f));
        WorldView v = cam.view(r);
        RenderOptions opt;
        opt.lighting = true;
        arenaRenderer_.render(rr, g_.app.resources(), *arena_, v, alpha, opt);
        if (showRanges_) {
            rr.setView(v);
            for (const auto& e : arena_->enemies()) {
                if (!e->alive()) continue;
                rr.drawWorldCircle(e->center(), work_.detectionRange, {255, 217, 138, 90}, 1.5f);
                rr.drawWorldCircle(e->center(), work_.attackRange, {255, 77, 109, 120}, 1.5f);
                rr.drawWorldRect(e->box, {255, 77, 109, 200}, 1.5f);
                TextStyle t;
                t.size = ui.s(16);
                t.color = {255, 230, 200, 255};
                t.shadow = true;
                Vec2 sp = v.toScreen({e->box.x, e->box.y - 14});
                ui.text().draw(e->debugInfo(), sp, t);
            }
        }
    }
    rr.popClip();
    art.rim(r, 0.0f, controlPlayer_ ? ui.theme().accent : ui.theme().border, controlPlayer_ ? 3.0f : 1.5f);
    // The hint, unless a message is shown over the same place.
    if (!controlPlayer_ && messageTimer_ <= 0.0f) {
        const std::string hint = "Cliquez dans l'arène pour piloter Nova et tester l'ennemi";
        const float room = r.w - ui.s(24);
        const float hs = ui.fitFont(hint, FontFace::Body, 17, room, 0.7f);
        ui.label(ui.elide(hint, FontFace::Body, hs, room), {r.center().x, r.bottom() - ui.s(26)}, hs, ui.theme().textDim, Align::Center, FontFace::Body,
                 VAlign::Middle);
    }
}

}  // namespace cosmic
