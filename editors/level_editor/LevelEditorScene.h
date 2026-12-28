#pragma once

#include <future>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "editors/shared/EditorExplorer.h"
#include "editors/shared/EditorHistory.h"
#include "editors/shared/EditorShell.h"
#include "engine/core/UrlOpener.h"
#include "game/online/LiveSession.h"
#include "editors/shared/PropertyEditor.h"
#include "engine/core/Scene.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/CampaignPipeline.h"
#include "game/enemies/DeletedEnemies.h"
#include "game/levels/LevelData.h"
#include "engine/input/InputTypes.h"

struct SDL_Surface;

namespace cosmic {

/// 2.162.1: an arena's "waves" as the game reads them (CombatZoneEntity: spaces ignored, empty ids and waves dropped),
/// and back (LevelEditorWaves.cpp).
std::vector<std::vector<std::string>> parseArenaWaves(const std::string& text);
std::string joinArenaWaves(const std::vector<std::vector<std::string>>& waves);

class GameServices;
class UIContext;

/// The types placed by tracing their size with the mouse (LevelEditorViewport.cpp).
bool rubberBand(const std::string& type);

/// Integrated level editor: layered object placement with snapping, selection,
/// move / resize / rotate, copy-paste, undo / redo, asset library, property panel,
/// layers, events, cinematics, level settings, instant test play and autosave. A small
/// desktop program (docs/EDITORS.md): menu bar, file explorer, several levels in tabs,
/// resizable panels and a status bar (editors/shared/EditorShell.h, EditorExplorer.h).
class LevelEditorScene : public Scene {
public:
    LevelEditorScene(GameServices& g, std::string levelId);
    /// Live editing of a collaborative project (the level is its local copy). `role`: the
    /// player's role in the project; below "editor" the level is only watched.
    void goLive(const std::string& projectId, const std::string& role);
    /// ADMINISTRATION › Campagne (2.45): the campaign level is edited as a new revision of the
    /// revision `baseVersion` (`baseHash`) current on the server; « Publier la révision… »
    /// replaces « Enregistrer » (LevelEditorCampaign.cpp).
    void goCampaign(int baseVersion, const std::string& baseHash);
    /// 2.228, L'Outremonde (pause › Carte › Mode admin › « Éditer cette salle »): `room`, made by outremonde::salleAEditer,
    /// is edited alone; « Envoyer la retouche » (Ctrl+S) sends it to Cosmic Online (LevelEditorRetouche.cpp).
    void goRetouche(LevelData room);
    bool openHelpOnEnter = false;  // automated screenshots (--editor-help)
    ~LevelEditorScene() override;

    void onEnter() override;
    void onExit() override;
    void onResume() override;
    void update(float dt) override;
    void render(float alpha) override;

private:
    enum class Tool { Select, Place, Pan };
    // Stop (2.187): a stop of a route (platform, bubble, thorns); Radius (2.188): the handle of a reach (bomb, light…); Tip (2.188): a clock hand's tip
    enum class Drag { None, Move, Resize, BoxSelect, Pan, Create, Stop, Radius, Tip };
    enum class Modal { None, New, Settings, Events, Cinematics, Help, ConfirmQuit, PowerKeys, Publish, DeletedEnemies, LibInfo, World };
    enum class LeftTab { Explorer, History, Check };  // « Structure » (layers and objects), « Historique », « Vérifier »
    struct Issue {
        std::string text;
        std::string objectId;  // to select / frame ("" = level-wide)
        bool error = false;
    };

    // ---- document
    /// Reads the level into the shown tab (false, nothing changed, when it cannot be read).
    bool openLevel(const std::string& id);
    /// false (nothing changed, `newError_` or a message says why): the id typed is taken, or eight tabs are open.
    bool newLevel(const std::string& id, const std::string& name);
    /// `base`, or « base_2 »… : the id of no level and of no open tab (`number`: 1, 2…).
    std::string freeLevelId(const std::string& base, int* number = nullptr, int closingDoc = -1, bool skipAutosave = false) const;
    /// The empty level of an editor opened without one (written only once saved), under a free id.
    void newUntitled(int closingDoc = -1);  // closingDoc: a tab being closed, whose id is free again
    /// Keyboard and gamepad: the library's chosen item placed at the centre of the view (at its default size), selected.
    void placeAtViewCentre();
    // Entrée or the gamepad's A, on a row of the library: the object is placed at once. Not Espace (it pans the view,
    // and a row clicked earlier keeps the focus), not a click (the next click in the view places it).
    bool placeKeyPressed() const;
    /// The object `hit` added to the link being chosen (`pickTarget_`) of the selected object; the choice ends.
    bool linkPicked(const std::string& hit);
    bool keyUsed_ = false;  // this frame's Échap / B was the view's (a choice given up): no shortcut reads it again
    bool viewPans_ = true;  ///< this frame, the arrows and ZQSD held move the view (no button holds the keyboard)
    bool keyFocus_ = false;  ///< the focused button was reached with the keys (not left there by a hover of the mouse)
    const char* statusHelp_ = "";  ///< what the status bar says the keys and the mouse do, this frame
    bool viewKeys_ = false;  ///< the arrows and ZQSD move the view and take no button (the mouse over it, or Échap)
    void loadDocument(const LevelData& level, bool builtinSource);
    bool save();
    void autosave();
    void markChanged(const std::string& label);
    void applyJson(const Json& j);
    void rebuildPreview();
    /// 2.189: the library's pictures of the objects the game draws (no image of their own) asked for by the last frames,
    /// a few made each time (outside the drawing of a frame).
    void buildLibraryIcons();
    /// 2.189: the picture of palette entry `i` in the library and its card (`src`: its part of the texture): its own
    /// image (an animation strip's first frame), Nova for the start, else the object drawn by the game (null until made).
    TexturePtr libraryPicture(int i, Rect& src);
    /// 2.190: the picture of what an object or a library item is, whole in `box`: an enemy's portrait, a decor's sprite,
    /// else the library's picture (`palette` -1: of the library item of its type whose properties it has).
    void drawPicture(const std::string& type, const Json& props, int palette, const Rect& box, Color tint = Color::white());

public:
    /// Tests (2.189): palette entry `i` shows a picture in the library (its drawing by the game made when asked for).
    bool libraryPictureForTest(int i) {
        Rect src;
        if (libraryPicture(i, src)) return true;
        buildLibraryIcons();
        return libraryPicture(i, src) != nullptr;
    }

private:
    void testPlay(bool fromCamera);
    void testFrom(Vec2 feet);
    /// 2.184: the selection's menu at `at` (screen), `w` the world point of « Coller ici » / « Tester d'ici ».
    void openObjectMenu(Vec2 at, Vec2 w, bool keyboard);
    // 2.184: the worlds of the level (LevelEditorWorlds.cpp)
    int activeWorld() const;                       // the world under the view's centre, -1 without worlds
    bool inActiveWorld(const LevelObject& o) const;  // always true without worlds
    float worldTabsWidth() const;
    void drawWorldTabs(const Rect& r);
    void goToWorld(size_t i);
    void addWorld();
    bool resizeWorld(size_t i, float delta);
    void deleteWorld(size_t i);
    void modalWorld(const Rect& c);
    void drawWorldVeil(const WorldView& view, const Rect& vp);
    int worldEdit_ = -1;  // the world of the « Réglages du monde » window
    /// A row of the Structure list: its menu on a right click or the Menu key (the row's object selected first).
    void objectRowMenu(const LevelObject& o, const Rect& row);
    /// The first solid ground under `p` (p itself when there is none within 800 px or no preview).
    Vec2 groundBelow(Vec2 p) const;
    /// Campaign levels are read-only: a copy (new id) becomes an editable player level.
    void duplicateForEditing();
    void captureThumbnail();

    // ---- editing operations
    std::string createObject(const PaletteEntry& entry, const Rect& rect);
    /// The item chosen in the library (object, enemy or decor) at `world`; `dropped` (2.181, dragged from the
    /// library): a traced type gets its default size there too. false: nothing chosen.
    bool placeFromLibrary(Vec2 world, float grid, bool dropped);
    /// 2.190: what the library would place at `world` and where (its rect), for the placement and its ghost. false: nothing
    /// chosen.
    bool placement(Vec2 world, float grid, PaletteEntry& entry, Rect& at);
    void deleteSelection();
    void copySelection();
    void paste(Vec2 at);
    /// 2.189: copies of `objs` added under new ids, moved by `delta` (a copied group is a new group), and selected.
    void addCopies(std::vector<LevelObject> objs, Vec2 delta);
    void duplicateSelection();
    void rotateSelection(float degrees);
    void moveSelection(Vec2 delta);
    /// 0 left, 1 centre H, 2 right, 3 top, 4 centre V, 5 bottom, 6 spread H, 7 spread V.
    void alignSelection(int mode);
    void groupSelection(bool group);
    void expandToGroups();
    LevelObject* primary();
    std::string objectAt(Vec2 world) const;
    bool layerEditable(const std::string& layerId) const;
    float snapFor(const LevelObject& o) const;
    Vec2 snapPoint(Vec2 p, float grid) const;

    // ---- frame parts
    void handleViewport(const Rect& viewport);
    void handleShortcuts();
    void drawViewport(const Rect& viewport, float alpha);
    void drawOverlays(const Rect& viewport);
    void drawToolbar(const Rect& r, const std::vector<shell::Menu>& menus);
    void drawLeftPanel(const Rect& r);
    /// Layers as a tree with their objects (search, select, frame), and the active layer's settings.
    void drawExplorer(const Rect& r);
    void drawLayerSettings(const Rect& r);
    /// Right column: BIBLIOTHÈQUE and ENTITÉ, each folding.
    void drawRightPanel(const Rect& r);
    void drawLibrary(const Rect& r);
    /// Above the view: where the selection is (Niveau › calque › objet) and the overlays.
    void drawCanvasHeader(const Rect& r);
    /// Under the view, with 2 objects or more selected: one row each, and group actions.
    void drawSelectionTable(const Rect& r);
    void drawLinks(const Rect& viewport);
    void loadFavorites();
    void saveFavorites() const;
    // ---- live editing (collaborative projects)
    void updateLive(float dt);
    void applyRemote(const std::vector<Json>& ops);
    void restoreFromServer(const LiveSession::Rejection& r);
    /// Name of the member who holds `id` (selected by someone else), "" if free.
    std::string lockHolder(const std::string& id) const;
    /// A free object id; in live editing it carries a mark of this player, so two members
    /// never create the same id at the same time.
    std::string newObjectId() const;
    void drawPresence(const Rect& area);
    // Chat of the live project (LevelEditorChat.cpp): kept by the server, answers included.
    void updateChat();
    void loadChat(bool older);
    void sendChat();
    void drawChatToggle(const Rect& r);
    void drawChat();
    int chatUnread() const;
    void drawLiveOverlay(const Rect& viewport);
    void drawConflicts();
    void drawHistory(const Rect& r);
    void drawValidation(const Rect& r);
    void runChecks();
    void drawMinimap(const Rect& viewport);
    void drawReadOnlyBanner(const Rect& viewport);
    void drawProperties(const Rect& r);
    void drawStatus(const Rect& r);
    void drawModal();
    void modalNew(const Rect& r);
    void modalSettings(const Rect& r);
    void modalEvents(const Rect& r);
    void modalCinematics(const Rect& r);
    void modalHelp(const Rect& r);
    /// « Touches des pouvoirs » (2.31, LevelEditorPowerKeys.cpp): the key and gamepad button of
    /// each power of the level used with a key of its own (LevelData::powerKeys).
    void modalPowerKeys(const Rect& r);
    /// The objects of entities deleted by an administrator, removed once when the level was opened (its file
    /// saved without them): « N objets retirés : entité supprimée » (LevelEditorDeleted.cpp).
    void modalDeletedEnemies(const Rect& r);
    /// 2.183: a right click (or the Menu key) on an item of the library: what it is, its settings and an example of
    /// it in the campaign, to open (LevelEditorLibInfo.cpp).
    void openLibInfo(int palette, const std::string& enemy);
    void modalLibInfo(const Rect& r);
    std::vector<RemovedEnemyObject> removedObjects_;

    // ---- Horlogerie (simulation 23): « Aperçu du cycle » (LevelEditorCycle.cpp)
    /// Whether the level holds a clockwork object (the preview is offered then).
    bool levelHasClockwork() const;
    /// The time cursor: every clockwork object of the preview as it will be `cycleTime_` seconds after its zone woke
    /// (ClockworkEntity::preview); what a winding key drives, as if the key were struck then.
    void applyCyclePreview();
    void updateCycle(float dt);
    void drawCyclePanel(const Rect& viewport);
    bool drawArenaWaves(LevelObject& zone, float x, float& y, float w);
    bool drawLavaSpeeds(LevelObject& zone, float x, float& y, float w);  // 2.171.1: a rising lava's steps, a row each
    bool pickArenaWave(Vec2 world);   // a click of the view while picking a wave's enemies (true: taken)
    void drawArenaWaveTags(const WorldView& view);
    std::vector<std::string> arenaEnemiesLeft(const LevelObject& zone) const;
    void stepCycle(float seconds);
    void setCycleOpen(bool open);
    bool cycleOpen_ = false, cyclePlay_ = false;
    float cycleTime_ = 0.0f, cycleSpan_ = 10.0f;
    Rect cycleRect_;  // the panel drawn this frame (empty when none): the editor's messages stay off it

public:
    /// The cycle preview's panel in the view `vp`, clear of `avoid` (the map of the level): closed, one button
    /// (« Aperçu du cycle »); open, its title and time on a first row, then −1 s, −0,1 s, Lecture/Pause, +0,1 s,
    /// +1 s and the time slider. Every label measured to fit its box (tests/test_clockwork_editor.cpp).
    struct CyclePanelLayout {
        Rect panel, title, time, close, back1, back, play, fwd, fwd1, slider;
        float titleSize = 16, buttonSize = 15;
    };
    static CyclePanelLayout cyclePanelLayout(UIContext& ui, const Rect& vp, const Rect& avoid, bool open, bool playing);
    /// The library's categories (three rows of three) in `r`, and the top of the list under them.
    static std::vector<Rect> libraryCategoryRects(UIContext& ui, const Rect& r, float* listTop = nullptr);
    static const std::vector<std::string>& libraryCategoryLabels();
    /// 2.184: a new portal `o` (not yet in `objects`) linked both ways to the first portal still alone; its id, or "".
    static std::string linkPortalPair(std::vector<LevelObject>& objects, LevelObject& o);
    /// 2.184: the ids of an object-link property (« a, b@3-5 » → a, b).
    static std::vector<std::string> refIds(const std::string& list);
    /// Tests: the cycle preview from the outside.
    bool cycleOpen() const { return cycleOpen_; }
    float cycleTime() const { return cycleTime_; }
    void setCycleTime(float t) {
        cycleTime_ = t;
        applyCyclePreview();
    }
    GameWorld* previewWorld() { return world_.get(); }

public:
    /// Tests: the tabs and the files from the outside (LevelEditorFiles.cpp).
    bool openTab(const std::string& id, bool newTab) { return openInTab(id, newTab); }
    int tabCount() const { return static_cast<int>(docs_.size()); }
    int shownTab() const { return activeDoc_; }
    void showTab(int index) { switchDoc(index); }
    void closeTab(int index) { closeDoc(index); }
    const LevelData& shownLevel() const { return level_; }
    bool shownDirty() const { return dirty_; }
    const std::set<std::string>& shownSelection() const { return selection_; }
    bool questionOpen() const { return shell_.confirm.isOpen(); }
    /// Tests: `ids` selected and moved by `delta` (an edit, as a drag would make it).
    void moveForTest(const std::set<std::string>& ids, Vec2 delta) {
        selection_ = ids;
        moveSelection(delta);
        markChanged("Déplacer");
    }
    /// Tests (2.188): `id` alone selected and the view centred on it; where a point of the world stands on the screen.
    void selectForTest(const std::string& id) {
        selection_ = {id};
        if (const LevelObject* o = level_.findObject(id)) cam_.center = o->rect.center();
    }
    Vec2 screenOfForTest(Vec2 world) const { return cam_.view(viewport_).toScreen(world); }
    void trashForTest(const std::string& id) { trashLevel(id); }
    void restoreForTest(const std::string& file) { restoreFromTrash(file); }
    /// Tests (first use): the new-level dialog's « Créer » with that id and name; its error; the library's item chosen
    /// then placed as Entrée / A on its row does; the library's search.
    bool createForTest(const std::string& id, const std::string& name) { return newLevel(id, name); }
    const std::string& newErrorForTest() const { return newError_; }
    bool newDialogOpen() const { return modal_ == Modal::New; }
    void placeForTest(const std::string& type);
    void searchLibraryForTest(const std::string& text, int category) {
        librarySearch_ = text;
        libraryCategory_ = category;
    }
    /// The keys of the library's rows listed by the last frame (« p:<type>:<label> », « e:<enemy> », « d:<decor> »).
    const std::vector<std::string>& libraryRowsForTest() const { return libraryRows_; }
    Vec2 viewCentreForTest() const { return cam_.center; }
    void pickForTest(const std::string& key) { pickTarget_ = key; }
    bool pickingForTest() const { return !pickTarget_.empty(); }
    bool menuOpenForTest() const { return shell_.menuBar.isOpen(); }
    size_t historySizeForTest() const { return history_.size(); }
    bool placingForTest() const { return tool_ == Tool::Place; }
    void closeNowForTest(int index) { closeDocNow(index); }
    void novaForTest() { placeNova_ = true; }
    Rect viewportForTest() const { return viewport_; }
    bool viewKeysForTest() const { return viewKeys_; }
    bool novaPlacingForTest() const { return placeNova_; }
    const std::string& messageForTest() const { return message_; }
    bool explorerKeysForTest() const { return explorer_.ownsKeys(); }
    std::string statusHelpForTest() const { return statusHelp_; }
    bool viewPansForTest() const { return viewPans_; }  // (a key held is read from the system: no test can hold one)

public:
    /// Tests: the objects removed when the level was opened (empty: none), and that notice open.
    const std::vector<RemovedEnemyObject>& removedObjects() const { return removedObjects_; }
    bool deletedNoticeOpen() const { return modal_ == Modal::DeletedEnemies; }
    struct DeletedNoticeLayout {
        Rect title, text, list, ok;
        float titleSize = 28, textSize = 19, okSize = 20;
        std::vector<std::string> lines;  // one per object, as drawn
        float lineSize = 17;
    };
    /// The notice in its room `c`: its title, its text, the list of objects (elided to its width), « Compris ».
    static DeletedNoticeLayout deletedNoticeLayout(UIContext& ui, const Rect& c, const std::string& title, const std::string& text,
                                                   const std::vector<std::string>& lines);

private:
    // ---- the shell (docs/EDITORS.md « Interface des éditeurs »): LevelEditorFiles.cpp (tabs, explorer, files),
    // LevelEditorMenus.cpp (menu bar, toolbar, status bar)
    /// One open level (a tab). The shown tab's state lives in the members of the scene (level_, history_, cam_…);
    /// the others' here, kept whole while another one is shown.
    struct Doc {
        LevelData level;
        bool builtinSource = false, readOnly = false, dirty = false, autosaveAvailable = false, mounted = false;
        std::string readOnlySource, assetRoot, lastSaved, activeLayer = "gameplay";
        fs::path mountRoot;
        EditorHistory history{};
        std::set<std::string> selection, explorerOpen;
        EditorCamera cam;
        int groupCounter = 0;
    };
    static constexpr size_t kMaxDocs = 8;
    /// Several levels in tabs: not in a live project nor in a campaign revision (one document there).
    bool multiDoc() const { return liveProject_.empty() && !campaignMode_ && !retouche_; }
    void stashDoc();
    void restoreDoc(int index);
    void switchDoc(int index);
    /// The tab a level opens in: the shown one when it holds no change (and `newTab` is false), else a new one.
    bool takeSlot(bool newTab);
    /// Opens a level from the explorer (its tab when it is already open).
    bool openInTab(const std::string& id, bool newTab);
    int docOf(const std::string& levelId) const;
    const LevelData& docLevel(int index) const { return index == activeDoc_ ? level_ : docs_[static_cast<size_t>(index)].level; }
    bool docDirty(int index) const { return index == activeDoc_ ? dirty_ : docs_[static_cast<size_t>(index)].dirty; }
    /// Closes a tab, asked first when it holds changes (Enregistrer / Ne pas enregistrer / Annuler).
    void closeDoc(int index);
    void closeDocNow(int index);
    bool anyDirty() const;
    /// Saves every tab holding changes (the shown one with save()); false when one could not be.
    bool saveAll();
    void autosaveLevel(const LevelData& level) const;
    /// « Quitter l'éditeur »: asked first when a tab holds changes.
    void requestQuit();
    void leaveEditor();
    void openNewDialog();
    void focusExplorer();
    void cutSelection();
    void restoreAutosave();
    /// The menus (built each frame: every item calls the editor's own function, with its real shortcut).
    std::vector<shell::Menu> buildMenus();
    std::vector<shell::PaletteEntry> paletteFiles();
    void drawDocTabs(const Rect& r);
    void drawLeftColumn(const Rect& r);
    void drawFileExplorer(const Rect& r);
    void drawFilePreview(const Rect& r, const explorer::Item& item);
    void rebuildItems();
    void fileMenu(const explorer::Row& row, const explorer::Item* item, std::vector<shell::MenuItem>& menu);
    bool renameLevel(const std::string& id, const std::string& name);
    /// A copy of a level as the player's (new id, its thumbnail too): its id ("" when it failed).
    std::string duplicateLevelFile(const std::string& id);
    void trashLevel(const std::string& id);
    void restoreFromTrash(const std::string& file);
    void deleteFromTrash(const std::string& file);
    void showInFolder(const fs::path& folder);
    /// The small picture of a file (decoded off the main thread, kept; nullptr until it is there or when none).
    TexturePtr thumbnailOf(const fs::path& png);
    std::string keyText(Action a) const;
    /// Zoom and centre to see the whole level.
    void fitLevel();
    EditorShell shell_;
    shell::DocTabs docTabs_;
    shell::LayoutStore layout_{"levels"};
    explorer::View explorer_{"levels"};
    std::vector<explorer::Section> sections_;
    std::vector<explorer::Item> items_;
    bool itemsDirty_ = true;
    std::vector<Doc> docs_;
    int activeDoc_ = 0;
    fs::path mountRoot_;
    std::string revealedFile_;     // the explorer's item to show once its list is built again ("mine:<id>")
    std::string newFolderTarget_;  // « Nouveau niveau ici »: the folder of « Mes niveaux » the new level goes to
    bool layerSettingsOpen_ = false;  // « Calque actif » under the structure's tree
    UrlOpener opener_;
    struct Thumb {
        TexturePtr tex;
        std::future<SDL_Surface*> job;
        bool done = false;
    };
    std::map<std::string, Thumb> thumbs_;  // by file (UTF-8)
    std::map<std::string, std::future<int>> countJobs_;
    std::map<std::string, int> counts_;    // objects of a file (-1: unreadable)
    Vec2 lastMouseWorld_;

    std::string powerKeyCapture_;  // the power whose key (or button) is being captured
    bool powerKeyCapturePad_ = false;
    float powerKeyCaptureTimer_ = 0.0f;
    void flash(const std::string& msg, bool error = false);
    // ---- campaign revision (2.45, LevelEditorCampaign.cpp)
    /// The publish dialog: the campaign steps run on a copy of the level (off the main
    /// thread), then the required choice about the records, then the upload.
    void openPublish();
    void modalPublish(const Rect& r);
    void updatePublish();
    void sendPublish();
    /// 2.166: the times of the medals alone, published apart from the revisions (no new revision: same records, same TAS).
    void sendMedalTimes();
    struct CampaignEdit {
        int baseVersion = 0;
        std::string baseHash;
        int nextVersion = 0;     // from the server when the dialog opens
        int step = 0;            // 0 asking the server, 1 preparing, 2 ready, 3 sending, 4 published, 5 error
        int records = -1;        // -1 not chosen (required), 0 « Réinitialiser », 1 « Garder »
        std::string error;
        std::string publishedText;
        bool medalsSending = false;  // 2.166: « Publier ces temps » sent, answer awaited
        struct Prepared {
            LevelData level;
            CampaignPipelineReport report;
            std::string text;      // the file as it will be stored
            Json manifest;         // its --online-manifest entry
            std::string hash;      // its ranked fingerprint
        };
        std::future<std::optional<Prepared>> preparing;
        std::optional<Prepared> prepared;
    };
    std::unique_ptr<CampaignEdit> campaign_;
    bool campaignMode_ = false;
    // ---- touch-up of a room of L'Outremonde (2.228, LevelEditorRetouche.cpp)
    struct RetoucheEdit {
        LevelData room;       // as opened (outremonde::salleAEditer)
        bool sending = false;
        bool sent = false;    // the document as it is was received by the server
    };
    std::unique_ptr<RetoucheEdit> retouche_;
    /// Checks that every object is still in the room, then sends the touch-up (POST /outremonde/retouches).
    void sendRetouche();

    GameServices& g_;
    std::string requestedId_;
    LevelData level_;
    bool builtinSource_ = false;
    bool readOnly_ = false;
    std::string readOnlySource_;  // package id of an imported level being viewed
    std::string librarySearch_, outlinerSearch_;
    std::vector<Issue> issues_;
    bool checksDirty_ = true;
    bool minimapOn_ = true;
    Rect minimapRect_;
    Rect liveFeedRect_;  // the grouped notifications drawn this frame (empty when none)
    Rect bannerRect_;
    int groupCounter_ = 0;
    std::string assetRoot_;
    bool mounted_ = false;
    bool dirty_ = false;
    float autosaveTimer_ = 0.0f;
    std::string lastSaved_;
    EditorHistory history_;

    std::unique_ptr<GameWorld> world_;
    GameRenderer renderer_;
    bool previewDirty_ = true;
    float previewDelay_ = 0.0f;

    EditorCamera cam_;
    Rect viewport_;
    Tool tool_ = Tool::Select;
    int paletteIndex_ = -1;
    Vec2 rightDownAt_;
    bool rightClick_ = false;  // 2.182: the right button went down on the view and has not moved (a drag pans)
    bool placeNova_ = false;  // 2.182: « Tester › Depuis la vue… »: Nova follows the cursor until the click
    Vec2 novaFeet_;
    bool libDrag_ = false;
    int libInfoPalette_ = -1;   // the item of the library shown by « LibInfo » (a palette entry, or the enemy below)
    std::string libInfoEnemy_;
    struct Example {
        int levels = 0;  // campaign levels holding the type
        std::string level, object;  // the first one, and its object
    };
    std::map<std::string, Example> examples_;  // by type, « enemy:<id> » for an enemy (read once, off the main thread)
    std::future<std::map<std::string, Example>> examplesJob_;
    bool examplesRead_ = false;  // 2.181: an item of the library held by the mouse (let go over the view: placed there)
    std::string placeEnemy_;
    std::string placeDecor_;
    Drag drag_ = Drag::None;
    Vec2 dragStartWorld_, dragStartScreen_;
    Vec2 dragAccum_;
    int resizeHandle_ = -1;
    std::map<int, TexturePtr> libIcons_;  // 2.189: palette entry → its picture drawn by the game (null: none could be)
    std::set<int> libIconsWanted_;
    std::set<std::string> dragSelection_;  // what was selected before an Alt+drag copied it
    bool dragCopied_ = false;  // 2.189: Alt+drag: the selection was copied at the first step, the copies move
    std::vector<std::pair<Vec2, Vec2>> guides_;  // 2.189: the alignment guides of the move (world segments)
    bool handleHover_ = false;  // 2.188: the mouse over an orange handle of the selection (the bar's hint)
    int dragStop_ = -1;  // 2.187: the stop dragged (1: dx / dy, 2…: the points of `path`)
    Rect resizeStart_;
    std::set<std::string> selection_;
    std::string hovered_;
    std::string hoverShown_;  // 2.184: the object the cursor rests on, and for how long (its bubble after 0.45 s)
    float hoverTime_ = 0.0f;
    std::string activeLayer_ = "gameplay";
    bool gridOn_ = true;   // grid drawn
    bool snapOn_ = true;   // "Aimanter": positions on the grid
    int gridIndex_ = 1;    // 8, 16, 32
    bool overlayLinks_ = true, overlayZones_ = true, overlayCollisions_ = false;
    bool libraryOpen_ = true, entityOpen_ = true;
    std::set<std::string> explorerOpen_;  // expanded layers ("type:<type>" when grouped by type)
    int explorerGroup_ = 0;               // 0 by layer, 1 by type
    std::set<std::string> favorites_;     // library items marked as favorites (editor/favorites.json)
    std::vector<std::string> libraryRows_;  // tests: the items listed by the last frame
    std::string revealedItem_;            // the library item whose folder was opened when it was chosen (ui/widgets/FolderList.h)
    std::unique_ptr<LiveSession> live_;
    std::string liveProject_, liveRole_;
    Json liveSynced_;                     // the document as the room knows it (plus my sent edits)
    bool liveLoaded_ = false, liveDirty_ = false;
    std::string followId_;                // member whose view I follow
    std::string lastEditLabel_;
    std::vector<LiveSession::Rejection> conflicts_;
    /// Grouped notifications of the others' activity: one line per arrival or departure, and
    /// one line per member for their edits of the last seconds (the count grows).
    struct LiveFeedEntry {
        LiveSession::Event::Kind kind = LiveSession::Event::Kind::Edits;
        std::string id, name;
        Color color = Color::white();
        int count = 0;
        float time = 0.0f;
    };
    std::vector<LiveFeedEntry> liveFeed_;
    bool chatOpen_ = false, chatLoaded_ = false, chatLoading_ = false, chatSending_ = false, chatMore_ = false, chatStick_ = true;
    Rect chatRect_;                       // the chat panel this frame (empty when closed)
    Json chatMessages_ = Json::array();   // oldest first
    int64_t chatLastId_ = 0, chatSeenId_ = 0;
    std::string chatDraft_, chatError_;
    Json chatReplyTo_;                    // the message being answered (null: none)
    bool kicked_ = false;                 // no longer a member: back to the main menu
    std::shared_ptr<int> life_ = std::make_shared<int>(0);  // answers arriving after the editor closed are dropped
    std::unique_ptr<class OnlineUi> liveUi_;
    std::vector<LevelObject> clipboard_;
    LeftTab leftTab_ = LeftTab::Explorer;
    int libraryCategory_ = 0;
    std::string pickTarget_;  // property key waiting for an object pick
    // 2.162.1 (LevelEditorWaves.cpp): an arena's waves chosen in the view.
    int pickWave_ = -1;            // the wave whose enemies are being clicked (its arena: pickWaveZone_), -1: none
    std::string pickWaveZone_;
    std::string hoverWaveEnemy_;   // the enemy whose chip is under the pointer (lit in the view)
    float lavaSpeedsH_ = 0.0f;     // the height of the rising lava's steps (last frame)
    float arenaWavesH_ = 0.0f;     // the height of the waves' editor (last frame: the inspector's scroll)
    PropertyEditor props_;
    Modal modal_ = Modal::None;
    float settingsContentH_ = 0.0f;  // height of the settings' content (last frame)
    Rect modalRect_;  // last dialog drawn (editor messages are placed outside it)
    int selectedEvent_ = 0;
    int cinematicTab_ = 0;
    int selectedStep_ = 0;
    std::string newId_, newName_, newError_;
    bool newFocus_ = false;  // the dialog just opened: its name field is typed in at once
    std::string message_;
    bool messageError_ = false;
    float messageTimer_ = 0.0f;
    float time_ = 0.0f;
    bool autosaveAvailable_ = false;
};

}  // namespace cosmic
