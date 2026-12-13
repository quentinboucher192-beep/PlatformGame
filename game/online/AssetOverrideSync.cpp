#include "game/online/AssetOverrideSync.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <system_error>

#include "engine/core/Log.h"
#include "engine/core/Tasks.h"
#include "engine/core/WorkerResult.h"
#include "engine/resources/ResourceManager.h"
#include "game/online/OnlineService.h"
#include "game/online/OnlineTypes.h"

namespace cosmic {

using assetovr::Change;
using assetovr::Entry;

AssetOverrideSync::~AssetOverrideSync() {
    life_.reset();
    if (startJob_.valid()) startJob_.wait();
    if (diffJob_.valid()) diffJob_.wait();
    if (commitJob_.valid()) commitJob_.wait();
    if (gcJob_.valid()) gcJob_.wait();
}

double AssetOverrideSync::now() const {
    if (hooks_.now) return hooks_.now();
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

std::string AssetOverrideSync::currentAccount() const {
    return hooks_.online && hooks_.online->loggedIn() ? hooks_.online->playerId() : std::string();
}

bool AssetOverrideSync::busy() const { return startJob_.valid() || diffJob_.valid() || commitJob_.valid() || gcJob_.valid(); }

bool AssetOverrideSync::canAsk() const { return fetch_ && hooks_.online && hooks_.online->usable(); }

void AssetOverrideSync::start(fs::path root, fs::path assetsDir, Hooks hooks, bool fetch) {
    store_ = assetovr::Store(std::move(root));
    assetsDir_ = std::move(assetsDir);
    hooks_ = std::move(hooks);
    fetch_ = fetch;
    originals_ = std::make_shared<assetovr::OriginalsCache>(store_.originalsFile());
    // What this computer holds, checked off the main thread (SHA-256 of each file and of its original), then drawn — at
    // once, whatever the screen: nothing of the simulation reads these images (docs/ASSET_OVERRIDES.md).
    startJob_ = COSMIC_ASYNC([store = store_, assets = assetsDir_, originals = originals_]() {
        StartResult r;
        originals->load();
        const assetovr::Index held = store.load();
        r.verified = assetovr::verify(store, assets, held.entries, *originals);
        r.index = held;
        r.index.entries = r.verified.valid;
        if (!r.verified.refused.empty()) {
            // What was refused is no longer held: the server's list is read again in full (no If-None-Match).
            r.index.etag.clear();
            store.save(r.index);
        }
        originals->save();
        store.collectGarbage(r.index, false);  // incoming/ kept: an update stopped by the end of the game goes on from there
        return r;
    });
    if (fetch_) wantList_ = true;
}

void AssetOverrideSync::noteMainMenu() {
    // With an account, `assetsGeneration` says when to read (unless the server is older and sends none).
    const bool byGeneration = hooks_.online && hooks_.online->loggedIn() && hooks_.online->assetsGeneration() >= 0;
    if (!byGeneration && now() - listAt_ >= kPollSeconds) wantList_ = true;
}

void AssetOverrideSync::apply(bool fromStart) {
    lastChanged_.clear();
    if (!hooks_.resources) return;
    lastChanged_ = hooks_.resources->setDisplayOverrides(assetovr::displayFiles(store_, index_.entries));
    reloadPaths_ = lastChanged_;
    if (!lastChanged_.empty()) {
        Log::info("Textures remplacées : {} fichier(s) {}", lastChanged_.size(), fromStart ? "au démarrage" : "mis à jour");
        if (hooks_.reloaded) hooks_.reloaded(lastChanged_);
    }
}

void AssetOverrideSync::pollJobs() {
    if (!started_ && startJob_.valid()) {
        if (auto r = takeIfReady(startJob_, "Textures remplacées (vérification)")) {
            index_ = std::move(r->index);
            startRefused_ = std::move(r->verified.refused);
            for (const auto& [e, why] : startRefused_) Log::warn("Texture remplacée écartée : {} ({})", e.path, why);
            apply(true);
            started_ = true;
        } else if (!startJob_.valid()) {
            started_ = true;  // the check failed (an exception, told by takeIfReady): only the installed files drawn
        }
    }
    if (auto r = takeIfReady(diffJob_, "Textures remplacées (comparaison)")) {
        skipped_ = std::move(r->skipped);
        if (r->index) index_ = std::move(*r->index);
        if (!r->changes.empty() && currentAccount() == diffAccount_) {
            changes_ = std::move(r->changes);
            pendingGeneration_ = diffGeneration_;
            pendingEtag_ = diffEtag_;
            pendingEtagFor_ = diffAccount_;
            items_.clear();
            for (const Change& c : changes_) {
                Item it;
                it.change = c;
                it.before = c.previous ? store_.fileOf(*c.previous) : assetsDir_ / Paths::fromUtf8(c.path);
                if (!c.needsFile()) it.after = assetsDir_ / Paths::fromUtf8(c.path);
                items_.push_back(std::move(it));
            }
            phase_ = Phase::Ready;
            Log::info("Textures : {} changement(s) à appliquer au prochain moment sûr", changes_.size());
        }
    }
    if (commitJob_.valid()) {
        if (auto r = takeIfReady(commitJob_, "Textures remplacées (copie)")) {
            if (!r->written) {
                fail(r->error.empty() ? std::string("Impossible d'écrire la liste des textures dans le dossier du joueur.") : r->error);
            } else {
                index_ = std::move(r->index);
                for (Item& it : items_) {
                    auto ref = std::find_if(r->refused.begin(), r->refused.end(), [&](const auto& p) { return p.first == it.change.path; });
                    if (ref != r->refused.end()) {
                        it.step = Item::Step::Refused;
                        it.error = ref->second;
                        if (it.change.entry) refusedShas_.push_back(it.change.entry->sha256);
                        Log::warn("Texture refusée : {} ({})", it.change.path, ref->second);
                    } else {
                        it.step = Item::Step::Applied;
                        if (it.change.entry)
                            it.after = store_.filesDir() / Paths::fromUtf8(assetovr::Store::fileName(it.change.path, it.change.entry->sha256));
                    }
                }
                seenGeneration_ = std::max(seenGeneration_, pendingGeneration_);
                apply(false);
                phase_ = Phase::Reloading;
                reloadSince_ = now();
            }
        } else if (!commitJob_.valid()) {
            fail("La copie des textures a échoué.");
        }
    }
    if (gcJob_.valid()) takeIfReady(gcJob_, "Textures remplacées (nettoyage)");
}

void AssetOverrideSync::dropPending() {
    phase_ = Phase::Idle;
    listStale_ = false;
    changes_.clear();
    items_.clear();
    error_.clear();
}

void AssetOverrideSync::update() {
    pollJobs();
    if (!started_) return;

    if (phase_ == Phase::Reloading) {
        const size_t left = hooks_.resources ? hooks_.resources->reloadsPending(reloadPaths_) : 0;
        if (left == 0 || now() - reloadSince_ >= kReloadWaitSeconds) phase_ = Phase::Done;
    }

    if (!fetch_ || !hooks_.online) return;
    const double t = now();
    const std::string account = currentAccount();
    if (!accountKnown_ || account != account_) {
        // Another account (or none): its own list (an administrator's trials are theirs only). An update prepared for
        // the other one is dropped before it is shown.
        accountKnown_ = true;
        account_ = account;
        observedGeneration_ = -1;
        if (phase_ == Phase::Ready) dropPending();
        wantList_ = true;
        listAt_ = -1e9;
    }
    if (!account.empty()) {
        const int64_t g = hooks_.online->assetsGeneration();
        if (g >= 0 && g != observedGeneration_) {
            observedGeneration_ = g;
            if (g != seenGeneration_) {
                wantList_ = true;
                if (phase_ == Phase::Ready) dropPending();  // read again: the update shown is the newest
            }
        }
    }
    if (retryAt_ >= 0.0 && t >= retryAt_) {
        retryAt_ = -1.0;
        wantList_ = true;
    }
    if (listFailed_ && hooks_.online->state() == OnlineState::Online && t - listAt_ >= kOnlineAgainSeconds) wantList_ = true;

    // « Jouer avec l'ancienne version »: nothing asked before its time (then the list read again, the modal at the next
    // safe moment). Never while the store is cleaned (incoming/ emptied).
    const bool waitingRetry = retryAt_ >= 0.0 && t < retryAt_;
    if (wantList_ && phase_ == Phase::Idle && !waitingRetry && !listBusy_ && !diffJob_.valid() && !commitJob_.valid() && !gcJob_.valid() &&
        canAsk() && t - listAt_ >= kGenerationGapSeconds)
        askList();
}

void AssetOverrideSync::askList() {
    wantList_ = false;
    listBusy_ = true;
    listAt_ = now();
    ++listRequests_;
    const std::string account = currentAccount();
    // If-None-Match only for a list this computer holds in full, read with the same account.
    const std::string etag = index_.etagFor == account ? index_.etag : std::string();
    std::weak_ptr<int> alive = life_;
    hooks_.online->getConditional(kListRoute, etag, [this, alive, account](const HttpResponse& http) {
        if (alive.expired()) return;
        listAnswered(http, account);
    });
}

void AssetOverrideSync::listAnswered(const HttpResponse& http, const std::string& account) {
    listBusy_ = false;
    if (account != currentAccount()) {
        wantList_ = true;  // asked with another account: read again
        return;
    }
    if (http.status == 304) {
        listFailed_ = false;
        seenGeneration_ = std::max(seenGeneration_, index_.generation);
        return;
    }
    const ApiResult r = parseApiResponse(http);
    if (!r.ok) {
        // A network failure or a server in trouble: read again once it answers. Another error (a server older than
        // 2.149 has no such route): nothing to do until the next reading.
        listFailed_ = r.networkFailure() || r.status >= 500 || r.status == 0;
        if (r.status != 404) Log::info("Textures : liste illisible ({} {})", r.status, r.message);
        return;
    }
    listFailed_ = false;
    const assetovr::ServerList list = assetovr::readServerList(r.data);
    if (!list.ok) {
        Log::warn("Textures : réponse du serveur mal formée");
        return;
    }
    if (list.skipped > 0) Log::warn("Textures : {} entrée(s) de la liste écartée(s)", list.skipped);
    seenGeneration_ = list.generation;
    startDiff(list, http.header("etag"), account);
}

void AssetOverrideSync::startDiff(const assetovr::ServerList& list, const std::string& etag, const std::string& account) {
    diffGeneration_ = list.generation;
    diffEtag_ = etag;
    diffAccount_ = account;
    diffJob_ = COSMIC_ASYNC([store = store_, assets = assetsDir_, originals = originals_, held = index_, server = list.overrides,
                             refused = refusedShas_, generation = list.generation, etag, account]() {
        DiffResult r;
        std::vector<Entry> wanted = assetovr::applicable(server, assets, *originals, &r.skipped);
        // A file refused by the checks in this session is not offered again: its path keeps what it has.
        bool substituted = false;
        for (Entry& w : wanted) {
            if (std::find(refused.begin(), refused.end(), w.sha256) == refused.end()) continue;
            substituted = true;
            auto h = std::find_if(held.entries.begin(), held.entries.end(), [&](const Entry& e) { return e.path == w.path; });
            if (h != held.entries.end()) w = *h;
            else w.path.clear();
        }
        std::erase_if(wanted, [](const Entry& e) { return e.path.empty(); });
        r.changes = assetovr::diff(held.entries, wanted);
        if (r.changes.empty()) {
            // Nothing to draw differently: the list's generation and ETag kept (a 304 next time), the details the server
            // may have renumbered (a revision, a date) with them.
            assetovr::Index idx = held;
            idx.generation = generation;
            idx.etag = substituted ? std::string() : etag;
            idx.etagFor = account;
            for (Entry& e : idx.entries) {
                auto w = std::find_if(wanted.begin(), wanted.end(), [&](const Entry& x) { return x.path == e.path; });
                if (w != wanted.end() && w->sha256 == e.sha256) {
                    e.revision = w->revision;
                    e.date = w->date;
                    e.by = w->by;
                }
            }
            if (!(idx.generation == held.generation && idx.etag == held.etag && idx.etagFor == held.etagFor && idx.entries == held.entries)) {
                if (store.save(idx)) r.index = std::move(idx);
            }
        }
        originals->save();
        return r;
    });
}

void AssetOverrideSync::begin() {
    if (phase_ != Phase::Ready) return;
    phase_ = Phase::Downloading;
    error_.clear();
    downloading_ = -1;
    for (Item& it : items_)
        if (!it.change.needsFile()) it.step = Item::Step::Downloaded;  // a return to the original: nothing to fetch
    nextDownload();
}

void AssetOverrideSync::retry() {
    if (phase_ != Phase::Failed) return;
    if (listStale_) {
        // The same request would answer 404 again: the list read now (the gap of kGenerationGapSeconds waived).
        dropPending();
        listStale_ = false;
        wantList_ = true;
        listAt_ = -1e9;
        return;
    }
    for (Item& it : items_)
        if (it.step == Item::Step::Failed || it.step == Item::Step::Downloading) {
            it.step = Item::Step::Waiting;
            it.received = 0;
            it.error.clear();
        }
    error_.clear();
    phase_ = Phase::Downloading;
    downloading_ = -1;
    nextDownload();
}

void AssetOverrideSync::keepOld() {
    if (phase_ != Phase::Failed && phase_ != Phase::Ready) return;
    dropPending();
    wantList_ = false;
    retryAt_ = now() + kRetrySeconds;
    Log::info("Textures : ancienne version gardée, nouvel essai dans {} s", static_cast<int>(kRetrySeconds));
}

void AssetOverrideSync::finish() {
    if (phase_ != Phase::Done) return;
    dropPending();
    // The files no longer named (the replaced revisions, the ended trials) removed off the main thread.
    gcJob_ = COSMIC_ASYNC([store = store_, idx = index_]() { return store.collectGarbage(idx, true); });
}

void AssetOverrideSync::fail(const std::string& why) {
    phase_ = Phase::Failed;
    error_ = why;
    downloading_ = -1;
    Log::warn("Textures : mise à jour interrompue ({})", why);
}

void AssetOverrideSync::nextDownload() {
    if (phase_ != Phase::Downloading || downloading_ >= 0) return;
    for (size_t i = 0; i < items_.size(); ++i) {
        Item& it = items_[i];
        if (it.step != Item::Step::Waiting || !it.change.entry) continue;
        const Entry& e = *it.change.entry;
        Entry named = e;
        named.file = assetovr::Store::fileName(e.path, e.sha256);
        std::error_code ec;
        // Already here (a revision held before, a download finished before the game was closed): checked at the copy.
        for (const fs::path& p : {store_.fileOf(named), store_.incomingOf(named)}) {
            if (fs::is_regular_file(p, ec)) {
                it.step = Item::Step::Downloaded;
                it.after = p;
                it.received = e.bytes;
                break;
            }
        }
        if (it.step == Item::Step::Downloaded) continue;
        if (!hooks_.online || !hooks_.online->usable()) {
            it.step = Item::Step::Failed;
            it.error = "Cosmic Online n'est pas disponible.";
            fail("Cosmic Online n'est pas disponible : les nouvelles textures ne peuvent pas être téléchargées.");
            return;
        }
        downloading_ = static_cast<int>(i);
        it.step = Item::Step::Downloading;
        it.received = 0;
        received_ = std::make_shared<std::atomic<size_t>>(0);
        std::weak_ptr<int> alive = life_;
        const fs::path to = store_.incomingOf(named);
        // The weight announced is the most accepted: a longer answer is not the file named.
        hooks_.online->getFile(std::string(kFileRoute) + e.sha256, to,
                               [this, alive, i](const HttpResponse& http) {
                                   if (alive.expired() || phase_ != Phase::Downloading || downloading_ != static_cast<int>(i)) return;
                                   downloading_ = -1;
                                   Item& item = items_[i];
                                   if (http.status >= 200 && http.status < 300 && !http.file.empty()) {
                                       item.step = Item::Step::Downloaded;
                                       item.after = http.file;
                                       item.received = http.fileBytes;
                                       nextDownload();
                                       return;
                                   }
                                   item.step = Item::Step::Failed;
                                   if (http.networkFailure()) {
                                       item.error = http.error == NetError::TooLarge ? "Le fichier reçu est plus lourd que celui annoncé."
                                                                                       : "Le serveur ne répond pas.";
                                   } else if (http.status == 404) {
                                       item.error = "Ce fichier n'est plus proposé par le serveur.";
                                       listStale_ = true;
                                   } else {
                                       item.error = std::format("Le serveur a répondu {}.", http.status);
                                   }
                                   fail(http.status == 404 ? std::string("La liste des textures a changé entre-temps : réessaie dans un instant.")
                                                           : std::string("Téléchargement impossible : vérifie ta connexion à Internet."));
                               },
                               static_cast<size_t>(std::max<uint64_t>(e.bytes, 1)), received_);
        return;
    }
    // Every file here: checked and copied into the store off the main thread.
    startCommit();
}

void AssetOverrideSync::startCommit() {
    phase_ = Phase::Copying;
    commitJob_ = COSMIC_ASYNC([store = store_, assets = assetsDir_, originals = originals_, current = index_, changes = changes_,
                               generation = pendingGeneration_, etag = pendingEtag_, etagFor = pendingEtagFor_]() {
        return assetovr::commit(store, assets, current, changes, generation, etag, etagFor, *originals);
    });
}

uint64_t AssetOverrideSync::bytesTotal() const {
    uint64_t n = 0;
    for (const Item& it : items_)
        if (it.change.entry) n += it.change.entry->bytes;
    return n;
}

uint64_t AssetOverrideSync::itemBytesDone(size_t i) const {
    if (i >= items_.size() || !items_[i].change.entry) return 0;
    const Item& it = items_[i];
    const uint64_t total = it.change.entry->bytes;
    switch (it.step) {
        case Item::Step::Downloaded:
        case Item::Step::Applied:
        case Item::Step::Refused: return total;
        case Item::Step::Downloading:
            return std::min<uint64_t>(total, received_ && downloading_ == static_cast<int>(i) ? received_->load() : it.received);
        default: return 0;
    }
}

uint64_t AssetOverrideSync::bytesDone() const {
    uint64_t n = 0;
    for (size_t i = 0; i < items_.size(); ++i) n += itemBytesDone(i);
    return n;
}

int AssetOverrideSync::filesTotal() const { return static_cast<int>(items_.size()); }

int AssetOverrideSync::filesDone() const {
    int n = 0;
    for (const Item& it : items_)
        if (it.step == Item::Step::Downloaded || it.step == Item::Step::Applied || it.step == Item::Step::Refused) ++n;
    return n;
}

float AssetOverrideSync::fraction() const {
    switch (phase_) {
        case Phase::Idle:
        case Phase::Ready: return 0.0f;
        case Phase::Done: return 1.0f;
        case Phase::Copying: return 0.92f;
        case Phase::Reloading: return 0.96f;
        default: break;
    }
    const uint64_t total = bytesTotal();
    const float bytes = total > 0 ? static_cast<float>(static_cast<double>(bytesDone()) / static_cast<double>(total))
                                  : (filesTotal() > 0 ? static_cast<float>(filesDone()) / static_cast<float>(filesTotal()) : 0.0f);
    return 0.9f * std::clamp(bytes, 0.0f, 1.0f);
}

bool AssetOverrideSync::trialsOnly() const {
    if (items_.empty()) return false;
    return std::all_of(items_.begin(), items_.end(), [](const Item& it) { return assetovr::isTrialChange(it.change.kind); });
}

}  // namespace cosmic
