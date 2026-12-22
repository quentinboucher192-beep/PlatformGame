// Éditeur du site de gestion (server/src/siteEditor.ts, docs/online/SITE.md « Éditeur »): a level or an entity changed
// on the site is a REQUEST of publication; the game of the administrator who made it publishes it, because the ranked
// fingerprint, the manifest and the campaign steps (seals, power stations, rating) are the game's own computations.
// Exactly what its editors do (editors/level_editor/LevelEditorCampaign.cpp, editors/enemy_editor/EnemyEditorPublish.cpp),
// without a screen: the request is taken (claim) at a « moment sûr », prepared on a worker, sent to the usual routes
// (which check everything again) with the records choice made on the site, then its result reported to the server,
// where the site shows it. Nothing of it is shown in the game: the site follows it live.

#include <algorithm>
#include "CosmicVersion.h"
#include <chrono>

#include "engine/core/Log.h"
#include "engine/core/Tasks.h"
#include "game/GameServices.h"
#include "game/levels/CampaignPipeline.h"
#include "game/online/EnemyPublication.h"
#include "game/online/LevelFingerprint.h"

namespace cosmic {

struct SitePublicationJob {
    int id = 0;
    std::string kind, target, file;
    int base = 0;
    bool keep = false;
    int next = 0;  // the revision the server gives it
    // level
    std::future<std::optional<std::pair<LevelData, CampaignPipelineReport>>> level;
    // entity
    std::future<EnemyPublicationPlan> plan;
    std::string definition;
    bool created = false;
    bool pendingEnemy = false;  // the new definition is in the content until it is published
};

namespace {
/// Between two attempts (a failure, nothing waiting): the server is asked again after this.
constexpr float kSitePublicationGap = 20.0f;

std::string reasonOf(const ApiResult& r) {
    std::string why = r.message.empty() ? std::string("erreur du serveur") : r.message;
    if (r.details.is_array())
        for (const Json& d : r.details) {
            if (d.is_string()) why += " · " + d.get<std::string>();
            else if (d.is_object()) why += " · " + jstr(d, "field") + " : " + jstr(d, "message");
        }
    return why;
}
}  // namespace

void GameServices::updateSitePublications(float dt) {
    auto job = sitePublication_;
    if (job) {
        // A preparation on its worker: taken once it is done (never waited for on this thread).
        auto finish = [&](const std::string& error) {
            if (job->pendingEnemy) {
                content.removeEnemyRevision(job->target, job->next);
                enemyRevisions.applyTo(content, online.config().serverUrl, COSMIC_VERSION_STRING);
                job->pendingEnemy = false;
            }
            Log::warn("Publication du site {} ({}) : {}", job->id, job->target, error);
            online.send("POST", "/api/v1/admin/site-publications/" + std::to_string(job->id) + "/result", Json{{"ok", false}, {"error", error}},
                        [](const ApiResult&) {});
            sitePublication_.reset();
            sitePublicationWait_ = 0.0f;
        };
        if (job->level.valid() && job->level.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            auto prepared = task::take(job->level, "Préparation d'un niveau publié depuis le site").value_or(std::nullopt);
            if (!prepared) return finish("La préparation du niveau a échoué.");
            const std::string text = prepared->first.toJson().dump(1) + "\n";
            Json parsed = Json::parse(text, nullptr, false);
            auto fp = parsed.is_discarded() ? std::nullopt : fingerprintRankedLevel(content, parsed);
            auto lvl = parsed.is_discarded() ? std::nullopt : LevelData::fromJson(parsed);
            if (!fp || !lvl) return finish("Empreinte du niveau impossible à calculer.");
            const std::string hash = fp->hash;
            Json body = {{"level_file", text},
                         {"base_version", job->base},
                         {"records", job->keep ? "keep" : "reset"},
                         {"game_version", std::string(COSMIC_VERSION_STRING)},
                         {"manifest", onlineManifestEntry(content, *lvl, *fp)},
                         {"rating", prepared->second.rating.toJson()}};
            online.send("POST", "/api/v1/admin/campaign/" + job->target + "/revisions", body, [this, job, text, hash](const ApiResult& r) {
                if (sitePublication_ != job) return;
                if (!r.ok) {
                    sitePublication_.reset();
                    online.send("POST", "/api/v1/admin/site-publications/" + std::to_string(job->id) + "/result", Json{{"ok", false}, {"error", reasonOf(r)}},
                                [](const ApiResult&) {});
                    return;
                }
                const int version = jget<int>(r.data, "version", job->next);
                // This game plays it at once (no download), as after a publication from its editor.
                CampaignRevisionFile f;
                f.levelId = job->target;
                f.version = version;
                f.contentHash = hash;
                f.sha256 = jstr(jfield(r.data, "file", Json()), "sha256");
                f.size = static_cast<int64_t>(text.size());
                f.minGameVersion = COSMIC_VERSION_STRING;
                f.path = jstr(jfield(r.data, "file", Json()), "path");
                std::string err;
                if (campaignRevisions.install(content, f, text, &err)) campaignRevisions.save();
                Log::info("Publication du site {} : révision {} de {} en ligne", job->id, version, job->target);
                online.send("POST", "/api/v1/admin/site-publications/" + std::to_string(job->id) + "/result", Json{{"ok", true}, {"version", version}},
                            [](const ApiResult&) {});
                sitePublication_.reset();
                refreshCampaignRevisions();
            });
        }
        if (job->plan.valid() && job->plan.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            std::optional<EnemyPublicationPlan> prepared = task::take(job->plan, "Préparation d'une entité publiée depuis le site");
            if (!prepared) return finish("La préparation de la publication a échoué.");
            if (!prepared->error.empty()) return finish(prepared->error);
            Json levels = Json::array();
            for (const EnemyPublicationLevel& l : prepared->levels)
                levels.push_back({{"level_id", l.levelId},
                                  {"base_version", l.baseVersion},
                                  {"records", job->keep ? "keep" : "reset"},
                                  {"level_file", l.text},
                                  {"manifest", l.manifest},
                                  {"rating", l.rating}});
            Json body = {{"definition", job->definition}, {"base_revision", job->base}, {"game_version", std::string(COSMIC_VERSION_STRING)}, {"levels", levels}};
            auto planned = std::make_shared<std::vector<EnemyPublicationLevel>>(std::move(prepared->levels));
            online.send(
                "POST", "/api/v1/admin/enemies/" + job->target + "/revisions", body,
                [this, job, planned](const ApiResult& r) {
                    if (sitePublication_ != job) return;
                    if (!r.ok) {
                        content.removeEnemyRevision(job->target, job->next);
                        enemyRevisions.applyTo(content, online.config().serverUrl, COSMIC_VERSION_STRING);
                        sitePublication_.reset();
                        online.send("POST", "/api/v1/admin/site-publications/" + std::to_string(job->id) + "/result",
                                    Json{{"ok", false}, {"error", reasonOf(r)}}, [](const ApiResult&) {});
                        return;
                    }
                    const int revision = jget<int>(r.data, "revision", job->next);
                    EnemyRevisionFile f;
                    f.enemyId = job->target;
                    f.revision = revision;
                    f.sha256 = jstr(r.data, "sha256");
                    f.size = static_cast<int64_t>(job->definition.size());
                    f.minGameVersion = COSMIC_VERSION_STRING;
                    f.path = jstr(r.data, "path");
                    f.created = job->created;
                    std::string err;
                    Json sent = Json::parse(job->definition, nullptr, false);
                    const EnemyDefinition def = sent.is_discarded() ? EnemyDefinition{} : EnemyDefinition::fromJson(sent);
                    f.animation = def.animation;
                    if (job->created ? !sent.is_discarded() && enemyRevisions.keepCreated(content, f, job->definition, def, &err)
                                     : enemyRevisions.install(content, f, job->definition, &err))
                        enemyRevisions.save();
                    for (const Json& l : jfield(r.data, "levels", Json::array())) {
                        auto it = std::find_if(planned->begin(), planned->end(), [&](const EnemyPublicationLevel& x) { return x.levelId == jstr(l, "level_id"); });
                        if (it == planned->end()) continue;
                        CampaignRevisionFile cf;
                        cf.levelId = it->levelId;
                        cf.version = jget<int>(l, "version", it->version);
                        cf.contentHash = jstr(l, "content_hash", it->hash);
                        cf.sha256 = jstr(jfield(l, "file", Json()), "sha256");
                        cf.size = static_cast<int64_t>(it->text.size());
                        cf.minGameVersion = COSMIC_VERSION_STRING;
                        cf.path = jstr(jfield(l, "file", Json()), "path");
                        if (campaignRevisions.install(content, cf, it->text, &err)) campaignRevisions.save();
                    }
                    Log::info("Publication du site {} : révision {} de l'entité {} en ligne", job->id, revision, job->target);
                    online.send("POST", "/api/v1/admin/site-publications/" + std::to_string(job->id) + "/result", Json{{"ok", true}, {"version", revision}},
                                [](const ApiResult&) {});
                    sitePublication_.reset();
                    refreshCampaignRevisions();
                    ratings.contentChanged();
                },
                120000);
        }
        return;
    }
    // Only this administrator's own requests (the server counts them in GET /social/unread), begun at a « moment sûr »:
    // an entity's preparation puts its new definition in the content for a moment.
    sitePublicationWait_ += dt;
    if (!online.usable() || !online.isAdmin() || online.sitePublications() <= 0 || sitePublicationWait_ < kSitePublicationGap || !atSafeMoment()) return;
    sitePublicationWait_ = 0.0f;
    job = std::make_shared<SitePublicationJob>();
    sitePublication_ = job;
    auto fail = [this, job](const std::string& error) {
        if (sitePublication_ != job) return;
        sitePublication_.reset();
        Log::warn("Publication du site {} ({}) : {}", job->id, job->target, error);
        if (job->id > 0)
            online.send("POST", "/api/v1/admin/site-publications/" + std::to_string(job->id) + "/result", Json{{"ok", false}, {"error", error}},
                        [](const ApiResult&) {});
    };
    online.get(
        "/api/v1/admin/site-publications",
        [this, job, fail](const ApiResult& r) {
            if (sitePublication_ != job) return;
            const Json& list = jfield(r.data, "publications", Json::array());
            if (!r.ok || !list.is_array() || list.empty()) return void(sitePublication_.reset());
            const Json& p = list[0];
            job->id = jget<int>(p, "id", 0);
            job->kind = jstr(p, "kind");
            job->target = jstr(p, "target_id");
            job->base = jget<int>(p, "base_version", 0);
            job->keep = jstr(p, "records") == "keep";
            online.send("POST", "/api/v1/admin/site-publications/" + std::to_string(job->id) + "/claim", Json{{"game_version", std::string(COSMIC_VERSION_STRING)}},
                        [this, job, fail](const ApiResult& c) {
                            if (sitePublication_ != job) return;
                            // Taken by another game, or for a newer game: left as it is (reported by the server).
                            if (!c.ok) return void(sitePublication_.reset());
                            job->file = jstr(c.data, "file");
                            const std::string route = job->kind == "level" ? "/api/v1/admin/campaign/" + job->target + "/revisions"
                                                                           : "/api/v1/admin/enemies/" + job->target + "/revisions";
                            online.get(
                                route,
                                [this, job, fail](const ApiResult& h) {
                                    if (sitePublication_ != job) return;
                                    if (!h.ok) return fail(reasonOf(h));
                                    if (job->kind == "level") {
                                        if (jget<int>(h.data, "current_version", 0) != job->base)
                                            return fail("La révision en ligne a changé depuis l'ouverture sur le site : rouvre le niveau.");
                                        job->next = jget<int>(h.data, "next_version", job->base + 1);
                                        const LevelEntry* e = content.level(job->target);
                                        Json parsed = Json::parse(job->file, nullptr, false);
                                        auto level = parsed.is_discarded() ? std::nullopt : LevelData::fromJson(parsed);
                                        if (!e || e->source != ContentSource::Builtin) return fail("Ce niveau n'existe pas dans cette version du jeu.");
                                        if (!level || level->id != job->target) return fail("Fichier du niveau illisible.");
                                        LevelData copy = *level;
                                        copy.metadata["editedWith"] = std::string("Site de gestion · Cosmic Platformer ") + COSMIC_VERSION_STRING;
                                        const ContentDatabase* db = &content;
                                        const int rev = job->next;
                                        auto current = enemyRevisions.currentRevisions(online.config().serverUrl);
                                        // The analyser and the rating take a moment: never on the main thread.
                                        job->level = COSMIC_ASYNC([copy, rev, db, current]() -> std::optional<std::pair<LevelData, CampaignPipelineReport>> {
                                            LevelData bound = copy;
                                            setEnemyBinding(bound, enemyBindingFor(*db, copy, {}, 0, current));
                                            CampaignPipelineReport report;
                                            LevelData out = prepareCampaignRevision(bound, *db, rev, &report);
                                            return std::make_pair(std::move(out), std::move(report));
                                        });
                                        return;
                                    }
                                    const int cur = jget<int>(h.data, "current_revision", 0);
                                    if (cur != job->base) return fail("La définition en ligne a changé depuis l'ouverture sur le site : rouvre l'entité.");
                                    job->next = jget<int>(h.data, "next_revision", cur + 1);
                                    std::map<std::string, ServerCampaignLevel> server;
                                    for (const Json& l : jfield(h.data, "levels", Json::array())) {
                                        ServerCampaignLevel s;
                                        s.version = jget<int>(l, "version", 0);
                                        s.nextVersion = jget<int>(l, "next_version", s.version + 1);
                                        s.contentHash = jstr(l, "content_hash");
                                        s.bests = jget<int>(l, "bests", 0);
                                        server[jstr(l, "level_id")] = s;
                                    }
                                    std::map<std::string, int> current;
                                    const Json& cr = jfield(h.data, "current_revisions", Json::object());
                                    if (cr.is_object())
                                        for (auto it = cr.begin(); it != cr.end(); ++it)  // no structured binding: MSVC refuses it here
                                            if (it.value().is_number_integer()) current[it.key()] = it.value().get<int>();
                                    Json parsed = Json::parse(job->file, nullptr, false);
                                    if (parsed.is_discarded() || !parsed.is_object()) return fail("Définition illisible.");
                                    EnemyDefinition d = EnemyDefinition::fromJson(parsed);
                                    d.id = job->target;
                                    // The file exactly as the games will read it (written by the game, as its editor does).
                                    job->definition = d.toJson().dump(1) + "\n";
                                    job->created = content.isCreatedEnemy(job->target);
                                    if (!content.setEnemyRevision(job->next, d, job->created)) return fail("Définition illisible.");
                                    job->pendingEnemy = true;
                                    const ContentDatabase* db = &content;
                                    const std::string id = job->target;
                                    const int rev = job->next;
                                    job->plan = COSMIC_ASYNC([db, id, rev, server, current]() { return planEnemyPublication(*db, id, rev, server, current); });
                                },
                                false);
                        });
        },
        false);
}

}  // namespace cosmic
