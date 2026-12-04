#include "tools/tas/Director.h"

#include <algorithm>
#include <cmath>

#include "tools/tas/Advice.h"
#include "tools/tas/Portfolio.h"

namespace cosmic::tas {

Director::Director(Portfolio& portfolio, int threads) : P_(portfolio), threads_(std::max(1, threads)) {
    workers_.resize(static_cast<size_t>(threads_));
}

Director::Plan Director::decide(float bestClock, int first, int last) {
    Plan plan;
    // 2.104: an advice of the administrator waits: one core for it, first, the others planned as usual.
    const int adv = P_.bandit().find(Portfolio::kAdvice);
    const bool advising = advice && adv >= 0 && P_.allowed(adv) && advice->wantsCore();
    if (advising) plan.parts.push_back({adv, 1});
    const int T = threads_ - (advising ? 1 : 0) - lent_;  // (2.111: those lent to another section this round)
    const int traj = P_.bandit().find(Portfolio::kTrajectory);
    const int expl = P_.bandit().find(Portfolio::kExplore);
    const int refine = P_.bandit().find(Portfolio::kRefine);
    const bool trajOk = traj >= 0 && P_.allowed(traj);
    const bool explOk = expl >= 0 && P_.allowed(expl);
    const bool refineOk = refine >= 0 && P_.allowed(refine);
    // The trajectories have places left unless they searched every one of this very best run.
    const bool trajLeft = trajOk && !(trajectoryDoneAt_ > 0.0f && std::abs(trajectoryDoneAt_ - bestClock) < 1.0e-6f);
    const bool gained = lastRefined_ > 0.0f && bestClock + 1.0e-6f < lastRefined_;
    std::string reason;
    std::vector<double> n;
    if (lastRefined_ < 0.0f) lastRefined_ = bestClock;
    if (T <= 0) {
        // One core, given to the advice.
        reason = "plan_advice";
        n = {1.0};
    } else if (gained && refineOk) {
        // A faster run: refined once on every core (its neighbours often polish it further).
        plan.parts.push_back({refine, T});
        lastRefined_ = bestClock;
        reason = "plan_after_gain";
        n = {static_cast<double>(T)};
    } else if (trajLeft) {
        // Places of the best run not searched yet: the trajectories take the cores, but one for the
        // exploration (the routes nothing points to).
        if (T >= 2 && explOk) {
            plan.parts.push_back({traj, T - 1});
            plan.parts.push_back({expl, 1});
        } else {
            plan.parts.push_back({traj, T});
        }
        reason = "plan_places_left";
        n = {static_cast<double>(T >= 2 && explOk ? T - 1 : T), T >= 2 && explOk ? 1.0 : 0.0};
    } else {
        // Otherwise the strategy that gained the most for its time lately (the bandit), the
        // exploration keeping a core when the other one can share.
        const int a = P_.pick(false, bestClock);
        if (a < 0 && plan.parts.empty()) return plan;
        if (a >= 0) {
            const std::string& id = P_.id(a);
            const bool shares = id == Portfolio::kTiming || id == Portfolio::kTrajectory;
            const bool split = shares && T >= 2 && explOk && a != expl;
            if (split) {
                plan.parts.push_back({a, T - 1});
                plan.parts.push_back({expl, 1});
            } else {
                plan.parts.push_back({a, T});
            }
            reason = "plan_bandit";
            n = {100.0 * P_.bandit().share(a), static_cast<double>(split ? T - 1 : T)};
        } else {
            reason = "plan_advice";
            n = {1.0};
        }
    }
    std::string desc;
    for (const Part& p : plan.parts) desc += (desc.empty() ? "" : ",") + P_.id(p.arm) + ":" + std::to_string(p.threads);
    {
        std::lock_guard<std::mutex> l(m_);
        int w = 0;
        for (const Part& p : plan.parts)
            for (int k = 0; k < p.threads && w < threads_; ++k, ++w) {
                WorkerState& ws = workers_[static_cast<size_t>(w)];
                if (ws.arm != P_.id(p.arm)) ws.live = false;  // (what it played was another strategy's)
                ws.arm = P_.id(p.arm);
                ws.first = first;
                ws.last = last;
                if (p.arm == adv && advice)
                    if (const auto a = advice->current(); a && a->section > 0) ws.first = ws.last = a->section - 1;
            }
    }
    ++decisions_;
    if (desc != lastPlan_ || reason == "plan_after_gain") {
        lastPlan_ = desc;
        n.push_back(static_cast<double>(first + 1));
        n.push_back(static_cast<double>(last < 0 ? -1 : last + 1));
        think(Thought{"decide", reason, n, desc});
    }
    return plan;
}

void Director::setThreads(int n) {
    std::lock_guard<std::mutex> l(m_);
    threads_ = std::max(1, n);
    workers_.resize(static_cast<size_t>(threads_));
}

void Director::done(const Part& part, float before, float after, double seconds) {
    P_.record(part.arm, seconds * part.threads, before, after);
}

void Director::trajectoriesExhausted(float bestClock) {
    if (std::abs(trajectoryDoneAt_ - bestClock) < 1.0e-6f) return;
    trajectoryDoneAt_ = bestClock;
    think(Thought{"observe", "places_done", {static_cast<double>(bestClock)}, {}});
}

void Director::counted(int firstWorker, int count, int64_t n) {
    std::lock_guard<std::mutex> l(m_);
    if (count <= 0 || firstWorker < 0) return;
    const int64_t each = n / count;
    int64_t rest = n - each * count;
    for (int k = 0; k < count; ++k) {
        const size_t w = static_cast<size_t>(firstWorker + k);
        if (w >= workers_.size()) break;
        workers_[w].attempts += each + (rest > 0 ? 1 : 0);
        if (rest > 0) --rest;
    }
}

void Director::think(const Thought& t) {
    std::function<void(const Thought&)> s;
    {
        std::lock_guard<std::mutex> l(m_);
        s = sink;
    }
    if (s) s(t);
}

void Director::live(int worker, const LiveTry& t) {
    std::lock_guard<std::mutex> l(m_);
    if (worker < 0 || static_cast<size_t>(worker) >= workers_.size()) return;
    workers_[static_cast<size_t>(worker)].live = true;
    workers_[static_cast<size_t>(worker)].now = t;
}

std::vector<WorkerState> Director::workers() const {
    std::lock_guard<std::mutex> l(m_);
    return workers_;
}

void Director::lend(int n, int section) {
    std::lock_guard<std::mutex> l(m_);
    lent_ = std::clamp(n, 0, std::max(0, threads_ - 1));
    lentSection_ = section;
    // 2.111: the essayeurs lent to another section this round are shown on it (the last ones; the search there says
    // more as it goes: stage, live).
    for (int k = 0; k < lent_ && k < static_cast<int>(workers_.size()); ++k) {
        WorkerState& w = workers_[workers_.size() - 1 - static_cast<size_t>(k)];
        w.arm = "beam";
        w.first = w.last = lentSection_;
        w.live = false;
    }
}

void Director::stage(int firstWorker, int count, const std::string& arm, int section) {
    std::lock_guard<std::mutex> l(m_);
    for (int k = 0; k < count; ++k) {
        const int i = firstWorker + k;
        if (i < 0 || i >= static_cast<int>(workers_.size())) continue;
        WorkerState& w = workers_[static_cast<size_t>(i)];
        if (w.arm != arm || w.first != std::max(0, section)) w.live = false;  // (what it played was elsewhere)
        w.arm = arm;
        w.first = std::max(0, section);
        w.last = section < 0 ? -1 : section;
    }
}

}  // namespace cosmic::tas
