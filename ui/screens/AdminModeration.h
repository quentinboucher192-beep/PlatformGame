#pragma once
// ADMINISTRATION › Modération: what the players' reports and the server's checks leave to an administrator.
//   « Commentaires signalés (N) »: the reported comments of every thread (community levels, official levels, runs),
//      hidden ones first: author, where, date, the text (long ones folded, « Afficher tout »), the reports and their
//      reasons; « Rétablir » (a hidden one: visible again, its reports cleared) or « Garder » (a visible one: its
//      reports cleared), « Supprimer… » after a confirmation.
//   « Records à vérifier (N) »: the records held PENDING (oldest first), and those validated or rejected (newest
//      first), 20 a page: player, level, category, time, date, why it waits, the replay's analysis; « Regarder le
//      replay » (the replay viewer, a record not verified included: the server lets an administrator watch it),
//      « Valider », « Rejeter… » (an optional reason, 200 characters at most).
// The server checks the role on every request (an answer « unknown route » means the role is gone) and writes each
// decision to the Journal (« Modération »). Nothing is decided by the game: a decision is a request, the row leaves the
// list once the server said so, and the counts come back with the answer.

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/rendering/Text.h"
#include "game/online/OnlineTypes.h"

namespace cosmic {

class GameServices;
class UIContext;

// Where each text and button of the section goes, measured before anything is drawn (tests/test_admin_moderation.cpp
// checks them at 1280 x 720 and 1920 x 1080): every text fitted (smaller, then shortened) into its room, every row as
// high as its wrapped lines need, the buttons measured to their labels and placed one after another.
namespace moderationui {

/// A text as it is drawn: what to give ui.label (fitted, maybe shortened), its size (unscaled) and its box.
struct Text {
    std::string shown;
    float size = 0.0f;
    Rect box;
    bool verbatim = false;  // a player's words: never translated
};

/// `t` at `size` when it fits `room`, else smaller (down to `minScale`), then shortened with « … »; its box at (x, cy).
Text fitText(UIContext& ui, const std::string& t, FontFace face, float size, float room, float x, float cy, bool verbatim = false,
             float minScale = 0.8f);
/// The lines of a player's text wrapped to `width`: its own line breaks kept, a word wider than the room cut.
std::vector<std::string> wrapWords(UIContext& ui, const std::string& t, FontFace face, float size, float width);
/// A button's width for its label (bold, `size` unscaled), never more than `maxW`.
float buttonWidth(UIContext& ui, const std::string& label, float size, float maxW);

/// The words of a report's reason (server: COMMENT_REPORT_REASONS): « spam », « harcèlement »… (unknown: « autre »).
std::string reasonLabel(const std::string& code);
/// « 3 signalements : spam ×2, harcèlement » (the reasons counted, in the server's order of reasons).
std::string reportsLine(int count, const std::vector<std::string>& reasons);
/// A record's rejection as the moderation says it (a code of the server in words, or the administrator's reason).
std::string rejectionText(const std::string& reason, bool* verbatim);

/// The head of the section: the two views, « Actualiser », the filters (records), the counts, the list, the pages.
struct HeadLayout {
    std::vector<Rect> views;
    float viewSize = 16.0f;
    Rect refresh;
    float refreshSize = 15.0f;
    std::vector<Rect> filters;
    float filterSize = 15.0f;
    Text info;
    Rect list;
    Rect prev, next;  // w == 0: no pages
    Text page;
};
HeadLayout headLayout(UIContext& ui, const Rect& in, const std::vector<std::string>& views, const std::string& refresh,
                      const std::vector<std::string>& filters, const std::string& info, bool paging, const std::string& prev,
                      const std::string& next, const std::string& page);

constexpr int kFoldLines = 3;  // a comment's lines shown before « Afficher tout »

/// What a comment's row says (French; the player's words marked verbatim where they are drawn).
struct CommentTexts {
    std::string author, date;
    std::string kind;            // « Niveau communautaire », « Niveau officiel », « Course du classement »…
    std::string level;           // its name (a community level's: the player's words)
    bool levelVerbatim = false;
    std::string players;         // the run's players (the player's words)
    bool reply = false;
    bool hidden = false;
    std::string reports;         // reportsLine
    std::string body;
    std::string keepLabel;       // « Rétablir » (hidden) or « Garder »
    std::string removeLabel;     // « Supprimer… »
    std::string expandLabel, foldLabel;  // « Afficher tout », « Réduire »
    std::string hiddenLabel;     // « Masqué »
};
struct CommentLayout {
    Rect card;
    Text author, date;
    std::vector<Text> where;  // the segments of « where », one after the other
    Rect hiddenPill;          // w == 0: shown to everyone
    Text hiddenText, reports;
    std::vector<std::string> body;  // the lines drawn (folded: kFoldLines, the last one ending with « … »)
    float bodyY = 0.0f, bodyLineH = 0.0f, bodySize = 15.0f;
    bool foldable = false;
    Rect toggle, keep, remove;  // toggle.w == 0: nothing folded
    std::string toggleLabel;
    float buttonSize = 15.0f;
    float h = 0.0f;
};
CommentLayout commentLayout(UIContext& ui, float x, float y, float w, const CommentTexts& t, bool expanded);

/// What a record's row says.
struct RecordTexts {
    std::string player, level, category, time, date;
    bool levelVerbatim = false;
    std::string state;     // why it waits, or the decision (« Rejeté : … »)
    bool stateVerbatim = false;
    std::string analysis;  // « Analyse du replay : … », or « Aucun replay reçu… »
    bool analysisBad = false;
    std::string watchLabel;   // empty: no replay to watch
    std::string rejectLabel;  // empty: decided already (no decision buttons)
    std::string verifyLabel;
};
struct RecordLayout {
    Rect card;
    Text player, level, category, time, date;
    std::vector<std::string> state, analysis;
    float stateY = 0.0f, analysisY = 0.0f, lineH = 0.0f, lineSize = 14.0f;
    Rect watch, reject, verify;  // w == 0: absent
    float buttonSize = 15.0f;
    float h = 0.0f;
};
RecordLayout recordLayout(UIContext& ui, float x, float y, float w, const RecordTexts& t);

/// A confirmation window: its title, its explanation, a quoted excerpt (a comment), a reason's field, the error, the buttons.
struct DialogTexts {
    std::string title, intro, excerpt, caption, placeholder, ok, cancel;  // caption empty: no field
};
struct DialogLayout {
    Rect box;
    Text title;
    std::vector<std::string> intro, excerpt;
    float introY = 0.0f, introLineH = 0.0f, introSize = 16.0f;
    Rect excerptBox;  // w == 0: none
    float excerptLineH = 0.0f, excerptSize = 15.0f;
    Text caption;
    Rect field, error;
    Rect ok, cancel;
    float buttonSize = 17.0f;
};
DialogLayout dialogLayout(UIContext& ui, const DialogTexts& t);

/// A tooltip under (or over) `anchor`, inside the screen.
struct TooltipLayout {
    Rect box, text;
    float size = 15.0f;
};
TooltipLayout tooltipLayout(UIContext& ui, const Rect& anchor, const std::string& text);

}  // namespace moderationui

class AdminModeration {
public:
    AdminModeration(GameServices& g, std::function<void(const std::string&, bool)> say, std::function<bool(const ApiResult&)> lostRole);

    /// The section is shown: the counts and the list in view are read (again with `force`).
    void enter(bool force = false);
    /// "comments" or "records" (the open string "moderation[:records]"): that view first.
    void open(const std::string& view);
    void draw(const Rect& inner);
    /// A confirmation (« Supprimer… », « Rejeter… ») is open.
    bool modal() const { return dialog_ != Dialog::None; }
    void drawModal();
    /// The explanation of the action under the pointer (or the focus).
    void drawTooltip();
    /// Esc / B belongs to the section (a confirmation open).
    bool capturesBack() const { return modal(); }

    /// GET /admin/moderation/summary: the counts of a badge or a dashboard card (no list read).
    void loadSummary();
    /// What waits for an administrator: reported comments + records held for review; -1 while unknown.
    int pending() const { return reported_ < 0 || recordsPending_ < 0 ? -1 : reported_ + recordsPending_; }
    int commentsReported() const { return reported_; }
    /// Why the counts could not be read ("" : read, or being read); the dashboard's card says it.
    const std::string& summaryError() const { return summaryError_; }
    int commentsHidden() const { return hiddenCount_; }
    int recordsPending() const { return recordsPending_; }

    /// The Journal's sentence of a moderation entry (GET /admin/log: admin_comment_restored, admin_comment_removed,
    /// admin_record_verified, admin_record_rejected), ready to draw (the player's words as written); empty for any other
    /// entry. `removal`: a comment removed or a record rejected.
    static std::string journalText(const Json& entry, bool* removal);

private:
    enum class View { Comments, Records };
    enum class Dialog { None, RemoveComment, RejectRecord };

    void loadComments();
    void loadRecords(int offset);
    void applySummary(const Json& s);
    void moderateComment(const Json& c, const std::string& action);
    void reviewRecord(const Json& r, const std::string& decision, const std::string& reason);
    /// The row is gone from the server's list (decided, or decided by someone else): out of ours.
    void dropComment(const std::string& id);
    void dropRecord(const std::string& id);

    moderationui::CommentTexts commentTexts(const Json& c) const;
    moderationui::RecordTexts recordTexts(const Json& r) const;
    const moderationui::CommentLayout& commentRow(const Json& c, float w);
    const moderationui::RecordLayout& recordRow(const Json& r, float w);
    void drawComments(const Rect& list);
    void drawRecords(const Rect& list);
    void drawComment(const Json& c, const moderationui::CommentLayout& L, Vec2 o);
    void drawRecord(const Json& r, const moderationui::RecordLayout& L, Vec2 o);
    /// Loading, error (with « Réessayer ») or empty: a sentence in the middle of the list.
    bool drawState(const Rect& list, bool loaded, bool busy, const std::string& error, const std::string& empty, bool records);
    void tip(const std::string& key, const Rect& r, const std::string& text);

    GameServices& g_;
    std::function<void(const std::string&, bool)> say_;
    std::function<bool(const ApiResult&)> lostRole_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);

    View view_ = View::Comments;
    int status_ = 0;  // records: 0 PENDING, 1 VERIFIED, 2 REJECTED

    int reported_ = -1, hiddenCount_ = -1, recordsPending_ = -1;
    int summaryGen_ = 0;
    std::string summaryError_;

    Json comments_ = Json::array();
    int commentsTotal_ = 0, commentsGen_ = 0;
    bool commentsLoaded_ = false, commentsBusy_ = false;
    std::string commentsError_;
    std::set<std::string> expanded_;

    Json records_ = Json::array();
    int recordsTotal_ = 0, offset_ = 0, recordsGen_ = 0;
    bool recordsLoaded_ = false, recordsBusy_ = false, more_ = false;
    std::string recordsError_;

    std::string acting_;  // the row whose decision is on its way (one at a time)
    // A decision clicked in a row, sent once the list is drawn: an answer may come at once (offline, no session) and
    // take its row out of the list being drawn.
    std::function<void()> later_;

    Dialog dialog_ = Dialog::None;
    Json target_;
    std::string reason_, dialogError_;
    bool dialogBusy_ = false, focusDialog_ = false;

    std::string tooltip_;
    Rect tooltipAt_;

    // The rows' layouts (their wrapped lines are the costly part), made at (0, 0) and drawn where the list puts them.
    struct CachedComment {
        std::string key;
        moderationui::CommentLayout layout;
    };
    struct CachedRecord {
        std::string key;
        moderationui::RecordLayout layout;
    };
    std::map<std::string, CachedComment> commentCache_;
    std::map<std::string, CachedRecord> recordCache_;
};

}  // namespace cosmic
