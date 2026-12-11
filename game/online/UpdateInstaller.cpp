#include "game/online/UpdateInstaller.h"

#include <algorithm>
#include <array>
#include <exception>
#include <fstream>
#include <new>
#include <system_error>
#include <thread>
#include <vector>

#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "game/online/OnlineService.h"
#include "packaging/Sha256.h"

namespace cosmic {

namespace fs = std::filesystem;

namespace {
std::string hexOf(const std::array<uint8_t, 32>& digest) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    out.reserve(64);
    for (uint8_t b : digest) {
        out.push_back(digits[b >> 4]);
        out.push_back(digits[b & 15]);
    }
    return out;
}
}  // namespace

void UpdateInstaller::init(OnlineService& online, NewsCenter& news, std::string currentVersion) {
    online_ = &online;
    news_ = &news;
    current_ = std::move(currentVersion);
}

const NewsCenter::Item* UpdateInstaller::offer() const {
    if (!news_) return nullptr;
    const NewsCenter::Item* best = nullptr;
    for (const auto& it : news_->items()) {
        if (it.kind != "update" || it.download.empty() || !versionNewer(it.target, current_)) continue;
        if (!best || versionNewer(it.target, best->target)) best = &it;
    }
    return best;
}

UpdateInstaller::State UpdateInstaller::state(const std::string& version) const {
    auto it = states_.find(version);
    return it == states_.end() ? State::Idle : it->second;
}

std::string UpdateInstaller::error(const std::string& version) const {
    auto it = errors_.find(version);
    return it == errors_.end() ? std::string() : it->second;
}

fs::path UpdateInstaller::file(const std::string& version) const {
    return Paths::userDir() / "telechargements" / ("CosmicPlatformer-Setup-" + version + ".exe");
}

void UpdateInstaller::download(const NewsCenter::Item& item, bool launchWhenReady) {
    if (!online_) return;
    const std::string version = item.target;
    if (launchWhenReady) launchWhenReady_ = version;
    State s = state(version);
    if (s == State::Downloading || s == State::Checking || s == State::Launching) return;
    if (s == State::Ready) {
        if (launchWhenReady) launchNow_ = version;
        return;
    }
    states_[version] = State::Downloading;
    errors_.erase(version);
    auto received = std::make_shared<std::atomic<size_t>>(0);
    received_[version] = received;
    sizes_[version] = item.size;
    std::string sha = item.sha256;
    // Written straight to disk by the network thread (never held in memory: ~200 MB in one piece ended the game on a
    // computer short of memory), under a name of its own until its SHA-256 is checked.
    fs::path downloaded = file(version);
    downloaded += ".download";
    online_->getFile(
        item.download, downloaded,
        [this, version, sha, alive = std::weak_ptr<int>(life_)](const HttpResponse& r) {
            if (alive.expired()) return;
            if (r.status != 200 || r.file.empty() || r.fileBytes == 0) {
                if (!r.file.empty()) {
                    std::error_code ec;
                    fs::remove(r.file, ec);
                }
                states_[version] = State::Failed;
                // 2.63.8: say what really happened (a slow line is not « no connection »).
                if (r.status) errors_[version] = "Échec du téléchargement (erreur " + std::to_string(r.status) + ").";
                else if (r.error == NetError::Timeout)
                    errors_[version] = "Téléchargement interrompu : la connexion est trop lente ou s'est arrêtée. Réessayez.";
                else if (r.error == NetError::Dns || r.error == NetError::Connect)
                    errors_[version] = "Téléchargement impossible : pas de connexion au serveur.";
                else if (r.error == NetError::TooLarge) errors_[version] = "Téléchargement refusé : fichier plus gros que prévu.";
                else if (r.error == NetError::Disk)
                    errors_[version] = "Téléchargement interrompu : écriture impossible dans le dossier de l'utilisateur (disque plein ?).";
                else if (r.error == NetError::Other && r.errorMessage == kOutOfMemoryMessage)
                    errors_[version] = "Téléchargement interrompu : mémoire insuffisante. Fermez d'autres programmes, puis réessayez.";
                else errors_[version] = std::string("Téléchargement interrompu (") + netErrorLabel(r.error) + "). Réessayez.";
                return;
            }
            checkDownload(version, sha, r.file);
        },
        256u * 1024u * 1024u, received);
}

void UpdateInstaller::checkDownload(const std::string& version, const std::string& sha, const fs::path& downloaded) {
    // The SHA-256 of ~200 MB, read from the disk a piece at a time, then the file renamed: off the main thread.
    auto check = std::make_shared<Check>();
    checks_[version] = check;
    states_[version] = State::Checking;
    const fs::path target = file(version);
    auto work = [check, sha, downloaded, target]() noexcept {
        enum class Outcome { Ok, Unreadable, Refused, NotWritten, NoMemory, Failed } outcome = Outcome::Failed;
        try {
            Sha256 h;
            std::ifstream in(downloaded, std::ios::binary);
            bool read = static_cast<bool>(in);
            std::vector<char> buf(1u << 20);
            while (in) {
                in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
                const std::streamsize n = in.gcount();
                if (n > 0) h.update(buf.data(), static_cast<size_t>(n));
            }
            if (in.bad()) read = false;
            in.close();
            if (!read) {
                outcome = Outcome::Unreadable;
            } else if (sha.empty() || hexOf(h.finish()) != sha) {
                outcome = Outcome::Refused;
            } else {
                std::error_code ec;
                fs::rename(downloaded, target, ec);
                if (ec) {  // an older file of the same name (refused on rename by some file systems)
                    fs::remove(target, ec);
                    fs::rename(downloaded, target, ec);
                }
                outcome = ec ? Outcome::NotWritten : Outcome::Ok;
            }
        } catch (const std::bad_alloc&) {
            outcome = Outcome::NoMemory;
        } catch (...) {
            outcome = Outcome::Failed;
        }
        if (outcome != Outcome::Ok) {
            std::error_code ec;
            fs::remove(downloaded, ec);  // nothing unchecked is ever left to launch
        }
        const char* why = outcome == Outcome::Ok           ? ""
                          : outcome == Outcome::Unreadable ? "Lecture de l'installateur téléchargé impossible. Réessayez."
                          : outcome == Outcome::Refused    ? "Fichier refusé (empreinte SHA-256 différente)."
                          : outcome == Outcome::NotWritten ? "Écriture impossible dans le dossier de l'utilisateur."
                          : outcome == Outcome::NoMemory   ? "Vérification impossible : mémoire insuffisante. Réessayez."
                                                           : "Vérification de l'installateur impossible. Réessayez.";
        std::lock_guard<std::mutex> lock(check->m);
        check->ok = outcome == Outcome::Ok;
        try {
            check->error = why;
        } catch (...) {
            check->ok = false;  // its message lost: Failed all the same (update() says it then)
        }
        check->done = true;
    };
    try {
        std::thread(work).detach();
    } catch (const std::exception&) {
        // No thread could be started (the system out of resources): checked here, on this thread, rather than never.
        work();
    }
}

std::pair<size_t, int64_t> UpdateInstaller::progress(const std::string& version) const {
    auto it = received_.find(version);
    auto sz = sizes_.find(version);
    return {it != received_.end() && it->second ? it->second->load() : 0u, sz != sizes_.end() ? sz->second : 0};
}

void UpdateInstaller::update() {
    for (auto it = checks_.begin(); it != checks_.end();) {
        std::shared_ptr<Check> c = it->second;
        bool done, ok;
        std::string err;
        {
            std::lock_guard<std::mutex> lock(c->m);
            done = c->done;
            ok = c->ok;
            err = c->error;
        }
        if (!done) {
            ++it;
            continue;
        }
        const std::string version = it->first;
        states_[version] = ok ? State::Ready : State::Failed;
        if (!ok) errors_[version] = err;
        if (ok) Log::info("Installateur {} téléchargé et vérifié (SHA-256)", version);
        if (ok && launchWhenReady_ == version) launchNow_ = version;
        it = checks_.erase(it);
    }
    // The installer's start, answered by the system (Windows: once the player answered its permission window).
    if (std::optional<bool> opened = opener_.poll()) {
        const std::string version = launching_;
        launching_.clear();
        if (state(version) == State::Launching) states_[version] = State::Ready;
        if (*opened) {
            Log::info("Installateur {} lancé : le jeu se ferme", version);
            launched_ = true;
        } else {
            Log::warn("Installateur {} : ouverture impossible ({})", version, opener_.error());
            errors_[version] = "Lancement impossible : ouvrez-le dans le dossier « telechargements ».";
        }
    }
}

bool UpdateInstaller::takeLaunch(std::string* version) {
    if (launchNow_.empty()) return false;
    if (version) *version = launchNow_;
    launchNow_.clear();
    launchWhenReady_.clear();
    return true;
}

bool UpdateInstaller::launch(const std::string& version) {
    if (state(version) != State::Ready || opener_.pending()) return false;
    errors_.erase(version);
#ifdef _WIN32
    fs::path target = file(version);
#else
    // Not Windows: the installer cannot run here; its folder opens instead.
    fs::path target = file(version).parent_path();
#endif
    // Off the main thread: ShellExecute waits until the player answered Windows' permission (UAC), which froze the game.
    if (!opener_.open(UrlOpener::fileUrl(target))) {
        Log::warn("Installateur {} : ouverture impossible ({})", version, opener_.error());
        errors_[version] = "Lancement impossible : ouvrez-le dans le dossier « telechargements ».";
        opener_.poll();  // its failure told here
        return false;
    }
    states_[version] = State::Launching;
    launching_ = version;
    return true;
}

bool UpdateInstaller::takeLaunched() {
    if (!launched_) return false;
    launched_ = false;
    return true;
}

const char* UpdateInstaller::launchingText() {
#ifdef _WIN32
    return "Autorisez l'installation dans la fenêtre de Windows…";
#else
    return "Ouverture du dossier de l'installateur…";
#endif
}

}  // namespace cosmic
