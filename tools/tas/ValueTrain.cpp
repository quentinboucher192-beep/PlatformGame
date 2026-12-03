#include "tools/tas/ValueTrain.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <unordered_set>

#include "engine/core/FileUtil.h"
#include "game/content/ContentDatabase.h"
#include "game/levels/LevelData.h"
#include "game/online/LevelFingerprint.h"
#include "game/tas/TasCurve.h"
#include "tools/tas/Course.h"
#include "tools/tas/Features.h"
#include "tools/tas/Output.h"
#include "tools/tas/Search.h"
#include "tools/tas/Sim.h"
#include "tools/tas/ValueGuide.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__linux__)
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace cosmic::tas {

namespace {

using Clock = std::chrono::steady_clock;
constexpr uint32_t kModelMagic = 0x4D565643u;  // "CVVM"
constexpr uint32_t kModelFormat = 1;
constexpr size_t kMinTrainRows = 400;  // fewer situations: no training yet

/// The learner's thread at the lowest priority: it takes only what the search leaves.
void lowestPriority() {
#if defined(_WIN32)
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_IDLE);
#elif defined(__linux__)
    setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), 19);
#endif
}

double seconds(Clock::time_point since) { return std::chrono::duration<double>(Clock::now() - since).count(); }

ValueError errorOf(std::vector<double>& abs, double signedSum) {
    ValueError e;
    e.n = abs.size();
    if (abs.empty()) return e;
    double s = 0.0;
    for (double a : abs) s += a;
    e.maeMs = s / static_cast<double>(abs.size());
    e.biasMs = signedSum / static_cast<double>(abs.size());
    const size_t k = std::min(abs.size() - 1, static_cast<size_t>(std::ceil(0.9 * static_cast<double>(abs.size()))) - 1);
    std::nth_element(abs.begin(), abs.begin() + static_cast<std::ptrdiff_t>(k), abs.end());
    e.p90Ms = abs[k];
    return e;
}

bool writeAtomic(const fs::path& file, const std::vector<uint8_t>& bytes) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    const fs::path tmp = file.string() + ".tmp";
    if (!FileUtil::writeBinary(tmp, bytes)) return false;
    fs::rename(tmp, file, ec);
    if (ec) {
        fs::remove(file, ec);
        fs::rename(tmp, file, ec);
    }
    return !ec;
}

}  // namespace

ValueError valueError(const Mlp& net, const ValueDataset& data, const std::vector<uint32_t>& rows) {
    std::vector<double> abs;
    abs.reserve(rows.size());
    double signedSum = 0.0;
    for (uint32_t r : rows) {
        const double d = (static_cast<double>(net.predict(data.x(r))) - data.y(r)) * 1000.0;
        abs.push_back(std::abs(d));
        signedSum += d;
    }
    return errorOf(abs, signedSum);
}

ValueError valueError(const Mlp& net, const std::vector<float>& x, const std::vector<float>& y) {
    std::vector<double> abs;
    double signedSum = 0.0;
    const size_t dim = static_cast<size_t>(std::max(1, net.inputs()));
    for (size_t i = 0; i < y.size() && (i + 1) * dim <= x.size(); ++i) {
        const double d = (static_cast<double>(net.predict(x.data() + i * dim)) - y[i]) * 1000.0;
        abs.push_back(std::abs(d));
        signedSum += d;
    }
    return errorOf(abs, signedSum);
}

ValueReport trainValue(Mlp& net, const ValueDataset& data, const ValueTrainOptions& o, const std::function<void(int, float)>& onEpoch) {
    ValueReport r;
    const auto t0 = Clock::now();
    std::vector<uint32_t> train = data.rows(false);
    const std::vector<uint32_t> val = data.rows(true);
    r.samples = data.size();
    r.trainRows = train.size();
    r.validationRows = val.size();
    r.runs = data.runs();
    if (train.empty()) return r;
    // A new network when there is none, of another shape, or when its data has grown fourfold since its scales were
    // fitted (the first ones, on a few situations of the first sections, would not fit the level): trained longer.
    int epochs = o.epochs;
    if (net.empty() || net.inputs() != data.dim() || train.size() >= kRefitGrowth * std::max<uint64_t>(1, net.fittedOn())) {
        net = Mlp(data.dim(), o.hidden, o.seed);
        net.fitScales(data.x(), data.y(), train);
        epochs = std::max(epochs, o.newEpochs);
        r.made = true;
    }
    // The batches' order: from the seed and the steps already taken (the same data and network, the same order).
    ValueRng rng(o.seed * 0x9E3779B97F4A7C15ull + static_cast<uint64_t>(net.steps()) + 1u);
    const size_t batch = std::max<size_t>(1, o.batch);
    AdamOptions adam = o.adam;
    adam.quantile = std::clamp(o.quantile, 0.05f, 0.95f);
    for (int e = 0; e < epochs; ++e) {
        for (size_t i = train.size(); i > 1; --i) std::swap(train[i - 1], train[static_cast<size_t>(rng.below(i))]);
        double loss = 0.0;
        size_t batches = 0;
        bool stopped = false;
        for (size_t at = 0; at < train.size(); at += batch) {
            if (o.stop && o.stop->load()) {
                stopped = true;
                break;
            }
            loss += net.step(data.x(), data.y(), data.w(), train.data() + at, std::min(batch, train.size() - at), adam);
            ++batches;
        }
        r.loss = batches > 0 ? static_cast<float>(loss / static_cast<double>(batches)) : 0.0f;
        if (stopped) break;
        ++r.epochs;
        if (onEpoch) onEpoch(r.epochs, r.loss);
        if (seconds(t0) > o.maxSeconds) break;
    }
    r.validation = valueError(net, data, val);
    r.seconds = seconds(t0);
    return r;
}

// ------------------------------------------------------------------ the system

ValueSystem::ValueSystem(const Setup& s) : setup_(s), data_(kFeatureCount, ValueDataset::kCapacity, s.seed) {
    course_ = std::make_unique<Course>(*s.level, *s.content, s.category);
    sim_ = std::make_unique<Sim>(*s.content, *s.level, *course_, s.category);
    fx_ = std::make_unique<ValueFeatures>(*course_, sim_->world());
    guide_ = std::make_unique<ValueGuide>(*course_, *fx_, sim_->world());
}

ValueSystem::~ValueSystem() {
    if (learning()) stop();
}

fs::path ValueSystem::modelFileFor(const fs::path& dir, const std::string& level, RunCategory c) { return dir / (level + "." + categoryId(c) + ".cvnet"); }
fs::path ValueSystem::dataFileFor(const fs::path& dir, const std::string& level, RunCategory c) { return dir / (level + "." + categoryId(c) + ".cvdata"); }

ValueKey ValueSystem::key() const {
    ValueKey k;
    k.level = setup_.levelId;
    k.levelHash = setup_.levelHash;
    k.category = categoryId(setup_.category);
    k.simVersion = kSimulationVersion;
    k.featureVersion = kFeatureVersion;
    return k;
}

void ValueSystem::say(const std::string& line) const {
    if (setup_.log) setup_.log(line);
}

void ValueSystem::load() {
    std::lock_guard<std::mutex> w(work_);
    const ValueKey k = key();
    std::string said;
    if (auto bytes = FileUtil::readBinary(modelFile())) {
        ByteReader r(bytes->data(), bytes->size());
        bool ok = r.u32() == kModelMagic && r.u32() == kModelFormat && k.matches(r);
        Status st;
        st.samples = r.i64();
        st.maeMs = r.i64();
        st.p90Ms = r.i64();
        st.trainedAt = r.str(64);
        const uint32_t len = r.u32();
        ok = ok && r.ok && r.need(len);
        std::optional<Mlp> m = ok ? Mlp::decode(bytes->data() + r.at, len) : std::nullopt;
        if (m && m->inputs() == kFeatureCount) {
            net_ = std::move(*m);
            guide_->setModel(std::make_shared<const Mlp>(net_));
            std::lock_guard<std::mutex> l(m_);
            status_ = st;
            said = "réseau lu (" + std::to_string(net_.parameters()) + " poids)";
        } else {
            said = "réseau d'une autre version du niveau, de la simulation ou des mesures : laissé de côté";
        }
    }
    if (auto bytes = FileUtil::readBinary(dataFile())) {
        if (auto d = ValueDataset::decode(*bytes, k)) {
            data_ = std::move(*d);
            said += std::string(said.empty() ? "" : ", ") + std::to_string(data_.size()) + " situations lues";
            std::lock_guard<std::mutex> l(m_);
            status_.samples = static_cast<int64_t>(data_.size());
        } else {
            said += std::string(said.empty() ? "" : ", ") + "données d'une autre version : laissées de côté";
        }
    }
    if (!said.empty()) say("Réseau du TAS : " + said);
}

bool ValueSystem::save() {
    std::lock_guard<std::mutex> w(work_);
    const ValueKey k = key();
    bool ok = writeAtomic(dataFile(), data_.encode(k));
    if (!net_.empty()) {
        Status st = status();
        ByteWriter b;
        b.u32(kModelMagic);
        b.u32(kModelFormat);
        k.write(b);
        b.i64(st.samples);
        b.i64(st.maeMs);
        b.i64(st.p90Ms);
        b.str(st.trainedAt);
        const std::vector<uint8_t> blob = net_.encode();
        b.u32(static_cast<uint32_t>(blob.size()));
        b.out.insert(b.out.end(), blob.begin(), blob.end());
        ok = writeAtomic(modelFile(), b.out) && ok;
    }
    return ok;
}

void ValueSystem::forgetNetwork() {
    std::lock_guard<std::mutex> w(work_);
    net_ = Mlp();
}

void ValueSystem::reset() {
    std::lock_guard<std::mutex> w(work_);
    net_ = Mlp();
    data_ = ValueDataset(kFeatureCount, ValueDataset::kCapacity, setup_.seed);
    guide_->setModel(nullptr);
    std::lock_guard<std::mutex> l(m_);
    status_ = Status{};
}

std::shared_ptr<const Mlp> ValueSystem::model() const { return guide_->model(); }

std::string ValueSystem::summary() const {
    const Status st = status();
    const int64_t n = guide_->annotated.load(), ns = guide_->nanos.load();
    char error[96];
    if (st.trainedAt.empty()) std::snprintf(error, sizeof error, "pas encore entraîné");
    else if (st.maeMs <= 0) std::snprintf(error, sizeof error, "erreur pas encore mesurée");
    else std::snprintf(error, sizeof error, "erreur %lld ms (p90 %lld ms)", static_cast<long long>(st.maeMs), static_cast<long long>(st.p90Ms));
    char line[300];
    std::snprintf(line, sizeof line, "Réseau du TAS : %lld situations, %s ; %lld états estimés pour la recherche (%.1f μs chacun)", static_cast<long long>(st.samples), error,
                  static_cast<long long>(n), n > 0 ? static_cast<double>(ns) / static_cast<double>(n) / 1000.0 : 0.0);
    return line;
}

ValueSystem::Status ValueSystem::status() const {
    std::lock_guard<std::mutex> l(m_);
    return status_;
}

void ValueSystem::offerWhole(const std::vector<InputFrame>& run, float weight) {
    if (run.empty()) return;
    std::lock_guard<std::mutex> l(m_);
    // (a whole run is never dropped for an arrival: the oldest arrival goes first)
    if (queue_.size() >= kQueue) {
        auto it = std::find_if(queue_.begin(), queue_.end(), [](const Job& j) { return !j.whole; });
        queue_.erase(it != queue_.end() ? it : queue_.begin());
    }
    queue_.push_back(Job{run, -1.0f, weight, true});
    cv_.notify_all();
}

void ValueSystem::offerPartial(const std::vector<InputFrame>& run, float finish, float weight) {
    if (run.empty() || !(finish > 0.0f) || finish > 3600.0f) return;
    std::lock_guard<std::mutex> l(m_);
    if (queue_.size() >= kQueue) {
        auto it = std::find_if(queue_.begin(), queue_.end(), [](const Job& j) { return !j.whole; });
        if (it == queue_.end()) return;
        queue_.erase(it);
    }
    queue_.push_back(Job{run, finish, weight, false});
    cv_.notify_all();
}

void ValueSystem::setBest(const std::vector<InputFrame>& best) {
    std::lock_guard<std::mutex> l(m_);
    best_ = best;
}

size_t ValueSystem::play(const Job& j) {
    CollectOptions o;
    o.weight = j.weight;
    o.jitter = jitter_++;
    if (!j.whole) {
        std::vector<InputFrame> best;
        {
            std::lock_guard<std::mutex> l(m_);
            best = best_;
        }
        // (its situations from a little before it leaves the best run: before, they are the best run's own)
        const size_t d = divergence(j.run, best);
        o.from = d > 60 ? d - 60 : 0;
        o.finish = j.finish;
    }
    const int added = collectRun(*sim_, *fx_, j.run, o, data_);
    std::lock_guard<std::mutex> l(m_);
    status_.samples = static_cast<int64_t>(data_.size());
    return static_cast<size_t>(std::max(0, added));
}

size_t ValueSystem::ingest() {
    std::deque<Job> jobs;
    {
        std::lock_guard<std::mutex> l(m_);
        jobs.swap(queue_);
    }
    std::lock_guard<std::mutex> w(work_);
    size_t added = 0;
    for (const Job& j : jobs) added += play(j);
    return added;
}

ValueReport ValueSystem::train(const ValueTrainOptions& o, const std::function<void(int, float)>& onEpoch) {
    std::lock_guard<std::mutex> w(work_);
    if (data_.rows(false).size() < kMinTrainRows) {
        ValueReport r;
        r.samples = data_.size();
        return r;
    }
    ValueReport r = trainValue(net_, data_, o, onEpoch);
    if (r.epochs <= 0 || net_.empty()) return r;
    guide_->setModel(std::make_shared<const Mlp>(net_));
    Status st;
    st.samples = static_cast<int64_t>(data_.size());
    // (0: not measured — no run held out yet; a measured error is 1 ms at least)
    st.maeMs = r.validation.n > 0 ? std::max<int64_t>(1, std::llround(r.validation.maeMs)) : 0;
    st.p90Ms = r.validation.n > 0 ? std::max<int64_t>(1, std::llround(r.validation.p90Ms)) : 0;
    st.trainedAt = tasIsoUtc(tasNowMs());
    {
        std::lock_guard<std::mutex> l(m_);
        status_ = st;
    }
    char line[240];
    if (r.validation.n == 0)
        std::snprintf(line, sizeof line, "Réseau du TAS : %zu situations (%zu courses), %d passes en %.1f s, pas encore de course mise à part pour mesurer son erreur",
                      r.samples, r.runs, r.epochs, r.seconds);
    else
        std::snprintf(line, sizeof line, "Réseau du TAS : %zu situations (%zu courses), %d passes en %.1f s, erreur sur les courses mises à part %.0f ms (p90 %.0f ms)",
                      r.samples, r.runs, r.epochs, r.seconds, r.validation.maeMs, r.validation.p90Ms);
    say(line);
    return r;
}

ValueError ValueSystem::accuracyAlong(const std::vector<InputFrame>& run) {
    std::shared_ptr<const Mlp> net = model();
    if (!net) return {};
    std::lock_guard<std::mutex> w(work_);
    ValueDataset held(kFeatureCount, 1u << 20, 1);
    CollectOptions o;
    o.stride = 8;
    collectRun(*sim_, *fx_, run, o, held);
    std::vector<uint32_t> rows(held.size());
    for (size_t i = 0; i < rows.size(); ++i) rows[i] = static_cast<uint32_t>(i);
    return valueError(*net, held, rows);
}

void ValueSystem::startLearning() {
    if (thread_.joinable()) return;
    quit_ = false;
    thread_ = std::thread([this] { loop(); });
}

void ValueSystem::stop() {
    if (!thread_.joinable()) return;
    quit_ = true;
    cv_.notify_all();
    thread_.join();
    save();
}

void ValueSystem::loop() {
    lowestPriority();
    auto lastTrain = Clock::now(), lastSave = Clock::now();
    size_t fresh = 0;
    bool dirty = false;
    std::unordered_set<uint32_t> played;  // (the same run offered twice is played once)
    while (!quit_.load()) {
        Job j;
        bool have = false;
        {
            std::unique_lock<std::mutex> l(m_);
            cv_.wait_for(l, std::chrono::seconds(1), [this] { return quit_.load() || !queue_.empty(); });
            if (quit_.load()) break;
            if (!queue_.empty()) {
                j = std::move(queue_.front());
                queue_.pop_front();
                have = true;
            }
        }
        if (have) {
            const uint32_t id = valueRunId(j.run) ^ (j.whole ? 0u : static_cast<uint32_t>(std::lround(j.finish * 1000.0f)));
            if (played.size() > 20000) played.clear();
            if (played.insert(id).second) {
                std::lock_guard<std::mutex> w(work_);
                const size_t added = play(j);
                fresh += added;
                dirty = dirty || added > 0;
            }
        }
        if (fresh >= kTrainEvery || (fresh > 0 && seconds(lastTrain) > 90.0)) {
            ValueTrainOptions o;
            o.epochs = 3;
            o.maxSeconds = kTrainSeconds;
            o.stop = &quit_;
            o.seed = setup_.seed;
            if (train(o).epochs > 0) fresh = 0;
            lastTrain = Clock::now();
        }
        if (dirty && seconds(lastSave) > kSaveSeconds) {
            save();
            dirty = false;
            lastSave = Clock::now();
        }
    }
}

// ------------------------------------------------------------------ cosmic_tas

std::unique_ptr<ValueSystem> attachValue(SearchOptions& opt, const ValueSystem::Setup& s, bool use, bool learn) {
    std::error_code ec;
    if (!use && !learn && !fs::exists(ValueSystem::modelFileFor(s.dir, s.levelId, s.category), ec)) return nullptr;
    auto vs = std::make_unique<ValueSystem>(s);
    vs->load();
    if (use) opt.value = &vs->guide();
    if (!learn) return vs;
    ValueSystem* v = vs.get();
    // The arrivals at a section's end, through the finish they give (estimated: they weigh less), and the
    // window's best ways (measured when they re-join the best run).
    auto arrival = opt.onArrival;
    opt.onArrival = [arrival, v](const std::vector<InputFrame>& run, size_t sections, float clock, float finish, const std::string& source) {
        if (arrival) arrival(run, sections, clock, finish, source);
        v->offerPartial(run, finish, 0.3f);
    };
    auto windowEnd = opt.onWindowEnd;
    opt.onWindowEnd = [windowEnd, v](const std::vector<InputFrame>& run, float finish, bool measured) {
        if (windowEnd) windowEnd(run, finish, measured);
        v->offerPartial(run, finish, measured ? 1.0f : 0.3f);
    };
    if (!opt.seedRun.empty()) {
        v->setBest(opt.seedRun);
        v->offerWhole(opt.seedRun);
    }
    vs->startLearning();
    return vs;
}

TasValue valueStatusOf(const ValueSystem& s) {
    const ValueSystem::Status st = s.status();
    TasValue v;
    v.samples = st.samples;
    v.maeMs = st.maeMs;
    v.p90Ms = st.p90Ms;
    v.trainedAt = st.trainedAt;
    return v;
}

int valueCommand(const std::vector<std::string>& args, const ValueSystem::Setup& setup) {
    auto say = [&](const std::string& line) {
        if (setup.log) setup.log(line);
    };
    auto values = [&](const char* f) {
        std::vector<std::string> out;
        for (size_t i = 2; i + 1 < args.size(); ++i)
            if (args[i] == f) out.push_back(args[i + 1]);
        return out;
    };
    auto has = [&](const char* f) { return std::find(args.begin() + std::min<std::ptrdiff_t>(2, static_cast<std::ptrdiff_t>(args.size())), args.end(), std::string(f)) != args.end(); };
    auto read = [&](const std::string& file, std::vector<InputFrame>& run) {
        std::string why;
        if (tas::readSeedReplay(file, setup.levelId, run, why)) return true;
        say("Course illisible (" + file + ") : " + why);
        return false;
    };
    ValueSystem vs(setup);
    if (has("--value-fresh")) vs.reset();
    else vs.load();
    auto error = [&](const std::string& what, const ValueError& e) {
        char line[240];
        std::snprintf(line, sizeof line, "%s : %zu situations, erreur moyenne %.0f ms, p90 %.0f ms, biais %+.0f ms", what.c_str(), e.n, e.maeMs, e.p90Ms, e.biasMs);
        say(line);
    };
    if (has("--train-value")) {
        std::vector<std::string> files = values("--value-run");
        for (const std::string& f : values("--seed-replay")) files.push_back(f);
        size_t offered = 0;
        for (const std::string& f : files) {
            std::vector<InputFrame> run;
            if (read(f, run)) vs.offerWhole(run), ++offered;
        }
        const size_t added = vs.ingest();
        say("Réseau du TAS : " + std::to_string(added) + " situations ajoutées (" + std::to_string(offered) + " courses), " + std::to_string(vs.data().size()) +
            " en tout (" + std::to_string(vs.data().runs()) + " courses)");
        ValueTrainOptions o;
        o.epochs = std::clamp(values("--value-epochs").empty() ? 30 : std::atoi(values("--value-epochs").back().c_str()), 1, 10000);
        o.seed = setup.seed;
        if (!values("--value-quantile").empty()) o.quantile = static_cast<float>(std::atof(values("--value-quantile").back().c_str()));
        if (has("--value-refit")) vs.forgetNetwork();
        const ValueReport r = vs.train(o, [&](int epoch, float loss) {
            if (epoch % 5 == 0 || epoch == o.epochs) {
                char line[120];
                std::snprintf(line, sizeof line, "  passe %d : perte %.4f", epoch, static_cast<double>(loss));
                say(line);
            }
        });
        if (r.epochs <= 0) {
            say("Réseau du TAS : trop peu de situations pour l'entraîner (" + std::to_string(vs.data().size()) + ")");
            vs.save();
            return 1;
        }
        if (r.validation.n > 0) error("Courses mises à part (validation)", r.validation);
        if (!vs.save()) {
            say("Écriture impossible : " + Paths::toUtf8(vs.modelFile()));
            return 1;
        }
        say("Écrit : " + Paths::toUtf8(vs.modelFile()) + " et " + Paths::toUtf8(vs.dataFile()));
    }
    std::vector<std::string> held = values("--value-holdout");
    for (const std::string& f : values("--value-eval")) held.push_back(f);
    if (!held.empty() && !vs.model()) {
        say("Pas de réseau pour ce niveau et cette catégorie.");
        return 1;
    }
    for (const std::string& f : held) {
        std::vector<InputFrame> run;
        if (!read(f, run)) continue;
        // (named by its last folders: the files are often all « ANY_PERCENT.cprz »)
        const fs::path p = Paths::fromUtf8(f);
        const std::string name = Paths::toUtf8(p.parent_path().parent_path().filename() / p.parent_path().filename() / p.filename());
        error("Le long de " + name, vs.accuracyAlong(run));
    }
    return 0;
}

}  // namespace cosmic::tas
