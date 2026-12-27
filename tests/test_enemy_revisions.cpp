// Native entities edited by an administrator (2.46, docs/online/ENEMY_REVISIONS.md): read-only
// in the player's enemy editor, editable and published in ADMINISTRATION; a published revision
// is played only by the level revisions bound to it (metadata.enemyRevisions, part of the
// fingerprint), so an older level revision (replays, records, challenges) keeps its definition.

#include "editors/enemy_editor/EnemyEditAccess.h"
#include "engine/core/Paths.h"
#include "game/content/ContentDatabase.h"
#include "game/online/EnemyPublication.h"
#include "game/online/EnemyRevisions.h"
#include "game/online/LevelFingerprint.h"
#include "packaging/Sha256.h"
#include "tests/TestFramework.h"

using namespace cosmic;

TEST_CASE("Enemy revisions: a native is read-only for the player, editable for an administrator") {
    ContentDatabase content;
    content.reload();
    auto level = content.loadLevel("aethra_01");
    CHECK(level.has_value());
    auto used = enemiesUsedBy(content, *level);
    CHECK(!used.empty());
    const std::string id = *used.begin();
    CHECK(content.isNativeEnemy(id));
    EnemyEditAccess player = enemyEditAccess(content, id, false);
    CHECK(player.readOnly());
    CHECK(!player.save && !player.remove && !player.animation && !player.publish);
    EnemyEditAccess admin = enemyEditAccess(content, id, true);
    CHECK(admin.fields && admin.publish);
    CHECK(!admin.save && !admin.remove && !admin.id && !admin.animation);
    EnemyDefinition copy = duplicateForEditing(content, *content.enemy(id));
    CHECK(copy.id != id);
    CHECK(!content.isNativeEnemy(copy.id));
}

TEST_CASE("Enemy revisions: only the level revisions bound to a revision play it") {
    ContentDatabase content;
    content.reload();
    auto level = content.loadLevel("aethra_01");
    CHECK(level.has_value());
    const std::string id = *enemiesUsedBy(content, *level).begin();
    const EnemyDefinition* native = content.enemy(id);
    CHECK(native != nullptr);
    auto before = fingerprintRankedLevel(content, level->toJson());
    CHECK(before.has_value());

    EnemyDefinition changed = *native;
    changed.hp = native->hp + 7;
    CHECK(content.setEnemyRevision(1, changed));
    // Not bound: the game's own definition, the same fingerprint as before.
    CHECK(content.enemyFor(id, *level)->hp == native->hp);
    auto unbound = fingerprintRankedLevel(content, level->toJson());
    CHECK(unbound.has_value() && unbound->hash == before->hash);
    // Bound to revision 1: its definition, another fingerprint.
    LevelData bound = *level;
    setEnemyBinding(bound, enemyBindingFor(content, bound, id, 1, {}));
    CHECK(content.enemyBindingOf(bound).at(id) == 1);
    CHECK(content.enemyFor(id, bound)->hp == native->hp + 7);
    auto after = fingerprintRankedLevel(content, bound.toJson());
    CHECK(after.has_value() && after->hash != before->hash);
    // A revision this game does not have: no definition (the level is not played as the server's).
    std::map<std::string, int> missing{{id, 9}};
    CHECK(content.enemyFor(id, missing) == nullptr);
    // A non-native id is refused.
    EnemyDefinition other = changed;
    other.id = "not_a_native_enemy";
    CHECK(!content.setEnemyRevision(1, other));
}

// 2.150 (« Nouvelles entités natives »): the public manifest gives each revision the records choice of the levels it
// republished (`levels: [{level_id, records}]`). A game that does not know the field reads the rest as before: the
// same revisions to download, a malformed list changing nothing.
TEST_CASE("Enemy revisions: the manifest's records choices (`levels`) change nothing for a parser that ignores them") {
    ContentDatabase content;
    content.reload();
    CHECK(content.isNativeEnemy("golem"));
    auto manifest = [](const Json& levels, bool withLevels) {
        Json revs = Json::array();
        for (int r = 1; r <= 2; ++r) {
            const std::string bytes = "{\"format\": \"cosmic.enemy\", \"id\": \"golem\", \"rev\": " + std::to_string(r) + "}";
            Json rev = {{"revision", r},
                        {"sha256", Sha256::hex(bytes)},
                        {"size", bytes.size()},
                        {"min_game_version", "2.0.0"},
                        {"path", "/api/v1/enemies/golem/revisions/" + std::to_string(r) + "/file"}};
            if (withLevels) rev["levels"] = levels;
            revs.push_back(rev);
        }
        return Json{{"format", "cosmic.enemy_revisions"},
                    {"enemies", Json::array({{{"enemy_id", "golem"}, {"current", 2}, {"revisions", revs}}})},
                    {"deleted", Json::array()},
                    {"assets", Json::array()}};
    };
    auto todoOf = [&](const Json& m, const std::string& dir) {
        EnemyRevisionStore store(Paths::userDir() / dir);
        std::vector<std::pair<std::string, int>> out;
        for (const EnemyRevisionFile& f : store.applyManifest(m, "https://test", content, "2.150.0")) out.push_back({f.enemyId, f.revision});
        return out;
    };
    const Json levels = Json::array({{{"level_id", "sylvanox_03"}, {"records", "reset"}}, {{"level_id", "glacior_02"}, {"records", "keep"}}});
    const auto plain = todoOf(manifest(Json(), false), "rev_levels_plain");
    CHECK(plain.size() == 2 && plain[0].first == "golem" && plain[1].second == 2);
    CHECK(todoOf(manifest(levels, true), "rev_levels_listed") == plain);
    // Malformed (another type, unknown entries): the same.
    CHECK(todoOf(manifest(Json("reset"), true), "rev_levels_string") == plain);
    CHECK(todoOf(manifest(Json::array({1, "x", Json::object(), {{"level_id", 5}, {"records", "maybe"}}}), true), "rev_levels_odd") == plain);
}

// 2.224: a boss changed on the site (Config › Boss et gardiens) is played by L'Outremonde, whose files are no level of the
// content: its current revision online, once this game has it; the campaign keeps its bindings; another id, nothing.
TEST_CASE("Enemy revisions: L'Outremonde plays each native's current revision") {
    ContentDatabase content;
    content.reload();
    CHECK(content.isNativeEnemy("deracine"));
    const EnemyDefinition* native = content.enemy("deracine");
    CHECK(native != nullptr);
    std::string bytes = native->toJson().dump(1) + "\n";
    Json j = Json::parse(bytes);
    j["boss"]["phases"].push_back(j["boss"]["phases"].back());
    j["boss"]["phases"].back()["hpThreshold"] = 0.17;
    bytes = j.dump(1) + "\n";
    EnemyRevisionStore store(Paths::userDir() / "rev_outremonde");
    EnemyRevisionFile f;
    f.enemyId = "deracine";
    f.revision = 2;
    f.sha256 = Sha256::hex(bytes);
    f.size = static_cast<int64_t>(bytes.size());
    std::string err;
    CHECK(store.install(content, f, bytes, &err));
    CHECK(err.empty());
    const Json om = {{"outremonde", Json::object()}};
    CHECK(content.enemyBindingOf("outremonde", om).at("deracine") == 2);
    CHECK(content.enemyFor("deracine", content.enemyBindingOf("outremonde", om))->phases.size() == native->phases.size() + 1);
    CHECK(content.enemyBindingOf("outremonde_antichambre", om).count("deracine") == 1);
    CHECK(content.enemyBindingOf("someone_elses_level", om).empty());  // not a level of the content: still nothing
    CHECK(content.enemy("deracine")->phases.size() == native->phases.size());  // the game's own definition stays as it is
}
