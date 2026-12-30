#include "ui/widgets/FolderList.h"

#include <algorithm>
#include <cctype>
#include <tuple>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/EnemyDefinition.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::folders {

namespace {

// What a file of folders may hold (more is ignored: the file is never trusted).
constexpr size_t kMaxLists = 64;
constexpr size_t kMaxFolders = 256;
constexpr size_t kMaxName = 200;

}  // namespace

std::string fold(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0xC3 && i + 1 < s.size()) {
            // À..ÿ (U+00C0..U+00FF): their letter without its accent, as the level editor's searches.
            const unsigned char d = static_cast<unsigned char>(s[++i]);
            const char* map = "aaaaaaaceeeeiiiidnooooo/ouuuuyby";
            out.push_back(map[d & 0x1F]);
            continue;
        }
        if (c == 0xC5 && i + 1 < s.size() && (static_cast<unsigned char>(s[i + 1]) == 0x92 || static_cast<unsigned char>(s[i + 1]) == 0x93)) {
            out += "oe";  // Œ, œ
            ++i;
            continue;
        }
        out.push_back(c < 0x80 ? static_cast<char>(std::tolower(c)) : static_cast<char>(c));
    }
    return out;
}

std::vector<Row> arrange(const std::vector<Entry>& entries, const std::vector<std::string>& order,
                         const std::function<bool(const std::string&)>& isOpen, bool searching) {
    // The folders that hold something: those of `order` first, in its order, then the others alphabetically.
    std::map<std::string, std::vector<size_t>> byFolder;
    for (size_t i = 0; i < entries.size(); ++i) byFolder[entries[i].folder].push_back(i);
    std::vector<std::string> folders;
    for (const std::string& f : order)
        if (byFolder.count(f) && std::find(folders.begin(), folders.end(), f) == folders.end()) folders.push_back(f);
    std::vector<std::string> others;
    for (const auto& [f, items] : byFolder)
        if (std::find(folders.begin(), folders.end(), f) == folders.end()) others.push_back(f);
    std::stable_sort(others.begin(), others.end(), [](const std::string& a, const std::string& b) {
        const std::string fa = fold(a), fb = fold(b);
        return fa != fb ? fa < fb : a < b;
    });
    folders.insert(folders.end(), others.begin(), others.end());

    std::vector<std::string> keys(entries.size());
    for (size_t i = 0; i < entries.size(); ++i) keys[i] = fold(entries[i].name);
    std::vector<Row> rows;
    rows.reserve(folders.size() + entries.size());
    for (const std::string& f : folders) {
        std::vector<size_t>& items = byFolder[f];
        Row h;
        h.header = true;
        h.folder = f;
        h.count = static_cast<int>(items.size());
        h.open = searching || !isOpen || isOpen(f);
        rows.push_back(h);
        if (!h.open) continue;
        std::sort(items.begin(), items.end(), [&](size_t a, size_t b) {
            return std::tie(keys[a], entries[a].name, entries[a].index) < std::tie(keys[b], entries[b].name, entries[b].index);
        });
        for (size_t i : items) {
            Row r;
            r.folder = f;
            r.index = entries[i].index;
            rows.push_back(r);
        }
    }
    return rows;
}

float contentHeight(const std::vector<Row>& rows, float headerH, float itemH, float gap) {
    float h = 0.0f;
    for (const Row& r : rows) h += (r.header ? headerH : itemH) + gap;
    return h;
}

// ------------------------------------------------------------------ the state

bool State::isOpen(const std::string& list, const std::string& folder) const {
    auto it = closed_.find(list);
    return it == closed_.end() || !it->second.count(folder);
}

void State::setOpen(const std::string& list, const std::string& folder, bool open) {
    if (open) {
        auto it = closed_.find(list);
        if (it == closed_.end()) return;
        it->second.erase(folder);
        if (it->second.empty()) closed_.erase(it);
        return;
    }
    if (list.empty() || list.size() > kMaxName || folder.size() > kMaxName) return;
    if (!closed_.count(list) && closed_.size() >= kMaxLists) return;
    std::set<std::string>& c = closed_[list];
    if (c.size() < kMaxFolders) c.insert(folder);
}

Json State::toJson() const {
    Json closed = Json::object();
    for (const auto& [list, set] : closed_) closed[list] = Json(std::vector<std::string>(set.begin(), set.end()));
    return Json{{"version", 1}, {"closed", closed}};
}

State State::fromJson(const Json& j) {
    State s;
    if (!j.is_object()) return s;
    auto c = j.find("closed");
    if (c == j.end() || !c->is_object()) return s;
    for (auto it = c->begin(); it != c->end(); ++it) {
        if (!it.value().is_array()) continue;
        for (const Json& f : it.value())
            if (f.is_string()) s.setOpen(it.key(), f.get<std::string>(), false);
    }
    return s;
}

State State::load(const fs::path& file) {
    try {
        if (auto j = FileUtil::loadJsonIfExists(file)) return fromJson(*j);
    } catch (...) {
        // An unreadable file: every folder open.
    }
    return {};
}

bool State::save(const fs::path& file) const { return FileUtil::writeTextAtomicSoon(file, toJson().dump(1)); }

namespace {
struct Shared {
    State state;
    fs::path user;
    bool loaded = false;
};
Shared& sharedState() {
    static Shared s;
    const fs::path& user = Paths::userDir();
    if (!s.loaded || s.user != user) {
        s.user = user;
        s.state = State::load(stateFile());
        s.loaded = true;
    }
    return s;
}
}  // namespace

fs::path stateFile() { return Paths::userDir() / "editor" / "folders.json"; }

const State& shared() { return sharedState().state; }

void setOpen(const std::string& list, const std::string& folder, bool open) {
    Shared& s = sharedState();
    if (s.state.isOpen(list, folder) == open) return;
    s.state.setOpen(list, folder, open);
    s.state.save(stateFile());
}

// ------------------------------------------------------------------ enemies

namespace {
// The folders of L'Outremonde's regions. Whole literals: tools/i18n/extract.py reads no composed label.
constexpr const char* kRacines = "Outremonde › Racines suspendues";
constexpr const char* kConduits = "Outremonde › Conduits";
constexpr const char* kSables = "Outremonde › Sables creux";
constexpr const char* kForge = "Outremonde › Forge noyée";
constexpr const char* kLacs = "Outremonde › Lacs du dessous";
constexpr const char* kCite = "Outremonde › Cité des engrenages";
constexpr const char* kNuages = "Outremonde › Mer de nuages";
constexpr const char* kJardins = "Outremonde › Jardins à l'envers";
constexpr const char* kArchipel = "Outremonde › Archipel des lunes";
constexpr const char* kGaleries = "Outremonde › Galeries de poussière";
constexpr const char* kCoeur = "Outremonde › Cœur de l'Outremonde";
constexpr const char* kCiel = "Outremonde › Ciel des épaves";
constexpr const char* kCristal = "Outremonde › Cavernes de cristal";
}  // namespace

std::string enemyFolder(const EnemyDefinition& d) {
    // A native of L'Outremonde under its region, its guardian too.
    if (d.outremonde == "racines") return kRacines;
    if (d.outremonde == "conduits") return kConduits;
    if (d.outremonde == "sables") return kSables;
    if (d.outremonde == "forge") return kForge;
    if (d.outremonde == "lacs") return kLacs;
    if (d.outremonde == "cite") return kCite;
    if (d.outremonde == "nuages") return kNuages;
    if (d.outremonde == "jardins") return kJardins;
    if (d.outremonde == "archipel") return kArchipel;
    if (d.outremonde == "galeries") return kGaleries;
    if (d.outremonde == "coeur") return kCoeur;
    if (d.outremonde == "ciel") return kCiel;
    if (d.outremonde == "cristal") return kCristal;
    if (!d.outremonde.empty()) return "Outremonde";  // a region not named here yet
    return d.isBoss ? std::string("Boss") : std::string(familyLabel(d.family));
}

const std::vector<std::string>& enemyFolderOrder() {
    static const std::vector<std::string> v = [] {
        std::vector<std::string> o;
        for (int i = 0; i < static_cast<int>(EnemyFamily::Count); ++i) o.push_back(familyLabel(static_cast<EnemyFamily>(i)));
        o.push_back("Boss");
        o.push_back(kRacines);  // then L'Outremonde, in the order of the world
        o.push_back(kConduits);
        o.push_back(kSables);
        o.push_back(kForge);
        o.push_back(kLacs);
        o.push_back(kCite);
        o.push_back(kNuages);
        o.push_back(kJardins);
        o.push_back(kGaleries);
        o.push_back(kArchipel);
        o.push_back(kCiel);
        o.push_back(kCoeur);  // the last region, the end of the world
        o.push_back(kCristal);
        return o;
    }();
    return v;
}

// ------------------------------------------------------------------ the header row

HeaderLayout headerLayout(UIContext& ui, const Rect& r, const std::string& folder, int count, float size) {
    HeaderLayout L;
    L.chevronSize = ui.s(5);
    L.chevron = {r.x + ui.s(16), r.center().y};
    // The count at the right, measured; the name in the room left of it (smaller letters, then « … »).
    L.countSize = std::max(10.0f, size - 1.0f);
    L.countText = std::to_string(std::max(0, count));
    const float cw = ui.text().measure(L.countText, FontFace::Bold, ui.s(L.countSize)).x;
    L.count = {r.right() - ui.s(12) - cw, r.y, cw, r.h};
    const float x = r.x + ui.s(30);
    const float room = std::max(0.0f, L.count.x - ui.s(12) - x);
    L.nameSize = size;
    L.name = {x, r.y, 0.0f, r.h};
    if (room < ui.text().measure("…", FontFace::Bold, ui.s(size * 0.8f)).x) return L;  // not even « … »: the count alone
    L.nameSize = ui.fitFont(folder, FontFace::Bold, size, room, 0.8f);
    L.nameShown = ui.elide(folder, FontFace::Bold, L.nameSize, room);
    const float nw = std::min(room, ui.text().measure(L.nameShown, FontFace::Bold, ui.s(L.nameSize)).x);
    L.name = {x, r.y, nw, r.h};
    return L;
}

bool header(UIContext& ui, const std::string& name, const Rect& r, const std::string& folder, int count, bool open, const HeaderOptions& o) {
    bool hovered = false;
    const bool activated = o.interactive && ui.hotspot(name, r, &hovered);
    if (!o.visible) return activated;
    const bool focus = o.interactive && ui.focused(name);
    const bool lit = hovered || focus;
    ui.r().fillRoundedRect(r, ui.s(6), lit ? Color{30, 44, 82, 245} : Color{13, 19, 40, 240});
    ui.r().drawRoundedRect(r, ui.s(6), ui.theme().accent.withAlphaF(focus ? 0.65f : hovered ? 0.45f : 0.2f), std::max(1.0f, ui.s(1)));
    const HeaderLayout L = headerLayout(ui, r, folder, count, o.size);
    // The chevron (the fonts have no such glyph): ▾ open, ▸ closed.
    const Vec2 c = L.chevron;
    const float s = L.chevronSize;
    const Color cc = ui.theme().accent;
    if (open) ui.r().fillTriangle({c.x - s, c.y - s * 0.5f}, {c.x + s, c.y - s * 0.5f}, {c.x, c.y + s * 0.6f}, cc);
    else ui.r().fillTriangle({c.x - s * 0.5f, c.y - s}, {c.x - s * 0.5f, c.y + s}, {c.x + s * 0.6f, c.y}, cc);
    ui.label(L.nameShown, {L.name.x, r.center().y}, L.nameSize, lit ? Color::white() : ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
    ui.label(L.countText, {L.count.x, r.center().y}, L.countSize, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
    if (activated) ui.app().resources().playSound("sounds/ui_move.wav", 0.5f);
    return activated;
}

}  // namespace cosmic::folders
