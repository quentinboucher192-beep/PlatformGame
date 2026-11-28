#pragma once
// ADMINISTRATION › Ennemis (2.45, docs/online/ENEMY_REVISIONS.md): the native entities of the game
// with their definition online (the game's own, or a revision an administrator published: who,
// when). « Modifier » opens the enemy editor on one of them in its administration mode, where the
// definition is edited and published as a new revision with the campaign levels that use it
// (each with its choice about the records); « Historique » lists its revisions. The server checks
// the role on every request.
//
// Entities made by an administrator (docs/ENEMY_FORMAT.md): « Créer nouveau » (a minimal entity on an
// animation of the game, then its editor), « Dupliquer » (any entity, with its own copy of its animation and
// sheet), « Importer… » (a .cenemy package, three files chosen together, or a definition pasted), « Exporter »
// (a .cenemy in the exports folder). Each is checked with every rule of the format, published online first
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
    /// A file dropped on the window (a .cenemy, or three files at once): imported.
    void dropFile(const std::string& path);

    // ------------------------------------------------------------------ layouts (measured; tests)
    struct TopBar {
        std::vector<Rect> buttons;  // Créer nouveau, Dupliquer, Importer…, Exporter, Actualiser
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
    /// « Importer une entité »: step 0 its sources; step 1 its preview (animation, numbers and attacks), its
    /// problems, its id taken (renamed or replaced), a message.
    struct ImportLayout {
        Dialog d;
        Rect intro, message;
        std::vector<Rect> sources;
        float sourceSize = 16;
        Rect source, preview, clipPrev, clipName, clipNext, stats, problems, conflictText, renameField, replace;
        std::vector<std::string> problemLines;
        float problemSize = 14;
    };
    static ImportLayout importLayout(UIContext& ui, int step, const std::vector<std::string>& problems, bool conflict, const std::string& message);
    /// « Entité exportée » (or a refusal): what happened, where, what its import would refuse.
    struct ExportLayout {
        Dialog d;
        Rect head, path, warnings;
    };
    static ExportLayout exportLayout(UIContext& ui, const std::string& head, const std::string& path, size_t warnings);

private:
    struct Created;
    struct Import;
    struct Export;
    void load();
    void loadHistory(const std::string& id);
    void edit(const std::string& id);
    /// The server's row of an entity (nullptr: none, the game's own definition of a native).
    const Json* serverRow(const std::string& id) const;
    /// The entities listed: the natives, then those made online (the server's list and this game's).
    std::vector<std::string> listed() const;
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
    void sendImport();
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
    std::vector<std::string> drops_;  // files dropped this frame
};

}  // namespace cosmic
