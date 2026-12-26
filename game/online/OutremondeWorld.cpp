#include "game/online/OutremondeWorld.h"

#include <algorithm>
#include <set>
#include <system_error>

#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "packaging/Sha256.h"

namespace cosmic {

namespace {

constexpr int64_t kMaxFileBytes = 64ll * 1024 * 1024;  // the server's own limit (outremondeMonde.ts)
constexpr size_t kMaxFiles = 16;

bool plainName(const std::string& s) {
    if (s.size() < 6 || s.size() > 45 || !s.ends_with(".json")) return false;
    return std::all_of(s.begin(), s.end() - 5, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

bool hex64(const std::string& s) {
    return s.size() == 64 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

}  // namespace

std::optional<OutremondeWorldRevision> OutremondeWorldRevision::parse(const Json& in) {
    const Json j = in.is_object() && in.contains("monde") ? in["monde"] : in;
    if (!j.is_object()) return std::nullopt;
    OutremondeWorldRevision r;
    const Json rev = jfield(j, "revision"), sim = jfield(j, "simulation"), files = jfield(j, "files");
    if (!rev.is_number_integer() || !sim.is_number_integer() || !files.is_array() || files.empty() || files.size() > kMaxFiles) return std::nullopt;
    r.revision = rev.get<int>();
    r.simulation = sim.get<int>();
    r.jeu = jstr(j, "jeu");
    if (r.revision < 1 || r.simulation < 1 || r.jeu.empty() || r.jeu.size() > 16) return std::nullopt;
    std::set<std::string> seen;
    for (const Json& f : files) {
        File x{jstr(f, "name"), jstr(f, "sha256"), 0};
        const Json b = jfield(f, "bytes");
        if (!b.is_number_integer()) return std::nullopt;
        x.bytes = b.get<int64_t>();
        if (!plainName(x.name) || !hex64(x.sha256) || x.bytes < 2 || x.bytes > kMaxFileBytes || !seen.insert(x.name).second) return std::nullopt;
        r.files.push_back(std::move(x));
    }
    if (!seen.contains("monde.json")) return std::nullopt;
    return r;
}

Json OutremondeWorldRevision::toJson() const {
    Json fs = Json::array();
    for (const File& f : files) fs.push_back({{"name", f.name}, {"sha256", f.sha256}, {"bytes", f.bytes}});
    return {{"revision", revision}, {"jeu", jeu}, {"simulation", simulation}, {"files", fs}};
}

std::optional<OutremondeWorldRevision> OutremondeWorldStore::kept() const {
    if (dir_.empty()) return std::nullopt;
    const auto j = FileUtil::loadJsonIfExists(dir_ / "actif.json");
    auto r = j ? OutremondeWorldRevision::parse(*j) : std::nullopt;
    if (!r) return std::nullopt;
    const fs::path folder = dir_ / ("r" + std::to_string(r->revision));
    for (const auto& f : r->files) {
        std::error_code ec;
        if (static_cast<int64_t>(fs::file_size(folder / f.name, ec)) != f.bytes || ec) return std::nullopt;
    }
    return r;
}

fs::path OutremondeWorldStore::folderFor(const std::string& gameVersion, int simulationVersion) const {
    const auto r = kept();
    if (!r || !r->suits(gameVersion, simulationVersion)) return {};
    return dir_ / ("r" + std::to_string(r->revision));
}

bool OutremondeWorldStore::wants(const OutremondeWorldRevision& r, const std::string& gameVersion, int simulationVersion) const {
    if (!r.suits(gameVersion, simulationVersion)) return false;
    const auto k = kept();
    return !k || !k->suits(gameVersion, simulationVersion) || r.revision > k->revision;
}

bool OutremondeWorldStore::keep(const OutremondeWorldRevision& r, const std::map<std::string, std::string>& bytes, std::string* error) const {
    auto fail = [&](const std::string& why) {
        if (error) *error = why;
        return false;
    };
    if (dir_.empty()) return fail("aucun dossier");
    for (const auto& f : r.files) {
        const auto it = bytes.find(f.name);
        if (it == bytes.end()) return fail(f.name + " : non reçu");
        if (static_cast<int64_t>(it->second.size()) != f.bytes) return fail(f.name + " : taille différente de celle du serveur");
        if (Sha256::hex(it->second) != f.sha256) return fail(f.name + " : fichier différent de celui du serveur (SHA-256)");
        if (!Json::accept(it->second)) return fail(f.name + " : pas du JSON");
    }
    const fs::path folder = dir_ / ("r" + std::to_string(r.revision));
    std::error_code ec;
    fs::create_directories(folder, ec);
    for (const auto& f : r.files)
        if (!FileUtil::writeTextAtomic(folder / f.name, bytes.at(f.name))) return fail(f.name + " : écriture impossible");
    if (!FileUtil::writeTextAtomic(dir_ / "actif.json", r.toJson().dump(2))) return fail("actif.json : écriture impossible");
    // The revisions before it are of no use any more (one world kept: about 20 MB).
    for (const auto& e : fs::directory_iterator(dir_, ec))
        if (e.is_directory() && e.path().filename().string().starts_with("r") && e.path() != folder) fs::remove_all(e.path(), ec);
    Log::info("Outremonde : révision {} du monde gardée ({} fichiers), jouée au prochain lancement.", r.revision, r.files.size());
    return true;
}

}  // namespace cosmic
