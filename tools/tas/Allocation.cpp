#include "tools/tas/Allocation.h"

#include <algorithm>
#include <cmath>

namespace cosmic::tas {

SectionAllocator::SectionAllocator(int sections) {
    const size_t n = static_cast<size_t>(std::max(0, sections));
    cpu_.assign(n, 0.0);
    gain_.assign(n, 0.0);
    recentCpu_.assign(n, 0.0);
    recentGain_.assign(n, 0.0);
    gap_.assign(n, 0.0);
    pulls_.assign(n, 0);
}

void SectionAllocator::record(int s, double cpuSeconds, double gainMs) {
    if (s < 0 || s >= sections()) return;
    const auto k = static_cast<size_t>(s);
    cpu_[k] += std::max(0.0, cpuSeconds);
    gain_[k] += std::max(0.0, gainMs);
    recentCpu_[k] += std::max(0.0, cpuSeconds);
    recentGain_[k] += std::max(0.0, gainMs);
    ++pulls_[k];
}

void SectionAllocator::nextRound() {
    for (size_t k = 0; k < cpu_.size(); ++k) recentCpu_[k] *= kDiscount, recentGain_[k] *= kDiscount;
    ++rounds_;
}

void SectionAllocator::setGaps(const std::vector<double>& gaps) {
    for (size_t k = 0; k < gap_.size(); ++k) gap_[k] = k < gaps.size() ? std::max(0.0, gaps[k]) : 0.0;
}

double SectionAllocator::score(int s) const {
    if (s < 0 || s >= sections()) return 0.0;
    // The rate of gain (ms per CPU-minute, a prior of 1 ms per minute), relative to the best section's.
    auto rate = [&](size_t k) { return (recentGain_[k] + 1.0) / (recentCpu_[k] / 60.0 + 1.0); };
    double top = 0.0, gapTop = 0.0;
    int total = 0;
    for (size_t k = 0; k < cpu_.size(); ++k) top = std::max(top, rate(k)), gapTop = std::max(gapTop, gap_[k]), total += pulls_[k];
    const auto k = static_cast<size_t>(s);
    const double r = top > 0.0 ? rate(k) / top : 0.0;
    const double explore = kExplore * std::sqrt(std::log(static_cast<double>(total) + 2.0) / (static_cast<double>(pulls_[k]) + 1.0));
    const double gap = gapTop > 0.0 ? kGapWeight * gap_[k] / gapTop : 0.0;
    return r + explore + gap;
}

int SectionAllocator::pick(int except) const {
    int out = -1;
    double best = -1.0;
    for (int s = 0; s < sections(); ++s)
        if (s != except && score(s) > best + 1e-12) best = score(s), out = s;
    return out;
}

SectionAllocator::Plan SectionAllocator::plan(int front, int trainers) const {
    Plan p;
    p.front = std::clamp(front, 0, std::max(0, sections() - 1));
    p.frontTrainers = std::max(1, trainers);
    if (trainers <= 1 || sections() <= 1) return p;
    const int other = pick(p.front);
    if (other < 0) return p;
    const double best = score(other);
    const double mine = score(p.front);
    const double f = std::max(kFrontFloor, mine / std::max(1e-9, mine + best));
    p.frontTrainers = std::clamp(static_cast<int>(std::lround(static_cast<double>(trainers) * f)), 1, trainers);
    if (p.frontTrainers < trainers) {
        p.other = other;
        p.otherTrainers = trainers - p.frontTrainers;
    }
    return p;
}

std::vector<double> SectionAllocator::shares() const {
    double total = 0.0;
    for (double c : cpu_) total += c;
    std::vector<double> out(cpu_.size(), 0.0);
    if (total <= 0.0) return out;
    for (size_t k = 0; k < cpu_.size(); ++k) out[k] = cpu_[k] / total;
    return out;
}

}  // namespace cosmic::tas
