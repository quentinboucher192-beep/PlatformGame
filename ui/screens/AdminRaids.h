#pragma once
// ADMINISTRATION › Raids (phase 1 of the clan raids, maquette « Administration des raids »): the
// world events of « Asterion ». An administrator schedules one in their own local time (the
// game sends UTC, with a preview of the start in several zones), sets its format, lock time,
// capacity and difficulty, opens or closes its registrations, publishes it (every clan is
// told) or deletes it (docs/RAIDS.md §52). Each action goes to the Journal (« Raids »); the server checks the role on
// every request. 2.68: « Tester Asterion » (administrators only): a branch of the raid's catalog
// and one of its zones (the fight of Pyroclast included) played solo and locally, invincible when
// asked, the gigaboss scaled for 2 to 8 simulated players and started at a chosen phase; never
// reported (no consensus, state, ranking, contribution nor reward). 2.69 (phase 5, maquette
// « Administration »): the late arrivals of an event; « Valider la carte » (the server checks the
// titan's catalogs; publishing needs a valid map); the live panel « En direct » with real figures
// only (players in play, instances with their zone, players and the latency the games measured,
// gigaboss down, reconnections, refused reports, the journal of the admin actions and anomalies);
// « Suspendre » / « Reprendre »; a catch-up session after the event. The right column has three tabs:
// « Événements », « En direct », « Tester Asterion ». 2.77.4: a fourth, « Avis »: every review of the
// selected event (masked ones and reports included), each comment masked or restored (Journal). 2.80 (docs/RAIDS.md
// « Tester avec des joueurs invités »): « Joueurs invités » in both tests (one zone, the whole raid): real players
// connected now chosen before the launch (their group, « Invincible »), invited with it — the test then goes through
// the server (ui/online/RaidTestGuests). 2.83 (maquette « Administration des raids », générique): everything
// the screen says of a raid comes from the raid catalogue (game/raid/RaidCatalog, data/raids): the « Raid »
// list (each raid with its icon), its poster under it (art, name, subtitle, pitch, its counts, formats and
// difficulty, « Fiche du raid › »), its formats and difficulty range in the form, « Tester le raid » with its
// icon, the raid and format of each event. No raid is named in this screen's code (tests/test_admin_raids.cpp).

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/rendering/Text.h"
#include "game/online/OnlineTypes.h"
#include "ui/online/RaidReviewsPanel.h"

namespace cosmic {

class GameServices;
class RaidTestGuests;
class UIContext;
namespace raid {
struct CatalogEntry;
}

/// 2.83: one text of the raid's poster: its rect, its text as drawn (fitted, else shortened; `verbatim`: already
/// translated, by wrap()) and its size (unscaled).
struct RaidPosterText {
    Rect r;
    std::string text;
    float size = 14.0f;
    FontFace face = FontFace::Body;
    bool verbatim = false;
};

/// 2.83: the raid's poster (« affiche ») placed in a card of width `r.w` from (r.x, r.y): its accent bar, its
/// art and the tag on it, then its texts one under the other (name, subtitle, pitch, chips, « Fiche du raid › »),
/// each measured into the room it has. `height`: the card's own (r.h is not read).
struct RaidPosterLayout {
    Rect card, accent, art;
    RaidPosterText tag;  // on the art (r.w 0: no room for it)
    std::vector<RaidPosterText> name, subtitle, pitch, chips;
    RaidPosterText link;  // r.w 0: the raid has no sheet
    std::vector<Rect> chipBoxes;
    float height = 0.0f;
};
RaidPosterLayout layoutRaidPoster(UIContext& ui, const Rect& r, const raid::CatalogEntry& e);
/// Its chips: « 8 parties », « 7 Gigaboss + le Cœur », its formats (« Court · Standard · Légendaire »), « Difficulté 1 à 5 ».
std::vector<std::string> raidPosterChips(const raid::CatalogEntry& e);

/// 2.83: where the form's top was drawn last (tests/test_admin_raids.cpp checks nothing overlaps).
struct AdminRaidsLayout {
    Rect form, fields, raidBox, right;
    RaidPosterLayout poster;
    std::vector<Rect> plates;  // the formats of the raid
    std::vector<std::string> plateLabels;
    std::vector<float> plateFonts;
    float sideTabsBottom = 0.0f;
    float labelW = 0.0f;  // §44: the room of the form's labels (« Joueurs par clan (1 à 100) » measured into it)
    // §52: the form's bottom (its preview, its buttons, « Supprimer l'événement… » and why it is disabled), and the
    // confirmation of the deletion (its box, each text and button where it was drawn).
    Rect preview, deleteButton;
    std::vector<Rect> buttons;
    std::vector<RaidPosterText> deleteReason;
    bool deleteEnabled = false;
    Rect modal;
    std::vector<RaidPosterText> modalTexts;
    std::vector<Rect> modalBoxes;  // the quoted notification, the reason's field, the buttons
};

/// « Tester le raid » as drawn last: its panel, the region of its settings (it scrolls when they are taller), each control
/// where it was drawn (scrolled) with its label, the line of the groups (« Simuler un raid complet ») and the description,
/// wrapped to its width; « Une zone »: the parts and zones offered.
struct AdminTestLayout {
    Rect panel, area;
    float content = 0.0f;
    std::vector<Rect> controls;
    std::vector<std::string> labels;  // each control's caption as drawn (shortened when even its row is too narrow)
    /// Each control's kind (kCycle, kToggle, kButton, kRow: the difficulty, the invited players) and a cycle's values as drawn.
    enum Kind { kCycle, kToggle, kButton, kRow };
    std::vector<int> kinds;
    std::vector<std::vector<std::string>> values;
    Rect shape;
    std::string shapeText;
    Rect text;
    std::vector<std::string> lines;
    std::vector<std::string> branches, zones;
    int mode = 0;
};

class AdminRaids {
public:
    AdminRaids(GameServices& g, std::function<void(const std::string&, bool)> say, std::function<bool(const ApiResult&)> lostRole);
    ~AdminRaids();

    /// The tab is shown: the events are read (again with `force`).
    void enter(bool force = false);
    void draw(const Rect& inner);
    /// An action on an event (its deletion, its suspension, a catch-up session) waits for its confirmation.
    bool modal() const;
    void drawModal();
    /// 2.77: the settings of « Simuler un raid complet » in `r` (also the capture of the documentation).
    void drawSim(const Rect& r, bool capture = false);
    /// 2.68: « Tester le raid » in `r`: the raid tested, « Une zone » or « Simuler un raid complet », the SAME settings in the
    /// same places for every raid of the catalogue (its parts, its hub, its simulation); drawn by draw() in its tab.
    void drawTest(const Rect& r);
    /// The raid tested (an index in the catalogue) and its mode (0 « Une zone », 1 « Simuler un raid complet »): the tests.
    void setTestRaid(int index, int mode);
    /// « Tester le raid » as drawn last (tests/test_gigaboss_stats.cpp: nothing overlaps nor leaves the panel).
    const AdminTestLayout& lastTestLayout() const { return testLayout_; }
    /// 2.83: where the form's top was drawn last (the raid's list, its poster, its formats).
    const AdminRaidsLayout& lastLayout() const { return layout_; }
    /// §52 (tests/test_admin_raids.cpp): the events as GET /admin/raids lists them, the one of `id` selected (nothing read
    /// from the server), `skew` the server's clock minus this computer's in seconds; `askDelete`: its confirmation open.
    void showEvents(const Json& events, const std::string& id, int64_t skew = 0, bool askDelete = false);

private:
    void load();
    void loadDetail();
    void select(const Json& e, bool fetch = true);
    void clearForm();
    /// The form as the server takes it; `utc` 0 when the start is unreadable.
    Json formJson(int64_t utc) const;
    void save(const Json& body);
    void drawForm(const Rect& r);
    void drawList(const Rect& r);
    void drawDetail(const Rect& r);
    /// « Une zone »: a part of the raid tested (raid::Branch::ofParts of its catalogue's parts, then its hub when it has one:
    /// raid 2's local test, each part opened in it a zone's test with these settings), one of its zones (its armories
    /// included), its simulated players, the phase, the level, the difficulty, the invited players, « Invincible (admin) »,
    /// « Joueurs simulés invincibles » and « Lancer le test », in a region that scrolls when the panel is too short.
    void drawZoneTest(const Rect& r, const raid::CatalogEntry* tested);
    /// « Tester le raid » (both menus): a cycle or a toggle of its settings, its caption and values measured as UIContext draws
    /// them and shortened (« … ») only when even this width is too narrow; noted in testLayout_ with what it shows.
    bool testCycle(const std::string& id, const Rect& rc, const std::string& caption, int& index, const std::vector<std::string>& values);
    bool testToggle(const std::string& id, const Rect& rc, const std::string& caption, bool& value);
    void noteTest(const Rect& rc, const std::string& label, int kind, std::vector<std::string> values = {});
    const raid::CatalogEntry* testedRaid() const;
    // 2.83: the raid of the catalogue chosen in the form (its formats, its difficulty range), its art drawn.
    const raid::CatalogEntry* formRaid() const;
    void setRaid(int index);
    bool drawArt(const std::string& image, const Rect& crop, const Rect& dst);
    void drawIcon(const raid::CatalogEntry* e, const Rect& dst);
    void drawPoster(const RaidPosterLayout& L, const raid::CatalogEntry& e);
    // 2.69: the live panel of the selected event and the administrators' actions on it.
    void loadLive();
    void drawLive(const Rect& r);
    void action(const std::string& path, const Json& body, const std::string& done);
    void drawReviews(const Rect& r);  // 2.77.4

    GameServices& g_;
    std::function<void(const std::string&, bool)> say_;
    std::function<bool(const ApiResult&)> lostRole_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);

    Json events_ = Json::array();  // GET /admin/raids
    Json detail_;                  // GET /admin/raids/{id}
    bool loaded_ = false, busy_ = false;
    int gen_ = 0, detailGen_ = 0;
    int64_t skew_ = 0;

    // The form (a new event when selected_ is empty).
    std::string selected_;
    Json saved_;  // formJson of the selected event as the server has it
    int formatIdx_ = 1, lockIdx_ = 2, difficultyIdx_ = 2;
    std::string date_, clock_, rewards_;
    bool open_ = true;
    float capacity_ = 0.0f, clanCapacity_ = 50.0f;

    bool confirm_ = false;
    std::string reason_, confirmError_;
    // 2.69: what the modal confirms (§52: delete the event, suspend it, a catch-up session and its length).
    enum class Confirm { Delete, Suspend, Catchup };
    Confirm confirmKind_ = Confirm::Delete;
    void askDelete();
    /// §52: « Supprimer l'événement » confirmed: DELETE /admin/raids/{id} (the server checks the role and the state again).
    void deleteSelected(const Json& body);
    int catchupIdx_ = 2;
    // 2.69: the late arrivals (an index in the form's list), the right column's tab, the live panel.
    int lateIdx_ = 0;
    int sideTab_ = 0;
    // 2.83: the raid of the form (an index in the catalogue) and whether its list is open; the layout drawn last.
    int raidIdx_ = 0;
    bool raidOpen_ = false;
    AdminRaidsLayout layout_;
    Json live_;
    std::string liveFor_;
    int liveGen_ = 0;
    float liveAt_ = -1000.0f;

    // 2.68: « Tester le raid » (indices in the branch catalog, its zones, 2..8 players, phases).
    int testBranch_ = 0, testZone_ = -1, testPlayers_ = 1, testPhase_ = 0;  // 2.75: testPlayers_ = simulated players (0..7)
    uint32_t testParts_ = 0x7Fu;  // 2.74 (phase 6): the Cœur d'Asterion's test: the parts simulated as fallen
    int testRelics_ = 0;
    // 2.77: « Une zone » or « Simuler un raid complet » (docs/RAIDS.md §21); the level of the simulated
    // players (both); the raid's groups, simulated players per group, speed of the groups not watched.
    int testMode_ = 0, testSkill_ = 1, simPlayers_ = -1, simSpeed_ = 0;  // §41: the raid's players (-1: its catalogue's default)
    int testDifficulty_ = 2;  // titan 13: « Difficulté » of the test (index: 1 to 5 / 5)
    /// Titan 13: the « Difficulté » row of a test (1 to 5) and what it changes under it; returns the y under them.
    float difficultyRow(const Rect& row);
    // 2.81.2: « Raid à tester » (2.83: an index in the raid catalogue) and whether its list is open.
    int testRaid_ = 0;
    bool testRaidOpen_ = false;
    std::string testRaidId_;   // the raid whose settings are shown (another one chosen: its own parts and players)
    bool simBotsInvincible_ = false;  // « Joueurs simulés invincibles », in both menus (a test's setting only)
    float testContent_ = 0.0f, simContent_ = 0.0f;  // the height of each menu's settings (drawn last: their region scrolls)
    AdminTestLayout testLayout_;
    // 2.77.4: « Avis » (the players' reviews of the selected event, administrators' view).
    RaidReviewsPanel reviews_;
    // 2.80: the players invited to the next test (its window), and the row that opens it.
    std::unique_ptr<RaidTestGuests> guests_;
    /// `enabled` false: nobody can be invited there (a hub's local test), said on the row. Returns the row's text.
    std::string guestsRow(const Rect& r, bool fullRaid, bool enabled = true);
};

}  // namespace cosmic
