#pragma once

#include <future>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "editors/shared/EditorHistory.h"
#include "game/online/LiveSession.h"
#include "editors/shared/PropertyEditor.h"
#include "engine/core/Scene.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/CampaignPipeline.h"
#include "game/enemies/DeletedEnemies.h"
#include "game/levels/LevelData.h"

namespace cosmic {

class GameServices;
class UIContext;

/// Integrated level editor: layered object placement with snapping, selection,
/// move / resize / rotate, copy-paste, undo / redo, asset library, property panel,
/// layers, events, cinematics, level settings, instant test play and autosave.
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
    bool openHelpOnEnter = false;  // automated screenshots (--editor-help)
    ~LevelEditorScene() override;

    void onEnter() override;
    void onExit() override;
    void onResume() override;
    void update(float dt) override;
    void render(float alpha) override;

private:
    enum class Tool { Select, Place, Pan };
    enum class Drag { None, Move, Resize, BoxSelect, Pan, Create };
    enum class Modal { None, Open, New, Settings, Events, Cinematics, Help, ConfirmQuit, PowerKeys, Publish, DeletedEnemies };
    enum class LeftTab { Explorer, History, Check };
    enum class Menu { None, File, Test };
    struct Issue {
        std::string text;
        std::string objectId;  // to select / frame ("" = level-wide)
        bool error = false;
    };

    // ---- document
    void openLevel(const std::string& id);
    void newLevel(const std::string& id, const std::string& name);
    void loadDocument(const LevelData& level, bool builtinSource);
    bool save();
    void autosave();
    void markChanged(const std::string& label);
    void applyJson(const Json& j);
    void rebuildPreview();
    void testPlay(bool fromCamera);
    void testFrom(Vec2 feet);
    /// Campaign levels are read-only: a copy (new id) becomes an editable player level.
    void duplicateForEditing();
    void captureThumbnail();

    // ---- editing operations
    std::string createObject(const PaletteEntry& entry, const Rect& rect);
    void deleteSelection();
    void copySelection();
    void paste(Vec2 at);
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
    void drawToolbar(const Rect& r);
    void drawMenus();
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
    void modalOpen(const Rect& r);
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
    std::vector<RemovedEnemyObject> removedObjects_;

    // ---- Horlogerie (simulation 23): « Aperçu du cycle » (LevelEditorCycle.cpp)
    /// Whether the level holds a clockwork object (the preview is offered then).
    bool levelHasClockwork() const;
    /// The time cursor: every clockwork object of the preview as it will be `cycleTime_` seconds after its zone woke
    /// (ClockworkEntity::preview); what a winding key drives, as if the key were struck then.
    void applyCyclePreview();
    void updateCycle(float dt);
    void drawCyclePanel(const Rect& viewport);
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
    /// Tests: the cycle preview from the outside.
    bool cycleOpen() const { return cycleOpen_; }
    float cycleTime() const { return cycleTime_; }
    void setCycleTime(float t) {
        cycleTime_ = t;
        applyCyclePreview();
    }
    GameWorld* previewWorld() { return world_.get(); }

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
    struct CampaignEdit {
        int baseVersion = 0;
        std::string baseHash;
        int nextVersion = 0;     // from the server when the dialog opens
        int step = 0;            // 0 asking the server, 1 preparing, 2 ready, 3 sending, 4 published, 5 error
        int records = -1;        // -1 not chosen (required), 0 « Réinitialiser », 1 « Garder »
        std::string error;
        std::string publishedText;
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
    std::string placeEnemy_;
    std::string placeDecor_;
    Drag drag_ = Drag::None;
    Vec2 dragStartWorld_, dragStartScreen_;
    Vec2 dragAccum_;
    int resizeHandle_ = -1;
    Rect resizeStart_;
    std::set<std::string> selection_;
    std::string hovered_;
    std::string activeLayer_ = "gameplay";
    bool gridOn_ = true;   // grid drawn
    bool snapOn_ = true;   // "Aimanter": positions on the grid
    int gridIndex_ = 1;    // 8, 16, 32
    bool overlayLinks_ = true, overlayZones_ = true, overlayCollisions_ = false;
    Menu menu_ = Menu::None;
    Rect menuAnchor_;
    bool libraryOpen_ = true, entityOpen_ = true;
    std::set<std::string> explorerOpen_;  // expanded layers ("type:<type>" when grouped by type)
    int explorerGroup_ = 0;               // 0 by layer, 1 by type
    std::set<std::string> favorites_;     // library items marked as favorites (editor/favorites.json)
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
    PropertyEditor props_;
    Modal modal_ = Modal::None;
    float settingsContentH_ = 0.0f;  // height of the settings' content (last frame)
    Rect modalRect_;  // last dialog drawn (editor messages are placed outside it)
    int selectedEvent_ = 0;
    int cinematicTab_ = 0;
    int selectedStep_ = 0;
    std::string newId_, newName_;
    std::string message_;
    bool messageError_ = false;
    float messageTimer_ = 0.0f;
    float time_ = 0.0f;
    bool autosaveAvailable_ = false;
};

}  // namespace cosmic
