#pragma once

// 2.113 — the pause menu redesigned (the approved mockup; README « Menu pause »): the same frame in every mode, the solo
// pause (PauseScene: campaign, training, a boss training, a challenge, the editor's test, the tutorial), a team's
// (CoopGameScene, one PC or online) and a raid's (RaidGameScene).
//
//  * The header: « PAUSE » in chrome, the mode's chip (« Campagne », « Entraînement · non classé » with Invincible,
//    « En ligne · la partie continue » pulsing red), at the right the level's name over the run's clock, and the gap
//    to the record (green ahead, red behind) only when the game has a reference at that point.
//  * The left column, always in this order: REPRENDRE (large, focused when the pause opens, its help line under
//    it), RECOMMENCER (a choice on its second line, ← →, when there is one; never online), QUITTER at the bottom,
//    apart (confirmed in place where the game asks: « Confirmer : … », A / Entrée confirms, B / Échap cancels; the
//    consequence under it).
//  * The tabs on the right: LB / RB, Q / E, a click; their content is drawn by the scene with the blocks below
//    (stat chips, the route, sections, rows that open a screen or switch a setting, the players of a group), each
//    measured and placed one after the other, never out of the tab (a block that does not fit is not drawn; the
//    rows' room is kept first).
//  * The hints at the bottom (Valider, Reprendre, Onglets, Recommencer), as many as fit.
//  * ↑ ↓ go through the actions, then the tab's rows (around); ← → change a choice, open the HUD editor from « Mode
//    concentré », pan the map; → from an action goes to the tab's first row, ← from a row back to the actions. The
//    mouse points and clicks everything. Échap / B cancels an armed QUITTER, else resumes.
//
// Display and menus only: nothing here touches a run (the scenes act on what is chosen, as before).

#include <functional>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "engine/input/InputManager.h"
#include "ui/screens/PauseLayout.h"
#include "ui/widgets/CosmicStyle2.h"

namespace cosmic {

class UIContext;

class PauseMenu {
public:
    PauseMenu() = default;
    ~PauseMenu();
    PauseMenu(const PauseMenu&) = delete;
    PauseMenu& operator=(const PauseMenu&) = delete;
    struct Header {
        std::string chip;  // the mode, in French (shown in capitals)
        Color chipColor{94, 224, 255, 255};
        bool pulse = false;          // the game goes on: the chip pulses
        std::string level;           // the level's name ("" none)
        bool levelVerbatim = false;  // a player's level: its name as written
        std::string clock;           // the run's clock ("" none)
        bool hasDelta = false;       // the game really has a reference at this point
        float delta = 0.0f;          // the run against it, seconds (below 0: ahead)
    };
    struct Spec {
        Header header;
        std::vector<std::string> tabs;  // their labels, in French
        bool online = false;            // the game goes on under the pause: the banner, a lighter veil
        std::string banner;             // the banner's text
        bool restart = false;           // RECOMMENCER is offered (its plate, its hint, its shortcut)
        bool pauseKeyResumes = true;    // the pause key (Échap, Start) resumes too (the solo pause)
        int mapTab = -1;                // the tab that shows a map (← → pan it there)
        /// A tab whose list is walked by pages (the bestiary's regions): there, Page préc. / Page suiv. are the tab's
        /// (pageStep()), not the tab bar's (Q / E and LB / RB still change the tab), and so are the triggers of the
        /// pad (the keys of « image précédente / suivante »). `pagesHint`: what they do, in French, in the hints.
        int pagesTab = -1;
        std::string pagesHint;
    };

    /// The pause opens: REPRENDRE focused, the first tab, nothing armed, the keys held now waiting for their release.
    /// Call it inside the scene's id scope (the widgets' names are relative to it).
    void open(UIContext& ui, float t);
    /// Each frame, inside the UI frame and the scene's id scope: the veil, the banner, the panel, the header, the tab
    /// bar and the menu's keys (the focus, the tabs, Échap / B).
    void begin(UIContext& ui, InputManager& in, const Spec& spec, float t, float dt, const cstyle::Motion& m);
    /// The hints, the end of the panel. Returns true when the player asked to resume (Échap / B with nothing armed,
    /// the pause key, REPRENDRE).
    bool end();

    // ------------------------------------------------------------ the actions (the left column, in this order)
    bool resume(const std::string& help);
    /// RECOMMENCER: `choices` on its second line (← →, a click on one; `choice` their index), else `help` there. True
    /// when asked (A / Entrée, a click, the shortcut « Recommencer » of the controls).
    bool restart(const std::string& help, const std::vector<std::string>& choices, int& choice);
    /// QUITTER at the bottom of the column. `armedLabel` empty: at once; else a first press arms it (its label
    /// becomes `armedLabel`), a second one confirms. `consequence`: the line under it. True when it must happen now.
    bool quit(const std::string& label, const std::string& armedLabel, const std::string& consequence);
    /// 0305, after quit(): « Invitation reçue » (an invitation waiting for an answer: a test, a room, a clan's raid) above
    /// QUITTER, after the other actions; `sub` its second line, as given (already displayed text: i18n::keep). Not drawn,
    /// and not a stop, when the column has no room left for it. True when chosen.
    bool invitation(const std::string& label, const std::string& sub);
    bool armed() const { return armed_; }

    // ------------------------------------------------------------ the tab
    int tab() const { return tab_; }
    void setTab(int t) { tab_ = t; }
    const PauseMenuLayout& layout() const { return L_; }
    /// The pixels left in the tab for what is not a row (the rows announced by reserveRows() keep theirs).
    float room() const;
    /// The next `h` pixels of the tab (an empty rect, and nothing taken, when they do not fit).
    Rect take(float h);
    /// `n` rows (row(), switchRow()) and `extra` pixels will follow: the blocks drawn before them leave that room.
    void reserveRows(int n, float extra = 0.0f);
    float rowHeight() const { return L_.rowH; }
    /// -1 / +1: the page before / after asked this frame on Spec::pagesTab (0: none).
    int pageStep() const { return pageStep_; }

    struct Chip {
        int icon = 3;  // ui/icons_hud.png (0 heart, 3 shard, 5 skull, 6 clock, 7 enemy, 8 star, 10 check)
        Color iconColor{255, 205, 110, 255};
        std::string value;  // drawn as given (numbers, a time; a player's words)
        std::string label;  // French
        bool valueVerbatim = true;
    };
    /// Stat chips, one after the other, on as many lines as needed (the whole block or nothing).
    void chips(const std::vector<Chip>& chips);
    /// The lines chips() would take for them (0: none) — to choose what is told when a line is all there is.
    int chipLines(const std::vector<Chip>& chips) const;
    struct Route {
        std::vector<float> checkpoints;  // where each lies along the route (0..1)
        int passed = 0;                  // checkpoints passed
        float at = 0.0f;                 // where the player is (0..1)
    };
    /// « PARCOURS »: the route, its checkpoints (passed in green, numbered when there is room), where the player is,
    /// « point de passage n sur m · p % ».
    void route(const Route& r);
    /// A section's title line (capitals), `right` at its right; a button there when `button` is given (its label;
    /// `feature`: its « NOUVEAU »). Returns true when that button is pressed (a stop of the navigation).
    bool section(const std::string& title, const std::string& right, const std::string& id = {}, const std::string& button = {},
                 const std::string& feature = {});
    /// The height section() takes (its room kept with reserveRows(0, sectionHeight() + blockGap) when it has a button).
    float sectionHeight();
    /// Up to `maxLines` lines of dim text, wrapped to the tab's width (the last one shortened).
    void text(const std::string& t, int maxLines = 2, bool verbatim = false);

    struct Row {
        std::string id;     // its widget's name
        std::string title;  // French
        std::string desc;   // French, under it (one line, shortened)
        std::string icon;   // cstyle::menuIcon
        Color accent{94, 224, 255, 255};
        std::string feature;      // its « NOUVEAU » (UIContext::newBadge)
        bool descVerbatim = false;
    };
    /// A row that opens a screen (« › »): true when chosen.
    bool row(const Row& r);
    /// A row with a switch: true when it is to be switched. `unranked`: « NON CLASSÉ » under « ACTIVÉ » while on.
    /// `arrow` (optional): a « › » after the switch, also → on the row; set true when it is chosen (« Mode concentré »:
    /// the HUD editor).
    bool switchRow(const Row& r, bool on, bool unranked = false, bool* arrow = nullptr);

    struct Member {
        std::string name;  // a player's name (as written)
        Color color{94, 224, 255, 255};
        std::string where;  // French, under the name ("" nothing known)
        bool whereVerbatim = false;
        int hearts = -1, maxHearts = 0;  // -1: not shown
        bool down = false;               // « À TERRE »
    };
    /// The players of a group, one line each (those that do not fit are counted on a last line).
    void members(const std::vector<Member>& m);

    /// 2.142: a stop of the navigation drawn by the scene in the tab (its hotspot named `id`, in the scope the pause was
    /// begun in), in the order they are drawn: ↑ ↓ reach it after the rows above it. `choice`: ← → change it (choiceStep()).
    void stop(const std::string& id, bool choice = false) { note(id, false, choice); }
    /// ← → pressed this frame on that choice while it has the focus: -1, 0 or 1.
    int choiceStep(const std::string& id) const;

    /// The map's pan this frame from the keys (← → held on the tab that shows it, not on a choice): -1 .. 1.
    float panAxis() const { return pan_; }
    /// The keys held when the pause opened, still waiting (titan 13).
    const FreshKeys& keys() const { return keys_; }
    /// Where « PAUSE », the chip and the tabs were drawn last (tests: nothing over them).
    const Rect& titleBox() const { return titleBox_; }
    const Rect& chipBox() const { return chipBox_; }
    const std::vector<Rect>& tabBoxes() const { return tabBoxes_; }
    /// The stops of the navigation drawn last, in their order (the actions, then the tab's rows).
    std::vector<std::string> stopIds() const;
    /// The texts it drew last: those of TextRenderer::drawCount() in [first, second) (tests).
    std::pair<uint64_t, uint64_t> textRange() const { return {textFrom_, textTo_}; }
    /// The pause menu drawn last (tests: its tab, its layout, its texts), nullptr before any.
    static const PauseMenu* drawnLast();

private:
    struct PlateSpec {
        std::string label, sub, icon, feature;
        Color accent{94, 224, 255, 255};
        Color subColor{140, 152, 186, 255};
        bool big = false;       // REPRENDRE
        bool selected = false;  // QUITTER armed
        float subH = 0.0f;      // drawSub's line
        std::function<void(const Rect& line, float k)> drawSub;  // the second line drawn by the caller (choices)
    };
    bool plate(const std::string& id, const PlateSpec& s, const Rect& r);
    float unitOf(float h, bool big) const;
    /// The plate's height: its own, or more when its label takes two lines (`extraSub`: a drawn second line).
    float plateHeight(const std::string& label, const std::string& sub, bool big, float extraSub = 0.0f);
    float plateWidth() const;
    /// A row's rect (its room kept by reserveRows), empty when it does not fit.
    Rect rowRect();
    /// A row's frame, icon, title and description; `rightW` kept at its right. True when activated.
    bool rowFrame(const Row& r, const Rect& rect, float rightW, float& k, Rect& text);
    struct Stop {
        std::string id;
        bool action = false;  // in the left column
        bool choice = false;  // ← → change its choice
        bool arrow = false;   // → is its own (« Mode concentré »)
    };
    void note(const std::string& id, bool action, bool choice = false, bool arrow = false);
    void drawHeader(const Spec& spec);
    void drawTabs(const Spec& spec);
    void navigate(const Spec& spec);
    void drawSwitch(const Rect& r, bool on, bool unranked, Color c);
    float switchWidth(bool unranked);
    const Stop* focusedStop() const;

    UIContext* ui_ = nullptr;
    InputManager* in_ = nullptr;
    PauseMenuLayout L_;
    cstyle::Motion m_;
    cstyle::Anims anims_;
    cstyle::HoloCard card_;
    cstyle::ChromeText title_;
    FreshKeys keys_;
    float t_ = 0.0f, dt_ = 0.0f, t0_ = 0.0f;
    int tab_ = 0, tabCount_ = 1;
    bool armed_ = false;
    bool restartOffered_ = false;
    bool online_ = false;
    bool pauseKeyResumes_ = true;
    bool backAsked_ = false;
    bool resumeAsked_ = false;
    bool restartKey_ = false;   // the shortcut « Recommencer » pressed this frame
    int choiceStep_ = 0;        // ← → on RECOMMENCER this frame
    int pageStep_ = 0;          // a page asked on Spec::pagesTab this frame
    int pagesTab_ = -1;         // Spec::pagesTab, its hint
    std::string pagesHint_;
    std::string arrowFor_;      // → pressed on that row this frame
    float pan_ = 0.0f;
    bool mapTab_ = false;
    float y_ = 0.0f;            // the tab's cursor
    float reserved_ = 0.0f;     // kept for the rows announced
    std::vector<Stop> stops_, lastStops_;
    std::string lastAction_ = "resume";  // ← from a row goes back there
    bool tabChanged_ = false;
    bool opening_ = false, firstFrame_ = false;  // open() called / this frame is its first
    std::string pendingFocus_;  // given at the next frame, before the widgets (a tab changed under a row)
    float actionsY_ = 0.0f;     // the left column's cursor
    float quitTop_ = 0.0f;      // the line over QUITTER (0305: invitation() stays above it)
    Rect titleBox_, chipBox_;
    uint64_t textFrom_ = 0, textTo_ = 0;
    std::vector<Rect> tabBoxes_;
};

}  // namespace cosmic
