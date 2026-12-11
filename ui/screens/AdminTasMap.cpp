// ADMINISTRATION › TAS, 2.104 (docs/TAS.md « La carte du TAS », « Conseiller l'IA »): the tabs of the
// row selected after its curve —
//   * « Carte »: the REAL level drawn small (the game's own renderer, its terrain baked over a few
//     frames), zoomed with the wheel, + / −, the triggers, moved with a drag, the arrows, the left
//     stick; on it the best run (gold), the run the training started from (dashed), the anchor points
//     of the trajectories with the ways their best variations went (the useful ones: they re-join the
//     best run earlier), the essayeurs live (what each one plays now), what the memory learned here,
//     the advice sent, the sections' borders; under it the whole level with the part shown, the
//     sections and the activity (a click goes there), the layers; at its right the essayeurs, the
//     last thoughts, the memory, the advice and where each one stands;
//   * one tab per section: its time on the best run and on the start run, what was gained there, the
//     anchor points searched out of those found on the best run now (the census of the tool), its map
//     (the places, the ways tried, the three best labelled), its anchor points along the time of the
//     section, its best tries (a click centres them) and the essayeurs on it — and, when the start
//     run was faster there, a « Piste »: advise the tool's splice of the start run;
//   * an advice: a frame drawn on the map (the mouse; E or X, then the arrows or the stick), words
//     the TAS's AI understands (TasAdvice: French or English), what it understood as labels a click
//     corrects, sent to the training (TasTraining::sendAdvice) which tests it on a core of its own.
// Every text measured (AdminTas::text fits and elides; wrapped paragraphs cut at their lines); the
// labels of the map placed one under another, never over a text nor under the advice's popover.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <future>
#include <optional>

#include "engine/core/I18n.h"
#include "engine/core/Log.h"
#include "engine/core/Tasks.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/player/Player.h"
#include "game/tas/TasCurve.h"
#include "game/tas/TasTraining.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/AdminTas.h"
#include "ui/screens/AdminTasParts.h"
#include "ui/widgets/Charts.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

using namespace tasadmin;
using namespace tasmap;


namespace {

const Color kGold{255, 207, 90, 255};
const Color kStartRun{150, 160, 196, 255};
const Color kGreen{95, 227, 138, 255};
const Color kPale{167, 240, 192, 255};
const Color kGrey{138, 148, 180, 255};
const Color kRed{255, 107, 107, 255};
const Color kViolet{180, 140, 255, 255};
const Color kCyan{89, 215, 255, 255};
const Color kCard{18, 25, 51, 240};
const Color kCardLine{39, 50, 92, 255};
const Color kMapBg{10, 15, 34, 255};
const Color kInk{6, 9, 20, 225};
// 2.111.1 (docs/TAS.md « Le plancher »): what a section's floor counts and ignores (its tooltip).
const char* const kFloorTip =
    "Le plus court possible avec les pouvoirs déjà obtenus, l'énergie et les recharges ; ignore les ennemis et les plateformes à attendre.";

Color workerColor(size_t i) {
    static const Color c[] = {{255, 159, 67, 255}, {255, 107, 213, 255}, {61, 224, 192, 255}, {120, 170, 255, 255}, {255, 230, 110, 255}, {200, 130, 255, 255}};
    return c[i % 6];
}

}  // namespace

namespace tasmap {

/// « 10,984 s », « −1,549 s », « +2,000 s » (seconds, the French decimal comma).
std::string seconds(int64_t ms, bool sign) {
    char b[40];
    std::snprintf(b, sizeof b, "%s%.3f s", ms < 0 ? "−" : sign && ms > 0 ? "+" : "", static_cast<double>(ms < 0 ? -ms : ms) / 1000.0);
    std::string s = b;
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

/// « x 4 802 »
std::string atX(int x) { return "x " + countText(std::max(0, x)); }

/// The tab's name of a section: « DÉPART → CP1 », « CP2 → CP3 », « CP6 → ARRIVÉE ».
std::string sectionTabName(int k, int checkpoints) {
    char b[48];
    if (checkpoints <= 0) std::snprintf(b, sizeof b, "DÉPART → ARRIVÉE");
    else if (k == 0) std::snprintf(b, sizeof b, "DÉPART → CP%d", 1);
    else if (k >= checkpoints) std::snprintf(b, sizeof b, "CP%d → ARRIVÉE", k);
    else std::snprintf(b, sizeof b, "CP%d → CP%d", k, k + 1);
    return b;
}

/// The times of a run in each section (start → CP1, …, CPn → exit); empty when one is missing.
std::vector<int64_t> sectionTimes(const std::vector<int64_t>& splits, int64_t timeMs, int sections) {
    std::vector<int64_t> out;
    if (timeMs <= 0 || sections <= 0 || static_cast<int>(splits.size()) < sections - 1) return out;
    int64_t prev = 0;
    for (int k = 0; k + 1 < sections; ++k) {
        const int64_t s = splits[static_cast<size_t>(k)];
        if (s <= prev) return {};
        out.push_back(s - prev);
        prev = s;
    }
    if (timeMs <= prev) return {};
    out.push_back(timeMs - prev);
    return out;
}

RunTimes runTimesOf(const TasProgress* p, const TasCurveVersion* v, int checkpoints) {
    RunTimes r;
    r.sections = checkpoints + 1;
    if (p && p->bestMs > 0) r.bestMs = p->bestMs, r.bestSplits = p->bestSplits;
    if (p && p->seedMs > 0) r.startMs = p->seedMs, r.startSplits = p->seedSplits;
    if (v) {
        const TasCurvePoint* first = nullptr;
        const TasCurvePoint* best = nullptr;
        for (const TasCurvePoint& pt : v->points) {
            if (!pt.best()) continue;
            if (!first) first = &pt;
            if (!best || pt.timeMs < best->timeMs) best = &pt;
        }
        if (r.bestMs == 0 && best) r.bestMs = best->timeMs, r.bestSplits = best->splits;
        if (r.startMs == 0 && first) r.startMs = first->timeMs, r.startSplits = first->splits;
    }
    r.best = sectionTimes(r.bestSplits, r.bestMs, r.sections);
    r.start = sectionTimes(r.startSplits, r.startMs, r.sections);
    return r;
}

const TasCurveVersion* currentVersion(GameServices& g, const Row& row) {
    const TasCurve* curve = g.tasTraining.curves().find(row.local.levelId, row.local.category);
    return curve && !row.local.hash.empty() ? curve->find(row.local.hash, kSimulationVersion) : nullptr;
}

int checkpointCount(const TasProgress* p, const TasCurveVersion* v) {
    size_t n = p ? p->checkpoints.size() : 0;
    if (n == 0 && v) {
        // The version's own list, or as many as its windows and its best runs count.
        n = v->checkpoints.size();
        for (const TasCurveWindow& w : v->windows) n = std::max(n, w.stats.checkpoints.size());
        for (const TasCurvePoint& pt : v->points)
            if (pt.best()) n = std::max(n, pt.splits.size());
    }
    return static_cast<int>(std::min<size_t>(n, TasAttemptWindow::kMaxSections - 1));
}

/// A checkpoint's label in the level (the progress file's, else the curve's): « Canopée brisée ».
std::string checkpointLabel(const TasProgress* p, const TasCurveVersion* v, int k) {
    if (k < 1) return "Départ";
    const size_t i = static_cast<size_t>(k - 1);
    if (p && i < p->checkpoints.size() && !p->checkpoints[i].label.empty()) return p->checkpoints[i].label;
    if (v && i < v->checkpoints.size() && !v->checkpoints[i].label.empty()) return v->checkpoints[i].label;
    return "CP" + std::to_string(k);
}

/// World ↔ screen of a map view drawn in `dst`.
Vec2 toScreen(const AdminTas::MapView& v, const Rect& dst, float x, float y) {
    return {dst.center().x + (x - v.cx) * v.scale, dst.center().y + (y - v.cy) * v.scale};
}
Vec2 toWorld(const AdminTas::MapView& v, const Rect& dst, Vec2 s) {
    return {v.cx + (s.x - dst.center().x) / std::max(1.0e-4f, v.scale), v.cy + (s.y - dst.center().y) / std::max(1.0e-4f, v.scale)};
}
Rect visibleWorld(const AdminTas::MapView& v, const Rect& dst) {
    const float w = dst.w / std::max(1.0e-4f, v.scale), h = dst.h / std::max(1.0e-4f, v.scale);
    return {v.cx - w * 0.5f, v.cy - h * 0.5f, w, h};
}
void fitView(AdminTas::MapView& v, const Rect& box, const Rect& dst) {
    v.scale = std::min(dst.w / std::max(1.0f, box.w), dst.h / std::max(1.0f, box.h));
    v.cx = box.center().x;
    v.cy = box.center().y;
    v.set = true;
}

}  // namespace tasmap

namespace {

/// A polyline of world points (x, y pairs), plain or dashed.
void polyline(Renderer& R, const AdminTas::MapView& v, const Rect& dst, const TasPath& pts, Color c, float th, float dash = 0.0f) {
    if (pts.size() < 4) return;
    const Rect vis = visibleWorld(v, dst).expanded(200.0f);
    float carry = 0.0f;
    bool on = true;
    for (size_t i = 2; i + 1 < pts.size(); i += 2) {
        const Vec2 a{static_cast<float>(pts[i - 2]), static_cast<float>(pts[i - 1])}, b{static_cast<float>(pts[i]), static_cast<float>(pts[i + 1])};
        if (!vis.contains(a) && !vis.contains(b)) continue;
        const Vec2 sa = toScreen(v, dst, a.x, a.y), sb = toScreen(v, dst, b.x, b.y);
        if (dash <= 0.0f) {
            R.drawLine(sa, sb, c, th);
            continue;
        }
        // Dashed: the pattern carried along the line.
        const float len = std::hypot(sb.x - sa.x, sb.y - sa.y);
        float t = 0.0f;
        while (t < len) {
            const float step = std::min(len - t, dash - carry);
            if (on) {
                const float u0 = t / std::max(len, 1.0e-4f), u1 = (t + step) / std::max(len, 1.0e-4f);
                R.drawLine({sa.x + (sb.x - sa.x) * u0, sa.y + (sb.y - sa.y) * u0}, {sa.x + (sb.x - sa.x) * u1, sa.y + (sb.y - sa.y) * u1}, c, th);
            }
            t += step;
            carry += step;
            if (carry >= dash - 1.0e-3f) carry = 0.0f, on = !on;
        }
    }
}

void dashedRect(Renderer& R, const Rect& r, Color c, float th, float dash) {
    auto seg = [&](Vec2 a, Vec2 b) {
        const float len = std::hypot(b.x - a.x, b.y - a.y);
        for (float t = 0.0f; t < len; t += dash * 2.0f) {
            const float u0 = t / std::max(len, 1.0f), u1 = std::min(len, t + dash) / std::max(len, 1.0f);
            R.drawLine({a.x + (b.x - a.x) * u0, a.y + (b.y - a.y) * u0}, {a.x + (b.x - a.x) * u1, a.y + (b.y - a.y) * u1}, c, th);
        }
    };
    seg({r.x, r.y}, {r.right(), r.y});
    seg({r.right(), r.y}, {r.right(), r.bottom()});
    seg({r.right(), r.bottom()}, {r.x, r.bottom()});
    seg({r.x, r.bottom()}, {r.x, r.y});
}

/// What an anchor point found, for a label or a list: « rejoint la course 1,942 s plus tôt ».
Color anchorColor(const TasAnchor& a) { return a.gainMs > 0 || a.lead >= 36 ? kGreen : a.lead > 0 ? kPale : kGrey; }

}  // namespace

// ------------------------------------------------------------------ the tabs and their data

std::string tasadmin::adviceResult(const TasAdvice& a, const TasAdviceState* st, int* tone) {
    if (tone) *tone = 0;
    const bool config = a.kind == TasAdvice::Kind::Config || a.kind == TasAdvice::Kind::Apply;
    if (!st) return "envoyé, l'entraînement le lit…";
    if (st->why == "no_spot") return config ? "cette configuration n'est pas sur la meilleure course" : "aucun point d'accroche dans le cadre";
    if (st->why == "no_power") return "ce pouvoir n'est pas porté là";
    if (st->why == "no_seed") return "course de départ inconnue";
    if (st->foundMs > 0) {
        if (tone) *tone = st->verdict == "refused" ? -1 : 1;
        return st->verdict == "kept"      ? "course gardée : " + seconds(-st->gainMs, false)
               : st->verdict == "refused" ? std::string("course refusée à la vérification")
               : st->verdict == "beaten"  ? std::string("dépassée par une course plus rapide")
                                          : seconds(-st->gainMs, false) + " : en vérification";
    }
    if (st->leadFrames > 0) {
        if (tone) *tone = 1;
        return "rejoint " + seconds(static_cast<int64_t>(st->leadFrames) * 1000 / 120, false) + " plus tôt";
    }
    if (st->status == "done") return a.kind == TasAdvice::Kind::Splice ? std::string("pas plus rapide") : config ? std::string("rien de plus rapide") : std::string("aucune ne rejoint plus tôt");
    return "…";
}

const TasProgress* AdminTas::mapProgress(const Row& row) const {
    const TasTraining::Job* job = g_.tasTraining.jobFor({row.local.levelId, row.local.category});
    if (job && job->progress && (job->state == TasTraining::JobState::Running || job->state == TasTraining::JobState::Stopping)) return &*job->progress;
    return previewProgress_ ? &*previewProgress_ : nullptr;
}

const TasRuns* AdminTas::mapRuns(const Row& row) const {
    const TasTraining::Job* job = g_.tasTraining.jobFor({row.local.levelId, row.local.category});
    if (job && job->runs) return &*job->runs;
    return previewRuns_ ? &*previewRuns_ : nullptr;
}

std::vector<TasAdvice> AdminTas::adviceSent(const Row& row) const {
    const TasTraining::Job* job = g_.tasTraining.jobFor({row.local.levelId, row.local.category});
    if (job && !job->advice.empty()) return job->advice;
    return previewAdvice_;
}

bool AdminTas::canAdvise(const Row& row, std::string* why) const {
    const TasTraining::Job* job = g_.tasTraining.jobFor({row.local.levelId, row.local.category});
    const bool live = job && job->state == TasTraining::JobState::Running && job->progress;
    if (!live) {
        if (why) *why = "Un conseil va à un entraînement en cours de cette paire : lancez « Entraîner ».";
        return false;
    }
    if (!job->progress->director || !g_.tasTraining.settings().director) {
        if (why) *why = "Un conseil va à l'IA du TAS : activez « IA du TAS » et relancez l'entraînement.";
        return false;
    }
    if (job->advice.size() >= static_cast<size_t>(TasAdvice::kMaxAdvice)) {
        if (why) *why = "Trop de conseils pour cet entraînement : arrêtez-le et relancez-le.";
        return false;
    }
    return true;
}

int64_t tasadmin::adviceGainMs(const TasAdviceState* st) {
    // Only a run of the advice verified and kept (written): its gain on the best run it started from.
    return st && st->foundMs > 0 && st->verdict == "kept" ? std::max<int64_t>(0, st->gainMs) : 0;
}

std::string tasadmin::shortDelta(int64_t ms) {
    char b[40];
    std::snprintf(b, sizeof b, "%s%.2f s", ms < 0 ? "−" : ms > 0 ? "+" : "", static_cast<double>(ms < 0 ? -ms : ms) / 1000.0);
    std::string s = b;
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

namespace {

/// Why an advice done gained nothing, in a few words (French).
std::string noGainWhy(const TasAdvice& a, const TasAdviceState& st) {
    const bool config = a.kind == TasAdvice::Kind::Config || a.kind == TasAdvice::Kind::Apply;
    if (st.why == "no_spot") return config ? "pas sur la meilleure course" : "aucun point d'accroche dans le cadre";
    if (st.why == "no_power") return "ce pouvoir n'est pas porté là";
    if (st.why == "no_seed") return "course de départ inconnue";
    if (st.why == "no_arena") return "cet ennemi n'est dans aucune arène combattue";
    if (st.why == "no_run" || st.why == "no_target") return "rien à chercher";
    if (st.foundMs > 0 && st.verdict == "refused") return "course refusée à la vérification";
    if (st.foundMs > 0 && st.verdict == "beaten") return "dépassée par une course plus rapide";
    if (a.kind == TasAdvice::Kind::Target) {
        if (st.obeying <= 0) return "aucun chemin ne fait ce qu'il demande";
        if (st.finishMs > 0 && st.bestRunMs > 0) return "le plus rapide qui le fait finit " + seconds(st.finishMs - st.bestRunMs, true) + " après";
        return "pas plus rapide";
    }
    if (st.leadFrames > 0) return "rejoint " + seconds(static_cast<int64_t>(st.leadFrames) * 1000 / 120, false) + " plus tôt sans tenir jusqu'à l'arrivée";
    if (a.kind == TasAdvice::Kind::Splice || a.kind == TasAdvice::Kind::Focus) return "pas plus rapide";
    if (st.why == "time") return "temps écoulé sans course plus rapide";
    return config ? "rien de plus rapide" : "aucune ne rejoint plus tôt";
}

/// The best advance it found so far (ms; 0: nothing yet), for « meilleur −0,050 s ».
int64_t advanceOf(const TasAdvice& a, const TasAdviceState& st) {
    if (st.foundMs > 0 && st.gainMs > 0) return st.gainMs;
    if (a.kind == TasAdvice::Kind::Target) return st.finishMs > 0 && st.bestRunMs > st.finishMs ? st.bestRunMs - st.finishMs : 0;
    return st.leadFrames > 0 ? static_cast<int64_t>(st.leadFrames) * 1000 / 120 : 0;
}

}  // namespace

std::string tasadmin::adviceLive(const TasAdvice& a, const TasAdviceState* st, double unreadSeconds, int* tone) {
    if (tone) *tone = 0;
    if (!st) {
        if (unreadSeconds >= 6.0) {
            if (tone) *tone = -1;
            return "pas encore lu : l'entraînement est-il lancé ?";
        }
        return "envoyé, l'IA le lit…";
    }
    if (st->status == "queued")
        return a.kind == TasAdvice::Kind::Splice || a.kind == TasAdvice::Kind::Focus ? std::string("reçu par l'IA · au tour suivant")
                                                                                       : std::string("reçu par l'IA · en attente de son cœur");
    if (st->status == "testing") {
        if (a.kind == TasAdvice::Kind::Splice) return "en cours : assemblage du tour";
        if (a.kind == TasAdvice::Kind::Focus) return "en cours : les essayeurs sur la section";
        const int64_t adv = advanceOf(a, *st);
        const std::string who = st->workers == 1 ? std::string("1 essayeur") : std::to_string(st->workers) + " essayeurs";
        const std::string tries = st->tried == 1 ? std::string("1 essai") : countText(st->tried) + " essais";
        if (adv > 0) {
            if (tone) *tone = 1;
            return "en cours : " + who + ", " + tries + ", meilleur " + seconds(-adv, false);
        }
        return "en cours : " + who + ", " + tries + ", rien de plus rapide encore";
    }
    if (const int64_t g = adviceGainMs(st); g > 0) {
        if (tone) *tone = 1;
        return "terminé : gain de " + seconds(g, false);
    }
    if (st->foundMs > 0 && st->verdict.empty()) {
        if (tone) *tone = 1;
        return "terminé : " + seconds(-st->gainMs, false) + ", en vérification";
    }
    if (st->kind == "forget") return "terminé : oubliée";
    if (st->kind == "retry") return "terminé : réessayée au prochain entraînement";
    if (tone) *tone = -1;
    return "terminé : aucun gain (" + noGainWhy(a, *st) + ")";
}

std::string tasadmin::adviceShort(const TasAdvice& a, const TasAdviceState* st, double unreadSeconds, int* tone) {
    if (tone) *tone = 0;
    if (!st) {
        if (unreadSeconds >= 6.0 && tone) *tone = -1;
        return unreadSeconds >= 6.0 ? "pas encore lu" : "envoyé";
    }
    if (st->status == "queued") return "reçu";
    if (st->status == "testing") return "en cours";
    if (const int64_t g = adviceGainMs(st); g > 0) {
        if (tone) *tone = 1;
        return seconds(-g, false);
    }
    if (st->foundMs > 0 && st->verdict.empty()) return "en vérification";
    if (st->kind == "forget" || st->kind == "retry") return "fait";
    if (tone) *tone = -1;
    return "aucun gain";
}

bool tasadmin::workerIn(const TasProgress& p, const TasWorker& w, int k) {
    // Searching one section (the beam there, a slice on a window of one section): that one.
    if (w.last >= 0 && w.first == w.last) return k == w.first;
    if (w.live && w.clockMs > 0 && !p.bestSplits.empty()) {
        // Its try now: the section of its clock on the best run.
        int s = 0;
        while (static_cast<size_t>(s) < p.bestSplits.size() && w.clockMs >= p.bestSplits[static_cast<size_t>(s)]) ++s;
        return s == k;
    }
    // A window of several sections: each of them; the whole level, saying nothing of where: none (2.113: never every one).
    return w.last >= 0 && k >= w.first && k <= w.last;
}

int tasadmin::essayeursIn(const TasProgress& p, int k) {
    int n = 0;
    for (const TasWorker& w : p.workers) n += workerIn(p, w, k) ? 1 : 0;
    return n;
}

std::string tasadmin::trainingPhaseText(const TasProgress& p) {
    char b[200];
    const int n = std::max(1, p.sections);
    if (p.bestMs <= 0) {
        // No verified run yet: the beam goes through the level section by section (the first phase).
        if (p.section > 0)
            std::snprintf(b, sizeof b, "Phase 1 · première course complète : le faisceau cherche section par section (section %d/%d)", std::min(p.section, n), n);
        else
            std::snprintf(b, sizeof b, "Phase 1 · première course complète : le faisceau cherche section par section");
        return b;
    }
    // A verified run: the rounds improve it, a section at a time (and one more beside it).
    std::vector<int> where;
    if (p.focusFirst > 0) where.push_back(p.focusFirst);
    for (const TasAllocation& a : p.allocation)
        if (a.trainers > 0 && a.section > 0 && std::find(where.begin(), where.end(), a.section) == where.end() && where.size() < 2) where.push_back(a.section);
    if (where.empty()) return "Phase 2 · amélioration de la meilleure course : tout le niveau";
    if (where.size() == 1) std::snprintf(b, sizeof b, "Phase 2 · amélioration de la meilleure course : section %d", where[0]);
    else std::snprintf(b, sizeof b, "Phase 2 · amélioration de la meilleure course : sections %d et %d", where[0], where[1]);
    return b;
}

std::vector<GapMark> tasadmin::gapMarks(const std::vector<std::pair<double, int64_t>>& samples, int64_t minMs, const std::function<Vec2(double)>& feetAt,
                                        const std::function<int(double)>& sectionAt) {
    std::vector<GapMark> out;
    if (samples.size() < 2) return out;
    // A stretch goes on while the gap keeps moving the same way (a turn back by less than minMs / 2 is noise);
    // it is kept when it moved by minMs or more.
    size_t start = 0, peak = 0;
    int dir = 0;
    auto close = [&](size_t a, size_t b) {
        while (a + 1 < b && samples[a + 1].second == samples[a].second) ++a;  // (a flat start is not part of the change)
        const int64_t d = samples[b].second - samples[a].second;
        if (std::llabs(d) < minMs || b <= a) return;
        GapMark m;
        m.from = samples[a].first;
        m.to = samples[b].first;
        m.t = (m.from + m.to) * 0.5;
        m.deltaMs = d;
        if (feetAt) m.at = feetAt(m.t);
        if (sectionAt) m.section = sectionAt(m.t);
        out.push_back(m);
    };
    for (size_t i = 1; i < samples.size(); ++i) {
        const int64_t g = samples[i].second, gp = samples[peak].second;
        if (dir == 0) {
            if (g != samples[start].second) dir = g > samples[start].second ? 1 : -1, peak = i;
            continue;
        }
        if ((dir > 0 && g > gp) || (dir < 0 && g < gp)) {  // (a flat stretch keeps its first sample: the change ends there)
            peak = i;
            continue;
        }
        if (std::llabs(g - gp) * 2 >= minMs) {
            // Turned back for real: the stretch to its peak, a new one from there.
            close(start, peak);
            start = peak;
            peak = i;
            dir = g > samples[start].second ? 1 : -1;
        }
    }
    if (dir != 0) close(start, peak);
    return out;
}

std::vector<AdminTas::TabInfo> AdminTas::tabsOf(const Row& row) const {
    std::vector<TabInfo> out = {{TabKind::Curve, 0}, {TabKind::Map, 0}};
    const TasProgress* p = mapProgress(row);
    const TasCurveVersion* v = currentVersion(g_, row);
    const int n = checkpointCount(p, v);
    const RunTimes rt = runTimesOf(p, v, n);
    if (n > 0 || rt.bestMs > 0)
        for (int k = 0; k <= n; ++k) out.push_back({TabKind::Section, k});
    // « IA »: the thoughts of the training under way, the configurations of the memory (always there).
    out.push_back({TabKind::Mind, 0});
    // 2.106: « Meilleure course »: the best run of the training against the TAS shown today (always there).
    out.push_back({TabKind::Best, 0});
    return out;
}

bool AdminTas::fullPageTab(const Row& row) const {
    const auto tabs = tabsOf(row);
    if (cpTab_ < 0 || cpTab_ >= static_cast<int>(tabs.size())) return false;
    const TabKind k = tabs[static_cast<size_t>(cpTab_)].kind;
    return k == TabKind::Map || k == TabKind::Section || k == TabKind::Mind || k == TabKind::Best;
}

float AdminTas::drawTabs(const Row& row, const Rect& r, const std::vector<TabInfo>& tabs) {
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    Renderer& R = ui.r();
    InputManager& input = ui.input();
    const TasProgress* p = mapProgress(row);
    const TasCurveVersion* v = currentVersion(g_, row);
    const int n = checkpointCount(p, v);
    const RunTimes rt = runTimesOf(p, v, n);
    // Each tab: its name, a line under it (a section's gain on the start run, green or red).
    struct T {
        std::string title, sub;
        Color subColor;
        float want = 0.0f;
        bool flex = false;
    };
    std::vector<T> ts;
    const float fT = 14.0f, fS = 11.0f;
    for (const TabInfo& t : tabs) {
        T x;
        switch (t.kind) {
            case TabKind::Curve: x.title = "Courbe"; break;
            case TabKind::Map:
                x.title = "Carte";
                x.sub = "essais et apprentissages";
                x.subColor = th.textDim;
                break;
            case TabKind::Section: {
                // 2.106: the section's own time on the best run (« — » when not known: never a 0 made up), green or
                // red when it gained or lost on the run the training started from.
                x.title = sectionTabName(t.section, n);
                x.flex = true;
                const size_t k = static_cast<size_t>(t.section);
                if (k < rt.best.size() && rt.best[k] > 0) {
                    x.sub = seconds(rt.best[k], false);
                    const int64_t d = k < rt.start.size() ? rt.best[k] - rt.start[k] : 0;
                    x.subColor = d < 0 ? th.success : d > 0 ? th.danger : th.textDim;
                } else {
                    x.sub = "—";
                    x.subColor = th.textDim;
                }
                break;
            }
            case TabKind::Mind:
                x.title = "IA";
                x.sub = "pensées · mémoire";
                x.subColor = th.textDim;
                break;
            case TabKind::Best:
                x.title = "Meilleure course";
                x.sub = "replay · gains sur le TAS";
                x.subColor = th.textDim;
                break;
        }
        x.want = std::max(ui.text().measure(x.title, FontFace::Bold, ui.s(fT)).x, x.sub.empty() ? 0.0f : ui.text().measure(x.sub, FontFace::Body, ui.s(fS)).x) + ui.s(26);
        ts.push_back(x);
    }
    // Widths: each its own; the sections share what is left (the same width each); all narrower
    // together when they do not fit (the labels then fitted, never over the next tab).
    const float gap = ui.s(3);
    float fixed = 0.0f, flexWant = 0.0f;
    int flexN = 0;
    for (const T& x : ts) {
        if (x.flex) flexWant = std::max(flexWant, x.want), ++flexN;
        else fixed += x.want;
    }
    const float room = r.w - gap * static_cast<float>(std::max<size_t>(1, ts.size()) - 1);
    std::vector<float> w(ts.size());
    if (fixed + flexWant * static_cast<float>(flexN) <= room) {
        const float each = flexN > 0 ? (room - fixed) / static_cast<float>(flexN) : 0.0f;
        for (size_t i = 0; i < ts.size(); ++i) w[i] = ts[i].flex ? each : ts[i].want;
        if (flexN == 0 && fixed < room) {
            // (no section: the tabs keep their width)
        }
    } else {
        const float k = room / std::max(1.0f, fixed + flexWant * static_cast<float>(flexN));
        for (size_t i = 0; i < ts.size(); ++i) w[i] = (ts[i].flex ? flexWant : ts[i].want) * k;
    }
    float total = 0.0f;
    for (float x : w) total += x;
    total += gap * static_cast<float>(std::max<size_t>(1, ts.size()) - 1);
    const charts::Pointing tp = charts::pointing(ui, "cptabs", {r.x, r.y, std::min(r.w, total), r.h});
    tabsFocused_ = tp.keys;
    const int count = static_cast<int>(ts.size());
    if (tp.keys && count > 0) {
        int t = cpTab_;
        if (input.menuPressed(Action::MenuLeft) || input.menuPressed(Action::MenuTabPrev)) t = (t + count - 1) % count;
        if (input.menuPressed(Action::MenuRight) || input.menuPressed(Action::MenuTabNext)) t = (t + 1) % count;
        ui.consumeNavigation(true, false);
        if (t != cpTab_) cpTab_ = t, tip_ = charts::Tip{};
    }
    // 2.106: each section's best time when its tab was last seen (a gain since: a green badge until it is seen).
    std::vector<int64_t>& seen = sectionSeen_[TasPair{row.local.levelId, row.local.category}.key()];
    if (seen.size() < rt.best.size()) seen.resize(rt.best.size(), 0);
    for (size_t k = 0; k < rt.best.size(); ++k)
        if (seen[k] <= 0) seen[k] = rt.best[k];  // (known from now on: no badge for what was there before)
    float x = r.x;
    for (size_t i = 0; i < ts.size(); ++i) {
        const Rect tr{x, r.y, w[i], r.h};
        x += w[i] + gap;
        const bool on = static_cast<int>(i) == cpTab_;
        if (on && tabs[i].kind == TabKind::Section && static_cast<size_t>(tabs[i].section) < rt.best.size())
            seen[static_cast<size_t>(tabs[i].section)] = rt.best[static_cast<size_t>(tabs[i].section)];
        const bool hover = ui.acceptsInput() && ui.usingPointer() && tr.contains(input.mousePos()) && !capturesKeys();
        if (hover && input.mousePressed(SDL_BUTTON_LEFT)) cpTab_ = static_cast<int>(i), tip_ = charts::Tip{};
        R.fillRoundedRect(tr, ui.s(7), on ? Color{28, 44, 84, 245} : hover ? Color{22, 36, 64, 235} : Color{16, 22, 44, 225});
        R.drawRoundedRect(tr, ui.s(7), on ? Color{58, 74, 133, 255} : kCardLine, 1.0f);
        if (on) R.fillRect({tr.x + ui.s(6), tr.y + ui.s(1), std::max(0.0f, tr.w - ui.s(12)), ui.s(2.5f)}, kCyan);
        if (on && tp.keys) R.drawRoundedRect(tr.expanded(ui.s(2)), ui.s(8), th.text.withAlpha(200), std::max(1.0f, ui.s(1.5f)));
        Rect inner{tr.x + ui.s(5), tr.y + ui.s(3), std::max(0.0f, tr.w - ui.s(10)), tr.h - ui.s(6)};
        // 2.106: a section's badges — the essayeurs trying there now (a count, pulsing), at the top right (the title
        // kept off it, centred in what is left); a gain not seen yet (green, « −0,12 s »), on the line under it.
        int trying = 0;
        std::string gainLabel;
        if (tabs[i].kind == TabKind::Section) {
            const size_t k = static_cast<size_t>(tabs[i].section);
            if (p) trying = essayeursIn(*p, tabs[i].section);
            if (k < rt.best.size() && k < seen.size() && seen[k] > 0 && rt.best[k] > 0 && rt.best[k] < seen[k]) gainLabel = shortDelta(rt.best[k] - seen[k]);
        }
        const float h1 = inner.h * 0.54f;
        if (trying > 0) {
            const std::string c = std::to_string(trying);
            const float d = std::max(ui.s(15), ui.text().measure(c, FontFace::Bold, ui.s(10.5f)).x + ui.s(8));
            if (inner.w > d * 2.0f + ui.s(30)) {
                const float pulse = 0.5f + 0.5f * std::sin(pulse_ * 5.0f);
                const Rect br{tr.right() - ui.s(3) - d, tr.y + ui.s(3), d, ui.s(15)};
                R.fillRoundedRect(br.expanded(ui.s(1.5f) * pulse), ui.s(8), kCyan.withAlpha(static_cast<uint8_t>(60 + 80 * pulse)));
                R.fillRoundedRect(br, ui.s(7.5f), kCyan);
                text(c, br, 10.5f, Color{8, 14, 30, 255}, FontFace::Bold, Align::Center);
                inner.x += d + ui.s(2), inner.w -= 2.0f * (d + ui.s(2));  // (both sides: the title stays centred)
                ++layout_.tabBadges;
            }
        }
        if (ts[i].sub.empty()) {
            text(ts[i].title, inner, fT, on ? th.text : th.textDim, FontFace::Bold, Align::Center);
        } else {
            text(ts[i].title, {inner.x, inner.y, inner.w, h1}, fT, on ? th.text : th.textDim, FontFace::Bold, Align::Center);
            Rect subR{tr.x + ui.s(5), inner.y + h1, std::max(0.0f, tr.w - ui.s(10)), inner.h - h1};
            if (!gainLabel.empty()) {
                const float gw = ui.text().measure(gainLabel, FontFace::Bold, ui.s(10)).x + ui.s(10);
                if (gw <= subR.w) {
                    const float subW = ui.text().measure(ts[i].sub, FontFace::Body, ui.s(fS)).x + ui.s(4);
                    // The time and the badge side by side when both fit, else the badge alone.
                    const bool both = subW + ui.s(4) + gw <= subR.w;
                    const float total = both ? subW + ui.s(4) + gw : gw;
                    const float x0 = subR.center().x - total * 0.5f;
                    const Rect gr{x0 + (both ? subW + ui.s(4) : 0.0f), subR.center().y - ui.s(7), gw, ui.s(14)};
                    R.fillRoundedRect(gr, ui.s(7), th.success.withAlpha(45));
                    R.drawRoundedRect(gr, ui.s(7), th.success, 1.0f);
                    text(gainLabel, gr, 10, th.success, FontFace::Bold, Align::Center);
                    ++layout_.gainBadges;
                    if (both) text(ts[i].sub, {x0, subR.y, subW, subR.h}, fS, ts[i].subColor, FontFace::Body, Align::Center);
                    subR.w = 0.0f;
                }
            }
            if (subR.w > 0.0f) text(ts[i].sub, subR, fS, ts[i].subColor, FontFace::Body, Align::Center);
        }
        // 2.111: under a section's name, a thin bar (its theoretical time on its time now, violet on gold) and its
        // diagnostic's color at the bar's left end — on the tab's bottom edge, below its words.
        if (tabs[i].kind == TabKind::Section && p && static_cast<size_t>(tabs[i].section) < p->sectionTheory.size()) {
            const size_t k = static_cast<size_t>(tabs[i].section);
            const TasSectionTheory& sec = p->sectionTheory[k];
            const int64_t now = k < rt.best.size() ? rt.best[k] : 0;
            const Rect bar{tr.x + ui.s(10), tr.bottom() - ui.s(4), std::max(0.0f, tr.w - ui.s(20)), ui.s(2)};
            if (bar.w > ui.s(12) && now > 0 && sec.theoreticalMs > 0) {
                R.fillRect(bar, kGold.withAlpha(120));
                R.fillRect({bar.x, bar.y, bar.w * std::clamp(static_cast<float>(sec.theoreticalMs) / static_cast<float>(now), 0.0f, 1.0f), bar.h}, kViolet);
            }
            if (!sec.diag.kind.empty() && bar.w > ui.s(12)) {
                const Color cc = sec.diag.kind == kTasDiagOptimal    ? th.success
                                 : sec.diag.kind == kTasDiagDeviated ? th.danger
                                 : sec.diag.kind == kTasDiagAbsorbed ? Color{232, 160, 64, 255}
                                 : sec.diag.kind == kTasDiagExploring ? kCyan
                                                                      : th.textDim;
                R.fillRect({bar.x, bar.y - ui.s(1), ui.s(10), bar.h + ui.s(2)}, cc);
            }
        }
        layout_.tabs.push_back(tr);
        if (tabs[i].kind == TabKind::Map) layout_.mapTab = static_cast<int>(i);
        if (tabs[i].kind == TabKind::Section) {
            if (layout_.firstSectionTab < 0) layout_.firstSectionTab = static_cast<int>(i);
            ++layout_.sectionTabs;
        }
        if (tabs[i].kind == TabKind::Mind) layout_.mindTab = static_cast<int>(i);
        if (tabs[i].kind == TabKind::Best) layout_.bestTab = static_cast<int>(i);
    }
    return r.h;
}

// ------------------------------------------------------------------ the level drawn small

bool AdminTas::levelReady(const std::string& levelId) const { return levelView_ && levelView_->levelId == levelId && levelView_->state == 2; }

Rect AdminTas::levelBox(const std::string& levelId) const {
    if (levelReady(levelId)) return levelView_->level.bounds;
    return {0, 0, 3200, 1200};
}

AdminTas::LevelView* AdminTas::levelFor(const std::string& levelId) {
    if (levelId.empty()) return nullptr;
    // The level of the map first, then the others drawn lately (2.106: the configurations of other levels), a few.
    std::shared_ptr<LevelView> found;
    if (levelView_ && levelView_->levelId == levelId) found = levelView_;
    for (auto it = levelCache_.begin(); !found && it != levelCache_.end(); ++it)
        if ((*it)->levelId == levelId) {
            found = *it;
            levelCache_.erase(it);
            levelCache_.insert(levelCache_.begin(), found);  // (the most recent first)
            break;
        }
    if (!found) {
        // One level read at a time (the others wait their turn): its file read and parsed on a thread (« Chargement
        // de la carte… » meanwhile), its world made here once it is (its textures are the renderer's), its terrain
        // baked over the next frames.
        for (const auto& c : levelCache_)
            if (c->state == 1) return nullptr;
        found = std::make_shared<LevelView>();
        found->levelId = levelId;
        found->state = 1;
        const ContentDatabase* content = &g_.content;
        found->reading = COSMIC_ASYNC([content, levelId] { return content->loadLevel(levelId); });
        levelCache_.insert(levelCache_.begin(), found);
        while (levelCache_.size() > 4) levelCache_.pop_back();
    }
    LevelView& L = *found;
    if (L.state == 1 && L.reading.valid() && L.reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return nullptr;
    if (L.state == 1) {
        L.state = 3;
        if (auto lvl = task::take(L.reading, "Lecture d'un niveau pour la carte du TAS").value_or(std::nullopt)) {
            ResourceManager& res = g_.app.resources();
            if (const LevelEntry* e = g_.content.level(levelId)) L.mount = Paths::toUtf8(e->assetRoot);
            if (!L.mount.empty()) res.pushMount(Paths::fromUtf8(L.mount));
            L.level = *lvl;
            WorldServices ws{res, g_.app.audio(), g_.content, nullptr, 0.0f, 1.0f};
            L.world = std::make_unique<GameWorld>(ws, WorldMode::Editor);
            L.world->load(L.level);
            L.world->player().setHidden(true);
            L.renderer.buildProgressive(res, *L.world);  // its terrain baked over the next frames
            if (!L.mount.empty()) res.popMount();
            L.state = 2;
        } else {
            Log::warn("TAS : carte de {} indisponible (niveau illisible)", levelId);
        }
    }
    return L.state == 2 && L.world ? &L : nullptr;
}

bool AdminTas::drawLevel(const std::string& levelId, const Rect& dst, const MapView& v) {
    UIContext& ui = g_.ui;
    Renderer& R = ui.r();
    R.fillRect(dst, kMapBg);
    if (!levelView_ || levelView_->levelId != levelId) {
        // The level of the map changes: the one before kept among the others (drawn again without a new load).
        if (levelView_) {
            bool kept = false;
            for (const auto& c : levelCache_) kept = kept || c == levelView_;
            if (!kept) levelCache_.insert(levelCache_.begin(), levelView_);
            while (levelCache_.size() > 4) levelCache_.pop_back();
        }
        levelView_.reset();
        for (const auto& c : levelCache_)
            if (c->levelId == levelId) levelView_ = c;
        if (!levelView_) {
            levelFor(levelId);  // (its reading started)
            for (const auto& c : levelCache_)
                if (c->levelId == levelId) levelView_ = c;
        }
        if (!levelView_) return false;
    }
    LevelView* L = levelFor(levelId);
    if (!L) return false;
    return drawLevelView(*L, dst, v);
}

bool AdminTas::drawLevelView(LevelView& L, const Rect& dst, const MapView& v) {
    UIContext& ui = g_.ui;
    Renderer& R = ui.r();
    if (L.state != 2 || !L.world) return false;
    const Rect win = visibleWorld(v, dst);
    ResourceManager& res = g_.app.resources();
    if (!L.mount.empty()) res.pushMount(Paths::fromUtf8(L.mount));
    if (L.terrainLeft > 0 && L.bakedAt != ui.time()) {
        // A few ms a frame, the part shown first (once a frame: the configurations draw the same level several times).
        L.bakedAt = ui.time();
        L.terrainLeft = L.renderer.bakeTerrain(R, 6.0, &win);
    }
    L.lastWindow = win;
    WorldView wv;
    wv.scale = v.scale;
    wv.screenW = static_cast<int>(dst.w);
    wv.screenH = static_cast<int>(dst.h);
    wv.topLeft = {win.x - dst.x / v.scale, win.y - dst.y / v.scale};
    wv.origin = dst.pos();
    RenderOptions opt;
    opt.lighting = false;
    opt.mapView = true;
    R.pushClip(dst);
    L.renderer.render(R, res, *L.world, wv, 1.0f, opt);
    R.setView(WorldView{});
    R.popClip();
    if (!L.mount.empty()) res.popMount();
    return true;
}

bool AdminTas::drawConfigMap(const TasMemoryRecord& e, const Rect& r, MapView* view, const std::string& id) {
    // 2.106 (docs/TAS.md « Configurations mémorisées »): the configuration on the real level — the game's own
    // drawing, as the map's — around its place, the way its maneuver goes (recorded by the tool) on it.
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    Renderer& R = ui.r();
    InputManager& in = ui.input();
    if (!e.placed || e.level.empty() || r.w < ui.s(24) || r.h < ui.s(16)) return false;
    R.fillRect(r, kMapBg);
    // The box to show: the way (and the place), with a margin.
    Rect box{e.x - 120.0f, e.y - 110.0f, 240.0f, 150.0f};
    for (const Vec2& q : e.path) {
        const float x0 = std::min(box.x, q.x - 60.0f), y0 = std::min(box.y, q.y - 70.0f);
        const float x1 = std::max(box.right(), q.x + 60.0f), y1 = std::max(box.bottom(), q.y + 40.0f);
        box = {x0, y0, x1 - x0, y1 - y0};
    }
    LevelView* L = levelFor(e.level);
    MapView v;
    if (view) {
        if (!view->set) fitView(*view, box, r);
        // Zoom (the wheel, + / −, the triggers), move (a drag, the arrows, the left stick), as the map's.
        const charts::Pointing pp = charts::pointing(ui, id, r);
        ui.claimWheel(r);
        auto zoomAt = [&](Vec2 screen, float k) {
            const Vec2 w0 = toWorld(*view, r, screen);
            view->scale = std::clamp(view->scale * k, 0.08f, 4.0f);
            const Vec2 w1 = toWorld(*view, r, screen);
            view->cx += w0.x - w1.x, view->cy += w0.y - w1.y;
        };
        if (pp.mouse) {
            if (in.wheel() != 0.0f) zoomAt(in.mousePos(), std::pow(1.18f, in.wheel()));
            if (in.mousePressed(SDL_BUTTON_LEFT)) memDrag_ = true, memDragFrom_ = in.mousePos(), memDragView_ = *view;
        }
        if (memDrag_) {
            if (in.mouseDown(SDL_BUTTON_LEFT)) {
                view->cx = memDragView_.cx - (in.mousePos().x - memDragFrom_.x) / view->scale;
                view->cy = memDragView_.cy - (in.mousePos().y - memDragFrom_.y) / view->scale;
            } else {
                memDrag_ = false;
            }
        }
        if (pp.keys) {
            const Rect vis = visibleWorld(*view, r);
            const float dt = std::clamp(ui.dt(), 0.0f, 0.1f);
            if (in.menuPressed(Action::MenuLeft)) view->cx -= vis.w / 8.0f;
            if (in.menuPressed(Action::MenuRight)) view->cx += vis.w / 8.0f;
            ui.consumeNavigation(true, false);
            const Vec2 ls = in.leftStick();
            if (std::abs(ls.x) > 0.2f || std::abs(ls.y) > 0.2f) {
                view->cx += ls.x * vis.w * 0.6f * dt, view->cy += ls.y * vis.h * 0.6f * dt;
                ui.consumeNavigation(true, true);
            }
            const float lt = in.leftTrigger() > 0.08f ? in.leftTrigger() : 0.0f, rt = in.rightTrigger() > 0.08f ? in.rightTrigger() : 0.0f;
            if (rt - lt != 0.0f) zoomAt(r.center(), std::exp((rt - lt) * 1.6f * dt));
        }
        if (pp.any() && !ui.editingText()) {
            if (in.commandPressed(Action::ViewZoomIn)) zoomAt(r.center(), 1.25f);
            if (in.commandPressed(Action::ViewZoomOut)) zoomAt(r.center(), 0.8f);
        }
        if (L) {
            const Rect lb = L->level.bounds;
            view->cx = std::clamp(view->cx, lb.x, lb.right());
            view->cy = std::clamp(view->cy, lb.y, lb.bottom());
        }
        v = *view;
    } else {
        fitView(v, box, r);
        v.scale = std::clamp(v.scale, 0.12f, 1.6f);
    }
    if (!L) {
        if (r.h >= ui.s(30)) text("Chargement de la carte…", {r.x + ui.s(6), r.center().y - ui.s(9), r.w - ui.s(12), ui.s(18)}, 12, th.textDim, FontFace::Body, Align::Center);
        return true;
    }
    drawLevelView(*L, r, v);
    R.pushClip(r);
    // The way of the maneuver (Nova's feet every 4 frames, as the tool played it), its start and its end.
    const float lt = std::max(1.5f, ui.s(view ? 2.5f : 2.0f));
    for (size_t i = 1; i < e.path.size(); ++i)
        R.drawLine(toScreen(v, r, e.path[i - 1].x, e.path[i - 1].y), toScreen(v, r, e.path[i].x, e.path[i].y), kViolet, lt);
    const Vec2 spot = toScreen(v, r, e.x, e.y);
    R.drawRing(spot, ui.s(view ? 7.0f : 4.5f), std::max(1.5f, ui.s(2.0f)), kGreen);
    if (!e.path.empty()) {
        const Vec2 end = toScreen(v, r, e.path.back().x, e.path.back().y);
        R.fillRoundedRect({end.x - ui.s(3), end.y - ui.s(3), ui.s(6), ui.s(6)}, ui.s(3), kViolet);
    }
    R.popClip();
    ++layout_.configMaps;
    if (view) layout_.configMapShown = true;
    return true;
}

Rect AdminTas::sectionBox(const Row& row, int k) const {
    const TasRuns* runs = mapRuns(row);
    if (runs && !runs->best.empty()) {
        const TasRunPath& b = runs->best;
        const int f0 = k <= 0 ? 0 : static_cast<size_t>(k - 1) < b.ends.size() ? b.ends[static_cast<size_t>(k - 1)] : 0;
        const int f1 = static_cast<size_t>(k) < b.ends.size() ? b.ends[static_cast<size_t>(k)] : b.frames;
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
        for (int f = f0; f <= f1; f += std::max(1, b.step)) {
            const TasRunPath::Pt q = b.at(f);
            x0 = std::min(x0, q.x), x1 = std::max(x1, q.x), y0 = std::min(y0, q.y), y1 = std::max(y1, q.y);
        }
        if (x1 > x0) return {x0 - 120.0f, y0 - 180.0f, x1 - x0 + 240.0f, y1 - y0 + 280.0f};
    }
    // No path: between the checkpoints of the level (their objects).
    const TasProgress* p = mapProgress(row);
    const Rect lb = levelBox(row.local.levelId);
    if (levelView_ && levelView_->levelId == row.local.levelId && levelView_->state == 2 && p) {
        auto cpX = [&](int c) -> float {
            if (c <= 0) return lb.x;
            if (static_cast<size_t>(c - 1) >= p->checkpoints.size()) return lb.right();
            for (const LevelObject& o : levelView_->level.objects)
                if (o.id == p->checkpoints[static_cast<size_t>(c - 1)].id) return o.rect.center().x;
            return lb.x;
        };
        const float a = cpX(k), b = cpX(k + 1);
        if (b > a) return {a - 120.0f, lb.y, b - a + 240.0f, lb.h};
    }
    return lb;
}

// ------------------------------------------------------------------ zoom, pan, framing

void AdminTas::mapInput(const std::string& id, const Rect& dst, MapView& v, const Rect& world, bool sectionMap) {
    UIContext& ui = g_.ui;
    InputManager& in = ui.input();
    const Rect level = levelBox(selLevel_);
    if (!v.set || v.scale <= 0.0f) fitView(v, world, dst);
    const float minScale = std::min(dst.w / std::max(1.0f, level.w), dst.h / std::max(1.0f, level.h)) * 0.8f, maxScale = 4.0f;
    auto clampView = [&] {
        v.scale = std::clamp(v.scale, minScale, maxScale);
        v.cx = std::clamp(v.cx, level.x, level.right());
        v.cy = std::clamp(v.cy, level.y, level.bottom());
    };
    auto zoomAt = [&](Vec2 screen, float k) {
        const Vec2 w0 = toWorld(v, dst, screen);
        v.scale = std::clamp(v.scale * k, minScale, maxScale);
        const Vec2 w1 = toWorld(v, dst, screen);
        v.cx += w0.x - w1.x;
        v.cy += w0.y - w1.y;
        clampView();
    };
    if (advice_.open) return;  // (the popover has the keys and the clicks)
    const charts::Pointing pp = charts::pointing(ui, id, dst);
    ui.claimWheel(dst);
    const bool mine = framingSection_ == sectionMap;
    const float dt = std::clamp(ui.dt(), 0.0f, 0.1f);
    // E (X on the gamepad): a frame for an advice — drawn with the mouse, or a rectangle moved with
    // the arrows / the stick and confirmed with Entrée / A.
    if (ui.acceptsInput() && !ui.editingText() && (in.keyPressed(SDL_SCANCODE_E) || in.padPressed(Action::ViewPartPrev))) {
        if (framing_ == Framing::None) {
            framing_ = Framing::Armed;
            framingSection_ = sectionMap;
            const Rect vis = visibleWorld(v, dst);
            frameWorld_ = {v.cx - vis.w * 0.15f, v.cy - vis.h * 0.2f, vis.w * 0.3f, vis.h * 0.4f};
        } else {
            framing_ = Framing::None;
        }
    }
    if (pp.mouse) {
        const Vec2 m = in.mousePos();
        if (in.wheel() != 0.0f) zoomAt(m, std::pow(1.18f, in.wheel()));
        if (in.mousePressed(SDL_BUTTON_LEFT)) {
            if (framing_ == Framing::Armed && mine) {
                framing_ = Framing::Drawing;
                frameFrom_ = toWorld(v, dst, m);
                frameWorld_ = {frameFrom_.x, frameFrom_.y, 0.0f, 0.0f};
            } else if (framing_ == Framing::None) {
                mapDrag_ = MapDrag::Pan;
                mapDragFrom_ = m;
                mapDragView_ = v;
                mapDragSection_ = sectionMap;
            }
        }
    }
    if (mapDrag_ == MapDrag::Pan && mapDragSection_ == sectionMap) {
        if (in.mouseDown(SDL_BUTTON_LEFT)) {
            const Vec2 m = in.mousePos();
            v.cx = mapDragView_.cx - (m.x - mapDragFrom_.x) / v.scale;
            v.cy = mapDragView_.cy - (m.y - mapDragFrom_.y) / v.scale;
            clampView();
        } else {
            mapDrag_ = MapDrag::None;
        }
    }
    if (framing_ == Framing::Drawing && mine) {
        const Vec2 w = toWorld(v, dst, {std::clamp(in.mousePos().x, dst.x, dst.right()), std::clamp(in.mousePos().y, dst.y, dst.bottom())});
        frameWorld_ = {std::min(w.x, frameFrom_.x), std::min(w.y, frameFrom_.y), std::abs(w.x - frameFrom_.x), std::abs(w.y - frameFrom_.y)};
        if (!in.mouseDown(SDL_BUTTON_LEFT)) {
            if (frameWorld_.w * v.scale >= ui.s(10) && frameWorld_.h * v.scale >= ui.s(10)) {
                openAdvice(frameWorld_, std::string());
                advice_.section = sectionMap;
            } else if (const std::string hit = enemyAt(frameFrom_, ui.s(14) / std::max(1.0e-3f, v.scale)); !hit.empty()) {
                // 2.106: a click on an enemy: the advice is about it (its frame around it).
                Rect box{frameFrom_.x - 48.0f, frameFrom_.y - 48.0f, 96.0f, 96.0f};
                for (const LevelObject& o : levelView_->level.objects)
                    if (o.id == hit) box = o.rect.expanded(40.0f);
                openAdvice(box, std::string());
                advice_.section = sectionMap;
                advice_.clicked = hit;
            } else {
                framing_ = Framing::Armed;  // (a click: drawn again)
            }
        }
    }
    if (framing_ == Framing::Armed && mine && !pp.mouse) {
        // The rectangle moved with the arrows / the left stick, sized with Maj + arrows / the right
        // stick; Entrée / A gives it the popover.
        const Rect vis = visibleWorld(v, dst);
        const float step = vis.w / 30.0f;
        const bool shift = in.shift();
        auto grow = [&](float dx, float dy) {
            frameWorld_.w = std::max(vis.w * 0.02f, frameWorld_.w + dx);
            frameWorld_.h = std::max(vis.h * 0.02f, frameWorld_.h + dy);
        };
        if (in.menuPressed(Action::MenuLeft)) shift ? grow(-step, 0) : void(frameWorld_.x -= step);
        if (in.menuPressed(Action::MenuRight)) shift ? grow(step, 0) : void(frameWorld_.x += step);
        if (in.menuPressed(Action::MenuUp)) shift ? grow(0, -step) : void(frameWorld_.y -= step);
        if (in.menuPressed(Action::MenuDown)) shift ? grow(0, step) : void(frameWorld_.y += step);
        const Vec2 ls = in.leftStick(), rs = in.rightStick();
        if (std::abs(ls.x) > 0.2f || std::abs(ls.y) > 0.2f) frameWorld_.x += ls.x * vis.w * 0.5f * dt, frameWorld_.y += ls.y * vis.h * 0.5f * dt;
        if (std::abs(rs.x) > 0.2f || std::abs(rs.y) > 0.2f) grow(rs.x * vis.w * 0.4f * dt, rs.y * vis.h * 0.4f * dt);
        ui.consumeNavigation(true, true);
        if (in.menuPressed(Action::MenuConfirm)) {
            openAdvice(frameWorld_, std::string());
            advice_.section = sectionMap;
        }
        return;
    }
    if (pp.keys) {
        // Focused: the arrows (the cross, the left stick) move the view — up to the level's edge, then
        // the focus goes on —, + / − (the triggers, the right stick) zoom, 0 / Origine (Y) shows it all.
        const Rect vis = visibleWorld(v, dst);
        const float step = vis.w / 8.0f;
        auto pan = [&](float dx, float dy) {
            const float ox = v.cx, oy = v.cy;
            v.cx += dx, v.cy += dy;
            clampView();
            return std::abs(v.cx - ox) > 0.01f || std::abs(v.cy - oy) > 0.01f;
        };
        if (in.menuPressed(Action::MenuLeft)) pan(-step, 0.0f);
        if (in.menuPressed(Action::MenuRight)) pan(step, 0.0f);
        ui.consumeNavigation(true, false);
        if (in.menuPressed(Action::MenuUp) && pan(0.0f, -step)) ui.consumeNavigation(false, true);
        if (in.menuPressed(Action::MenuDown) && pan(0.0f, step)) ui.consumeNavigation(false, true);
        const Vec2 ls = in.leftStick();
        if (std::abs(ls.x) > 0.2f || std::abs(ls.y) > 0.2f) {
            pan(ls.x * vis.w * 0.6f * dt, ls.y * vis.h * 0.6f * dt);
            ui.consumeNavigation(true, true);
        }
        const float lt = in.leftTrigger() > 0.08f ? in.leftTrigger() : 0.0f, rt = in.rightTrigger() > 0.08f ? in.rightTrigger() : 0.0f;
        const float ry = std::abs(in.rightStick().y) > 0.2f ? in.rightStick().y : 0.0f;
        const float rate = (rt - lt) * 1.6f - ry * 2.0f;
        if (rate != 0.0f) zoomAt(dst.center(), std::exp(rate * dt));
        if (in.keyPressed(SDL_SCANCODE_0) || in.keyPressed(SDL_SCANCODE_KP_0) || in.keyPressed(SDL_SCANCODE_HOME) || in.padPressed(Action::ViewPartNext)) fitView(v, world, dst);
    }
    if ((pp.any() || framing_ == Framing::None) && !ui.editingText()) {
        if (in.commandPressed(Action::ViewZoomIn) && (pp.any() || ui.usingPointer())) zoomAt(dst.center(), 1.25f);
        if (in.commandPressed(Action::ViewZoomOut) && (pp.any() || ui.usingPointer())) zoomAt(dst.center(), 0.8f);
    }
    clampView();
}

void AdminTas::openAdvice(const Rect& world, const std::string& t) {
    framing_ = Framing::None;
    advice_ = AdviceDraft{};
    advice_.open = true;
    advice_.world = world;
    advice_.text = t;
    advice_.parsedFor = "\x01";  // (parsed at its first frame)
    advice_.focusText = true;
}

// ------------------------------------------------------------------ the map's overlays

void AdminTas::drawOverlays(const Row& row, const Rect& dst, const MapView& v, int section) {
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    Renderer& R = ui.r();
    InputManager& in = ui.input();
    const TasProgress* p = mapProgress(row);
    const TasRuns* runs = mapRuns(row);
    const bool map = section < 0;
    const bool showBest = map ? layers_[0] : secLayers_[0], showStart = map ? layers_[1] : secLayers_[1];
    const bool showAnchors = map ? layers_[2] : secLayers_[2], showLive = map ? layers_[3] : secLayers_[3];
    const bool showMemory = map && layers_[4], showAdvice = !map || layers_[5];
    const float lw = std::max(1.5f, ui.s(2.0f));
    std::vector<Rect> placed;  // the labels of the map (never one over another, nor under the popover)
    if (!popRect_.empty()) placed.push_back(popRect_);
    const float fs = 12.0f;
    auto label = [&](const std::string& t, Vec2 at, Color c) {
        const float w = ui.text().measure(t, FontFace::Bold, ui.s(fs)).x + ui.s(12), h = ui.s(fs) + ui.s(8);
        Rect r{std::clamp(at.x, dst.x + ui.s(4), dst.right() - w - ui.s(4)), at.y - h * 0.5f, w, h};
        for (int k = 0; k < 8; ++k) {
            bool hit = false;
            for (const Rect& o : placed) hit = hit || o.intersects(r);
            if (!hit) break;
            r.y += h + ui.s(2);
        }
        if (r.y < dst.y + ui.s(2) || r.bottom() > dst.bottom() - ui.s(2) || r.w > dst.w - ui.s(8)) return;
        for (const Rect& o : placed)
            if (o.intersects(r)) return;
        placed.push_back(r);
        R.fillRoundedRect(r, ui.s(6), kInk);
        text(t, {r.x + ui.s(6), r.y, r.w - ui.s(12), r.h}, fs, c, FontFace::Bold);
        ++layout_.mapLabels;
    };
    R.pushClip(dst);
    // The run the training started from (dashed), then the ways tried, the best run over them.
    if (showStart && runs && !runs->start.empty()) polyline(R, v, dst, runs->start.pts, kStartRun.withAlpha(200), lw, ui.s(7));
    std::vector<const TasAnchor*> anchors;
    if (p)
        for (const TasAnchor& a : p->anchors) {
            if (!map && (!a.current || a.section != section)) continue;
            if (map && usefulOnly_ && (!a.current || a.lead <= 0)) continue;  // useful: it re-joins the best run earlier
            anchors.push_back(&a);
        }
    if (showAnchors)
        for (const TasAnchor* a : anchors) {
            const bool big = a->gainMs > 0 || a->lead >= 36;
            polyline(R, v, dst, a->path, big ? kGreen.withAlpha(210) : a->lead > 0 ? kGreen.withAlpha(110) : kGrey.withAlpha(90), big ? lw * 1.2f : lw * 0.7f,
                     a->lead > 0 ? 0.0f : ui.s(4));
        }
    if (showBest && runs && !runs->best.empty()) polyline(R, v, dst, runs->best.pts, kGold, lw * 1.4f);
    // The places of the section not searched yet on this run (hollow), the anchor points (filled, by result).
    if (showAnchors && !map && p)
        for (const TasSpot& s : p->spots) {
            if (s.section != section || s.searched) continue;
            const Vec2 c = toScreen(v, dst, static_cast<float>(s.x), static_cast<float>(s.y));
            if (!dst.contains(c)) continue;
            R.drawRing(c, ui.s(4.5f), std::max(1.0f, ui.s(1.4f)), th.text.withAlpha(160));
            ++layout_.spotsDrawn;
        }
    const TasAnchor* hovered = nullptr;
    float hoverD = ui.s(10);
    if (showAnchors)
        for (const TasAnchor* a : anchors) {
            const Vec2 c = toScreen(v, dst, static_cast<float>(a->x), static_cast<float>(a->y));
            if (!dst.expanded(ui.s(6)).contains(c)) continue;
            const float r = a->lead >= 36 || a->gainMs > 0 ? ui.s(6.0f) : ui.s(4.2f);
            R.fillCircle(c, r + ui.s(1.5f), kInk);
            R.fillCircle(c, r, anchorColor(*a));
            ++layout_.anchorsDrawn;
            if (ui.usingPointer() && ui.acceptsInput() && !advice_.open) {
                const Vec2 m = in.mousePos();
                const float d = std::hypot(m.x - c.x, m.y - c.y);
                if (d < hoverD && dst.contains(m)) hoverD = d, hovered = a;
            }
        }
    // The essayeurs live: the way of what each one plays now (dashed, its colour), a dot along it.
    std::vector<std::pair<Vec2, size_t>> liveStarts;
    if (showLive && p)
        for (size_t i = 0; i < p->workers.size(); ++i) {
            const TasWorker& w = p->workers[i];
            if (!w.live || w.path.size() < 4) continue;
            if (!map) {
                const int last = w.last < 0 ? 1000 : w.last;
                if (section < w.first || section > last) {
                    const Rect box = sectionBox(row, section);
                    if (!box.contains({static_cast<float>(w.x), static_cast<float>(w.y)})) continue;
                }
            }
            const Color c = workerColor(i);
            polyline(R, v, dst, w.path, c.withAlpha(220), lw, ui.s(6));
            const size_t n = w.path.size() / 2;
            const size_t k = static_cast<size_t>(pulse_ * 12.0f + static_cast<float>(i) * 5.0f) % n;
            const Vec2 dot = toScreen(v, dst, static_cast<float>(w.path[k * 2]), static_cast<float>(w.path[k * 2 + 1]));
            R.fillCircle(dot, ui.s(5), c);
            liveStarts.push_back({toScreen(v, dst, static_cast<float>(w.path[0]), static_cast<float>(w.path[1])), i});
            ++layout_.livePaths;
        }
    // What the memory learned here (a ring where, its label).
    std::vector<std::pair<Vec2, const TasMemoryEntry*>> memoryAt;
    if (showMemory && p)
        for (const TasMemoryEntry& e : p->memoryHere) {
            if (!e.placed || e.level != row.local.levelId) continue;
            const Vec2 c = toScreen(v, dst, static_cast<float>(e.x), static_cast<float>(e.y));
            if (!dst.contains(c)) continue;
            R.drawRing(c, ui.s(10), std::max(1.5f, ui.s(2.0f)), kViolet);
            memoryAt.push_back({c, &e});
            ++layout_.memoryMarks;
        }
    // The advice sent (its frame, where it stands), the frame being drawn.
    std::vector<std::pair<Rect, std::string>> adviceLabels;
    if (showAdvice) {
        const std::vector<TasAdvice> sent = adviceSent(row);
        for (const TasAdvice& a : sent) {
            if (a.kind == TasAdvice::Kind::Forget || (a.x0 == a.x1 && a.y0 == a.y1)) continue;
            const Vec2 a0 = toScreen(v, dst, a.x0, a.y0), a1 = toScreen(v, dst, a.x1, a.y1);
            const Rect fr{a0.x, a0.y, a1.x - a0.x, a1.y - a0.y};
            if (!fr.intersects(dst)) continue;
            R.fillRect(fr, kCyan.withAlpha(20));
            dashedRect(R, fr, kCyan, std::max(1.5f, ui.s(2.0f)), ui.s(6));
            const TasAdviceState* st = nullptr;
            if (p)
                for (const TasAdviceState& s : p->advice)
                    if (s.id == a.id) st = &s;
            char b[96];
            std::snprintf(b, sizeof b, "Conseil %d · %s", a.id, adviceShort(a, st, adviceUnread(row, a.id, st), nullptr).c_str());
            adviceLabels.push_back({fr, b});
            ++layout_.adviceStatus;
            ++layout_.adviceDrawn;
        }
        if ((framing_ == Framing::Armed || framing_ == Framing::Drawing) && framingSection_ == !map) {
            const Vec2 a0 = toScreen(v, dst, frameWorld_.x, frameWorld_.y), a1 = toScreen(v, dst, frameWorld_.right(), frameWorld_.bottom());
            const Rect fr{a0.x, a0.y, a1.x - a0.x, a1.y - a0.y};
            if (framing_ == Framing::Drawing || !ui.usingPointer()) {
                R.fillRect(fr, kCyan.withAlpha(24));
                dashedRect(R, fr, kCyan, std::max(1.5f, ui.s(2.0f)), ui.s(6));
            }
        }
        if (advice_.open && advice_.section == !map) {
            const Vec2 a0 = toScreen(v, dst, advice_.world.x, advice_.world.y), a1 = toScreen(v, dst, advice_.world.right(), advice_.world.bottom());
            const Rect fr{a0.x, a0.y, a1.x - a0.x, a1.y - a0.y};
            R.fillRect(fr, kCyan.withAlpha(24));
            dashedRect(R, fr, kCyan, std::max(1.5f, ui.s(2.0f)), ui.s(6));
        }
    }
    // The sections' borders (the best run's feet at each checkpoint), their names.
    std::vector<std::pair<Vec2, std::string>> borders;
    if (runs && !runs->best.empty()) {
        const int n = static_cast<int>(runs->best.ends.size());
        for (int k = 0; k + 1 < n; ++k) {
            const TasRunPath::Pt q = runs->best.at(runs->best.ends[static_cast<size_t>(k)]);
            const Vec2 c = toScreen(v, dst, q.x, q.y);
            if (c.x < dst.x || c.x > dst.right()) continue;
            if (map) {
                R.drawLine({c.x, dst.y}, {c.x, dst.bottom()}, kCyan.withAlpha(60), 1.0f);
                borders.push_back({{c.x + ui.s(4), dst.y + ui.s(14)}, "CP" + std::to_string(k + 1)});
            } else if (k + 1 == section || k == section) {
                R.drawLine({c.x, c.y - ui.s(26)}, {c.x, c.y}, kCyan, std::max(1.5f, ui.s(2.0f)));
                R.fillTriangle({c.x, c.y - ui.s(26)}, {c.x + ui.s(10), c.y - ui.s(22)}, {c.x, c.y - ui.s(18)}, kCyan);
                borders.push_back({{c.x - ui.s(14), c.y - ui.s(38)}, "CP" + std::to_string(k + 1)});
            }
            ++layout_.sectionBorders;
        }
    }
    R.popClip();
    // The labels, the most telling first.
    for (const auto& [at, t] : borders) label(t, at, kCyan);
    for (const auto& [fr, t] : adviceLabels) label(t, {fr.x + ui.s(4), fr.y + ui.s(14)}, kCyan);
    if (showAnchors) {
        std::vector<const TasAnchor*> top;
        for (const TasAnchor* a : anchors)
            if (a->lead > 0 && a->current) top.push_back(a);
        std::stable_sort(top.begin(), top.end(), [](const TasAnchor* a, const TasAnchor* b) { return a->lead > b->lead; });
        const size_t shown = map ? 1 : 3;
        for (size_t i = 0; i < top.size() && i < shown; ++i) {
            const TasAnchor& a = *top[i];
            const size_t n = a.path.size() / 2;
            const Vec2 end = n > 0 ? toScreen(v, dst, static_cast<float>(a.path[(n - 1) * 2]), static_cast<float>(a.path[(n - 1) * 2 + 1]))
                                   : toScreen(v, dst, static_cast<float>(a.x), static_cast<float>(a.y));
            if (!dst.contains(end)) continue;
            const std::string lead = seconds(-static_cast<int64_t>(std::llround(a.lead * 1000.0 / 120.0)), false);
            label(map ? lead + " : rejoint la course plus tôt" : std::to_string(i + 1) + ". " + lead, {end.x + ui.s(8), end.y - ui.s(16)}, kGreen);
        }
    }
    for (const auto& [at, i] : liveStarts)
        if (dst.contains(at)) label("Essayeur " + std::to_string(i + 1), {at.x - ui.s(30), at.y + ui.s(22)}, workerColor(i));
    for (const auto& [at, e] : memoryAt) label("Mémoire · avance " + seconds(static_cast<int64_t>(e->leadFrames) * 1000 / 120, false), {at.x + ui.s(14), at.y - ui.s(14)}, kViolet);
    // The tooltip of the anchor point under the mouse (with the keys: the nearest to the view's centre).
    if (!hovered && !ui.usingPointer() && ui.focused(map ? "map" : "secmap"))
        for (const TasAnchor* a : anchors) {
            const Vec2 c = toScreen(v, dst, static_cast<float>(a->x), static_cast<float>(a->y));
            const float d = std::hypot(c.x - dst.center().x, c.y - dst.center().y);
            if (d < ui.s(60) && (!hovered || d < hoverD)) hovered = a, hoverD = d;
        }
    if (hovered && showAnchors) {
        const TasAnchor& a = *hovered;
        const Vec2 c = toScreen(v, dst, static_cast<float>(a.x), static_cast<float>(a.y));
        R.drawRing(c, ui.s(9), std::max(1.2f, ui.s(1.6f)), th.text);
        if (charts::showTip(ui, tip_, c, Rect::fromCenter(c, {ui.s(12), ui.s(12)}))) {
            tip_.bounds = layout_.detail;
            tip_.title = "Point d'accroche · " + seconds(a.clockMs, false);
            tip_.rows.push_back({charts::kNoSwatch, "Lieu", atX(a.x) + " · y " + countText(std::max(0, a.y))});
            tip_.rows.push_back({charts::kNoSwatch, "Variations essayées", countText(a.tried)});
            tip_.rows.push_back({charts::kNoSwatch, "Meilleure", tasManeuverText(a.best)});
            if (a.gainMs > 0) tip_.rows.push_back({kGreen, "Course plus rapide", seconds(-a.gainMs, false)});
            else if (a.lead > 0) tip_.rows.push_back({kGreen, "Rejoint la course", seconds(-static_cast<int64_t>(std::llround(a.lead * 1000.0 / 120.0)), false) + " plus tôt"});
            else tip_.rows.push_back({charts::kNoSwatch, "Résultat", "ne la rejoint pas plus tôt"});
            if (a.leadThrough > 0) tip_.rows.push_back({charts::kNoSwatch, "Avance gardée", "jusqu'au CP" + std::to_string(a.leadThrough)});
            if (a.advice > 0) tip_.rows.push_back({kCyan, "Trouvé pour", "le conseil " + std::to_string(a.advice)});
            if (!a.current) tip_.rows.push_back({charts::kNoSwatch, "Course", "une meilleure course plus ancienne"});
        }
    }
}

// ------------------------------------------------------------------ the overview of the whole level

void AdminTas::drawOverview(const Row& row, const Rect& r) {
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    Renderer& R = ui.r();
    InputManager& in = ui.input();
    layout_.overview = r;
    const TasProgress* p = mapProgress(row);
    const TasRuns* runs = mapRuns(row);
    const Rect lb = levelBox(row.local.levelId);
    // The whole width of the level; a band of its height around the best run.
    MapView ov;
    ov.scale = r.w / std::max(1.0f, lb.w);
    ov.cx = lb.center().x;
    float ymid = lb.center().y;
    if (runs && !runs->best.empty()) {
        double sy = 0.0;
        const size_t n = runs->best.pts.size() / 2;
        for (size_t i = 0; i < n; ++i) sy += runs->best.pts[i * 2 + 1];
        ymid = static_cast<float>(sy / static_cast<double>(std::max<size_t>(1, n)));
    }
    const float bandH = r.h / ov.scale;
    ov.cy = std::clamp(ymid, lb.y + std::min(lb.h, bandH) * 0.5f, lb.bottom() - std::min(lb.h, bandH) * 0.5f);
    ov.set = true;
    drawLevel(row.local.levelId, r, ov);
    R.fillRect(r, Color{6, 10, 24, 90});
    R.pushClip(r);
    if (runs && !runs->best.empty()) polyline(R, ov, r, runs->best.pts, kGold.withAlpha(220), std::max(1.0f, ui.s(1.4f)));
    // Activity: a tick per anchor point (green: it re-joined earlier), the essayeurs' dots.
    if (p) {
        for (const TasAnchor& a : p->anchors) {
            if (usefulOnly_ && (!a.current || a.lead <= 0)) continue;
            const float x = toScreen(ov, r, static_cast<float>(a.x), 0.0f).x;
            R.fillRect({x - 1.0f, r.y + ui.s(3), std::max(1.5f, ui.s(2.0f)), ui.s(9)}, a.lead > 0 ? kGreen : kGrey.withAlpha(160));
            ++layout_.overviewTicks;
        }
        for (size_t i = 0; i < p->workers.size(); ++i) {
            const TasWorker& w = p->workers[i];
            if (!w.live) continue;
            const float x = toScreen(ov, r, static_cast<float>(w.x), 0.0f).x;
            R.fillCircle({x, r.bottom() - ui.s(9)}, ui.s(4), workerColor(i));
        }
    }
    // The sections: their borders, their numbers.
    std::vector<float> xs = {r.x};
    if (runs && !runs->best.empty())
        for (size_t k = 0; k + 1 < runs->best.ends.size(); ++k) xs.push_back(toScreen(ov, r, runs->best.at(runs->best.ends[k]).x, 0.0f).x);
    xs.push_back(r.right());
    R.popClip();
    for (size_t k = 1; k + 1 < xs.size(); ++k) R.drawLine({xs[k], r.y}, {xs[k], r.bottom()}, kCyan.withAlpha(110), 1.0f);
    if (xs.size() > 2)
        for (size_t k = 0; k + 1 < xs.size(); ++k) {
            const std::string n = std::to_string(k + 1);
            const float w = ui.text().measure(n, FontFace::Bold, ui.s(11)).x + ui.s(4);
            if (xs[k + 1] - xs[k] < w + ui.s(4)) continue;
            text(n, {(xs[k] + xs[k + 1]) * 0.5f - w * 0.5f, r.bottom() - ui.s(16), w, ui.s(14)}, 11, th.text.withAlpha(210), FontFace::Bold, Align::Center);
        }
    // The part the map shows; a click (a drag) goes there.
    const Rect vis = visibleWorld(mapView_, layout_.map);
    const Vec2 a = toScreen(ov, r, vis.x, vis.y), b = toScreen(ov, r, vis.right(), vis.bottom());
    const Rect vr = Rect{a.x, a.y, b.x - a.x, b.y - a.y}.intersection(r);
    if (!vr.empty()) R.drawRect(vr, th.text, std::max(1.0f, ui.s(1.5f)));
    const charts::Pointing pp = charts::pointing(ui, "overview", r);
    if (pp.any()) R.drawRoundedRect(r.expanded(ui.s(3)), ui.s(5), th.accent.withAlpha(150), std::max(1.0f, ui.s(1.5f)));
    if (pp.mouse && in.mouseDown(SDL_BUTTON_LEFT) && !advice_.open && framing_ == Framing::None && mapDrag_ == MapDrag::None) {
        const Vec2 w = toWorld(ov, r, in.mousePos());
        mapView_.cx = w.x;
        mapView_.cy = w.y;
    }
    if (pp.keys) {
        if (in.menuPressed(Action::MenuLeft)) mapView_.cx -= vis.w * 0.8f;
        if (in.menuPressed(Action::MenuRight)) mapView_.cx += vis.w * 0.8f;
        mapView_.cx = std::clamp(mapView_.cx, lb.x, lb.right());
        ui.consumeNavigation(true, false);
    }
}

// ------------------------------------------------------------------ helpers of the panels

float AdminTas::layerChip(const std::string& id, float x, float y, float h, const std::string& label, Color swatch, bool& on, float maxRight) {
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    Renderer& R = ui.r();
    const float fs = 12.5f;
    const float sw = ui.s(14);
    const float tw = ui.text().measure(label, FontFace::Body, ui.s(fs)).x;
    float w = ui.s(9) + sw + ui.s(6) + tw + ui.s(10);
    if (x + w > maxRight) w = std::max(0.0f, maxRight - x);
    if (w < sw + ui.s(30)) return 0.0f;
    const Rect r{x, y, w, h};
    bool hover = false;
    if (ui.hotspot(id, r, &hover) && !advice_.open) on = !on;
    R.fillRoundedRect(r, ui.s(6), on ? Color{20, 30, 60, 240} : Color{14, 20, 42, 200});
    R.drawRoundedRect(r, ui.s(6), ui.focused(id) && !ui.usingPointer() ? th.text : hover ? th.accent.withAlpha(160) : kCardLine, 1.0f);
    R.fillRoundedRect({r.x + ui.s(9), r.center().y - ui.s(2), sw, ui.s(4)}, ui.s(2), on ? swatch : swatch.withAlpha(80));
    const float lx = r.x + ui.s(9) + sw + ui.s(6), lwid = std::max(0.0f, r.right() - ui.s(8) - lx);
    const float f = ui.fitFont(label, FontFace::Body, fs, lwid, 0.75f);
    ui.label(ui.elide(label, FontFace::Body, f, lwid), {lx, r.center().y}, f, on ? th.text : th.textDim, Align::Left, FontFace::Body, VAlign::Middle);
    layout_.buttons.push_back(r);
    ++layout_.layerToggles;
    return w;
}

float AdminTas::paragraph(const std::string& t, float x, float y, float w, float size, Color c, int lines, FontFace face, bool verbatim) {
    UIContext& ui = g_.ui;
    const float lineH = ui.s(size + 4.0f);
    float h = 0.0f;
    for (const std::string& l : raidui::wrap(ui, t, face, size, w, lines, verbatim)) {
        text(l, {x, y + h, w, lineH}, size, c, face, Align::Left, true);
        h += lineH;
    }
    return h;
}

// ------------------------------------------------------------------ « Carte »

void AdminTas::drawMapTab(const Row& row, const Rect& r) {
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    Renderer& R = ui.r();
    pulse_ += std::clamp(ui.dt(), 0.0f, 0.1f);
    const float gap = ui.s(10);
    const float sideW = std::clamp(r.w * 0.24f, ui.s(250), ui.s(420));
    const Rect card{r.x, r.y, r.w - sideW - gap, r.h};
    const Rect side{card.right() + gap, r.y, sideW, r.h};
    R.fillRoundedRect(card, ui.s(10), kCard);
    R.drawRoundedRect(card, ui.s(10), kCardLine, 1.0f);
    const float pad = ui.s(8);
    const Rect in{card.x + pad, card.y + pad, card.w - 2 * pad, card.h - 2 * pad};
    // The toolbar: zoom, the whole level, the essayeurs, the frame of an advice; « Tests utiles seulement ».
    const float bh = ui.s(30);
    std::string why;
    const bool advise = canAdvise(row, &why);
    auto bw = [&](const std::string& l) { return ui.text().measure(l, FontFace::Bold, ui.s(15)).x + ui.s(26); };
    const std::string useful = "Tests utiles seulement";
    const float usefulW = ui.s(36) + ui.text().measure(useful, FontFace::Body, ui.s(13)).x;
    std::vector<std::vector<std::string>> options = {
        {"Tout le niveau", "Suivre les essayeurs", framing_ != Framing::None && !framingSection_ ? "Encadrement : tracez le cadre" : "Encadrer une zone pour conseiller l'IA"},
        {"Tout le niveau", "Suivre les essayeurs", framing_ != Framing::None && !framingSection_ ? "Tracez le cadre" : "Encadrer et conseiller"},
        {"Tout", "Suivre", framing_ != Framing::None && !framingSection_ ? "Tracez" : "Conseiller"}};
    std::vector<std::string> labels = options.back();
    for (const auto& o : options) {
        float w = 2 * (ui.s(36) + ui.s(6)) + usefulW + ui.s(12);
        for (const std::string& l : o) w += bw(l) + ui.s(6);
        if (w <= in.w) {
            labels = o;
            break;
        }
    }
    float x = in.x;
    const Rect lv = levelBox(row.local.levelId);
    const Rect mapArea{in.x, in.y + bh + ui.s(8), in.w, 0.0f};
    // (the map's rect is known below; the buttons zoom around its centre)
    bool zoomIn = false, zoomOut = false, whole = false, follow = false;
    if (button("mz_out", {x, in.y, ui.s(36), bh}, "−", true)) zoomOut = true;
    x += ui.s(36) + ui.s(6);
    if (button("mz_in", {x, in.y, ui.s(36), bh}, "+", true)) zoomIn = true;
    x += ui.s(36) + ui.s(6);
    if (button("mz_all", {x, in.y, bw(labels[0]), bh}, labels[0], true)) whole = true;
    x += bw(labels[0]) + ui.s(6);
    const TasProgress* p = mapProgress(row);
    bool anyLive = false;
    if (p)
        for (const TasWorker& w : p->workers) anyLive = anyLive || w.live;
    if (button("mz_follow", {x, in.y, bw(labels[1]), bh}, labels[1], anyLive || (p && !p->anchors.empty()))) follow = true;
    x += bw(labels[1]) + ui.s(6);
    const float fw = std::min(bw(labels[2]), std::max(ui.s(60), in.right() - usefulW - ui.s(12) - x));
    if (button("mz_frame", {x, in.y, fw, bh}, labels[2], advise, framing_ != Framing::None && !framingSection_)) {
        if (framing_ == Framing::None) {
            framing_ = Framing::Armed;
            framingSection_ = false;
            const Rect vis = visibleWorld(mapView_, layout_.map.empty() ? card : layout_.map);
            frameWorld_ = {mapView_.cx - vis.w * 0.15f, mapView_.cy - vis.h * 0.2f, vis.w * 0.3f, vis.h * 0.4f};
        } else {
            framing_ = Framing::None;
        }
    }
    {
        // « Tests utiles seulement »: a box ticked or not.
        const Rect ur{in.right() - usefulW, in.y, usefulW, bh};
        bool hover = false;
        if (ui.hotspot("useful", ur, &hover) && !advice_.open) usefulOnly_ = !usefulOnly_;
        R.fillRoundedRect(ur, ui.s(6), Color{14, 20, 42, 220});
        R.drawRoundedRect(ur, ui.s(6), ui.focused("useful") && !ui.usingPointer() ? th.text : hover ? th.accent.withAlpha(160) : kCardLine, 1.0f);
        const Rect box{ur.x + ui.s(9), ur.center().y - ui.s(7), ui.s(14), ui.s(14)};
        R.fillRoundedRect(box, ui.s(3), usefulOnly_ ? Color{40, 110, 220, 255} : Color{30, 38, 64, 255});
        if (usefulOnly_) {
            R.drawLine({box.x + ui.s(3), box.center().y}, {box.x + ui.s(6), box.bottom() - ui.s(3)}, th.text, std::max(1.5f, ui.s(2.0f)));
            R.drawLine({box.x + ui.s(6), box.bottom() - ui.s(3)}, {box.right() - ui.s(3), box.y + ui.s(3)}, th.text, std::max(1.5f, ui.s(2.0f)));
        }
        const float lx = box.right() + ui.s(8), lwid = std::max(0.0f, ur.right() - ui.s(6) - lx);
        const float f = ui.fitFont(useful, FontFace::Body, 13, lwid, 0.75f);
        ui.label(ui.elide(useful, FontFace::Body, f, lwid), {lx, ur.center().y}, f, th.text, Align::Left, FontFace::Body, VAlign::Middle);
        layout_.buttons.push_back(ur);
    }
    // From the bottom: the hint, the layers, the overview; the map takes the rest.
    float lh = 0.0f;
    {
        i18n::Verbatim probe;  // a line's height
        lh = std::max(ui.text().measure("Ag", FontFace::Body, ui.s(12)).y, ui.s(14));
    }
    const float hintY = in.bottom() - lh;
    const float layersH = ui.s(28), layersY = hintY - ui.s(6) - layersH;
    const float ovH = std::clamp(in.h * 0.12f, ui.s(44), ui.s(78)), ovY = layersY - ui.s(8) - ovH;
    const Rect mapR{in.x, mapArea.y, in.w, std::max(ui.s(60), ovY - ui.s(8) - mapArea.y)};
    layout_.map = mapR;
    const bool ready = levelReady(row.local.levelId);
    if (ready && (!mapView_.set || whole)) fitView(mapView_, lv, mapR);
    if (zoomIn || zoomOut) {
        const float k = zoomIn ? 1.3f : 1.0f / 1.3f;
        mapView_.scale = std::clamp(mapView_.scale * k, std::min(mapR.w / std::max(1.0f, lv.w), mapR.h / std::max(1.0f, lv.h)) * 0.8f, 4.0f);
    }
    if (follow && p) {
        // The essayeurs' places (their ways now), else the best anchor point.
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
        for (const TasWorker& w : p->workers) {
            if (!w.live) continue;
            for (size_t i = 0; i + 1 < w.path.size(); i += 2) {
                x0 = std::min(x0, static_cast<float>(w.path[i])), x1 = std::max(x1, static_cast<float>(w.path[i]));
                y0 = std::min(y0, static_cast<float>(w.path[i + 1])), y1 = std::max(y1, static_cast<float>(w.path[i + 1]));
            }
        }
        if (x1 < x0)
            for (const TasAnchor& a : p->anchors)
                if (a.current && (x1 < x0 || a.lead > 0)) {
                    x0 = std::min(x0, static_cast<float>(a.x)), x1 = std::max(x1, static_cast<float>(a.x));
                    y0 = std::min(y0, static_cast<float>(a.y)), y1 = std::max(y1, static_cast<float>(a.y));
                }
        if (x1 >= x0) fitView(mapView_, {x0 - 300.0f, y0 - 220.0f, x1 - x0 + 600.0f, y1 - y0 + 440.0f}, mapR);
    }
    // The advice's popover first (its rect: the labels of the map keep off it), drawn last.
    popRect_ = {};
    if (advice_.open && !advice_.section) popRect_ = adviceRect(mapR);
    if (ready) mapInput("map", mapR, mapView_, lv, false);
    layout_.levelDrawn = drawLevel(row.local.levelId, mapR, mapView_) || layout_.levelDrawn;
    if (!layout_.levelDrawn) text("Chargement de la carte…", {mapR.x, mapR.center().y - ui.s(12), mapR.w, ui.s(24)}, 15, th.textDim, FontFace::Body, Align::Center);
    drawOverlays(row, mapR, mapView_, -1);
    {
        const charts::Pointing pp{ui.usingPointer() && ui.mouseOver(mapR), !ui.usingPointer() && ui.focused("map")};
        if (pp.keys) R.drawRoundedRect(mapR.expanded(ui.s(3)), ui.s(6), th.accent.withAlpha(160), std::max(1.0f, ui.s(1.5f)));
    }
    if (!p) {
        // No training to show: said in the map, over the level.
        const std::string none = "Aucun entraînement en cours pour cette paire : la carte montrera ses essais, ses essayeurs et ses conseils dès « Entraîner ».";
        const float w = std::min(mapR.w - ui.s(40), ui.s(700));
        const auto lines = raidui::wrap(ui, none, FontFace::Body, 14, w - ui.s(24), 3);
        const float h = ui.s(18) * static_cast<float>(lines.size()) + ui.s(16);
        const Rect box{mapR.center().x - w * 0.5f, mapR.y + ui.s(16), w, h};
        R.fillRoundedRect(box, ui.s(8), kInk);
        float ly = box.y + ui.s(8);
        for (const std::string& l : lines) {
            text(l, {box.x + ui.s(12), ly, box.w - ui.s(24), ui.s(18)}, 14, th.textDim, FontFace::Body, Align::Center, true);
            ly += ui.s(18);
        }
    }
    if (ready) drawOverview(row, {in.x, ovY, in.w, ovH});
    // The layers.
    {
        float lx = in.x;
        const char* names[6] = {"Meilleure course", "Course de départ", "Points d'accroche et essais", "Essais en cours", "Apprentissages", "Conseils"};
        const Color sw[6] = {kGold, kStartRun, kGreen, workerColor(0), kViolet, kCyan};
        for (int k = 0; k < 6; ++k) {
            const float w = layerChip("layer" + std::to_string(k), lx, layersY, layersH, names[k], sw[k], layers_[k], in.right());
            if (w <= 0.0f) break;
            lx += w + ui.s(6);
        }
    }
    {
        const std::string hint = ui.usingPointer() ? "Molette : zoom · glisser : déplacer · E : encadrer · Échap : annuler"
                                                   : "Flèches ou stick gauche : déplacer · gâchettes ou + / − : zoom · X ou E : encadrer · Y : tout le niveau · B : annuler";
        text(hint, {in.x + ui.s(2), hintY, in.w - ui.s(4), lh}, 12, th.textDim);
    }
    drawMapSide(row, side);
    if (advice_.open && !advice_.section) drawAdvicePopover(row, mapR);
}

// ------------------------------------------------------------------ the map's panel

void AdminTas::drawMapSide(const Row& row, const Rect& r) {
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    Renderer& R = ui.r();
    layout_.side = r;
    R.fillRoundedRect(r, ui.s(10), kCard);
    R.drawRoundedRect(r, ui.s(10), kCardLine, 1.0f);
    const Rect in{r.x + ui.s(12), r.y + ui.s(10), r.w - ui.s(24), r.h - ui.s(20)};
    const TasProgress* p = mapProgress(row);
    float y = in.y;
    const float lh = ui.s(17);
    auto title = [&](const std::string& t, const std::string& right, Color rc) {
        if (y + lh > in.bottom()) return false;
        const float rw = right.empty() ? 0.0f : std::min(in.w * 0.5f, ui.text().measure(right, FontFace::Bold, ui.s(12)).x + ui.s(4));
        text(t, {in.x, y, in.w - rw - (rw > 0 ? ui.s(6) : 0.0f), lh}, 12, th.textDim, FontFace::Bold);
        if (rw > 0) text(right, {in.right() - rw, y, rw, lh}, 12, rc, FontFace::Bold, Align::Right);
        y += lh + ui.s(2);
        R.fillRect({in.x, y, in.w, 1.0f}, kCardLine);
        y += ui.s(4);
        return true;
    };
    if (!p) {
        title("EN DIRECT", "", th.textDim);
        y += paragraph("Pas d'entraînement en cours : les essayeurs, leurs essais, les pensées de l'IA et les conseils s'affichent pendant un entraînement de cette paire.", in.x, y,
                       in.w, 12, th.textDim, 6);
        return;
    }
    const TasCurveVersion* v = currentVersion(g_, row);
    const int nCp = checkpointCount(p, v);
    // 1. The essayeurs: their strategy, their attempts, where they search and what they play.
    {
        const int n = static_cast<int>(p->workers.size());
        char head[64];
        std::snprintf(head, sizeof head, n > 1 ? "EN DIRECT · %d ESSAYEURS" : "EN DIRECT · %d ESSAYEUR", n);
        title(head, "", th.textDim);
        // 2.109: « − / + essayeurs », live (the essayeurs now, those asked until the training takes them).
        // (a training of this pair under way, or its preview: the tests)
        const TasTraining::Job* job = g_.tasTraining.jobFor(TasPair{row.local.levelId, row.local.category});
        const bool runningHere = (job && job->state == TasTraining::JobState::Running) || (previewProgress_ && p == &*previewProgress_);
        if (runningHere && y + ui.s(30) <= in.bottom()) {
            const int now = p->threads > 0 ? p->threads : n;
            const int want = job && job->threadsWanted > 0 ? job->threadsWanted : now;  // (asked and not taken yet: « 2 → 3 »)
            const int hi = TasTraining::maxThreads();
            const std::string label = "Essayeurs";
            const std::string value = want != now ? std::to_string(now) + " → " + std::to_string(want) : std::to_string(now);
            const std::string cores = "sur " + std::to_string(TasTraining::cores()) + " cœurs (1 pour le jeu)";
            const float h = ui.s(26), sb = ui.s(30);
            const float lw = ui.text().measure(label, FontFace::Body, ui.s(12.5f)).x + ui.s(8);
            const float vw = std::min(ui.text().measure("16 → 16", FontFace::Bold, ui.s(13)).x + ui.s(12), std::max(ui.s(24), in.w - lw - 2.0f * sb));
            float x = in.x;
            layout_.essayeurs = {in.x, y, in.w, h};
            text(label, {x, y, lw, h}, 12.5f, th.textDim);
            x += lw;
            if (button("side_threads_minus", {x, y, sb, h}, "−", want > 1)) setEssayeurs(want - 1);
            x += sb;
            text(value, {x, y, vw, h}, 13, want != now ? th.accent : th.text, FontFace::Bold, Align::Center);
            x += vw;
            if (button("side_threads_plus", {x, y, sb, h}, "+", want < hi)) setEssayeurs(want + 1);
            x += sb + ui.s(8);
            text(cores, {x, y, in.right() - x, h}, 12, th.textDim);
            y += h + ui.s(6);
        }
        const int maxRows = std::max(1, static_cast<int>((in.h * 0.34f) / (ui.s(36))));
        for (int i = 0; i < n && i < maxRows; ++i) {
            const TasWorker& w = p->workers[static_cast<size_t>(i)];
            if (y + ui.s(34) > in.bottom()) break;
            R.fillRoundedRect({in.x, y + ui.s(4), ui.s(10), ui.s(10)}, ui.s(3), workerColor(static_cast<size_t>(i)));
            const std::string count = countText(w.attempts) + (w.attempts > 1 ? " essais" : " essai");
            const float cw = std::min(in.w * 0.42f, ui.text().measure(count, FontFace::Body, ui.s(12.5f)).x + ui.s(4));
            const std::string who = "Essayeur " + std::to_string(i + 1) + " · " + (w.advice > 0 ? "conseil " + std::to_string(w.advice) : tasStrategyLabel(w.arm));
            text(who, {in.x + ui.s(16), y, in.w - ui.s(16) - cw - ui.s(6), ui.s(18)}, 13, th.text, FontFace::Bold);
            text(count, {in.right() - cw, y, cw, ui.s(18)}, 12.5f, th.textDim, FontFace::Body, Align::Right);
            const int last = w.last < 0 ? nCp : std::min(w.last, nCp);
            const std::string from = w.first <= 0 ? std::string("DÉPART") : "CP" + std::to_string(w.first);
            const std::string to = last >= nCp ? std::string("ARRIVÉE") : "CP" + std::to_string(last + 1);
            std::string where = from + " → " + to;
            if (w.live) where += " · " + atX(w.x) + " · " + tasManeuverText(w.trying);
            text(where, {in.x + ui.s(16), y + ui.s(18), in.w - ui.s(16), ui.s(15)}, 11.5f, th.textDim);
            y += ui.s(37);
            ++layout_.workersDrawn;
        }
        if (n > maxRows && y + ui.s(16) <= in.bottom()) {
            text("… " + std::to_string(n - maxRows) + (n - maxRows > 1 ? " autres essayeurs" : " autre essayeur"), {in.x, y, in.w, ui.s(15)}, 11.5f, th.textDim);
            y += ui.s(17);
        }
        y += ui.s(6);
    }
    // 1b. 2.111 (docs/TAS.md « Le partage des essayeurs »): how the essayeurs are shared out among the sections —
    // each section with time or essayeurs: its essayeurs now, its share of the time so far (a bar).
    if (!p->allocation.empty() && y + lh * 3 < in.bottom() && title("PARTAGE DES ESSAYEURS", "", th.textDim)) {
        int shown = 0;
        for (const TasAllocation& a : p->allocation) {
            if (a.trainers <= 0 && a.share < 0.005) continue;
            if (shown >= 4 || y + ui.s(20) > in.bottom() - ui.s(60)) break;
            const std::string name = sectionTabName(std::max(0, a.section - 1), nCp);
            char pct[32];
            std::snprintf(pct, sizeof pct, "%d %%", static_cast<int>(std::lround(a.share * 100.0)));
            char whoB[48];
            std::snprintf(whoB, sizeof whoB, a.trainers > 1 ? "%d essayeurs" : "%d essayeur", a.trainers);
            const std::string who = a.trainers > 0 ? std::string(whoB) : std::string("—");
            const float pw = ui.text().measure(pct, FontFace::Bold, ui.s(12)).x + ui.s(6);
            const float ww = std::min(in.w * 0.3f, ui.text().measure(who, FontFace::Body, ui.s(12)).x + ui.s(6));
            const float nw = std::max(0.0f, in.w - pw - ww - ui.s(8));
            text(name, {in.x, y, nw, ui.s(16)}, 12, th.text, FontFace::Bold);
            text(who, {in.x + nw + ui.s(4), y, ww, ui.s(16)}, 12, a.trainers > 0 ? kCyan : th.textDim, FontFace::Body, Align::Right);
            text(pct, {in.right() - pw, y, pw, ui.s(16)}, 12, th.text, FontFace::Bold, Align::Right);
            const Rect bar{in.x, y + ui.s(17), in.w, ui.s(3)};
            R.fillRect(bar, Color{34, 44, 85, 255});
            R.fillRect({bar.x, bar.y, bar.w * static_cast<float>(std::clamp(a.share, 0.0, 1.0)), bar.h}, kCyan);
            y += ui.s(24);
            ++shown;
        }
        if (shown == 0) y += paragraph("Pas encore de temps donné aux sections.", in.x, y, in.w, 11.5f, th.textDim, 1);
        y += ui.s(4);
    }
    // 2. The last thoughts (newest first).
    if (y + lh * 3 < in.bottom() && title("DERNIÈRES PENSÉES", "", th.textDim)) {
        int shown = 0;
        for (auto it = p->thoughts.rbegin(); it != p->thoughts.rend() && shown < 3; ++it) {
            const std::string t = tasThoughtText(*it);
            if (t.empty()) continue;
            if (y + ui.s(16) > in.bottom() - ui.s(80)) break;
            y += paragraph(t, in.x, y, in.w, 12, it->kind == "gain" ? th.success : th.text, 3) + ui.s(5);
            ++shown;
            ++layout_.thoughtsDrawn;
        }
        if (shown == 0) y += paragraph("Pas encore de pensée : l'IA observe le début de l'entraînement.", in.x, y, in.w, 12, th.textDim, 2);
        y += ui.s(6);
    }
    // 3. What the memory learned in this level (the configuration, what solved it, its lead).
    if (y + lh * 3 < in.bottom()) {
        char right[64];
        std::snprintf(right, sizeof right, p->memorySize > 1 ? "%lld CONFIGURATIONS" : "%lld CONFIGURATION", static_cast<long long>(p->memorySize));
        title("APPRENTISSAGES", right, kViolet);
        int shown = 0;
        for (const TasMemoryEntry& e : p->memoryHere) {
            if (shown >= 2 || y + ui.s(32) > in.bottom() - ui.s(70)) break;
            R.fillCircle({in.x + ui.s(4), y + ui.s(8)}, ui.s(3.5f), kViolet);
            y += paragraph(tasMemoryText(e), in.x + ui.s(12), y, in.w - ui.s(12), 12, th.text, 2);
            y += paragraph(tasManeuverText(e.maneuver) + " · avance " + seconds(static_cast<int64_t>(e.leadFrames) * 1000 / 120, false), in.x + ui.s(12), y, in.w - ui.s(12),
                           11.5f, th.success, 2) +
                 ui.s(5);
            ++shown;
            ++layout_.memoryDrawn;
        }
        if (shown == 0)
            y += paragraph(p->memorySize > 0 ? "Rien d'appris dans ce niveau pour l'instant (les configurations viennent d'autres niveaux)."
                                             : "La mémoire garde chaque passage résolu, pour tous les niveaux.",
                           in.x, y, in.w, 11.5f, th.textDim, 2);
        y += ui.s(6);
    }
    // 4. The advice: each one sent, where it stands (its variations, what it found).
    if (y + lh * 2 < in.bottom()) {
        title("CONSEILS À L'IA", "", th.textDim);
        std::vector<TasAdvice> sent = adviceSent(row);
        sent.erase(std::remove_if(sent.begin(), sent.end(), [](const TasAdvice& a) { return a.kind == TasAdvice::Kind::Forget; }), sent.end());
        if (sent.empty()) {
            y += paragraph("Aucun conseil. Encadre une zone de la carte (ou d'une section) et écris ce que l'IA doit essayer : elle y met un cœur en priorité et te dit ce que ça a donné.",
                           in.x, y, in.w, 11.5f, th.textDim, 5);
        }
        const std::vector<TasAdvicePower> powers = advicePowers();
        for (auto it = sent.rbegin(); it != sent.rend(); ++it) {
            const TasAdvice& a = *it;
            if (y + ui.s(60) > in.bottom()) break;
            const TasAdviceState* st = nullptr;
            for (const TasAdviceState& s : p->advice)
                if (s.id == a.id) st = &s;
            const float cardTop = y;
            const Rect inner{in.x + ui.s(8), y + ui.s(6), in.w - ui.s(16), 0.0f};
            float cy = inner.y;
            char head[32];
            std::snprintf(head, sizeof head, "Conseil %d", a.id);
            // 2.106: its gain for real (its run verified and kept) or « aucun gain », « en cours »… at the right.
            int stone = 0;
            const double unread = adviceUnread(row, a.id, st);
            const std::string status = adviceShort(a, st, unread, &stone);
            const float sw = std::min(inner.w * 0.55f, ui.text().measure(status, FontFace::Bold, ui.s(12.5f)).x + ui.s(4));
            text(head, {inner.x, cy, inner.w - sw - ui.s(6), ui.s(17)}, 12.5f, th.text, FontFace::Bold);
            text(status, {inner.right() - sw, cy, sw, ui.s(17)}, 12.5f, stone > 0 ? th.success : stone < 0 ? th.textDim : kCyan, FontFace::Bold, Align::Right);
            cy += ui.s(18);
            if (!a.text.empty()) cy += paragraph("« " + a.text + " »", inner.x, cy, inner.w, 11.5f, th.textDim, 2, FontFace::Body, true);
            const std::string sectionName = a.section > 0 ? sectionTabName(a.section - 1, nCp) : std::string();
            {
                // What it was understood as: each label translated alone (some hold a « · » of their own), then joined.
                std::string sum;
                for (const TasAdviceChip& c : tasAdviceChips(a, {}, sectionName, powers)) sum += (sum.empty() ? "" : " · ") + i18n::tr(c.label);
                cy += paragraph(sum, inner.x, cy, inner.w, 11, th.textDim.withAlpha(200), 2, FontFace::Body, true);
            }
            // Its progress: the variations played out of its grid, what it found.
            const int64_t tried = st ? st->tried : 0, total = st ? std::max(st->total, st->tried) : 0;
            if ((a.kind == TasAdvice::Kind::Trajectory || a.kind == TasAdvice::Kind::Config) && cy + ui.s(10) < in.bottom()) {
                const Rect bar{inner.x, cy + ui.s(3), inner.w, ui.s(5)};
                R.fillRoundedRect(bar, ui.s(2.5f), Color{34, 44, 85, 255});
                if (total > 0) R.fillRoundedRect({bar.x, bar.y, bar.w * static_cast<float>(tried) / static_cast<float>(total), bar.h}, ui.s(2.5f), kCyan);
                cy += ui.s(11);
            }
            if ((a.kind == TasAdvice::Kind::Trajectory || a.kind == TasAdvice::Kind::Config) && cy + ui.s(16) <= in.bottom()) {
                text(countText(tried) + " / " + countText(total) + " variations", {inner.x, cy, inner.w, ui.s(16)}, 11.5f, th.textDim);
                cy += ui.s(17);
            }
            // Where it stands, read back from the training (« reçu par l'IA », « en cours : … », « terminé : … »).
            int tone = 0;
            const std::string live = adviceLive(a, st, unread, &tone);
            const Color rc = tone > 0 ? th.success : tone < 0 ? th.warm : kCyan;
            if (cy + ui.s(16) <= in.bottom()) {
                cy += paragraph(live, inner.x, cy, inner.w, 11.5f, rc, 2);
                ++layout_.adviceStatus;
            }
            const Rect cardR{in.x, cardTop, in.w, cy + ui.s(6) - cardTop};
            R.drawRoundedRect(cardR, ui.s(8), Color{44, 61, 110, 255}, 1.0f);
            y = cardR.bottom() + ui.s(8);
            ++layout_.adviceDrawn;
        }
    }
}

// ------------------------------------------------------------------ the advice's popover

double AdminTas::adviceUnread(const Row& row, int id, const TasAdviceState* st) {
    const std::string key = TasPair{row.local.levelId, row.local.category}.key() + "#" + std::to_string(id);
    if (st) {
        adviceUnread_.erase(key);
        return 0.0;
    }
    auto it = adviceUnread_.find(key);
    if (it == adviceUnread_.end()) it = adviceUnread_.emplace(key, g_.ui.time()).first;
    return std::max(0.0, static_cast<double>(g_.ui.time() - it->second));
}

std::vector<TasAdviceEnemy> AdminTas::adviceEnemies(const Rect& frame) const {
    std::vector<TasAdviceEnemy> out;
    if (!levelView_ || levelView_->state != 2) return out;
    const LevelData& level = levelView_->level;
    const i18n::Dictionary& en = i18n::dictionary(Language::English);
    // The arenas the frame touches: their enemies are named too (« le volant de gauche » of the whole arena).
    std::vector<std::string> arena;
    for (const LevelObject& z : level.objects) {
        if (z.type != "combat_zone" || !z.rect.intersects(frame)) continue;
        std::string waves = z.propStr("waves"), id;
        for (char c : waves + ";") {
            if (c == ',' || c == ';') {
                const size_t a = id.find_first_not_of(' '), b = id.find_last_not_of(' ');
                if (a != std::string::npos) arena.push_back(id.substr(a, b - a + 1));
                id.clear();
            } else {
                id += c;
            }
        }
        if (waves.empty())
            for (const LevelObject& e : level.objects)
                if (e.type == "enemy" && z.rect.contains(e.rect.center())) arena.push_back(e.id);
    }
    for (const LevelObject& o : level.objects) {
        if (o.type != "enemy") continue;
        const bool inFrame = frame.contains(o.rect.center());
        if (!inFrame && std::find(arena.begin(), arena.end(), o.id) == arena.end()) continue;
        TasAdviceEnemy e;
        e.id = o.id;
        e.kind = o.propStr("enemy", "glowmite");
        const EnemyDefinition* d = g_.content.enemy(e.kind);
        const std::string fr = d ? d->name : e.kind;
        e.name = tasEnemyShortName(e.kind, fr);
        e.words = tasEnemyWords(e.kind, fr, en.translate(fr), d && d->flying, (d && d->isBoss) || o.prop<bool>("boss", false));
        e.x = o.rect.center().x;
        e.y = o.rect.center().y;
        e.inFrame = inFrame;
        out.push_back(std::move(e));
    }
    return out;
}

std::string AdminTas::enemyAt(Vec2 world, float radius) const {
    if (!levelView_ || levelView_->state != 2) return {};
    std::string best;
    float bestD = radius;
    for (const LevelObject& o : levelView_->level.objects) {
        if (o.type != "enemy") continue;
        const float d = (o.rect.center() - world).length();
        if (d <= bestD || o.rect.expanded(radius * 0.5f).contains(world)) {
            if (d <= bestD) bestD = d;
            best = o.id;
        }
    }
    return best;
}

std::vector<TasAdvicePower> AdminTas::advicePowers() const {
    std::vector<TasAdvicePower> out;
    const i18n::Dictionary& en = i18n::dictionary(Language::English);
    // 2.122: the powers the level gives (at the start, its stations and tablets): another power's name is understood but
    // never sent (« pas dans ce niveau »). The level not read yet: every power.
    std::vector<std::string> inLevel;
    const bool known = levelView_ && levelView_->state == 2;
    if (known) {
        const LevelData& level = levelView_->level;
        inLevel = level.startPowers;
        for (const LevelObject& o : level.objects)
            if (o.type == "power_unlock") inLevel.push_back(o.propStr("power"));
    }
    for (const PowerDefinition* d : g_.content.powers()) {
        if (!d) continue;
        TasAdvicePower p;
        p.id = d->id;
        p.inLevel = !known || std::find(inLevel.begin(), inLevel.end(), d->id) != inLevel.end();
        p.names.push_back(d->name);
        const std::string e = en.translate(d->name);
        if (!e.empty() && e != d->name) p.names.push_back(e);
        if (std::find(p.names.begin(), p.names.end(), d->id) == p.names.end()) p.names.push_back(d->id);
        out.push_back(std::move(p));
    }
    return out;
}

Rect AdminTas::adviceRect(const Rect& bounds) const {
    UIContext& ui = g_.ui;
    const float w = std::min(ui.s(500), bounds.w - ui.s(16));
    const float h = std::min(bounds.h - ui.s(16), ui.s(470));
    const MapView& v = advice_.section ? secView_ : mapView_;
    const Vec2 a0 = toScreen(v, bounds, advice_.world.x, advice_.world.y), a1 = toScreen(v, bounds, advice_.world.right(), advice_.world.bottom());
    float x = a1.x + ui.s(12);
    if (x + w > bounds.right() - ui.s(8)) x = a0.x - ui.s(12) - w;
    x = std::clamp(x, bounds.x + ui.s(8), std::max(bounds.x + ui.s(8), bounds.right() - ui.s(8) - w));
    const float y = std::clamp(a0.y - ui.s(20), bounds.y + ui.s(8), std::max(bounds.y + ui.s(8), bounds.bottom() - ui.s(8) - h));
    return {x, y, w, h};
}

namespace {

/// 2.122: « Order: slide → jump », « Order: Dash during the jump »: the order's label in English, its steps translated one
/// by one (French: tasAdviceOrderLabel as it is).
std::string orderEnglish(const TasAdvice& a, const std::vector<TasAdvicePower>& powers) {
    auto step = [&](const std::string& s) -> std::string {
        if (s == "slide") return i18n::tr("glissade");
        if (s == "double") return i18n::tr("2e appui");
        if (s == "power") {
            std::string name = "pouvoir";
            for (const TasAdvicePower& p : powers)
                if (!a.powers.empty() && p.id == a.powers.front() && !p.names.empty()) name = p.names.front();
            return i18n::tr(name);
        }
        return i18n::tr(a.jump == TasAdvice::Jump::Double ? "double saut" : "saut");
    };
    std::string out = i18n::tr("Ordre") + ": ";
    const auto p = std::find(a.order.begin(), a.order.end(), "power");
    if (a.during && p != a.order.begin() && p != a.order.end()) {
        const std::string& in = *(p - 1);
        return out + step("power") + " " +
               i18n::tr(in == "slide" ? "pendant la glissade" : in == "double" ? "pendant le 2e appui" : a.jump == TasAdvice::Jump::Double ? "pendant le double saut" : "pendant le saut");
    }
    for (size_t k = 0; k < a.order.size(); ++k) out += (k ? " \xE2\x86\x92 " : "") + step(a.order[k]);
    return out;
}

}  // namespace

void AdminTas::drawAdvicePopover(const Row& row, const Rect& bounds) {
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    Renderer& R = ui.r();
    const Rect box = adviceRect(bounds);
    layout_.popover = box;
    R.fillRoundedRect(box.expanded(ui.s(4)), ui.s(14), Color{0, 0, 0, 90});
    R.fillRoundedRect(box, ui.s(12), Color{16, 24, 51, 252});
    R.drawRoundedRect(box, ui.s(12), kCyan, std::max(1.0f, ui.s(1.5f)));
    ui.pushId("advice");
    const float pad = ui.s(14);
    const Rect in{box.x + pad, box.y + pad, box.w - 2 * pad, box.h - 2 * pad};
    float y = in.y;
    const TasProgress* p = mapProgress(row);
    const TasCurveVersion* v = currentVersion(g_, row);
    const int nCp = checkpointCount(p, v);
    // Its section: where the frame's middle is on the best run.
    int section = 0;
    if (const TasRuns* runs = mapRuns(row); runs && !runs->best.empty()) {
        const float cx = advice_.world.center().x;
        int bestF = 0;
        float bestD = 1e9f;
        for (int f = 0; f <= runs->best.frames; f += std::max(1, runs->best.step)) {
            const float d = std::abs(runs->best.at(f).x - cx);
            if (d < bestD) bestD = d, bestF = f;
        }
        while (static_cast<size_t>(section) < runs->best.ends.size() && bestF >= runs->best.ends[static_cast<size_t>(section)]) ++section;
        section = std::min(section, nCp);
    } else if (advice_.section && cpTab_ >= 0) {
        const auto tabs = tabsOf(row);
        if (static_cast<size_t>(cpTab_) < tabs.size()) section = tabs[static_cast<size_t>(cpTab_)].section;
    }
    // The words read again when they changed (a click on a label corrects them until then); 2.122: with the words learned on
    // this computer and those whose correction was refused.
    const std::vector<TasAdvicePower> powers = advicePowers();
    const TasAdviceWords& learned = adviceWords();
    if (advice_.parsedFor != advice_.text) {
        advice_.parsedFor = advice_.text;
        // 2.106: the enemies of the frame (and of the arenas it touches) the words can name, the one clicked.
        TasAdviceParse r = tasParseAdvice(advice_.text, powers, adviceEnemies(advice_.world), advice_.clicked, learned.learned, advice_.asTyped);
        advice_.draft = r.advice;
        advice_.unknown = r.unknown;
        advice_.unresolved = r.unresolved;
        advice_.fixes = r.fixes;
        advice_.notes = r.notes;
        advice_.suggest.clear();
        for (const std::string& w : advice_.unknown) advice_.suggest.push_back(tasAdviceSuggest(w, powers, learned.learned));
    }
    advice_.draft.x0 = advice_.world.x;
    advice_.draft.y0 = advice_.world.y;
    advice_.draft.x1 = advice_.world.right();
    advice_.draft.y1 = advice_.world.bottom();
    advice_.draft.section = section + 1;
    const std::string zone = atX(static_cast<int>(std::lround(advice_.world.x))) + " → " + countText(std::max<int64_t>(0, std::lround(advice_.world.right())));
    {
        const float zw = std::min(in.w * 0.45f, ui.text().measure(zone, FontFace::Body, ui.s(13)).x + ui.s(4));
        text("Conseil pour la zone", {in.x, y, in.w - zw - ui.s(8), ui.s(22)}, 15, th.text, FontFace::Bold);
        text(zone, {in.right() - zw, y, zw, ui.s(22)}, 13, th.textDim, FontFace::Body, Align::Right);
        y += ui.s(24);
    }
    text("Écris ce que l'IA doit essayer dans ce cadre.", {in.x, y, in.w, ui.s(17)}, 12, th.textDim);
    y += ui.s(20);
    const Rect field{in.x, y, in.w, ui.s(36)};
    layout_.buttons.push_back(field);
    ui.textField("text", field, advice_.text, "ex. : essaie le double saut maintenu longtemps sur le premier et pas longtemps sur le deuxième", TasAdvice::kMaxText);
    if (advice_.focusText) {
        advice_.focusText = false;
        ui.setFocus("text");
        ui.editText("text");
    }
    y += field.h + ui.s(8);
    text("Compris comme (clique une étiquette pour la corriger) :", {in.x, y, in.w, ui.s(17)}, 12, th.textDim);
    y += ui.s(20);

    // The bottom first (measured): what stops the sending (two lines at most), then « Mots compris », « Annuler » and
    // « Envoyer à l'IA ». What is above fills the room left, in order: the labels, the help under the words not
    // understood, the note on the vocabulary.
    std::string why;
    bool can = canAdvise(row, &why);
    if (can && advice_.draft.kind == TasAdvice::Kind::Target && (advice_.draft.targets.empty() || !advice_.unresolved.empty())) {
        // (a « tue X » whose enemy is not told is not sent: which one first)
        can = false;
        why = "Précise l'ennemi : encadre-le, clique dessus sur la carte (E, puis un clic) ou nomme-le (chien, volant de gauche…).";
    }
    const std::string err = !advice_.error.empty() ? advice_.error : !can ? why : std::string();
    const float errLineH = ui.s(11.5f + 4.0f);
    const int errLines = err.empty() ? 0 : static_cast<int>(raidui::wrap(ui, err, FontFace::Body, 11.5f, in.w, 2).size());
    const float bh = ui.s(34);
    const float bottomH = bh + ui.s(8) + (errLines > 0 ? errLineH * static_cast<float>(errLines) + ui.s(6) : 0.0f);
    const float limit = in.bottom() - bottomH;
    // The labels, in rows (each one measured, wrapped to the popover's width). A word kept as typed, a word not understood:
    // shown as typed; an order: its steps translated one by one.
    const std::vector<TasAdviceChip> chips =
        tasAdviceChips(advice_.draft, advice_.unknown, sectionTabName(section, nCp), powers, advice_.unresolved, advice_.fixes, advice_.notes);
    const bool english = i18n::language() == Language::English;
    auto quoted = [&](const std::string& w) { return english ? "\"" + w + "\"" : "« " + w + " »"; };
    const float helpRowH = ui.s(24) + ui.s(4);
    const float helpReserve = advice_.unknown.empty() ? 0.0f : helpRowH + ui.s(4);
    {
        float cx = in.x;
        const float ch = ui.s(26), fs = 12.5f;
        bool any = false;
        for (size_t i = 0; i < chips.size(); ++i) {
            TasAdviceChip c = chips[i];
            bool verbatim = false;
            if (c.kind == TasAdviceChip::Kind::Unknown && static_cast<size_t>(c.index) < advice_.unknown.size()) {
                // The word as typed, the words around it translated (« « vite » : pas compris », "vite": not understood).
                c.label = quoted(advice_.unknown[static_cast<size_t>(c.index)]) + (english ? ": " : " : ") + i18n::tr("pas compris");
                verbatim = true;
            } else if (c.kind == TasAdviceChip::Kind::Fix && static_cast<size_t>(c.index) < advice_.fixes.size()) {
                const TasAdviceFix& fx = advice_.fixes[static_cast<size_t>(c.index)];
                c.label = quoted(fx.typed) + " → " + fx.word;  // (both words as written: the second one of the vocabulary)
                verbatim = true;
            } else if (c.kind == TasAdviceChip::Kind::Order && english) {
                // (its steps translated one by one, the arrows kept)
                c.label = orderEnglish(advice_.draft, powers);
                verbatim = true;
            }
            i18n::Verbatim words(verbatim);
            const float tw = ui.text().measure(c.label, FontFace::Body, ui.s(fs)).x;
            const float w = std::min(in.w, tw + ui.s(20));
            bool wrapped = false;
            if (cx + w > in.right() && cx > in.x) cx = in.x, y += ch + ui.s(6), wrapped = true;
            if (y + ch > limit - helpReserve) {
                if (wrapped) y -= ch + ui.s(6);  // (the row that does not fit: not started)
                break;
            }
            any = true;
            const Rect r{cx, y, w, ch};
            bool hover = false;
            const bool hit = ui.hotspot("chip" + std::to_string(i), r, &hover);
            const Color border = c.warn ? Color{122, 90, 47, 255} : c.kind == TasAdviceChip::Kind::Fix ? Color{70, 110, 80, 255} : Color{47, 93, 122, 255};
            R.fillRoundedRect(r, ch * 0.5f, c.warn ? Color{51, 38, 15, 255} : c.kind == TasAdviceChip::Kind::Fix ? Color{18, 48, 34, 255} : Color{15, 42, 61, 255});
            R.drawRoundedRect(r, ch * 0.5f, ui.focused("chip" + std::to_string(i)) && !ui.usingPointer() ? th.text : hover && c.editable ? th.accent : border, 1.0f);
            const float f = ui.fitFont(c.label, FontFace::Body, fs, w - ui.s(18), 0.75f);
            ui.label(ui.elide(c.label, FontFace::Body, f, w - ui.s(18)), r.center(), f,
                     c.warn ? Color{255, 217, 154, 255} : c.kind == TasAdviceChip::Kind::Fix ? Color{190, 245, 200, 255} : Color{191, 239, 255, 255}, Align::Center,
                     FontFace::Body, VAlign::Middle);
            layout_.buttons.push_back(r);
            ++layout_.adviceChips;
            if (hit && c.editable) {
                if (c.kind == TasAdviceChip::Kind::Fix && static_cast<size_t>(c.index) < advice_.fixes.size()) {
                    // 2.122: the correction refused: the word kept as typed (parsed again: orange when not understood).
                    advice_.asTyped.push_back(advice_.fixes[static_cast<size_t>(c.index)].typed);
                    advice_.parsedFor = "\x01";
                } else if (c.kind == TasAdviceChip::Kind::Note && static_cast<size_t>(c.index) < advice_.notes.size()) {
                    advice_.notes.erase(advice_.notes.begin() + c.index);
                } else {
                    const size_t before = advice_.unknown.size();
                    tasAdviceCycle(advice_.draft, advice_.unknown, c);
                    if (advice_.unknown.size() != before && static_cast<size_t>(c.index) < advice_.suggest.size())
                        advice_.suggest.erase(advice_.suggest.begin() + c.index);
                }
            }
            cx += w + ui.s(6);
        }
        if (any) y += ch + ui.s(10);
    }
    // 2.122: under each word not understood (as room allows): « Voulais-tu dire » and the closest words understood (a click
    // writes it in place of the word), « Apprendre ce mot » (the dictionary picks what it means).
    {
        const float sh = ui.s(24), fs = 12.0f;
        for (size_t k = 0; k < advice_.unknown.size() && y + sh <= limit; ++k) {
            const std::string& word = advice_.unknown[k];
            const std::vector<std::string> sug = k < advice_.suggest.size() ? advice_.suggest[k] : std::vector<std::string>{};
            const std::string learn = "Apprendre ce mot";
            const float learnW = ui.text().measure(learn, FontFace::Bold, ui.s(fs)).x + ui.s(22);
            const std::string lead = quoted(word) + (english ? ": " : " : ") + i18n::tr(sug.empty() ? "aucun mot proche" : "Voulais-tu dire…");
            float x = in.x;
            {
                i18n::Verbatim v(true);
                const float room = std::max(0.0f, in.w - learnW - ui.s(8));
                const float lw = std::min(room * (sug.empty() ? 1.0f : 0.45f), ui.text().measure(lead, FontFace::Body, ui.s(fs)).x + ui.s(4));
                text(lead, {x, y, lw, sh}, fs, Color{255, 217, 154, 255}, FontFace::Body, Align::Left, true);
                x += lw + ui.s(6);
            }
            // The suggestions that fit before « Apprendre ce mot », each a small button.
            for (size_t s = 0; s < sug.size(); ++s) {
                i18n::Verbatim v(true);
                const float w = ui.text().measure(sug[s], FontFace::Body, ui.s(fs)).x + ui.s(18);
                if (x + w > in.right() - learnW - ui.s(6)) break;
                const Rect r{x, y, w, sh};
                bool hover = false;
                const std::string id = "sug" + std::to_string(k) + "_" + std::to_string(s);
                const bool hit = ui.hotspot(id, r, &hover);
                R.fillRoundedRect(r, sh * 0.5f, Color{15, 42, 61, 255});
                R.drawRoundedRect(r, sh * 0.5f, ui.focused(id) && !ui.usingPointer() ? th.text : hover ? th.accent : Color{47, 93, 122, 255}, 1.0f);
                ui.label(sug[s], r.center(), ui.fitFont(sug[s], FontFace::Body, fs, w - ui.s(12), 0.75f), Color{191, 239, 255, 255}, Align::Center, FontFace::Body,
                         VAlign::Middle);
                layout_.buttons.push_back(r);
                ++layout_.adviceSuggestions;
                if (hit) replaceAdviceWord(word, sug[s]);
                x += w + ui.s(6);
            }
            if (button("learn" + std::to_string(k), {in.right() - learnW, y, learnW, sh}, learn, true)) openWords(word);
            ++layout_.adviceHelpRows;
            y += sh + ui.s(4);
        }
        if (!advice_.unknown.empty()) y += ui.s(4);
    }
    // What the AI understands (never a language model), what it does not: the whole vocabulary in « Mots compris ».
    {
        const float lineH = ui.s(11.5f + 4.0f);
        const int lines = std::clamp(static_cast<int>((limit - y) / lineH), 0, 3);
        if (lines > 0)
            y += paragraph("L'IA du TAS n'est pas un modèle de langage : elle reconnaît le vocabulaire du TAS, ses formes et ses fautes de frappe (tout est dans « Mots compris »). "
                           "Ce qu'elle ne comprend pas apparaît en orange et n'est pas envoyé.",
                           in.x, y, in.w, 11.5f, th.textDim, lines);
    }
    float ey = limit + ui.s(2);
    if (errLines > 0) ey += paragraph(err, in.x, ey, in.w, 11.5f, th.danger, 2) + ui.s(4);
    // « Mots compris » / Annuler / Envoyer à l'IA, at the bottom.
    const std::string words = "Mots compris", cancel = "Annuler", send = "Envoyer à l'IA";
    const float sendW = ui.text().measure(send, FontFace::Bold, ui.s(15)).x + ui.s(30), cancelW = ui.text().measure(cancel, FontFace::Bold, ui.s(15)).x + ui.s(30);
    const float wordsW = std::min(ui.text().measure(words, FontFace::Bold, ui.s(15)).x + ui.s(30), std::max(0.0f, in.w - sendW - cancelW - ui.s(16)));
    const float by = in.bottom() - bh;
    if (wordsW > ui.s(40)) {
        layout_.wordsButton = {in.x, by, wordsW, bh};
        if (button("adv_words", layout_.wordsButton, words, true)) openWords();
    }
    if (button("adv_cancel", {in.right() - sendW - ui.s(8) - cancelW, by, cancelW, bh}, cancel, true)) advice_ = AdviceDraft{};
    if (button("adv_send", {in.right() - sendW, by, sendW, bh}, send, can, true)) {
        TasAdvice a = advice_.draft;
        a.text = advice_.text;
        std::string bad;
        const std::vector<std::string> unknown = advice_.unknown;
        if (g_.tasTraining.sendAdvice({row.local.levelId, row.local.category}, a, &bad)) {
            say_("Conseil envoyé à l'IA du TAS : il est testé sur un cœur en priorité.", false);
            // 2.122: the words it did not understand counted on this computer (« À ajouter ? » in « Mots compris »).
            if (!unknown.empty()) {
                words_.countOrange(unknown);
                saveWords();
            }
            advice_ = AdviceDraft{};
        } else {
            advice_.error = bad;
        }
    }
    ui.popId();
}

// ------------------------------------------------------------------ a section

float AdminTas::drawAssemblyBand(const TasProgress& p, int64_t bestMs, int64_t bestHere, int nCp, int k, const Rect& r) {
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    const TasAssembly& as = p.assembly;
    const int sections = nCp + 1;
    int known = 0;
    for (int s = 0; s < sections && static_cast<size_t>(s) < as.sectionBestMs.size(); ++s) known += as.sectionBestMs[static_cast<size_t>(s)] > 0 ? 1 : 0;
    const int64_t here = static_cast<size_t>(k) < as.sectionBestMs.size() ? as.sectionBestMs[static_cast<size_t>(k)] : 0;
    // The parts, in order of importance: the sum (or how many sections it still misses), the best run, this section, the
    // fastest run assembled. Only real times: nothing shown that the pool has not played.
    struct Part {
        std::string t;
        Color c;
        FontFace f;
    };
    std::vector<Part> parts;
    if (as.sumOfBestMs > 0 && known == sections) parts.push_back({"Somme des meilleures sections : " + formatRunTime(as.sumOfBestMs), kGold, FontFace::Bold});
    else parts.push_back({"Somme des meilleures sections : " + std::to_string(known) + " sections sur " + std::to_string(sections) + " mesurées", th.textDim, FontFace::Body});
    if (bestMs > 0) parts.push_back({"meilleure course " + formatRunTime(bestMs), th.textDim, FontFace::Body});
    if (here > 0)
        parts.push_back({bestHere > 0 ? "cette section au mieux : " + seconds(here, false) + " (" + seconds(bestHere, false) + " sur la meilleure course)"
                                      : "cette section au mieux : " + seconds(here, false),
                         th.text, FontFace::Body});
    if (as.assembledMs > 0) parts.push_back({"assemblée : " + formatRunTime(as.assembledMs), th.success, FontFace::Bold});
    // One row, measured: the parts that fit whole, separated by « · »; the first one shortened if it must.
    const float fs = 13.0f;
    const std::string dot = " · ";
    const float dotW = ui.text().measure(dot, FontFace::Body, ui.s(fs)).x;
    float x = r.x;
    layout_.assemblyBand = r;
    for (size_t i = 0; i < parts.size(); ++i) {
        const float w = ui.text().measure(parts[i].t, parts[i].f, ui.s(fs)).x + ui.s(2);
        const float lead = i == 0 ? 0.0f : dotW;
        if (x + lead + w > r.right()) {
            if (i == 0) {
                text(parts[i].t, {x, r.y, r.right() - x, r.h}, fs, parts[i].c, parts[i].f);
                ++layout_.assemblyParts;
            }
            break;
        }
        if (i > 0) text(dot, {x, r.y, dotW, r.h}, fs, th.textDim);
        x += lead;
        text(parts[i].t, {x, r.y, w, r.h}, fs, parts[i].c, parts[i].f);
        x += w;
        ++layout_.assemblyParts;
    }
    // Its tooltip: each section's best in the pool, what the pool holds, the joins tried and kept.
    const Rect hit{r.x, r.y, std::max(0.0f, std::min(r.w, x - r.x)), r.h};
    const charts::Pointing pp = charts::pointing(ui, "assembly_band", hit);
    if (pp.any() && charts::showTip(ui, rowTip_, {hit.center().x, hit.bottom()}, hit)) {
        rowTip_.title = as.sumOfBestMs > 0 && known == sections ? "Somme des meilleures sections : " + formatRunTime(as.sumOfBestMs)
                                                               : std::string("Somme des meilleures sections : incomplète");
        for (int s = 0; s < sections; ++s) {
            const int64_t b = static_cast<size_t>(s) < as.sectionBestMs.size() ? as.sectionBestMs[static_cast<size_t>(s)] : 0;
            rowTip_.rows.push_back({b > 0 ? kGold : Color{0, 0, 0, 0}, sectionTabName(s, nCp), b > 0 ? seconds(b, false) : std::string("pas encore mesurée")});
        }
        rowTip_.rows.push_back({Color{0, 0, 0, 0}, "Courses jouées", std::to_string(as.pool) + " dont " + std::to_string(as.whole) + " jusqu'à l'arrivée"});
        if (as.bestWholeMs > 0) rowTip_.rows.push_back({Color{0, 0, 0, 0}, "La plus rapide d'entre elles", formatRunTime(as.bestWholeMs)});
        rowTip_.rows.push_back({Color{0, 0, 0, 0}, "Jointures gardées",
                                "états égaux " + std::to_string(as.exactOk) + "/" + std::to_string(as.exactTried) + " · raccords " + std::to_string(as.raccordOk) + "/" +
                                    std::to_string(as.raccordTried) + " · réparés " + std::to_string(as.repairOk) + "/" + std::to_string(as.repairTried)});
        if (as.assembledMs > 0) rowTip_.rows.push_back({th.success, "Assemblée", formatRunTime(as.assembledMs)});
        rowTip_.rows.push_back({Color{0, 0, 0, 0}, "Attention", "la somme vient de plusieurs courses : réelle seulement là où l'assemblage les raccorde"});
    }
    return r.h;
}

void AdminTas::drawSectionTab(const Row& row, const Rect& r, int k) {
    UIContext& ui = g_.ui;
    const UITheme& th = ui.theme();
    Renderer& R = ui.r();
    pulse_ += std::clamp(ui.dt(), 0.0f, 0.1f);
    const TasProgress* p = mapProgress(row);
    const TasCurveVersion* v = currentVersion(g_, row);
    const int nCp = checkpointCount(p, v);
    const RunTimes rt = runTimesOf(p, v, nCp);
    const size_t ks = static_cast<size_t>(k);
    const bool hasBest = ks < rt.best.size(), hasStart = ks < rt.start.size();
    float y = r.y;
    // The title: « Section 3 · CP2 → CP3 », the checkpoints' names in the level.
    {
        const std::string t = "Section " + std::to_string(k + 1) + " · " + sectionTabName(k, nCp);
        const float tw = std::min(r.w * 0.6f, ui.text().measure(t, FontFace::Bold, ui.s(18)).x + ui.s(4));
        text(t, {r.x, y, tw, ui.s(26)}, 18, th.text, FontFace::Bold);
        const std::string from = k == 0 ? std::string("Départ") : checkpointLabel(p, v, k), to = k >= nCp ? std::string("Arrivée") : checkpointLabel(p, v, k + 1);
        text(from + " → " + to, {r.x + tw + ui.s(10), y + ui.s(3), std::max(0.0f, r.w - tw - ui.s(10)), ui.s(22)}, 14, th.textDim);
        y += ui.s(30);
    }
    if (p && p->assembly.on && p->assembly.pool > 0)
        y += drawAssemblyBand(*p, rt.bestMs, hasBest ? rt.best[ks] : 0, nCp, k, {r.x, y, r.w, ui.s(22)}) + ui.s(6);
    // The cards: the best run here, the start run here, the gain, the anchor points searched.
    const float cardsH = std::clamp(r.h * 0.17f, ui.s(76), ui.s(92));
    layout_.sectionCards = {r.x, y, r.w, cardsH};
    {
        const float g = ui.s(10);
        const float unit = (r.w - 3 * g) / 4.25f;
        const float ws[4] = {unit, unit, unit, unit * 1.25f};
        float x = r.x;
        for (int c = 0; c < 4; ++c) {
            const Rect cr{x, y, ws[c], cardsH};
            x += ws[c] + g;
            R.fillRoundedRect(cr, ui.s(10), kCard);
            R.drawRoundedRect(cr, ui.s(10), kCardLine, 1.0f);
            ++layout_.statCards;
            const Rect in{cr.x + ui.s(14), cr.y + ui.s(8), cr.w - ui.s(28), cr.h - ui.s(16)};
            const float l1 = in.h * 0.26f, l2 = in.h * 0.44f, l3 = in.h - l1 - l2;
            if (c == 0) {
                text("Meilleure course (" + (rt.bestMs > 0 ? formatRunTime(rt.bestMs) : std::string("—")) + ")", {in.x, in.y, in.w, l1}, 12, th.textDim);
                text(hasBest ? seconds(rt.best[ks], false) : std::string("—"), {in.x, in.y + l1, in.w, l2}, 22, kGold, FontFace::Bold);
                if (hasBest)
                    text("de " + seconds(rt.splitAt(rt.bestSplits, k), false) + " à " + seconds(rt.splitAt(rt.bestSplits, k) + rt.best[ks], false) + " au chrono",
                         {in.x, in.y + l1 + l2, in.w, l3}, 12, th.textDim);
            } else if (c == 1) {
                text("Course de départ (" + (rt.startMs > 0 ? formatRunTime(rt.startMs) : std::string("—")) + ")", {in.x, in.y, in.w, l1}, 12, th.textDim);
                text(hasStart ? seconds(rt.start[ks], false) : std::string("—"), {in.x, in.y + l1, in.w, l2}, 22, th.text, FontFace::Bold);
                if (hasStart && hasBest)
                    text("la meilleure de cette section : " + seconds(std::min(rt.best[ks], rt.start[ks]), false), {in.x, in.y + l1 + l2, in.w, l3}, 12, th.textDim);
            } else if (c == 2) {
                const int64_t d = hasBest && hasStart ? rt.best[ks] - rt.start[ks] : 0;
                text(d > 0 ? "Perdu sur la section" : "Gagné sur la section", {in.x, in.y, in.w, l1}, 12, th.textDim);
                text(hasBest && hasStart ? seconds(d, true) : std::string("—"), {in.x, in.y + l1, in.w, l2}, 22, d < 0 ? th.success : d > 0 ? th.danger : th.text, FontFace::Bold);
                if (hasBest && hasStart)
                    text(d > 0 ? "la course de départ passait mieux ici : à combiner" : "depuis le départ de l'entraînement", {in.x, in.y + l1 + l2, in.w, l3}, 12, th.textDim);
            } else {
                // The ring: the anchor points searched on the best run now, out of those found there (the tool's census).
                const TasSectionSpots s = p && ks < p->sectionSpots.size() ? p->sectionSpots[ks] : TasSectionSpots{};
                const float rr = std::min(in.h * 0.42f, ui.s(28));
                const Vec2 c0{in.x + rr + ui.s(2), in.center().y};
                const int pct = s.found > 0 ? static_cast<int>(std::lround(100.0 * s.searched / s.found)) : 0;
                R.drawRing(c0, rr, ui.s(6), Color{34, 44, 85, 255});
                if (s.found > 0 && s.searched > 0)
                    R.drawArc(c0, rr, ui.s(6), -1.5707963f, -1.5707963f + 6.2831853f * static_cast<float>(s.searched) / static_cast<float>(s.found), kCyan);
                const std::string ps = p && s.found > 0 ? std::to_string(pct) + " %" : std::string("—");
                text(ps, {c0.x - rr + ui.s(5), c0.y - ui.s(10), 2 * rr - ui.s(10), ui.s(20)}, 14, th.text, FontFace::Bold, Align::Center);
                const float tx = c0.x + rr + ui.s(14), tw = std::max(0.0f, in.right() - tx);
                const float lh3 = in.h / 3.0f;
                text("Progression de la section", {tx, in.y, tw, lh3}, 12, th.textDim);
                // 2.113: the attempts made here (the beam's from the first phase on: a section it searched is never shown untried).
                const int64_t tries = p && ks < p->sectionTries.size() ? p->sectionTries[ks] : 0;
                const std::string triesHere = countText(tries) + (tries > 1 ? " essais dans cette section" : " essai dans cette section");
                if (p && s.found > 0) {
                    char b[160];
                    std::snprintf(b, sizeof b, s.searched > 1 ? "%d points d'accroche cherchés sur %d repérés" : "%d point d'accroche cherché sur %d repérés", s.searched, s.found);
                    text(b, {tx, in.y + lh3, tw, lh3}, 12, th.text);
                    text(tries > 0 ? triesHere : std::string("sur la meilleure course actuelle"), {tx, in.y + 2 * lh3, tw, lh3}, 12, th.textDim);
                } else if (tries > 0) {
                    text(triesHere, {tx, in.y + lh3, tw, lh3}, 12, th.text);
                    text(p->bestMs > 0 ? "pas encore de point d'accroche repéré" : "points d'accroche : après la première course", {tx, in.y + 2 * lh3, tw, lh3}, 12,
                         th.textDim);
                } else {
                    text(p ? "pas encore de point d'accroche repéré" : "se compte pendant un entraînement", {tx, in.y + lh3, tw, lh3}, 12, th.textDim);
                }
            }
        }
        y += cardsH + ui.s(12);
    }
    // 2.111 (docs/TAS.md « Le plancher », « Pourquoi une section est bloquée »): « plancher · meilleur · actuel »
    // (2.111.1; « théorique » before) on a bar, the time that can be recovered here (a faster way through it already
    // seen), the diagnostic's chip and its words. Only when the training's file says (2.111 and later).
    if (p && ks < p->sectionTheory.size()) {
        const TasSectionTheory& sec = p->sectionTheory[ks];
        const int64_t theo = sec.theoreticalMs;
        const int64_t seen = ks < p->sectionBests.size() ? p->sectionBests[ks].ms : 0;
        const int64_t now = hasBest ? rt.best[ks] : 0;
        const int64_t rec = now > 0 && seen > 0 && seen < now ? now - seen : 0;
        const float stripH = ui.s(52);
        const Rect sr{r.x, y, r.w, stripH};
        layout_.sectionTheory = sr;
        R.fillRoundedRect(sr, ui.s(10), kCard);
        R.drawRoundedRect(sr, ui.s(10), kCardLine, 1.0f);
        const Rect in{sr.x + ui.s(14), sr.y + ui.s(7), sr.w - ui.s(28), sr.h - ui.s(14)};
        const float leftW = std::floor(in.w * 0.52f), gapW = ui.s(16);
        const std::string a = theo > 0 ? seconds(theo, false) : std::string("—"), b = seen > 0 ? seconds(seen, false) : std::string("—"),
                          c = now > 0 ? seconds(now, false) : std::string("—");
        char line[200];
        if (rec > 0)
            std::snprintf(line, sizeof line, "Plancher %s · meilleur %s · actuel %s · récupérable %s", a.c_str(), b.c_str(), c.c_str(), seconds(rec, false).c_str());
        else
            std::snprintf(line, sizeof line, "Plancher %s · meilleur %s · actuel %s", a.c_str(), b.c_str(), c.c_str());
        const Rect head{in.x, in.y, leftW, in.h * 0.55f};
        text(line, head, 13, th.text, FontFace::Bold);
        // 2.111.1: what the floor counts and ignores, under the pointer (in lines that fit the tooltip).
        if (ui.acceptsInput() && ui.usingPointer() && head.contains(ui.input().mousePos()) && charts::showTip(ui, rowTip_, {head.center().x, head.bottom()}, head))
            charts::tipParagraph(ui, rowTip_, kFloorTip);
        // The bar: from 0 to the largest of the three; the floor (violet), the best seen (green), now (gold).
        const int64_t top = std::max({theo, seen, now, int64_t(1)});
        const Rect bar{in.x, in.y + in.h * 0.66f, leftW, std::max(ui.s(6), in.h * 0.22f)};
        R.fillRoundedRect(bar, bar.h * 0.5f, Color{34, 44, 85, 255});
        auto at = [&](int64_t ms) { return bar.x + bar.w * static_cast<float>(ms) / static_cast<float>(top); };
        if (now > 0) R.fillRoundedRect({bar.x, bar.y, at(now) - bar.x, bar.h}, bar.h * 0.5f, kGold.withAlpha(150));
        if (seen > 0) R.fillRoundedRect({bar.x, bar.y, at(seen) - bar.x, bar.h}, bar.h * 0.5f, th.success.withAlpha(200));
        if (theo > 0) R.fillRoundedRect({bar.x, bar.y, at(theo) - bar.x, bar.h}, bar.h * 0.5f, kViolet);
        // The diagnostic: its chip, then its words in what is left.
        const std::string label = tasSectionDiagLabel(sec.diag.kind);
        float x = in.x + leftW + gapW;
        if (!label.empty() && x < in.right()) {
            const Color cc = sec.diag.kind == kTasDiagOptimal    ? th.success
                             : sec.diag.kind == kTasDiagDeviated ? th.danger
                             : sec.diag.kind == kTasDiagAbsorbed ? Color{232, 160, 64, 255}
                             : sec.diag.kind == kTasDiagExploring ? kCyan
                                                                  : th.textDim;
            const float cw = std::min(in.right() - x, ui.text().measure(label, FontFace::Bold, ui.s(12)).x + ui.s(16));
            const Rect chip{x, in.center().y - ui.s(11), cw, ui.s(22)};
            R.fillRoundedRect(chip, ui.s(11), cc.withAlpha(60));
            R.drawRoundedRect(chip, ui.s(11), cc, 1.0f);
            text(label, chip, 12, cc, FontFace::Bold, Align::Center);
            x += cw + ui.s(10);
            const std::string words = tasSectionDiagText(sec.diag);
            if (x + ui.s(40) < in.right()) paragraph(words, x, in.y + ui.s(1), in.right() - x, 12, th.textDim, 2);
        }
        y += stripH + ui.s(10);
    }
    // The map of the section (its toolbar, its layers), its anchor points in the time; the list at its right.
    const float gap = ui.s(10);
    const float sideW = std::clamp(r.w * 0.24f, ui.s(250), ui.s(420));
    const Rect card{r.x, y, r.w - sideW - gap, r.bottom() - y};
    const Rect side{card.right() + gap, y, sideW, r.bottom() - y};
    R.fillRoundedRect(card, ui.s(10), kCard);
    R.drawRoundedRect(card, ui.s(10), kCardLine, 1.0f);
    const float pad = ui.s(8);
    const Rect in{card.x + pad, card.y + pad, card.w - 2 * pad, card.h - 2 * pad};
    const float bh = ui.s(30);
    std::string why;
    const bool advise = canAdvise(row, &why);
    auto bw = [&](const std::string& l) { return ui.text().measure(l, FontFace::Bold, ui.s(15)).x + ui.s(26); };
    const std::string all = "Toute la section";
    const std::string frameL = framing_ != Framing::None && framingSection_ ? "Tracez le cadre" : "Encadrer et conseiller";
    float x = in.x;
    bool zoomIn = false, zoomOut = false, whole = false;
    if (button("sz_out", {x, in.y, ui.s(36), bh}, "−", true)) zoomOut = true;
    x += ui.s(42);
    if (button("sz_in", {x, in.y, ui.s(36), bh}, "+", true)) zoomIn = true;
    x += ui.s(42);
    if (button("sz_all", {x, in.y, bw(all), bh}, all, true)) whole = true;
    x += bw(all) + ui.s(6);
    if (button("sz_frame", {x, in.y, bw(frameL), bh}, frameL, advise, framing_ != Framing::None && framingSection_)) {
        if (framing_ == Framing::None) {
            framing_ = Framing::Armed;
            framingSection_ = true;
            const Rect vis = visibleWorld(secView_, layout_.map.empty() ? card : layout_.map);
            frameWorld_ = {secView_.cx - vis.w * 0.15f, secView_.cy - vis.h * 0.2f, vis.w * 0.3f, vis.h * 0.4f};
        } else {
            framing_ = Framing::None;
        }
    }
    x += bw(frameL) + ui.s(12);
    {
        // The layers at the right of the toolbar (as many as fit, from the right).
        const char* names[4] = {"Meilleure course", "Course de départ", "Points d'accroche et essais", "Essais en cours"};
        const Color sw[4] = {kGold, kStartRun, kGreen, workerColor(0)};
        float want = 0.0f;
        std::vector<float> ws;
        for (int c = 0; c < 4; ++c) {
            ws.push_back(ui.s(9) + ui.s(14) + ui.s(6) + ui.text().measure(names[c], FontFace::Body, ui.s(12.5f)).x + ui.s(10));
            want += ws.back() + ui.s(6);
        }
        float lx = std::max(x, in.right() - want + ui.s(6));
        for (int c = 0; c < 4; ++c) {
            const float w = layerChip("slayer" + std::to_string(c), lx, in.y + ui.s(1), bh - ui.s(2), names[c], sw[c], secLayers_[c], in.right());
            if (w <= 0.0f) break;
            lx += w + ui.s(6);
        }
    }
    const float tlH = std::clamp(in.h * 0.28f, ui.s(84), ui.s(150));
    const Rect mapR{in.x, in.y + bh + ui.s(8), in.w, std::max(ui.s(60), in.bottom() - tlH - ui.s(8) - (in.y + bh + ui.s(8)))};
    layout_.map = mapR;
    const Rect box = sectionBox(row, k);
    const bool ready = levelReady(row.local.levelId);
    if (ready && (secViewOf_ != k || !secView_.set || whole)) fitView(secView_, box, mapR), secViewOf_ = k;
    if (zoomIn || zoomOut) secView_.scale = std::clamp(secView_.scale * (zoomIn ? 1.3f : 1.0f / 1.3f), 0.02f, 4.0f);
    popRect_ = {};
    if (advice_.open && advice_.section) popRect_ = adviceRect(mapR);
    if (ready) mapInput("secmap", mapR, secView_, box, true);
    layout_.levelDrawn = drawLevel(row.local.levelId, mapR, secView_) || layout_.levelDrawn;
    if (!layout_.levelDrawn) text("Chargement de la carte…", {mapR.x, mapR.center().y - ui.s(12), mapR.w, ui.s(24)}, 15, th.textDim, FontFace::Body, Align::Center);
    drawOverlays(row, mapR, secView_, k);
    if (!ui.usingPointer() && ui.focused("secmap")) R.drawRoundedRect(mapR.expanded(ui.s(3)), ui.s(6), th.accent.withAlpha(160), std::max(1.0f, ui.s(1.5f)));
    // The anchor points of the section along its time: the height, the variations; the colour, the result; a ring, not searched yet.
    {
        const Rect tl{in.x, mapR.bottom() + ui.s(8), in.w, in.bottom() - mapR.bottom() - ui.s(8)};
        layout_.timeline = tl;
        text("POINTS D'ACCROCHE DE LA SECTION, DANS LE TEMPS", {tl.x + ui.s(4), tl.y, tl.w - ui.s(8), ui.s(17)}, 12, th.textDim, FontFace::Bold);
        text("hauteur : variations essayées · vert : rejoint la course plus tôt · gris : sans gain · cercle : pas encore cherché",
             {tl.x + ui.s(4), tl.y + ui.s(18), tl.w - ui.s(8), ui.s(16)}, 11.5f, th.textDim);
        const Rect plot{tl.x + ui.s(30), tl.y + ui.s(38), tl.w - ui.s(50), std::max(ui.s(20), tl.h - ui.s(38) - ui.s(20))};
        R.fillRect({tl.x, plot.y - ui.s(2), tl.w, plot.h + ui.s(20)}, Color{13, 20, 48, 200});
        const int64_t t0 = rt.splitAt(rt.bestSplits, k), t1 = hasBest ? t0 + rt.best[ks] : 0;
        if (p && t1 > t0) {
            auto X = [&](int64_t t) { return plot.x + plot.w * static_cast<float>(std::clamp<int64_t>(t - t0, 0, t1 - t0)) / static_cast<float>(t1 - t0); };
            R.drawLine({plot.x, plot.bottom()}, {plot.right(), plot.bottom()}, kCardLine, 1.0f);
            // The seconds of the clock (as many as their labels allow).
            const float lw = ui.text().measure("00 s", FontFace::Body, ui.s(11)).x + ui.s(14);
            int64_t step = 1000;
            while (static_cast<float>((t1 - t0) / step) * lw > plot.w && step < 600000) step *= step == 1000 ? 2 : step == 2000 ? 5 : 2;
            for (int64_t t = (t0 + step - 1) / step * step; t <= t1; t += step) {
                const float xx = X(t);
                R.drawLine({xx, plot.bottom()}, {xx, plot.bottom() + ui.s(4)}, kCardLine, 1.0f);
                const std::string l = std::to_string(t / 1000) + " s";
                const float w = ui.text().measure(l, FontFace::Body, ui.s(11)).x + ui.s(4);
                const float left = std::clamp(xx - w * 0.5f, tl.x, tl.right() - w);
                text(l, {left, plot.bottom() + ui.s(5), w, ui.s(14)}, 11, th.textDim, FontFace::Body, Align::Center);
            }
            int64_t maxTried = 1;
            for (const TasSpot& s : p->spots)
                if (s.section == k && s.searched) maxTried = std::max(maxTried, s.tried);
            for (const TasSpot& s : p->spots) {
                if (s.section != k) continue;
                const float xx = X(s.clockMs);
                if (!s.searched) {
                    R.drawRing({xx, plot.bottom() - ui.s(8)}, ui.s(3), std::max(1.0f, ui.s(1.2f)), th.text.withAlpha(150));
                } else {
                    const float h = ui.s(8) + (plot.h - ui.s(10)) * std::sqrt(static_cast<float>(s.tried) / static_cast<float>(maxTried));
                    const Color c = s.lead >= 36 ? kGreen : s.lead > 0 ? kPale.withAlpha(190) : kGrey.withAlpha(150);
                    R.fillRect({xx - ui.s(2), plot.bottom() - ui.s(2) - h, ui.s(4), h}, c);
                }
                ++layout_.timelineBars;
            }
        } else {
            text(p ? "Pas de meilleure course connue pour cette section." : "Les points d'accroche se comptent pendant un entraînement de cette paire.",
                 {plot.x, plot.center().y - ui.s(9), plot.w, ui.s(18)}, 13, th.textDim, FontFace::Body, Align::Center);
        }
    }
    // The list: the best tries of the section (a click centres the map), a « Piste », the essayeurs here.
    R.fillRoundedRect(side, ui.s(10), kCard);
    R.drawRoundedRect(side, ui.s(10), kCardLine, 1.0f);
    layout_.side = side;
    const Rect sin{side.x + ui.s(12), side.y + ui.s(10), side.w - ui.s(24), side.h - ui.s(20)};
    float sy = sin.y;
    auto title = [&](const std::string& t) {
        text(t, {sin.x, sy, sin.w, ui.s(17)}, 12, th.textDim, FontFace::Bold);
        sy += ui.s(19);
        R.fillRect({sin.x, sy, sin.w, 1.0f}, kCardLine);
        sy += ui.s(4);
    };
    title("MEILLEURS ESSAIS DE LA SECTION");
    std::vector<const TasAnchor*> tries;
    if (p)
        for (const TasAnchor& a : p->anchors)
            if (a.current && a.section == k && a.lead > 0) tries.push_back(&a);
    std::stable_sort(tries.begin(), tries.end(), [](const TasAnchor* a, const TasAnchor* b) { return a->lead > b->lead; });
    for (size_t i = 0; i < tries.size() && i < 4; ++i) {
        const TasAnchor& a = *tries[i];
        if (sy + ui.s(64) > sin.bottom() - ui.s(70)) break;
        const float top = sy;
        const std::string head = std::to_string(i + 1) + ". " + seconds(a.clockMs, false) + " · " + atX(a.x);
        const std::string gain = seconds(-static_cast<int64_t>(std::llround(a.lead * 1000.0 / 120.0)), false);
        const float gw = std::min(sin.w * 0.4f, ui.text().measure(gain, FontFace::Body, ui.s(12.5f)).x + ui.s(4));
        text(head, {sin.x, sy, sin.w - gw - ui.s(6), ui.s(18)}, 13, th.text, FontFace::Bold);
        text(gain, {sin.right() - gw, sy, gw, ui.s(18)}, 12.5f, th.success, FontFace::Body, Align::Right);
        sy += ui.s(19);
        sy += paragraph(tasManeuverText(a.best), sin.x, sy, sin.w, 12, th.textDim, 2);
        const std::string tried = countText(a.tried) + (a.tried > 1 ? " variations" : " variation");
        const std::string state = a.gainMs > 0         ? "course plus rapide trouvée"
                                  : a.leadThrough > 0 ? "avance gardée jusqu'au CP" + std::to_string(a.leadThrough)
                                                      : std::string("ne tient pas jusqu'à l'arrivée");
        const float pw = std::min(sin.w * 0.62f, ui.text().measure(state, FontFace::Body, ui.s(11)).x + ui.s(16));
        text(tried, {sin.x, sy + ui.s(2), sin.w - pw - ui.s(6), ui.s(17)}, 12, th.textDim);
        const Rect pill{sin.right() - pw, sy + ui.s(1), pw, ui.s(18)};
        R.drawRoundedRect(pill, ui.s(9), a.gainMs > 0 ? th.success.withAlpha(180) : kCardLine, 1.0f);
        text(state, {pill.x + ui.s(8), pill.y, pill.w - ui.s(16), pill.h}, 11, a.gainMs > 0 ? th.success : kCyan, FontFace::Body, Align::Center);
        sy += ui.s(22);
        // A click (Entrée / A when focused): the map of the section centred on it.
        const Rect item{sin.x - ui.s(4), top - ui.s(2), sin.w + ui.s(8), sy - top};
        bool hover = false;
        if (ui.hotspot("try" + std::to_string(i), item, &hover) && !advice_.open) {
            secView_.scale = std::max(secView_.scale, 1.1f);
            secView_.cx = static_cast<float>(a.x);
            secView_.cy = static_cast<float>(a.y);
        }
        if (hover || (ui.focused("try" + std::to_string(i)) && !ui.usingPointer())) R.drawRoundedRect(item, ui.s(6), th.accent.withAlpha(140), 1.0f);
        sy += ui.s(6);
        ++layout_.bestTries;
    }
    if (tries.empty()) {
        const std::string none = p ? "Pas encore d'essai qui rejoigne la meilleure course plus tôt dans cette section : les essayeurs ne l'ont pas encore cherchée depuis le " +
                                         (rt.bestMs > 0 ? formatRunTime(rt.bestMs) : std::string("départ")) + "."
                                   : std::string("Les essais de la section s'affichent pendant un entraînement de cette paire.");
        sy += paragraph(none, sin.x, sy, sin.w, 12, th.textDim, 4) + ui.s(6);
    }
    // « Piste »: the start run was faster here; the tool's splice takes its frames from this section (an advice).
    const bool slower = hasBest && hasStart && rt.best[ks] > rt.start[ks];
    const bool canSplice = advise && p && p->seedMs > 0;
    if (slower && canSplice && sy + ui.s(110) < sin.bottom()) {
        const float top = sy;
        const Rect inner{sin.x + ui.s(10), sy + ui.s(8), sin.w - ui.s(20), 0.0f};
        float py = inner.y;
        text("Piste", {inner.x, py, inner.w, ui.s(18)}, 13, th.text, FontFace::Bold);
        py += ui.s(20);
        const std::string from = k == 0 ? std::string("DÉPART") : "CP" + std::to_string(k);
        char b[300];
        std::snprintf(b, sizeof b, "La course de départ passe cette section %s plus vite (%s contre %s). L'IA peut tenter un raccord : reprendre ses images à partir de %s.",
                      seconds(rt.best[ks] - rt.start[ks], false).c_str(), seconds(rt.start[ks], false).c_str(), seconds(rt.best[ks], false).c_str(), from.c_str());
        py += paragraph(b, inner.x, py, inner.w, 12, th.textDim, 4) + ui.s(6);
        const std::string bl = "Conseiller : raccorder la course de départ ici";
        const float blw = std::min(inner.w, ui.text().measure(bl, FontFace::Bold, ui.s(15)).x + ui.s(26));
        if (button("splice", {inner.x, py, blw, ui.s(32)}, bl, true)) {
            openAdvice(sectionBox(row, k), "raccorde la course de départ dans cette section");
            advice_.section = true;
            advice_.focusText = false;
        }
        py += ui.s(32);
        const Rect boxR{sin.x, top, sin.w, py + ui.s(10) - top};
        R.drawRoundedRect(boxR, ui.s(8), Color{44, 61, 110, 255}, 1.0f);
        sy = boxR.bottom() + ui.s(10);
    }
    // 2.106: « Concentrer les essayeurs ici » (an advice: the next round's window starts at this section), and the
    // advice of this section with where each one stands, read back from the training.
    if (sy + ui.s(44) < sin.bottom()) {
        const std::string fl = "Concentrer les essayeurs ici";
        const float flw = std::min(sin.w, ui.text().measure(fl, FontFace::Bold, ui.s(14)).x + ui.s(26));
        const Rect fb{sin.x, sy, flw, ui.s(30)};
        layout_.focusButton = fb;
        std::string why;
        const bool can = canAdvise(row, &why);
        if (!can && ui.acceptsInput() && ui.usingPointer() && fb.contains(ui.input().mousePos()) && charts::showTip(ui, rowTip_, {fb.center().x, fb.y}, fb))
            rowTip_.title = why;
        if (button("focus_here", fb, fl, can)) {
            TasAdvice f;
            f.kind = TasAdvice::Kind::Focus;
            f.section = k + 1;
            const Rect box = sectionBox(row, k);
            f.x0 = box.x, f.y0 = box.y, f.x1 = box.right(), f.y1 = box.bottom();
            f.text = "Concentrer les essayeurs ici";
            std::string bad;
            if (g_.tasTraining.sendAdvice({row.local.levelId, row.local.category}, f, &bad))
                say_("Demande envoyée : les essayeurs se concentrent sur cette section au tour suivant.", false);
            else
                say_(bad, true);
        }
        sy += ui.s(36);
    }
    {
        std::vector<TasAdvice> here;
        for (const TasAdvice& a : adviceSent(row))
            if (a.section == k + 1 && a.kind != TasAdvice::Kind::Forget && a.kind != TasAdvice::Kind::Retry) here.push_back(a);
        if (!here.empty() && sy + ui.s(40) < sin.bottom()) {
            title("CONSEILS ICI");
            for (auto it = here.rbegin(); it != here.rend() && sy + ui.s(36) < sin.bottom(); ++it) {
                const TasAdviceState* st = nullptr;
                if (p)
                    for (const TasAdviceState& x : p->advice)
                        if (x.id == it->id) st = &x;
                int tone = 0;
                const std::string live = adviceLive(*it, st, adviceUnread(row, it->id, st), &tone);
                char head[32];
                std::snprintf(head, sizeof head, "Conseil %d", it->id);
                text(head, {sin.x, sy, sin.w, ui.s(18)}, 12.5f, th.text, FontFace::Bold);
                sy += ui.s(18);
                sy += paragraph(live, sin.x, sy, sin.w, 11.5f, tone > 0 ? th.success : tone < 0 ? th.warm : kCyan, 2) + ui.s(4);
                ++layout_.adviceStatus;
            }
        }
    }
    if (sy + ui.s(40) < sin.bottom()) {
        title("EN CE MOMENT");
        int here = 0;
        if (p)
            for (size_t i = 0; i < p->workers.size(); ++i) {
                const TasWorker& w = p->workers[i];
                if (!workerIn(*p, w, k)) continue;  // (2.113: where it is now, as the badge counts)
                if (sy + ui.s(22) > sin.bottom() - ui.s(20)) break;
                R.fillRoundedRect({sin.x, sy + ui.s(5), ui.s(10), ui.s(10)}, ui.s(3), workerColor(i));
                const std::string count = countText(w.attempts) + (w.attempts > 1 ? " essais" : " essai");
                const float cw = std::min(sin.w * 0.45f, ui.text().measure(count, FontFace::Body, ui.s(12.5f)).x + ui.s(4));
                text("Essayeur " + std::to_string(i + 1), {sin.x + ui.s(16), sy, sin.w - ui.s(16) - cw - ui.s(6), ui.s(20)}, 13, th.text, FontFace::Bold);
                text(count, {sin.right() - cw, sy, cw, ui.s(20)}, 12.5f, th.textDim, FontFace::Body, Align::Right);
                sy += ui.s(24);
                ++here;
            }
        if (here == 0) sy += paragraph("Aucun essayeur sur cette section.", sin.x, sy, sin.w, 12, th.textDim, 2);
        sy += ui.s(6);
    }
    if (!tries.empty() && sy + ui.s(18) < sin.bottom()) paragraph("Clique un essai pour le centrer sur la carte de la section.", sin.x, sy, sin.w, 11.5f, th.textDim, 2);
    if (advice_.open && advice_.section) drawAdvicePopover(row, mapR);
}

}  // namespace cosmic
