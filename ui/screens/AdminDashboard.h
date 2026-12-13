#pragma once

// ADMINISTRATION › Tableau de bord: the screen's home, cards of real figures only, each opening its section (a click,
// Entrée, A):
//   « Joueurs »            the accounts, the players online now, the administrators, the latest version published
//                          (GET /admin/players: its counts, one row asked);
//   « Activité récente »   the last entries of the Journal, written as the Journal writes them (GET /admin/log);
//   « Défis »              the challenges running now (GET /admin/challenges, the month of the server's day);
//   « Raids »              the world event running or coming, its registrations, the drafts (GET /admin/raids);
//   « Sauvegardes »        the latest copy ready, a copy under way, an import left waiting (GET /admin/backups);
//   « Cet ordinateur »     the reports of this computer by kind and the newest (read by a worker, never by the
//                          main thread), the TAS's training under way and its queue.
// Each card says honestly what it knows: « Chargement… » until its answer, the server's refusal or « Serveur
// injoignable » otherwise, never a figure that was not read. « Actualiser » reads everything again.
//
// A card is a few lines: an AdminCard (its section, title, icon, the words of its link) whose body writes its lines
// with AdminCardText, one under the other, measured (smaller letters, then « … »), a line without room left out.
// Another section adds its card through `addCards` (AdminScene: the moderation's).

#include <functional>
#include <future>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/core/Reports.h"
#include "engine/rendering/Text.h"
#include "game/online/OnlineTypes.h"
#include "ui/screens/AdminNav.h"

namespace cosmic {

class GameServices;
class UIContext;

/// Writes a card's lines one under the other in its body; each measured into the body's width (smaller letters, then
/// shortened with « … »); a line with no room left under the others is not drawn (`dropped`).
class AdminCardText {
public:
    AdminCardText(UIContext& ui, const Rect& body);
    /// Big figures side by side, each with its caption under it (« 1 234 » over « comptes »).
    void figures(const std::vector<std::pair<std::string, std::string>>& items, Color c);
    /// One line of text (`verbatim`: a player's words or names, never translated).
    void line(const std::string& text, Color c, float size = 16.0f, FontFace face = FontFace::Body, bool verbatim = false);
    /// A label, then its value in bold after it (`verbatim`: a player's words, never translated).
    void pair(const std::string& label, const std::string& value, Color c, bool verbatim = false);
    /// A Journal entry the Journal's way: its time, its pill (a kind), its author (a pseudonym), its sentence.
    void entry(const std::string& stamp, const std::string& pill, Color pc, const std::string& actor, const std::string& text);
    void gap(float h);
    int dropped() const { return dropped_; }
    /// Where its texts and pills were drawn (tests: inside the card, never over one another).
    const std::vector<Rect>& boxes() const { return boxes_; }
    float y() const { return y_; }

private:
    bool room(float h);
    UIContext& ui_;
    Rect body_;
    float y_;
    int dropped_ = 0;
    std::vector<Rect> boxes_;
};

/// One card of the dashboard.
struct AdminCard {
    std::string section;  // opened by a click, Entrée or A: an id of adminnav::catalog()
    std::string title;    // French
    std::string glyph;    // ui/widgets/LineIcons.h
    std::string link;     // French, what the click does (« Tout le journal »); "" : « Ouvrir »
    int span = 1;         // the columns it wants (1 or 2)
    std::function<void(AdminCardText&)> body;
    /// 2.148: what a click, Entrée or A does instead of opening `section` (« Site de gestion »: opens the site).
    std::function<void()> action;
};

class AdminDashboard {
public:
    /// `lostRole`: the server no longer knows this account as an administrator; `lineOf`: a Journal entry in words.
    AdminDashboard(GameServices& g, std::function<bool(const ApiResult&)> lostRole, std::function<adminnav::LogLine(const Json&)> lineOf);
    ~AdminDashboard();

    /// The section is shown: what was never read is read (everything again with `force`).
    void enter(bool force = false);
    /// The cards in `inner`; `open` is called with a card's section when it is chosen.
    void draw(const Rect& inner, const std::function<void(const std::string&)>& open);
    /// More cards (another section's): called with the built-in ones listed, to insert its own where it wants.
    std::function<void(std::vector<AdminCard>&)> addCards;

    /// Where the cards were drawn last (tests: nothing over anything).
    struct Layout {
        Rect top, refresh, grid;
        std::vector<Rect> cards;
        std::vector<std::vector<Rect>> texts;  // each card's texts (title row included)
        std::vector<std::string> sections;
    };
    const Layout& lastLayout() const { return layout_; }

    /// A server answer's state, for one card.
    struct Answer {
        bool busy = false, loaded = false;
        std::string error;
        Json data;
        int gen = 0;
    };

private:
    void get(Answer& a, const std::string& path);
    std::vector<AdminCard> cards();
    void playersCard(AdminCardText& t);
    void activityCard(AdminCardText& t);
    void challengesCard(AdminCardText& t);
    void raidsCard(AdminCardText& t);
    void backupsCard(AdminCardText& t);
    void computerCard(AdminCardText& t);
    /// « Chargement… » or the error, true when the card has its answer to show.
    bool ready(AdminCardText& t, const Answer& a);
    void pollReports();

    GameServices& g_;
    std::function<bool(const ApiResult&)> lostRole_;
    std::function<adminnav::LogLine(const Json&)> lineOf_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
    Answer players_, log_, challenges_, raids_, backups_;
    std::future<std::vector<reports::Entry>> listing_;
    std::vector<reports::Entry> reports_;
    bool reportsLoaded_ = false;
    std::string readAt_;  // « 14:32 »: when everything was last asked
    Layout layout_;
};

}  // namespace cosmic
