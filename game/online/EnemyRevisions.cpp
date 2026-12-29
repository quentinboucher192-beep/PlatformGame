#include "game/online/EnemyRevisions.h"

#include <algorithm>
#include <cctype>

#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "game/content/ContentDatabase.h"
#include "game/progression/NewsCenter.h"
#include "packaging/Sha256.h"

namespace cosmic {

namespace {
bool isHex64(const std::string& s) {
    return s.size() == 64 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}
bool safeId(const std::string& s) {
    return !s.empty() && s.size() <= 64 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}
std::string key(const std::string& id, int revision) { return id + ":" + std::to_string(revision); }

/// An asset path of an entity made online: its folder, "<id>_<the first 12 hex of its SHA-256>" and its extension.
bool onlineAssetPath(const std::string& path, const std::string& kind, const std::string& sha) {
    const std::string dir = kind == "animation" ? enemyformat::kOnlineAnimationDir : enemyformat::kOnlineSpriteDir;
    const std::string ext = kind == "animation" ? ".json" : ".png";
    if (path.rfind(dir, 0) != 0 || path.size() <= dir.size() + ext.size() + 13) return false;
    if (path.compare(path.size() - ext.size(), ext.size(), ext) != 0) return false;
    const std::string stem = path.substr(dir.size(), path.size() - dir.size() - ext.size());
    const size_t cut = stem.rfind('_');
    if (cut == std::string::npos || !validEnemyId(stem.substr(0, cut))) return false;
    return stem.substr(cut + 1) == sha.substr(0, 12);
}

std::optional<EnemyAssetFile> parseAsset(const Json& a) {
    if (!a.is_object()) return std::nullopt;
    EnemyAssetFile f;
    f.path = jstr(a, "path");
    f.kind = jstr(a, "kind");
    f.sha256 = jstr(a, "sha256");
    f.size = jget<int64_t>(a, "size", 0);
    f.url = jstr(a, "file");
    f.texture = jstr(a, "texture");
    if (f.kind != "animation" && f.kind != "sprite") return std::nullopt;
    if (!isHex64(f.sha256) || !onlineAssetPath(f.path, f.kind, f.sha256)) return std::nullopt;
    const size_t max = f.kind == "animation" ? enemyformat::kAnimationMaxBytes : enemyformat::kSpriteMaxBytes;
    if (f.size <= 0 || f.size > static_cast<int64_t>(max)) return std::nullopt;
    if (f.url.rfind("/api/v1/enemies/assets/", 0) != 0 || f.url.find("..") != std::string::npos) return std::nullopt;
    if (f.kind == "animation" && !f.texture.empty() && f.texture.rfind(enemyformat::kOnlineSpriteDir, 0) != 0) return std::nullopt;
    return f;
}

/// The entity an online asset belongs to: "<dir>/<id>_<sha12>.<ext>" -> id ("" otherwise).
std::string assetOwner(const std::string& path) {
    std::string name = path.substr(path.find_last_of('/') + 1);
    const size_t dot = name.find_last_of('.');
    if (dot == std::string::npos) return {};
    name = name.substr(0, dot);
    if (name.size() < 14 || name[name.size() - 13] != '_') return {};
    for (size_t i = name.size() - 12; i < name.size(); ++i)
        if (!std::isxdigit(static_cast<unsigned char>(name[i]))) return {};
    return name.substr(0, name.size() - 13);
}

Json assetJson(const EnemyAssetFile& f) {
    return {{"path", f.path}, {"kind", f.kind}, {"sha256", f.sha256}, {"size", f.size}, {"file", f.url}, {"texture", f.texture}};
}

/// A revision of the manifest, when it is well formed.
std::optional<EnemyRevisionFile> parseRevision(const std::string& enemyId, const Json& r) {
    if (!r.is_object()) return std::nullopt;
    EnemyRevisionFile f;
    f.enemyId = enemyId;
    f.revision = jget<int>(r, "revision", 0);
    f.sha256 = jstr(r, "sha256");
    f.size = jget<int64_t>(r, "size", 0);
    f.minGameVersion = jstr(r, "min_game_version");
    f.path = jstr(r, "path");
    if (f.revision < 1 || !isHex64(f.sha256) || f.size <= 0 || f.size > 256 * 1024) return std::nullopt;
    // Only a path of this server's enemy files (never another host).
    const std::string prefix = "/api/v1/enemies/" + enemyId + "/revisions/";
    if (f.path.rfind(prefix, 0) != 0 || f.path.find("..") != std::string::npos) return std::nullopt;
    f.animation = jstr(r, "animation");
    return f;
}
}  // namespace

std::vector<EnemyLevelRecords> parseLevelRecords(const Json& revision, bool* listed) {
    std::vector<EnemyLevelRecords> out;
    const bool isList = revision.is_object() && revision.contains("levels") && revision["levels"].is_array();
    if (listed) *listed = isList;
    if (!isList) return out;
    for (const Json& l : revision["levels"]) {
        if (!l.is_object() || out.size() >= 200) continue;
        const std::string id = jstr(l, "level_id"), records = jstr(l, "records");
        if (!safeId(id) || (records != "reset" && records != "keep")) continue;
        if (std::any_of(out.begin(), out.end(), [&](const EnemyLevelRecords& o) { return o.levelId == id; })) continue;
        out.push_back({id, records == "reset"});
    }
    return out;
}

std::optional<EnemyDefinition> EnemyRevisionStore::parseDefinition(const ContentDatabase& content, const std::string& enemyId, const std::string& text,
                                                                   std::string* error) {
    auto fail = [&](const std::string& why) -> std::optional<EnemyDefinition> {
        if (error) *error = why;
        return std::nullopt;
    };
    Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object() || jstr(j, "format") != "cosmic.enemy") return fail("ce n'est pas une définition d'ennemi");
    if (jstr(j, "id") != enemyId) return fail("identifiant différent");
    if (!content.isNativeEnemy(enemyId)) return fail("pas une entité native de ce jeu");
    EnemyDefinition d = EnemyDefinition::fromJson(j);
    if (d.id != enemyId) return fail("identifiant différent");
    return d;
}

fs::path EnemyRevisionStore::fileOf(const std::string& enemyId, int revision) const {
    return dir_ / (enemyId + "-" + std::to_string(revision) + ".json");
}

void EnemyRevisionStore::load() {
    index_ = Json::object();
    if (dir_.empty()) return;
    auto j = FileUtil::loadJson(dir_ / "index.json");
    if (j && j->is_object() && jstr(*j, "format") == "cosmic.enemy_revisions_cache") index_ = *j;
}

bool EnemyRevisionStore::save() const {
    if (dir_.empty()) return false;
    std::error_code ec;
    fs::create_directories(dir_, ec);
    Json out = index_;
    out["format"] = "cosmic.enemy_revisions_cache";
    return FileUtil::writeTextAtomicSoon(dir_ / "index.json", out.dump(1));  // 2.237: never in a frame (each start)
}

void EnemyRevisionStore::forget(ContentDatabase& content) {
    content.forgetCreatedEnemies();
    if (!assetsDir_.empty()) {
        const Json kept = index_.value("assets", Json::object());
        for (const auto& [path, a] : kept.items()) {
            auto f = parseAsset(a);
            if (!f || f->path != path) continue;
            std::error_code ec;
            fs::remove(assetsDir_ / Paths::fromUtf8(path), ec);
        }
    }
    index_["created"] = Json::object();
    index_["assets"] = Json::object();
    index_["deleted"] = Json::array();  // another server: its deletions are its own
    content.setDeletedEnemies({});
    const Json files = index_.value("files", Json::object());
    for (const auto& [k, f] : files.items()) {
        const std::string id = jstr(f, "enemy_id");
        const int rev = jget<int>(f, "revision", 0);
        content.removeEnemyRevision(id, rev);
        if (safeId(id) && rev > 0) {
            std::error_code ec;
            fs::remove(fileOf(id, rev), ec);
        }
    }
    index_["files"] = Json::object();
    index_["current"] = Json::object();
}

std::vector<EnemyRevisionFile> EnemyRevisionStore::applyManifest(const Json& data, const std::string& server, ContentDatabase& content,
                                                                 const std::string& gameVersion) {
    std::vector<EnemyRevisionFile> todo;
    if (!data.is_object() || jstr(data, "format") != "cosmic.enemy_revisions" || !data.contains("enemies") || !data["enemies"].is_array()) return todo;
    // The revision numbers are the server's own: those of another server are forgotten.
    if (!jstr(index_, "server").empty() && jstr(index_, "server") != server) forget(content);
    Json current = Json::object();
    Json created = Json::object();
    const Json files = index_.value("files", Json::object());
    // The entities deleted by an administrator (a server before them lists none): the manifest no longer lists
    // them, their files are kept here for the level versions that hold them (once deleted, always deleted).
    std::set<std::string> deleted = deletedEnemies();
    for (const Json& d : jfield(data, "deleted", Json::array()))
        if (d.is_string() && validEnemyId(d.get<std::string>()) && !content.isNativeEnemy(d.get<std::string>())) deleted.insert(d.get<std::string>());
    for (const std::string& id : deleted) {
        const Json before = index_.value("current", Json::object());
        if (before.contains(id)) current[id] = before[id];
        const Json made = index_.value("created", Json::object());
        if (made.contains(id)) created[id] = made[id];
    }
    std::map<std::string, EnemyAssetFile> listedAssets;
    for (const Json& a : jfield(data, "assets", Json::array()))
        if (auto f = parseAsset(a)) listedAssets[f->path] = *f;
    for (const Json& e : data["enemies"]) {
        const std::string id = jstr(e, "enemy_id");
        // An entity made online by an administrator (never a native's id), or a native of this game.
        const bool made = jget<bool>(e, "created", false);
        if (made ? (!validEnemyId(id) || content.isNativeEnemy(id)) : (!safeId(id) || !content.isNativeEnemy(id))) continue;
        const int cur = jget<int>(e, "current", 0);
        if (cur > 0) current[id] = cur;
        if (made) created[id] = jstr(e, "name", id).substr(0, 200);
        for (const Json& r : e.value("revisions", Json::array())) {
            auto f = parseRevision(id, r);
            if (!f) continue;
            f->created = made;
            f->name = jstr(e, "name", id);
            f->current = cur;
            f->levels = parseLevelRecords(r, &f->levelsListed);
            if (!f->minGameVersion.empty() && versionNewer(f->minGameVersion, gameVersion)) continue;  // made with a newer game
            auto it = files.find(key(id, f->revision));
            bool have = it != files.end() && jstr(*it, "sha256") == f->sha256;
            if (have) {  // a small file: checked again (a damaged one is downloaded again)
                auto text = FileUtil::readText(fileOf(id, f->revision));
                have = text && Sha256::hex(*text) == f->sha256;
            }
            // An entity made online: its own animation and sheet too (a file missing or changed: downloaded again
            // with its definition, which is checked again with them).
            if (have && made && !assetsDir_.empty() && f->animation.rfind(enemyformat::kOnlineAnimationDir, 0) == 0) {
                std::vector<std::string> paths = {f->animation};
                if (auto a = listedAssets.find(f->animation); a != listedAssets.end() && !a->second.texture.empty()) paths.push_back(a->second.texture);
                for (const std::string& p : paths) {
                    // Its size here (its SHA-256 is checked at the start of the game and before it is kept).
                    auto a = listedAssets.find(p);
                    std::error_code ec;
                    const auto size = fs::file_size(assetsDir_ / Paths::fromUtf8(p), ec);
                    if (a == listedAssets.end() || ec || static_cast<int64_t>(size) != a->second.size) have = false;
                }
            }
            if (!have) todo.push_back(*f);
        }
    }
    index_["server"] = server;
    index_["current"] = current;
    index_["created"] = created;
    index_["deleted"] = deleted;
    // The animations and sheets of the entities made online (a server before them lists none), and those of the
    // entities deleted, kept as they were.
    Json assets = Json::object();
    for (const Json& a : jfield(data, "assets", Json::array()))
        if (auto f = parseAsset(a)) assets[f->path] = assetJson(*f);
    for (const auto& [path, a] : index_.value("assets", Json::object()).items())
        if (!assets.contains(path) && deleted.count(assetOwner(path))) assets[path] = a;
    index_["assets"] = assets;
    applyCreated(content);  // the deleted ones, and the current revisions already here
    return todo;
}

std::map<std::string, EnemyAssetFile> EnemyRevisionStore::manifestAssets() const {
    std::map<std::string, EnemyAssetFile> out;
    const Json all = index_.value("assets", Json::object());
    for (const auto& [path, a] : all.items())
        if (auto f = parseAsset(a); f && f->path == path) out[path] = *f;
    return out;
}

std::optional<EnemyAssetFile> EnemyRevisionStore::manifestAsset(const std::string& path) const {
    auto all = manifestAssets();
    auto it = all.find(path);
    if (it == all.end()) return std::nullopt;
    return it->second;
}

std::vector<EnemyAssetFile> EnemyRevisionStore::missingAssets() const {
    std::vector<EnemyAssetFile> out;
    if (assetsDir_.empty()) return out;
    for (const auto& [path, f] : manifestAssets()) {
        // A file whose name holds its SHA-256, of the right size: the file (checked when kept, and at the start of
        // the game); otherwise downloaded again.
        std::error_code ec;
        const auto size = fs::file_size(assetsDir_ / Paths::fromUtf8(path), ec);
        if (ec || static_cast<int64_t>(size) != f.size) out.push_back(f);
    }
    return out;
}

void EnemyRevisionStore::noteAssets(const std::vector<EnemyAssetFile>& assets) {
    if (!index_["assets"].is_object()) index_["assets"] = Json::object();
    for (const EnemyAssetFile& a : assets)
        if (auto f = parseAsset(assetJson(a))) index_["assets"][f->path] = assetJson(*f);
}

Json EnemyRevisionStore::assetToJson(const EnemyAssetFile& f) { return assetJson(f); }
std::optional<EnemyAssetFile> EnemyRevisionStore::assetFromJson(const Json& j) { return parseAsset(j); }

std::set<std::string> EnemyRevisionStore::deletedEnemies() const {
    std::set<std::string> out;
    for (const Json& d : index_.value("deleted", Json::array()))
        if (d.is_string()) out.insert(d.get<std::string>());
    return out;
}

void EnemyRevisionStore::noteDeleted(ContentDatabase& content, const std::string& id) {
    std::set<std::string> d = deletedEnemies();
    d.insert(id);
    index_["deleted"] = d;
    save();
    content.setDeletedEnemies(d);
}

std::map<std::string, std::string> EnemyRevisionStore::createdEnemies(const std::string& server) const {
    std::map<std::string, std::string> out;
    if (jstr(index_, "server") != server) return out;
    const Json created = index_.value("created", Json::object());
    for (const auto& [id, name] : created.items()) out[id] = name.is_string() ? name.get<std::string>() : id;
    return out;
}

CreatedEnemyCheck EnemyRevisionStore::checkCreated(const EnemyRefs& refsIn, const EnemyRevisionFile& f, const std::string& definition,
                                                   const std::map<std::string, std::string>& downloaded,
                                                   const std::map<std::string, EnemyAssetFile>& manifest, const fs::path& assetsDir) {
    CreatedEnemyCheck out;
    auto fail = [&](const std::string& why) {
        out.ok = false;
        out.error = why;
        return out;
    };
    if (!validEnemyId(f.enemyId) || f.revision < 1) return fail("révision invalide");
    if (Sha256::hex(definition) != f.sha256) return fail("fichier différent de celui du serveur (SHA-256)");
    // A file of the manifest: just downloaded (its SHA-256 checked), or kept on this computer (checked again).
    auto assetBytes = [&](const std::string& path, std::string* bytes, std::string* why) {
        auto m = manifest.find(path);
        if (m == manifest.end()) {
            *why = "« " + path + " » absent de la liste du serveur";
            return false;
        }
        if (auto d = downloaded.find(path); d != downloaded.end()) *bytes = d->second;
        else if (auto b = FileUtil::readBinary(assetsDir / Paths::fromUtf8(path))) bytes->assign(b->begin(), b->end());
        else {
            *why = "« " + path + " » manquant";
            return false;
        }
        if (Sha256::hex(*bytes) != m->second.sha256) {
            *why = "« " + path + " » différent de celui du serveur (SHA-256)";
            return false;
        }
        return true;
    };
    Json j = Json::parse(definition, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return fail("ce n'est pas une définition d'ennemi");
    if (jstr(j, "id") != f.enemyId) return fail("identifiant différent");
    const std::string animation = jstr(j, "animation");
    EnemyRefs refs = refsIn;
    refs.enemies.insert(f.enemyId);
    EnemyCheck c;
    std::string animText, png, why;
    const bool own = animation.rfind(enemyformat::kOnlineAnimationDir, 0) == 0;
    if (own) {
        if (!assetBytes(animation, &animText, &why)) return fail(why);
        Json a = Json::parse(animText, nullptr, false);
        const std::string texture = a.is_object() ? jstr(a, "texture") : std::string();
        if (texture.rfind(enemyformat::kOnlineSpriteDir, 0) != 0) return fail("planche de l'animation invalide");
        if (!assetBytes(texture, &png, &why)) return fail(why);
        checkEnemyDefinition(refs, definition, c, animation);
        checkEnemyAnimation(animText, c, texture);
        checkEnemySprite(png, c, true);
    } else {
        checkEnemyDefinition(refs, definition, c);
        if (auto it = refs.animations.find(animation); it != refs.animations.end()) checkEnemyClips(it->second, c);
    }
    if (!c.ok()) return fail(c.problems.front().file + " : " + c.problems.front().text);
    // Its files just downloaded kept (their names hold their SHA-256: an existing one is the same file).
    if (own)
        for (const std::string& path : {animation, std::string(jstr(Json::parse(animText, nullptr, false), "texture"))}) {
            auto d = downloaded.find(path);
            if (d == downloaded.end()) continue;
            const fs::path to = assetsDir / Paths::fromUtf8(path);
            std::error_code ec;
            fs::create_directories(to.parent_path(), ec);
            if (!FileUtil::writeTextAtomic(to, d->second)) return fail("écriture impossible : " + path);
        }
    out.ok = true;
    out.def = c.def;
    return out;
}

bool EnemyRevisionStore::keepCreated(ContentDatabase& content, const EnemyRevisionFile& f, const std::string& definition, EnemyDefinition def,
                                     std::string* error) {
    auto fail = [&](const std::string& why) {
        if (error) *error = why;
        Log::warn("Ennemis en ligne : {} (révision {}) refusée ({})", f.enemyId, f.revision, why);
        return false;
    };
    if (dir_.empty() || !validEnemyId(f.enemyId) || f.revision < 1 || content.isNativeEnemy(f.enemyId)) return fail("révision invalide");
    std::error_code ec;
    fs::create_directories(dir_, ec);
    if (!FileUtil::writeTextAtomic(fileOf(f.enemyId, f.revision), definition)) return fail("écriture impossible");
    Json& files = index_["files"];
    if (!files.is_object()) files = Json::object();
    files[key(f.enemyId, f.revision)] = {{"enemy_id", f.enemyId},
                                         {"revision", f.revision},
                                         {"sha256", f.sha256},
                                         {"size", static_cast<int64_t>(definition.size())},
                                         {"min_game_version", f.minGameVersion},
                                         {"created", true}};
    if (!index_["created"].is_object()) index_["created"] = Json::object();
    if (!index_["created"].contains(f.enemyId)) index_["created"][f.enemyId] = f.name.empty() ? def.name : f.name;
    if (!index_["current"].is_object()) index_["current"] = Json::object();
    if (jget<int>(index_["current"], f.enemyId.c_str(), 0) < f.revision) index_["current"][f.enemyId] = f.revision;
    def.id = f.enemyId;
    def.sourcePath = Paths::toUtf8(fileOf(f.enemyId, f.revision));
    if (!content.setEnemyRevision(f.revision, std::move(def), true)) return fail("révision invalide");
    applyCreated(content);
    Log::info("Ennemis en ligne : {} (révision {}) installée", f.enemyId, f.revision);
    return true;
}

void EnemyRevisionStore::applyCreated(ContentDatabase& content) const {
    content.setDeletedEnemies(deletedEnemies());
    const Json current = index_.value("current", Json::object());
    const Json created = index_.value("created", Json::object());
    // Its current revision; meanwhile (a download refused), the newest one kept.
    auto playable = [&](const std::string& id) {
        for (int r = jget<int>(current, id.c_str(), 0); r >= 1; --r)
            if (content.enemyRevision(id, r)) return r;
        return 0;
    };
    for (const auto& [id, name] : created.items()) {
        if (content.isNativeEnemy(id)) continue;
        if (const int play = playable(id)) content.setCreatedEnemy(id, play);
    }
    // 2.224: a native's, played by L'Outremonde (ContentDatabase::enemyBindingOf).
    std::map<std::string, int> natives;
    for (const auto& [id, rev] : current.items())
        if (content.isNativeEnemy(id))
            if (const int play = playable(id)) natives[id] = play;
    content.setNativeCurrent(std::move(natives));
}

bool EnemyRevisionStore::install(ContentDatabase& content, const EnemyRevisionFile& f, const std::string& bytes, std::string* error) {
    auto fail = [&](const std::string& why) {
        if (error) *error = why;
        Log::warn("Ennemis en ligne : révision {} de {} refusée ({})", f.revision, f.enemyId, why);
        return false;
    };
    if (dir_.empty() || !safeId(f.enemyId) || f.revision < 1) return fail("révision invalide");
    if (Sha256::hex(bytes) != f.sha256) return fail("fichier différent de celui du serveur (SHA-256)");
    std::string why;
    auto def = parseDefinition(content, f.enemyId, bytes, &why);
    if (!def) return fail(why);
    std::error_code ec;
    fs::create_directories(dir_, ec);
    if (!FileUtil::writeTextAtomic(fileOf(f.enemyId, f.revision), bytes)) return fail("écriture impossible");
    Json& files = index_["files"];
    if (!files.is_object()) files = Json::object();
    files[key(f.enemyId, f.revision)] = {{"enemy_id", f.enemyId},
                                         {"revision", f.revision},
                                         {"sha256", f.sha256},
                                         {"size", static_cast<int64_t>(bytes.size())},
                                         {"min_game_version", f.minGameVersion}};
    // The server's current revision is its newest (enemyRevisions.ts, currentRevisions): one just published is it.
    if (!index_["current"].is_object()) index_["current"] = Json::object();
    if (jget<int>(index_["current"], f.enemyId.c_str(), 0) < f.revision) index_["current"][f.enemyId] = f.revision;
    def->sourcePath = Paths::toUtf8(fileOf(f.enemyId, f.revision));
    content.setEnemyRevision(f.revision, std::move(*def));
    applyCreated(content);
    Log::info("Ennemis en ligne : révision {} de {} installée", f.revision, f.enemyId);
    return true;
}

int EnemyRevisionStore::applyTo(ContentDatabase& content, const std::string& server, const std::string& gameVersion) const {
    if (jstr(index_, "server") != server) return 0;
    int n = 0;
    const Json files = index_.value("files", Json::object());
    for (const auto& [k, f] : files.items()) {
        const std::string id = jstr(f, "enemy_id");
        const int rev = jget<int>(f, "revision", 0);
        if (!safeId(id) || rev < 1) continue;
        const std::string minVersion = jstr(f, "min_game_version");
        if (!minVersion.empty() && versionNewer(minVersion, gameVersion)) continue;
        // Already given from this very file (left as it is: a level may be using it).
        if (const EnemyDefinition* have = content.enemyRevision(id, rev); have && have->sourcePath == Paths::toUtf8(fileOf(id, rev))) {
            ++n;
            continue;
        }
        auto text = FileUtil::readText(fileOf(id, rev));
        // A file changed or damaged on disk: not used (downloaded again at the next reading).
        if (!text || Sha256::hex(*text) != jstr(f, "sha256")) {
            Log::warn("Ennemis en ligne : fichier de {} (révision {}) abîmé", id, rev);
            continue;
        }
        if (jget<bool>(f, "created", false)) {
            // An entity made online: checked with every rule when it was downloaded; its file and its own
            // assets checked again here (SHA-256), its definition read as the game reads it.
            Json j = Json::parse(*text, nullptr, false);
            if (j.is_discarded() || !j.is_object() || jstr(j, "id") != id || !validEnemyId(id) || content.isNativeEnemy(id)) continue;
            const std::string anim = jstr(j, "animation");
            if (anim.rfind(enemyformat::kOnlineAnimationDir, 0) == 0 && !assetsDir_.empty()) {
                // Its animation and its sheet, each checked by its SHA-256.
                auto m = manifestAssets();
                auto a = m.find(anim);
                bool good = a != m.end();
                for (const std::string& p : {anim, good ? a->second.texture : std::string()}) {
                    if (!good || p.empty()) continue;
                    auto known = m.find(p);
                    auto bytes = FileUtil::readBinary(assetsDir_ / Paths::fromUtf8(p));
                    good = known != m.end() && bytes && Sha256::hex(*bytes) == known->second.sha256;
                }
                if (!good) {
                    Log::warn("Ennemis en ligne : animation ou planche de {} absente ou abîmée ({})", id, anim);
                    continue;
                }
            }
            EnemyDefinition def = EnemyDefinition::fromJson(j);
            def.sourcePath = Paths::toUtf8(fileOf(id, rev));
            if (content.setEnemyRevision(rev, std::move(def), true)) ++n;
            continue;
        }
        auto def = parseDefinition(content, id, *text);
        if (!def) continue;
        def->sourcePath = Paths::toUtf8(fileOf(id, rev));
        if (content.setEnemyRevision(rev, std::move(*def))) ++n;
    }
    applyCreated(content);
    return n;
}

std::map<std::string, int> EnemyRevisionStore::currentRevisions(const std::string& server) const {
    std::map<std::string, int> out;
    if (jstr(index_, "server") != server) return out;
    auto c = index_.find("current");
    if (c == index_.end() || !c->is_object()) return out;
    for (const auto& [id, rev] : c->items())
        if (rev.is_number_integer() && rev.get<int>() > 0) out[id] = rev.get<int>();
    return out;
}

int EnemyRevisionStore::currentRevision(const std::string& enemyId, const std::string& server) const {
    if (jstr(index_, "server") != server) return 0;
    auto c = index_.find("current");
    if (c == index_.end() || !c->is_object()) return 0;
    return std::max(0, jget<int>(*c, enemyId.c_str(), 0));
}

}  // namespace cosmic
