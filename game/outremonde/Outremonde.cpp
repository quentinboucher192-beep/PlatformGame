#include "game/outremonde/Outremonde.h"

#include <algorithm>

#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "game/outremonde/ObjetsMonde.h"

namespace cosmic::outremonde {

namespace {

constexpr size_t kMaxIds = 200000;
constexpr size_t kMaxId = 64;
constexpr int kMaxMapCells = 4 << 20;

bool goodId(const std::string& s) { return !s.empty() && s.size() <= kMaxId; }

std::set<std::string> idSet(const Json& j, const char* key) {
    std::set<std::string> out;
    if (const Json a = jfield(j, key); a.is_array())
        for (const Json& v : a)
            if (v.is_string() && goodId(v.get<std::string>()) && out.size() < kMaxIds) out.insert(v.get<std::string>());
    return out;
}

}  // namespace

Layout Layout::of(const LevelData& level) {
    Layout l;
    const Json om = jfield(level.metadata, "outremonde");
    if (!om.is_object()) return l;
    if (const Json rs = jfield(om, "regions"); rs.is_array())
        for (const Json& r : rs)
            if (r.is_object()) l.regions.push_back({jstr(r, "id"), jstr(r, "name"), Color::fromHex(jstr(r, "color"), Color::white())});
    if (const Json rs = jfield(om, "rooms"); rs.is_array())
        for (const Json& r : rs) {
            const Json b = jfield(r, "rect");
            if (!r.is_object() || !b.is_array() || b.size() != 4) continue;
            l.rooms.push_back({jstr(r, "id"), jstr(r, "region"), jstr(r, "kind"),
                               Rect{b[0].get<float>(), b[1].get<float>(), b[2].get<float>(), b[3].get<float>()}});
        }
    return l;
}

int Layout::roomAt(Vec2 p) const {
    for (size_t i = 0; i < rooms.size(); ++i)
        if (rooms[i].rect.contains(p)) return static_cast<int>(i);
    return -1;
}

const Region* Layout::region(const std::string& id) const {
    for (const Region& r : regions)
        if (r.id == id) return &r;
    return nullptr;
}

int Layout::count(const std::string& kind) const {
    return static_cast<int>(std::count_if(rooms.begin(), rooms.end(), [&](const Room& r) { return kind.empty() || r.kind == kind; }));
}

Json Save::toJson() const {
    Json j{{"format", "cosmic.outremonde"}, {"version", 1}, {"visited", visited}, {"taken", taken}, {"powers", powers}, {"checkpoint", balise}};
    // The map as runs of the same value, row by row, starting with cells not seen.
    Json runs = Json::array();
    uint8_t cur = 0;
    int n = 0;
    for (uint8_t v : map) {
        if ((v != 0) != (cur != 0)) {
            runs.push_back(n);
            cur = v ? 1 : 0;
            n = 0;
        }
        ++n;
    }
    runs.push_back(n);
    j["map"] = {{"columns", mapCols}, {"rows", mapRows}, {"runs", std::move(runs)}};
    if (objets.is_object()) j["objets"] = objets;
    return j;
}

Save Save::fromJson(const Json& j) {
    Save s;
    if (!j.is_object()) return s;
    s.visited = idSet(j, "visited");
    s.taken = idSet(j, "taken");
    if (const Json a = jfield(j, "powers"); a.is_array())
        for (const Json& v : a)
            if (v.is_string() && goodId(v.get<std::string>()) && std::find(s.powers.begin(), s.powers.end(), v.get<std::string>()) == s.powers.end() &&
                s.powers.size() < 64)
                s.powers.push_back(v.get<std::string>());
    if (const std::string b = jstr(j, "checkpoint"); goodId(b)) s.balise = b;
    if (const Json o = jfield(j, "objets"); o.is_object()) s.objets = o;
    const Json m = jfield(j, "map");
    const int cols = jget<int>(m, "columns", 0), rows = jget<int>(m, "rows", 0);
    const Json runs = jfield(m, "runs");
    if (cols > 0 && rows > 0 && static_cast<int64_t>(cols) * rows <= kMaxMapCells && runs.is_array()) {
        const size_t total = static_cast<size_t>(cols) * static_cast<size_t>(rows);
        std::vector<uint8_t> cells;
        cells.reserve(total);
        uint8_t v = 0;
        bool ok = true;
        for (const Json& r : runs) {
            const int n = r.is_number_integer() ? r.get<int>() : -1;
            if (n < 0 || cells.size() + static_cast<size_t>(n) > total) {
                ok = false;
                break;
            }
            cells.insert(cells.end(), static_cast<size_t>(n), v);
            v = v ? 0 : 1;
        }
        if (ok && cells.size() == total) {
            s.mapCols = cols;
            s.mapRows = rows;
            s.map = std::move(cells);
        }
    }
    return s;
}

std::filesystem::path Save::file() { return Paths::userDir() / "outremonde.json"; }

Save Save::load() {
    if (auto j = FileUtil::loadJsonIfExists(file())) return fromJson(*j);
    return {};
}

bool Save::write() const { return FileUtil::saveJson(file(), toJson()); }

int Save::visitedOf(const Layout& layout, const std::string& kind) const {
    int n = 0;
    for (const Room& r : layout.rooms)
        if ((kind.empty() || r.kind == kind) && visited.contains(r.id)) ++n;
    return n;
}

bool keptOnceTaken(const LevelObject& o) {
    return o.type == "shard" || o.type == "heart_container" || o.type == "power_unlock" || o.type == "relic" ||
           (o.type == "enemy" && o.prop<bool>("boss", false)) || objetGarde(o);  // étape 2: chests opened, objects taken
}

Start apply(LevelData& level, const Save& s) {
    Start st;
    auto gone = [&](const LevelObject& o) {
        if (s.taken.contains(o.id) && keptOnceTaken(o)) {
            if (resteVisible(o)) return false;  // étape 2: an opened chest stays there, open
            if (o.type == "heart_container") st.hearts += std::max(1, o.prop<int>("hearts", 1));
            if (o.type == "shard") ++st.shards;
            return true;
        }
        // A beaten guardian's combat zone goes with it (its doors stay as they were before the fight: open).
        if (o.type == "combat_zone") {
            const std::string waves = o.propStr("waves");
            if (waves.empty()) return false;
            size_t start = 0;
            while (start <= waves.size()) {
                const size_t end = std::min(waves.find_first_of(",;", start), waves.size());  // ids of a wave, waves
                if (!s.taken.contains(waves.substr(start, end - start))) return false;
                start = end + 1;
            }
            return true;
        }
        return false;
    };
    std::erase_if(level.objects, gone);
    appliquerObjets(level, s);  // étape 2: chests opened, bags left on the ground
    for (const std::string& p : s.powers)
        if (std::find(level.startPowers.begin(), level.startPowers.end(), p) == level.startPowers.end()) level.startPowers.push_back(p);
    if (const LevelObject* cp = s.balise.empty() ? nullptr : level.findObject(s.balise); cp && cp->type == "checkpoint")
        st.spawn = Vec2{cp->rect.center().x, cp->rect.bottom()};
    return st;
}

std::optional<LevelData> loadLevel(std::string* error) {
    const auto file = Paths::dataDir() / kLevelFile;
    auto j = FileUtil::loadJson(file);
    if (!j) {
        if (error) *error = "fichier introuvable : " + Paths::toUtf8(file);
        return std::nullopt;
    }
    return LevelData::fromJson(*j, error);
}

}  // namespace cosmic::outremonde
