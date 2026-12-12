#include "ui/screens/RaidTestAnswer.h"

#include <algorithm>
#include <cstdio>

#include "game/GameServices.h"
#include "game/online/Raids.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidRun.h"
#include "game/raid/RaidTestRelay.h"

namespace cosmic::raidtest {

std::string testTitle(const Json& inv) { return raids::horlogerTest(inv) ? "Test de L'Horloger" : "Test d'Asterion"; }

std::string describe(const Json& inv) {
    const std::string mode = jstr(inv, "mode");
    const bool horloger = raids::horlogerTest(inv);
    const auto c = raid::RelayedTestConfig::fromJson(mode, jfield(inv, "config", Json::object()));
    if (!c)
        return horloger ? "Un test de L'Horloger (réglages illisibles pour cette version du jeu : mettez-la à jour)."
                        : "Un test d'Asterion (réglages illisibles pour cette version du jeu : mettez-la à jour).";
    const std::string group = std::to_string(jget<int>(inv, "group", 0) + 1);
    if (c->fullRaid) {
        // §41: Asterion's players over seven groups; L'Horloger's in groups of 8 (as the test builds them).
        const int groups = c->groupCount();
        const std::string players = std::to_string(c->raidPlayers);
        if (horloger)
            return groups == 1 ? "L'Horloger, raid complet simulé : " + players + " joueurs en 1 groupe · vous jouez dans le Groupe " + group +
                                     " à la place d'un joueur simulé."
                               : "L'Horloger, raid complet simulé : " + players + " joueurs en " + std::to_string(groups) +
                                     " groupes · vous jouez dans le Groupe " + group + " à la place d'un joueur simulé.";
        return "Asterion, raid complet simulé : " + players + " joueurs en " + std::to_string(groups) + " groupes · vous jouez dans le Groupe " +
               group + " à la place d'un joueur simulé.";
    }
    std::string where = c->branch;
    for (const raid::Branch* b : raid::Branch::testable())
        if (b->id == c->branch) {
            const raid::ZoneInfo* z = b->zone(c->zone == raid::RaidRun::kArmory ? 0 : c->zone);
            where = b->name + " · " + (c->zone == raid::RaidRun::kArmory ? std::string("Vestiaire") : z ? z->name : std::string("?"));
        }
    return (horloger ? "L'Horloger, une zone : " : "Asterion, une zone : ") + where + " · " + std::to_string(c->players) +
           " places · vous jouez à la place d'un joueur simulé.";
}

std::string stateText(const Json& inv, int64_t now, bool* open) {
    const bool accepted = jstr(inv, "status") == "accepted";
    const int64_t end = raids::parseUtc(jstr(inv, "expires_at")).value_or(now);
    const int64_t left = accepted ? 1 : std::max<int64_t>(0, end - now);
    if (open) *open = left > 0;
    if (accepted) return "acceptée";
    if (left <= 0) return "expirée";
    char clock[24];
    std::snprintf(clock, sizeof clock, "%d:%02d", static_cast<int>(left / 60), static_cast<int>(left % 60));
    return "expire dans " + std::string(clock);
}

void answer(GameServices& g, const std::shared_ptr<int>& life, const Json& inv, bool yes,
            std::function<void(const std::string& error, std::optional<RaidTestJoin> join)> done) {
    const std::string id = jstr(inv, "test_id");
    if (!yes) {
        g.online.send("POST", "/api/v1/raid-tests/" + id + "/decline", Json::object(), OnlineService::guard(life, [done](const ApiResult& r) {
                          done(r.ok ? std::string() : (r.message.empty() ? std::string("Réponse impossible.") : r.message), std::nullopt);
                      }));
        return;
    }
    g.online.send("POST", "/api/v1/raid-tests/" + id + "/accept", {{"fingerprint", raid::testFingerprint()}},
                  OnlineService::guard(life, [done](const ApiResult& r) {
                      if (!r.ok) return done(r.message.empty() ? std::string("Réponse impossible.") : r.message, std::nullopt);
                      const Json t = jfield(r.data, "test", Json::object());
                      RaidTestJoin j;
                      j.testId = jstr(t, "id");
                      j.mode = jstr(t, "mode");
                      j.fingerprint = jstr(t, "fingerprint");
                      j.config = jfield(t, "config", Json::object());
                      j.adminName = jstr(jfield(t, "admin", Json::object()), "username");
                      j.group = jget<int>(jfield(r.data, "invitation", Json::object()), "group", 0);
                      j.rev = jget<int>(t, "config_rev", 0);  // 2.144
                      j.started = jget<bool>(t, "started", true);
                      done(std::string(), std::move(j));
                  }));
}

}  // namespace cosmic::raidtest
