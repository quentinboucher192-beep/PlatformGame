// Level editor: the levels open in tabs (each keeps its level, history, selection, camera and layer while another one
// is shown), the file explorer (« Mes niveaux » and the player's folders, « Campagne » by planet, « Importés » by
// package, « Récents », « Corbeille ») and what is done to the files from it (open, rename, duplicate, move to the bin
// and back, show in the folder), with their thumbnails decoded off the main thread (docs/EDITORS.md « Explorateur »).

#include <SDL3/SDL.h>
#include "CosmicVersion.h"
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <chrono>
#include <ctime>

#include "engine/rendering/HudArt.h"
#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "engine/core/Tasks.h"
#include "engine/core/WorkerResult.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/FolderList.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

/// A file's last change, « 2026-12-12 23:41 » ("" when unknown).
std::string editorFileDate(const fs::path& p) {
    std::error_code ec;
    const auto ft = fs::last_write_time(p, ec);
    if (ec) return {};
    const auto sys = std::chrono::time_point_cast<std::chrono::system_clock::duration>(ft - fs::file_time_type::clock::now() +
                                                                                       std::chrono::system_clock::now());
    const std::time_t t = std::chrono::system_clock::to_time_t(sys);
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmv);
    return buf;
}

namespace {

constexpr size_t kMaxLevelName = 80;
constexpr int kThumbJobs = 2;  // pictures decoded at the same time

fs::path trashDir() { return Paths::userLevelsDir() / "trash"; }
fs::path trashIndexFile() { return trashDir() / "index.json"; }

std::string fileDate(const fs::path& p) { return editorFileDate(p); }

/// A level's thumbnail next to its file: <stem>.thumb.png.
fs::path thumbOf(const fs::path& levelFile) { return levelFile.parent_path() / (Paths::toUtf8(levelFile.stem()) + ".thumb.png"); }

std::string quoted(const std::string& n) { return i18n::language() == Language::French ? "« " + n + " »" : "\"" + n + "\""; }

std::string trimmed(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
    return s.substr(a, b - a);
}

/// The bin's index ({"version": 1, "files": {"<file>": {"id", "name", "deleted"}}}): what each file was. Never
/// trusted: a file listed there that is not in the bin, a value of the wrong kind: ignored (the file's own name then).
Json readTrashIndex() {
    try {
        if (auto j = FileUtil::loadJsonIfExists(trashIndexFile()); j && j->is_object()) return *j;
    } catch (...) {
    }
    return Json::object();
}

void writeTrashIndex(Json j) {
    j["version"] = 1;
    std::error_code ec;
    fs::create_directories(trashDir(), ec);
    FileUtil::writeTextAtomicSoon(trashIndexFile(), j.dump(1));
}

std::string indexString(const Json& index, const std::string& file, const char* key) {
    const auto files = index.find("files");
    if (files == index.end() || !files->is_object()) return {};
    const auto e = files->find(file);
    if (e == files->end() || !e->is_object()) return {};
    const auto v = e->find(key);
    if (v == e->end() || !v->is_string()) return {};
    std::string s = v->get<std::string>();
    return s.size() <= 200 ? s : std::string{};
}

/// A plain file name of the bin (never a path elsewhere).
bool binFileName(const std::string& f) {
    return !f.empty() && f.size() <= 200 && f.find('/') == std::string::npos && f.find('\\') == std::string::npos && f != "." && f != ".." &&
           f.size() > 5 && f.compare(f.size() - 5, 5, ".json") == 0 && f != "index.json";
}

}  // namespace

// ================================================================== tabs

void LevelEditorScene::stashDoc() {
    if (docs_.empty()) docs_.resize(1);
    Doc& d = docs_[static_cast<size_t>(activeDoc_)];
    d.level = std::move(level_);
    d.builtinSource = builtinSource_;
    d.readOnly = readOnly_;
    d.dirty = dirty_;
    d.autosaveAvailable = autosaveAvailable_;
    d.readOnlySource = readOnlySource_;
    d.assetRoot = assetRoot_;
    d.lastSaved = lastSaved_;
    d.activeLayer = activeLayer_;
    d.mountRoot = mountRoot_;
    d.mounted = mounted_;
    d.history = std::move(history_);
    d.selection = std::move(selection_);
    d.explorerOpen = std::move(explorerOpen_);
    d.cam = cam_;
    d.groupCounter = groupCounter_;
    if (mounted_) g_.app.resources().popMount();
    mounted_ = false;
    level_ = LevelData{};
    history_ = EditorHistory{};
    selection_.clear();
    explorerOpen_.clear();
    // Kept on the disk too while it waits behind another tab.
    if (d.dirty && !d.readOnly) autosaveLevel(d.level);
}

void LevelEditorScene::restoreDoc(int index) {
    activeDoc_ = index;
    Doc& d = docs_[static_cast<size_t>(index)];
    level_ = std::move(d.level);
    builtinSource_ = d.builtinSource;
    readOnly_ = d.readOnly;
    dirty_ = d.dirty;
    autosaveAvailable_ = d.autosaveAvailable;
    readOnlySource_ = d.readOnlySource;
    assetRoot_ = d.assetRoot;
    lastSaved_ = d.lastSaved;
    activeLayer_ = d.activeLayer;
    mountRoot_ = d.mountRoot;
    history_ = std::move(d.history);
    selection_ = std::move(d.selection);
    explorerOpen_ = std::move(d.explorerOpen);
    cam_ = d.cam;
    groupCounter_ = d.groupCounter;
    const bool mount = d.mounted && !mountRoot_.empty();
    d = Doc{};
    if (mount) {
        g_.app.resources().pushMount(mountRoot_);
        mounted_ = true;
    }
    // What belonged to the view of the tab shown before.
    drag_ = Drag::None;
    hovered_.clear();
    pickTarget_.clear();
    cycleOpen_ = cyclePlay_ = false;
    cycleTime_ = 0.0f;
    issues_.clear();
    checksDirty_ = true;
    removedObjects_.clear();
    autosaveTimer_ = 0.0f;
    g_.ui.stopEditing();
    rebuildPreview();  // the preview world of this tab, at once
}

void LevelEditorScene::switchDoc(int index) {
    if (index == activeDoc_ || index < 0 || index >= static_cast<int>(docs_.size())) return;
    stashDoc();
    restoreDoc(index);
}

int LevelEditorScene::docOf(const std::string& levelId) const {
    for (int k = 0; k < static_cast<int>(docs_.size()); ++k)
        if (docLevel(k).id == levelId) return k;
    return -1;
}

bool LevelEditorScene::takeSlot(bool newTab) {
    if (!multiDoc()) return true;
    if (docs_.empty()) docs_.resize(1);
    if (!newTab && !dirty_) return true;  // the shown tab holds no change: the level replaces it
    if (docs_.size() >= kMaxDocs) {
        flash("Huit niveaux sont déjà ouverts : fermez un onglet pour en ouvrir un autre.", true);
        return false;
    }
    stashDoc();
    docs_.emplace_back();
    activeDoc_ = static_cast<int>(docs_.size()) - 1;
    readOnlySource_.clear();
    assetRoot_.clear();
    mountRoot_.clear();
    lastSaved_.clear();
    autosaveAvailable_ = false;
    dirty_ = false;
    return true;
}

bool LevelEditorScene::openInTab(const std::string& id, bool newTab) {
    if (!multiDoc()) {
        flash("Un seul niveau à la fois ici (projet en direct ou révision de la campagne).", true);
        return false;
    }
    if (const int k = docOf(id); k >= 0) {
        switchDoc(k);
        return true;
    }
    const int before = activeDoc_;
    const size_t count = docs_.size();
    if (!takeSlot(newTab)) return false;
    if (openLevel(id)) {
        explorerOpen_.insert(activeLayer_);
        explorer_.store().touchRecent(id);
        explorer_.save();
        itemsDirty_ = true;
        return true;
    }
    if (docs_.size() > count) {  // the new tab given up: the one shown before again
        docs_.pop_back();
        restoreDoc(before);
    }
    return false;
}

void LevelEditorScene::closeDoc(int index) {
    if (!multiDoc() || index < 0 || index >= static_cast<int>(docs_.size())) return;
    if (!docDirty(index)) {
        closeDocNow(index);
        return;
    }
    const std::string id = docLevel(index).id, name = docLevel(index).name;
    std::vector<shell::ConfirmButton> b;
    b.push_back({"Enregistrer", [this, id] {
                     const int k = docOf(id);
                     if (k < 0) return;
                     switchDoc(k);
                     if (save()) closeDocNow(docOf(id));
                 },
                 true, false, false});
    b.push_back({"Ne pas enregistrer", [this, id] {
                     const int k = docOf(id);
                     if (k < 0) return;
                     // Its changes stay in the autosave (Fichier › Restaurer la sauvegarde automatique).
                     autosaveLevel(docLevel(k));
                     if (k == activeDoc_) dirty_ = false;
                     else docs_[static_cast<size_t>(k)].dirty = false;
                     closeDocNow(k);
                 },
                 false, true, false});
    b.push_back({"Annuler", {}, false, false, true});
    shell_.confirm.open(i18n::tr("Enregistrer les modifications ?"),
                        quoted(name) + "\n" + i18n::tr("Ce niveau a des modifications non enregistrées. Sans enregistrement, elles ne restent que dans la sauvegarde automatique."),
                        std::move(b), true);
}

void LevelEditorScene::closeDocNow(int index) {
    if (!multiDoc() || index < 0 || index >= static_cast<int>(docs_.size())) return;
    if (docs_.size() == 1) {
        // The last tab: an empty « Nouveau niveau » in its place (written only once saved), the explorer at hand.
        if (mounted_) g_.app.resources().popMount();
        mounted_ = false;
        mountRoot_.clear();
        assetRoot_.clear();
        readOnlySource_.clear();
        newUntitled(0);
        focusExplorer();
        return;
    }
    if (index == activeDoc_) {
        if (mounted_) g_.app.resources().popMount();
        mounted_ = false;
        docs_.erase(docs_.begin() + index);
        restoreDoc(std::min(index, static_cast<int>(docs_.size()) - 1));
    } else {
        docs_.erase(docs_.begin() + index);
        if (index < activeDoc_) --activeDoc_;
    }
}

bool LevelEditorScene::anyDirty() const {
    for (int k = 0; k < static_cast<int>(docs_.size()); ++k)
        if (docDirty(k)) return true;
    return dirty_;
}

bool LevelEditorScene::saveAll() {
    bool ok = true;
    for (int k = 0; k < static_cast<int>(docs_.size()); ++k) {
        if (k == activeDoc_ || !docs_[static_cast<size_t>(k)].dirty) continue;
        Doc& d = docs_[static_cast<size_t>(k)];
        if (d.readOnly) {
            ok = false;
            continue;
        }
        d.level.metadata["editedWith"] = std::string("Cosmic Platformer ") + COSMIC_VERSION_STRING;
        d.level.metadata["savedAt"] = FileUtil::nowString();
        if (!g_.content.saveUserLevel(d.level)) {
            flash("Échec de l'enregistrement de " + d.level.name, true);
            ok = false;
            continue;
        }
        d.dirty = false;
        d.lastSaved = FileUtil::nowString();
        std::error_code ec;
        fs::remove(Paths::autosaveDir() / (FileUtil::slugify(d.level.id) + ".json"), ec);
        d.autosaveAvailable = false;
    }
    if (dirty_) ok = save() && ok;
    itemsDirty_ = true;
    return ok;
}

void LevelEditorScene::autosaveLevel(const LevelData& level) const {
    if (level.id.empty()) return;
    const fs::path p = Paths::autosaveDir() / (FileUtil::slugify(level.id) + ".json");
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    // Off the main thread (FileUtil: written behind; read back as it is meanwhile).
    FileUtil::writeTextAtomicSoon(p, level.toJson().dump(2) + "\n");
}

void LevelEditorScene::requestQuit() {
    if (campaignMode_ || retouche_) {
        if (dirty_) modal_ = Modal::ConfirmQuit;
        else g_.app.popScene();  // back to ADMINISTRATION › Campagne
        return;
    }
    if (anyDirty()) modal_ = Modal::ConfirmQuit;
    else leaveEditor();
}

void LevelEditorScene::leaveEditor() { g_.app.switchScene(makeEditorExit(g_, level_.id)); }

void LevelEditorScene::openNewDialog() {
    if (!multiDoc()) return;
    modal_ = Modal::New;
    newId_.clear();
    newName_.clear();
    newError_.clear();
    newFolderTarget_.clear();  // « Nouveau niveau ici… » sets it after this call
    newFocus_ = true;          // the name is typed at once (a gamepad: « Créer » at hand)
}

void LevelEditorScene::focusExplorer() {
    if (!multiDoc()) return;
    if (!layout_.shown("panel.explorer", true)) layout_.setShown("panel.explorer", true);
    // A gamepad cannot type: the filter only takes the focus (edited, it would keep every button for itself).
    explorer_.focusFilter(g_.app.input().lastDevice() != InputDevice::Gamepad);
}

std::string LevelEditorScene::freeLevelId(const std::string& base, int* number, int closingDoc, bool skipAutosave) const {
    // The file is slugify(id) + « .json », cut at 48 bytes: the number must survive that cut (a long name numbered after
    // the cut lost its « _2 » and took the file of the first level), and the file itself must not exist.
    const auto candidate = [&](int k) {
        const std::string suffix = k > 1 ? "_" + std::to_string(k) : std::string();
        std::string b = base.substr(0, 48 - std::min<size_t>(suffix.size(), 40));
        while (!b.empty() && b.back() == '_') b.pop_back();
        return b + suffix;
    };
    const auto taken = [&](const std::string& s) {
        const int d = docOf(s);
        // (« con », « nul », « com1 »… are Windows' own: no file can bear them)
        return FileUtil::slugify(s) != s || !Paths::isSafeRelative(s + ".json") || g_.content.levelIdExists(s) || (d >= 0 && d != closingDoc) ||
               FileUtil::exists(Paths::userLevelsDir() / (s + ".json")) || (skipAutosave && FileUtil::exists(Paths::autosaveDir() / (s + ".json")));
    };
    int n = 1;
    std::string id = candidate(n);
    while (taken(id) && n < 100000) id = candidate(++n);
    if (number) *number = n;
    return id;
}

void LevelEditorScene::newUntitled(int closingDoc) {
    // Never the id of a level that exists (saving it would replace that level's file without a word).
    int n = 1;
    const std::string id = freeLevelId("nouveau_niveau", &n, closingDoc);
    loadDocument(LevelData::makeEmpty(id, i18n::tr("Nouveau niveau") + (n > 1 ? " " + std::to_string(n) : std::string()), "sylvanox"), false);
    lastSaved_.clear();
    explorerOpen_ = {activeLayer_};
    // The changes of a level left without saving are in its autosave: offered again.
    autosaveAvailable_ = FileUtil::exists(Paths::autosaveDir() / (FileUtil::slugify(id) + ".json"));
    if (autosaveAvailable_) flash("Une sauvegarde automatique existe pour ce niveau : Fichier › Restaurer la sauvegarde automatique.");
}

void LevelEditorScene::cutSelection() {
    if (selection_.empty() || readOnly_) return;
    copySelection();
    deleteSelection();
}

void LevelEditorScene::restoreAutosave() {
    if (auto j = FileUtil::loadJson(Paths::autosaveDir() / (FileUtil::slugify(level_.id) + ".json"))) {
        applyJson(*j);
        markChanged("Restauration");
        autosaveAvailable_ = false;
        flash("Sauvegarde automatique restaurée : enregistrez pour la garder.");
    }
}

// ============================================================== the files

void LevelEditorScene::rebuildItems() {
    itemsDirty_ = false;
    counts_.clear();
    sections_.clear();
    items_.clear();
    {
        explorer::Section s;
        s.id = "mine";
        s.title = "Mes niveaux";
        s.userFolders = true;
        s.empty = "Aucun niveau : Fichier › Nouveau niveau";
        sections_.push_back(s);
    }
    explorer::Section campaign;
    campaign.id = "campaign";
    campaign.title = "Campagne";
    campaign.ordered = true;
    campaign.foldersStartOpen = false;
    {
        explorer::Section s;
        s.id = "imported";
        s.title = "Importés";
        s.verbatimFolders = true;
        s.empty = "Aucun niveau importé";
        s.foldersStartOpen = true;
        sections_.push_back(s);
    }
    {
        explorer::Section s;
        s.id = "recent";
        s.title = "Récents";
        s.ordered = true;
        s.empty = "Aucun niveau ouvert récemment";
        sections_.push_back(s);
    }
    {
        explorer::Section s;
        s.id = "trash";
        s.title = "Corbeille";
        s.ordered = true;
        s.startOpen = false;
        s.empty = "La corbeille est vide";
        sections_.push_back(s);
    }
    auto planetName = [&](const std::string& id) {
        const PlanetData* p = g_.content.planet(id);
        return p ? p->name : id;
    };
    auto planetColor = [&](const std::string& id) {
        const PlanetData* p = g_.content.planet(id);
        return p ? p->color : Color{57, 240, 216, 255};
    };
    // Campagne: each planet's levels in the order they are played, then the other official levels by planet.
    std::set<std::string> listed;
    for (const PlanetData* p : g_.content.campaignPlanets()) {
        campaign.folderOrder.push_back(p->name);
        for (const LevelEntry* e : g_.content.levelsForPlanet(p->id)) {
            if (e->source != ContentSource::Builtin || listed.count(e->id)) continue;
            explorer::Item it;
            it.id = "campaign:" + e->id;
            it.ref = e->id;
            it.section = "campaign";
            it.folder = p->name;
            it.name = e->name.empty() ? e->id : e->name;
            it.detail = e->id;
            it.search = e->id;
            it.readOnly = true;
            it.accent = p->color;
            items_.push_back(it);
            listed.insert(e->id);
        }
    }
    for (const LevelEntry* e : g_.content.levels()) {
        explorer::Item it;
        it.ref = e->id;
        it.name = e->name.empty() ? e->id : e->name;
        it.search = e->id;
        it.accent = planetColor(e->planet);
        if (e->source == ContentSource::User) {
            it.id = "mine:" + e->id;
            it.section = "mine";
            it.verbatim = true;
            const std::string date = fileDate(e->path);
            it.detail = i18n::tr(planetName(e->planet)) + (date.empty() ? "" : " · " + date);
        } else if (e->source == ContentSource::Package) {
            it.id = "imported:" + e->id;
            it.section = "imported";
            it.verbatim = true;
            it.readOnly = true;
            const PackageInfo* pk = g_.content.package(e->packageId);
            it.folder = pk && !pk->name.empty() ? pk->name : (e->packageId.empty() ? std::string("?") : e->packageId);
            if (it.folder.find('/') != std::string::npos) std::replace(it.folder.begin(), it.folder.end(), '/', '-');
            it.detail = e->id;
        } else {
            if (listed.count(e->id)) continue;
            it.id = "campaign:" + e->id;
            it.section = "campaign";
            it.folder = planetName(e->planet);
            it.detail = e->id;
            it.readOnly = true;
        }
        items_.push_back(it);
    }
    sections_.insert(sections_.begin() + 1, campaign);
    // Récents: the levels last opened that are still there.
    for (const std::string& ref : explorer_.store().recent()) {
        const LevelEntry* e = g_.content.level(ref);
        if (!e) continue;
        explorer::Item it;
        it.id = "recent:" + ref;
        it.ref = ref;
        it.section = "recent";
        it.name = e->name.empty() ? e->id : e->name;
        it.verbatim = e->source != ContentSource::Builtin;
        it.readOnly = e->source != ContentSource::User;
        it.detail = i18n::tr(contentSourceLabel(e->source)) + " · " + e->id;
        it.search = e->id;
        it.accent = planetColor(e->planet);
        items_.push_back(it);
    }
    // Corbeille: the files of levels/trash, the newest first.
    const Json index = readTrashIndex();
    std::vector<std::pair<std::string, explorer::Item>> bin;
    std::error_code ec;
    for (fs::directory_iterator d(trashDir(), ec), end; !ec && d != end; d.increment(ec)) {
        const std::string file = Paths::toUtf8(d->path().filename());
        if (!binFileName(file) || !d->is_regular_file(ec)) continue;
        explorer::Item it;
        it.id = "trash:" + file;
        it.ref = file;
        it.section = "trash";
        it.name = indexString(index, file, "name");
        if (it.name.empty()) it.name = Paths::toUtf8(d->path().stem());
        it.verbatim = true;
        it.readOnly = true;
        std::string when = indexString(index, file, "deleted");
        if (when.empty()) when = fileDate(d->path());
        it.detail = i18n::tr("Supprimé le") + " " + when;
        it.search = indexString(index, file, "id");
        it.accent = Color{255, 77, 109, 255};
        bin.emplace_back(when, it);
    }
    std::stable_sort(bin.begin(), bin.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (auto& [when, it] : bin) items_.push_back(std::move(it));
}

TexturePtr LevelEditorScene::thumbnailOf(const fs::path& png) {
    const std::string key = Paths::toUtf8(png);
    Thumb& t = thumbs_[key];
    if (t.done) return t.tex;
    if (t.job.valid()) {
        if (auto s = takeIfReady(t.job, "vignette de l'explorateur")) {
            if (*s) {
                t.tex = g_.app.renderer().textureFromSurface(*s, "<thumbnail>", false);
                SDL_DestroySurface(*s);
            }
            t.done = true;
            t.job = {};
        } else if (!t.job.valid()) {
            t.done = true;  // the worker failed (told by takeIfReady): its glyph from now on
        }
        return t.tex;
    }
    int running = 0;
    for (const auto& [k, other] : thumbs_) running += other.job.valid() ? 1 : 0;
    if (running < kThumbJobs)
        t.job = COSMIC_ASYNC([png]() -> SDL_Surface* {
            std::error_code ec;
            if (!fs::exists(png, ec)) return nullptr;
            return IMG_Load(Paths::toUtf8(png).c_str());
        });
    return nullptr;
}

void LevelEditorScene::fileMenu(const explorer::Row& row, const explorer::Item* item, std::vector<shell::MenuItem>& m) {
    const bool multi = multiDoc();
    if (!item) {
        if (row.section == "mine" && (row.kind == explorer::Row::Kind::Section || row.kind == explorer::Row::Kind::Folder)) {
            const std::string folder = row.kind == explorer::Row::Kind::Folder ? row.folder : std::string{};
            std::vector<shell::MenuItem> front;
            front.push_back(shell::command("newhere", "Nouveau niveau ici…", "", [this, folder] {
                openNewDialog();
                newFolderTarget_ = folder;
            }, multi));
            front.push_back(shell::separator());
            m.insert(m.begin(), front.begin(), front.end());
        }
        if (row.section == "trash" && row.kind == explorer::Row::Kind::Section) {
            bool any = false;
            for (const auto& it : items_) any = any || it.section == "trash";
            shell::MenuItem e = shell::command("empty", "Vider la corbeille…", "", [this] {
                std::vector<shell::ConfirmButton> b;
                b.push_back({"Vider la corbeille", [this] {
                                 for (const auto& it : items_)
                                     if (it.section == "trash") deleteFromTrash(it.ref);
                                 itemsDirty_ = true;
                             },
                             false, true, false});
                b.push_back({"Annuler", {}, true, false, true});
                shell_.confirm.open("Vider la corbeille ?", "Les niveaux de la corbeille seront supprimés définitivement.", std::move(b));
            }, any);
            e.danger = true;
            m.push_back(e);
        }
        return;
    }
    if (item->section == "trash") {
        const std::string file = item->ref, name = item->name;
        m.push_back(shell::command("restore", "Restaurer", "", [this, file] { restoreFromTrash(file); }));
        m.push_back(shell::separator());
        m.push_back(shell::command("show", "Afficher dans le dossier", "", [this] { showInFolder(trashDir()); }));
        m.push_back(shell::separator());
        shell::MenuItem del = shell::command("delete", "Supprimer définitivement…", "Suppr", [this, file, name] {
            std::vector<shell::ConfirmButton> b;
            b.push_back({"Supprimer définitivement", [this, file] {
                             deleteFromTrash(file);
                             itemsDirty_ = true;
                         },
                         false, true, false});
            b.push_back({"Annuler", {}, true, false, true});
            shell_.confirm.open(i18n::tr("Supprimer définitivement ?"), quoted(name) + "\n" + i18n::tr("Ce niveau ne pourra plus être restauré."),
                                std::move(b), true);
        });
        del.danger = true;
        m.push_back(del);
        return;
    }
    const LevelEntry* e = g_.content.level(item->ref);
    if (!e) return;
    const std::string id = e->id, name = item->name;
    const bool user = e->source == ContentSource::User;
    const bool open = docOf(id) >= 0;
    m.push_back(shell::command("open", "Ouvrir", "Entrée", [this, id] { openInTab(id, false); }, multi));
    m.push_back(shell::command("opentab", "Ouvrir dans un nouvel onglet", "", [this, id] { openInTab(id, true); },
                               multi && (open || docs_.size() < kMaxDocs)));
    m.push_back(shell::separator());
    if (user) {
        m.push_back(explorer_.renameCommand("i:" + item->id));
        m.push_back(shell::command("duplicate", "Dupliquer", "", [this, id] { duplicateLevelFile(id); }));
        if (item->section == "mine") m.push_back(explorer_.moveToCommand(shell_, *item));
    } else {
        m.push_back(shell::command("duplicate", "Dupliquer pour modifier", "", [this, id] { duplicateLevelFile(id); }));
    }
    if (item->section == "recent")
        m.push_back(shell::command("forget", "Retirer des récents", "", [this, id] {
            explorer_.store().forgetRecent(id);
            explorer_.save();
            itemsDirty_ = true;
        }));
    m.push_back(shell::separator());
    const fs::path folder = e->path.parent_path();
    m.push_back(shell::command("show", "Afficher dans le dossier", "", [this, folder] { showInFolder(folder); }));
    if (user) {
        m.push_back(shell::separator());
        shell::MenuItem del = shell::command("delete", "Supprimer…", "Suppr", [this, id, name] {
            std::vector<shell::ConfirmButton> b;
            b.push_back({"Mettre à la corbeille", [this, id] { trashLevel(id); }, false, true, false});
            b.push_back({"Annuler", {}, true, false, true});
            const bool openNow = docOf(id) >= 0;
            shell_.confirm.open(i18n::tr("Mettre le niveau à la corbeille ?"),
                                quoted(name) + "\n" +
                                    i18n::tr(openNow ? "Son onglet se ferme, ses modifications non enregistrées sont perdues. Il pourra être restauré depuis la Corbeille."
                                                     : "Il pourra être restauré depuis la Corbeille."),
                                std::move(b), true);
        });
        del.danger = true;
        m.push_back(del);
    }
}

bool LevelEditorScene::renameLevel(const std::string& id, const std::string& name) {
    const std::string n = trimmed(name);
    const LevelEntry* e = g_.content.level(id);
    if (n.empty() || !e || e->source != ContentSource::User) return false;
    if (n.size() > kMaxLevelName) {
        flash("Ce nom est trop long (80 caractères au plus).", true);
        return false;
    }
    // The file renamed at once (its display name only: its id and its file stay); an open tab takes the new name
    // without its own changes being saved.
    auto lvl = g_.content.loadLevel(id);
    if (!lvl) {
        flash("Impossible de lire ce niveau pour le renommer.", true);
        return false;
    }
    lvl->name = n;
    if (!g_.content.saveUserLevel(*lvl)) {
        flash("Échec de l'enregistrement", true);
        return false;
    }
    if (const int k = docOf(id); k >= 0) {
        if (k == activeDoc_) level_.name = n;
        else docs_[static_cast<size_t>(k)].level.name = n;
    }
    itemsDirty_ = true;
    return true;
}

std::string LevelEditorScene::duplicateLevelFile(const std::string& id) {
    const LevelEntry* e = g_.content.level(id);
    std::string err;
    auto lvl = e ? g_.content.loadLevel(id, &err) : std::nullopt;
    if (!lvl) {
        flash("Impossible de dupliquer ce niveau : " + err, true);
        return {};
    }
    const std::string base = FileUtil::slugify(id + "_copie");
    const std::string nid = freeLevelId(base);
    const bool user = e->source == ContentSource::User;
    const std::string package = e->source == ContentSource::Package ? e->packageId : std::string{};
    const fs::path fromThumb = thumbOf(e->path);
    lvl->id = nid;
    lvl->name += " (copie)";
    if (g_.online.loggedIn()) lvl->author = g_.online.username();
    lvl->metadata.erase("generator");
    lvl->metadata["revision"] = 1;
    lvl->metadata["duplicatedFrom"] = id;
    if (!package.empty()) lvl->metadata["assetPackage"] = package;
    if (!g_.content.saveUserLevel(*lvl)) {
        flash("Échec de l'enregistrement", true);
        return {};
    }
    if (user) {
        std::error_code ec;
        if (fs::exists(fromThumb, ec)) fs::copy_file(fromThumb, Paths::userLevelsDir() / (FileUtil::slugify(nid) + ".thumb.png"), fs::copy_options::overwrite_existing, ec);
        // Next to its original in the player's folders.
        explorer_.store().setFolder("mine", "mine:" + nid, explorer_.store().folderOf("mine", "mine:" + id));
        explorer_.save();
    }
    itemsDirty_ = true;
    revealedFile_ = "mine:" + nid;
    flash("Copie créée : " + nid);
    return nid;
}

void LevelEditorScene::trashLevel(const std::string& id) {
    const LevelEntry* e = g_.content.level(id);
    if (!e || e->source != ContentSource::User) return;
    // Its tab closes first (what it held unsaved goes with it).
    if (const int k = docOf(id); k >= 0) {
        if (k == activeDoc_) dirty_ = false;
        else docs_[static_cast<size_t>(k)].dirty = false;
        closeDocNow(k);
        e = g_.content.level(id);
        if (!e) return;
    }
    std::error_code ec;
    fs::create_directories(trashDir(), ec);
    const fs::path src = e->path;
    const std::string stem = Paths::toUtf8(src.stem());
    fs::path dst = trashDir() / (stem + ".json");
    for (int n = 2; fs::exists(dst, ec); ++n) dst = trashDir() / (stem + "-" + std::to_string(n) + ".json");
    ec.clear();
    fs::rename(src, dst, ec);
    if (ec) {
        flash("Impossible de mettre ce niveau à la corbeille : " + ec.message(), true);
        return;
    }
    const fs::path thumb = thumbOf(src);
    if (fs::exists(thumb, ec)) fs::rename(thumb, thumbOf(dst), ec);
    if (auto t = thumbs_.find(Paths::toUtf8(thumb)); t != thumbs_.end() && !t->second.job.valid()) thumbs_.erase(t);
    Json index = readTrashIndex();
    if (!index.contains("files") || !index["files"].is_object()) index["files"] = Json::object();
    const std::string name = e->name;
    index["files"][Paths::toUtf8(dst.filename())] = {{"id", id}, {"name", name}, {"deleted", FileUtil::nowString()}};
    writeTrashIndex(index);
    g_.content.deleteUserLevel(id);  // its entry (its file is in the bin already)
    explorer_.store().forget("mine", "mine:" + id);
    explorer_.store().forgetRecent(id);
    explorer_.save();
    itemsDirty_ = true;
    flash("Niveau mis à la corbeille : " + name);
}

void LevelEditorScene::restoreFromTrash(const std::string& file) {
    if (!binFileName(file)) return;
    const fs::path p = trashDir() / file;
    const auto text = FileUtil::readText(p);
    std::optional<LevelData> lvl;
    if (text) lvl = LevelData::fromJson(Json::parse(*text, nullptr, false));
    if (!lvl || lvl->id.empty()) {
        flash("Ce fichier de la corbeille n'est pas un niveau lisible.", true);
        return;
    }
    if (g_.content.levelIdExists(lvl->id)) {
        // A level took its id meanwhile: restored under a free one.
        const std::string base = FileUtil::slugify(lvl->id + "_restaure");
        lvl->id = freeLevelId(base);
    }
    if (!g_.content.saveUserLevel(*lvl)) {
        flash("Échec de l'enregistrement", true);
        return;
    }
    std::error_code ec;
    if (fs::exists(thumbOf(p), ec)) fs::rename(thumbOf(p), Paths::userLevelsDir() / (FileUtil::slugify(lvl->id) + ".thumb.png"), ec);
    fs::remove(p, ec);
    Json index = readTrashIndex();
    if (index.contains("files") && index["files"].is_object()) index["files"].erase(file);
    writeTrashIndex(index);
    itemsDirty_ = true;
    revealedFile_ = "mine:" + lvl->id;
    flash("Niveau restauré : " + lvl->name);
}

void LevelEditorScene::deleteFromTrash(const std::string& file) {
    if (!binFileName(file)) return;
    const fs::path p = trashDir() / file;
    std::error_code ec;
    fs::remove(p, ec);
    fs::remove(thumbOf(p), ec);
    Json index = readTrashIndex();
    if (index.contains("files") && index["files"].is_object()) index["files"].erase(file);
    writeTrashIndex(index);
}

void LevelEditorScene::showInFolder(const fs::path& folder) {
    if (opener_.pending()) return;  // the one asked before is still opening
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (opener_.open(UrlOpener::fileUrl(folder))) flash("Ouverture du dossier…");
}

// ============================================================ the panel

void LevelEditorScene::drawFileExplorer(const Rect& r) {
    UIContext& ui = g_.ui;
    if (itemsDirty_) rebuildItems();
    if (!revealedFile_.empty()) {
        explorer_.reveal(revealedFile_, items_);
        revealedFile_.clear();
    }
    // The levels open in a tab: a dot on their rows.
    std::set<std::string> open;
    for (int k = 0; k < static_cast<int>(docs_.size()); ++k) open.insert(docLevel(k).id);
    if (docs_.empty()) open.insert(level_.id);
    for (explorer::Item& it : items_) it.marked = it.section != "trash" && open.count(it.ref) > 0;

    ui.pushId("files");
    // Two commands in sight (also in the context menus and in Fichier).
    const float bh = ui.s(32), gap = ui.s(6);
    {
        const float bw = (r.w - gap) * 0.5f;
        UIContext::ButtonStyle st;
        st.small = true;
        st.fontSize = std::min(ui.fitFont("Nouveau niveau", FontFace::Bold, 15, bw - ui.s(14), 0.6f),
                               ui.fitFont("Nouveau dossier", FontFace::Bold, 15, bw - ui.s(14), 0.6f));
        if (ui.button("newlevel", {r.x, r.y, bw, bh}, ui.elide("Nouveau niveau", FontFace::Bold, st.fontSize, bw - ui.s(14)), st)) {
            openNewDialog();
            newFolderTarget_.clear();
        }
        if (ui.button("newfolder", {r.x + bw + gap, r.y, bw, bh}, ui.elide("Nouveau dossier", FontFace::Bold, st.fontSize, bw - ui.s(14)), st)) {
            shell::MenuItem cmd = explorer_.newFolderCommand("mine", "");
            if (cmd.action) cmd.action();
        }
    }
    ui.popId();
    // The selected file's card at the bottom (when there is room for it and the list).
    const explorer::Item* sel = explorer_.selectedItem(items_);
    const float cardH = ui.s(128);
    const bool card = sel && r.h - bh - gap >= cardH + ui.s(200);
    Rect tree{r.x, r.y + bh + gap, r.w, r.h - bh - gap - (card ? cardH + gap : 0.0f)};
    explorer::View::Callbacks cb;
    cb.open = [this](const explorer::Item& it, bool newTab) {
        if (it.section == "trash") {
            flash("Restaurez d'abord ce niveau (clic droit › Restaurer).", true);
            return;
        }
        openInTab(it.ref, newTab);
    };
    cb.menu = [this](const explorer::Row& row, const explorer::Item* it, std::vector<shell::MenuItem>& m) { fileMenu(row, it, m); };
    cb.rename = [this](const explorer::Item& it, const std::string& name) { return renameLevel(it.ref, name); };
    cb.thumbnail = [this](const explorer::Item& it) -> TexturePtr {
        if (it.section == "trash") return thumbnailOf(thumbOf(trashDir() / it.ref));
        const LevelEntry* e = g_.content.level(it.ref);
        if (!e || e->source != ContentSource::User) return nullptr;
        return thumbnailOf(thumbOf(e->path));
    };
    cb.notify = [this](const std::string& m) { flash(m, true); };
    explorer_.draw(ui, shell_, tree, sections_, items_, cb);
    sel = explorer_.selectedItem(items_);  // the draw may have changed it (or rebuilt nothing: same list)
    if (card && sel) drawFilePreview({r.x, r.bottom() - cardH, r.w, cardH}, *sel);
}

void LevelEditorScene::drawFilePreview(const Rect& r, const explorer::Item& item) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.panel(r, ui.s(8), Color{16, 24, 48, 240});
    art.rim(r, ui.s(8), ui.theme().border, std::max(1.0f, ui.s(1)));
    const float pad = ui.s(8);
    // Its picture (or its colour), as wide as 16:10 of the card's height allows.
    const float th = r.h - 2.0f * pad, tw = std::min(th * 1.6f, r.w * 0.42f);
    const Rect pic{r.x + pad, r.y + pad, tw, th};
    const LevelEntry* e = item.section == "trash" ? nullptr : g_.content.level(item.ref);
    fs::path file = item.section == "trash" ? trashDir() / item.ref : (e ? e->path : fs::path{});
    TexturePtr tex = nullptr;
    if (item.section == "trash" || (e && e->source == ContentSource::User)) tex = thumbnailOf(thumbOf(file));
    art.panel(pic, ui.s(6), Color{6, 10, 22, 255});
    if (tex && tex->width() > 0 && tex->height() > 0) {
        const float k = std::min(pic.w / static_cast<float>(tex->width()), pic.h / static_cast<float>(tex->height()));
        const float w = static_cast<float>(tex->width()) * k, h = static_cast<float>(tex->height()) * k;
        ui.r().drawTexture(*tex, nullptr, {pic.center().x - w * 0.5f, pic.center().y - h * 0.5f, w, h});
    } else {
        const Color c = item.accent.a ? item.accent : ui.theme().accent;
        art.panel(pic.expanded(-ui.s(10)), ui.s(4), c.withAlphaF(0.18f));
        const std::string none = "Pas de vignette";
        const float fs = ui.fitFont(none, FontFace::Body, 13, pic.w - ui.s(12), 0.6f);
        ui.label(ui.elide(none, FontFace::Body, fs, pic.w - ui.s(12)), pic.center(), fs, ui.theme().textDim, Align::Center, FontFace::Body, VAlign::Middle);
    }
    art.rim(pic, ui.s(6), ui.theme().border, std::max(1.0f, ui.s(1)));
    // Its facts, one line each, measured to the room at the right of the picture.
    const float x = pic.right() + ui.s(10), room = r.right() - pad - x;
    if (room < ui.s(40)) return;
    std::vector<std::pair<std::string, bool>> lines;  // text (already in the player's language), bold
    lines.push_back({item.verbatim ? item.name : i18n::tr(item.name), true});
    const std::string sep = i18n::language() == Language::French ? " : " : ": ";
    if (item.section == "trash") {
        lines.push_back({i18n::tr("Dans la corbeille"), false});
        lines.push_back({item.detail, false});
    } else if (e) {
        lines.push_back({i18n::tr("Identifiant") + sep + e->id, false});
        const PlanetData* p = g_.content.planet(e->planet);
        lines.push_back({i18n::tr(contentSourceLabel(e->source)) + " · " + i18n::tr(p ? p->name : e->planet), false});
        const std::string date = fileDate(e->path);
        if (!date.empty()) lines.push_back({i18n::tr("Modifié le") + " " + date, false});
    }
    // How many objects: the open tab's own count, else the file's (read off the main thread, once).
    int objects = -2;
    if (e && docOf(e->id) >= 0) {
        objects = static_cast<int>(docLevel(docOf(e->id)).objects.size());
    } else if (!file.empty()) {
        const std::string key = Paths::toUtf8(file);
        if (auto c = counts_.find(key); c != counts_.end()) {
            objects = c->second;
        } else if (auto j = countJobs_.find(key); j != countJobs_.end()) {
            if (auto n = takeIfReady(j->second, "objets d'un niveau")) {
                counts_[key] = *n;
                countJobs_.erase(j);
            } else if (!j->second.valid()) {  // the worker failed (told by takeIfReady): no count
                counts_[key] = -1;
                countJobs_.erase(j);
            }
        } else {
            countJobs_[key] = COSMIC_ASYNC([file]() -> int {
                const auto t = FileUtil::readText(file);
                if (!t) return -1;
                const Json j = Json::parse(*t, nullptr, false);
                if (!j.is_object() || !j.contains("objects") || !j["objects"].is_array()) return -1;
                return static_cast<int>(j["objects"].size());
            });
        }
    }
    if (objects >= 0) lines.push_back({i18n::tr(std::to_string(objects) + (objects > 1 ? " objets" : " objet")), false});
    const float lineH = (r.h - 2.0f * pad) / static_cast<float>(std::max<size_t>(lines.size(), 4));
    float y = r.y + pad + lineH * 0.5f;
    i18n::Verbatim shown;  // every line is in the player's language already
    for (const auto& [text, bold] : lines) {
        const float size = bold ? 15.0f : 13.0f;
        const FontFace face = bold ? FontFace::Bold : FontFace::Body;
        ui.label(ui.elide(text, face, size, room), {x, y}, size, bold ? ui.theme().text : ui.theme().textDim, Align::Left, face, VAlign::Middle);
        y += lineH;
    }
}

void LevelEditorScene::drawDocTabs(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.flat(r, 0.0f, {9, 13, 28, 255});
    art.flat({r.x, r.bottom() - 1, r.w, 1}, 0.0f, ui.theme().border);
    if (!multiDoc()) {
        // One document here (a live project, a campaign revision): its name and its state.
        const std::string state = campaignMode_ ? (dirty_ ? "révision en cours" : "révision en ligne")
                                  : retouche_   ? (dirty_ ? "retouche en cours" : retouche_->sent ? "retouche envoyée" : "non modifiée")
                                  : live_       ? "en direct"
                                  : readOnly_   ? "lecture seule"
                                  : dirty_      ? "modifié"
                                                : "enregistré";
        const std::string text = (builtinSource_ && readOnlySource_.empty() ? i18n::tr(level_.name) : level_.name) + "  ·  " + i18n::tr(state);
        i18n::Verbatim words;
        const float room = r.w - ui.s(28);
        ui.label(ui.elide(text, FontFace::Bold, 15, room), {r.x + ui.s(14), r.center().y}, 15, dirty_ ? ui.theme().warm : ui.theme().text, Align::Left,
                 FontFace::Bold, VAlign::Middle);
        return;
    }
    if (docs_.empty()) docs_.resize(1);
    std::vector<shell::DocTab> tabs;
    for (int k = 0; k < static_cast<int>(docs_.size()); ++k) {
        const bool active = k == activeDoc_;
        const Doc& d = docs_[static_cast<size_t>(k)];
        const bool builtin = active ? builtinSource_ : d.builtinSource;
        const std::string& source = active ? readOnlySource_ : d.readOnlySource;
        shell::DocTab t;
        t.title = docLevel(k).name.empty() ? docLevel(k).id : docLevel(k).name;
        t.dirty = docDirty(k);
        t.readOnly = active ? readOnly_ : d.readOnly;
        t.verbatim = !builtin || !source.empty();  // the campaign's names are translated, the players' never
        tabs.push_back(t);
    }
    const shell::DocTabs::Result res = docTabs_.draw(ui, {r.x + ui.s(4), r.y + ui.s(3), r.w - ui.s(8), r.h - ui.s(4)}, tabs, activeDoc_);
    if (res.close >= 0) closeDoc(res.close);
    else if (res.activate >= 0) switchDoc(res.activate);
}

void LevelEditorScene::drawLeftColumn(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    if (r.w <= 0.0f) return;
    const bool ex = multiDoc() && layout_.shown("panel.explorer", true), st = layout_.shown("panel.structure", true);
    art.flat(r, 0.0f, {12, 16, 32, 245});
    art.flat({r.right() - 1, r.y, 1, r.h}, 0.0f, ui.theme().border);
    const Rect inner{r.x + ui.s(10), r.y + ui.s(8), r.w - ui.s(20), r.h - ui.s(10)};
    if (ex && st) {
        // The explorer above, the structure under it, a handle between them (its height kept).
        const float total = r.h / ui.scale(), minEx = 170.0f, minSt = 240.0f;
        const float maxEx = std::max(minEx, total - minSt - 12.0f);
        float h = layout_.size("explorerH", total * 0.46f, minEx, maxEx);
        const Rect exR{inner.x, inner.y, inner.w, ui.s(h) - ui.s(8)};
        drawFileExplorer(exR);
        const Rect band{inner.x, r.y + ui.s(h), inner.w, ui.s(12)};
        if (shell_.splitter(ui, "files", band, false, h, minEx, maxEx)) layout_.setSize("explorerH", h);
        drawLeftPanel({r.x, band.bottom(), r.w, r.bottom() - band.bottom()});
    } else if (ex) {
        drawFileExplorer(inner);
    } else if (st) {
        drawLeftPanel(r);
    }
}

}  // namespace cosmic
