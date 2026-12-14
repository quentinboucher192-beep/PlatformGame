#include "game/content/AssetOverrides.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <fstream>
#include <set>
#include <system_error>

#include "engine/core/FileUtil.h"
#include "packaging/Sha256.h"

namespace cosmic::assetovr {

namespace {

constexpr const char* kIndexFormat = "cosmic.asset_overrides";
constexpr const char* kOriginalsFormat = "cosmic.asset_originals";
constexpr int kVersion = 1;
constexpr int kMaxSide = 16384;
constexpr uint64_t kMaxBytes = 64ull * 1024 * 1024;

bool isHex64(std::string& s) {
    if (s.size() != 64) return false;
    for (char& c : s) {
        if (c >= 'A' && c <= 'F') c = static_cast<char>(c - 'A' + 'a');
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return true;
}

bool endsWithPng(std::string_view p) { return p.size() > 4 && p.substr(p.size() - 4) == ".png"; }

/// A whole integer of a JSON value (a server's or a file's), nullopt otherwise.
std::optional<int64_t> integer(const Json& j, const char* key) {
    const Json v = jfield(j, key);
    if (v.is_number_integer()) return v.get<int64_t>();
    if (v.is_number_unsigned()) {
        const uint64_t u = v.get<uint64_t>();
        if (u <= static_cast<uint64_t>(INT64_MAX)) return static_cast<int64_t>(u);
    }
    return std::nullopt;
}

/// Who published it: a name as written (a string, or an object's pseudo/name).
std::string authorOf(const Json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_object()) {
        for (const char* k : {"pseudo", "name", "displayName"})
            if (auto s = jstr(v, k); !s.empty()) return s;
    }
    return {};
}

int64_t timeOf(const fs::path& file) {
    std::error_code ec;
    const auto t = fs::last_write_time(file, ec);
    return ec ? 0 : static_cast<int64_t>(t.time_since_epoch().count());
}

std::map<std::string, Entry> byPath(const std::vector<Entry>& v) {
    std::map<std::string, Entry> m;
    for (const Entry& e : v) m[e.path] = e;
    return m;
}

std::vector<Entry> sorted(std::map<std::string, Entry> m) {
    std::vector<Entry> out;
    out.reserve(m.size());
    for (auto& [p, e] : m) out.push_back(std::move(e));
    return out;
}

Json entryJson(const Entry& e) {
    return Json{{"path", e.path},   {"revision", e.revision}, {"sha256", e.sha256}, {"baseSha256", e.baseSha256},
                {"trial", e.trial}, {"date", e.date},         {"by", e.by},         {"bytes", e.bytes},
                {"width", e.width}, {"height", e.height},     {"scale", e.scale},   {"file", e.file}};
}

/// 2.151: a scale read (absent: 1, as every list before it): 1, 2 or 4, the size a whole multiple of it, and above ×1
/// within the limits (hires::allowed). nullopt otherwise.
std::optional<int> scaleField(const Json& j, int w, int h) {
    const Json v = jfield(j, "scale");
    int s = 1;
    if (!v.is_null()) {
        if (!v.is_number_integer() && !v.is_number_unsigned()) return std::nullopt;
        const int64_t x = v.get<int64_t>();
        if (x != 1 && x != 2 && x != 4) return std::nullopt;
        s = static_cast<int>(x);
    }
    if (w % s != 0 || h % s != 0 || !hires::allowed(w / s, h / s, s)) return std::nullopt;
    return s;
}

}  // namespace

const char* lockedReason(std::string_view path) {
    // docs/ASSET_OVERRIDES.md « Sécurité de la simulation »: no PNG is read by the simulation nor by the replays (the
    // hitboxes, the materials and the levels are JSON). The globe's map of the countries is read as data (one colour per
    // country, never drawn): a « replacement » would move the countries under the cursor.
    if (path == "online/earth_countries.png") return "data";
    return nullptr;
}

bool replaceable(std::string_view path) {
    if (path.empty() || !endsWithPng(path) || path.find('\\') != std::string_view::npos) return false;
    // Written as the catalogue writes it: no "." nor empty part (isSafeRelative takes "a/./b" once collapsed).
    for (size_t start = 0; start <= path.size();) {
        size_t end = path.find('/', start);
        if (end == std::string_view::npos) end = path.size();
        const std::string_view part = path.substr(start, end - start);
        if (part.empty() || part == "." || part == "..") return false;
        start = end + 1;
    }
    if (!Paths::isSafeRelative(std::string(path))) return false;
    return lockedReason(path) == nullptr;
}

ServerList readServerList(const Json& data) {
    ServerList out;
    if (!data.is_object()) return out;
    const auto gen = integer(data, "generation");
    const Json list = jfield(data, "overrides");
    if (!gen || !list.is_array()) return out;
    out.ok = true;
    out.generation = *gen;
    std::map<std::string, std::vector<Entry>> seen;
    for (const Json& j : list) {
        if (!j.is_object()) {
            ++out.skipped;
            continue;
        }
        Entry e;
        e.path = jstr(j, "path");
        e.sha256 = jstr(j, "sha256");
        e.baseSha256 = jstr(j, "baseSha256");
        const auto rev = integer(j, "revision"), bytes = integer(j, "bytes"), w = integer(j, "width"), h = integer(j, "height");
        const Json trial = jfield(j, "trial");
        if (!replaceable(e.path) || !isHex64(e.sha256) || !isHex64(e.baseSha256) || !rev || *rev < 0 || *rev > INT32_MAX ||
            !bytes || *bytes < 1 || static_cast<uint64_t>(*bytes) > kMaxBytes || !w || *w < 1 || *w > kMaxSide || !h ||
            *h < 1 || *h > kMaxSide || !(trial.is_boolean() || trial.is_null())) {
            ++out.skipped;
            continue;
        }
        const auto scale = scaleField(j, static_cast<int>(*w), static_cast<int>(*h));
        if (!scale) {  // a scale the game does not take (×3, beyond the limits): the original is kept for this path
            ++out.skipped;
            continue;
        }
        e.revision = static_cast<int>(*rev);
        e.bytes = static_cast<uint64_t>(*bytes);
        e.width = static_cast<int>(*w);
        e.height = static_cast<int>(*h);
        e.scale = *scale;
        e.trial = trial.is_boolean() && trial.get<bool>();
        e.date = jstr(j, "publishedAt");
        e.by = authorOf(jfield(j, "by"));
        seen[e.path].push_back(std::move(e));
    }
    for (auto& [path, v] : seen) {
        if (v.size() == 1) {
            out.overrides.push_back(std::move(v[0]));
            continue;
        }
        // The contract gives one entry per path (an administrator's trial in place of the published one). Should both
        // come, the trial wins (what the server would have sent); anything else is ambiguous and dropped.
        const auto trials = std::count_if(v.begin(), v.end(), [](const Entry& e) { return e.trial; });
        if (v.size() == 2 && trials == 1) {
            out.overrides.push_back(v[0].trial ? std::move(v[0]) : std::move(v[1]));
            out.skipped += 1;
        } else {
            out.skipped += static_cast<int>(v.size());
        }
    }
    return out;
}

std::vector<Change> diff(const std::vector<Entry>& held, const std::vector<Entry>& wanted) {
    const auto h = byPath(held), w = byPath(wanted);
    std::set<std::string> paths;
    for (const auto& [p, e] : h) paths.insert(p);
    for (const auto& [p, e] : w) paths.insert(p);
    std::vector<Change> out;
    for (const std::string& p : paths) {
        const auto hi = h.find(p), wi = w.find(p);
        Change c;
        c.path = p;
        if (hi != h.end()) c.previous = hi->second;
        if (wi != w.end()) c.entry = wi->second;
        if (c.previous && c.entry) {
            if (c.previous->sha256 == c.entry->sha256 && c.previous->trial == c.entry->trial) continue;  // the same file
            if (c.entry->trial) c.kind = Change::Kind::TrialAdded;
            else if (c.previous->trial) c.kind = Change::Kind::TrialRemoved;
            else c.kind = Change::Kind::Changed;
        } else if (c.entry) {
            c.kind = c.entry->trial ? Change::Kind::TrialAdded : Change::Kind::Added;
        } else {
            c.kind = c.previous->trial ? Change::Kind::TrialRemoved : Change::Kind::Removed;
        }
        out.push_back(std::move(c));
    }
    return out;
}

const char* kindLabel(Change::Kind k) {
    switch (k) {
        case Change::Kind::Added: return "Nouvelle";
        case Change::Kind::Changed: return "Modifiée";
        case Change::Kind::Removed: return "Retour à l'original";
        case Change::Kind::TrialAdded: return "Essai";
        case Change::Kind::TrialRemoved: return "Fin de l'essai";
    }
    return "";
}

bool isTrialChange(Change::Kind k) { return k == Change::Kind::TrialAdded || k == Change::Kind::TrialRemoved; }

std::optional<FileFacts> readFacts(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return std::nullopt;
    FileFacts f;
    Sha256 sha;
    std::vector<char> buf(64 * 1024);
    unsigned char head[24] = {};
    size_t headLen = 0;
    while (in) {
        in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        const auto n = static_cast<size_t>(in.gcount());
        if (n == 0) break;
        if (headLen < sizeof head) {
            const size_t take = std::min(sizeof head - headLen, n);
            std::memcpy(head + headLen, buf.data(), take);
            headLen += take;
        }
        sha.update(buf.data(), n);
        f.bytes += n;
    }
    if (in.bad()) return std::nullopt;
    const auto digest = sha.finish();
    static const char* kHex = "0123456789abcdef";
    f.sha256.reserve(64);
    for (uint8_t b : digest) {
        f.sha256.push_back(kHex[b >> 4]);
        f.sha256.push_back(kHex[b & 15]);
    }
    static const unsigned char kSig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    if (headLen == sizeof head && std::memcmp(head, kSig, 8) == 0 && std::memcmp(head + 12, "IHDR", 4) == 0) {
        auto be = [&](int o) {
            return (uint32_t(head[o]) << 24) | (uint32_t(head[o + 1]) << 16) | (uint32_t(head[o + 2]) << 8) | uint32_t(head[o + 3]);
        };
        const uint32_t w = be(16), h = be(20);
        if (w >= 1 && h >= 1 && w <= 0x7fffffffu && h <= 0x7fffffffu) {
            f.width = static_cast<int>(w);
            f.height = static_cast<int>(h);
        }
    }
    return f;
}

std::string sha256Hex(std::string_view text) { return Sha256::hex(text.data(), text.size()); }

// ============================================================================ originals

void OriginalsCache::load() {
    kept_.clear();
    if (file_.empty()) return;
    const auto j = FileUtil::loadJsonIfExists(file_);
    if (!j || jstr(*j, "format") != kOriginalsFormat || jget<int>(*j, "version", 0) != kVersion) return;
    const Json files = jfield(*j, "files");
    if (!files.is_object()) return;
    for (auto it = files.begin(); it != files.end(); ++it) {
        const Json& v = it.value();
        Kept k;
        const auto bytes = integer(v, "bytes"), time = integer(v, "time"), w = integer(v, "width"), h = integer(v, "height");
        k.facts.sha256 = jstr(v, "sha256");
        if (!bytes || !time || !w || !h || !isHex64(k.facts.sha256) || !replaceable(it.key())) continue;
        k.bytes = static_cast<uint64_t>(*bytes);
        k.time = *time;
        k.facts.bytes = k.bytes;
        k.facts.width = static_cast<int>(*w);
        k.facts.height = static_cast<int>(*h);
        kept_[it.key()] = std::move(k);
    }
}

bool OriginalsCache::save() {
    if (!dirty_ || file_.empty()) return true;
    Json files = Json::object();
    for (const auto& [path, k] : kept_)
        files[path] = Json{{"bytes", k.bytes}, {"time", k.time}, {"sha256", k.facts.sha256}, {"width", k.facts.width}, {"height", k.facts.height}};
    const Json j{{"format", kOriginalsFormat}, {"version", kVersion}, {"files", files}};
    if (!FileUtil::writeTextAtomic(file_, j.dump(1))) return false;
    dirty_ = false;
    return true;
}

std::optional<FileFacts> OriginalsCache::facts(const fs::path& assetsDir, const std::string& path) {
    if (!replaceable(path)) return std::nullopt;
    const fs::path file = assetsDir / Paths::fromUtf8(path);
    std::error_code ec;
    const auto bytes = fs::file_size(file, ec);
    if (ec) {
        if (kept_.erase(path)) dirty_ = true;
        return std::nullopt;
    }
    const int64_t time = timeOf(file);
    if (auto it = kept_.find(path); it != kept_.end() && it->second.bytes == bytes && it->second.time == time) return it->second.facts;
    auto f = readFacts(file);
    ++hashed_;
    if (!f) {
        if (kept_.erase(path)) dirty_ = true;
        return std::nullopt;
    }
    kept_[path] = Kept{f->bytes, time, *f};
    dirty_ = true;
    return f;
}

// ============================================================================ checks

std::string check(const Entry& e, const FileFacts* file, const FileFacts* original) {
    if (!file) return "Fichier illisible.";
    if (file->sha256 != e.sha256) return "Le fichier reçu n'est pas celui annoncé (empreinte SHA-256 différente).";
    if (e.bytes != 0 && file->bytes != e.bytes) return "Le fichier reçu n'a pas la taille annoncée.";
    if (file->width <= 0 || file->height <= 0) return "Ce fichier n'est pas une image PNG.";
    if (file->width != e.width || file->height != e.height)
        return std::format("Image de {} × {} au lieu de {} × {}.", file->width, file->height, e.width, e.height);
    if (!original) return "L'image d'origine n'est pas installée sur ce PC.";
    // 2.151 (docs/ASSET_OVERRIDES.md « Haute résolution »): the original's size × 1, 2 or 4, the same on both axes (the
    // original's size read from the installed file, never from the server).
    const int s = hires::scaleOf(file->width, file->height, original->width, original->height);
    if (s == 0) {
        for (int k : hires::kScales)
            if (static_cast<int64_t>(original->width) * k == file->width && static_cast<int64_t>(original->height) * k == file->height)
                return std::format("Image de {} × {} : trop grande pour une texture ×{} (16 384 pixels de côté et 67 108 864 pixels au plus).",
                                   file->width, file->height, k);
        return std::format("Image de {} × {} : une texture de remplacement mesure ×1, ×2 ou ×4 de l'original ({} × {}).", file->width,
                           file->height, original->width, original->height);
    }
    if (s != e.scale) return std::format("Image ×{} de l'original, annoncée ×{}.", s, e.scale);
    if (original->sha256 != e.baseSha256) return "L'image d'origine de cette version du jeu n'est pas celle que remplace ce fichier.";
    return {};
}

int scaleOver(const Entry& e, const FileFacts& original) { return hires::scaleOf(e.width, e.height, original.width, original.height); }

// ============================================================================ store

std::string Store::fileName(const std::string& path, const std::string& sha256) {
    return sha256Hex(path).substr(0, 16) + "-" + sha256 + ".png";
}

Json toJson(const Index& idx) {
    Json files = Json::array();
    for (const Entry& e : idx.entries) files.push_back(entryJson(e));
    return Json{{"format", kIndexFormat}, {"version", kVersion}, {"generation", idx.generation},
                {"etag", idx.etag},       {"etagFor", idx.etagFor}, {"files", files}};
}

Index indexFromJson(const Json& j) {
    Index idx;
    if (!j.is_object() || jstr(j, "format") != kIndexFormat || jget<int>(j, "version", 0) != kVersion) return idx;
    idx.generation = integer(j, "generation").value_or(-1);
    idx.etag = jstr(j, "etag");
    idx.etagFor = jstr(j, "etagFor");
    std::map<std::string, Entry> m;
    const Json files = jfield(j, "files");
    if (files.is_array()) {
        for (const Json& f : files) {
            Entry e;
            e.path = jstr(f, "path");
            e.sha256 = jstr(f, "sha256");
            e.baseSha256 = jstr(f, "baseSha256");
            e.file = jstr(f, "file");
            const auto rev = integer(f, "revision"), bytes = integer(f, "bytes"), w = integer(f, "width"), h = integer(f, "height");
            if (!replaceable(e.path) || !isHex64(e.sha256) || !isHex64(e.baseSha256) || !rev || !bytes || *bytes < 0 || !w || !h ||
                *w < 1 || *w > kMaxSide || *h < 1 || *h > kMaxSide || e.file != Store::fileName(e.path, e.sha256) || m.count(e.path))
                continue;
            const auto scale = scaleField(f, static_cast<int>(*w), static_cast<int>(*h));
            if (!scale) continue;
            e.revision = static_cast<int>(std::clamp<int64_t>(*rev, 0, INT32_MAX));
            e.bytes = static_cast<uint64_t>(*bytes);
            e.width = static_cast<int>(*w);
            e.height = static_cast<int>(*h);
            e.scale = *scale;
            e.trial = jget<bool>(f, "trial", false);
            e.date = jstr(f, "date");
            e.by = jstr(f, "by");
            m[e.path] = std::move(e);
        }
    }
    idx.entries = sorted(std::move(m));
    return idx;
}

Index Store::load() const {
    if (root_.empty()) return {};
    const auto j = FileUtil::loadJsonIfExists(indexFile());
    return j ? indexFromJson(*j) : Index{};
}

bool Store::save(const Index& idx) const {
    if (root_.empty()) return false;
    std::error_code ec;
    fs::create_directories(root_, ec);
    return FileUtil::writeTextAtomic(indexFile(), toJson(idx).dump(1));
}

size_t Store::collectGarbage(const Index& idx, bool incomingToo) const {
    if (root_.empty()) return 0;
    std::set<std::string> named;
    for (const Entry& e : idx.entries) named.insert(e.file);
    size_t removed = 0;
    auto sweep = [&](const fs::path& dir, bool all) {
        std::error_code ec;
        if (!fs::is_directory(dir, ec)) return;
        std::vector<fs::path> doomed;
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            if (all || !named.count(Paths::toUtf8(it->path().filename()))) doomed.push_back(it->path());
        }
        for (const fs::path& p : doomed)
            if (fs::remove(p, ec)) ++removed;
    };
    sweep(filesDir(), false);
    if (incomingToo) sweep(incomingDir(), true);
    return removed;
}

Verified verify(const Store& store, const fs::path& assetsDir, const std::vector<Entry>& entries, OriginalsCache& originals) {
    Verified out;
    for (const Entry& e : entries) {
        const auto file = readFacts(store.fileOf(e));
        const auto original = originals.facts(assetsDir, e.path);
        std::string why = check(e, file ? &*file : nullptr, original ? &*original : nullptr);
        if (why.empty()) out.valid.push_back(e);
        else out.refused.emplace_back(e, std::move(why));
    }
    return out;
}

std::vector<Entry> applicable(const std::vector<Entry>& server, const fs::path& assetsDir, OriginalsCache& originals,
                              std::vector<std::string>* skipped) {
    std::vector<Entry> out;
    for (const Entry& e : server) {
        const auto original = originals.facts(assetsDir, e.path);
        // 2.151: the original's size × the scale announced (1, 2 or 4).
        if (original && original->sha256 == e.baseSha256 && scaleOver(e, *original) == e.scale) {
            Entry k = e;
            k.file = Store::fileName(e.path, e.sha256);
            out.push_back(std::move(k));
        } else if (skipped) {
            skipped->push_back(e.path);
        }
    }
    return out;
}

CommitResult commit(const Store& store, const fs::path& assetsDir, const Index& current, const std::vector<Change>& changes,
                    int64_t generation, const std::string& etag, const std::string& etagFor, OriginalsCache& originals) {
    CommitResult out;
    std::map<std::string, Entry> m = byPath(current.entries);
    std::error_code ec;
    fs::create_directories(store.filesDir(), ec);
    for (const Change& c : changes) {
        if (!c.needsFile()) {
            m.erase(c.path);
            continue;
        }
        Entry e = *c.entry;
        e.file = Store::fileName(e.path, e.sha256);
        const fs::path kept = store.fileOf(e), incoming = store.incomingOf(e);
        const bool inStore = fs::is_regular_file(kept, ec);
        const fs::path src = inStore ? kept : incoming;
        const auto file = readFacts(src);
        const auto original = originals.facts(assetsDir, e.path);
        std::string why = check(e, file ? &*file : nullptr, original ? &*original : nullptr);
        if (why.empty() && !inStore) {
            fs::rename(incoming, kept, ec);
            if (ec) why = "Copie impossible dans le dossier du joueur.";
        }
        if (!why.empty()) {
            if (!inStore) fs::remove(incoming, ec);
            out.refused.emplace_back(c.path, std::move(why));
            continue;  // what was drawn for this path stays
        }
        m[e.path] = std::move(e);
    }
    out.index.entries = sorted(std::move(m));
    out.index.generation = generation;
    // A file refused: what this computer holds is not the server's list, which is read again in full next time.
    out.index.etag = out.refused.empty() ? etag : std::string();
    out.index.etagFor = etagFor;
    out.written = store.save(out.index);
    if (!out.written) out.error = "Impossible d'écrire la liste des textures dans le dossier du joueur.";
    originals.save();
    return out;
}

std::map<std::string, hires::DisplayFile> displayFiles(const Store& store, const std::vector<Entry>& entries) {
    std::map<std::string, hires::DisplayFile> out;
    for (const Entry& e : entries) out[e.path] = hires::DisplayFile(store.fileOf(e), e.scale);
    return out;
}

// ============================================================================ « moment sûr »

const std::vector<std::string>& safeScreens() {
    static const std::vector<std::string> kScreens = {"main_menu",    "planet_map",    "level_select", "settings", "achievements",
                                                      "collection",   "notifications", "admin",        "asset_update"};
    return kScreens;
}

bool safeMoment(const std::vector<std::string>& stack, bool stackChanging, bool teamGameKept) {
    if (stack.empty() || stackChanging || teamGameKept) return false;
    const auto& ok = safeScreens();
    return std::all_of(stack.begin(), stack.end(), [&](const std::string& s) { return std::find(ok.begin(), ok.end(), s) != ok.end(); });
}

}  // namespace cosmic::assetovr
