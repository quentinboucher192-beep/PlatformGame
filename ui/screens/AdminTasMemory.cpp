// ADMINISTRATION › TAS › « IA », 2.104 (docs/TAS.md « Configurations mémorisées », « Une configuration
// améliorée »): two sub-tabs —
//   * « Pensées et essayeurs »: the TAS's mind of the training under way (AdminTasMind.cpp);
//   * « Configurations mémorisées »: the memory of the TAS as cosmic_tas keeps it (<user dir>/tas/
//     memory.json, read on a thread, again when it changes): this level's configurations or every
//     level's (this one's first), sorted by lead, uses, total gain or date; each row a drawing of the
//     situation (the ground, its gap or step, the jumps), its name, the situation and the maneuver,
//     its lead. The one selected: the REAL replay of the run where it was learned — the run kept by the
//     tool (memory_runs/<hash>.cprz), its maneuver played in it where it was found (the frames the tool
//     recorded), the game's own world and renderer from a little before to a little after (played,
//     paused, frame by frame, ×0,25 / ×0,5 / ×1, looped) —, its inputs along the clip with the frame
//     shown, its facts, the game's replay viewer at that instant, « Oublier… » (confirmed; the training
//     under way told too), the comments of this computer and « On peut aller plus vite ici »: an advice
//     to the training under way, which searches the configuration again more widely on a core of its
//     own and replaces its maneuver only by a faster one (its progress and result shown here).
// A run of this computer that uses a configuration improved since (the usages the tool records) is
// « améliorable »: on its row of the list, on the screen's header and on the configuration's row, with
// what was gained (improvableText); the next training of the pair applies the new maneuver first.
// Every text measured (AdminTas::text fits and elides; wrapped paragraphs cut at their lines).

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <future>
#include <optional>
#include <set>

#include "engine/core/FileUtil.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/core/Log.h"
#include "engine/core/Tasks.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/ghost/GhostStore.h"
#include "game/ghost/ReplayPlayback.h"
#include "game/tas/TasFile.h"
#include "game/tas/TasTraining.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/AdminTas.h"
#include "ui/screens/AdminTasParts.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/Charts.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

using namespace tasadmin;

/// The replay of the configuration shown: the run where it was learned (read on a thread), its
/// maneuver played in it, simulated by the game (ReplayPlayback: any frame, back and forth), drawn by
/// its renderer.
struct AdminTas::ClipView {
    struct Loaded {
        std::optional<ReplayData> replay;
        std::optional<LevelData> level;
        std::string error;
    };
    uint64_t key = 0;
    int state = 0;    // 1: read on a thread, 2: ready, 3: unavailable (why)
    std::string why;  // French
    std::future<Loaded> reading;
    std::string mount;
    LevelData level;
    ReplayData replay;  // (before playback: it outlives it)
    std::unique_ptr<ReplayPlayback> playback;
    GameRenderer renderer;
    size_t terrainLeft = 1;
    uint32_t from = 0, to = 0, spot = 0, join = 0;  // the clip, the maneuver (ticks)
    double atClock = 0.0;                           // the run's clock at the clip's start (the replay viewer)
    bool playing = true, loop = true;
    int speed = 2;  // ×0,25, ×0,5, ×1
    float acc = 0.0f;
    ~ClipView() {
        playback.reset();
        if (reading.valid()) reading.wait();
    }
};

namespace {

const Color kGreen{95, 227, 138, 255};
const Color kViolet{180, 140, 255, 255};
const Color kCyan{89, 215, 255, 255};
const Color kGold{255, 207, 90, 255};
const Color kPink{255, 107, 213, 255};
const Color kWarn{255, 176, 64, 255};
const Color kAlarm{255, 120, 110, 255};
const Color kCard{18, 25, 51, 240};
const Color kCardLine{39, 50, 92, 255};
const Color kInk{10, 15, 34, 255};
constexpr float kSpeeds[3] = {0.25f, 0.5f, 1.0f};
constexpr const char* kSpeedLabels[3] = {"×0,25", "×0,5", "×1"};
constexpr int kClipBefore = 90, kClipAfter = 90;  // frames shown before the maneuver, after its join

/// « 3,158 s », « +3,158 s » (the French decimal comma).
std::string seconds(int64_t ms, bool sign) {
    char b[40];
    std::snprintf(b, sizeof b, "%s%.3f s", ms < 0 ? "−" : sign && ms > 0 ? "+" : "", static_cast<double>(ms < 0 ? -ms : ms) / 1000.0);
    std::string s = b;
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

std::string decimal1(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.1f", v);
    std::string s = b;
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

/// The bits of the inputs drawn on the timeline.
constexpr uint32_t bit(Action a) { return 1u << static_cast<int>(a); }
constexpr uint32_t kPowerBits = bit(Action::Dash) | bit(Action::Wave) | bit(Action::Shield) | bit(Action::Impulse) | bit(Action::Teleport) | bit(Action::Special) |
                                bit(Action::PowerSlot1) | bit(Action::PowerSlot2) | bit(Action::PowerSlot3) | bit(Action::PowerSlot4) | bit(Action::PowerSlot5) |
                                bit(Action::PowerSlot6) | bit(Action::PowerSlot7) | bit(Action::PowerSlot8);

/// The frames of a maneuver from its description (an entry learned before its frames were kept), as
/// the tool plays it (tools/tas/Trajectory.cpp Walker::frame): the direction held, the jumps held their
/// frames (0: to the end), Down the frame of the slide, the power's key its frames.
std::vector<InputFrame> framesOf(const TasManeuver& m) {
    const int dirBit = m.dir < 0 ? static_cast<int>(Action::MoveLeft) : static_cast<int>(Action::MoveRight);
    int end = 30;
    auto upTo = [&](int a, int len) { end = std::max(end, a + std::max(1, len) + 20); };
    if (m.pressAt >= 0) upTo(m.pressAt, m.hold > 0 ? m.hold : 30);
    const int second = m.pressAt >= 0 && m.hold > 0 && m.gap >= 0 ? m.pressAt + m.hold + m.gap : -1;
    if (second >= 0) upTo(second, m.hold2 > 0 ? m.hold2 : 30);
    if (m.slideAt >= 0) upTo(m.slideAt, 1);
    if (m.keyAt >= 0) upTo(m.keyAt, m.keyHold);
    end = std::min(end, 600);
    std::vector<InputFrame> out(static_cast<size_t>(end));
    for (int f = 0; f < end; ++f) {
        InputFrame& x = out[static_cast<size_t>(f)];
        x.held |= 1u << dirBit;
        auto held = [&](int at, int len) { return at >= 0 && f >= at && (len <= 0 || f < at + len); };
        if (held(m.pressAt, m.hold)) x.held |= bit(Action::Jump);
        if (second >= 0 && held(second, m.hold2)) x.held |= bit(Action::Jump);
        if (m.slideAt >= 0 && f == m.slideAt) x.held |= bit(Action::MoveDown);
        if (m.keyAt >= 0 && held(m.keyAt, m.keyHold)) x.held |= bit(Action::Dash);
    }
    return out;
}

/// The resources' mount of a level (its own assets) while the clip loads, simulates and draws.
struct ResourceMount {
    ResourceManager& res;
    bool on = false;
    ResourceMount(ResourceManager& r, const std::string& m) : res(r) {
        if (!m.empty()) res.pushMount(Paths::fromUtf8(m)), on = true;
    }
    ~ResourceMount() {
        if (on) res.popMount();
    }
};

}  // namespace

// ------------------------------------------------------------------ « améliorable »

namespace tasadmin {

std::vector<Improvable> improvableIn(const std::vector<TasMemoryRecord>& memory, const std::string& level, RunCategory c,
                                     const std::vector<std::vector<InputFrame>>& runs) {
    std::vector<Improvable> out;
    for (const TasMemoryRecord& e : memory)
        for (const TasMemoryUsage* u : e.improvable()) {
            if (u->level != level || u->category != c) continue;
            bool match = false;
            for (const auto& run : runs)
                if (run.size() >= static_cast<size_t>(u->end) && tasInputsHash(run, static_cast<size_t>(u->end)) == u->hash) match = true;
            if (!match) continue;
            if (std::any_of(out.begin(), out.end(), [&](const Improvable& x) { return x.key == e.key && x.frame == u->frame; })) continue;
            out.push_back({e.key, e.number, u->frame, static_cast<int64_t>(e.leadFrames - u->lead) * 1000 / 120});
        }
    std::sort(out.begin(), out.end(), [](const Improvable& a, const Improvable& b) { return a.gainMs != b.gainMs ? a.gainMs > b.gainMs : a.number < b.number; });
    return out;
}

std::string improvableText(const std::vector<Improvable>& list) {
    if (list.empty()) return {};
    char b[320];
    std::snprintf(b, sizeof b, "La configuration n°%d a été améliorée (+%s) : cette course peut aller plus vite. Relancez l'entraînement pour la mettre à jour.",
                  list.front().number, seconds(list.front().gainMs, false).c_str());
    return b;
}

std::map<std::string, std::vector<Improvable>> scanImprovable(const std::vector<TasMemoryRecord>& memory, const std::vector<Local>& pairs) {
    std::map<std::string, std::vector<Improvable>> out;
    std::set<std::pair<std::string, int>> want;
    for (const TasMemoryRecord& e : memory)
        for (const TasMemoryUsage* u : e.improvable()) want.insert({u->level, static_cast<int>(u->category)});
    if (want.empty()) return out;
    const std::vector<fs::path> roots = {TasTraining::localRoot(), tasDownloadedRoot(), tasRoot()};
    for (const Local& l : pairs) {
        if (l.hash.empty() || !want.count({l.levelId, static_cast<int>(l.category)})) continue;
        // The runs of the pair this computer has (its trainings', the downloaded, the shipped).
        std::vector<std::vector<InputFrame>> runs;
        for (const fs::path& root : roots) {
            if (root.empty()) continue;
            const auto rec = bestTasAmong(l.levelId, l.category, l.hash, {root});
            if (!rec) continue;
            if (auto rep = loadTasReplay(*rec, root); rep && rep->exact()) runs.push_back(std::move(rep->inputs));
        }
        auto v = improvableIn(memory, l.levelId, l.category, runs);
        if (!v.empty()) out[TasPair{l.levelId, l.category}.key()] = std::move(v);
    }
    return out;
}

}  // namespace tasadmin

// ------------------------------------------------------------------ the memory's file

void AdminTas::pollMemory() {
    UIContext& ui = g_.ui;
    auto ready = [](auto& f) { return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready; };
    // A reading that failed (out of memory, told): what was read before stays (never written back as empty), read again
    // half a minute later.
    if (ready(memoryRead_)) {
        if (auto m = task::take(memoryRead_, "Lecture de la mémoire du TAS")) {
            memory_ = std::move(*m);
            memoryLoaded_ = true;
            improvableStale_ = true;
        } else {
            memoryT_ = ui.time() + 30.0f;
        }
    }
    if (ready(commentsRead_)) {
        if (auto c = task::take(commentsRead_, "Lecture des commentaires de la mémoire du TAS")) {
            comments_ = std::move(*c);
            commentsLoaded_ = true;
        } else {
            commentsRetryT_ = ui.time() + 30.0f;
        }
    }
    if (ready(improvableRead_))
        if (auto i = task::take(improvableRead_, "Courses améliorables de la mémoire du TAS")) improvable_ = std::move(*i);
    if (ready(memoryWrite_)) {
        task::take(memoryWrite_, "Écriture de la mémoire du TAS");
        memoryT_ = -100.0f;  // read again at once
    }
    // The file's time and size every 2 s (a stat): read again on a thread when they changed.
    if (ui.time() - memoryT_ > 2.0f && !memoryRead_.valid() && !memoryWrite_.valid()) {
        memoryT_ = ui.time();
        const fs::path file = TasTraining::memoryFile();
        std::error_code ec, ec2;
        const auto t = fs::last_write_time(file, ec);
        const uintmax_t size = ec ? 0 : fs::file_size(file, ec2);
        if (ec || ec2) {
            if (!memoryLoaded_ || !memory_.empty()) {
                memory_.clear();
                memoryLoaded_ = true;
                improvableStale_ = true;
            }
        } else if (!memoryLoaded_ || t != memoryTime_ || size != memorySize_) {
            memoryTime_ = t;
            memorySize_ = size;
            memoryRead_ = COSMIC_ASYNC([file] {
                const auto text = FileUtil::readText(file);
                return text ? tasMemoryParse(*text) : std::vector<TasMemoryRecord>{};
            });
        }
    }
    if (!commentsLoaded_ && !commentsRead_.valid() && ui.time() >= commentsRetryT_)
        commentsRead_ = COSMIC_ASYNC([file = Paths::userDir() / "tas" / "memory_comments.json"] {
            const auto text = FileUtil::readText(file);
            return text ? tasMemoryCommentsParse(*text) : TasMemoryComments{};
        });
    // The runs « améliorable » once the memory and the pairs are known (their replays read on a thread).
    if (improvableStale_ && scanned_ && memoryLoaded_ && !previewMemory_ && !improvableRead_.valid()) {
        improvableStale_ = false;
        improvableRead_ = COSMIC_ASYNC([mem = memory_, pairs = local_] { return scanImprovable(mem, pairs); });
    }
}

const TasAdvice* AdminTas::configAdvice(const Row& row, uint64_t key, const TasAdviceState** st) const {
    if (st) *st = nullptr;
    const std::vector<TasAdvice> sent = adviceSent(row);
    const TasProgress* p = mapProgress(row);
    for (auto it = sent.rbegin(); it != sent.rend(); ++it) {
        if (it->kind != TasAdvice::Kind::Config || it->config != key) continue;
        if (st && p)
            for (const TasAdviceState& s : p->advice)
                if (s.id == it->id) *st = &s;
        // (the copy's: the job's own, or the tests')
        const TasTraining::Job* job = g_.tasTraining.jobFor({row.local.levelId, row.local.category});
        const std::vector<TasAdvice>& src = job && !job->advice.empty() ? job->advice : previewAdvice_;
        for (const TasAdvice& a : src)
            if (a.id == it->id && a.kind == it->kind && a.config == key) return &a;
    }
    return nullptr;
}

bool AdminTas::forgetConfig(const TasMemoryRecord& e, std::string* why) {
    // The training under way keeps the memory and writes it: it is told (it forgets it, then writes).
    for (const auto& jp : g_.tasTraining.jobs()) {
        const TasTraining::Job& j = *jp;
        if (j.state != TasTraining::JobState::Running || !g_.tasTraining.settings().memory) continue;
        if (!g_.tasTraining.settings().director || j.adviceFile.empty()) {
            if (why) *why = "Arrêtez l'entraînement en cours pour oublier une configuration : il garde la mémoire et la réécrirait.";
            return false;
        }
        TasAdvice f;
        f.kind = TasAdvice::Kind::Forget;
        f.config = e.key;
        if (!g_.tasTraining.sendAdvice(j.pair, f, why)) return false;
    }
    // The file of this computer, written on a thread (the entry taken out of the list at once).
    if (memoryWrite_.valid()) memoryWrite_.wait();
    const uint64_t key = e.key;
    memoryWrite_ = COSMIC_ASYNC([file = TasTraining::memoryFile(), key] {
        const auto text = FileUtil::readText(file);
        if (!text) return false;
        Json j = Json::parse(*text, nullptr, false);
        if (j.is_discarded() || !j.is_object() || !j.contains("entries") || !j["entries"].is_array()) return false;
        Json kept = Json::array();
        for (const Json& x : j["entries"])
            if (!x.is_object() || jstr(x, "key") != tasHex(key)) kept.push_back(x);
        j["entries"] = kept;
        return FileUtil::writeTextAtomic(file, j.dump(1));
    });
    auto drop = [&](std::vector<TasMemoryRecord>& v) { v.erase(std::remove_if(v.begin(), v.end(), [&](const TasMemoryRecord& x) { return x.key == key; }), v.end()); };
    drop(memory_);
    if (previewMemory_) drop(*previewMemory_);
    if (clip_ && clip_->key == key) {
        if (clip_->state == 1) clipsLeft_.push_back(clip_);
        clip_.reset();
    }
    return true;
}

bool AdminTas::retryUsage(const TasMemoryRecord& e, const TasMemoryUsage& u, std::string* why) {
    // 2.106: « Réessayer »: the trainings under way keep the memory and write it: each is told (it resets the
    // count itself, then writes); the file of this computer reset on a thread too.
    for (const auto& jp : g_.tasTraining.jobs()) {
        const TasTraining::Job& j = *jp;
        if (j.state != TasTraining::JobState::Running || !g_.tasTraining.settings().memory) continue;
        if (!g_.tasTraining.settings().director || j.adviceFile.empty()) {
            if (why) *why = "Arrêtez l'entraînement en cours pour réessayer une configuration : il garde la mémoire et la réécrirait.";
            return false;
        }
        TasAdvice a;
        a.kind = TasAdvice::Kind::Retry;
        a.config = e.key;
        a.level = u.level;
        a.category = categoryId(u.category);
        a.startFrame = u.frame;
        if (!g_.tasTraining.sendAdvice(j.pair, a, why)) return false;
    }
    if (memoryWrite_.valid()) memoryWrite_.wait();
    const uint64_t key = e.key;
    const std::string level = u.level, cat = categoryId(u.category);
    const int frame = u.frame;
    memoryWrite_ = COSMIC_ASYNC([file = TasTraining::memoryFile(), key, level, cat, frame] {
        const auto text = FileUtil::readText(file);
        if (!text) return false;
        Json j = Json::parse(*text, nullptr, false);
        if (j.is_discarded() || !j.is_object() || !j.contains("entries") || !j["entries"].is_array()) return false;
        for (Json& x : j["entries"]) {
            if (!x.is_object() || jstr(x, "key") != tasHex(key) || !x.contains("usages") || !x["usages"].is_array()) continue;
            for (Json& us : x["usages"])
                if (us.is_object() && jstr(us, "level") == level && jstr(us, "category") == cat && jget<int>(us, "frame", -1) == frame && jstr(us, "resolved") == "tried") {
                    us.erase("resolved");
                    us.erase("tries");
                }
        }
        return FileUtil::writeTextAtomic(file, j.dump(1));
    });
    // Shown at once (the file read again after its write).
    auto reset = [&](std::vector<TasMemoryRecord>& v) {
        for (TasMemoryRecord& r : v)
            if (r.key == key)
                for (TasMemoryUsage& x : r.usages)
                    if (x.level == level && categoryId(x.category) == cat && x.frame == frame && x.resolved == "tried") x.resolved.clear(), x.tries = 0;
    };
    reset(memory_);
    if (previewMemory_) reset(*previewMemory_);
    improvableStale_ = true;
    return true;
}

void AdminTas::openClipInViewer(const TasMemoryRecord& e) {
    if (!clip_ || clip_->key != e.key || clip_->state != 2) return;
    char title[96];
    std::snprintf(title, sizeof title, "TAS · configuration n°%d · %s", e.number, tasConfigName(e.maneuver).c_str());
    g_.app.pushScene(makeLocalReplayViewer(g_, clip_->replay, title, {}, std::max(0.0, clip_->atClock)));
}

bool AdminTas::clipReady() const { return clip_ && clip_->state == 2 && clip_->playback && !clip_->playback->seeking(); }
int AdminTas::clipFrame() const { return clip_ && clip_->playback ? static_cast<int>(clip_->playback->tick()) - static_cast<int>(clip_->from) : -1; }

// ------------------------------------------------------------------ small widgets

bool AdminTas::segment(const std::string& id, const Rect& r, const std::string& label, bool on, float size) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    bool hover = false;
    const bool hit = ui.hotspot(id, r, &hover);
    art.panel(r, ui.s(6), on ? Color{28, 52, 96, 245} : hover ? Color{22, 34, 64, 235} : Color{16, 22, 44, 225});
    art.rim(r, ui.s(6), ui.focused(id) && !ui.usingPointer() ? th.text : on ? Color{70, 130, 190, 255} : kCardLine, 1.0f);
    const float room = std::max(0.0f, r.w - ui.s(12));
    const float f = ui.fitFont(label, FontFace::Bold, size, room, 0.75f);
    ui.label(ui.elide(label, FontFace::Bold, f, room), r.center(), f, on ? th.text : th.textDim, Align::Center, FontFace::Bold, VAlign::Middle);
    layout_.buttons.push_back(r);
    return hit;
}

float AdminTas::improvablePill(const std::string& id, float x, float cy, float maxW, const std::vector<Improvable>& list) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    if (list.empty()) return 0.0f;
    const std::string label = "améliorable";
    const float fs = 11.0f;
    const float w = ui.text().measure(label, FontFace::Bold, ui.s(fs)).x + ui.s(14), h = ui.s(fs + 6.0f);
    if (w > maxW) return 0.0f;
    const Rect r{x, cy - h * 0.5f, w, h};
    art.panel(r, h * 0.5f, kAlarm.withAlpha(40));
    art.rim(r, h * 0.5f, kAlarm.withAlpha(200), 1.0f);
    ui.label(label, r.center(), fs, kAlarm, Align::Center, FontFace::Bold, VAlign::Middle);
    if ((textClip_.empty() || textClip_.expanded(0.5f).containsRect(r)) && (!inList_ || layout_.list.expanded(0.5f).containsRect(r)))
        layout_.texts.push_back({r, label, fs, FontFace::Bold, false});
    ++layout_.improvableMarks;
    // Its tooltip: the configuration improved, what it gained, the others.
    (void)id;
    if (ui.acceptsInput() && ui.usingPointer() && r.contains(ui.input().mousePos()) && charts::showTip(ui, rowTip_, {r.center().x, r.y}, r)) {
        rowTip_.title = improvableText(list);
        for (size_t i = 1; i < list.size() && i < 4; ++i) {
            char b[48];
            std::snprintf(b, sizeof b, "Configuration n°%d", list[i].number);
            rowTip_.rows.push_back({Color{0, 0, 0, 0}, b, "+" + seconds(list[i].gainMs, false)});
        }
        if (list.size() > 4) {
            char b[64];
            std::snprintf(b, sizeof b, "%d autres configurations", static_cast<int>(list.size()) - 4);
            rowTip_.rows.push_back({Color{0, 0, 0, 0}, b, ""});
        }
    }
    return w;
}

void AdminTas::drawConfigThumb(const TasMemoryRecord& e, const Rect& r, Color c) {
    // A drawing of the situation: the ground (its gap, its step), Nova's start, the way the maneuver goes.
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.panel(r, ui.s(5), kInk);
    ++layout_.thumbs;
    const Rect in{r.x + ui.s(4), r.y + ui.s(4), r.w - ui.s(8), r.h - ui.s(8)};
    if (in.w < ui.s(20) || in.h < ui.s(12)) return;
    const Color block{60, 72, 140, 255};
    const float groundH = std::max(ui.s(3), in.h * 0.22f);
    const float base = in.bottom() - groundH;
    const float gapW = e.gap > 0 ? std::clamp(static_cast<float>(e.gap) / 400.0f * in.w, in.w * 0.14f, in.w * 0.45f) : 0.0f;
    const float gapX = in.x + in.w * 0.38f;
    const float riseH = e.rise > 0 ? std::clamp(static_cast<float>(e.rise) / 160.0f * in.h * 0.5f, ui.s(2), in.h * 0.45f) : 0.0f;
    const float riseX = e.rise > 0 ? std::clamp(in.x + in.w * 0.3f + static_cast<float>(e.riseAt) / 400.0f * in.w * 0.5f, in.x + in.w * 0.35f, in.right() - in.w * 0.12f) : in.right();
    if (gapW > 0.0f) {
        art.flat({in.x, base, gapX - in.x, groundH}, 0.0f, block);
        const float rx = gapX + gapW;
        art.flat({rx, base - (e.rise > 0 && riseX <= rx ? riseH : 0.0f), in.right() - rx, groundH + (e.rise > 0 && riseX <= rx ? riseH : 0.0f)}, 0.0f, block);
    } else {
        art.flat({in.x, base, riseX - in.x, groundH}, 0.0f, block);
        if (riseX < in.right()) art.flat({riseX, base - riseH, in.right() - riseX, groundH + riseH}, 0.0f, block);
    }
    // The way: a run, a slide (low), one or two jumps (their arcs), a power (a dash).
    const TasManeuver& m = e.maneuver;
    const float th = std::max(1.5f, ui.s(2.0f));
    float x = in.x + in.w * 0.08f, y = e.grounded ? base - ui.s(2) : base - in.h * 0.35f;
    const float landY = gapW > 0.0f && riseX <= gapX + gapW ? base - riseH - ui.s(2) : base - ui.s(2);
    auto arc = [&](float x0, float y0, float x1, float y1, float hgt) {
        Vec2 prev{x0, y0};
        for (int i = 1; i <= 12; ++i) {
            const float t = static_cast<float>(i) / 12.0f;
            const Vec2 q{x0 + (x1 - x0) * t, y0 + (y1 - y0) * t - hgt * 4.0f * t * (1.0f - t)};
            art.line(prev, q, th, c);
            prev = q;
        }
    };
    if (m.slideAt >= 0) {
        const float x1 = x + in.w * 0.18f;
        art.line({x, base - ui.s(2)}, {x1, base - ui.s(2)}, th, c);
        x = x1, y = base - ui.s(2);
    }
    const bool jump = m.pressAt >= 0, second = jump && m.gap >= 0;
    if (jump && second) {
        const float mid = x + (in.right() - in.w * 0.08f - x) * 0.5f;
        arc(x, y, mid, y - in.h * 0.1f, in.h * 0.32f);
        arc(mid, y - in.h * 0.1f, in.right() - in.w * 0.08f, landY, in.h * 0.3f);
    } else if (jump) {
        arc(x, y, in.right() - in.w * 0.08f, landY, in.h * 0.42f);
    } else if (!m.power.empty()) {
        art.line({x, y - in.h * 0.2f}, {in.right() - in.w * 0.08f, y - in.h * 0.2f}, th, kPink);
    } else {
        art.line({x, y}, {in.right() - in.w * 0.08f, landY}, th, c);
    }
}

// ------------------------------------------------------------------ « IA »: its sub-tabs

void AdminTas::drawMindTab(const Row& row, const Rect& r, const TasProgress* mind) {
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    layout_.mind = r;
    const auto& mem = memoryEntries();
    const bool loaded = previewMemory_ || memoryLoaded_;
    char second[64];
    if (loaded) std::snprintf(second, sizeof second, "Configurations mémorisées (%d)", static_cast<int>(mem.size()));
    else std::snprintf(second, sizeof second, "Configurations mémorisées");
    const std::string labels[2] = {"Pensées et essayeurs", second};
    const float h = ui.s(32), gap = ui.s(8), fs = 14.0f;
    // « À propos » at the right of the sub-tabs (what the AI does, explained: AdminTasAbout.cpp).
    const std::string aboutLabel = "À propos";
    const float aboutW = std::min(ui.text().measure(aboutLabel, FontFace::Bold, ui.s(15)).x + ui.s(30), r.w * 0.3f);
    const Rect aboutR{r.right() - aboutW, r.y, aboutW, h};
    layout_.aboutButton = aboutR;
    if (button("about", aboutR, aboutLabel, true)) openAbout(aboutTopic_);
    const float roomW = std::max(0.0f, r.w - aboutW - gap);
    float want[2], total = gap;
    for (int i = 0; i < 2; ++i) total += want[i] = ui.text().measure(labels[i], FontFace::Bold, ui.s(fs)).x + ui.s(32);
    const float k = total > roomW ? (roomW - gap) / (total - gap) : 1.0f;
    float x = r.x;
    for (int i = 0; i < 2; ++i) {
        const Rect tr{x, r.y, want[i] * k, h};
        x += want[i] * k + gap;
        if (segment("mindsub" + std::to_string(i), tr, labels[i], mindSub_ == i, fs)) mindSub_ = i, forgetAsk_ = 0;
        layout_.mindSubTabs.push_back(tr);
    }
    layout_.mindSub = mindSub_;
    const Rect content{r.x, r.y + h + ui.s(10), r.w, std::max(0.0f, r.h - h - ui.s(10))};
    if (mindSub_ == 1) {
        drawMemoryTab(row, content);
        return;
    }
    if (mind) {
        drawMind(*mind, content);
        return;
    }
    paragraph("Pas d'entraînement en cours : les pensées de l'IA du TAS et ses essayeurs s'affichent pendant un entraînement de cette paire. "
              "Ses configurations mémorisées, elles, restent : l'onglet d'à côté.",
              content.x, content.y + ui.s(6), content.w, 15, th.textDim, 3);
}

// ------------------------------------------------------------------ « Configurations mémorisées »

void AdminTas::drawMemoryTab(const Row& row, const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    Renderer& R = ui.r();
    const auto& mem = memoryEntries();
    const std::string& levelId = row.local.levelId;
    const bool loaded = previewMemory_ || memoryLoaded_;
    int here = 0, withReplay = 0;
    for (const TasMemoryRecord& e : mem) {
        if (e.level == levelId) ++here;
        if (e.hasReplay()) ++withReplay;
    }
    // The configurations « améliorable » (a run of this computer uses an older maneuver of them).
    std::map<uint64_t, std::vector<Improvable>> improvableByKey;
    for (const auto& [pair, list] : improvable_)
        for (const Improvable& i : list) improvableByKey[i.key].push_back(i);

    const float gap = ui.s(12);
    const float listW = std::clamp(r.w * 0.34f, std::min(ui.s(400), r.w * 0.5f), ui.s(600));
    const Rect listR{r.x, r.y, listW, r.h};
    const Rect detR{listR.right() + gap, r.y, std::max(0.0f, r.w - listW - gap), r.h};
    layout_.memList = listR;
    layout_.memDetail = detR;
    for (const Rect& p : {listR, detR}) {
        art.panel(p, ui.s(10), kCard);
        art.rim(p, ui.s(10), kCardLine, 1.0f);
    }
    const float pad = ui.s(12);
    const Rect in{listR.x + pad, listR.y + pad, listR.w - 2 * pad, listR.h - 2 * pad};
    float y = in.y;
    // The title and the scope: this level's, every level's.
    {
        char a[64], b[64];
        std::snprintf(a, sizeof a, "Ce niveau (%d)", here);
        std::snprintf(b, sizeof b, "Tous les niveaux (%d)", static_cast<int>(mem.size()));
        const float h = ui.s(28), fs = 13.0f;
        const float wa = ui.text().measure(a, FontFace::Bold, ui.s(fs)).x + ui.s(24), wb = ui.text().measure(b, FontFace::Bold, ui.s(fs)).x + ui.s(24);
        const std::string title = "CONFIGURATIONS MÉMORISÉES";
        const float titleW = ui.text().measure(title, FontFace::Bold, ui.s(13)).x + ui.s(4);
        float sx = in.right() - wa - wb - ui.s(4);
        if (sx - in.x < std::min(titleW, ui.s(140))) {
            // No room beside the title: the scope under it.
            text(title, {in.x, y, in.w, ui.s(22)}, 13, th.textDim, FontFace::Bold);
            y += ui.s(26);
            sx = in.x;
        } else {
            text(title, {in.x, y, sx - ui.s(10) - in.x, h}, 13, th.textDim, FontFace::Bold);
        }
        const float k = sx + wa + wb + ui.s(4) > in.right() ? (in.right() - sx - ui.s(4)) / (wa + wb) : 1.0f;
        if (segment("mem_scope0", {sx, y, wa * k, h}, a, memScope_ == 0, fs)) memScope_ = 0;
        if (segment("mem_scope1", {sx + wa * k + ui.s(4), y, wb * k, h}, b, memScope_ == 1, fs)) memScope_ = 1;
        y += h + ui.s(8);
    }
    // The order.
    {
        const char* sorts[4] = {"Plus grande avance", "Plus utilisées", "Gain total", "Récentes"};
        const float h = ui.s(28), fs = 13.0f, sg = ui.s(4);
        float want[4], total = sg * 3;
        for (int i = 0; i < 4; ++i) total += want[i] = ui.text().measure(sorts[i], FontFace::Bold, ui.s(fs)).x + ui.s(22);
        const float k = total > in.w ? (in.w - sg * 3) / (total - sg * 3) : 1.0f;
        float x = in.x;
        for (int i = 0; i < 4; ++i) {
            if (segment("mem_sort" + std::to_string(i), {x, y, want[i] * k, h}, sorts[i], memSort_ == i, fs)) memSort_ = i;
            x += want[i] * k + sg;
        }
        y += h + ui.s(8);
    }
    // What the list holds.
    {
        char b[96];
        std::snprintf(b, sizeof b, "%d configurations · %d avec replay", static_cast<int>(mem.size()), withReplay);
        const std::string left = memScope_ == 0 ? "Apprises dans ce niveau" : "Communes à tous les niveaux · d'abord ce niveau";
        const float rw = std::min(in.w * 0.55f, ui.text().measure(b, FontFace::Body, ui.s(12)).x + ui.s(4));
        text(left, {in.x, y, in.w - rw - ui.s(10), ui.s(18)}, 12, th.textDim);
        text(b, {in.right() - rw, y, rw, ui.s(18)}, 12, th.textDim, FontFace::Body, Align::Right);
        y += ui.s(24);
    }
    // The rows.
    std::vector<const TasMemoryRecord*> list;
    for (const TasMemoryRecord& e : mem)
        if (memScope_ == 1 || e.level == levelId) list.push_back(&e);
    auto keyOf = [&](const TasMemoryRecord* e) -> std::pair<int64_t, int64_t> {
        switch (memSort_) {
            case 1: return {e->uses, e->leadFrames};
            case 2: return {e->gainMs, e->leadFrames};
            case 3: return {e->learnedAt, e->number};
            default: return {e->leadFrames, -e->number};
        }
    };
    std::stable_sort(list.begin(), list.end(), [&](const TasMemoryRecord* a, const TasMemoryRecord* b) {
        const bool ha = a->level == levelId, hb = b->level == levelId;
        if (ha != hb) return ha;  // this level's first
        return keyOf(a) > keyOf(b);
    });
    const Rect view{listR.x + ui.s(4), y, listR.w - ui.s(8), std::max(0.0f, listR.bottom() - ui.s(6) - y)};
    if (list.empty()) {
        const std::string msg = !loaded                              ? "Lecture de la mémoire…"
                                : mem.empty()                        ? "La mémoire est vide : chaque passage que l'IA du TAS résout y est gardé, pour tous les niveaux."
                                : memScope_ == 0                     ? "Rien d'appris dans ce niveau pour l'instant : « Tous les niveaux » montre le reste de la mémoire."
                                                                     : "Aucune configuration.";
        paragraph(msg, in.x, y + ui.s(4), in.w, 14, th.textDim, 4);
    }
    // The one shown: the selection, else the first of the list.
    const TasMemoryRecord* sel = nullptr;
    for (const TasMemoryRecord* e : list)
        if (e->key == memSel_) sel = e;
    if (!sel && !list.empty()) sel = list.front(), memSel_ = sel->key;
    const float rowH = ui.s(62), rowGap = ui.s(4);
    ui.beginScroll("memlist", view, static_cast<float>(list.size()) * (rowH + rowGap));
    const Rect clipBefore = textClip_;
    textClip_ = view;
    float ry = view.y - ui.scrollOffset();
    for (const TasMemoryRecord* e : list) {
        const Rect rr{view.x, ry, view.w - ui.s(14), rowH};
        ry += rowH + rowGap;
        if (rr.bottom() < view.y || rr.y > view.bottom()) continue;
        const std::string id = "mem_" + tasHex(e->key);
        bool hover = false;
        if (ui.hotspot(id, rr, &hover)) {
            if (memSel_ != e->key) commentDraft_.clear();
            memSel_ = e->key, forgetAsk_ = 0;
        }
        const bool on = sel == e;
        if (on || (hover && ui.usingPointer())) art.panel(rr, ui.s(8), on ? Color{26, 38, 76, 245} : Color{22, 31, 60, 235});
        if (on) art.rim(rr, ui.s(8), th.accent.withAlpha(200), std::max(1.0f, ui.s(1.5f)));
        else if (ui.focused(id) && !ui.usingPointer()) art.rim(rr, ui.s(8), th.accent.withAlpha(170), std::max(1.0f, ui.s(1.5f)));
        else art.line({rr.x + ui.s(8), rr.bottom() + rowGap * 0.5f}, {rr.right() - ui.s(8), rr.bottom() + rowGap * 0.5f}, 1.0f, kCardLine);
        {
            // 2.106: the real map around its place (its way on it), else the drawing of the situation.
            const Rect thumb{rr.x + ui.s(8), rr.y + ui.s(8), ui.s(72), rowH - ui.s(16)};
            R.pushClip(thumb);
            const bool real = drawConfigMap(*e, thumb, nullptr, id + "_map");
            R.popClip();
            if (real) art.rim(thumb, ui.s(5), kCardLine, 1.0f);
            else drawConfigThumb(*e, thumb, kViolet);
        }
        const float tx = rr.x + ui.s(90), right = rr.right() - ui.s(10);
        const std::string lead = seconds(static_cast<int64_t>(e->leadFrames) * 1000 / 120, true);
        const float lw = ui.text().measure(lead, FontFace::Bold, ui.s(14)).x + ui.s(4);
        text(lead, {right - lw, rr.y + ui.s(8), lw, ui.s(22)}, 14, kGreen, FontFace::Bold, Align::Right);
        // Its name, then its badges (« plus vite ? »: an advice under way for it; « améliorable »: a run to update).
        char nb[96];
        std::snprintf(nb, sizeof nb, "n°%d · %s", e->number, tasConfigName(e->maneuver).c_str());
        const std::string name = nb;
        const TasAdviceState* ast = nullptr;
        const bool faster = configAdvice(row, e->key, &ast) != nullptr && (!ast || ast->status != "done");
        const auto imp = improvableByKey.find(e->key);
        const std::string fasterLabel = "plus vite ?";
        const float fasterW = faster ? ui.text().measure(fasterLabel, FontFace::Bold, ui.s(11)).x + ui.s(14) : 0.0f;
        // 2.106: a usage given up after three trainings without a gain: a small grey note instead of the alarm.
        const bool gaveUp = imp == improvableByKey.end() && !e->givenUp().empty();
        const std::string gaveUpLabel = "essayée 3 fois sans gain";
        const float impW = imp != improvableByKey.end() ? ui.text().measure("améliorable", FontFace::Bold, ui.s(11)).x + ui.s(14)
                           : gaveUp                  ? ui.text().measure(gaveUpLabel, FontFace::Body, ui.s(11)).x + ui.s(14)
                                                     : 0.0f;
        const float nameRoom = std::max(0.0f, right - lw - ui.s(10) - tx);
        const float badges = (fasterW > 0.0f ? fasterW + ui.s(6) : 0.0f) + (impW > 0.0f ? impW + ui.s(6) : 0.0f);
        const float nameW = std::min(ui.text().measure(name, FontFace::Bold, ui.s(14)).x + ui.s(4), std::max(nameRoom * 0.45f, nameRoom - badges));
        text(name, {tx, rr.y + ui.s(8), nameW, ui.s(22)}, 14, th.text, FontFace::Bold);
        float bx = tx + nameW + ui.s(6);
        const float cy = rr.y + ui.s(19), bh = ui.s(17);
        if (faster && bx + fasterW <= tx + nameRoom) {
            const Rect pr{bx, cy - bh * 0.5f, fasterW, bh};
            art.panel(pr, bh * 0.5f, kWarn.withAlpha(40));
            art.rim(pr, bh * 0.5f, kWarn.withAlpha(200), 1.0f);
            text(fasterLabel, pr, 11, kWarn, FontFace::Bold, Align::Center);
            bx += fasterW + ui.s(6);
        }
        if (imp != improvableByKey.end()) improvablePill(id + "_imp", bx, cy, std::max(0.0f, tx + nameRoom - bx), imp->second);
        else if (gaveUp && bx + impW <= tx + nameRoom) {
            const Rect pr{bx, cy - bh * 0.5f, impW, bh};
            art.rim(pr, bh * 0.5f, th.textDim.withAlpha(140), 1.0f);
            text(gaveUpLabel, pr, 11, th.textDim, FontFace::Body, Align::Center);
            ++layout_.givenUpMarks;
        }
        const std::string sub = i18n::tr(tasConfigSituation(*e)) + " → " + i18n::tr(tasManeuverText(e->maneuver));
        text(sub, {tx, rr.y + ui.s(34), std::max(0.0f, right - tx), ui.s(20)}, 12.5f, th.textDim, FontFace::Body, Align::Left, true);
        ++layout_.memoryRows;
    }
    textClip_ = clipBefore;
    ui.endScroll();
    if (sel) drawMemoryDetail(row, *sel, detR);
    else if (clip_) {
        if (clip_->state == 1) clipsLeft_.push_back(clip_);
        clip_.reset();
    }
}

// ------------------------------------------------------------------ a configuration

void AdminTas::drawMemoryDetail(const Row& row, const TasMemoryRecord& e, const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    const float pad = ui.s(16);
    const Rect in{r.x + pad, r.y + ui.s(12), r.w - 2 * pad, r.h - ui.s(24)};
    if (in.w < ui.s(200) || in.h < ui.s(160)) return;
    float y = in.y;
    std::vector<Improvable> imp;
    for (const auto& [pair, list] : improvable_)
        for (const Improvable& i : list)
            if (i.key == e.key) imp.push_back(i);
    // Its name, its lead (and « améliorable »: runs to update).
    {
        const std::string lead = "avance " + seconds(static_cast<int64_t>(e.leadFrames) * 1000 / 120, false);
        const float lw = std::min(in.w * 0.4f, ui.text().measure(lead, FontFace::Bold, ui.s(18)).x + ui.s(4));
        text(lead, {in.right() - lw, y, lw, ui.s(30)}, 18, kGreen, FontFace::Bold, Align::Right);
        char t[128];
        std::snprintf(t, sizeof t, "Configuration n°%d · %s", e.number, tasConfigName(e.maneuver).c_str());
        const float room = std::max(0.0f, in.w - lw - ui.s(14));
        const float pillW = imp.empty() ? 0.0f : ui.text().measure("améliorable", FontFace::Bold, ui.s(11)).x + ui.s(24);
        const float tw = std::min(ui.text().measure(t, FontFace::Bold, ui.s(19)).x + ui.s(4), std::max(room * 0.5f, room - pillW));
        text(t, {in.x, y, tw, ui.s(30)}, 19, th.text, FontFace::Bold);
        if (!imp.empty()) improvablePill("mem_detail_imp", in.x + tw + ui.s(10), y + ui.s(15), std::max(0.0f, room - tw - ui.s(10)), imp);
        y += ui.s(32);
    }
    // 2.106: a usage given up (« essayée 3 fois sans gain »): said in grey, with « Réessayer » (its count reset).
    if (imp.empty())
        if (const auto gone = e.givenUp(); !gone.empty()) {
            const TasMemoryUsage& u = *gone.front();
            const LevelEntry* le = g_.content.level(u.level);
            char b[200];
            std::snprintf(b, sizeof b, "Essayée %d fois sans gain dans %s (%s) : l'alarme est éteinte.", u.tries, le && !le->name.empty() ? le->name.c_str() : u.level.c_str(),
                          categoryLabel(u.category));
            const std::string retry = "Réessayer";
            const float rw = ui.text().measure(retry, FontFace::Bold, ui.s(14)).x + ui.s(26);
            const float nw = std::max(0.0f, in.w - rw - ui.s(10));
            text(b, {in.x, y, nw, ui.s(28)}, 12.5f, th.textDim);
            const Rect rb{in.right() - rw, y, rw, ui.s(28)};
            layout_.retryButton = rb;
            ++layout_.givenUpMarks;
            if (button("mem_retry", rb, retry, true)) {
                std::string why;
                const TasMemoryRecord copy = e;
                const TasMemoryUsage uc = u;
                if (retryUsage(copy, uc, &why)) say_("Configuration réessayée : le prochain entraînement l'appliquera de nouveau.", false);
                else say_(why, true);
            }
            y += ui.s(34);
        }
    // Where and when it was learned.
    {
        std::vector<std::string> parts;
        const LevelEntry* le = e.level.empty() ? nullptr : g_.content.level(e.level);
        parts.push_back(le && !le->name.empty() ? le->name : e.level.empty() ? std::string("niveau inconnu") : e.level);
        if (e.hasReplay()) parts.push_back(categoryLabel(e.category));
        if (e.placed) {
            parts.push_back(decimal1(e.clock) + " s");
            parts.push_back("x " + countText(std::lround(e.x)));
        }
        if (e.learnedAt > 0) {
            const std::time_t t = static_cast<std::time_t>(e.learnedAt);
            if (const std::tm* tm = std::localtime(&t)) {
                char d[16], h[16], b[64];
                std::snprintf(d, sizeof d, "%02d/%02d", tm->tm_mday, tm->tm_mon + 1);
                std::snprintf(h, sizeof h, "%02d:%02d", tm->tm_hour, tm->tm_min);
                std::snprintf(b, sizeof b, "apprise le %s à %s", d, h);
                parts.push_back(b);
            }
        } else {
            parts.push_back("apprise par un entraînement plus ancien");
        }
        std::string sub;
        for (const std::string& p : parts) sub += (sub.empty() ? "" : " · ") + p;
        text(sub, {in.x, y, in.w, ui.s(20)}, 13.5f, th.textDim);
        y += ui.s(26);
    }
    const float bodyH = in.bottom() - y;
    const float colGap = ui.s(18);
    const float leftW = (in.w - colGap) * 0.6f;
    const Rect left{in.x, y, leftW, bodyH};
    const Rect right{in.x + leftW + colGap, y, in.w - leftW - colGap, bodyH};
    // 2.106: « Carte » (the real level around its place, its way on it: pan and zoom) or « Replay » (the run where it
    // was learned, played), its controls, its inputs.
    {
        const float modeH = ui.s(28), controlsH = ui.s(30);
        const float inputsH = std::clamp(bodyH * 0.25f, ui.s(100), ui.s(150));
        const float clipH = std::max(ui.s(60), bodyH - modeH - ui.s(6) - controlsH - ui.s(8) - inputsH - ui.s(10));
        {
            const std::string m0 = "Carte", m1 = "Replay";
            const float w0 = ui.text().measure(m0, FontFace::Bold, ui.s(13)).x + ui.s(28), w1 = ui.text().measure(m1, FontFace::Bold, ui.s(13)).x + ui.s(28);
            layout_.memModes = {left.x, left.y, w0 + ui.s(4) + w1, modeH};
            if (segment("mem_mode0", {left.x, left.y, w0, modeH}, m0, memMode_ == 0, 13)) memMode_ = 0;
            if (segment("mem_mode1", {left.x + w0 + ui.s(4), left.y, w1, modeH}, m1, memMode_ == 1, 13)) memMode_ = 1;
            // What each one shows (its way known or not), at the right of the toggle.
            const std::string note = memMode_ == 0 ? (e.path.empty() ? std::string("le trajet sera enregistré à sa prochaine utilisation") : std::string("trajet de la manœuvre"))
                                                   : std::string("la course où elle a été apprise");
            const float nx = left.x + w0 + w1 + ui.s(16);
            text(note, {nx, left.y, std::max(0.0f, left.right() - nx), modeH}, 12, th.textDim);
        }
        const Rect clipR{left.x, left.y + modeH + ui.s(6), left.w, clipH};
        if (memMapKey_ != e.key) memMapKey_ = e.key, memMapView_ = MapView{};
        float ch = 0.0f;
        const float cy = clipR.bottom() + ui.s(8);
        if (memMode_ == 0) {
            layout_.clip = clipR;
            Renderer& R = ui.r();
            R.pushClip(clipR);
            const bool real = drawConfigMap(e, clipR, &memMapView_, "mem_map");
            R.popClip();
            if (!real) {
                // No place known (learned before 2.104): the drawing of the situation, and why.
                art.panel(clipR, ui.s(6), kInk);
                drawConfigThumb(e, {clipR.x + clipR.w * 0.25f, clipR.y + clipR.h * 0.1f, clipR.w * 0.5f, clipR.h * 0.5f}, kViolet);
                paragraph("Carte non disponible : cette configuration a été apprise avant que le TAS ne note son endroit ; il sera noté à sa prochaine utilisation.",
                          clipR.x + ui.s(16), clipR.y + clipR.h * 0.66f, clipR.w - ui.s(32), 13.5f, th.textDim, 3);
            }
            art.rim(clipR, ui.s(6), kCardLine, 1.0f);
            // Its controls: back to its place, zoom.
            const std::string recenter = "Recentrer", minus = "−", plus = "+";
            const float wr = ui.text().measure(recenter, FontFace::Bold, ui.s(14)).x + ui.s(26), wz = ui.s(40);
            if (button("mem_map_center", {left.x, cy, wr, controlsH}, recenter, real)) memMapView_ = MapView{};
            if (button("mem_map_out", {left.x + wr + ui.s(6), cy, wz, controlsH}, minus, real && memMapView_.set)) memMapView_.scale = std::max(0.08f, memMapView_.scale * 0.8f);
            if (button("mem_map_in", {left.x + wr + wz + ui.s(12), cy, wz, controlsH}, plus, real && memMapView_.set)) memMapView_.scale = std::min(4.0f, memMapView_.scale * 1.25f);
            layout_.clipControls = {left.x, cy, wr + 2 * wz + ui.s(12), controlsH};
            ch = controlsH;
        } else {
            drawClip(e, clipR);
            ch = drawClipControls({left.x, cy, left.w, controlsH});
        }
        const float iy = cy + ch + ui.s(10);
        drawInputs(e, {left.x, iy, left.w, std::max(0.0f, left.bottom() - iy)});
    }
    // The situation, what the AI does there, its facts, its actions; then the comments and the advice.
    float ry = right.y;
    auto heading = [&](const std::string& t) {
        text(t, {right.x, ry, right.w, ui.s(18)}, 12.5f, th.textDim, FontFace::Bold);
        ry += ui.s(20);
    };
    const float factsTop = ry;
    heading("LA SITUATION");
    ry += paragraph(tasConfigSituation(e), right.x, ry, right.w, 14, th.text, 2);
    ry += ui.s(6);
    heading("CE QUE L'IA Y FAIT");
    ry += paragraph(tasManeuverText(e.maneuver), right.x, ry, right.w, 14, kViolet, 2);
    ry += ui.s(8);
    {
        struct Fact {
            std::string label, value;
            Color c;
            bool verbatim = false;
        };
        std::vector<Fact> facts;
        char b[96];
        std::snprintf(b, sizeof b, "%s (%d images)", seconds(static_cast<int64_t>(e.leadFrames) * 1000 / 120, false).c_str(), e.leadFrames);
        facts.push_back({"Avance", b, kGreen});
        if (e.uses <= 0) facts.push_back({"Utilisée", "pas encore réutilisée", th.text});
        else {
            std::snprintf(b, sizeof b, "%d fois", e.uses);
            facts.push_back({"Utilisée", b, th.text});
        }
        facts.push_back({"Gain total", e.gainMs > 0 ? seconds(e.gainMs, false) : std::string("—"), th.text});
        facts.push_back({"Énergie", std::to_string(e.energy), th.text});
        if (e.improvedFrom > 0) {
            std::snprintf(b, sizeof b, "avant : %s", seconds(static_cast<int64_t>(e.improvedFrom) * 1000 / 120, false).c_str());
            facts.push_back({"Améliorée", b, kGreen});
        }
        facts.push_back({"Empreinte", tasHex(e.key), th.textDim, true});
        float lw = 0.0f;
        for (const Fact& f : facts) lw = std::max(lw, ui.text().measure(f.label, FontFace::Body, ui.s(13.5f)).x);
        lw = std::min(lw + ui.s(14), right.w * 0.45f);
        const float rh = ui.s(21);
        for (const Fact& f : facts) {
            if (ry + rh > right.bottom()) break;
            text(f.label, {right.x, ry, lw - ui.s(8), rh}, 13.5f, th.textDim);
            text(f.value, {right.x + lw, ry, right.w - lw, rh}, 13.5f, f.c, FontFace::Body, Align::Left, f.verbatim);
            ry += rh;
        }
    }
    layout_.facts = {right.x, factsTop, right.w, ry - factsTop};
    ry += ui.s(8);
    // « Ouvrir dans le lecteur de replays », « Oublier… » (confirmed first).
    auto bw = [&](const std::string& label) { return ui.text().measure(label, FontFace::Bold, ui.s(15)).x + ui.s(30); };
    const float bh = ui.s(32), g = ui.s(8);
    if (ry + bh <= right.bottom()) {
        if (forgetAsk_ == e.key) {
            char q[96];
            std::snprintf(q, sizeof q, "Oublier la configuration n°%d ?", e.number);
            const std::string yes = "Oublier", no = "Annuler";
            const float bwy = bw(yes), bwn = bw(no);
            const float qw = ui.text().measure(q, FontFace::Bold, ui.s(14)).x + ui.s(6);
            if (qw + g + bwy + g + bwn > right.w) {
                text(q, {right.x, ry, right.w, ui.s(22)}, 14, th.warm, FontFace::Bold);
                ry += ui.s(26);
            } else {
                text(q, {right.x, ry, qw, bh}, 14, th.warm, FontFace::Bold);
            }
            const float bx = right.right() - bwy - g - bwn;
            if (button("mem_forget_yes", {bx, ry, bwy, bh}, yes, true, false, true)) {
                std::string why;
                const TasMemoryRecord copy = e;
                forgetAsk_ = 0;
                if (forgetConfig(copy, &why)) {
                    char s[128];
                    std::snprintf(s, sizeof s, "Configuration n°%d oubliée.", copy.number);
                    say_(s, false);
                    return;  // (`e` is gone)
                }
                say_(why, true);
            }
            if (button("mem_forget_no", {bx + bwy + g, ry, bwn, bh}, no, true)) forgetAsk_ = 0;
        } else {
            const std::string open = "Ouvrir dans le lecteur de replays", forget = "Oublier…";
            float wo = bw(open), wf = bw(forget);
            if (wo + g + wf > right.w) {
                const float k = (right.w - g) / (wo + wf);
                wo *= k, wf *= k;
            }
            const bool canOpen = clip_ && clip_->key == e.key && clip_->state == 2;
            const Rect orr{right.x, ry, wo, bh};
            if (!canOpen && ui.acceptsInput() && ui.usingPointer() && orr.contains(ui.input().mousePos()) && charts::showTip(ui, rowTip_, {orr.center().x, orr.y}, orr))
                rowTip_.title = clip_ && clip_->key == e.key && clip_->state == 3 ? clip_->why : std::string("Le replay se charge…");
            if (button("mem_open", orr, open, canOpen)) openClipInViewer(e);
            if (button("mem_forget", {right.x + wo + g, ry, wf, bh}, forget, true, false, true)) forgetAsk_ = e.key;
        }
        ry += bh + ui.s(10);
    }
    drawMemoryComments(row, e, {right.x, ry, right.w, std::max(0.0f, right.bottom() - ry)});
}

// ------------------------------------------------------------------ the replay of the run where it was learned

void AdminTas::drawClip(const TasMemoryRecord& e, const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    Renderer& R = ui.r();
    ResourceManager& res = g_.app.resources();
    layout_.clip = r;
    art.panel(r, ui.s(6), kInk);
    // The replays left while their file was still read: dropped once read (their thread never waited for here).
    clipsLeft_.erase(std::remove_if(clipsLeft_.begin(), clipsLeft_.end(),
                                    [](const std::shared_ptr<ClipView>& c) { return !c->reading.valid() || c->reading.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }),
                     clipsLeft_.end());
    if (!clip_ || clip_->key != e.key) {
        if (clip_ && clip_->state == 1 && clip_->reading.valid()) clipsLeft_.push_back(clip_);
        clip_ = std::make_shared<ClipView>();
        clip_->key = e.key;
        if (!e.hasReplay()) {
            clip_->state = 3;
            clip_->why = "Replay non disponible : cette configuration a été apprise avant que le TAS ne garde la course où il l'apprend. "
                         "Le replay sera enregistré à sa prochaine utilisation par un entraînement.";
        } else {
            clip_->state = 1;
            const fs::path file = tasMemoryRunFile(TasTraining::memoryFile(), e.runHash);
            const ContentDatabase* content = &g_.content;
            clip_->reading = COSMIC_ASYNC([file, content, levelId = e.level] {
                ClipView::Loaded L;
                L.replay = GhostStore::loadReplay(file, &L.error);
                if (L.replay) L.level = content->loadLevel(levelId);
                return L;
            });
        }
    }
    ClipView& c = *clip_;
    // (2.106: the level's version on this computer is known once the pairs are scanned: judged only then — before,
    // a replay of the very version was refused as « le niveau a changé »)
    if (c.state == 1 && (scanned_ || !local_.empty()) && c.reading.valid() && c.reading.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        std::optional<ClipView::Loaded> got = task::take(c.reading, "Lecture du replay d'une configuration");
        if (!got) {  // failed (told): said as an unreadable replay
            got.emplace();
            got->error = "mémoire insuffisante";
        }
        ClipView::Loaded L = std::move(*got);
        c.state = 3;
        std::string installed;
        for (const Local& l : local_)
            if (l.levelId == e.level && !l.hash.empty()) installed = l.hash;
        if (!L.replay || !L.replay->exact())
            c.why = "Replay non disponible : le fichier de la course où elle a été apprise (memory_runs/" + tasHex(e.runHash) + ".cprz) est introuvable ou illisible" +
                    (L.error.empty() ? std::string(".") : " (" + L.error + ").");
        else if (!L.level) c.why = "Replay non disponible : ce niveau n'est pas installé dans ce jeu.";
        else if (installed.empty() || L.replay->levelHash != installed) c.why = "Replay non disponible : le niveau a changé depuis cette course.";
        else if (static_cast<size_t>(e.frame) > L.replay->inputs.size()) c.why = "Replay non disponible : la course est plus courte que l'endroit de la configuration.";
        else {
            // The run, its maneuver played where it was found (the frames the tool recorded), then the run again.
            c.level = std::move(*L.level);
            c.replay = std::move(*L.replay);
            const std::vector<InputFrame> run = c.replay.inputs;
            c.replay.inputs = tasSpliceFrames(run, static_cast<size_t>(e.frame), e.frames, static_cast<size_t>(std::max(e.joinAt, e.frame)));
            c.replay.checks.clear();  // (its digests were of the run without the maneuver)
            c.replay.frames.clear();
            c.replay.events.clear();
            c.replay.durationMs = static_cast<uint32_t>(c.replay.inputs.size() * 1000 / 120);
            c.spot = static_cast<uint32_t>(e.frame);
            c.join = static_cast<uint32_t>(e.frame + static_cast<int>(e.frames.size()));
            c.from = c.spot > static_cast<uint32_t>(kClipBefore) ? c.spot - kClipBefore : 0;
            c.to = std::min<uint32_t>(static_cast<uint32_t>(c.replay.inputs.size()), c.join + kClipAfter);
            if (const LevelEntry* le = g_.content.level(e.level)) c.mount = Paths::toUtf8(le->assetRoot);
            ResourceMount m(res, c.mount);
            WorldServices ws{res, g_.app.audio(), g_.content, nullptr, 0.0f, 1.0f};
            c.playback = std::make_unique<ReplayPlayback>(ws, c.level, c.replay);
            c.playback->world().silent = true;
            c.renderer.buildProgressive(res, c.playback->world());
            c.playback->seekTick(c.from);
            c.state = 2;
        }
        if (c.state == 3) Log::warn("TAS : replay de la configuration {} indisponible ({})", tasHex(e.key), c.why);
    }
    if (c.state == 2 && c.playback) {
        // Played: the frames of the clip at its speed, looped; a jump (back, the start) simulated a little each frame.
        ResourceMount m(res, c.mount);
        ReplayPlayback& p = *c.playback;
        float wdt = 0.0f;
        if (p.seeking()) {
            p.advanceFor(8.0);  // 2.126: a few milliseconds per image (the screen keeps its pace)
        } else if (c.playing) {
            wdt = std::clamp(ui.dt(), 0.0f, 0.1f) * kSpeeds[c.speed];
            c.acc += wdt;
            int guard = 0;
            while (c.acc >= kSimDt && guard++ < 24) {
                c.acc -= kSimDt;
                if (p.tick() >= c.to || !p.step()) {
                    c.acc = 0.0f;
                    if (c.loop) p.seekTick(c.from);
                    else c.playing = false;
                    break;
                }
            }
        }
        if (!p.seeking()) {
            p.world().update(wdt);
            p.maintain(120);
        }
        p.world().silent = true;
        if (c.atClock <= 0.0 && p.chronoAt(c.from) >= 0.0f) c.atClock = p.chronoAt(c.from);
        // Drawn: the game's camera, a little closer (the clip is small).
        GameWorld& w = p.world();
        const float alpha = c.playing && !p.seeking() ? std::clamp(c.acc / kSimDt, 0.0f, 1.0f) : 1.0f;
        WorldView v = w.camera().view(static_cast<int>(r.w), static_cast<int>(r.h), alpha);
        const Vec2 centre{v.topLeft.x + r.w / v.scale * 0.5f, v.topLeft.y + r.h / v.scale * 0.5f};
        v.scale *= 1.3f;
        const Rect win{centre.x - r.w / v.scale * 0.5f, centre.y - r.h / v.scale * 0.5f, r.w / v.scale, r.h / v.scale};
        v.topLeft = {win.x - r.x / v.scale, win.y - r.y / v.scale};
        v.origin = r.pos();
        v.screenW = static_cast<int>(r.w);
        v.screenH = static_cast<int>(r.h);
        if (c.terrainLeft > 0) c.terrainLeft = c.renderer.bakeTerrain(R, 6.0, &win);
        RenderOptions opt;
        opt.lighting = false;
        R.pushClip(r);
        c.renderer.render(R, res, w, v, alpha, opt);
        R.setView(WorldView{});
        R.popClip();
        layout_.clipShown = true;
        const uint32_t t = p.tick();
        if (p.seeking()) {
            art.flat(r, 0.0f, Color{4, 6, 14, 170});
            char b[64];
            std::snprintf(b, sizeof b, "Recherche de l'instant… %d %%", static_cast<int>(std::lround(p.seekProgress() * 100.0f)));
            text(b, {r.x + ui.s(10), r.center().y - ui.s(12), r.w - ui.s(20), ui.s(24)}, 15, th.text, FontFace::Bold, Align::Center);
        } else if (t >= c.spot && t < c.join) {
            // The maneuver of the configuration being played.
            art.rim(r, ui.s(6), kViolet, std::max(1.5f, ui.s(2.5f)));
            const std::string tag = "manœuvre de la configuration";
            const float tw = std::min(r.w - ui.s(20), ui.text().measure(tag, FontFace::Bold, ui.s(12)).x + ui.s(14));
            const Rect tr{r.x + ui.s(10), r.y + ui.s(10), tw, ui.s(20)};
            art.panel(tr, ui.s(5), Color{12, 10, 30, 220});
            text(tag, {tr.x + ui.s(7), tr.y, tr.w - ui.s(14), tr.h}, 12, kViolet, FontFace::Bold);
        }
    } else if (c.state == 1) {
        text("Chargement du replay…", {r.x + ui.s(10), r.center().y - ui.s(12), r.w - ui.s(20), ui.s(24)}, 15, th.textDim, FontFace::Body, Align::Center);
    } else {
        // Not available: the drawing of the situation, and why.
        drawConfigThumb(e, {r.x + r.w * 0.25f, r.y + r.h * 0.1f, r.w * 0.5f, r.h * 0.5f}, kViolet);
        const float lines = std::floor((r.bottom() - ui.s(8) - (r.y + r.h * 0.66f)) / ui.s(17.5f));
        if (lines >= 1.0f) paragraph(c.why, r.x + ui.s(16), r.y + r.h * 0.66f, r.w - ui.s(32), 13.5f, th.textDim, static_cast<int>(std::min(3.0f, lines)));
    }
    art.rim(r, ui.s(6), kCardLine, 1.0f);
}

float AdminTas::drawClipControls(const Rect& r) {
    UIContext& ui = g_.ui;
    ResourceManager& res = g_.app.resources();
    layout_.clipControls = r;
    ClipView* c = clip_ && clip_->state == 2 && clip_->playback ? clip_.get() : nullptr;
    const bool ready = c != nullptr;
    const std::string labels[4] = {"Début", "‹ Image", c && c->playing ? "Pause" : "Lecture", "Image ›"};
    const float fs = 14.0f, g = ui.s(6), groupGap = ui.s(14);
    float w[8], total = groupGap * 2 + g * 5;
    for (int i = 0; i < 4; ++i) total += w[i] = ui.text().measure(labels[i], FontFace::Bold, ui.s(fs)).x + ui.s(26);
    for (int i = 0; i < 3; ++i) total += w[4 + i] = ui.text().measure(kSpeedLabels[i], FontFace::Bold, ui.s(13)).x + ui.s(20);
    total += w[7] = ui.text().measure("Boucle", FontFace::Bold, ui.s(13)).x + ui.s(26);
    const float k = total > r.w ? r.w / total : 1.0f;
    float x = r.x;
    auto next = [&](int i, float after) {
        const Rect b{x, r.y, w[i] * k, r.h};
        x += w[i] * k + after * k;
        return b;
    };
    ResourceMount m(res, c ? c->mount : std::string());
    if (button("clip_start", next(0, g), labels[0], ready) && c) {
        c->playback->seekTick(c->from);
        c->acc = 0.0f;
    }
    if (button("clip_prev", next(1, g), labels[1], ready) && c) {
        c->playing = false;
        if (!c->playback->seeking() && c->playback->tick() > c->from) c->playback->seekTick(c->playback->tick() - 1);
    }
    if (button("clip_play", next(2, g), labels[2], ready, true) && c) {
        if (!c->playing && c->playback->tick() >= c->to) c->playback->seekTick(c->from);
        c->playing = !c->playing;
        c->acc = 0.0f;
    }
    if (button("clip_next", next(3, groupGap), labels[3], ready) && c) {
        c->playing = false;
        if (!c->playback->seeking() && c->playback->tick() < c->to) c->playback->step();
    }
    for (int i = 0; i < 3; ++i)
        if (segment("clip_speed" + std::to_string(i), next(4 + i, i == 2 ? groupGap : g * 0.5f), kSpeedLabels[i], c ? c->speed == i : i == 2, 13) && c) c->speed = i;
    if (segment("clip_loop", next(7, 0.0f), "Boucle", c ? c->loop : true, 13) && c) c->loop = !c->loop;
    return r.h;
}

void AdminTas::drawInputs(const TasMemoryRecord& e, const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    InputManager& input = ui.input();
    layout_.inputs = r;
    if (r.h < ui.s(60)) return;
    ClipView* c = clip_ && clip_->key == e.key && clip_->state == 2 && clip_->playback ? clip_.get() : nullptr;
    // The heading, the frame shown.
    {
        std::string status;
        if (c) {
            const int i = static_cast<int>(c->playback->tick()) - static_cast<int>(c->from), n = static_cast<int>(c->to - c->from);
            char b[64];
            std::snprintf(b, sizeof b, "image %d / %d · %s s", std::clamp(i, 0, n), n, decimal1(std::max(0, i) / 120.0).c_str());
            status = b;
        }
        const float sw = status.empty() ? 0.0f : std::min(r.w * 0.4f, ui.text().measure(status, FontFace::Body, ui.s(12.5f)).x + ui.s(4));
        text(c ? "ENTRÉES DE LA COURSE (IMAGES)" : "ENTRÉES DE LA CONFIGURATION (IMAGES)", {r.x, r.y, r.w - sw - ui.s(10), ui.s(20)}, 12.5f, th.textDim, FontFace::Bold);
        if (!status.empty()) text(status, {r.right() - sw, r.y, sw, ui.s(20)}, 12.5f, th.textDim, FontFace::Body, Align::Right);
    }
    const Rect panel{r.x, r.y + ui.s(24), r.w, r.h - ui.s(24)};
    art.panel(panel, ui.s(6), kInk);
    // The frames: the clip's (the run, the maneuver in it), else the maneuver's own.
    std::vector<InputFrame> own;
    const std::vector<InputFrame>* src = nullptr;
    int a = 0, b = 0, ms = 0, mj = 0, cur = -1;
    if (c) {
        src = &c->replay.inputs;
        a = static_cast<int>(c->from), b = static_cast<int>(c->to), ms = static_cast<int>(c->spot), mj = static_cast<int>(c->join);
        cur = static_cast<int>(c->playback->tick());
    } else {
        own = e.frames.empty() ? framesOf(e.maneuver) : e.frames;
        src = &own;
        a = 0, b = static_cast<int>(own.size()), ms = 0, mj = b;
    }
    b = std::min(b, static_cast<int>(src->size()));
    if (b <= a) return;
    struct Lane {
        std::string label;
        uint32_t mask;
        Color c;
        bool count;
    };
    const Lane lanes[4] = {{e.maneuver.dir < 0 ? "← Gauche" : "→ Droite", e.maneuver.dir < 0 ? bit(Action::MoveLeft) : bit(Action::MoveRight), kCyan, false},
                           {"Saut", bit(Action::Jump), kGold, true},
                           {"Bas (glissade)", bit(Action::MoveDown), kViolet, true},
                           {"Pouvoir", kPowerBits, kPink, true}};
    float lw = 0.0f;
    for (const Lane& l : lanes) lw = std::max(lw, ui.text().measure(l.label, FontFace::Body, ui.s(12.5f)).x);
    lw = std::min(lw + ui.s(20), panel.w * 0.3f);
    const float rowH = std::clamp((panel.h - ui.s(8)) / 4.0f, ui.s(13), ui.s(26));
    const float x0 = panel.x + lw, x1 = panel.right() - ui.s(8);
    if (x1 - x0 < ui.s(40)) return;
    const float fx = (x1 - x0) / static_cast<float>(b - a);
    auto X = [&](int f) { return x0 + static_cast<float>(f - a) * fx; };
    const float top = panel.y + ui.s(4);
    if (mj > ms) art.flat({X(std::max(a, ms)), top, X(std::min(b, mj)) - X(std::max(a, ms)), rowH * 4.0f}, 0.0f, kViolet.withAlpha(30));
    for (int i = 0; i < 4; ++i) {
        const Lane& l = lanes[i];
        const float y = top + rowH * static_cast<float>(i);
        text(l.label, {panel.x + ui.s(10), y, lw - ui.s(14), rowH}, 12.5f, th.textDim);
        const Rect lane{x0, y + rowH * 0.2f, x1 - x0, rowH * 0.6f};
        art.flat(lane, 0.0f, Color{22, 30, 58, 255});
        for (int f = a; f < b;) {
            if (((*src)[static_cast<size_t>(f)].held & l.mask) == 0) {
                ++f;
                continue;
            }
            int g = f;
            while (g < b && ((*src)[static_cast<size_t>(g)].held & l.mask) != 0) ++g;
            const Rect bar{X(f), lane.y, std::max(1.0f, X(g) - X(f)), lane.h};
            art.flat(bar, 0.0f, l.c);
            if (l.count && g - f < b - a) {
                char nb[24];
                std::snprintf(nb, sizeof nb, "%d im.", g - f);
                const float tw = ui.text().measure(nb, FontFace::Bold, ui.s(10.5f)).x + ui.s(4);
                if (tw <= bar.w - ui.s(2) && lane.h >= ui.s(10.5f)) text(nb, {bar.x + ui.s(1), bar.y, bar.w - ui.s(2), bar.h}, 10.5f, Color{20, 16, 8, 255}, FontFace::Bold, Align::Center);
            }
            f = g;
        }
        ++layout_.inputRows;
    }
    if (cur >= a && cur <= b) {
        const float px = X(std::min(cur, b));
        art.line({px, panel.y + ui.s(2)}, {px, top + rowH * 4.0f}, std::max(1.0f, ui.s(1.5f)), th.text);
    }
    // A click on the lanes: that frame.
    const Rect lanesR{x0, top, x1 - x0, rowH * 4.0f};
    if (c && ui.acceptsInput() && ui.usingPointer() && lanesR.contains(input.mousePos()) && input.mousePressed(SDL_BUTTON_LEFT)) {
        const int f = std::clamp(a + static_cast<int>((input.mousePos().x - x0) / fx), a, b);
        c->playing = false;
        c->playback->seekTick(static_cast<uint32_t>(f));
    }
}

// ------------------------------------------------------------------ comments and advice

float AdminTas::drawMemoryComments(const Row& row, const TasMemoryRecord& e, const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    layout_.comments = r;
    if (r.h < ui.s(100) || r.w < ui.s(160)) return 0.0f;
    std::vector<TasMemoryComment>* mine = nullptr;
    for (auto& [key, list] : comments_)
        if (key == e.key) mine = &list;
    const int n = mine ? static_cast<int>(mine->size()) : 0;
    float y = r.y;
    {
        char b[48];
        if (n == 0) std::snprintf(b, sizeof b, "aucun commentaire");
        else if (n == 1) std::snprintf(b, sizeof b, "1 commentaire");
        else std::snprintf(b, sizeof b, "%d commentaires", n);
        const float cw = std::min(r.w * 0.4f, ui.text().measure(b, FontFace::Body, ui.s(12)).x + ui.s(4));
        text("COMMENTAIRES ET CONSEILS", {r.x, y, r.w - cw - ui.s(8), ui.s(18)}, 12.5f, th.textDim, FontFace::Bold);
        text(b, {r.right() - cw, y, cw, ui.s(18)}, 12, th.textDim, FontFace::Body, Align::Right);
        y += ui.s(22);
    }
    const Rect field{r.x, y, r.w, ui.s(32)};
    ui.textField("mem_comment", field, commentDraft_, "Un commentaire sur cette configuration (ex. : le 2e appui pourrait partir plus tôt)", 300);
    layout_.buttons.push_back(field);
    y += ui.s(38);
    auto trimmed = [](std::string s) {
        while (!s.empty() && (s.back() == ' ' || s.back() == '\n')) s.pop_back();
        size_t i = 0;
        while (i < s.size() && s[i] == ' ') ++i;
        return s.substr(i);
    };
    const std::string draft = trimmed(commentDraft_);
    auto addComment = [&](const std::string& t) {
        const std::time_t now = std::time(nullptr);
        char iso[32] = "";
        if (const std::tm* tm = std::gmtime(&now)) std::strftime(iso, sizeof iso, "%Y-%m-%dT%H:%M:%SZ", tm);
        std::vector<TasMemoryComment>* list = nullptr;
        for (auto& [key, l] : comments_)
            if (key == e.key) list = &l;
        if (!list) {
            comments_.push_back({e.key, {}});
            list = &comments_.back().second;
        }
        list->push_back({t, iso});
        if (list->size() > 50) list->erase(list->begin());
        const fs::path file = Paths::userDir() / "tas" / "memory_comments.json";
        std::error_code ec;
        fs::create_directories(file.parent_path(), ec);
        if (!FileUtil::writeTextAtomic(file, tasMemoryCommentsJson(comments_).dump(1))) say_("Écriture du commentaire impossible.", true);
    };
    // « Commenter », « On peut aller plus vite ici » (an advice to the training under way).
    const TasAdviceState* st = nullptr;
    const TasAdvice* adv = configAdvice(row, e.key, &st);
    const bool pending = adv && (!st || st->status != "done");
    std::string why;
    const bool can = canAdvise(row, &why) && !pending;
    if (pending) why = "Un conseil est déjà en test pour cette configuration.";
    {
        const std::string c1 = "Commenter", c2 = "On peut aller plus vite ici";
        float w1 = ui.text().measure(c1, FontFace::Bold, ui.s(15)).x + ui.s(30), w2 = ui.text().measure(c2, FontFace::Bold, ui.s(15)).x + ui.s(30);
        const float bh = ui.s(32), g = ui.s(8);
        if (w1 + g + w2 > r.w) {
            const float k = (r.w - g) / (w1 + w2);
            w1 *= k, w2 *= k;
        }
        const Rect b2{r.x + w1 + g, y, w2, bh};
        if (button("mem_comment_send", {r.x, y, w1, bh}, c1, !draft.empty())) {
            addComment(draft);
            commentDraft_.clear();
        }
        if (!can && ui.acceptsInput() && ui.usingPointer() && b2.contains(ui.input().mousePos()) && charts::showTip(ui, rowTip_, {b2.center().x, b2.y}, b2)) rowTip_.title = why;
        if (button("mem_faster", b2, c2, can, true)) {
            TasAdvice a;
            a.kind = TasAdvice::Kind::Config;
            a.config = e.key;
            a.minutes = TasAdvice::kDefaultMinutes;
            a.text = draft.substr(0, TasAdvice::kMaxText);
            std::string fail;
            if (g_.tasTraining.sendAdvice({row.local.levelId, row.local.category}, a, &fail)) {
                if (!draft.empty()) addComment(draft), commentDraft_.clear();
                char b[160];
                std::snprintf(b, sizeof b, "Conseil envoyé : l'IA re-cherche la configuration n°%d plus largement (un cœur, %d min).", e.number, a.minutes);
                say_(b, false);
            } else {
                say_(fail, true);
            }
        }
        y += bh + ui.s(8);
    }
    // The advice for it (where it stands), then the comments (the newest first); else what the button does.
    if (adv && y + ui.s(60) <= r.bottom()) {
        const float top = y;
        const Rect in{r.x + ui.s(10), y + ui.s(6), r.w - ui.s(20), 0.0f};
        float cy = in.y;
        const std::string status = !st ? std::string("envoyé") : st->status == "queued" ? std::string("en attente") : st->status == "testing" ? std::string("en test · 1 cœur") : std::string("testé");
        const float sw = std::min(in.w * 0.5f, ui.text().measure(status, FontFace::Body, ui.s(12)).x + ui.s(4));
        text("Conseil à l'IA", {in.x, cy, in.w - sw - ui.s(6), ui.s(18)}, 13, th.text, FontFace::Bold);
        text(status, {in.right() - sw, cy, sw, ui.s(18)}, 12, st && st->status == "done" ? th.success : kCyan, FontFace::Body, Align::Right);
        cy += ui.s(20);
        cy += paragraph("Re-chercher cette configuration plus largement : tenues ±50 %, appui ±12 images, glissade, pouvoirs.", in.x, cy, in.w, 12, th.textDim, 2);
        const int64_t tried = st ? st->tried : 0, total = st ? std::max(st->total, st->tried) : 0;
        if (cy + ui.s(26) <= r.bottom()) {
            const Rect bar{in.x, cy + ui.s(3), in.w, ui.s(5)};
            art.panel(bar, ui.s(2.5f), Color{34, 44, 85, 255});
            if (total > 0) art.panel({bar.x, bar.y, bar.w * static_cast<float>(tried) / static_cast<float>(total), bar.h}, ui.s(2.5f), kCyan);
            cy += ui.s(11);
            int tone = 0;
            const std::string result = adviceResult(*adv, st, &tone);
            const std::string left = countText(tried) + " / " + countText(total) + " variations";
            const float rw = std::min(in.w * 0.55f, ui.text().measure(result, FontFace::Body, ui.s(11.5f)).x + ui.s(4));
            text(left, {in.x, cy, in.w - rw - ui.s(6), ui.s(16)}, 11.5f, th.textDim);
            text(result, {in.right() - rw, cy, rw, ui.s(16)}, 11.5f, tone > 0 ? th.success : tone < 0 ? th.danger : th.textDim, FontFace::Body, Align::Right);
            cy += ui.s(17);
        }
        const Rect card{r.x, top, r.w, cy + ui.s(6) - top};
        art.rim(card, ui.s(8), Color{44, 61, 110, 255}, 1.0f);
        y = card.bottom() + ui.s(8);
        ++layout_.adviceDrawn;
    }
    int hidden = 0;
    if (mine)
        for (auto it = mine->rbegin(); it != mine->rend(); ++it) {
            const float lineH = ui.s(16.5f);
            if (y + ui.s(24) + lineH > r.bottom()) {
                ++hidden;
                continue;
            }
            const float top = y;
            text("Vous · " + stamp(it->at), {r.x + ui.s(10), y + ui.s(5), r.w - ui.s(20), ui.s(17)}, 12, th.textDim, FontFace::Bold);
            const int lines = std::clamp(static_cast<int>((r.bottom() - (y + ui.s(24))) / lineH), 1, 3);
            const float h = paragraph(it->text, r.x + ui.s(10), y + ui.s(23), r.w - ui.s(20), 12.5f, th.text, lines, FontFace::Body, true);
            const Rect card{r.x, top, r.w, ui.s(23) + h + ui.s(5)};
            art.rim(card, ui.s(8), kCardLine, 1.0f);
            y = card.bottom() + ui.s(6);
            ++layout_.commentsDrawn;
        }
    if (hidden > 0 && y + ui.s(18) <= r.bottom()) {
        char b[64];
        std::snprintf(b, sizeof b, "+ %d commentaires plus anciens", hidden);
        text(b, {r.x, y, r.w, ui.s(18)}, 12, th.textDim);
        y += ui.s(20);
    }
    if (!adv && n == 0) {
        const int lines = static_cast<int>((r.bottom() - y) / ui.s(16.5f));
        if (lines >= 1)
            y += paragraph("« On peut aller plus vite ici » envoie un conseil à l'IA de l'entraînement en cours : elle re-cherche cette configuration plus largement "
                           "(un cœur, 10 min), dit ce qu'elle a trouvé et ne la remplace que par une manœuvre plus rapide. Les commentaires restent attachés à la "
                           "configuration, sur cet ordinateur.",
                           r.x, y, r.w, 12.5f, th.textDim, std::min(lines, 7));
    }
    return y - r.y;
}

}  // namespace cosmic
