#pragma once

#include <functional>
#include <future>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "editors/enemy_editor/EnemyEditAccess.h"
#include "editors/shared/EditorExplorer.h"
#include "editors/shared/EditorHistory.h"
#include "editors/shared/EditorShell.h"
#include "engine/animation/Animation.h"
#include "engine/core/Scene.h"
#include "engine/core/UrlOpener.h"
#include "engine/rendering/Text.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/enemies/EnemyPackage.h"
#include "game/enemies/HitParts.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/online/EnemyPublication.h"
#include "game/powers/PowerKeys.h"
#include "ui/widgets/HitPartsView.h"

namespace cosmic {

class GameServices;
class UIContext;

/// Visual enemy editor: create and tune enemies without code (appearance,
/// animations, stats, behaviours, attacks, powers, resistances, rewards, boss phases),
/// with an animated preview and a live test arena. The native entities (the campaign's) are
/// read-only there (2.45, EnemyEditAccess): « Dupliquer pour modifier » makes the player's copy.
/// In ADMINISTRATION › Ennemis (`admin`), one native's definition is edited and published online
/// with the campaign levels that use it (EnemyEditorPublish.cpp).
///
/// The editors' shell (editors/shared/EditorShell.h, docs/EDITORS.md « Éditeur d'ennemis »): a menu bar
/// (EnemyEditorMenus.cpp), the entities open in tabs, each keeping its whole state, and an explorer of the
/// entities (« Mes entités » in the player's folders, « Natives » by family, « Récents ») with the card of the
/// one selected (EnemyEditorFiles.cpp), resizable panels and a status bar. The administration keeps one entity.
class EnemyEditorScene : public Scene {
public:
    explicit EnemyEditorScene(GameServices& g, std::string startId = {}, int startTab = 0, bool admin = false, int adminBase = 0)
        : g_(g), startId_(std::move(startId)), tab_(startTab), admin_(admin), adminBase_(adminBase) {}
    void onEnter() override;
    void onExit() override;
    void update(float dt) override;
    void fixedUpdate(float dt) override;
    void render(float alpha) override;
    /// A .png dropped on the window while « <dev> » shows the sheet: it replaces it (checked first).
    void handleEvent(const SDL_Event& e) override;

    /// What Boss › Parties drew last (tests: nothing overlaps, every text holds in its place).
    struct PartsLayout {
        struct Text {
            std::string text;
            Rect r;
            float px = 0.0f;  // its size on the screen
            FontFace face = FontFace::Body;
        };
        std::vector<Text> texts;  // the texts drawn by the panel itself
        std::vector<Rect> boxes;  // every element, in order (widgets, stage, legend cells, texts)
        bool editable = false;    // its rules can be changed (a native, the administration)
        int parts = 0;            // the parts of the sheet shown
    };
    const PartsLayout& partsLayout() const { return partsLayout_; }

    // « <dev> » (EnemyEditorDev.cpp): enemy.json (0) and animation.json (1) as text, checked live with the real
    // rules; « Appliquer » loads them into the editor; the sheet (sprite.png) shown, replaced, exported, retouched.
    // Tests drive it through these.
    std::string devText(int file);
    void devEdit(int file, const std::string& text);
    std::vector<EnemyProblem> devProblems(int file);
    bool devApply(std::string* error = nullptr);
    void devRevert();
    bool devReplaceSheet(const std::string& png, std::string* error = nullptr);
    const EnemyDefinition& working() const { return work_; }
    /// The test arena's world (tests: « Tester : <attaque> » plays the attack there, its shots included).
    const GameWorld* arenaWorld() const { return arena_.get(); }
    /// « <dev> » in its room: the file tabs, then a JSON file (its code, its problems, « Appliquer » and « Annuler les
    /// modifications ») or the sheet (its buttons, its tools when it may be retouched, the sheet, a message).
    struct DevLayout {
        Rect files, code, problems, status, apply, revert;
        Rect replace, exportPng, zoomOut, zoomIn, fit, sheet, message;
        std::vector<Rect> tools;  // Crayon, Gomme, Pipette, the colour, Annuler (when it may be retouched)
        float buttonSize = 15, toolSize = 14;
        size_t problemRows = 0;
    };
    static DevLayout devLayout(UIContext& ui, const Rect& r, int file, size_t problems, bool retouch);

    /// The panels and the editor's own texts as drawn last (tests: nothing overlaps, everything inside the window).
    struct ShellLayout {
        Rect bar, menus, tabs, left, explorer, info, center, banner, preview, previewStage, previewControls, arenaBar, arena, props, status;
        std::vector<Rect> barButtons;    // the top bar's buttons (and its quick tools)
        std::vector<Rect> arenaButtons;  // the arena's bar
        std::vector<Rect> infoLines;     // the card's picture and its lines
        struct Text {
            std::string text;
            Rect r;
            float px = 0.0f;
            FontFace face = FontFace::Body;
            bool verbatim = false;  // the player's own words
        };
        std::vector<Text> texts;  // drawn by the editor itself (the card, the empty view, the bars' labels)
    };
    const ShellLayout& shellLayout() const { return shellLayout_; }
    /// The arena's bar: its four controls in one row when they fit `w` (pixels), else two; `height` the room they take.
    static std::vector<Rect> arenaBarLayout(UIContext& ui, float x, float y, float w, float& height);

    // ---- the entities open in tabs (EnemyEditorFiles.cpp); tests drive them through these
    /// Opens the entity `id`: its tab when it is open; else in the tab shown when it holds no change (and `newTab` is
    /// false), else in a new tab (8 at most). `reveal`: shown in the explorer (opened from elsewhere than it).
    bool openEntity(const std::string& id, bool newTab, bool reveal = true);
    int docCount() const { return static_cast<int>(docs_.size()); }
    int activeDoc() const { return activeDoc_; }
    std::string docId(int k) const;
    bool docDirty(int k) const;
    void switchDoc(int k);
    /// Closes tab `k`, asking first (« Enregistrer », « Ne pas enregistrer », « Annuler ») when it has changes.
    void closeDoc(int k);
    /// The answers of that question.
    void saveAndClose(const std::string& id);
    void discardAndClose(const std::string& id);
    bool anyDirty() const;
    /// The fps of the clip shown, changed as the « Images / s » slider does (tests: an animation edit in a tab).
    void setPreviewFps(float fps);
    float previewFps() const;
    EditorShell& editorShell() { return shell_; }
    const std::vector<explorer::Item>& explorerItems() const { return items_; }
    /// The explorer's « Renommer » (the name shown, written at once; an open tab takes it without its other changes
    /// being saved), « Supprimer… » (asked first) and what its « Supprimer » does.
    bool renameEntity(const std::string& id, const std::string& name);
    void askDelete(const std::string& id);
    void deleteEntityNow(const std::string& id);

private:
    struct Dev;
    std::shared_ptr<Dev> dev_;  // created when the tab is first shown
    Dev& dev();
    void drawDev(const Rect& r);
    /// The sheet replaced or retouched in « <dev> », written with the animation when it is saved (its own file,
    /// named after its SHA-256, the animation pointing at it). False when it cannot be written.
    bool devWriteSheet();
    void select(const std::string& id);
    /// « Nouvelle entité » (`folder`: one of the player's folders of « Mes entités », "" its root), or « Dupliquer »
    /// the entity shown: written at once, opened.
    void newEnemy(bool duplicate, const std::string& folder = {});
    void saveEnemy();
    void resetArena();
    void changed();
    void loadAnimation();
    /// Writes the edited clip timings to the user folder; a native animation is never
    /// replaced: the enemy gets its own copy ("animations/user/<id>.json").
    bool saveAnimation();
    /// Unsaved timing edits live in the shared animation cache: reload it from disk.
    void discardAnimationEdits();
    /// The selected enemy is a native (campaign) entity.
    bool editingNative() const;
    /// What can be changed on the selected entity (read-only native, admin publication…).
    EnemyEditAccess access() const;
    /// « Dupliquer pour modifier »: the player's own copy of the selected entity, selected.
    void duplicateToEdit();
    /// The player's copy of `id` (its working definition when it is open), written and opened.
    void duplicateEntity(const std::string& id);
    void quit();
    /// Leaves the editor (`go`), asking first when an entity has changes not saved.
    void leave(std::function<void()> go);

    // ---- the shell (EnemyEditorMenus.cpp)
    std::vector<shell::Menu> buildMenus();
    std::vector<shell::PaletteEntry> paletteEntries();
    void drawTopBar(const Rect& r, const std::vector<shell::Menu>& menus, bool back);
    void drawDocTabs(const Rect& r);
    void drawStatus(const Rect& r);
    void drawEmpty(const Rect& center, const Rect& props);
    void drawToast(const Rect& over);
    /// Ctrl+S: Boss › Parties' rules, « Publier… » or « Enregistrer » (the one that applies).
    void saveMain();
    void undo();
    void redo();
    void showShortcuts();
    void setTab(int tab, bool parts = false);
    void testAttack();
    bool hasDoc() const { return !selectedId_.empty(); }
    bool multiDoc() const { return !admin_; }

    // ---- documents and explorer (EnemyEditorFiles.cpp)
    /// An entity open in a tab, while another one is shown (the one shown lives in the editor's own members).
    struct Doc {
        Doc() = default;  // not an aggregate: `Doc{}` would copy-list-initialize the history's explicit constructor
        std::string id;
        EnemyDefinition work;
        bool dirty = false;
        EditorHistory history;
        AnimationSetPtr anim;
        bool animDirty = false;
        bool animInCache = false;  // its timings were changed in the shared animation cache: put back there when shown
        std::string animPath;
        fs::path animMount;
        int previewClip = 0;
        bool previewPlaying = true;
        float previewSpeed = 1.0f;
        int tab = 0;
        bool bossParts = false;
        int selectedAttack = 0, selectedPhase = 0;
        std::shared_ptr<Dev> dev;
        std::string lastSaved;
    };
    static constexpr size_t kMaxDocs = 8;
    void stashDoc();
    void restoreDoc(int k);
    void closeDocNow(int k);
    /// No entity open any more (the last tab closed).
    void clearDoc();
    int docOf(const std::string& id) const;
    std::string docName(int k) const;
    const EnemyDefinition* docDefinition(const std::string& id) const;
    void saveAll();
    void rebuildItems();
    std::vector<explorer::Section> sections() const;
    void drawLeftColumn(const Rect& r);
    void drawExplorer(const Rect& r);
    void drawInfo(const Rect& r);
    void explorerMenu(const explorer::Row& row, const explorer::Item* item, std::vector<shell::MenuItem>& menu);
    void exportEntity(const std::string& id);
    void updateExport();
    fs::path folderOf(const std::string& id) const;
    void showInFolder(const fs::path& folder);
    void focusExplorer();
    /// The first frame of its animation (its idle clip, else its first row) on its sheet: `src` set to it.
    TexturePtr firstFrame(const EnemyDefinition& d, Rect& src);
    /// The animation `animPath_` as the shared cache has it (its mount pushed around the call).
    AnimationSetPtr cachedAnimation();
    /// When the file of the entity shown was last written ("" : unknown).
    std::string savedAt(const std::string& id) const;

    // ADMINISTRATION › Ennemis (EnemyEditorPublish.cpp): the native's definition published
    // online with the campaign levels that use it, each with its choice about the records.
    struct Publish {
        int step = 0;  // 0 asking the server, 1 preparing the levels, 2 the levels and their choice,
                       // 3 confirmation, 4 sending, 5 published (the server's answer), 6 error
        int revision = 0;        // the new revision (the server's next number)
        std::string definition;  // the definition file exactly as it is sent
        std::future<EnemyPublicationPlan> preparing;
        std::vector<EnemyPublicationLevel> levels;
        std::vector<char> reset;  // per level: 1 « Réinitialiser les records » (new boards), 0 keep them
        bool pending = false;     // the revision is in the content while it is prepared
        std::string error;
        Json result;  // the server's answer
    };
    void openPublish();
    void updatePublish();
    void sendPublish();
    void closePublish();
    void drawPublish();
    void drawAdminPanel(const Rect& r);

    void drawPreview(const Rect& r);
    void drawArena(const Rect& bar, const Rect& r, float alpha);
    void drawProperties(const Rect& r);
    void tabGeneral(float x, float& y, float w);
    void tabBehaviour(float x, float& y, float w);
    void tabAttacks(float x, float& y, float w);
    void tabPowers(float x, float& y, float w);
    void tabResistances(float x, float& y, float w);
    void tabRewards(float x, float& y, float w);
    bool eggFields(float x, float& y, float w);  // 2.107: « L'œuf » (EnemyEgg)
    /// 2.109: every opt-in mechanic (the egg, the rage, the fuse, the bounce…), at the end of the « IA » tab
    /// (EnemyEditorMechanics.cpp): each a toggle, its settings shown when it is on.
    bool mechanicsFields(float x, float& y, float w);
    void tabBoss(float x, float& y, float w);
    // 2.76.2 (EnemyEditorParts.cpp): the hit parts of a boss on its sprite (the pose and the frame chosen) and
    // their rules — role, damage multiplier, the attacks during which a part also hurts. Read-only but on a
    // native in the administration, where they are written into data/enemies/<id>.json.
    bool hasHitParts() const;
    void tabParts(float x, float& y, float w);
    void loadParts();
    void saveParts();
    std::vector<std::string> clipNames() const;
    void flash(const std::string& m, bool error = false);

    GameServices& g_;
    EnemyDefinition work_;
    std::string selectedId_;
    bool dirty_ = false;
    EditorHistory history_;
    AnimationSetPtr anim_;
    Animator previewAnim_;
    int previewClip_ = 0;
    bool previewPlaying_ = true;
    float previewSpeed_ = 1.0f;
    bool showRanges_ = true;
    bool animDirty_ = false;
    std::string animPath_;
    fs::path animMount_;

    std::unique_ptr<GameWorld> arena_;
    PowerKeyMap arenaKeys_;  // the arena's powers on their suggested keys (2.31)
    GameRenderer arenaRenderer_;
    bool arenaDirty_ = true;
    bool controlPlayer_ = false;
    bool releasedByBack_ = false;  // Échap gave the input back this frame: it does not also quit
    bool godMode_ = true;
    Rect arenaRect_;
    std::string startId_;  // enemy shown first (command line, links)
    float scrollTo_ = -1.0f;  // properties scroll asked from the command line (unscaled px)
    int tab_ = 0;
    int selectedAttack_ = 0;
    int selectedPhase_ = 0;
    float time_ = 0.0f;
    std::string message_;
    bool messageError_ = false;
    float messageTimer_ = 0.0f;
    float respawnTimer_ = 0.0f;
    // ADMINISTRATION › Ennemis
    bool admin_ = false;
    int adminBase_ = 0;           // the revision online the edit starts from (0: the game's own definition)
    bool adminMissing_ = false;   // that revision is not in this game: nothing can be published
    bool confirmQuit_ = false;    // « Retour » with changes not published: asked again
    std::unique_ptr<Publish> publish_;
    // Boss › Parties (2.76.2)
    bool bossParts_ = false;      // the Boss tab shows its hit parts (else its phases)
    std::string partsFor_;        // the enemy partsWork_ was read for
    PartRules partsWork_;         // its rules as edited
    bool partsDirty_ = false;     // changed, not written yet
    int partsSheet_ = 0, partsPose_ = 0;
    HitStage partsStage_;         // 2.77.1: its clock (pause, frame by frame), zoom, pan, the tooltip of a part
    std::string partsChosen_;     // the part whose rules are shown
    float contentH_ = 0.0f;       // the height of the tab drawn last (its scroll)
    PartsLayout partsLayout_;
    // The shell (docs/EDITORS.md « Éditeur d'ennemis »)
    EditorShell shell_;
    shell::DocTabs docTabs_;
    shell::LayoutStore layout_{"enemies"};
    explorer::View explorer_{"enemies"};
    std::vector<explorer::Item> items_;
    std::vector<Doc> docs_;   // the tabs (the one shown: its state in the members above)
    int activeDoc_ = 0;
    std::string lastSaved_;   // when the entity shown was last written (FileUtil::nowString form)
    std::string infoId_;      // the entity the card shows (the explorer's selection; "": the one shown)
    std::string revealId_;    // shown in the explorer at its next frame
    std::string stampId_, stamp_;  // the card's « Modifiée le » and the entity it was read for
    float stampTime_ = 0.0f;
    UrlOpener opener_;
    std::future<EnemyExport> exporting_;
    ShellLayout shellLayout_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
};

}  // namespace cosmic
