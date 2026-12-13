#pragma once
// ADMINISTRATION › Rapports (docs/PERFORMANCE.md): the reports of this computer (engine/core/Reports.h) —
// performance (written on demand here), lenteur (a session that had hitches or stalls), blocage (the
// watchdog: the game stopped answering) and plantage (a crash, or a session that ended without closing).
// At the left their list, newest first, filtered by kind (only the visible rows are drawn); at the right
// the one selected: for a performance report the frame times over the session, its figures, the phases of
// the loop and the slowest actions; for a hang or a crash where the game was, its stack, its context and
// its breadcrumbs. « Générer un rapport de performance » writes one now; « Ouvrir le dossier » opens the
// folder; « Supprimer » removes one after a confirmation. The files are read by a worker, never by the
// main thread. Local content: nothing is asked of the server, nothing is sent.
// 2.132: above the list, « Courbe en direct »: the frames of this session since the launch (perf::FrameHistory),
// updated at each frame, scrolled back to the launch and zoomed (the wheel, a drag, the keys, the gamepad),
// « En direct » to follow the last frames; each column's exact values in its tooltip, the hitches marked
// (AdminReportsLive.cpp).
// 2.132: under a report, what a developer needs to fix what it tells, in sections that fold (a click, Entrée, A):
// the main thread's stack at a hang, the other threads', the tasks that failed, the registers, the memory and its
// history, the game's context, the last lines of the log, the last inputs, the modules, the build. « Copier le
// rapport » puts it whole in the clipboard (readable, then its JSON); « Exporter » writes one .zip next to it (its
// JSON, its readable version, its minidump).

#include <cstdint>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/FrameHistory.h"
#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/core/Reports.h"
#include "engine/core/UrlOpener.h"
#include "engine/rendering/Text.h"
#include "ui/widgets/Charts.h"

namespace cosmic {

class GameServices;

/// Where the tab drew its parts the last time (tests: nothing over anything, every text in its room).
struct AdminReportsLayout {
    struct Text {
        Rect r;
        std::string text;  // French (translated when drawn), or verbatim
        float size = 0.0f; // unscaled
        FontFace face = FontFace::Body;
        bool verbatim = false;
        int area = 0;      // 0: the toolbar, 1: the list, 2: the preview
    };
    Rect toolbar, list, preview, body;  // body: the preview's scrolled view
    std::vector<Rect> buttons;          // toolbar, filters, the preview's
    std::vector<Rect> rows;             // the list's rows drawn
    std::vector<Rect> blocks;           // charts and bars of the preview (texts keep off them)
    std::vector<Text> texts;
    int listed = 0;                     // the reports the filter shows
    bool previewShown = false;
    float previewContent = 0.0f;        // the height of the preview's scrolled content
    // 2.132: the live curve.
    Rect liveRow, livePlot, liveOverview;
    int liveColumns = 0;                // the columns drawn with frames in them
    int liveMarks = 0;                  // the hitches marked
    // 2.132: the developer's sections of the preview (their titles, in order) and the ones unfolded.
    std::vector<std::string> sections;
    int sectionsOpen = 0;
    int sectionLines = 0;               // the lines of the unfolded sections drawn in view
};

class AdminReports {
public:
    AdminReports(GameServices& g, std::function<void(const std::string&, bool)> say);
    ~AdminReports();

    /// The tab is shown: the list is read (again with `force`).
    void enter(bool force = false);
    /// "reports[:<file>]": that report selected once the list is read; "generate": « Générer un rapport de
    /// performance » as soon as enough frames are measured (screenshots); "live": the live curve.
    void open(const std::string& file);
    /// Inside the screen's panel.
    void draw(const Rect& inner);
    /// The confirmation of « Supprimer » takes the input.
    bool modal() const { return !confirmDelete_.empty(); }
    void drawModal();
    /// The live curve has the keyboard / gamepad focus: LB / RB are its own (its start, live), not ADMINISTRATION's.
    bool capturesTabs() const { return liveKeys_; }
    /// The tooltip of a chart or of an action's row, over everything.
    void drawTooltip();
    const AdminReportsLayout& lastLayout() const { return layout_; }
    /// Tests, screenshots: waits for the reads and writes under way.
    void settle();
    /// The kinds shown: -1 all, else a reports::Kind.
    void setFilter(int kind) { filter_ = kind; }
    const std::string& selected() const { return selected_; }
    /// « Générer un rapport de performance »: the snapshot taken now, the report written by a worker
    /// (then listed and selected).
    void generate();
    /// Tests, screenshots: the preview scrolled to `offset` (pixels) at the next draw.
    void scrollPreview(float offset) { pendingScroll_ = offset; }
    /// 2.132: the selection of the live curve (instead of a report's file).
    static constexpr const char* kLive = "live";
    /// 2.132: the part of the session the live curve shows (tests, screenshots: scrolled back, zoomed).
    perf::TimeWindow& liveWindow() { return live_; }
    /// 2.132: the curve shows the frames per second (else the time of a frame).
    void setLiveFps(bool fps) { liveFps_ = fps; }
    /// 2.132: « Copier le rapport »: the selected report in the clipboard (its readable version, then its JSON).
    void copyReport();
    /// 2.132: « Exporter »: the selected report in one .zip next to it, written by a worker.
    void exportReport();
    /// 2.132 (tests, screenshots): every section of the preview unfolded (true) or folded (false), whatever
    /// was chosen; std::nullopt: as chosen.
    void unfoldAll(std::optional<bool> open) { unfoldAll_ = open; }

private:
    struct Preview;
    /// 2.132: the developer's sections of a report (its stacks, memory, context, log, modules…).
    static void readDebug(Preview& p, const Json& j);
    void drawSections(const Preview& p, float x, float& y, float w);

    void startListing();
    void poll();
    void select(const std::string& file);
    void openFolder();
    void drawToolbar(Rect& area);
    void drawList(const Rect& r);
    void drawPreview(const Rect& r);
    void drawPerformance(const Preview& p, float x, float& y, float w);
    void drawHang(const Preview& p, float x, float& y, float w);
    void drawCrash(const Preview& p, float x, float& y, float w);
    // 2.132: the live curve (AdminReportsLive.cpp).
    void drawLiveRow(const Rect& row);
    void drawLive(const Rect& r);
    void drawLiveCurve(const Rect& r);
    void drawLiveOverview(const Rect& r);
    void drawPairs(const std::vector<std::pair<std::string, std::string>>& pairs, float x, float& y, float w, bool verbatimValues);
    void drawCrumbs(const Preview& p, float x, float& y, float w);
    float heading(const std::string& title, float x, float y, float w);
    /// A chart drawn at `r`: its part in view (the scrolled body clips it) kept for the layout.
    void block(const Rect& r);
    /// A text in `box` (fitted, then shortened), recorded in the layout when it shows.
    void text(const std::string& t, const Rect& box, float size, Color c, Align a = Align::Left, FontFace face = FontFace::Body,
              bool verbatim = false);
    /// A text wrapped in `width` from `pos`; returns its height.
    float wrapped(const std::string& t, Vec2 pos, float width, float size, Color c, bool verbatim = false);
    std::vector<int> shown() const;

    GameServices& g_;
    std::function<void(const std::string&, bool)> say_;

    std::vector<reports::Entry> entries_;
    std::future<std::vector<reports::Entry>> listing_;
    bool loaded_ = false;
    int filter_ = -1;
    std::string selected_, wanted_;
    bool scrollToSelected_ = false;
    bool generateSoon_ = false;  // "reports:generate" (screenshots): once two seconds of frames are measured

    std::future<std::optional<Json>> detailLoad_;
    std::string detailFor_;  // the file being read (or read)
    std::unique_ptr<Preview> preview_;
    bool detailFailed_ = false;

    std::future<std::optional<fs::path>> writing_;
    std::future<std::optional<fs::path>> exporting_;  // 2.132: « Exporter »
    UrlOpener folderOpener_;                          // « Dossier »: the file manager starts off the main thread
    std::map<std::string, bool> unfolded_;            // 2.132: a section's title → unfolded (else its default)
    std::optional<bool> unfoldAll_;
    std::string confirmDelete_;
    int area_ = 0;
    Rect clip_;  // the scrolled view being drawn (texts outside it are not recorded)
    float contentH_ = 0.0f;
    float pendingScroll_ = -1.0f;
    int chartCursor_ = -1, actionCursor_ = -1;
    charts::Tip tip_;
    AdminReportsLayout layout_;
    int drawnRows_ = 0;
    // 2.132: the live curve.
    perf::TimeWindow live_;
    bool liveFps_ = true;
    std::vector<perf::Column> liveCols_, overviewCols_;
    std::vector<perf::HitchMark> liveMarks_;
    std::vector<Vec2> livePts_;
    int liveCursor_ = -1;          // the column the keyboard / gamepad points at (-1: the last one)
    bool liveKeys_ = false;        // the live curve was focused in the frame drawn last (capturesTabs)
    bool liveDrag_ = false, overviewDrag_ = false;
    float dragFromX_ = 0.0f;
    double dragFromEnd_ = 0.0;
};

}  // namespace cosmic
