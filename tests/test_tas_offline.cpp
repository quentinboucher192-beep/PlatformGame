// 2.106 (docs/TAS.md « Sans Internet »): a training is pure computing on this computer — it starts without the
// server (the server unreachable, or no account): no lease, its time and attempts kept here; when the server answers
// again the lease is taken and what was done meanwhile (its curve, its attempts) goes with the first heartbeat, once;
// another administrator holding the lease meanwhile: the training goes on here, said; a refusal TAS_LOCKED while
// online is still a refusal (the training does not start).

#include "engine/core/FileUtil.h"
#include <cstdio>
#include <chrono>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Json.h"
#include "game/content/ContentDatabase.h"
#include "game/online/HttpTransport.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/OnlineService.h"
#include "game/tas/TasTraining.h"
#include "tests/TestFramework.h"

using namespace cosmic;

/// 2.112: the machine's run shipped in data/tas is of simulation 21 (with the rules of 22 it no longer plays to the
/// exit): what needs it is « à recalculer », said and not tested, as for a shipped run of another version.
static bool shippedRunPlays() {
    auto j = cosmic::FileUtil::loadJson("data/tas/sylvanox_01/ANY_PERCENT.json");
    if (j && cosmic::jget<int>(*j, "simVersion", 0) == cosmic::kSimulationVersion) return true;
    std::printf("  AVERTISSEMENT : data/tas/sylvanox_01/ANY_PERCENT n'est pas de cette simulation (2.112 : 22) : à recalculer, non testé\n");
    return false;
}
namespace fs = std::filesystem;

namespace {

HttpResponse reply(int status, const Json& body) {
    HttpResponse r;
    r.status = status;
    r.body = body.dump();
    r.headers["content-type"] = "application/json";
    return r;
}
HttpResponse okData(const Json& data) { return reply(200, {{"ok", true}, {"data", data}, {"request_id", "t"}}); }
HttpResponse refusal(int status, const std::string& code, const Json& details = Json::object()) {
    return reply(status, {{"ok", false}, {"error", {{"code", code}, {"message", code}, {"details", details}}}, {"request_id", "t"}});
}

/// The server's lease of a pair (server/src/tas.ts): taken, kept by heartbeats, given back; what each call carried.
struct LeaseServer {
    std::mutex m;
    bool down = false;
    std::string lockedBy;  // a lease held by another administrator (TAS_LOCKED)
    int leases = 0, releases = 0;
    std::vector<Json> beats;
    HttpResponse handle(const HttpRequest& rq) {
        std::lock_guard<std::mutex> l(m);
        if (down) {
            HttpResponse r;
            r.error = NetError::Connect;
            r.errorMessage = "refused";
            return r;
        }
        const std::string path = rq.url.substr(rq.url.find("/api/"));
        if (path == "/api/v1/health") return okData({{"status", "ok"}});
        if (path == "/api/v1/auth/login")
            return okData({{"player", {{"id", "00000000-0000-4000-8000-000000000001"}, {"username", "Nova"}, {"country_code", "FR"}, {"role", "admin"}}},
                           {"session", {{"access_token", "access-token-000000000000000000"}, {"access_expires_at", "2099-01-01T00:00:00.000Z"},
                                        {"refresh_token", "refresh-token-00000000000000000"}, {"refresh_expires_at", "2099-02-01T00:00:00.000Z"}}}});
        if (path.size() > 6 && path.compare(path.size() - 6, 6, "/lease") == 0 && rq.method == "POST") {
            if (!lockedBy.empty()) return refusal(409, "TAS_LOCKED", {{"holder", {{"username", lockedBy}}}});
            ++leases;
            return okData({{"lease_id", "L" + std::to_string(leases)}, {"training", {{"total_ms", 1000}, {"total_explored", 500}, {"sessions", 3}}}});
        }
        if (path.find("/lease/heartbeat") != std::string::npos) {
            beats.push_back(Json::parse(rq.body, nullptr, false));
            return okData({{"training", {{"total_ms", 61000}, {"total_explored", 500 + jget<int64_t>(beats.back(), "explored", 0)}, {"sessions", 3}}}});
        }
        if (path.find("/lease/release") != std::string::npos) {
            ++releases;
            return okData({{"training", {{"total_ms", 61000}, {"total_explored", 500}, {"sessions", 3}}}});
        }
        return refusal(404, "NOT_FOUND");
    }
};

class Transport final : public IHttpTransport {
public:
    explicit Transport(std::shared_ptr<LeaseServer> s) : s_(std::move(s)) {}
    HttpResponse perform(const HttpRequest& rq) override { return s_->handle(rq); }
    const char* name() const override { return "fake"; }

private:
    std::shared_ptr<LeaseServer> s_;
};

struct Rig {
    std::shared_ptr<LeaseServer> server = std::make_shared<LeaseServer>();
    fs::path dir;
    OnlineService online;
    std::unique_ptr<TasTraining> tas;
    Rig() {
        dir = fs::temp_directory_path() / ("cosmic_tas_offline_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        online.init(OnlineSettings{}, "http://127.0.0.1:9", std::make_unique<Transport>(server), dir);
        tas = std::make_unique<TasTraining>(online);
        // The version of the level this game plays (its shipped run then starts the training, verified: a point of the curve).
        ContentDatabase content;
        content.reload();
        LevelFingerprints fps;
        const LevelFingerprint* fp = fps.get(content, "sylvanox_01");
        const std::string hash = fp ? fp->hash : std::string(64, 'a');
        tas->hashFor = [hash](const std::string&) { return hash; };
        tas->seedFor = [](const TasPair&) { return fs::absolute("data/tas/sylvanox_01/ANY_PERCENT.cprz"); };
        tas->settings().threadsPerJob = 1;
    }
    ~Rig() {
        tas->stopAll();
        pump([&] { return tas->running() == 0; }, 20000);
        tas.reset();
        online.shutdown();
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
    template <typename Pred>
    bool pump(Pred done, int timeoutMs) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
        while (std::chrono::steady_clock::now() < end) {
            online.update(0.05f);
            tas->update(0.05f);
            if (done()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        return done();
    }
    bool login() {
        bool done = false, ok = false;
        online.login("Nova", "good password", true, [&](const ApiResult& r) {
            done = true;
            ok = r.ok;
        });
        pump([&] { return done; }, 3000);
        return ok;
    }
    TasTraining::Job* job(const TasPair& p) {
        for (const auto& j : tas->jobs())
            if (j->pair == p) return j.get();
        return nullptr;
    }
};

}  // namespace

TEST_CASE("tas offline: a training starts without the server, its work goes with the lease once it answers, once") {
    if (!shippedRunPlays()) return;
    if (TasTraining::toolPath().empty()) return;
    Rig r;
    const TasPair p{"sylvanox_01", RunCategory::AnyPercent};
    // Logged in, then the server unreachable: the training starts here all the same (no refusal: no lease).
    CHECK(r.login());
    r.server->down = true;
    r.tas->train(p);
    CHECK(r.pump([&] { return r.job(p) && r.job(p)->state == TasTraining::JobState::Running; }, 5000));
    TasTraining::Job* j = r.job(p);
    if (!j) return;
    CHECK(j->offline && j->leaseId.empty() && j->process != nullptr);
    // Its attempts counted here while it trains offline.
    CHECK(r.pump([&] { return j->progress && j->progress->explored > 0 && j->progress->bestMs > 0; }, 120000));
    const int64_t offlineExplored = j->progress ? j->progress->explored : 0;
    CHECK(offlineExplored > 0 && j->trainingTotalMs() > 0);
    // The server answers again: the lease taken, what was done offline in the first heartbeat (its attempts as the
    // session's count, its curve's points), then nothing twice.
    r.server->down = false;
    r.tas->askLease(*j);
    CHECK(r.pump([&] { return !j->leaseId.empty(); }, 5000));
    CHECK(!j->offline && j->leaseId == "L1" && j->offlineMs > 0);
    CHECK(r.pump([&] { return !r.server->beats.empty(); }, 5000));
    if (!r.server->beats.empty()) {
        const Json& b = r.server->beats.front();
        CHECK(jstr(b, "lease_id") == "L1" && jget<int64_t>(b, "explored", 0) >= offlineExplored);
        // (the run it started from, put on the curve offline: sent with the lease now)
        CHECK(b.contains("curve") && b["curve"].is_array() && !b["curve"].empty());
    }
    CHECK(r.server->leases == 1);
    // Stopped: the lease given back once.
    r.tas->stop(p);
    CHECK(r.pump([&] { return r.tas->running() == 0 && r.server->releases >= 1; }, 30000));
    CHECK(r.server->releases == 1);
}

TEST_CASE("tas offline: another administrator holding the lease meanwhile is said, the training goes on; online, TAS_LOCKED is a refusal") {
    if (TasTraining::toolPath().empty()) return;
    const TasPair p{"sylvanox_01", RunCategory::AnyPercent};
    {
        // Not logged in: offline; then the lease held by bob: « aussi entraîné par bob », still training here.
        Rig r;
        r.tas->train(p);
        CHECK(r.pump([&] { return r.job(p) && r.job(p)->state == TasTraining::JobState::Running; }, 5000));
        TasTraining::Job* j = r.job(p);
        if (!j) return;
        CHECK(j->offline);
        CHECK(r.login());
        r.server->lockedBy = "bob";
        r.tas->askLease(*j);
        CHECK(r.pump([&] { return !j->alsoBy.empty(); }, 5000));
        CHECK(j->alsoBy == "bob" && j->offline && j->state == TasTraining::JobState::Running && j->leaseId.empty());
    }
    {
        // Online and refused: TAS_LOCKED keeps today's rule (not started).
        Rig r;
        CHECK(r.login());
        r.server->lockedBy = "bob";
        r.tas->train(p);
        CHECK(r.pump([&] { return !r.job(p) || r.job(p)->state == TasTraining::JobState::Failed; }, 5000));
        CHECK(!r.job(p) || r.job(p)->process == nullptr);
    }
}
