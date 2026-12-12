#pragma once
// ADMINISTRATION › Ennemis (2.45, docs/online/ENEMY_REVISIONS.md): the native entities of the game
// with their definition online (the game's own, or a revision an administrator published: who,
// when). « Modifier » opens the enemy editor on one of them in its administration mode, where the
// definition is edited and published as a new revision with the campaign levels that use it
// (each with its choice about the records); « Historique » lists its revisions. The server checks
// the role on every request. The list is filed in folders by category (each family, « Boss »: ui/widgets/FolderList.h),
// each opened or closed by its header, kept between sessions.
//
// Entities made by an administrator (docs/ENEMY_FORMAT.md): « Créer nouveau » (a minimal entity on an
// animation of the game, then its editor), « Dupliquer » (any entity, with its own copy of its animation and
// sheet), « Importer… » (a .cenemy package, its three files dropped or chosen one at a time into their slots, a
// folder holding them, or a definition pasted), « Exporter » (a .cenemy and a folder of its three files, in the
// exports folder). Each is checked with every rule of the format, published online first
// (POST /admin/enemies), then downloaded by every game. Selecting an entity shows its code on the right (its
// definition, its animation: copied with « Copier » or a selection and Ctrl+C; an entity made online:
// « Modifier le code », « Appliquer » publishes it once the real parser and every rule accept it).

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/core/UrlOpener.h"
#include "game/enemies/EnemyPackage.h"
#include "game/online/OnlineTypes.h"
#include "ui/widgets/CodeView.h"

namespace cosmic {

class GameServices;
class UIContext;

class AdminEnemies {
public:
    AdminEnemies(GameServices& g, std::function<void(const std::string&, bool)> say, std::function<bool(const ApiResult&)> lostRole);
    ~AdminEnemies();

    /// The tab is shown: the list is read (again with `force`).
    void enter(bool force = false);
    /// 2.63: that entity's history shown (« Fiche » of an enemy in ADMINISTRATION › Assets).
    void show(const std::string& id);
    void draw(const Rect& inner);
    /// An entity selected: its code shown on the right (its history read).
    void select(const std::string& id);
    /// A window is open (creation, import, export, a refusal): drawn by drawModal over the screen.
    bool modal() const;
    void drawModal();
    /// Échap belongs to the code being edited.
    bool capturesBack() const;
    /// A file or a folder dropped on the window: « Importer… » opens (or is fed): a .cenemy is read at once, a
    /// .json or a .png goes to its slot, a folder gives its files.
    void dropFile(const std::string& path);
    /// Why « Supprimer… » is greyed (a native, offline), over everything, when it is pointed at or focused.
    void drawTooltip();
    /// Files are dragged over the window (SDL_EVENT_DROP_BEGIN / POSITION … COMPLETE): the drop zone lit.
    void dragOver(bool on) { dragging_ = on; }
    /// Tests: « Importer… »'s step (-1: closed), its slots, its message.
    int importStep() const;
    const EnemySlots* importSlots() const;
    std::string importMessage() const;

    // ------------------------------------------------------------------ layouts (measured; tests)
    struct TopBar {
        std::vector<Rect> buttons;  // Créer nouveau, Dupliquer, Importer…, Exporter, Supprimer…, Actualiser
        std::vector<std::string> labels;
        float fontSize = 16;
    };
    static TopBar topBar(UIContext& ui, const Rect& inner);
    struct CodePanel {
        Rect title, pill, tabs, actions, note, code, problems;
        std::vector<Rect> buttons;
        std::vector<std::string> labels;
        float titleSize = 21, pillSize = 13, buttonSize = 15, noteSize = 14;
        std::string titleShown, noteShown;
        std::vector<std::string> problemLines;  // as drawn
        float problemSize = 14;
    };
    /// `labels`: the buttons of its row (Copier, Modifier le code / Appliquer, Annuler); `note`: under them.
    static CodePanel codePanel(UIContext& ui, const Rect& r, const std::string& title, const std::string& pill, const std::vector<std::string>& labels,
                               const std::string& note, const std::vector<std::string>& problems);
    struct Dialog {
        Rect panel, title;
        std::vector<Rect> rows;  // the elements, one after the other
        std::vector<Rect> buttons;
        float titleSize = 24;
    };
    /// A window `w` × `h` (at most the screen), its title, rows of the given heights, a row of buttons.
    static Dialog dialog(UIContext& ui, float w, const std::string& title, const std::vector<float>& rowHeights, const std::vector<std::string>& buttons);
    /// « Nouvelle entité »: its name, its id, the animations to start with and their preview, a message.
    struct CreateLayout {
        Dialog d;
        Rect nameLabel, nameField, idLabel, idField, animLabel, list, preview, message;
    };
    static CreateLayout createLayout(UIContext& ui, const std::string& message);
    /// « Importer une entité »: step 0 its drop zone, its three slots (enemy.json, animation.json, sprite.png: a
    /// title, a status of two lines, « Choisir… » and « Retirer »), its sources; step 1 its preview (animation,
    /// numbers and attacks), its problems, its id taken (renamed or replaced), a message.
    struct ImportLayout {
        Dialog d;
        Rect intro, message;
        std::vector<Rect> sources;
        float sourceSize = 16;
        Rect drop, dropLine, dropSub;
        float dropSize = 17, dropSubSize = 14;
        std::vector<Rect> slots, slotTitle, slotName, slotState, slotChoose, slotClear;
        float slotButtonSize = 15;
        Rect source, preview, clipPrev, clipName, clipNext, stats, problems, conflictText, renameField, replace;
        std::vector<std::string> problemLines;
        float problemSize = 14;
    };
    static ImportLayout importLayout(UIContext& ui, int step, const std::vector<std::string>& problems, bool conflict, const std::string& message);
    /// « Entité exportée » (or a refusal): what happened, where (the package, the folder of its three files: each
    /// row its kind, its path and « Copier »), what its import would refuse; « Ouvrir le dossier » with a folder.
    struct ExportLayout {
        Dialog d;
        Rect head, warnings;
        std::vector<Rect> pathKind, pathBox, pathCopy;
        float kindSize = 15, copySize = 15;
    };
    static ExportLayout exportLayout(UIContext& ui, const std::string& head, const std::vector<std::string>& paths, size_t warnings, bool folder);
    /// « Supprimer l'entité » (AdminEnemiesDelete.cpp): what deleting does, where it is used (one row per level,
    /// scrolled), its id typed to confirm, a message.
    struct DeleteLayout {
        Dialog d;
        Rect intro, list, confirmLabel, confirmField, message;
        float rowH = 26, confirmSize = 15;
    };
    static DeleteLayout deleteLayout(UIContext& ui, const std::string& title, const std::string& intro, size_t rows, const std::string& confirm,
                                     const std::string& message);
    /// The tooltip of a greyed button: its text wrapped under (or over) `anchor`, inside the screen.
    struct Tooltip {
        Rect box, text;
        float size = 14;
    };
    static Tooltip tooltipLayout(UIContext& ui, const Rect& anchor, const std::string& text);

private:
    struct Created;
    struct Import;
    struct Export;
    struct Deletion;
    void load();
    void loadHistory(const std::string& id);
    void edit(const std::string& id);
    /// The server's row of an entity (nullptr: none, the game's own definition of a native).
    const Json* serverRow(const std::string& id) const;
    /// The entities listed: the natives, then those made online (the server's list and this game's).
    std::vector<std::string> listed() const;
    /// The folder of an entity in the list (its family, « Boss », not downloaded yet: ui/widgets/FolderList.h).
    std::string folderOf(const std::string& id) const;
    /// An id is taken: a native, an entity made online (here or on the server), one of the player's.
    bool taken(const std::string& id) const;
    int currentRevision(const std::string& id) const;
    void drawTop(const Rect& r);
    void drawList(const Rect& r);
    void drawSide(const Rect& r);
    void drawCode(const Rect& r);
    void drawHistory(const Rect& r);
    // The code panel (AdminEnemiesCode.cpp).
    void readCode();
    void startCodeEdit();
    void applyCode();
    // The windows (AdminEnemiesDialogs.cpp).
    void openCreate();
    void drawCreate();
    void sendCreate();
    void duplicate();
    void exportSelected();
    void drawExport();
    void openImport();
    void drawImport();
    void pollImport();
    void readImport(EnemyFiles files, const std::string& source, bool clipboard);
    /// Files or folders given (dropped, or chosen: `want` the slot they were chosen for, -1 any): a package read
    /// at once, the others to their slots; the three slots filled: checked and previewed.
    void takeFiles(const std::vector<std::string>& paths, int want);
    /// « Retour »: the sources again, the slots kept.
    void backToSources();
    void sendImport();
    // « Supprimer… » (AdminEnemiesDelete.cpp): where it is used (the server's levels, this computer's editor
    // levels), the confirmation, the next version of each level online prepared here, the tombstone published.
    void openDelete();
    void drawDelete();
    void prepareDelete();
    void nextCommunityLevel();
    void sendDelete();
    /// Publishes an entity made online (POST /admin/enemies) and installs it here once the server took it.
    void publish(const EnemyFiles& files, bool withAssets, int baseRevision, const std::string& origin,
                 std::function<void(bool ok, int revision, const std::string& error)> done);
    EnemyRefs refs() const;

    GameServices& g_;
    std::function<void(const std::string&, bool)> say_;
    std::function<bool(const ApiResult&)> lostRole_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);

    Json enemies_ = Json::array();  // GET /admin/enemies
    bool loaded_ = false, busy_ = false, opening_ = false;
    std::string selected_;
    std::string revealed_;  // the entity whose folder was opened when it was selected (a selection from elsewhere)
    Json history_;
    bool historyBusy_ = false;
    int historyGen_ = 0;
    int sideTab_ = 0;  // 0 définition, 1 animation, 2 historique
    // The code of the entity selected.
    std::string codeFor_;
    int codeRevision_ = -1;
    std::string defText_, animText_, editText_, codeSource_;
    CodeViewState defView_, animView_, editView_;
    bool editingCode_ = false;
    bool sending_ = false;  // a publication under way
    std::vector<EnemyProblem> codeProblems_;
    std::string openAfter_;  // created: its editor opens once it is in this game
    std::unique_ptr<Created> create_;
    std::unique_ptr<Import> import_;
    std::unique_ptr<Export> export_;
    std::unique_ptr<Deletion> delete_;
    std::string tooltip_;  // this frame's tooltip (a greyed button pointed at)
    Rect tooltipAt_;
    std::vector<std::string> drops_;  // files dropped this frame
    bool dragging_ = false;           // files dragged over the window
    UrlOpener folderOpener_;          // « Ouvrir le dossier » of an export: the file manager starts off the main thread
};

}  // namespace cosmic
