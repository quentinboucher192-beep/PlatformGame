// 2.210 (simulation 36), L'Outremonde: an enemy's `force` (written by tools/levelgen, further from the Seuil): its health,
// its blows and its worth × the force, its attacks (f + 1) / 2 times as often (Enemy::strengthen). Below 1, nothing changes.
#include <algorithm>
#include <memory>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
struct Three {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;

    Three() {
        content.reload();
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_force", "Test", "sylvanox");
        l.intro.steps.clear();
        l.timerMode = TimerMode::Unlimited;
        auto add = [&](const std::string& id, float x, Json props) {
            LevelObject o;
            o.id = id;
            o.type = "enemy";
            o.layer = "gameplay";
            o.rect = {x, 780, 20, 20};
            o.props = std::move(props);
            l.objects.push_back(o);
        };
        add("plain", 900, {{"enemy", "souchard"}, {"patrol", 0}});
        add("strong", 1300, {{"enemy", "souchard"}, {"patrol", 0}, {"force", 2.0}});
        add("weak", 1700, {{"enemy", "souchard"}, {"patrol", 0}, {"force", 0.5}});
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Play);
        w->load(l);
        w->startAt({160, 800});
        w->fixedUpdate(PlayerInput{}, 1.0f / 120.0f);
    }
    Enemy* enemy(const std::string& id) {
        auto* es = dynamic_cast<EnemySpawnEntity*>(w->entity(id));
        return es ? es->enemy(*w) : nullptr;
    }
};
}  // namespace

TEST_CASE("outremonde force (2.210): its health, its blows and its worth times the force, its attacks more often; below 1 the same") {
    Three t;
    Enemy* a = t.enemy("plain");
    Enemy* b = t.enemy("strong");
    Enemy* c = t.enemy("weak");
    CHECK(a && b && c);
    CHECK(a->maxHp() > 0.0f && b->maxHp() == 2.0f * a->maxHp() && b->hp() == b->maxHp());
    CHECK(b->def().contactDamage == std::min(50.0f, 2.0f * a->def().contactDamage));
    CHECK(!a->def().attacks.empty() && a->def().attacks.size() == b->def().attacks.size());
    for (size_t i = 0; i < a->def().attacks.size(); ++i) CHECK(b->def().attacks[i].damage == std::min(50.0f, 2.0f * a->def().attacks[i].damage));
    CHECK(a->pressure() == 1.0f && b->pressure() == 1.5f);
    CHECK(b->def().scoreValue == 2 * a->def().scoreValue);
    CHECK(c->maxHp() == a->maxHp() && c->pressure() == 1.0f && c->def().contactDamage == a->def().contactDamage);
}
