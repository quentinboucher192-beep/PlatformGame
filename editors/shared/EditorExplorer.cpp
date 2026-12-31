// The editors' explorer (EditorExplorer.h): the player's virtual folders (Store), the tree's rows (flatten) and the
// explorer on the screen (View): filter box, rows measured and drawn one after another, keyboard / gamepad / mouse.

#include "editors/shared/EditorExplorer.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <set>

#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "ui/widgets/FolderList.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::explorer {

namespace {

constexpr size_t kMaxSections = 32, kMaxSectionId = 64;
constexpr size_t kMaxFolders = 200;   // per section
constexpr size_t kMaxItems = 5000;    // filed in a folder, per section
constexpr size_t kMaxRef = 200;       // an item's id, a recent ref
constexpr size_t kMaxRecent = 30;
constexpr size_t kMaxName = 60, kMaxDepth = 6, kMaxPath = 300;
constexpr size_t kMovePage = 14;      // folders per « Déplacer vers… » menu

const std::vector<std::string> kNone;

bool validUtf8(const std::string& s) {
    size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        size_t n = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 0;
        if (n == 0 || i + n > s.size()) return false;
        for (size_t k = 1; k < n; ++k)
            if ((static_cast<unsigned char>(s[i + k]) & 0xC0) != 0x80) return false;
        i += n;
    }
    return true;
}

/// One folder's name: 1 to 60 bytes of UTF-8, no control character, no « / », no space at either end, not « . » nor « .. ».
bool validName(const std::string& n) {
    if (n.empty() || n.size() > kMaxName || n == "." || n == ".." || n.front() == ' ' || n.back() == ' ') return false;
    for (unsigned char c : n)
        if (c < 0x20 || c == 0x7F || c == '/' || c == '\\') return false;
    return validUtf8(n);
}

std::vector<std::string> splitPath(const std::string& p) {
    std::vector<std::string> out;
    size_t a = 0;
    while (true) {
        const size_t b = p.find('/', a);
        out.push_back(p.substr(a, b == std::string::npos ? std::string::npos : b - a));
        if (b == std::string::npos) break;
        a = b + 1;
    }
    return out;
}

std::vector<std::string> words(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : folders::fold(s)) {
        if (c == ' ' || c == '\t') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

std::string trimmed(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
    return s.substr(a, b - a);
}

std::string join(const std::string& parent, const std::string& name) { return parent.empty() ? name : parent + "/" + name; }

/// A folder's path as the player reads it: « A › B ».
std::string pathShown(const std::string& p) {
    std::string out;
    for (const std::string& part : splitPath(p)) out += (out.empty() ? "" : " › ") + part;
    return out;
}

/// A name between quotes, French or English typography.
std::string quoted(const std::string& n) { return i18n::language() == Language::French ? "« " + n + " »" : "\"" + n + "\""; }

void crossMark(UIContext& ui, Vec2 c, float s, Color col) {
    HudArt art(ui.r(), ui.app().resources());
    const float h = s * 0.5f, t = std::max(1.2f, ui.s(1.8f));
    art.line({c.x - h, c.y - h}, {c.x + h, c.y + h}, t, col);
    art.line({c.x - h, c.y + h}, {c.x + h, c.y - h}, t, col);
}

/// ▾ open, ▸ closed (the fonts have no such glyph).
void openChevron(UIContext& ui, Vec2 c, float s, bool open, Color col) {
    HudArt art(ui.r(), ui.app().resources());  // the frame « pointe » of ui/hud_parts.png
    if (open) art.spike({c.x, c.y - s * 0.5f}, {c.x, c.y + s * 0.6f}, 2.0f * s, col);
    else art.spike({c.x - s * 0.5f, c.y}, {c.x + s * 0.6f, c.y}, 2.0f * s, col);
}

/// A small folder pictogram in `b`.
void folderGlyph(UIContext& ui, const Rect& b, Color col) {
    HudArt art(ui.r(), ui.app().resources());
    const float tab = b.h * 0.28f;
    art.panel({b.x, b.y, b.w * 0.45f, tab + ui.s(2)}, ui.s(1.5f), col.withAlphaF(0.85f));
    art.panel({b.x, b.y + tab, b.w, b.h - tab}, ui.s(2), col);
}

/// An item without a picture: a small framed scene (two platforms) in its colour.
void itemGlyph(UIContext& ui, const Rect& b, Color col) {
    HudArt art(ui.r(), ui.app().resources());
    art.panel(b, ui.s(4), Color{10, 16, 34, 255});
    art.rim(b, ui.s(4), col.withAlphaF(0.7f), std::max(1.0f, ui.s(1.2f)));
    const float t = std::max(2.0f, b.h * 0.12f);
    art.flat({b.x + b.w * 0.14f, b.y + b.h * 0.66f, b.w * 0.34f, t}, 0.0f, col.withAlphaF(0.9f));
    art.flat({b.x + b.w * 0.56f, b.y + b.h * 0.42f, b.w * 0.30f, t}, 0.0f, col.withAlphaF(0.9f));
    art.dot({b.x + b.w * 0.30f, b.y + b.h * 0.50f}, std::max(1.5f, b.h * 0.09f), col);
}

}  // namespace

// ------------------------------------------------------------------ paths

bool validFolderPath(const std::string& path) {
    if (path.empty() || path.size() > kMaxPath) return false;
    const std::vector<std::string> parts = splitPath(path);
    if (parts.size() > kMaxDepth) return false;
    for (const std::string& p : parts)
        if (!validName(p)) return false;
    return true;
}

std::string parentOf(const std::string& path) {
    const size_t k = path.rfind('/');
    return k == std::string::npos ? std::string{} : path.substr(0, k);
}

std::string leafOf(const std::string& path) {
    const size_t k = path.rfind('/');
    return k == std::string::npos ? path : path.substr(k + 1);
}

bool within(const std::string& path, const std::string& folder) {
    if (folder.empty()) return true;
    return path == folder || (path.size() > folder.size() && path.compare(0, folder.size(), folder) == 0 && path[folder.size()] == '/');
}

// ------------------------------------------------------------------ store

const std::vector<std::string>& Store::folders(const std::string& section) const {
    const auto it = folders_.find(section);
    return it == folders_.end() ? kNone : it->second;
}

bool Store::hasFolder(const std::string& section, const std::string& path) const {
    const std::vector<std::string>& f = folders(section);
    return std::binary_search(f.begin(), f.end(), path);
}

bool Store::addFolder(const std::string& section, const std::string& path) {
    if (section.empty() || section.size() > kMaxSectionId || !validFolderPath(path)) return false;
    if (!folders_.count(section) && folders_.size() >= kMaxSections) return false;
    std::vector<std::string> need;
    for (std::string p = path; !p.empty(); p = parentOf(p))
        if (!hasFolder(section, p)) need.push_back(p);
    if (need.empty()) return true;
    std::vector<std::string>& f = folders_[section];
    if (f.size() + need.size() > kMaxFolders) {
        if (f.empty()) folders_.erase(section);
        return false;
    }
    for (const std::string& p : need) f.insert(std::lower_bound(f.begin(), f.end(), p), p);
    return true;
}

bool Store::renameFolder(const std::string& section, const std::string& path, const std::string& name, std::string* renamed) {
    if (!validName(name) || !hasFolder(section, path)) return false;
    const std::string to = join(parentOf(path), name);
    if (to == path) {
        if (renamed) *renamed = to;
        return true;
    }
    if (hasFolder(section, to)) return false;
    std::vector<std::string> next;
    for (const std::string& p : folders_[section]) {
        if (!within(p, path)) {
            next.push_back(p);
            continue;
        }
        const std::string q = to + p.substr(path.size());
        if (!validFolderPath(q)) return false;  // a sub-folder would be too long
        next.push_back(q);
    }
    std::sort(next.begin(), next.end());
    next.erase(std::unique(next.begin(), next.end()), next.end());
    folders_[section] = std::move(next);
    if (auto it = items_.find(section); it != items_.end())
        for (auto& [id, folder] : it->second)
            if (within(folder, path)) folder = to + folder.substr(path.size());
    if (renamed) *renamed = to;
    return true;
}

void Store::removeFolder(const std::string& section, const std::string& path) {
    if (!hasFolder(section, path)) return;
    const std::string up = parentOf(path);
    auto moveUp = [&](const std::string& p) {
        if (p == path) return up;
        return join(up, p.substr(path.size() + 1));
    };
    std::vector<std::string> next;
    for (const std::string& p : folders_[section]) {
        if (p == path) continue;
        next.push_back(within(p, path) ? moveUp(p) : p);
    }
    std::sort(next.begin(), next.end());
    next.erase(std::unique(next.begin(), next.end()), next.end());
    if (next.empty()) folders_.erase(section);
    else folders_[section] = std::move(next);
    if (auto it = items_.find(section); it != items_.end()) {
        for (auto i = it->second.begin(); i != it->second.end();) {
            if (within(i->second, path)) i->second = moveUp(i->second);
            if (i->second.empty()) i = it->second.erase(i);
            else ++i;
        }
        if (it->second.empty()) items_.erase(it);
    }
}

std::vector<std::string> Store::itemsWithin(const std::string& section, const std::string& path) const {
    std::vector<std::string> out;
    const auto it = items_.find(section);
    if (it == items_.end() || path.empty()) return out;
    for (const auto& [id, folder] : it->second)
        if (within(folder, path) && hasFolder(section, folder)) out.push_back(id);
    return out;
}

std::string Store::freeName(const std::string& section, const std::string& parent, const std::string& base) const {
    for (int n = 1; n < 1000; ++n) {
        const std::string name = n == 1 ? base : base + " " + std::to_string(n);
        if (!hasFolder(section, join(parent, name))) return name;
    }
    return base;
}

std::string Store::folderOf(const std::string& section, const std::string& itemId) const {
    const auto it = items_.find(section);
    if (it == items_.end()) return {};
    const auto f = it->second.find(itemId);
    if (f == it->second.end() || !hasFolder(section, f->second)) return {};
    return f->second;
}

bool Store::setFolder(const std::string& section, const std::string& itemId, const std::string& path) {
    if (itemId.empty() || itemId.size() > kMaxRef || !validUtf8(itemId)) return false;
    if (path.empty()) {
        forget(section, itemId);
        return true;
    }
    if (!hasFolder(section, path)) return false;
    auto& m = items_[section];
    if (!m.count(itemId) && m.size() >= kMaxItems) return false;
    m[itemId] = path;
    return true;
}

void Store::forget(const std::string& section, const std::string& itemId) {
    const auto it = items_.find(section);
    if (it == items_.end()) return;
    it->second.erase(itemId);
    if (it->second.empty()) items_.erase(it);
}

void Store::touchRecent(const std::string& ref, size_t keep) {
    if (ref.empty() || ref.size() > kMaxRef || !validUtf8(ref)) return;
    forgetRecent(ref);
    recent_.insert(recent_.begin(), ref);
    recent_.resize(std::min({recent_.size(), keep, kMaxRecent}));
}

void Store::forgetRecent(const std::string& ref) { recent_.erase(std::remove(recent_.begin(), recent_.end(), ref), recent_.end()); }

Json Store::toJson() const {
    Json j = Json::object();
    Json f = Json::object();
    for (const auto& [section, list] : folders_)
        if (!list.empty()) f[section] = list;
    Json it = Json::object();
    for (const auto& [section, m] : items_) {
        if (m.empty()) continue;
        Json o = Json::object();
        for (const auto& [id, path] : m) o[id] = path;
        it[section] = std::move(o);
    }
    j["folders"] = std::move(f);
    j["items"] = std::move(it);
    j["recent"] = recent_;
    return j;
}

Store Store::fromJson(const Json& j) {
    Store s;
    if (!j.is_object()) return s;
    if (auto f = j.find("folders"); f != j.end() && f->is_object()) {
        for (auto it = f->begin(); it != f->end(); ++it) {
            if (!it.value().is_array()) continue;
            for (const Json& p : it.value())
                if (p.is_string()) s.addFolder(it.key(), p.get<std::string>());
        }
    }
    if (auto f = j.find("items"); f != j.end() && f->is_object()) {
        for (auto it = f->begin(); it != f->end(); ++it) {
            if (!it.value().is_object() || !s.folders_.count(it.key())) continue;
            for (auto e = it.value().begin(); e != it.value().end(); ++e)
                if (e.value().is_string()) s.setFolder(it.key(), e.key(), e.value().get<std::string>());
        }
    }
    if (auto r = j.find("recent"); r != j.end() && r->is_array()) {
        for (const Json& e : *r) {
            if (!e.is_string() || s.recent_.size() >= kMaxRecent) continue;
            const std::string ref = e.get<std::string>();
            if (ref.empty() || ref.size() > kMaxRef || !validUtf8(ref)) continue;
            if (std::find(s.recent_.begin(), s.recent_.end(), ref) == s.recent_.end()) s.recent_.push_back(ref);
        }
    }
    return s;
}

fs::path Store::file() { return Paths::userDir() / "editor" / "explorer.json"; }

Store Store::load(const std::string& scope) {
    try {
        if (auto j = FileUtil::loadJsonIfExists(file()); j && j->is_object()) {
            if (auto it = j->find(scope); it != j->end()) return fromJson(*it);
        }
    } catch (...) {
        // Unreadable: no folder, every item at its section's root.
    }
    return {};
}

void Store::save(const std::string& scope) const {
    // The other editors' parts kept as they are (each reads its own part, never trusting it).
    Json whole = Json::object();
    try {
        if (auto j = FileUtil::loadJsonIfExists(file()); j && j->is_object()) whole = *j;
    } catch (...) {
    }
    whole["version"] = 1;
    whole[scope] = toJson();
    std::error_code ec;
    fs::create_directories(file().parent_path(), ec);
    FileUtil::writeTextAtomicSoon(file(), whole.dump(1));
}

// ------------------------------------------------------------------ flatten

std::vector<Row> flatten(const std::vector<Section>& sections, const std::vector<Item>& items, const Store& store,
                         const std::function<bool(const std::string& key)>& isOpen, const std::string& filter) {
    std::vector<Row> rows;
    const std::vector<std::string> want = words(filter);
    const bool searching = !want.empty();
    auto shown = [](const std::string& t, bool verbatim) { return verbatim ? t : i18n::tr(t); };
    for (const Section& s : sections) {
        struct Entry {
            int index;
            std::string folder;
        };
        std::vector<Entry> mine;
        for (size_t i = 0; i < items.size(); ++i) {
            const Item& it = items[i];
            if (it.section != s.id) continue;
            const std::string folder = s.userFolders ? store.folderOf(s.id, it.id) : (validFolderPath(it.folder) ? it.folder : std::string{});
            if (searching) {
                const bool fv = s.userFolders || s.verbatimFolders;
                const std::string hay = folders::fold(shown(it.name, it.verbatim)) + '\n' + folders::fold(it.name) + '\n' + folders::fold(it.detail) + '\n' +
                                        folders::fold(it.search) + '\n' + folders::fold(shown(folder, fv)) + '\n' + folders::fold(folder);
                bool all = true;
                for (const std::string& w : want) all = all && hay.find(w) != std::string::npos;
                if (!all) continue;
            }
            mine.push_back({static_cast<int>(i), folder});
        }
        if (searching && mine.empty()) continue;  // nothing found there: the section is hidden
        std::set<std::string> all;
        if (s.userFolders && !searching)
            for (const std::string& f : store.folders(s.id)) all.insert(f);
        std::map<std::string, int> count;
        for (const Entry& e : mine)
            for (std::string p = e.folder; !p.empty(); p = parentOf(p)) {
                all.insert(p);
                ++count[p];
            }
        Row head;
        head.kind = Row::Kind::Section;
        head.depth = 0;
        head.key = "s:" + s.id;
        head.section = s.id;
        head.label = s.title;
        head.count = static_cast<int>(mine.size());
        head.open = searching || isOpen(head.key);
        head.user = s.userFolders;
        rows.push_back(head);
        if (!head.open) continue;
        if (mine.empty() && all.empty()) {
            if (!s.empty.empty()) {
                Row e;
                e.kind = Row::Kind::Empty;
                e.depth = 1;
                e.key = "e:" + s.id;
                e.section = s.id;
                e.label = s.empty;
                rows.push_back(e);
            }
            continue;
        }
        const bool folderWords = s.userFolders || s.verbatimFolders;
        auto rank = [&](const std::string& f) {
            const auto k = std::find(s.folderOrder.begin(), s.folderOrder.end(), f);
            return k == s.folderOrder.end() ? s.folderOrder.size() : static_cast<size_t>(k - s.folderOrder.begin());
        };
        auto childrenOf = [&](const std::string& parent) {
            std::vector<std::string> out;
            for (const std::string& f : all)
                if (parentOf(f) == parent) out.push_back(f);
            std::stable_sort(out.begin(), out.end(), [&](const std::string& a, const std::string& b) {
                const size_t ra = rank(a), rb = rank(b);
                if (ra != rb) return ra < rb;
                const std::string fa = folders::fold(shown(leafOf(a), folderWords)), fb = folders::fold(shown(leafOf(b), folderWords));
                if (fa != fb) return fa < fb;
                return a < b;
            });
            return out;
        };
        auto itemsIn = [&](const std::string& folder) {
            std::vector<std::pair<std::string, int>> keyed;  // its sort key (folded, as shown), its index
            for (const Entry& e : mine)
                if (e.folder == folder) {
                    const Item& it = items[static_cast<size_t>(e.index)];
                    keyed.emplace_back(s.ordered ? std::string{} : folders::fold(shown(it.name, it.verbatim)), e.index);
                }
            if (!s.ordered)
                std::stable_sort(keyed.begin(), keyed.end(), [&](const auto& a, const auto& b) {
                    if (a.first != b.first) return a.first < b.first;
                    const Item& ia = items[static_cast<size_t>(a.second)];
                    const Item& ib = items[static_cast<size_t>(b.second)];
                    if (ia.name != ib.name) return ia.name < ib.name;
                    return ia.id < ib.id;
                });
            std::vector<int> out;
            for (const auto& k : keyed) out.push_back(k.second);
            return out;
        };
        std::function<void(const std::string&, int)> emit = [&](const std::string& parent, int depth) {
            for (const std::string& f : childrenOf(parent)) {
                Row r;
                r.kind = Row::Kind::Folder;
                r.depth = depth;
                r.key = "f:" + s.id + ":" + f;
                r.section = s.id;
                r.folder = f;
                r.label = leafOf(f);
                r.count = count[f];
                r.open = searching || isOpen(r.key);
                r.user = s.userFolders;
                r.verbatim = folderWords;
                rows.push_back(r);
                if (r.open) emit(f, depth + 1);
            }
            for (int i : itemsIn(parent)) {
                Row r;
                r.kind = Row::Kind::Item;
                r.depth = depth;
                r.key = "i:" + items[static_cast<size_t>(i)].id;
                r.section = s.id;
                r.folder = parent;
                r.label = items[static_cast<size_t>(i)].name;
                r.item = i;
                rows.push_back(r);
            }
        };
        emit("", 1);
    }
    return rows;
}

// ------------------------------------------------------------------ view

bool View::startState(const std::string& key) const {
    std::string k;
    if (key.rfind("s:", 0) == 0) k = key;
    else if (key.rfind("f:", 0) == 0) k = "f:" + key.substr(2, key.find(':', 2) - 2);
    else return true;
    const auto it = startOpen_.find(k);
    return it == startOpen_.end() ? true : it->second;
}

bool View::isOpen(const std::string& key) const {
    // folders.json keeps the rows that differ from their start state ("closed" for a row that starts open).
    const bool differs = !folders::isOpen(list(), key);
    return startState(key) != differs;
}

void View::setOpen(const std::string& key, bool open) {
    if (isOpen(key) == open) return;
    folders::setOpen(list(), key, open == startState(key));
}

void View::load() { store_ = Store::load(scope_); }

const Item* View::selectedItem(const std::vector<Item>& items) const {
    if (selected_.rfind("i:", 0) != 0) return nullptr;
    const std::string id = selected_.substr(2);
    for (const Item& it : items)
        if (it.id == id) return &it;
    return nullptr;
}

void View::reveal(const std::string& itemId, const std::vector<Item>& items) {
    for (const Item& it : items) {
        if (it.id != itemId) continue;
        std::string folder = store_.folderOf(it.section, it.id);
        if (folder.empty()) folder = it.folder;
        setOpen("s:" + it.section, true);
        for (std::string p = folder; !p.empty(); p = parentOf(p)) setOpen("f:" + it.section + ":" + p, true);
        selected_ = revealKey_ = "i:" + it.id;
        return;
    }
}

shell::MenuItem View::newFolderCommand(const std::string& section, const std::string& parent) {
    const bool room = parent.empty() || splitPath(parent).size() < kMaxDepth;
    return shell::command("newfolder", "Nouveau dossier", "", [this, section, parent] {
        const std::string name = store_.freeName(section, parent, i18n::tr("Nouveau dossier"));
        const std::string path = join(parent, name);
        if (!store_.addFolder(section, path)) {
            notify("Impossible de créer ce dossier (trop de dossiers ou trop profond).");
            return;
        }
        save();
        setOpen("s:" + section, true);
        if (!parent.empty()) setOpen("f:" + section + ":" + parent, true);
        const std::string key = "f:" + section + ":" + path;
        selected_ = revealKey_ = key;
        startRename(key);
    }, room);
}

shell::MenuItem View::renameCommand(const std::string& rowKey, bool enabled) {
    return shell::command("rename", "Renommer", "F2", [this, rowKey] { startRename(rowKey); }, enabled);
}

void View::startRename(const std::string& rowKey) {
    renameKey_ = rowKey;
    renameText_.clear();
    renameStart_ = true;
    selected_ = revealKey_ = rowKey;
}

shell::MenuItem View::moveToCommand(EditorShell& shell, const Item& item) {
    const std::string section = item.section, id = item.id;
    const bool can = !item.readOnly && (!store_.folders(section).empty() || !store_.folderOf(section, id).empty());
    return shell::command("move", "Déplacer vers…", "", [this, &shell, section, id] {
        // Opened in the current folder's parent: its neighbours first.
        browseMove(shell, section, id, parentOf(store_.folderOf(section, id)), 0);
    }, can);
}

void View::browseMove(EditorShell& shell, const std::string& section, const std::string& itemId, const std::string& folder, size_t page) {
    const std::string current = store_.folderOf(section, itemId);
    std::vector<shell::MenuItem> m;
    auto moveTo = [this, section, itemId](const std::string& to) {
        if (!store_.setFolder(section, itemId, to)) return;
        save();
        setOpen("s:" + section, true);
        for (std::string p = to; !p.empty(); p = parentOf(p)) setOpen("f:" + section + ":" + p, true);
        selected_ = revealKey_ = "i:" + itemId;
    };
    // Here: the section's root or this folder.
    if (folder.empty()) {
        const auto t = titles_.find(section);
        m.push_back(shell::toggle("here", t == titles_.end() ? std::string("Racine") : t->second, "", current.empty(), [moveTo] { moveTo(""); }));
    } else {
        shell::MenuItem here = shell::toggle("here", pathShown(folder), "", current == folder, [moveTo, folder] { moveTo(folder); });
        here.verbatim = true;
        m.push_back(here);
        m.push_back(shell::command("toparent", "‹ Dossier parent", "", [this, &shell, section, itemId, folder] {
            browseMove(shell, section, itemId, parentOf(folder), 0);
        }));
    }
    std::vector<std::string> children;
    for (const std::string& f : store_.folders(section))
        if (parentOf(f) == folder) children.push_back(f);
    std::stable_sort(children.begin(), children.end(), [](const std::string& a, const std::string& b) {
        const std::string fa = folders::fold(leafOf(a)), fb = folders::fold(leafOf(b));
        return fa != fb ? fa < fb : a < b;
    });
    const size_t pages = std::max<size_t>(1, (children.size() + kMovePage - 1) / kMovePage);
    page = std::min(page, pages - 1);
    if (!children.empty()) m.push_back(shell::separator());
    for (size_t i = page * kMovePage; i < children.size() && i < (page + 1) * kMovePage; ++i) {
        const std::string f = children[i];
        bool deeper = false;
        for (const std::string& g : store_.folders(section)) deeper = deeper || parentOf(g) == f;
        shell::MenuItem e;
        if (deeper) {
            // A folder holding others: a step further down (it is offered as the first choice there).
            e = shell::command("f" + std::to_string(i), leafOf(f) + "  ›", "", [this, &shell, section, itemId, f] {
                browseMove(shell, section, itemId, f, 0);
            });
        } else {
            e = shell::toggle("f" + std::to_string(i), leafOf(f), "", current == f, [moveTo, f] { moveTo(f); });
        }
        e.verbatim = true;
        m.push_back(e);
    }
    if (pages > 1)
        m.push_back(shell::command("more", "Dossiers suivants…", "", [this, &shell, section, itemId, folder, page, pages] {
            browseMove(shell, section, itemId, folder, (page + 1) % pages);
        }));
    m.push_back(shell::separator());
    const bool room = folder.empty() || splitPath(folder).size() < kMaxDepth;
    m.push_back(shell::command("new", "Nouveau dossier ici", "", [this, section, itemId, folder, moveTo] {
        const std::string name = store_.freeName(section, folder, i18n::tr("Nouveau dossier"));
        const std::string path = join(folder, name);
        if (!store_.addFolder(section, path)) {
            notify("Impossible de créer ce dossier (trop de dossiers ou trop profond).");
            return;
        }
        moveTo(path);
        startRename("f:" + section + ":" + path);
    }, room));
    shell.context.open(menuAt_, std::move(m), ui_ ? !ui_->usingPointer() : false);
}

std::vector<shell::MenuItem> View::folderCommands(EditorShell& shell, const Row& row) {
    std::vector<shell::MenuItem> m;
    if (row.kind != Row::Kind::Folder || !row.user) return m;
    m.push_back(newFolderCommand(row.section, row.folder));
    m.push_back(renameCommand(row.key));
    m.push_back(shell::separator());
    shell::MenuItem del = shell::command("deletefolder", "Supprimer le dossier…", "Suppr",
                                         [this, &shell, section = row.section, path = row.folder] { deleteFolder(shell, section, path); });
    del.danger = true;
    m.push_back(del);
    return m;
}

void View::deleteFolder(EditorShell& shell, const std::string& section, const std::string& path) {
    if (!store_.hasFolder(section, path)) return;
    auto remove = [this, section, path] {
        store_.removeFolder(section, path);
        save();
        const std::string up = parentOf(path), prefix = "f:" + section + ":";
        if (selected_.rfind(prefix, 0) == 0 && within(selected_.substr(prefix.size()), path)) selected_ = up.empty() ? "s:" + section : prefix + up;
    };
    bool subFolders = false;
    for (const std::string& f : store_.folders(section)) subFolders = subFolders || (f != path && within(f, path));
    if (store_.itemsWithin(section, path).empty() && !subFolders) {
        remove();
        return;
    }
    // Something inside: asked first. Nothing is deleted on the disk, its content goes one folder up.
    const std::string text = quoted(leafOf(path)) + "\n" +
                             i18n::tr("Ce qu'il contient retourne dans le dossier au-dessus. Aucun fichier n'est supprimé.");
    std::vector<shell::ConfirmButton> b;
    b.push_back({"Supprimer le dossier", remove, false, true, false});  // the buttons' labels: French, translated when drawn
    b.push_back({"Annuler", {}, true, false, true});
    shell.confirm.open(i18n::tr("Supprimer le dossier ?"), text, std::move(b), true);
}

void View::openMenu(EditorShell& shell, const Row& row, const Item* item, Vec2 at, bool keyboard, const Callbacks& cb) {
    std::vector<shell::MenuItem> m;
    if (row.kind == Row::Kind::Folder && row.user) m = folderCommands(shell, row);
    else if (row.kind == Row::Kind::Section && row.user) m.push_back(newFolderCommand(row.section, ""));
    if (cb.menu) cb.menu(row, item, m);
    if (m.empty()) return;
    menuAt_ = at;
    shell.context.open(at, std::move(m), keyboard);
}

void View::draw(UIContext& ui, EditorShell& shell, const Rect& r, const std::vector<Section>& sections, const std::vector<Item>& items,
                const Callbacks& cb) {
    HudArt art(ui.r(), ui.app().resources());
    ui_ = &ui;
    notify_ = cb.notify;
    InputManager& in = ui.input();
    const Vec2 mouse = in.mousePos();
    const bool live = ui.acceptsInput();
    for (const Section& s : sections) {
        startOpen_["s:" + s.id] = s.startOpen;
        startOpen_["f:" + s.id] = s.foldersStartOpen;
        titles_[s.id] = s.title;
    }
    // The keys are the explorer's once it was clicked (or reached by the keyboard / gamepad), until a click elsewhere.
    if (live && (in.mousePressed(SDL_BUTTON_LEFT) || in.mousePressed(SDL_BUTTON_RIGHT))) keysActive_ = r.contains(mouse);
    focusInside_ = false;
    ui.pushId("explorer." + scope_);

    // ---- the filter box (and its « × » once something is typed)
    const float fh = ui.s(36), gap = ui.s(6);
    const bool typed = !filter.empty();
    const Rect field{r.x, r.y, r.w - (typed ? fh + gap : 0.0f), fh};
    if (focusFilter_) {
        if (focusFilterEdit_) ui.editText("filter");
        else ui.setFocus("filter");
        focusFilter_ = false;
        keysActive_ = true;
    }
    ui.textField("filter", field, filter, "Filtrer…", 60);
    if (ui.focused("filter")) focusInside_ = true;
    if (typed) {
        const Rect clear{field.right() + gap, r.y, fh, fh};
        bool hovered = false;
        if (ui.hotspot("clear", clear, &hovered)) filter.clear();
        const bool lit = hovered || ui.focused("clear");
        art.panel(clear, ui.s(6), lit ? Color{36, 56, 96, 245} : Color{14, 20, 38, 235});
        art.rim(clear, ui.s(6), ui.theme().accent.withAlphaF(lit ? 0.7f : 0.3f), std::max(1.0f, ui.s(1)));
        crossMark(ui, clear.center(), ui.s(11), lit ? Color::white() : ui.theme().textDim);
    }
    const bool searching = !words(filter).empty();

    // ---- drag and drop: the drop happens when the button is released (the rows below see `dropped`)
    std::string dragSection;
    for (const Item& it : items)
        if (it.id == dragItem_) dragSection = it.section;
    bool dropped = false;
    if (!dragItem_.empty()) {
        if (!in.mouseDown(SDL_BUTTON_LEFT) || dragSection.empty()) {
            if (dragging_) {
                dropped = true;
                if (dropPrev_ && dropSection_ == dragSection && store_.folderOf(dragSection, dragItem_) != dropFolder_) {
                    if (store_.setFolder(dragSection, dragItem_, dropFolder_)) {
                        save();
                        selected_ = "i:" + dragItem_;
                        ui.app().resources().playSound("sounds/ui_confirm.wav", 0.5f);
                    }
                }
            }
            dragItem_.clear();
            dragging_ = false;
        } else if (!dragging_ && (mouse - dragFrom_).length() > ui.s(10)) {
            dragging_ = true;
        }
    }
    dropValid_ = false;

    // ---- the tree
    const Rect list{r.x, r.y + fh + gap, r.w, std::max(0.0f, r.h - fh - gap)};
    const std::vector<Row> rows = flatten(sections, items, store_, [this](const std::string& k) { return isOpen(k); }, filter);
    auto heightOf = [&](const Row& row) {
        switch (row.kind) {
            case Row::Kind::Section: return ui.s(32);
            case Row::Kind::Folder: return ui.s(30);
            case Row::Kind::Item: return ui.s(48);
            default: return ui.s(28);
        }
    };
    const float rowGap = ui.s(2);
    std::vector<float> ys(rows.size());
    float contentH = 0.0f;
    for (size_t i = 0; i < rows.size(); ++i) {
        ys[i] = contentH;
        contentH += heightOf(rows[i]) + rowGap;
    }
    // A row asked to be shown (opened, created, revealed): scrolled to, and focused from the keyboard / gamepad.
    if (!revealKey_.empty()) {
        for (size_t i = 0; i < rows.size(); ++i)
            if (rows[i].key == revealKey_) {
                ui.setScroll("tree", std::max(0.0f, ys[i] - list.h * 0.4f));
                if (!ui.usingPointer() && rows[i].kind != Row::Kind::Empty && renameKey_ != rows[i].key) ui.setFocus(rows[i].key);
            }
        revealKey_.clear();
    }
    bool renameSeen = false;
    int focusedRow = -1;
    float scrollNow = 0.0f;
    ui.beginScroll("tree", list, contentH);
    {
        scrollNow = ui.scrollOffset();
        const float lane = contentH > list.h ? ui.s(14) : 0.0f;
        const float textBig = 15.0f, textSmall = 13.0f;
        for (size_t i = 0; i < rows.size(); ++i) {
            const Row& row = rows[i];
            const Rect rr{list.x, list.y + ys[i] - scrollNow, list.w - lane, heightOf(row)};
            const bool visible = rr.bottom() >= list.y && rr.y <= list.bottom();
            const Item* item = row.kind == Row::Kind::Item ? &items[static_cast<size_t>(row.item)] : nullptr;
            const float indent = ui.s(6) + ui.s(14) * static_cast<float>(std::max(0, row.depth - 1));
            if (row.kind == Row::Kind::Empty) {
                if (visible) {
                    i18n::Verbatim no(false);
                    const float x = rr.x + indent + ui.s(8);
                    ui.label(ui.elide(row.label, FontFace::Body, textSmall, rr.right() - x - ui.s(6)), {x, rr.center().y}, textSmall,
                             ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
                }
                continue;
            }
            const bool pointed = live && ui.mouseOver(rr) && list.contains(mouse);
            const bool renaming = renameKey_ == row.key;
            bool hovered = false;
            const bool activated = ui.hotspot(row.key, rr, &hovered) && !dropped;
            const bool focus = ui.focused(row.key);
            if (focus) {
                focusInside_ = true;
                focusedRow = static_cast<int>(i);
                if (!ui.usingPointer()) {
                    keysActive_ = keysActive_ || live;
                    selected_ = row.key;  // the selection follows the keyboard / gamepad
                }
            }
            // Mouse: a press selects (and may start a drag), a right click opens the menu, a middle click opens in a
            // new tab.
            if (pointed && in.mousePressed(SDL_BUTTON_LEFT)) {
                selected_ = row.key;
                if (item && !item->readOnly && row.section == item->section) {
                    bool userSection = false;
                    for (const Section& s : sections) userSection = userSection || (s.id == row.section && s.userFolders);
                    if (userSection) {
                        dragItem_ = item->id;
                        dragFrom_ = mouse;
                        dragging_ = false;
                    }
                }
            }
            if (pointed && in.mousePressed(SDL_BUTTON_RIGHT)) {
                selected_ = row.key;
                openMenu(shell, row, item, mouse, false, cb);
            }
            if (pointed && item && in.mousePressed(SDL_BUTTON_MIDDLE) && cb.open) cb.open(*item, true);
            if (focus && shell.contextKeyPressed() && !renaming) openMenu(shell, row, item, {rr.x + ui.s(40), rr.bottom()}, true, cb);
            // A drop target: a folder of the dragged item's section, the section itself, or an item there (its folder).
            if (dragging_ && pointed && row.section == dragSection && (row.user || item)) {
                dropValid_ = true;
                dropSection_ = row.section;
                dropFolder_ = row.kind == Row::Kind::Section ? std::string{} : row.folder;
            }
            if (activated) {
                if (row.kind == Row::Kind::Item) {
                    if (!ui.usingPointer()) {
                        if (cb.open) cb.open(*item, false);
                    } else if (lastClick_ == row.key && ui.time() - lastClickTime_ < 0.45f) {
                        lastClick_.clear();
                        if (cb.open) cb.open(*item, false);
                    } else {
                        lastClick_ = row.key;
                        lastClickTime_ = ui.time();
                    }
                } else if (!searching) {
                    setOpen(row.key, !row.open);
                    ui.app().resources().playSound("sounds/ui_move.wav", 0.5f);
                }
                selected_ = row.key;
            }
            // The arrows on a folder or a section: → opens, ← closes (an item, a closed folder: ← goes to its parent).
            if (focus && live && !ui.editingText()) {
                const bool fold = row.kind != Row::Kind::Item;
                // The letters alone (no arrow, no gamepad): the view's own where the editor says so — the row stays.
                const bool letters = arrowsOnly &&
                                     (in.keyPressed(SDL_SCANCODE_W) || in.keyPressed(SDL_SCANCODE_A) || in.keyPressed(SDL_SCANCODE_S) || in.keyPressed(SDL_SCANCODE_D)) &&
                                     !in.keyPressed(SDL_SCANCODE_UP) && !in.keyPressed(SDL_SCANCODE_DOWN) && !in.keyPressed(SDL_SCANCODE_LEFT) && !in.keyPressed(SDL_SCANCODE_RIGHT) &&
                                     !in.padPressed(Action::MenuUp) && !in.padPressed(Action::MenuDown) && !in.padPressed(Action::MenuLeft) && !in.padPressed(Action::MenuRight);
                if (letters) {
                    ui.consumeNavigation(true, true);
                } else if (in.menuPressed(Action::MenuRight) && fold && !row.open && !searching) {
                    setOpen(row.key, true);
                    ui.consumeNavigation(true, false);
                } else if (in.menuPressed(Action::MenuLeft)) {
                    if (fold && row.open && !searching) {
                        setOpen(row.key, false);
                    } else if (row.kind != Row::Kind::Section) {
                        const std::string up = row.kind == Row::Kind::Folder ? parentOf(row.folder) : row.folder;
                        const std::string key = up.empty() ? "s:" + row.section : "f:" + row.section + ":" + up;
                        ui.setFocus(key);
                        selected_ = key;
                    }
                    ui.consumeNavigation(true, false);
                } else if (in.menuPressed(Action::MenuRight)) {
                    ui.consumeNavigation(true, false);
                }
            }
            if (!visible && !renaming) continue;

            // ---- drawing
            const bool selected = selected_ == row.key;
            const bool lit = hovered || focus;
            const bool dropHere = dragging_ && dropPrev_ && dropSection_ == row.section &&
                                  ((row.kind == Row::Kind::Section && dropFolder_.empty()) || (row.kind == Row::Kind::Folder && row.folder == dropFolder_));
            Color bg = row.kind == Row::Kind::Section ? Color{17, 25, 50, 240} : Color{0, 0, 0, 0};
            if (selected) bg = Color{28, 46, 88, 245};
            else if (lit) bg = Color{30, 42, 76, 235};
            if (bg.a) art.panel(rr, ui.s(5), bg);
            if (selected) art.panel({rr.x + ui.s(1), rr.y + ui.s(6), ui.s(3), rr.h - ui.s(12)}, ui.s(1.5f), ui.theme().accent);
            if (focus && !ui.usingPointer()) art.rim(rr, ui.s(5), ui.theme().accent.withAlphaF(0.8f), std::max(1.0f, ui.s(1.5f)));
            if (dropHere) art.rim(rr, ui.s(5), ui.theme().warm, std::max(1.5f, ui.s(2)));
            const float right = rr.right() - ui.s(8);
            float x = rr.x + indent;
            if (row.kind != Row::Kind::Item) {
                // Chevron, (folder glyph), name, count at the right.
                openChevron(ui, {x + ui.s(7), rr.center().y}, ui.s(5), row.open, searching ? ui.theme().textDim : ui.theme().accent);
                x += ui.s(18);
                if (row.kind == Row::Kind::Folder) {
                    folderGlyph(ui, {x, rr.center().y - ui.s(7), ui.s(18), ui.s(14)}, row.user ? ui.theme().warm : ui.theme().accent.withAlphaF(0.75f));
                    x += ui.s(26);
                }
                const std::string countText = std::to_string(row.count);
                const float cs = 13.0f;
                const float cw = ui.text().measure(countText, FontFace::Bold, ui.s(cs)).x;
                const float nameRoom = right - cw - ui.s(10) - x;
                if (renaming) {
                    renameSeen = true;
                    if (renameStart_) {
                        renameText_ = row.label;
                        ui.editText("rename");
                        renameStart_ = false;
                    }
                    ui.textField("rename", {x - ui.s(4), rr.y + ui.s(1), right - x + ui.s(4), rr.h - ui.s(2)}, renameText_, "", kMaxName);
                } else {
                    const float size = row.kind == Row::Kind::Section ? 15.0f : textBig;
                    i18n::Verbatim words(row.verbatim);
                    const std::string name = ui.elide(row.label, FontFace::Bold, size, std::max(0.0f, nameRoom));
                    ui.label(name, {x, rr.center().y}, size, row.kind == Row::Kind::Section ? ui.theme().accent : (lit ? Color::white() : ui.theme().text),
                             Align::Left, FontFace::Bold, VAlign::Middle);
                    ui.label(countText, {right - cw, rr.center().y}, cs, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
                }
            } else {
                // Thumbnail (or glyph), name and detail on two lines, a dot when open in a tab.
                const Rect thumb{x, rr.y + ui.s(6), ui.s(58), rr.h - ui.s(12)};
                Rect part{};
                TexturePtr tex = visible && cb.thumbnailPart ? cb.thumbnailPart(*item, part) : nullptr;
                const bool sub = tex && part.w > 0.0f && part.h > 0.0f;
                if (!tex && visible && cb.thumbnail) tex = cb.thumbnail(*item);
                if (tex && tex->width() > 0 && tex->height() > 0) {
                    art.panel(thumb, ui.s(4), Color{6, 10, 22, 255});
                    const float tw = sub ? part.w : static_cast<float>(tex->width()), th = sub ? part.h : static_cast<float>(tex->height());
                    const float k = std::min(thumb.w / tw, thumb.h / th);
                    const float w = tw * k, h = th * k;
                    ui.r().drawTexture(*tex, sub ? &part : nullptr, {thumb.center().x - w * 0.5f, thumb.center().y - h * 0.5f, w, h});
                    art.rim(thumb, ui.s(4), ui.theme().border, std::max(1.0f, ui.s(1)));
                } else {
                    itemGlyph(ui, thumb, item->accent.a ? item->accent : ui.theme().accent);
                }
                x = thumb.right() + ui.s(10);
                const float markW = item->marked ? ui.s(16) : 0.0f;
                const float room = std::max(0.0f, right - markW - x);
                if (item->marked) art.dot({right - ui.s(5), rr.center().y}, ui.s(4), ui.theme().accent);
                if (renaming) {
                    renameSeen = true;
                    if (renameStart_) {
                        renameText_ = item->name;
                        ui.editText("rename");
                        renameStart_ = false;
                    }
                    ui.textField("rename", {x - ui.s(4), rr.y + ui.s(5), right - x + ui.s(4), rr.h - ui.s(10)}, renameText_, "", 60);
                } else {
                    {
                        i18n::Verbatim words(item->verbatim);
                        const std::string name = ui.elide(item->name, FontFace::Bold, textBig, room);
                        ui.label(name, {x, rr.y + rr.h * 0.33f}, textBig, item->readOnly ? ui.theme().text.withAlphaF(0.85f) : (lit ? Color::white() : ui.theme().text),
                                 Align::Left, FontFace::Bold, VAlign::Middle);
                    }
                    if (!item->detail.empty()) {
                        i18n::Verbatim words;  // already in the player's language
                        const std::string d = ui.elide(item->detail, FontFace::Body, textSmall, room);
                        ui.label(d, {x, rr.y + rr.h * 0.72f}, textSmall, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
                    }
                }
            }
        }
    }
    ui.endScroll();

    // ---- the rename in place ends: Entrée or a click elsewhere keeps the name, Échap gives it up
    if (!renameKey_.empty() && !renameStart_) {
        const bool editing = renameSeen && ui.editingText() && ui.focused("rename");
        if (!renameSeen) {
            renameKey_.clear();
        } else if (!editing) {
            const std::string name = trimmed(renameText_);
            const bool cancel = in.keyPressed(SDL_SCANCODE_ESCAPE) || in.padPressed(Action::MenuBack);  // B gives it up too
            const std::string key = renameKey_;
            renameKey_.clear();
            if (!cancel && !name.empty()) {
                if (key.rfind("f:", 0) == 0) {
                    const size_t c = key.find(':', 2);
                    const std::string section = key.substr(2, c - 2), path = key.substr(c + 1);
                    std::string renamed;
                    if (leafOf(path) != name) {
                        if (store_.renameFolder(section, path, name, &renamed)) {
                            save();
                            selected_ = revealKey_ = "f:" + section + ":" + renamed;
                        } else {
                            notify(validName(name) ? "Un dossier porte déjà ce nom ici." : "Ce nom de dossier n'est pas valable.");
                        }
                    }
                } else if (key.rfind("i:", 0) == 0 && cb.rename) {
                    for (const Item& it : items)
                        if ("i:" + it.id == key && it.name != name) cb.rename(it, name);
                }
            }
            if (!ui.usingPointer()) ui.setFocus(key);
        }
    } else if (renameStart_ && !renameKey_.empty() && !renameSeen) {
        // Asked during the frame before (a menu's command, run after the explorer was drawn): the row was in this
        // frame's list or it never will be.
        renameKey_.clear();
        renameStart_ = false;
    }

    // ---- keys on the focused row: F2 renames, Suppr deletes (the editor's « Supprimer… », a folder's own)
    if (focusedRow >= 0 && ownsKeys() && live && !ui.editingText() && renameKey_.empty()) {
        const Row& row = rows[static_cast<size_t>(focusedRow)];
        const Item* item = row.kind == Row::Kind::Item ? &items[static_cast<size_t>(row.item)] : nullptr;
        if (in.keyPressed(SDL_SCANCODE_F2)) {
            if ((row.kind == Row::Kind::Folder && row.user) || (item && !item->readOnly && cb.rename)) startRename(row.key);
        } else if (in.keyPressed(SDL_SCANCODE_DELETE)) {
            if (row.kind == Row::Kind::Folder && row.user) {
                deleteFolder(shell, row.section, row.folder);
            } else if (item && cb.menu) {
                std::vector<shell::MenuItem> m;
                cb.menu(row, item, m);
                for (const shell::MenuItem& e : m)
                    if (e.id == "delete" && e.enabled && e.action) {
                        menuAt_ = {r.x + ui.s(40), r.y + ui.s(80)};
                        e.action();
                        break;
                    }
            }
        }
    }

    // ---- while dragging: the list scrolls near its edges, the item's name follows the pointer
    if (dragging_) {
        float step = 0.0f;
        if (mouse.y < list.y + ui.s(28) && mouse.y > list.y - ui.s(60)) step = -ui.s(700) * ui.dt();
        if (mouse.y > list.bottom() - ui.s(28) && mouse.y < list.bottom() + ui.s(60)) step = ui.s(700) * ui.dt();
        if (step != 0.0f) ui.setScroll("tree", std::max(0.0f, scrollNow + step));
        for (const Item& it : items)
            if (it.id == dragItem_) {
                i18n::Verbatim words(it.verbatim);
                const std::string n = ui.elide(it.name, FontFace::Bold, 15.0f, ui.s(260));
                const float w = ui.text().measure(n, FontFace::Bold, ui.s(15)).x + ui.s(20);
                const Rect ghost{mouse.x + ui.s(14), mouse.y + ui.s(8), w, ui.s(30)};
                art.panel(ghost, ui.s(6), Color{20, 30, 60, 235});
                art.rim(ghost, ui.s(6), dropValid_ ? ui.theme().warm : ui.theme().border, std::max(1.0f, ui.s(1.2f)));
                ui.label(n, {ghost.x + ui.s(10), ghost.center().y}, 15.0f, Color::white(), Align::Left, FontFace::Bold, VAlign::Middle);
            }
    }
    dropPrev_ = dropValid_;
    ui.popId();

    if (selected_ != lastNotified_) {
        lastNotified_ = selected_;
        if (cb.selected) cb.selected(selectedItem(items));
    }
}

}  // namespace cosmic::explorer
