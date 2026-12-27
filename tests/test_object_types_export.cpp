// Éditeur du site de gestion (docs/online/SITE.md « Éditeur »): the object types of the game (game/levels/ObjectTypes.cpp)
// exported as JSON in server/src/objectTypes.json, read by the server (the types a level published from the site may
// hold) and by the site (palette, colours, property panel). This test is the exporter: it fails when the file differs
// from the game's definitions and rewrites it with COSMIC_WRITE_OBJECT_TYPES=1.

#include <cmath>
#include "CosmicVersion.h"
#include <cstdlib>
#include <iostream>
#include <map>

#include "engine/core/FileUtil.h"
#include "game/levels/ObjectTypes.h"
#include "game/gameplay/Projectile.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

const char* propTypeName(PropType t) {
    switch (t) {
        case PropType::Bool: return "bool";
        case PropType::Int: return "int";
        case PropType::Float: return "float";
        case PropType::String: return "string";
        case PropType::Text: return "text";
        case PropType::Enum: return "enum";
        case PropType::Color: return "color";
        case PropType::EnemyRef: return "enemy";
        case PropType::PowerRef: return "power";
        case PropType::ObjectRef: return "object";
        case PropType::DecorRef: return "decor";
        case PropType::EffectRef: return "effect";
        case PropType::SoundRef: return "sound";
    }
    return "string";
}

// The game keeps them as float: written with 4 decimals at most (0.1f, not 0.10000000149011612).
double r4(double v) { return std::round(v * 10000.0) / 10000.0; }
Json clean(const Json& v) { return v.is_number_float() ? Json(r4(v.get<double>())) : v; }

/// `since`: the first game version that knows a type or a property, kept from the file written before; a new one gets
/// this game's version. The server computes from it the version a level published from the site needs.
Json exportObjectTypes(const Json& before) {
    std::map<std::string, std::string> since;
    if (before.is_object() && before.contains("types") && before["types"].is_array())
        for (const Json& t : before["types"]) {
            since[jstr(t, "id")] = jstr(t, "since");
            if (t.contains("props") && t["props"].is_array())
                for (const Json& p : t["props"]) since[jstr(t, "id") + "." + jstr(p, "key")] = jstr(p, "since");
        }
    auto sinceOf = [&](const std::string& key) {
        auto it = since.find(key);
        return it != since.end() && !it->second.empty() ? it->second : std::string(COSMIC_VERSION_STRING);
    };
    Json types = Json::array();
    for (const ObjectTypeInfo& t : ObjectTypes::all()) {
        Json props = Json::array();
        for (const PropDef& p : t.props) {
            Json j = {{"key", p.key}, {"label", p.label}, {"type", propTypeName(p.type)}, {"default", clean(p.def)}, {"since", sinceOf(t.id + "." + p.key)}};
            if (p.type == PropType::Int || p.type == PropType::Float) {
                j["min"] = r4(p.min);
                j["max"] = r4(p.max);
                j["step"] = r4(p.step);
            }
            if (!p.options.empty()) j["options"] = p.options;
            if (!p.optionLabels.empty()) j["optionLabels"] = p.optionLabels;
            if (!p.help.empty()) j["help"] = p.help;
            props.push_back(std::move(j));
        }
        types.push_back({{"id", t.id},
                         {"name", t.name},
                         {"category", categoryLabel(t.category)},
                         {"size", {r4(t.defaultSize.x), r4(t.defaultSize.y)}},
                         {"resizable", t.resizable},
                         {"snap", r4(t.snap)},
                         {"color", {t.editorColor.r, t.editorColor.g, t.editorColor.b, t.editorColor.a}},
                         {"layer", t.defaultLayer},
                         {"unique", t.unique},
                         {"help", t.help},
                         {"since", sinceOf(t.id)},
                         {"props", props}});
    }
    return {{"format", "cosmic.object_types"}, {"generator", "tests/test_object_types_export.cpp"}, {"types", types}};
}

}  // namespace

TEST_CASE("Object types: server/src/objectTypes.json is the game's definitions (site editor)") {
    const fs::path file = fs::path(COSMIC_SOURCE_DIR) / "server" / "src" / "objectTypes.json";
    auto have = FileUtil::loadJson(file);
    const Json want = exportObjectTypes(have ? *have : Json());
    const char* write = std::getenv("COSMIC_WRITE_OBJECT_TYPES");
    if (write && std::string(write) == "1") {
        CHECK(FileUtil::saveJson(file, want, 1));
        have = FileUtil::loadJson(file);
    }
    if (!have || *have != want)
        std::cerr << "  server/src/objectTypes.json n'est plus à jour : COSMIC_WRITE_OBJECT_TYPES=1 cosmic_tests \"Object types\"\n";
    CHECK(have.has_value() && *have == want);
    CHECK(want["types"].size() > 50);
}

TEST_CASE("Boss catalogue: server/src/bossCatalog.json holds the game's definitions of every boss (site Config)") {
    // Written by server/scripts/enemies-catalog.mjs; the site opens a boss from this copy when no revision is online,
    // so a stale copy would publish old values over the game's.
    const fs::path root(COSMIC_SOURCE_DIR);
    const auto have = FileUtil::loadJson(root / "server" / "src" / "bossCatalog.json");
    CHECK(have.has_value());
    if (!(have.has_value())) return;
    std::map<std::string, Json> want;
    for (const auto& e : fs::directory_iterator(root / "data" / "enemies")) {
        if (e.path().extension() != ".json") continue;
        const auto d = FileUtil::loadJson(e.path());
        if (d && d->is_object() && d->contains("boss") && (*d)["boss"].is_object()) want[(*d)["id"].get<std::string>()] = *d;
    }
    std::map<std::string, Json> got;
    for (const Json& b : (*have)["bosses"]) got[b["id"].get<std::string>()] = b;
    if (got != want) std::cerr << "  server/src/bossCatalog.json n'est plus à jour : cd server && node scripts/enemies-catalog.mjs\n";
    CHECK(got.size() == want.size());
    CHECK(got == want);
    CHECK(want.size() >= 70);
    // 2.224: the projectile sheets in the game's order (the boss editor's previews).
    Json sheets = Json::array({"animations/projectiles.json"});
    for (const char* more : kMoreProjectiles) sheets.push_back(more);
    CHECK((*have)["projectileSheets"] == sheets);
}

TEST_CASE("Creature catalogue: server/src/creatureCatalog.json holds L'Outremonde's creatures and their attacks (site Config, 2.222)") {
    // Written by server/scripts/enemies-catalog.mjs; the server takes from it the attacks an administrator may choose for
    // a creature, and the band each opens at (« outremondeDes »).
    const fs::path root(COSMIC_SOURCE_DIR);
    const auto have = FileUtil::loadJson(root / "server" / "src" / "creatureCatalog.json");
    CHECK(have.has_value());
    if (!(have.has_value())) return;
    std::map<std::string, Json> want;
    for (const auto& e : fs::directory_iterator(root / "data" / "enemies")) {
        if (e.path().extension() != ".json") continue;
        const auto d = FileUtil::loadJson(e.path());
        if (!d || !d->is_object() || d->contains("boss") || !(*d)["outremonde"].is_string()) continue;
        // 2.223: each attack whole (the site's preview, the attacks another creature borrows), the sheet of its projectile.
        Json attacks = Json::array();
        for (Json a : d->value("attacks", Json::array())) {
            a["name"] = a.value("name", a["id"].get<std::string>());
            a["des"] = a.value("outremondeDes", 0);
            if (a.contains("projectile") && a["projectile"].is_string()) {
                std::vector<std::string> sheets{"animations/projectiles.json"};
                for (const char* more : kMoreProjectiles) sheets.push_back(more);
                for (const std::string& sheet : sheets) {
                    const auto clips = FileUtil::loadJson(root / "assets" / sheet);
                    if (clips && (*clips)["clips"].contains(a["projectile"].get<std::string>())) {
                        a["projectileSheet"] = sheet;
                        break;
                    }
                }
            }
            attacks.push_back(a);
        }
        want[(*d)["id"].get<std::string>()] = {{"id", (*d)["id"]}, {"name", d->value("name", (*d)["id"].get<std::string>())}, {"region", (*d)["outremonde"]},
                                               {"animation", (*d)["animation"]}, {"size", (*d)["size"]}, {"attacks", attacks}};
    }
    std::map<std::string, Json> got;
    for (const Json& c : (*have)["creatures"]) got[c["id"].get<std::string>()] = c;
    if (got != want) std::cerr << "  server/src/creatureCatalog.json n'est plus à jour : cd server && node scripts/enemies-catalog.mjs\n";
    CHECK(got == want);
    CHECK(want.size() >= 40);
}
