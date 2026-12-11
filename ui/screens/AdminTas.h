#pragma once
// ADMINISTRATION › TAS: the machine's runs of every level shipped with the game (raids excluded)
// and every category, improved ON THIS COMPUTER (docs/TAS.md « Entraînement depuis
// ADMINISTRATION »). For each level and category: the run shipped with the game, the run
// published online (its version, when and by whom), the training time and attempts of every
// administrator for this version of the level, and where it stands: free, trained here (live),
// trained by another administrator (his lease), waiting in the queue, a faster run of this
// computer not published yet, or « À recalculer » (the level changed: the old runs are not
// comparable). « Entraîner » / « Arrêter » per pair, « Tout entraîner » (the pairs shown, those
// held by another administrator skipped), the trainings in parallel and their threads, a budget
// per pair (round-robin), « Publier » per pair and « Publier toutes les améliorations ». The
// trainings themselves live in GameServices::tasTraining (they go on when the page is left).
//
// The training curve (docs/TAS.md « Courbe d'entraînement », game/tas/TasCurve.h): each row shows
// a small step line of its best time and its attempts in short (finished, their share, the best
// time); a row selected (click, Entrée / A) opens its curve under the table (AdminTasCurve.cpp):
// the best time against the cumulative training time with its improvements, the runs published,
// the shipped and online times as reference lines, the attempts of each window (finished:
// best–worst and median; the sections reached), the rounds of cosmic_tas, and the counts of the
// whole training and of the round (finished, their times, where the others stopped). Échap / B or
// the row selected again closes it.
//
// 2.104 (docs/TAS.md « La carte du TAS »): the tabs of the row selected are « Courbe », « Carte », one
// per section of the level (DÉPART → CP1 … CPn → ARRIVÉE, its gain on the run the training started
// from under its name) and « IA ». The map and the sections take the whole page (the row selected kept
// at its top): the real level drawn small, zoomed and moved with the mouse, the keyboard and the
// gamepad, the best run and the start run, the anchor points of the trajectories with the ways they
// tried, the essayeurs live, what the memory learned there, and the advice of the administrator — a
// frame drawn on the map and words the TAS's AI understands (game/tas/TasAdvice.h), tested on a core
// of its own (AdminTasMap.cpp).
//
// 2.104 (docs/TAS.md « Configurations mémorisées », « Une configuration améliorée »): « IA » has two
// sub-tabs, « Pensées et essayeurs » and « Configurations mémorisées »: the memory of the TAS (every
// level's, this one's first), sorted, each configuration with the replay of the run where it was
// learned (the game's own rendering, played, paused, frame by frame, slowed down, looped), its inputs,
// its facts, the replay viewer at that instant, « Oublier… », comments of this computer and « On peut
// aller plus vite ici » (an advice: the configuration searched again more widely). A run that uses
// a configuration improved since is « améliorable »: in the list, on the screen's header, on the
// configuration's row (AdminTasMemory.cpp).

#include <algorithm>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/core/Paths.h"
#include "engine/rendering/Text.h"
#include "game/online/OnlineTypes.h"
#include "game/tas/TasAdvice.h"
#include "game/tas/TasMemoryFile.h"
#include "game/tas/TasProgress.h"
#include "ui/widgets/ChartView.h"
#include "ui/widgets/Charts.h"

namespace cosmic {

class GameServices;
class TasTraining;
class TasCurve;
struct TasCurveVersion;
struct TasCurveWindow;

namespace tasadmin {

/// What this computer has for a level and a category (read on a worker thread).
struct Local {
    std::string levelId, levelName, planetId, planetName;
    RunCategory category = RunCategory::AnyPercent;
    std::string hash;           // the level's ranked fingerprint here ("" unknown: not trainable)
    int64_t shippedMs = 0;      // data/tas, valid for this version (0: none)
    int64_t localMs = 0;        // this computer's trainings (<saves>/tas_local), valid for this version
    int64_t downloadedMs = 0;   // published, downloaded and verified here
    int64_t oldShippedMs = 0;   // data/tas for an older version of the level (not comparable)
    int64_t oldLocalMs = 0;     // this computer's run of an older version
};

/// The server's list (GET /admin/tas) for a pair, read for this game's version of the level.
struct Server {
    int64_t publishedMs = 0;  // the run published for this version (0: none)
    int revision = 0;
    std::string publishedAt, publishedBy;
    int64_t archiveMs = 0;  // the last run published for another version (not comparable)
    int64_t trainingMs = 0, explored = 0;
    int sessions = 0;
    std::string holder, holderSince;  // an active lease on this version
    bool mine = false;
};

struct Row {
    Local local;
    Server server;
};

enum class Status { Free, Recompute, Acquiring, Training, Stopping, Queued, HeldByOther, HeldByMe, Unpublished, Failed };

/// The pair's entry of GET /admin/tas → its runs and training for the version `hash` (with this
/// game's simulation); `pair` null: nothing on the server.
Server serverFor(const Json& pair, const std::string& hash);
/// A run of this computer faster than the one published for this version (or none published).
bool unpublished(const Row& r);
/// No run for this version of the level anywhere, but one of an older version: it must be
/// computed again (« À recalculer (niveau modifié) »), as if never trained.
bool recompute(const Row& r);
Status statusOf(const Row& r, const TasTraining& t);
/// « Libre », « À recalculer (niveau modifié) », « En entraînement par … » (French source).
std::string statusLabel(Status s);
/// The pairs of every level shipped with the game (campaign order, then the others; raids are
/// not levels of the content), the four categories each. Its own content, read with this
/// computer's online revisions (`userDir`, `server`): for a worker thread.
std::vector<Local> scanLocal(const fs::path& userDir, const std::string& server);
/// « 2 h 05 min », « 12 min 30 s », « 45 s ».
std::string durationText(int64_t ms);
/// "27/11 · 14:05" (local time) of an ISO date of the server, « — » when it is not one.
std::string stamp(const std::string& iso);
/// « dernier gain −16 ms · CP2 → CP3 »: the last improvement of the pair's curve at this version and the
/// segments where it gained (its splits against the best point before it); empty: none known.
std::string lastGainText(const TasCurve* curve, const std::string& hash);
/// A tick of the training time: « 0 », « 30 s », « 12 min », « 2 h », « 1 h 30 ».
std::string durationTick(int64_t ms);
/// « 1 234 567 » (French digit groups), « 12,3 M » / « 456 k » when compact.
std::string countText(int64_t n);
std::string compactCount(int64_t n);
/// « 0,04 % » (a share of `total`, at least two significant digits), « — » without a total.
std::string percentText(int64_t part, int64_t total);
/// The ticks of an axis: round steps (`steps`, increasing) from `lo` to `hi`, at most `maxCount`.
std::vector<int64_t> axisTicks(int64_t lo, int64_t hi, int maxCount, const std::vector<int64_t>& steps);
/// The steps of the training time (1 s … 7 days) and of a run's time (1 ms … 10 min).
const std::vector<int64_t>& durationSteps();
const std::vector<int64_t>& runTimeSteps();
/// Where the rounds of cosmic_tas start along the training time (a new session or a new round of
/// the windows, in order): its training time, its number, its window of sections (0: the whole
/// level) and whether that is known (windows of this computer; the server's do not say).
struct RoundStart {
    int64_t atMs = 0;
    int round = 0;
    int session = 0;  // the version's training session (a round's number starts again with each one)
    int focusFirst = 0, focusLast = 0;
    bool known = false;
};
std::vector<RoundStart> roundStarts(const std::vector<TasCurveWindow>& windows);
/// What a round searches: « tout le niveau », « section 4 », « sections 4 à 5 » (`tail`: with
/// « (le reste suit la meilleure course) »).
std::string focusText(int first, int last, bool tail);
/// « Tour 3 », « Tour 3 (en cours) »; with `session` > 0 (several sessions: a round's number starts
/// again with each one), « S2 · Tour 3 ».
std::string roundText(int round, bool live, int session = 0);
/// « Morts » (« Morts ou touchés » in No damage): what broke the category.
const char* brokenWord(RunCategory c);

/// 2.104 (docs/TAS.md « Une configuration améliorée »): a configuration of the memory improved since a
/// run of this computer used it — that run can go faster (« améliorable »).
struct Improvable {
    uint64_t key = 0;
    int number = 0;      // « n°17 »
    int frame = 0;       // where in the run
    int64_t gainMs = 0;  // the lead gained since the run used it
};
/// The usages of `memory` in (level, category) not brought up to their configuration yet whose run is
/// one of `runs` (the hash of its inputs up to the maneuver's end): the largest gain first.
std::vector<Improvable> improvableIn(const std::vector<TasMemoryRecord>& memory, const std::string& level, RunCategory c,
                                     const std::vector<std::vector<InputFrame>>& runs);
/// « La configuration n°17 a été améliorée (+0,042 s) : cette course peut aller plus vite. Relancez
/// l'entraînement pour la mettre à jour. » (the largest; with the count of the others).
std::string improvableText(const std::vector<Improvable>& list);
/// An advice's result in short (French): « course gardée : −0,042 s », « aucune ne rejoint plus tôt »…;
/// `tone`: 1 good, -1 bad, 0 neither.
std::string adviceResult(const TasAdvice& a, const TasAdviceState* st, int* tone);
/// 2.106 (docs/TAS.md « Où en est un conseil »): an advice's live status, read back from the progress file
/// (never assumed): « pas encore lu : l'entraînement est-il lancé ? » (no state after `unreadSeconds` s),
/// « reçu par l'IA · … », « en cours : 1 essayeur, 12 345 essais, meilleur −0,050 s », « terminé : gain de
/// 0,025 s » / « terminé : aucun gain (…) ». `tone`: 1 good, -1 bad, 0 neither.
std::string adviceLive(const TasAdvice& a, const TasAdviceState* st, double unreadSeconds, int* tone);
/// In a word or two (a frame on the map, a badge): « −0,025 s », « aucun gain », « en cours », « reçu »,
/// « pas encore lu », « envoyé ».
std::string adviceShort(const TasAdvice& a, const TasAdviceState* st, double unreadSeconds, int* tone);
/// The time an advice gained for real: its run verified and kept (ms; 0: none).
int64_t adviceGainMs(const TasAdviceState* st);
/// « −0,12 s », « +0,05 s » (two decimals: a badge).
std::string shortDelta(int64_t ms);
/// 2.106: which essayeurs try in section `k` (0-based) now: those whose live try is in it (by its clock on
/// the best run's splits), the others by the sections they search. 2.113: an essayeur on the whole level that
/// says nothing of where it is (the refinement of a whole run) is in none of them — never in every one.
int essayeursIn(const TasProgress& p, int k);
bool workerIn(const TasProgress& p, const TasWorker& w, int k);
/// 2.113: what the training does now, in one line (the header of the training's tabs, « IA »): « Phase 1 · première
/// course complète : le faisceau cherche section par section (section 3/7) », then « Phase 2 · amélioration… ».
std::string trainingPhaseText(const TasProgress& p);

/// 2.106 (docs/TAS.md « Meilleure course »): where the best run gains or loses on a reference (the TAS the
/// level shows today): its gap curve (game/ghost/ReplayGap.h, from both replays' recorded trajectories and
/// their splits) cut into stretches where it keeps changing the same way, each with its delta, its time on
/// the best run and where Nova is then.
struct GapMark {
    double t = 0.0;       // the best run's time (s) at its middle
    double from = 0.0, to = 0.0;
    int64_t deltaMs = 0;  // what it gains (<0) or loses (>0) over that stretch
    Vec2 at;              // Nova's feet then (world px)
    int section = 0;      // 0-based
    int advice = 0;       // the advice whose kept run changed the best run there (its frame holds it), 0: none
};
/// The stretches of `samples` (time, gap ms) where the gap moves by `minMs` or more one way (the samples in
/// time order); `feetAt(t)`, `sectionAt(t)` place each one.
std::vector<GapMark> gapMarks(const std::vector<std::pair<double, int64_t>>& samples, int64_t minMs, const std::function<Vec2(double)>& feetAt,
                              const std::function<int(double)>& sectionAt);
/// The runs of this computer of every pair `memory` has an improvable usage in (its own trainings', the
/// downloaded, the shipped: their replays read), the improvable ones by pair key: for a worker thread.
std::map<std::string, std::vector<Improvable>> scanImprovable(const std::vector<TasMemoryRecord>& memory, const std::vector<Local>& pairs);

}  // namespace tasadmin

/// What draw() placed (the fit tests): every text with its box and size, every button.
struct AdminTasLayout {
    struct Text {
        Rect r;
        std::string text;
        float size = 0.0f;
        FontFace face = FontFace::Body;
        bool verbatim = false;
    };
    Rect inner, list;
    std::vector<Text> texts;
    std::vector<Rect> buttons;
    int rowsDrawn = 0;
    int sparklines = 0;  // rows with a curve drawn
    // The curve of the row selected (empty when closed): its panel, the best time's plot, the
    // strip of the sections reached, the counts.
    Rect detail, plot, strip, stats;
    int pointsDrawn = 0, windowsDrawn = 0, roundsDrawn = 0, referenceLines = 0;
    int gainMarks = 0;  // a CP tab: the improvements marked where the segment ending at it changed
    int referenceGaps = 0;  // a CP tab: the lines « CPk : TAS +x s sur <guide> » of the stats
    // « Arrêts par section »: unfolded or not, its section rows on screen, the region they scroll in,
    // the arrival row (pinned under it), the control that unfolds / folds it.
    bool stopsOpen = false;
    int stopRows = 0;
    Rect stopsList, stopsArrival, stopsToggle;
    bool emptyCurve = false;  // « jamais entraînée » / no point yet
    // 2.98: the tabs above the chart (« TOUT », CP1…), the cloud's points drawn (and kept), the
    // zoom: its view, the overview shown while zoomed, « Réinitialiser le zoom ».
    std::vector<Rect> tabs;
    int cloudDrawn = 0, cloudKept = 0, offView = 0;
    charts::ChartView view;
    Rect minimap, zoomReset;
    int xTicks = 0, yTicks = 0;
    // 2.101: the progress (the ruler's labels, the segments' rows) and the TAS's mind (its panel,
    // the thoughts, essayeurs and memory entries drawn).
    int rulerMarks = 0, segmentRows = 0;
    int mindTab = -1;  // the tab « IA » (a short column: the mind apart), else -1
    Rect mind;
    int thoughtsDrawn = 0, workersDrawn = 0, memoryDrawn = 0;
    Rect essayeurs;  // 2.109: the live panel's « − / + essayeurs » (empty: not shown)
    // 2.104: the tabs (« Courbe », « Carte », the sections, « IA »), the page they take, the map (its
    // view, its overview, its layers, its panel), a section (its cards, its map, its timeline, its list),
    // the advice's popover; what was drawn on them.
    int mapTab = -1, firstSectionTab = -1, sectionTabs = 0;
    bool fullPage = false, levelDrawn = false;
    Rect map, overview, side, popover, sectionCards, timeline;
    Rect sectionTheory;  // 2.111: a section's « plancher · meilleur · actuel » strip (empty: none)
    Rect phaseLine;      // 2.113: the training's phase under the tabs (empty: no training)
    Rect assemblyBand;   // 2.114: a section's line of the assembly (empty: none), its parts drawn
    int assemblyParts = 0;
    int anchorsDrawn = 0, spotsDrawn = 0, livePaths = 0, adviceDrawn = 0, adviceChips = 0, layerToggles = 0, statCards = 0, bestTries = 0;
    int timelineBars = 0, sectionBorders = 0, overviewTicks = 0, memoryMarks = 0, mapLabels = 0;
    // 2.104: « IA » (its sub-tabs) › « Configurations mémorisées »: the list (its rows), the detail (the
    // replay played, its controls, the inputs, the facts, the comments), the alarms « améliorable ».
    int mindSub = -1;
    std::vector<Rect> mindSubTabs;
    Rect memList, memDetail, clip, clipControls, inputs, facts, comments;
    int memoryRows = 0, inputRows = 0, improvableMarks = 0, commentsDrawn = 0, thumbs = 0;
    bool clipShown = false;  // the game's rendering of the replay drawn (else why not, said)
    // 2.106: the tabs' badges (essayeurs trying there, a gain not seen yet), « Concentrer les essayeurs ici »,
    // the advice's live status drawn; the configurations' real map (rows, detail), « essayée 3 fois sans gain »
    // and « Réessayer »; « Meilleure course » (its header, replay, map, timeline, circles, advice marks).
    int tabBadges = 0, gainBadges = 0, adviceStatus = 0;
    Rect focusButton;
    int configMaps = 0, givenUpMarks = 0;
    bool configMapShown = false;
    Rect retryButton, memModes;
    int bestTab = -1;
    Rect bestHeader, bestReplay, bestMap, bestTimeline, bestSections;
    Rect bestPotential;  // 2.109: « Potentiel (meilleures sections) » (empty: none measured)
    int bestCircles = 0, bestAdviceMarks = 0, bestSectionRows = 0;
    bool bestShown = false;  // the best run's replay drawn by the game
    // « À propos » (AdminTasAbout.cpp): the button on « IA », the window (its list of topics, its
    // text area, « Fermer »), the topic shown, its diagram, the font size its text was fitted at; while
    // it is open `texts` and `buttons` hold the window's only (what is under its veil is not placed).
    Rect aboutButton, about, aboutNav, aboutBody, aboutClose, aboutDiagram;
    std::vector<Rect> aboutTopics;
    int aboutTopic = -1, aboutShapes = 0;
    float aboutFont = 0.0f;
    // 2.122 (docs/TAS.md « Conseiller l'IA »): in the advice's bubble, the help under the words not understood
    // (« Voulais-tu dire… »: its rows, the suggestions drawn) and « Mots compris »; the dictionary's window (its box,
    // its list, « Fermer », the notions, words learned and words to add drawn; while it is open `texts` and `buttons`
    // hold the window's only).
    int adviceHelpRows = 0, adviceSuggestions = 0;
    Rect wordsButton;
    Rect words, wordsList, wordsClose;
    int wordsNotions = 0, wordsLearned = 0, wordsOrange = 0, wordsCategories = 0;
};

class AdminTas {
public:
    AdminTas(GameServices& g, std::function<void(const std::string&, bool)> say, std::function<bool(const ApiResult&)> lostRole);
    ~AdminTas();

    /// The tab is shown: the pairs read on a worker thread, the server's list asked for.
    void enter(bool force = false);
    /// The tests: the progress file of a training shown as if the selected pair were training.
    void setPreviewProgress(std::optional<TasProgress> p) { previewProgress_ = std::move(p); }
    /// 2.104, the tests: the runs' paths file and the advice sent of that training.
    void setPreviewRuns(std::optional<TasRuns> r) { previewRuns_ = std::move(r); }
    void setPreviewAdvice(std::vector<TasAdvice> a) { previewAdvice_ = std::move(a); }
    /// 2.104: the advice's frame drawn (world px) and its popover opened with `text` (the tests,
    /// as a drag of the mouse then typing do).
    void openAdvice(const Rect& world, const std::string& text);
    bool adviceOpen() const { return advice_.open; }
    /// « À propos » on « IA »: the window that explains the TAS's AI (7 topics; Échap / B / « Fermer » close it).
    bool aboutOpen() const { return aboutOpen_; }
    int aboutTopic() const { return aboutTopic_; }
    void openAbout(int topic = 0);
    void closeAbout() { aboutOpen_ = false; }
    /// 2.122: « Mots compris » (the dictionary of the advice's words, AdminTasWords.cpp), or « Apprendre ce mot » for
    /// `learn` (the window then picks the notion it means); Échap / B / « Fermer » close it.
    void openWords(const std::string& learn = {});
    void closeWords();
    bool wordsOpen() const { return wordsOpen_; }
    const std::string& wordsLearning() const { return wordsLearn_; }
    /// The words learned and the words not understood counted on this computer (<user dir>/tas/advice_words.json,
    /// read once); `learnWord` / `forgetWord` write it at once (false and `why` when refused).
    const TasAdviceWords& adviceWords();
    bool learnWord(const std::string& word, const std::string& notion, std::string* why = nullptr);
    void forgetWord(const std::string& word);
    /// The draft of the advice's bubble as understood now (the tests).
    const TasAdvice& adviceDraft() const { return advice_.draft; }
    const std::vector<std::string>& adviceUnknown() const { return advice_.unknown; }
    const std::vector<TasAdviceFix>& adviceFixes() const { return advice_.fixes; }
    const std::vector<std::string>& adviceNotes() const { return advice_.notes; }
    const std::string& adviceText() const { return advice_.text; }
    void setAboutTopic(int topic) { aboutTopic_ = std::clamp(topic, 0, kAboutTopics - 1); }
    static constexpr int kAboutTopics = 7;
    void closeAdvice() {
        advice_ = AdviceDraft{};
        framing_ = Framing::None;
    }
    /// The map's view (world px shown, the tests): its centre and scale (screen px per world px).
    struct MapView {
        float cx = 0.0f, cy = 0.0f, scale = 0.0f;
        bool set = false;
    };
    MapView& mapView() { return mapView_; }
    /// 2.104, the tests: the memory as if read from its file, the sub-tab of « IA » (0: thoughts, 1: the
    /// configurations), the configuration shown, the runs « améliorable » of a pair (its key).
    void setPreviewMemory(std::vector<TasMemoryRecord> m) { previewMemory_ = std::move(m); }
    void setMindSub(int s) { mindSub_ = s; }
    void selectMemory(uint64_t key) { memSel_ = key; }
    /// 2.106: the configuration's detail on its map (0) or its replay (1).
    void setMemMode(int m) { memMode_ = m; }
    void setImprovable(const std::string& pairKey, std::vector<tasadmin::Improvable> v) { improvable_[pairKey] = std::move(v); }
    /// The replay of the configuration shown: ready (its frame now, its frames), playing.
    bool clipReady() const;
    int clipFrame() const;
    void draw(const Rect& inner);
    const AdminTasLayout& lastLayout() const { return layout_; }

    /// The pairs as scanLocal() gives them (tests), and the server's list (GET /admin/tas → data:
    /// its curves taken into this computer's, GameServices::tasTraining.curves()).
    void setLocal(std::vector<tasadmin::Local> local);
    void applyServer(const Json& data);
    /// GET /admin/tas/{level}/{category}/curve → data: the windows of attempts of every version too.
    void applyCurve(const Json& data);
    std::vector<tasadmin::Row> rows() const;

    /// The curve of a pair opened under the table (`levelId` empty: closed).
    void select(const std::string& levelId, RunCategory c);
    bool selected(const std::string& levelId, RunCategory c) const { return !selLevel_.empty() && selLevel_ == levelId && selCat_ == c; }
    /// Échap / B closes the curve first (ADMINISTRATION does not leave).
    bool capturesBack() const { return !selLevel_.empty(); }
    /// 2.104: the advice's popover or the framing has the keys (text typed, Échap / B cancels it).
    bool capturesKeys() const { return advice_.open || framing_ != Framing::None || forgetAsk_ != 0 || aboutOpen_ || wordsOpen_; }
    /// The curve's tabs have the keyboard / gamepad focus: LB / RB are theirs (not ADMINISTRATION's).
    bool capturesTabs() const { return !selLevel_.empty() && (tabsFocused_ || capturesKeys()); }
    /// The curve's tab (0: « TOUT », k: CPk) and its zoomed view (the tests).
    int curveTab() const { return cpTab_; }
    void setCurveTab(int tab) { cpTab_ = std::max(0, tab); }
    charts::ChartView& curveView(int tab);
    /// « Arrêts par section » unfolded (every section, scrolled) or folded (the busiest ones).
    void setStopsOpen(bool open) { stopsOpen_ = open; }
    /// The tooltip of the curve (a point, a window of attempts), over everything: drawn last.
    void drawTooltip();
    const charts::Tip& tip() const { return tip_; }
    const charts::Tip& rowTip() const { return rowTip_; }

private:
    void loadServer();
    void loadCurve();
    void drawDetail(const tasadmin::Row& row, const Rect& area);
    void drawStats(const tasadmin::Row& row, const TasCurveVersion* v, const Rect& r, bool training, int round, int focusFirst, int focusLast);
    /// 2.101: « TOUT »: the progress (AdminTasMind.cpp); `live`: the training's progress file (none: not training).
    void drawProgressPanel(const tasadmin::Row& row, const TasCurveVersion* v, const Rect& r, bool training, int round, int focusFirst, int focusLast,
                           const TasProgress* live);
    /// 2.101: the TAS's mind under the curve: its thoughts, its essayeurs, its memory.
    void drawMind(const TasProgress& p, const Rect& r);
    /// 2.104 (AdminTasMap.cpp): the tabs of the row selected, what each one is.
    enum class TabKind { Curve, Map, Section, Mind, Best };
    struct TabInfo {
        TabKind kind = TabKind::Curve;
        int section = 0;  // a section's (0-based)
    };
    std::vector<TabInfo> tabsOf(const tasadmin::Row& row) const;
    bool fullPageTab(const tasadmin::Row& row) const;
    /// The data of the map: the training's progress (live, or the tests'), its runs' paths, its advice sent.
    const TasProgress* mapProgress(const tasadmin::Row& row) const;
    const TasRuns* mapRuns(const tasadmin::Row& row) const;
    std::vector<TasAdvice> adviceSent(const tasadmin::Row& row) const;
    bool canAdvise(const tasadmin::Row& row, std::string* why = nullptr) const;
    /// The tabs' row (two lines each: its name, its gain), at the top of the panel; returns its height.
    float drawTabs(const tasadmin::Row& row, const Rect& r, const std::vector<TabInfo>& tabs);
    void drawMapTab(const tasadmin::Row& row, const Rect& r);
    void drawSectionTab(const tasadmin::Row& row, const Rect& r, int section);
    /// 2.114 (docs/TAS.md « L'assemblage des meilleures sections »): a section's line of the assembly — the sum of the best
    /// section times of the runs the training played, next to the best run (`bestMs`; `bestHere`: its time on this
    /// section, 0: unknown), this section's best among them, the fastest run assembled — the parts that fit, measured, in
    /// one row of `r`; its tooltip, each section's. Returns the height used.
    float drawAssemblyBand(const TasProgress& p, int64_t bestMs, int64_t bestHere, int checkpoints, int section, const Rect& r);
    /// The level drawn in `dst` for the view `v` (loaded the first time, its terrain baked over frames).
    bool drawLevel(const std::string& levelId, const Rect& dst, const MapView& v);
    /// The overlays of the map in `dst` (the best run, the start run, anchors, live tries, memory,
    /// advice, sections); `section` >= 0: a section's map (its places, the top 3 labelled).
    void drawOverlays(const tasadmin::Row& row, const Rect& dst, const MapView& v, int section);
    /// Zoom, pan, framing with the mouse, the keyboard and the gamepad over `dst`.
    void mapInput(const std::string& id, const Rect& dst, MapView& v, const Rect& world, bool sectionMap);
    void drawOverview(const tasadmin::Row& row, const Rect& r);
    void drawMapSide(const tasadmin::Row& row, const Rect& r);
    void drawAdvicePopover(const tasadmin::Row& row, const Rect& bounds);
    /// 2.106: the enemies the advice's words can name: those whose spawn is in `frame`, and those of the arenas
    /// it touches (the level of the map).
    std::vector<TasAdviceEnemy> adviceEnemies(const Rect& frame) const;
    /// The enemy under a point of the map (world px), within `radius` px: its spawn object, else "".
    std::string enemyAt(Vec2 world, float radius) const;
    /// How long the advice `id` of the pair has waited for its state (s since first drawn without one).
    double adviceUnread(const tasadmin::Row& row, int id, const TasAdviceState* st);
    /// 2.106 (AdminTasBest.cpp): « Meilleure course »: the best run of the training, played, against the TAS shown today.
    void drawBestTab(const tasadmin::Row& row, const Rect& r);
    struct BestView;
    std::shared_ptr<BestView> best_;
    /// 2.106: the level of the map (its world, its renderer) for `levelId`, loaded once and kept (a few levels:
    /// the configurations of other levels drawn too); nullptr while it loads.
    struct LevelView;
    LevelView* levelFor(const std::string& levelId);
    /// The level drawn in `dst` for the view `v` from a view already loaded (drawLevel's own drawing).
    bool drawLevelView(LevelView& L, const Rect& dst, const MapView& v);
    /// 2.106: a configuration on the real map — the level around its place, the way its maneuver goes — in `r`
    /// (`view`: pan and zoom of the detail, none: a row's fixed crop); false when its level or place is not known.
    bool drawConfigMap(const TasMemoryRecord& e, const Rect& r, MapView* view, const std::string& id);
    /// « Réessayer » a usage given up (the trainings under way told, the file written on a thread).
    bool retryUsage(const TasMemoryRecord& e, const TasMemoryUsage& u, std::string* why);
    /// The popover's rect in `bounds` (beside its frame); the powers the words can name (the content's, French and English).
    Rect adviceRect(const Rect& bounds) const;
    std::vector<TasAdvicePower> advicePowers() const;
    bool levelReady(const std::string& levelId) const;
    /// The whole level (its bounds) and a section's box on the best run (world px).
    Rect levelBox(const std::string& levelId) const;
    Rect sectionBox(const tasadmin::Row& row, int section) const;
    /// A toggle chip (a swatch, a label): returns its width; `on` flipped when clicked.
    float layerChip(const std::string& id, float x, float y, float h, const std::string& label, Color swatch, bool& on, float maxRight);
    /// Text wrapped to `w` at `size`, at most `lines` lines, from `y` (returns the height used).
    float paragraph(const std::string& t, float x, float y, float w, float size, Color c, int lines, FontFace face = FontFace::Body, bool verbatim = false);
    /// 2.104 (AdminTasMemory.cpp): « IA » and its sub-tabs; « Configurations mémorisées »: the list,
    /// a row (its drawing of the situation), the detail, the replay and its controls, the inputs.
    void drawMindTab(const tasadmin::Row& row, const Rect& r, const TasProgress* mind);
    void drawMemoryTab(const tasadmin::Row& row, const Rect& r);
    void drawMemoryDetail(const tasadmin::Row& row, const TasMemoryRecord& e, const Rect& r);
    void drawConfigThumb(const TasMemoryRecord& e, const Rect& r, Color c);
    void drawClip(const TasMemoryRecord& e, const Rect& r);
    float drawClipControls(const Rect& r);
    void drawInputs(const TasMemoryRecord& e, const Rect& r);
    float drawMemoryComments(const tasadmin::Row& row, const TasMemoryRecord& e, const Rect& r);
    /// A segment of a segmented control (`on`: chosen); true when chosen by a click, Entrée / A.
    bool segment(const std::string& id, const Rect& r, const std::string& label, bool on, float size = 13.5f);
    /// The small pill « améliorable » (its tooltip: improvableText); returns its width (0: no room).
    float improvablePill(const std::string& id, float x, float cy, float maxW, const std::vector<tasadmin::Improvable>& list);
    /// The memory's file and the comments read on a thread (again when the file changed), the runs
    /// « améliorable » scanned on a thread after them.
    void pollMemory();
    const std::vector<TasMemoryRecord>& memoryEntries() const { return previewMemory_ ? *previewMemory_ : memory_; }
    /// The advice « On peut aller plus vite ici » sent for a configuration (the training under way's),
    /// where it stands; nullptr: none.
    const TasAdvice* configAdvice(const tasadmin::Row& row, uint64_t key, const TasAdviceState** st) const;
    bool forgetConfig(const TasMemoryRecord& e, std::string* why);
    void openClipInViewer(const TasMemoryRecord& e);
    void publish(const tasadmin::Row& r, std::function<void(bool)> done);
    void publishNext();
    std::vector<const tasadmin::Local*> shown() const;
    void drawToolbar(float& y);
    void drawRow(const tasadmin::Row& row, const Rect& r, float actionsW);
    void text(const std::string& t, const Rect& box, float size, Color c, FontFace face = FontFace::Body, Align a = Align::Left, bool verbatim = false);
    bool button(const std::string& id, const Rect& r, const std::string& label, bool enabled, bool primary = false, bool danger = false);
    /// 2.109: « − / + essayeurs » (the toolbar, the live panel): kept, sent to the training under way (said).
    void setEssayeurs(int n);

    GameServices& g_;
    std::function<void(const std::string&, bool)> say_;
    std::function<bool(const ApiResult&)> lostRole_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);

    std::vector<tasadmin::Local> local_;
    std::future<std::vector<tasadmin::Local>> scan_;
    bool scanned_ = false, rescan_ = false;
    Json server_ = Json::object();  // GET /admin/tas
    bool serverLoaded_ = false, serverBusy_ = false;
    std::string serverError_;
    float serverT_ = -100.0f;
    bool toolFound_ = false;

    int category_ = -1;  // filter: -1 all, else the index in kAllCategories
    int planet_ = -1;    // filter: -1 all, else the index in planets()
    bool activeOnly_ = false;
    std::vector<std::pair<std::string, std::string>> planets() const;  // id, name

    std::vector<std::pair<std::string, RunCategory>> publishQueue_;
    bool publishing_ = false;
    int published_ = 0, publishFailed_ = 0;

    // The curve opened: its pair, the version looked at (0: this game's, then the older ones),
    // the keyboard cursors (a point, a window), the tooltip, its windows asked for every 30 s.
    std::string selLevel_;
    RunCategory selCat_ = RunCategory::AnyPercent;
    int selVersion_ = 0;
    int pointCursor_ = -1, windowCursor_ = -1;
    // 2.98: the tab (0: « TOUT », k: CPk), each tab's zoomed view and keyboard reticle (data
    // units: training ms, time ms), a drag of the mouse on the chart (pan, or a rectangle to zoom
    // into), the tabs focused last frame.
    int cpTab_ = 0;
    std::vector<charts::ChartView> views_;
    struct Reticle {
        bool set = false;
        double x = 0.0, y = 0.0;
    };
    std::vector<Reticle> reticles_;
    enum class Drag { None, Pan, Box };
    Drag drag_ = Drag::None;
    Vec2 dragFrom_;
    charts::ChartView dragView_;
    bool tabsFocused_ = false;
    bool scrollToSel_ = false;
    charts::Tip tip_;
    charts::Tip rowTip_;  // a row's tooltip (why « Publier » is grey), drawn with the curve's
    std::map<std::string, int64_t> seenBest_;  // per pair in training: the best time verified last seen (a new one: read the folder again)
    bool curveBusy_ = false;
    float curveT_ = -100.0f;
    bool inList_ = false;  // drawing the rows (their scroll region cuts what is out of it)
    Rect textClip_;        // a scroll region of the curve's panel being drawn: what it cuts is not placed
    std::optional<TasProgress> previewProgress_;  // setPreviewProgress (the tests: a training's file without a training)
    std::optional<TasRuns> previewRuns_;
    std::vector<TasAdvice> previewAdvice_;
    // 2.104: the map and the sections (AdminTasMap.cpp): their views, the level drawn small, the
    // layers shown, the framing of an advice and its popover.
    MapView mapView_, secView_;
    int secViewOf_ = -1;
    std::shared_ptr<LevelView> levelView_;  // (shared: its type is AdminTasMap.cpp's)
    std::vector<std::shared_ptr<LevelView>> levelCache_;  // 2.106: the other levels drawn lately (a few)
    // 2.106: per pair, each section's best time when its tab was last seen (a gain since: its badge); per advice
    // (pair key + id), when it was first drawn without a state (« pas encore lu »).
    std::map<std::string, std::vector<int64_t>> sectionSeen_;
    std::map<std::string, float> adviceUnread_;
    // 2.106: the configuration's map in the detail (its view, the configuration it is of), « Carte » / « Replay ».
    MapView memMapView_;
    uint64_t memMapKey_ = 0;
    int memMode_ = 0;
    bool memDrag_ = false;  // the configuration's map dragged with the mouse (from where, the view then)
    Vec2 memDragFrom_;
    MapView memDragView_;
    int bestAdviceOpen_ = 0;  // « Meilleure course »: the advice opened from its circle (its id, 0: none)
    bool layers_[6] = {true, false, true, true, true, true};  // best, start, anchors, live, memory, advice
    bool secLayers_[4] = {true, true, true, true};            // best, start, anchors, live
    bool usefulOnly_ = true;
    enum class Framing { None, Armed, Drawing };
    Framing framing_ = Framing::None;
    bool framingSection_ = false;
    Vec2 frameFrom_;  // world
    Rect frameWorld_;
    enum class MapDrag { None, Pan };
    MapDrag mapDrag_ = MapDrag::None;
    bool mapDragSection_ = false;
    Vec2 mapDragFrom_;
    MapView mapDragView_;
    Rect popRect_;           // the popover's rect this frame (the map's labels keep off it)
    std::string viewLevel_;  // the level the views were fitted to
    struct AdviceDraft {
        bool open = false, section = false;
        Rect world;
        std::string text, parsedFor, error;
        TasAdvice draft;
        std::vector<std::string> unknown;
        bool focusText = false;
        std::string clicked;     // 2.106: the enemy clicked on the map to open it (its spawn object)
        std::string unresolved;  // « none » / « several »: the enemy of a « tue X » not told
        // 2.122: the words corrected, what cannot be done (orange), the words whose correction was refused (kept as
        // typed), the suggestions of each word not understood (« Voulais-tu dire… »).
        std::vector<TasAdviceFix> fixes;
        std::vector<std::string> notes, asTyped;
        std::vector<std::vector<std::string>> suggest;
    } advice_;
    float pulse_ = 0.0f;
    // 2.104: « IA » › « Configurations mémorisées » (AdminTasMemory.cpp): the sub-tab, the memory's
    // file read (its time and size: read again when they change), the comments, the runs « améliorable »
    // by pair, the list's scope (0: this level, 1: every level) and order, the configuration shown,
    // the comment being written, « Oublier… » asked (its key), the replay played.
    int mindSub_ = 0;
    std::vector<TasMemoryRecord> memory_;
    bool memoryLoaded_ = false;
    std::future<std::vector<TasMemoryRecord>> memoryRead_;
    fs::file_time_type memoryTime_{};
    uintmax_t memorySize_ = 0;
    float memoryT_ = -100.0f;
    std::optional<std::vector<TasMemoryRecord>> previewMemory_;
    TasMemoryComments comments_;
    bool commentsLoaded_ = false;
    std::future<TasMemoryComments> commentsRead_;
    float commentsRetryT_ = 0.0f;  // a reading that failed: tried again from then (ui.time())
    std::map<std::string, std::vector<tasadmin::Improvable>> improvable_;
    std::future<std::map<std::string, std::vector<tasadmin::Improvable>>> improvableRead_;
    bool improvableStale_ = false;
    std::future<bool> memoryWrite_;
    int memScope_ = 0, memSort_ = 0;
    uint64_t memSel_ = 0;
    std::string commentDraft_;
    uint64_t forgetAsk_ = 0;
    struct ClipView;
    std::shared_ptr<ClipView> clip_;  // (shared: its type is AdminTasMemory.cpp's)
    std::vector<std::shared_ptr<ClipView>> clipsLeft_;  // replays left while still read (dropped once read: never waited for)
    bool stopsOpen_ = false;  // « Arrêts par section »: every section unfolded (scrolled), or the busiest ones
    // « À propos » (AdminTasAbout.cpp): open, the topic, just opened (its first frame ignores the click that
    // opened it), the focus still to give, the font size found for each topic (per size of its area and language).
    bool aboutOpen_ = false, aboutFresh_ = false;
    int aboutTopic_ = 0, aboutFocus_ = 0;
    std::map<std::string, float> aboutFit_;
    void drawAbout();
    // 2.122: « Mots compris » (AdminTasWords.cpp): open, just opened, the word being learned (empty: the dictionary),
    // the focus still to give, the words of this computer (read once), what a learning refused said.
    bool wordsOpen_ = false, wordsFresh_ = false, wordsLoaded_ = false;
    std::string wordsLearn_, wordsWhy_;
    int wordsFocus_ = 0;
    TasAdviceWords words_;
    void drawWords();
    void saveWords();
    /// The words a suggestion replaces in the advice's text (the first time `typed` is written there).
    void replaceAdviceWord(const std::string& typed, const std::string& with);
    float drawAboutTopic(int topic, const Rect& r, float fs, bool draw);

    AdminTasLayout layout_;
};

}  // namespace cosmic
