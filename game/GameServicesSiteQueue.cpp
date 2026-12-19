// 2.175 « Envoyer au jeu » (server/src/web.ts, docs/online/SITE.md « Site communautaire »): a level the player sent from
// the community site waits in their queue; the game of the same account, told by GET /social/unread (siteQueue, every
// 30 s), asks the queue, downloads the package through OnlineService (its network thread), then installs it at a
// « moment sûr » with the checks of any downloaded package (PackageImporter, as « Niveaux en ligne »), marks it
// delivered (the site shows « Installé ») and says so by a toast. It is then in « Niveaux en ligne › Du site ».
// A package refused here stays « En attente du jeu » on the site (the truth), is said once, and is not asked again
// during this session.

#include <system_error>

#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/online/LevelFingerprint.h"
#include "packaging/PackageImporter.h"

namespace cosmic {

struct SiteQueueJob {
    std::string id, title, author;
    int version = 1;
    bool downloading = true;
    std::vector<uint8_t> package;
    std::string hash;  // x-level-hash: the gameplay fingerprint of the published version
};

namespace {
/// Between two readings of the queue while the server counts some waiting (it says 0 once all are delivered).
constexpr float kSiteQueueGap = 5.0f;
/// After a failure (download refused, nothing installable): the queue asked again this much later.
constexpr float kSiteQueueRetry = 60.0f;
}  // namespace

void GameServices::updateSiteQueue(float dt) {
    if (auto job = siteQueue_) {
        // Downloaded: installed only at a « moment sûr » (never during a level: the content is read again).
        if (job->downloading || !atSafeMoment()) return;
        siteQueue_.reset();
        auto refuse = [&](const std::string& why) {
            siteQueueFailed_.insert(job->id);
            Log::warn("Niveau envoyé depuis le site {} : {}", job->id, why);
            online.notify(OnlineService::Notification::Kind::Warning, "Niveau du site non installé", "« " + job->title + " » : " + why);
        };
        const fs::path dir = Paths::userDir() / "online" / "downloads";
        std::error_code ec;
        fs::create_directories(dir, ec);
        const fs::path file = dir / (job->id + "-v" + std::to_string(job->version) + ".cplanet");
        if (!FileUtil::writeBinary(file, job->package)) return refuse("écriture impossible.");
        PackageImporter imp(content);
        PackageInspection insp = imp.inspect(file);
        if (!insp.valid) return refuse("package refusé (" + (insp.errors.empty() ? std::string("invalide") : insp.errors.front()) + ").");
        std::string installed, err;
        if (!imp.install(insp, ConflictPolicy::Replace, &installed, &err)) return refuse("installation impossible (" + err + ").");
        content.reload();
        ratings.contentChanged();
        auto lvl = content.loadLevel(installed);
        if (!lvl) return refuse("niveau installé illisible.");
        const bool verified = !job->hash.empty() && fingerprintGameplay(content, *lvl) == job->hash;
        online.noteCommunityInstall(installed, {{"id", job->id},
                                                {"version", job->version},
                                                {"level_hash", job->hash},
                                                {"title", job->title},
                                                {"author", job->author},
                                                {"verified", verified},
                                                {"from_site", true}});
        online.send("POST", "/api/v1/web/queue/" + job->id + "/delivered", Json::object(), [](const ApiResult&) {});
        online.noteSiteQueueTaken();
        online.notify(OnlineService::Notification::Kind::Workshop, "Niveau reçu du site : " + job->title, "Niveaux en ligne › Du site pour y jouer.");
        return;
    }
    siteQueueWait_ += dt;
    if (!online.usable() || online.siteQueue() <= 0 || siteQueueWait_ < kSiteQueueGap || !atSafeMoment()) return;
    siteQueueWait_ = 0.0f;
    auto job = std::make_shared<SiteQueueJob>();
    siteQueue_ = job;
    online.get(
        "/api/v1/web/queue?pending=1",
        [this, job](const ApiResult& r) {
            if (siteQueue_ != job) return;
            const Json* next = nullptr;
            const Json& list = jfield(r.data, "queue", Json::array());
            if (r.ok && list.is_array())
                for (const Json& q : list)
                    if (!siteQueueFailed_.count(jstr(q, "level_id"))) {
                        next = &q;
                        break;
                    }
            if (!next) {
                siteQueue_.reset();
                siteQueueWait_ = kSiteQueueGap - kSiteQueueRetry;
                return;
            }
            job->id = jstr(*next, "level_id");
            job->version = jget<int>(*next, "version", 1);
            job->title = jstr(*next, "title");
            job->author = jstr(jfield(*next, "author", Json::object()), "username");
            online.getBinary(
                "/api/v1/community/levels/" + job->id + "/package",
                [this, job](const HttpResponse& resp) {
                    if (siteQueue_ != job) return;
                    if (resp.status != 200) {
                        Log::warn("Niveau envoyé depuis le site {} : téléchargement refusé ({})", job->id, resp.status);
                        if (resp.status >= 400 && resp.status < 500) siteQueueFailed_.insert(job->id);  // gone or refused: not asked again now
                        siteQueue_.reset();
                        siteQueueWait_ = kSiteQueueGap - kSiteQueueRetry;
                        return;
                    }
                    job->package.assign(resp.body.begin(), resp.body.end());
                    job->hash = resp.header("x-level-hash");
                    job->downloading = false;
                },
                16u << 20);
        },
        false);
}

}  // namespace cosmic
