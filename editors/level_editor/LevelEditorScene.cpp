// Level editor: document management, history, preview world, test play, frame layout (the menu bar, the tabs, the
// explorer over the structure on the left, the view, the library and the entity on the right, the status bar).

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "CosmicVersion.h"

#include <algorithm>
#include <cmath>
#include <format>

#include "engine/core/I18n.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Perf.h"
#include "game/GameServices.h"
#include "packaging/Sha256.h"
#include "ui/online/OnlineWidgets.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/Thumbnail.h"

namespace cosmic {

std::string editorFileDate(const fs::path& p);  // LevelEditorFiles.cpp

std::unique_ptr<Scene> makeLevelEditor(GameServices& g, const std::string& levelId) {
    return std::make_unique<LevelEditorScene>(g, levelId);
}

std::unique_ptr<Scene> makeLevelEditorHelp(GameServices& g, const std::string& levelId) {
    auto s = std::make_unique<LevelEditorScene>(g, levelId);
    s->openHelpOnEnter = true;
    return s;
}

LevelEditorScene::LevelEditorScene(GameServices& g, std::string levelId) : g_(g), requestedId_(std::move(levelId)) {
    explorer_.arrowsOnly = true;  // ZQSD move the view: in the explorer the arrows alone walk the tree
    props_.onPickObject = [this](const std::string& key) {
        pickTarget_ = key;
        flash("Choisissez l'objet à lier : un clic dans la vue, ou sa ligne dans Structure · Échap ou B : annuler");
    };
}

LevelEditorScene::~LevelEditorScene() = default;

std::unique_ptr<Scene> makeLevelEditorLive(GameServices& g, const std::string& levelId, const std::string& projectId, const std::string& role) {
    auto s = std::make_unique<LevelEditorScene>(g, levelId);
    s->goLive(projectId, role);
    return s;
}

void LevelEditorScene::goLive(const std::string& projectId, const std::string& role) {
    liveProject_ = projectId;
    liveRole_ = role;
}

void LevelEditorScene::onEnter() {
    g_.app.audio().stopMusic(500);
    g_.app.audio().stopAmbience(500);
    // The shell: one tab (the level asked for), the panels' sizes and the explorer's folders as the player left them
    // (read once here: small files, never trusted).
    docs_.assign(1, Doc{});
    activeDoc_ = 0;
    layout_.load();
    explorer_.load();
    if (retouche_) {
        // 2.228: a room of L'Outremonde, alone; sent to Cosmic Online, never saved as a player level. Its draft, if newer.
        loadDocument(retouche_->room, false);
        autosaveAvailable_ = FileUtil::exists(Paths::autosaveDir() / (FileUtil::slugify(level_.id) + ".json"));
        flash("Retouche d'une salle de l'Outremonde : Ctrl+S l'envoie (Fichier › Envoyer la retouche).");
    } else if (!requestedId_.empty() && g_.content.level(requestedId_)) {
        openLevel(requestedId_);
        if (multiDoc()) {
            explorer_.store().touchRecent(requestedId_);
            explorer_.save();
        }
        if (campaignMode_) {
            // ADMINISTRATION › Campagne (2.45): the campaign level itself, editable; it is
            // published as a new revision, never saved as a player level.
            readOnly_ = false;
            builtinSource_ = false;
            readOnlySource_.clear();
            flash("Révision de la campagne : vos modifications seront publiées en ligne (Fichier › Publier la révision…).");
        }
    } else {
        // No level: an empty one (written only once saved) and the explorer's filter, to find one or start.
        newUntitled();
        focusExplorer();
    }
    loadFavorites();
    explorerOpen_.insert(activeLayer_);
    if (!liveProject_.empty()) {
        // Live editing: the room's document replaces the local copy once joined.
        live_ = std::make_unique<LiveSession>(g_.online, liveProject_, Paths::userDir() / "online" / ("live_" + liveProject_ + ".json"));
        liveUi_ = std::make_unique<OnlineUi>(g_);
        static const char* ranks[] = {"viewer", "tester", "editor", "admin", "owner"};
        int rank = 0;
        for (int i = 0; i < 5; ++i)
            if (liveRole_ == ranks[i]) rank = i;
        if (rank < 2) readOnly_ = true;  // readers and testers watch
        live_->join();
    }
    // Screenshots / support: --online-open check|history|objects|duplicate|select-one|
    // select-many|menu-test|favorites|library:<n>.
    const std::string& o = g_.onlineOpen;
    if (o == "select-one" || o == "select-many") {
        // Objects of the gameplay layer that link to others first (they show the links).
        std::vector<std::string> pick;
        for (const auto& ob : level_.objects) {
            const ObjectTypeInfo* t = ObjectTypes::find(ob.type);
            bool linked = false;
            if (t)
                for (const auto& pd : t->props) linked |= pd.type == PropType::ObjectRef && !ob.propStr(pd.key.c_str()).empty();
            if (linked) pick.push_back(ob.id);
        }
        for (const auto& ob : level_.objects)
            if (pick.size() < 6 && ob.type != "solid" && std::find(pick.begin(), pick.end(), ob.id) == pick.end()) pick.push_back(ob.id);
        if (!pick.empty()) {
            selection_.clear();
            for (size_t i = 0; i < pick.size() && i < (o == "select-one" ? 1u : 6u); ++i) selection_.insert(pick[i]);
            if (const LevelObject* first = level_.findObject(pick.front())) cam_.center = first->rect.center();
        }
        g_.onlineOpen.clear();
    } else if (o.rfind("select:", 0) == 0 || o.rfind("entity:", 0) == 0) {
        if (o.rfind("entity:", 0) == 0) libraryOpen_ = false;  // the whole column for the entity
        if (const LevelObject* ob = level_.findObject(o.substr(7))) {
            selection_ = {ob->id};
            cam_.center = ob->rect.center();
        }
        g_.onlineOpen.clear();
    } else if (o == "by-type") {
        explorerGroup_ = 1;
        g_.onlineOpen.clear();
    } else if (o == "menu-test") {
        shell_.menuBar.openMenu(4, false);  // « Tester »
        g_.onlineOpen.clear();
    } else if (o == "favorites") {
        libraryCategory_ = 8;
        g_.onlineOpen.clear();
    } else if (o.rfind("library:", 0) == 0) {
        // « library:<n> »: the library on its category n (0 Plateformes … 5 Ennemis, 6 Décors, 8 Favoris), its folders shown.
        libraryCategory_ = std::clamp(std::atoi(o.c_str() + 8), 0, static_cast<int>(libraryCategoryLabels().size()) - 1);
        g_.onlineOpen.clear();
    } else if (o.rfind("clockwork", 0) == 0 || o.rfind("cycle:", 0) == 0) {
        // Horlogerie (screenshots): « clockwork[:<id>] » the library on its category, that object selected;
        // « cycle:<seconds>[:<id>] » the cycle preview open at that moment.
        libraryCategory_ = 7;
        std::string rest = o.rfind("cycle:", 0) == 0 ? o.substr(6) : (o.size() > 10 ? o.substr(10) : std::string());
        if (o.rfind("cycle:", 0) == 0) {
            const size_t colon = rest.find(':');
            cycleOpen_ = true;
            cycleTime_ = std::max(0.0f, std::strtof(rest.substr(0, colon).c_str(), nullptr));
            rest = colon == std::string::npos ? std::string() : rest.substr(colon + 1);
        }
        if (const LevelObject* ob = rest.empty() ? nullptr : level_.findObject(rest)) {
            selection_ = {ob->id};
            cam_.center = ob->rect.center();
        }
        g_.onlineOpen.clear();
    }
    if (o.rfind("add:", 0) == 0 && !readOnly_) {
        // "add:<type>,<type>…": places those objects like the library does, then shows the
        // history (automated screenshots).
        std::string list = o.substr(4);
        float x = cam_.center.x;
        for (size_t at = 0; at <= list.size();) {
            size_t end = list.find(',', at);
            std::string type = list.substr(at, end == std::string::npos ? std::string::npos : end - at);
            at = end == std::string::npos ? list.size() + 1 : end + 1;
            if (const ObjectTypeInfo* t = ObjectTypes::find(type)) {
                PaletteEntry e;
                e.type = type;
                e.label = t->name;
                createObject(e, {x, cam_.center.y, t->defaultSize.x, t->defaultSize.y});
                x += t->defaultSize.x + 16.0f;
            }
        }
        leftTab_ = LeftTab::History;
        g_.onlineOpen.clear();
    }
    if (o == "chat" && live_) {  // the live editor with its chat open (screenshots)
        chatOpen_ = true;
        g_.onlineOpen.clear();
    }
    if (o == "check") leftTab_ = LeftTab::Check;
    if (o == "history") leftTab_ = LeftTab::History;
    if (o == "objects") leftTab_ = LeftTab::Explorer;
    if (o == "duplicate" && readOnly_) duplicateForEditing();
    if (o == "settings") modal_ = Modal::Settings;
    if (o == "events") modal_ = Modal::Events;
    if (o == "cinematics") modal_ = Modal::Cinematics;
    if (o == "open") focusExplorer();  // Fichier › Ouvrir…: the explorer's filter
    if (o == "powerkeys") modal_ = Modal::PowerKeys;
    if (o == "check" || o == "history" || o == "objects" || o == "duplicate" || o == "settings" || o == "events" ||
        o == "cinematics" || o == "open" || o == "powerkeys")
        g_.onlineOpen.clear();
    if (openHelpOnEnter) modal_ = Modal::Help;
}

void LevelEditorScene::onExit() {
    if (live_ && !kicked_) {
        // The local copy keeps what was edited together, linked to the project's revision.
        live_->leave();
        if (liveLoaded_) {
            g_.content.saveUserLevel(level_);
            fs::path linksFile = Paths::userDir() / "online" / "projects.json";
            Json links = Json::object();
            if (auto t = FileUtil::readText(linksFile)) {
                Json j = Json::parse(*t, nullptr, false);
                if (j.is_object()) links = j;
            }
            links[level_.id]["project_id"] = liveProject_;
            links[level_.id]["revision"] = live_->revision();
            links[level_.id]["local_hash"] = Sha256::hex(level_.toJson().dump());
            FileUtil::writeTextAtomic(linksFile, links.dump(1));
            dirty_ = false;
        }
    }
    if (dirty_) autosave();
    // The other tabs holding changes: kept in their autosaves too (written behind).
    for (int k = 0; k < static_cast<int>(docs_.size()); ++k)
        if (k != activeDoc_ && docs_[static_cast<size_t>(k)].dirty && !docs_[static_cast<size_t>(k)].readOnly) autosaveLevel(docs_[static_cast<size_t>(k)].level);
    if (mounted_) g_.app.resources().popMount();
    mounted_ = false;
    explorer_.save();
    layout_.saveIfChanged(g_.ui);
    g_.app.input().stopTextInput(g_.app.window());
}

void LevelEditorScene::onResume() {
    // Back from a test run.
    g_.app.audio().stopMusic(400);
    g_.app.audio().stopAmbience(400);
    previewDirty_ = true;
}

void LevelEditorScene::flash(const std::string& msg, bool error) {
    message_ = msg;
    messageError_ = error;
    messageTimer_ = 4.0f;
    if (error) g_.uiSound("ui_error");
}

// ================================================================== document

bool LevelEditorScene::openLevel(const std::string& id) {
    PERF_SCOPE("Éditeur : ouverture du niveau");
    // Another level opened from the campaign editing: it is edited as usual (a copy).
    if (campaignMode_ && id != requestedId_) {
        campaignMode_ = false;
        campaign_.reset();
    }
    retouche_.reset();  // 2.228: another level opened: edited as usual
    std::string err;
    auto lvl = g_.content.loadLevel(id, &err);
    if (!lvl) {
        flash("Impossible d'ouvrir le niveau : " + err, true);
        return false;
    }
    const LevelEntry* e = g_.content.level(id);
    if (mounted_) g_.app.resources().popMount();
    mounted_ = false;
    assetRoot_.clear();
    mountRoot_.clear();
    if (e && !e->assetRoot.empty()) {
        assetRoot_ = Paths::toUtf8(e->assetRoot);
        mountRoot_ = e->assetRoot;  // pushed again when its tab is shown again
        g_.app.resources().pushMount(e->assetRoot);
        mounted_ = true;
    }
    bool builtin = e && e->source != ContentSource::User;
    readOnlySource_ = builtin && e ? (e->source == ContentSource::Package ? e->packageId : std::string{}) : std::string{};
    loadDocument(*lvl, builtin);
    // « Enregistré à … » in the status bar: the player's file as it is on the disk.
    lastSaved_ = !builtin && e ? editorFileDate(e->path) : std::string{};
    // Entities deleted by an administrator: their objects removed once from the player's own level, its file saved
    // without them, and said (« N objets retirés : entité supprimée », LevelEditorDeleted.cpp).
    removedObjects_.clear();
    if (!builtin && !campaignMode_) {
        removedObjects_ = removeDeletedEnemies(level_, g_.content);
        if (!removedObjects_.empty()) {
            history_.reset(level_.toJson());
            dirty_ = true;
            save();
            modal_ = Modal::DeletedEnemies;
            g_.ui.setFocus("modal/deletedok");
        }
    }
    if (builtin)
        flash(e->source == ContentSource::Package ? "Niveau importé : lecture seule. « Dupliquer pour modifier » crée votre copie."
                                                  : "Niveau de la campagne : lecture seule. « Dupliquer pour modifier » crée votre copie.");
    // Offer the autosave if it is newer than the file.
    fs::path auto_ = Paths::autosaveDir() / (FileUtil::slugify(level_.id) + ".json");
    std::error_code ec;
    autosaveAvailable_ = e && FileUtil::exists(auto_) && fs::last_write_time(auto_, ec) > fs::last_write_time(e->path, ec);
    return true;
}

bool LevelEditorScene::newLevel(const std::string& id, const std::string& givenName) {
    // No name and no id: « Nouveau niveau » (numbered when taken). An id made from the name is made free (« _2 »…);
    // one typed by the player and already taken is said in the dialog, which stays open with what was typed.
    std::string name = givenName, sid;
    newError_.clear();
    if (id.empty() && name.empty()) {
        int n = 1;
        sid = freeLevelId("nouveau_niveau", &n, -1, true);  // nor the autosave of an untitled level never saved
        name = i18n::tr("Nouveau niveau") + (n > 1 ? " " + std::to_string(n) : std::string());  // « New level » in English
    } else if (id.empty()) {
        sid = FileUtil::slugify(name);
        sid = freeLevelId(sid.empty() ? std::string("niveau") : sid, nullptr, -1, true);
    } else {
        sid = FileUtil::slugify(id);
        const bool reserved = !sid.empty() && !Paths::isSafeRelative(sid + ".json");  // « con », « nul », « com1 »…
        if (sid.empty() || reserved || g_.content.levelIdExists(sid) || docOf(sid) >= 0) {
            newError_ = reserved ? "Windows réserve ce nom : changez l'identifiant, ou laissez-le vide pour qu'il soit choisi."
                                 : "Cet identifiant est déjà pris : changez-le, ou laissez-le vide pour qu'il soit choisi.";
            g_.uiSound("ui_error");
            return false;
        }
    }
    // In the tab shown when it holds no change, else in a new one (8 at most).
    if (!takeSlot(false)) return false;
    if (mounted_) g_.app.resources().popMount();
    mounted_ = false;
    assetRoot_.clear();
    mountRoot_.clear();
    readOnlySource_.clear();
    loadDocument(LevelData::makeEmpty(sid, name.empty() ? sid : name, "sylvanox"), false);
    explorerOpen_ = {activeLayer_};
    autosaveAvailable_ = false;
    dirty_ = true;
    save();
    if (multiDoc()) {
        // « Nouveau niveau ici »: in that folder of « Mes niveaux »; shown in the explorer.
        if (!newFolderTarget_.empty()) explorer_.store().setFolder("mine", "mine:" + sid, newFolderTarget_);
        newFolderTarget_.clear();
        explorer_.store().touchRecent(sid);
        explorer_.save();
        revealedFile_ = "mine:" + sid;
    }
    rebuildPreview();
    return true;
}

void LevelEditorScene::loadDocument(const LevelData& level, bool builtinSource) {
    level_ = level;
    level_.ensureDefaultLayers();
    builtinSource_ = builtinSource;
    readOnly_ = builtinSource;
    checksDirty_ = true;
    issues_.clear();
    groupCounter_ = 0;
    for (const auto& o : level_.objects) {
        std::string gid = o.propStr("group");
        if (gid.size() > 1 && gid[0] == 'g') groupCounter_ = std::max(groupCounter_, std::atoi(gid.c_str() + 1));
    }
    selection_.clear();
    history_.reset(level_.toJson());
    dirty_ = false;
    activeLayer_ = level_.findLayer("gameplay") ? "gameplay" : level_.layers.front().id;
    // Frame the player start.
    cam_.zoom = 1.0f;
    cam_.center = level_.bounds.center();
    for (const auto& o : level_.objects)
        if (o.type == "player_start") cam_.center = o.rect.center() + Vec2{120, -40};
    previewDirty_ = true;
}

bool LevelEditorScene::save() {
    PERF_SCOPE("Éditeur : enregistrement du niveau");
    if (level_.id.empty()) return false;
    if (retouche_) {
        sendRetouche();  // 2.228: a room of L'Outremonde is sent (its draft kept in the autosave)
        return false;
    }
    if (campaignMode_) {
        // A campaign revision is published online (never written as a player level); the draft
        // stays in the autosave until then.
        autosave();
        openPublish();
        return false;
    }
    if (readOnly_) {
        flash("Lecture seule : « Dupliquer pour modifier » pour enregistrer votre version", true);
        return false;
    }
    level_.metadata["editedWith"] = std::string("Cosmic Platformer ") + COSMIC_VERSION_STRING;
    level_.metadata["savedAt"] = FileUtil::nowString();
    if (!g_.content.saveUserLevel(level_)) {
        flash("Échec de l'enregistrement", true);
        return false;
    }
    dirty_ = false;
    lastSaved_ = FileUtil::nowString();
    itemsDirty_ = true;  // the explorer shows the new date (and a new level)
    std::error_code ec;
    fs::remove(Paths::autosaveDir() / (FileUtil::slugify(level_.id) + ".json"), ec);
    autosaveAvailable_ = false;
    flash("Niveau enregistré : " + Paths::toUtf8(Paths::userLevelsDir() / (FileUtil::slugify(level_.id) + ".json")));
    return true;
}

void LevelEditorScene::autosave() {
    if (readOnly_) return;
    fs::path p = Paths::autosaveDir() / (FileUtil::slugify(level_.id) + ".json");
    if (FileUtil::saveJson(p, level_.toJson())) Log::info("Editor autosave: {}", Paths::toUtf8(p));
}

void LevelEditorScene::markChanged(const std::string& label) {
    liveDirty_ = true;
    lastEditLabel_ = label;
    if (readOnly_) {
        // Campaign / imported level: every edit is refused (the document goes back to its
        // last state); the banner offers the copy.
        if (auto l = LevelData::fromJson(history_.current())) level_ = *l;
        previewDirty_ = true;
        flash(live_ ? "Lecture seule : votre rôle dans le projet ne permet pas de le modifier" : "Lecture seule : « Dupliquer pour modifier » d'abord", true);
        return;
    }
    checksDirty_ = true;
    Json doc = level_.toJson();
    // 2.165: a power station or a seal changed by hand in a campaign level (a tablet deleted…): the publication keeps
    // them as they are instead of placing them again (CampaignPipeline, kStationsByHand / kSealsByHand).
    bool byHand = false;
    if (campaignMode_ && !jget<bool>(level_.metadata, kStationsByHand, false) && powerStationObjects(history_.current()) != powerStationObjects(doc))
        level_.metadata[kStationsByHand] = byHand = true;
    if (campaignMode_ && !jget<bool>(level_.metadata, kSealsByHand, false) && sealObjects(history_.current()) != sealObjects(doc))
        level_.metadata[kSealsByHand] = byHand = true;  // the same for the seals
    if (byHand) doc = level_.toJson();
    if (history_.commit(doc, label)) {
        dirty_ = true;
        previewDirty_ = true;
        previewDelay_ = 0.12f;
    }
}

void LevelEditorScene::applyJson(const Json& j) {
    liveDirty_ = true;  // undo / redo: sent like any edit
    if (auto l = LevelData::fromJson(j)) {
        level_ = *l;
        for (auto it = selection_.begin(); it != selection_.end();)
            it = level_.findObject(*it) ? std::next(it) : selection_.erase(it);
        dirty_ = true;
        previewDirty_ = true;
    }
}

void LevelEditorScene::rebuildPreview() {
    WorldServices ws{g_.app.resources(), g_.app.audio(), g_.content, nullptr, 0.0f, 1.0f};
    world_ = std::make_unique<GameWorld>(ws, WorldMode::Editor);
    world_->load(level_);
    renderer_.setCamouflage(false);  // what is camouflaged shows as it is (its box ticked in its props)
    renderer_.build(g_.app.renderer(), g_.app.resources(), *world_);
    previewDirty_ = false;
    if (cycleOpen_) applyCyclePreview();  // Horlogerie: the preview at its moment
}

void LevelEditorScene::buildLibraryIcons() {
    HudArt art(g_.app.renderer(), g_.app.resources());
    const auto& pal = ObjectTypes::palette();
    for (int n = 0; n < 2 && !libIconsWanted_.empty(); ++n) {  // two a frame: the list fills in a moment, never a pause
        const int i = *libIconsWanted_.begin();
        libIconsWanted_.erase(libIconsWanted_.begin());
        const ObjectTypeInfo* t = i >= 0 && i < static_cast<int>(pal.size()) ? ObjectTypes::find(pal[static_cast<size_t>(i)].type) : nullptr;
        if (!t || libIcons_.count(i)) continue;
        const PaletteEntry& e = pal[static_cast<size_t>(i)];
        // The object alone, as placed from the library, far from Nova's start (Nova herself for the start), on nothing.
        LevelData l = LevelData::makeEmpty("icone", "", level_.planet.empty() ? "sylvanox" : level_.planet);
        l.background.clear();
        l.backgroundColor = {0, 0, 0, 0};
        std::erase_if(l.objects, [&](const LevelObject& o) { return o.type != "player_start" || e.type == "player_start"; });
        LevelObject o;
        o.id = "icone";
        o.type = e.type;
        o.layer = l.findLayer(t->defaultLayer) ? t->defaultLayer : "gameplay";
        o.props = t->defaultProps();
        for (auto& [k, v] : e.props.items()) o.props[k] = v;
        const Vec2 size = e.size.lengthSq() > 0 ? e.size : t->defaultSize;
        o.rect = {1600, 400, size.x, size.y};
        l.objects.push_back(o);
        Renderer& r = g_.app.renderer();
        ResourceManager& res = g_.app.resources();
        ResourceManager::DrawWaitScope complete(res);  // its images read now: one picture, made once
        WorldServices ws{res, g_.app.audio(), g_.content, nullptr, 0.0f, 1.0f};
        GameWorld world(ws, WorldMode::Editor);
        world.load(l);
        GameRenderer gr;
        gr.build(r, res, world);
        const int side = 96;
        TexturePtr tex = r.createTarget(side, side, true);
        if (tex) {
            WorldView view;  // a long object: a part of its length, to show its thickness
            view.scale = static_cast<float>(side) / (std::max(std::max(size.x, size.y) * 0.6f, std::min(size.x, size.y) * 1.3f) + 8.0f);
            view.screenW = view.screenH = side;
            view.topLeft = o.rect.center() - Vec2{side * 0.5f, side * 0.5f} / view.scale;
            r.setTarget(tex);
            RenderOptions opt;
            opt.lighting = false;
            opt.editor = true;  // what the view shows of it (a zone, a circuit…)
            // A zone the game leaves unseen (a trigger, a camera zone, a tide at rest: a few lines or a veil over less than a
            // sixth of it) is shown whole as the view marks it: its colour over its extent, its edge, the game's lines over them.
            const Rect onScreen = view.toScreen(o.rect).intersection(Rect{0, 0, static_cast<float>(side), static_cast<float>(side)});
            for (const bool area : {false, true}) {
                SDL_SetRenderDrawColor(r.sdl(), 0, 0, 0, 0);
                SDL_RenderClear(r.sdl());
                if (area) {
                    view.scale = static_cast<float>(side) / (std::max(size.x, size.y) * 1.15f + 8.0f);
                    view.topLeft = o.rect.center() - Vec2{side * 0.5f, side * 0.5f} / view.scale;
                    art.flat(view.toScreen(o.rect), 0.0f, t->editorColor.withAlpha(55));
                    art.rim(view.toScreen(o.rect), 0.0f, t->editorColor.withAlpha(240), 3.0f);
                }
                gr.render(r, res, world, view, 1.0f, opt);
                const bool zone = t->category == ObjCategory::Zones || t->category == ObjCategory::Hazards || t->id == "tide" ||
                                  t->id == "emitter";
                if (area || !zone) break;
                int covered = 0;
                if (SDL_Surface* px = SDL_RenderReadPixels(r.sdl(), nullptr)) {
                    if (SDL_Surface* rgba = SDL_ConvertSurface(px, SDL_PIXELFORMAT_RGBA32)) {
                        const auto* p = static_cast<const uint8_t*>(rgba->pixels);
                        for (int y = 0; y < rgba->h; ++y)
                            for (int x = 0; x < rgba->w; ++x) covered += p[y * rgba->pitch + x * 4 + 3] > 100;
                        SDL_DestroySurface(rgba);
                    }
                    SDL_DestroySurface(px);
                }
                if (static_cast<float>(covered) * 6.0f >= onScreen.w * onScreen.h) break;
            }
            r.setTarget(nullptr);
        }
        libIcons_[i] = tex;
    }
}

void LevelEditorScene::duplicateForEditing() {
    std::string base = FileUtil::slugify(level_.id + "_copie");
    const std::string nid = freeLevelId(base);
    std::string from = level_.id;
    level_.id = nid;
    level_.name += " (copie)";
    if (g_.online.loggedIn()) level_.author = g_.online.username();
    level_.metadata.erase("generator");
    level_.metadata["revision"] = 1;
    level_.metadata["duplicatedFrom"] = from;
    if (!readOnlySource_.empty()) level_.metadata["assetPackage"] = readOnlySource_;
    readOnly_ = false;
    builtinSource_ = false;
    readOnlySource_.clear();
    history_.reset(level_.toJson(), "Copie de " + from);
    dirty_ = true;
    if (save()) flash("Copie créée : " + nid + " — elle est à vous, modifiez-la librement.");
}

void LevelEditorScene::captureThumbnail() {
    // The view of the editor camera becomes the level's thumbnail (WORKSHOP, ONLINE, packages).
    Vec2 focus = cam_.center;
    std::vector<uint8_t> png = renderLevelThumbnail(g_, level_, assetRoot_, &focus);
    if (png.empty()) {
        flash("Capture impossible", true);
        return;
    }
    level_.metadata["thumbnailFocus"] = {focus.x, focus.y};
    fs::path file = Paths::userLevelsDir() / (FileUtil::slugify(level_.id) + ".thumb.png");
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    if (!FileUtil::writeBinary(file, png)) {
        flash("Impossible d'écrire " + Paths::toUtf8(file), true);
        return;
    }
    // The explorer's picture of this level: decoded again (unless it is being decoded right now).
    if (auto t = thumbs_.find(Paths::toUtf8(file)); t != thumbs_.end() && !t->second.job.valid()) thumbs_.erase(t);
    itemsDirty_ = true;
    markChanged("Vignette");
    flash("Vignette capturée : " + Paths::toUtf8(file));
}

void LevelEditorScene::testFrom(Vec2 feet) {
    if (level_.countObjects("player_start") == 0) {
        flash("Placez d'abord un départ du joueur", true);
        return;
    }
    autosave();
    PlayOptions opt;
    opt.level = level_;
    opt.editorTest = true;
    opt.assetRoot = assetRoot_;
    opt.spawn = feet;
    g_.app.pushScene(makeGameScene(g_, level_.id, opt));
}

void LevelEditorScene::testPlay(bool fromCamera) {
    if (level_.countObjects("player_start") == 0) {
        flash("Placez d'abord un départ du joueur", true);
        return;
    }
    if (fromCamera) {
        // 2.182: Nova is placed first (handleViewport): she follows the cursor on the ground, the click starts the test.
        placeNova_ = true;
        novaFeet_ = groundBelow(cam_.center);
        flash("Placez Nova : clic, Entrée ou A pour tester d'ici · Échap ou B pour annuler");
        return;
    }
    autosave();
    PlayOptions opt;
    opt.level = level_;
    opt.editorTest = true;
    opt.assetRoot = assetRoot_;
    g_.app.pushScene(makeGameScene(g_, level_.id, opt));
}

Vec2 LevelEditorScene::groundBelow(Vec2 p) const {
    GameWorld* w = world_.get();
    if (!w) return p;
    Rect probe = Rect::fromBottomCenter(p, {10, 22});
    for (int i = 0; i < 400 && !w->physics().overlapsSolid(probe.translated({0, 2})); ++i) probe.y += 2;
    return w->physics().overlapsSolid(probe.translated({0, 2})) ? probe.bottomCenter() : p;
}

// ================================================================ operations

std::string LevelEditorScene::linkPortalPair(std::vector<LevelObject>& objects, LevelObject& o) {
    if ((o.type != "portal" && o.type != "pipe") || !o.propStr("link").empty()) return {};  // 2.186: pipes too
    for (auto& other : objects)
        if (other.type == o.type && other.id != o.id && other.propStr("link").empty()) {
            other.props["link"] = o.id;
            o.props["link"] = other.id;
            return other.id;
        }
    return {};
}

std::string LevelEditorScene::createObject(const PaletteEntry& entry, const Rect& rect) {
    const ObjectTypeInfo* t = ObjectTypes::find(entry.type);
    if (!t) return {};
    if (t->unique) {
        for (auto& o : level_.objects)
            if (o.type == entry.type) {
                o.rect.x = rect.x;
                o.rect.y = rect.y;
                markChanged("Déplacer " + t->name);
                return o.id;
            }
    }
    LevelObject o;
    o.id = newObjectId();
    o.type = entry.type;
    o.props = t->defaultProps();
    for (auto& [k, v] : entry.props.items()) o.props[k] = v;
    std::string layer = t->defaultLayer;
    if (!level_.findLayer(layer) || !layerEditable(layer)) layer = activeLayer_;
    o.layer = layer;
    o.rect = rect;
    // 2.184: a portal placed is linked at once to a portal still alone (both ways), as a pair is always meant.
    const std::string pair = linkPortalPair(level_.objects, o);
    level_.objects.push_back(o);
    markChanged("Ajouter " + t->name);
    if (o.type == "portal" && !readOnly_)
        flash(pair.empty() ? "Placez un second portail : il sera relié à celui-ci" : std::format("Portails reliés : {0} et {1}", pair, o.id));
    if (o.type == "pipe" && !readOnly_)
        flash(pair.empty() ? "Placez un second tuyau : il sera relié à celui-ci" : std::format("Tuyaux reliés : {0} et {1}", pair, o.id));
    return o.id;
}

void LevelEditorScene::deleteSelection() {
    if (selection_.empty()) return;
    level_.objects.erase(std::remove_if(level_.objects.begin(), level_.objects.end(),
                                        [&](const LevelObject& o) { return selection_.count(o.id) && layerEditable(o.layer); }),
                         level_.objects.end());
    size_t n = selection_.size();
    selection_.clear();
    markChanged("Supprimer " + std::to_string(n) + " objet(s)");
}

void LevelEditorScene::copySelection() {
    clipboard_.clear();
    for (const auto& o : level_.objects)
        if (selection_.count(o.id)) clipboard_.push_back(o);
    if (!clipboard_.empty()) flash(std::to_string(clipboard_.size()) + " objet(s) copié(s)");
}

void LevelEditorScene::paste(Vec2 at) {
    if (clipboard_.empty()) return;
    Rect bounds = clipboard_.front().rect;
    for (const auto& o : clipboard_) bounds = bounds.united(o.rect);
    float grid = snapOn_ ? (gridIndex_ == 0 ? 8.0f : gridIndex_ == 1 ? 16.0f : 32.0f) : 1.0f;
    Vec2 target = snapPoint(at, grid);
    addCopies(clipboard_, target - bounds.pos());
    markChanged("Coller");
}

void LevelEditorScene::addCopies(std::vector<LevelObject> objs, Vec2 delta) {
    std::map<std::string, std::string> groups;  // a copied group becomes a group of its own
    selection_.clear();
    for (auto& o : objs) {
        const ObjectTypeInfo* t = ObjectTypes::find(o.type);
        if (t && t->unique) continue;
        o.id = newObjectId();
        o.rect = o.rect.translated(delta);
        if (const std::string g = o.propStr("group"); !g.empty()) {
            auto [it, fresh] = groups.try_emplace(g);
            if (fresh) it->second = "g" + std::to_string(++groupCounter_);
            o.props["group"] = it->second;
        }
        level_.objects.push_back(o);
        selection_.insert(o.id);
    }
}

void LevelEditorScene::duplicateSelection() {
    // The copies beside the originals (what was copied with Ctrl+C stays in the clipboard): one width further when that
    // is still in sight — Ctrl+D again and again lays a row —, else 32 px aside.
    std::vector<LevelObject> objs;
    for (const auto& o : level_.objects)
        if (selection_.count(o.id) && layerEditable(o.layer)) objs.push_back(o);
    if (objs.empty() || readOnly_) return;
    Rect b = objs.front().rect;
    for (const auto& o : objs) b = b.united(o.rect);
    const float grid = snapOn_ ? (gridIndex_ == 0 ? 8.0f : gridIndex_ == 1 ? 16.0f : 32.0f) : 1.0f;
    const float width = std::ceil(b.w / grid) * grid;
    const bool inSight = viewport_.w > 0.0f && b.right() + width <= cam_.view(viewport_).visibleWorld().right();
    addCopies(std::move(objs), {inSight ? std::max(grid, width) : 32.0f, 0.0f});
    if (!selection_.empty()) markChanged("Dupliquer");
}

void LevelEditorScene::rotateSelection(float degrees) {
    bool any = false;
    for (auto& o : level_.objects) {
        if (!selection_.count(o.id)) continue;
        const ObjectTypeInfo* t = ObjectTypes::find(o.type);
        if (!t) continue;
        if (t->freeRotation) {
            o.rotation = std::fmod(o.rotation + degrees + 360.0f, 360.0f);
            any = true;
        } else if (t->rotatable || o.type == "solid" || o.type == "liquid" || o.type == "trigger") {
            // Quarter turn: rotate the rectangle around its centre.
            Vec2 c = o.rect.center();
            if (o.type == "solid" || o.type == "liquid" || o.type == "trigger") {
                o.rect = Rect::fromCenter(c, {o.rect.h, o.rect.w});
                o.rect.x = std::round(o.rect.x / 16.0f) * 16.0f;
                o.rect.y = std::round(o.rect.y / 16.0f) * 16.0f;
            } else {
                o.rotation = std::fmod(o.rotation + (degrees > 0 ? 90.0f : 270.0f), 360.0f);
            }
            any = true;
        }
    }
    if (any) markChanged("Rotation");
}

void LevelEditorScene::moveSelection(Vec2 delta) {
    for (auto& o : level_.objects)
        if (selection_.count(o.id) && layerEditable(o.layer)) o.rect = o.rect.translated(delta);
}

void LevelEditorScene::alignSelection(int mode) {
    std::vector<LevelObject*> objs;
    for (auto& o : level_.objects)
        if (selection_.count(o.id) && layerEditable(o.layer)) objs.push_back(&o);
    if (objs.size() < 2) return;
    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
    for (auto* o : objs) {
        minX = std::min(minX, o->rect.x);
        maxX = std::max(maxX, o->rect.right());
        minY = std::min(minY, o->rect.y);
        maxY = std::max(maxY, o->rect.bottom());
    }
    const float cx = (minX + maxX) * 0.5f, cy = (minY + maxY) * 0.5f;
    if (mode == 6 || mode == 7) {
        // Even gaps between the objects, the outer ones stay in place.
        bool h = mode == 6;
        std::sort(objs.begin(), objs.end(), [h](auto* a, auto* b) { return h ? a->rect.x < b->rect.x : a->rect.y < b->rect.y; });
        float total = 0.0f;
        for (auto* o : objs) total += h ? o->rect.w : o->rect.h;
        float span = h ? maxX - minX : maxY - minY;
        float gap = (span - total) / static_cast<float>(objs.size() - 1);
        float pos = h ? minX : minY;
        for (auto* o : objs) {
            if (h) o->rect.x = std::round(pos);
            else o->rect.y = std::round(pos);
            pos += (h ? o->rect.w : o->rect.h) + gap;
        }
    } else {
        for (auto* o : objs) {
            switch (mode) {
                case 0: o->rect.x = minX; break;
                case 1: o->rect.x = std::round(cx - o->rect.w * 0.5f); break;
                case 2: o->rect.x = maxX - o->rect.w; break;
                case 3: o->rect.y = minY; break;
                case 4: o->rect.y = std::round(cy - o->rect.h * 0.5f); break;
                case 5: o->rect.y = maxY - o->rect.h; break;
                default: break;
            }
        }
    }
    static const char* names[] = {"Aligner à gauche", "Centrer horizontalement", "Aligner à droite", "Aligner en haut",
                                  "Centrer verticalement", "Aligner en bas", "Répartir horizontalement", "Répartir verticalement"};
    markChanged(names[std::clamp(mode, 0, 7)]);
}

void LevelEditorScene::groupSelection(bool group) {
    if (selection_.empty()) return;
    std::string gid = group ? "g" + std::to_string(++groupCounter_) : std::string{};
    for (auto& o : level_.objects) {
        if (!selection_.count(o.id)) continue;
        if (group) o.props["group"] = gid;
        else o.props.erase("group");
    }
    markChanged(group ? "Grouper" : "Dégrouper");
    flash(group ? std::to_string(selection_.size()) + " objets groupés (" + gid + ") : un clic sélectionne tout le groupe"
                : "Groupe défait");
}

void LevelEditorScene::expandToGroups() {
    std::set<std::string> groups;
    for (const auto& o : level_.objects)
        if (selection_.count(o.id))
            if (std::string gid = o.propStr("group"); !gid.empty()) groups.insert(gid);
    if (groups.empty()) return;
    for (const auto& o : level_.objects)
        if (groups.count(o.propStr("group"))) selection_.insert(o.id);
}

LevelObject* LevelEditorScene::primary() {
    if (selection_.size() != 1) return nullptr;
    return level_.findObject(*selection_.begin());
}

bool LevelEditorScene::layerEditable(const std::string& layerId) const {
    const LevelLayer* l = level_.findLayer(layerId);
    return l && l->visible && !l->locked;
}

std::string LevelEditorScene::objectAt(Vec2 world) const {
    // Topmost first: highest layer order, then last in list.
    std::string best;
    int bestOrder = -1000000;
    float bestArea = 1e18f;
    for (const auto& o : level_.objects) {
        if (!layerEditable(o.layer) || !inActiveWorld(o)) continue;  // 2.184: only the world shown
        Rect r = o.rect.expanded(2);
        if (!r.contains(world)) continue;
        const LevelLayer* l = level_.findLayer(o.layer);
        int order = (l ? l->order : 0) * 1000 + o.z;
        float area = o.rect.w * o.rect.h;
        // Prefer smaller objects inside bigger ones at the same order (pick details in zones).
        if (order > bestOrder || (order == bestOrder && area <= bestArea)) {
            bestOrder = order;
            bestArea = area;
            best = o.id;
        }
    }
    return best;
}

float LevelEditorScene::snapFor(const LevelObject& o) const {
    if (!snapOn_) return 1.0f;
    float grid = gridIndex_ == 0 ? 8.0f : gridIndex_ == 1 ? 16.0f : 32.0f;
    if (const ObjectTypeInfo* t = ObjectTypes::find(o.type)) grid = std::min(grid, std::max(1.0f, t->snap));
    if (o.type == "solid" || o.type == "oneway") grid = std::max(grid, 16.0f);
    return grid;
}

Vec2 LevelEditorScene::snapPoint(Vec2 p, float grid) const {
    if (grid <= 1.0f) return {std::round(p.x), std::round(p.y)};
    return {std::round(p.x / grid) * grid, std::round(p.y / grid) * grid};
}

// ===================================================================== frame

void LevelEditorScene::update(float dt) {
    time_ += dt;
    // « Afficher dans le dossier »: the system's answer (off the main thread), said when it failed.
    if (const auto opened = opener_.poll(); opened && !*opened) flash("Impossible d'ouvrir le dossier : " + opener_.error(), true);
    if (live_) updateLive(dt);
    if (campaignMode_) updatePublish();
    if (messageTimer_ > 0) messageTimer_ -= dt;
    if (previewDelay_ > 0) previewDelay_ -= dt;
    if (previewDirty_ && previewDelay_ <= 0 && drag_ == Drag::None) rebuildPreview();
    buildLibraryIcons();
    if (world_) {
        world_->fixedUpdate(PlayerInput{}, dt);
        world_->update(dt);
    }
    updateCycle(dt);  // Horlogerie: the cycle preview
    if (dirty_ && g_.settings.gameplay.editorAutosave) {
        autosaveTimer_ += dt;
        if (autosaveTimer_ >= static_cast<float>(g_.settings.gameplay.editorAutosaveSeconds)) {
            autosaveTimer_ = 0.0f;
            autosave();
            flash("Sauvegarde automatique effectuée");
        }
    }
}

void LevelEditorScene::render(float alpha) {
    UIContext& ui = g_.ui;
    ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
    HudArt art(ui.r(), ui.app().resources());
    ui.padLeavesText();  // A or B of a gamepad ends a text field here (UIContext::begin, the next frame)
    float W = ui.screenW(), H = ui.screenH();
    art.flat({0, 0, W, H}, 0.0f, {8, 10, 20, 255});
    bool modal = modal_ != Modal::None || !conflicts_.empty();
    // The shell (docs/EDITORS.md « Interface »): the menus, built from the editor's state; F10 / Alt, the context-menu
    // keys and the palette are read first, so that what they open takes this frame's input.
    const std::vector<shell::Menu> menus = buildMenus();
    if (!modal) shell_.beginFrame(ui, menus);
    const bool overlay = shell_.overlayOpen();
    // The menu bar, the tabs over the view and the right column, the explorer over the structure on the left, the
    // view with its header and, for a multiple selection, its table, the library and the entity on the right, the
    // status bar. The columns' widths are the player's (handles between them, kept in editor/layout.json).
    const float top = ui.s(50), tabsH = ui.s(34), status = ui.s(30), headerH = ui.s(40);
    const float units = W / ui.scale(), minCanvas = 420.0f;
    const bool leftShown = (multiDoc() && layout_.shown("panel.explorer", true)) || layout_.shown("panel.structure", true);
    const float rightU = layout_.size("right", 430.0f, 300.0f, std::max(300.0f, units - minCanvas - (leftShown ? 240.0f : 0.0f)));
    const float leftU = leftShown ? layout_.size("left", 340.0f, 240.0f, std::max(240.0f, units - minCanvas - rightU)) : 0.0f;
    const float left = ui.s(leftU), right = ui.s(rightU);
    float tableH = selection_.size() >= 2 ? std::min(ui.s(236), ui.s(76) + static_cast<float>(selection_.size()) * ui.s(28)) : 0.0f;
    Rect center{left, top + tabsH, W - left - right, H - top - tabsH - status};
    viewport_ = {center.x, center.y + headerH, center.w, center.h - headerH - tableH};

    // The chat of a live project: on the right of the view, over its whole height (the map of
    // the level steps aside meanwhile; clicks there are the chat's).
    chatRect_ = {};
    if (live_ && chatOpen_) {
        float cw = std::min(ui.s(420), viewport_.w * 0.45f);
        chatRect_ = {viewport_.right() - ui.s(10) - cw, viewport_.y + ui.s(10), cw, viewport_.h - ui.s(20)};
    }
    // A menu, the palette or a question open: what is under it takes no input.
    ui.inputEnabled = !modal && !overlay;
    drawViewport(viewport_, alpha);
    if (!modal && !overlay) {
        handleViewport(viewport_);
        handleShortcuts();
    }
    drawChat();
    drawCanvasHeader({center.x, center.y, center.w, headerH});
    if (tableH > 0.0f) drawSelectionTable({center.x, viewport_.bottom(), center.w, tableH});
    drawToolbar({0, 0, W, top}, menus);
    {
        const float ww = std::min(worldTabsWidth(), (W - left) * 0.5f);  // 2.184: the worlds' tabs at the right
        drawDocTabs({left, top, W - left - ww, tabsH});
        drawWorldTabs({W - ww, top, ww, tabsH});
    }
    if (leftShown) {
        drawLeftColumn({0, top, left, H - top - status});
        float v = leftU;
        if (shell_.splitter(ui, "left", {left - ui.s(4), top, ui.s(8), H - top - status}, true, v, 240.0f,
                            std::max(240.0f, units - minCanvas - rightU)))
            layout_.setSize("left", v);
    }
    drawRightPanel({W - right, top + tabsH, right, H - top - tabsH - status});
    {
        float v = rightU;
        if (shell_.splitter(ui, "right", {W - right - ui.s(4), top + tabsH, ui.s(8), H - top - tabsH - status}, true, v, 300.0f,
                            std::max(300.0f, units - minCanvas - leftU), -1.0f))
            layout_.setSize("right", v);
    }
    drawStatus({0, H - status, W, status});
    ui.inputEnabled = true;
    modal = modal_ != Modal::None || !conflicts_.empty();  // a button of a panel may have opened a dialog
    if (!conflicts_.empty()) drawConflicts();
    else if (modal) drawModal();
    if (messageTimer_ > 0.0f) {
        TextStyle st;
        st.size = ui.s(22);
        st.color = messageError_ ? ui.theme().danger : ui.theme().text;
        st.align = Align::Center;
        st.valign = VAlign::Middle;
        // Never wider than the screen (a long path is shortened with « … »), centred on the view.
        std::string shown = message_;
        Vec2 sz = ui.text().measure(shown, FontFace::Body, st.size);
        if (sz.x > W - ui.s(80)) {
            shown = ui.elide(message_, FontFace::Body, 22, W - ui.s(80));
            sz = ui.text().measure(shown, FontFace::Body, st.size);
        }
        Rect bg = Rect::fromCenter({viewport_.center().x, viewport_.bottom() - ui.s(40)}, {sz.x + ui.s(40), ui.s(44)});
        bg.x = std::clamp(bg.x, ui.s(10), std::max(ui.s(10), W - ui.s(10) - bg.w));
        if (modal && bg.intersects(modalRect_)) {  // never over a dialog: in the band below it
            bg = Rect::fromCenter({W * 0.5f, (modalRect_.bottom() + H) * 0.5f}, bg.size());
        } else {
            // Nor over the map of the level or the live notifications: just above them.
            for (int pass = 0; pass < 2; ++pass) {
                // The map and its caption « Carte (M) » above it.
                Rect map{minimapRect_.x, minimapRect_.y - ui.s(20), minimapRect_.w, minimapRect_.h + ui.s(20)};
                if (minimapOn_ && minimapRect_.w > 0.0f && bg.intersects(map)) bg.y = map.y - ui.s(8) - bg.h;
                if (liveFeedRect_.w > 0.0f && bg.intersects(liveFeedRect_)) bg.y = liveFeedRect_.y - ui.s(10) - bg.h;
                if (cycleRect_.w > 0.0f && bg.intersects(cycleRect_)) bg.y = cycleRect_.y - ui.s(10) - bg.h;  // Horlogerie
            }
            // Nor over the chat: in the part of the view on its left.
            if (chatRect_.w > 0.0f && bg.intersects(chatRect_)) bg.x = std::max(viewport_.x + ui.s(10), chatRect_.x - ui.s(10) - bg.w);
            // Stepping aside from the map may have brought it onto a dialog: in the band below the dialog then.
            if (modal && bg.intersects(modalRect_)) bg = Rect::fromCenter({W * 0.5f, (modalRect_.bottom() + H) * 0.5f}, bg.size());
        }
        art.panel(bg, ui.s(10), {6, 10, 24, 225});
        ui.text().draw(shown, bg.center(), st);
    }
    // Last, over everything (the messages included): the open menu, the context menu, the palette, a question.
    if (!modal) shell_.drawOverlays(ui, menus, shell_.palette.isOpen() ? paletteFiles() : std::vector<shell::PaletteEntry>{});
    liveFeedRect_ = {};  // computed again by the next frame's live overlay
    layout_.saveIfChanged(ui);  // the panels' sizes, written behind once the handle is let go
    ui.end();
}

}  // namespace cosmic
