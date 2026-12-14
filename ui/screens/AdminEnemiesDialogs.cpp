// ADMINISTRATION › Ennemis: the windows of the entities made online (docs/ENEMY_FORMAT.md) — « Créer nouveau »,
// « Dupliquer », « Exporter », « Importer… » — and their publication (POST /admin/enemies, enemyRevisions.ts).
// Everything is checked here with the format's rules (EnemyPackage) before it is sent, and again by the server;
// an entity published is installed in this game at once (the others download it at their connection).

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>

#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "packaging/Sha256.h"
#include "ui/screens/AdminEnemies.h"
#include "ui/screens/AdminEnemiesParts.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/FileDialogs.h"

namespace cosmic {

namespace {

const char* kImportIntro =
    "Un paquet .cenemy, ou ses trois fichiers reconnus à leur contenu (quel que soit leur nom : glissés ou choisis un par un, dans "
    "n'importe quel ordre), ou une définition JSON copiée dont l'animation est déjà dans le jeu. Tout est vérifié avant l'aperçu ; rien "
    "n'est publié sans votre accord.";
const char* kDropLine = "Glissez ici un .cenemy, ou enemy.json + animation.json + sprite.png";
const char* kDropSub = "ou le dossier qui les contient ; chaque fichier va dans sa case";

std::string base64(const std::string& bytes) {
    static const char* k = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((bytes.size() + 2) / 3 * 4);
    size_t i = 0;
    for (; i + 2 < bytes.size(); i += 3) {
        const uint32_t n = (static_cast<uint8_t>(bytes[i]) << 16) | (static_cast<uint8_t>(bytes[i + 1]) << 8) | static_cast<uint8_t>(bytes[i + 2]);
        out += k[(n >> 18) & 63];
        out += k[(n >> 12) & 63];
        out += k[(n >> 6) & 63];
        out += k[n & 63];
    }
    if (i < bytes.size()) {
        uint32_t n = static_cast<uint8_t>(bytes[i]) << 16;
        if (i + 1 < bytes.size()) n |= static_cast<uint8_t>(bytes[i + 1]) << 8;
        out += k[(n >> 18) & 63];
        out += k[(n >> 12) & 63];
        out += i + 1 < bytes.size() ? k[(n >> 6) & 63] : '=';
        out += '=';
    }
    return out;
}

/// The frame of `anim` drawn fitted in `box` (its feet at the bottom), the sheet's pixels kept square.
void drawFrame(UIContext& ui, const Animator& anim, const TexturePtr& tex, const Rect& box) {
    if (!tex || !anim.set()) return;
    const Rect src = anim.sourceRect();
    if (src.w <= 0 || src.h <= 0) return;
    const float k = std::max(1.0f, std::floor(std::min(box.w / src.w, box.h / src.h)));
    const float w = src.w * k, h = src.h * k;
    ui.r().drawTexture(*tex, &src, {box.center().x - w * 0.5f, box.bottom() - h - ui.s(6), w, h});
}

/// A message in its row: wrapped when it holds there, else its first part on one line (the whole of a long
/// refusal is also in the status bar).
void drawMessage(UIContext& ui, const std::string& text, const Rect& r, Color c) {
    if (r.h <= 0 || text.empty()) return;
    if (ui.text().measureWrapped(text, FontFace::Body, ui.s(15), r.w).y <= r.h + 0.5f) {
        ui.labelWrapped(text, {r.x, r.y}, r.w, 15, c);
        return;
    }
    const float fs = ui.fitFont(text, FontFace::Body, 15, r.w, 0.8f);
    ui.label(ui.elide(text, FontFace::Body, fs, r.w), {r.x, r.y + std::min(r.h, ui.s(22)) * 0.5f}, fs, c, Align::Left, FontFace::Body, VAlign::Middle);
}

/// « 3,5 » (French numbers: translated when drawn).
std::string num(float v) {
    char b[32];
    if (std::abs(v - std::round(v)) < 0.01f) std::snprintf(b, sizeof b, "%.0f", v);
    else std::snprintf(b, sizeof b, "%.2g", v);
    std::string s = b;
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

}  // namespace

// ------------------------------------------------------------------ publishing

void AdminEnemies::publish(const EnemyFiles& files, bool withAssets, int baseRevision, const std::string& origin,
                           std::function<void(bool, int, const std::string&)> done) {
    Json body = {{"definition", files.enemy}, {"base_revision", baseRevision}, {"origin", origin}, {"game_version", std::string(COSMIC_VERSION_STRING)}};
    if (withAssets) {
        body["animation"] = files.animation;
        body["sprite"] = base64(files.sprite);
    }
    sending_ = true;
    g_.online.send(
        "POST", "/api/v1/admin/enemies", body,
        OnlineService::guard(life_,
                             [this, files, withAssets, done](const ApiResult& r) {
                                 sending_ = false;
                                 if (lostRole_(r)) return;
                                 if (!r.ok) {
                                     std::string why = r.message;
                                     if (r.details.is_array())
                                         for (size_t i = 0; i < r.details.size() && i < 6; ++i) {
                                             const Json& d = r.details[i];
                                             if (d.is_string()) why += " · " + d.get<std::string>();
                                             else if (d.is_object()) why += " · " + jstr(d, "field") + " : " + jstr(d, "message");
                                         }
                                     say_(why, true);  // the whole refusal (a window shows its beginning)
                                     return done(false, 0, why);
                                 }
                                 // The server took it: installed here at once, checked as a download (the others get it
                                 // at their connection).
                                 EnemyRevisionFile f;
                                 Json def = Json::parse(files.enemy, nullptr, false);
                                 f.enemyId = jstr(r.data, "enemy_id");
                                 f.revision = jget<int>(r.data, "revision", 0);
                                 f.sha256 = jstr(r.data, "sha256");
                                 f.size = static_cast<int64_t>(files.enemy.size());
                                 f.minGameVersion = COSMIC_VERSION_STRING;
                                 f.path = jstr(r.data, "path");
                                 f.created = true;
                                 f.name = jstr(def, "name");
                                 f.animation = jstr(r.data, "animation");
                                 std::vector<EnemyAssetFile> assets;
                                 std::map<std::string, EnemyAssetFile> manifest = g_.enemyRevisions.manifestAssets();
                                 std::map<std::string, std::string> downloaded;
                                 for (const Json& a : jfield(r.data, "assets", Json::array()))
                                     if (auto af = EnemyRevisionStore::assetFromJson(a)) {
                                         assets.push_back(*af);
                                         manifest[af->path] = *af;
                                         downloaded[af->path] = af->kind == "sprite" ? files.sprite : files.animation;
                                     }
                                 if (!withAssets) downloaded.clear();
                                 g_.enemyRevisions.noteAssets(assets);
                                 EnemyRefs rf = refs();
                                 rf.enemies.insert(f.enemyId);
                                 CreatedEnemyCheck c = EnemyRevisionStore::checkCreated(rf, f, files.enemy, downloaded, manifest, g_.enemyRevisions.assetsDir());
                                 std::string err = c.error;
                                 if (c.ok && g_.enemyRevisions.keepCreated(g_.content, f, files.enemy, std::move(c.def), &err)) {
                                     g_.enemyRevisions.save();
                                     g_.online.fingerprints().clear();
                                     g_.ratings.contentChanged();
                                 } else {
                                     say_("Publiée en ligne, mais pas installée ici (" + err + ") : elle le sera à la prochaine connexion.", true);
                                 }
                                 load();
                                 done(true, f.revision, {});
                             }),
        120000);
}

bool AdminEnemies::modal() const { return create_ || import_ || export_ || delete_; }

void AdminEnemies::drawModal() {
    if (create_) drawCreate();
    else if (import_) drawImport();
    else if (export_) drawExport();
    else if (delete_) drawDelete();
}

// ------------------------------------------------------------------ « Créer nouveau »

void AdminEnemies::openCreate() {
    create_ = std::make_unique<Created>();
    // The animations of the game an entity may start with: those with idle, hurt and death.
    std::set<std::string> seen;
    for (const EnemyDefinition* d : g_.content.enemies()) {
        if (!(d->builtin || g_.content.isCreatedEnemy(d->id)) || d->isBoss || seen.count(d->animation)) continue;
        auto a = g_.app.resources().json(d->animation);
        if (!a) continue;
        const Json& clips = jfield(*a, "clips", Json::object());
        if (!clips.contains("idle") || !clips.contains("hurt") || !clips.contains("death")) continue;
        seen.insert(d->animation);
        create_->choices.push_back({d->animation, d->name, d});
    }
    std::sort(create_->choices.begin(), create_->choices.end(), [](const auto& a, const auto& b) { return a.animation < b.animation; });
    for (size_t i = 0; i < create_->choices.size(); ++i)
        if (create_->choices[i].animation == "animations/glowmite.json") create_->choice = static_cast<int>(i);
    create_->id = freeIdFor("nouvelle_entite", [this](const std::string& id) { return taken(id); });
    g_.ui.setFocus("enemiesnew/name");
}

void AdminEnemies::sendCreate() {
    Created& c = *create_;
    if (c.choices.empty()) return;
    c.error.clear();
    if (!validEnemyId(c.id)) {
        c.error = "Identifiant : 3 à 40 caractères parmi a-z, 0-9 et _.";
        return;
    }
    if (taken(c.id)) {
        c.error = "Identifiant déjà pris : choisissez-en un autre.";
        return;
    }
    const Created::Choice& ch = c.choices[static_cast<size_t>(c.choice)];
    // A minimal entity on that animation: the size and the way of moving of the entity that plays it.
    EnemyDefinition d;
    d.id = c.id;
    d.name = c.name.empty() ? std::string("Nouvelle entité") : c.name;
    d.animation = ch.animation;
    if (ch.model) {
        d.size = ch.model->size;
        d.scale = ch.model->scale;
        d.flying = ch.model->flying;
        d.family = ch.model->family;
        d.movement = ch.model->movement == MovementType::Fly ? MovementType::Fly : MovementType::Patrol;
    }
    auto a = g_.app.resources().json(ch.animation);
    std::set<std::string> clips;
    if (a)
        if (const Json all = jfield(*a, "clips", Json::object()); all.is_object())
            for (const auto& [k, v] : all.items()) clips.insert(k);
    if (!clips.count("move") && !clips.count("walk") && !clips.count("run")) d.movement = MovementType::Stationary;
    Json j = d.toJson();
    j.erase("attacks");  // none yet: its editor gives it its attacks
    EnemyFiles f;
    f.enemy = j.dump(2) + "\n";
    EnemyCheck check;
    checkEnemyDefinition(refs(), f.enemy, check);
    checkEnemyClips(clips, check);
    if (!check.ok()) {
        c.error = check.summary(2);
        return;
    }
    c.sending = true;
    const std::string id = c.id;
    publish(f, false, 0, "new", [this, id](bool ok, int, const std::string& error) {
        if (!create_) return;
        create_->sending = false;
        if (!ok) {
            create_->error = error;
            return;
        }
        create_.reset();
        select(id);
        say_("Entité « " + id + " » créée en ligne : son éditeur s'ouvre.", false);
        openAfter_ = id;
    });
}

AdminEnemies::CreateLayout AdminEnemies::createLayout(UIContext& ui, const std::string& message) {
    CreateLayout L;
    const float msgW = std::min(ui.screenW() - ui.s(48), ui.s(860)) - ui.s(52);
    const float msgH = message.empty() ? ui.s(22) : std::min(ui.s(66), ui.text().measureWrapped(message, FontFace::Body, ui.s(15), msgW).y);
    const float listH = std::clamp(ui.screenH() - ui.s(470), ui.s(160), ui.s(300));
    L.d = dialog(ui, ui.s(860), "Nouvelle entité", {ui.s(46), ui.s(46), ui.s(24), listH, msgH}, {"Créer et ouvrir l'éditeur", "Annuler"});
    const float labelW = std::max(ui.text().measure("Nom", FontFace::Bold, ui.s(17)).x, ui.text().measure("Identifiant", FontFace::Bold, ui.s(17)).x) + ui.s(16);
    for (int i = 0; i < 2; ++i) {
        const Rect& row = L.d.rows[static_cast<size_t>(i)];
        (i == 0 ? L.nameLabel : L.idLabel) = {row.x, row.y, labelW, row.h};
        (i == 0 ? L.nameField : L.idField) = {row.x + labelW, row.y, row.w - labelW, row.h};
    }
    L.animLabel = L.d.rows[2];
    const Rect& area = L.d.rows[3];
    const float pw = std::min(area.h, area.w * 0.4f);
    L.list = {area.x, area.y, area.w - pw - ui.s(14), area.h};
    L.preview = {area.right() - pw, area.y, pw, area.h};
    L.message = L.d.rows[4];
    return L;
}

void AdminEnemies::drawCreate() {
    UIContext& ui = g_.ui;
    Created& c = *create_;
    ui.r().fillRect({0, 0, ui.screenW(), ui.screenH()}, Color{0, 0, 0, 150});
    const std::string message = !c.error.empty() ? c.error
                                : c.sending      ? std::string("Publication en ligne…")
                                                 : "Elle joue cette animation en attendant qu'un import lui en donne une à elle. Elle est publiée en "
                                                   "ligne : chaque jeu la télécharge à sa connexion.";
    const CreateLayout L = createLayout(ui, message);
    cframe::panel(ui, L.d.panel, true, 14);
    ui.label("Nouvelle entité", {L.d.title.x, L.d.title.center().y}, L.d.titleSize, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
    ui.pushId("enemiesnew");
    ui.label("Nom", {L.nameLabel.x, L.nameLabel.center().y}, 17, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
    ui.label("Identifiant", {L.idLabel.x, L.idLabel.center().y}, 17, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
    const std::string before = c.name;
    ui.textField("name", L.nameField, c.name, "Nom de l'entité", 80);
    // Its id follows its name until it is typed.
    if (c.name != before && !c.idTyped) {
        std::string slug = FileUtil::slugify(c.name);
        std::replace(slug.begin(), slug.end(), '-', '_');
        slug.erase(std::remove_if(slug.begin(), slug.end(), [](char ch) { return !((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_'); }),
                   slug.end());
        c.id = freeIdFor(slug.empty() ? std::string("nouvelle_entite") : slug, [this](const std::string& id) { return taken(id); });
    }
    const std::string idBefore = c.id;
    ui.textField("id", L.idField, c.id, "minuscules, chiffres, _", 40);
    if (c.id != idBefore) c.idTyped = true;
    ui.label("Animation de départ (celles du jeu, avec idle, hurt et death) :", {L.animLabel.x, L.animLabel.center().y},
             ui.fitFont("Animation de départ (celles du jeu, avec idle, hurt et death) :", FontFace::Body, 16, L.animLabel.w, 0.75f), ui.theme().textDim,
             Align::Left, FontFace::Body, VAlign::Middle);
    // The animations, one per row.
    const float rowH = ui.s(44);
    ui.beginScroll("anims", L.list, static_cast<float>(c.choices.size()) * (rowH + ui.s(4)));
    float y = L.list.y - ui.scrollOffset();
    for (size_t i = 0; i < c.choices.size(); ++i) {
        Rect row{L.list.x, y, L.list.w - ui.s(16), rowH};
        y += rowH + ui.s(4);
        const std::string& path = c.choices[i].animation;
        std::string label = path.substr(path.find_last_of('/') + 1);
        if (label.size() > 5) label = label.substr(0, label.size() - 5);
        {
            i18n::Verbatim words;
            if (ui.listItem("anim" + std::to_string(i), row, label + " · " + c.choices[i].by, static_cast<int>(i) == c.choice)) c.choice = static_cast<int>(i);
        }
    }
    ui.endScroll();
    // Its preview: the animation chosen, idle.
    ui.r().fillRoundedRect(L.preview, ui.s(10), Color{10, 14, 30, 240});
    if (!c.choices.empty()) {
        const std::string& path = c.choices[static_cast<size_t>(c.choice)].animation;
        if (c.setFor != path) {
            c.setFor = path;
            c.set = g_.app.resources().animation(path);
            c.anim.setSet(c.set);
            c.anim.play("idle", true);
        }
        c.anim.update(ui.dt());
        if (c.set) drawFrame(ui, c.anim, c.set->texture, L.preview);
    }
    drawMessage(ui, message, L.message, !c.error.empty() ? ui.theme().danger : ui.theme().textDim);
    UIContext::ButtonStyle ok;
    ok.primary = true;
    ok.small = true;
    ok.enabled = !c.sending && !c.choices.empty() && g_.online.usable();
    if (cframe::button(ui, "ok", L.d.buttons[0], "Créer et ouvrir l'éditeur", ok)) sendCreate();
    UIContext::ButtonStyle no;
    no.small = true;
    no.enabled = !c.sending;
    const bool cancel = cframe::button(ui, "cancel", L.d.buttons[1], "Annuler", no) || (!c.sending && ui.backPressed());
    ui.popId();
    if (cancel) create_.reset();
}

// ------------------------------------------------------------------ « Dupliquer »

void AdminEnemies::duplicate() {
    const EnemyDefinition* d = g_.content.enemy(selected_);
    if (!d || sending_) return;
    // A native: its definition online when this game has it.
    if (g_.content.isNativeEnemy(selected_))
        if (const int rev = currentRevision(selected_); rev > 0)
            if (const EnemyDefinition* r = g_.content.enemyRevision(selected_, rev)) d = r;
    std::string err;
    auto files = enemyFilesOf(*d, g_.app.resources(), &err);
    if (!files) return say_("Dupliquer : " + err, true);
    const std::string id = copyIdFor(selected_, [this](const std::string& x) { return taken(x); });
    files->enemy = renamedDefinition(files->enemy, id, d->name + " (copie)");
    // Its own copy of the animation and of the sheet (named after the copy): editing one never touches the other.
    EnemyFiles online = onlineForm(packageForm(*files), id);
    EnemyCheck c;
    const std::string animPath = jstr(Json::parse(online.enemy, nullptr, false), "animation");
    const std::string texPath = jstr(Json::parse(online.animation, nullptr, false), "texture");
    EnemyRefs r = refs();
    checkEnemyDefinition(r, online.enemy, c, animPath);
    checkEnemyAnimation(online.animation, c, texPath);
    checkEnemySprite(online.sprite, c);
    if (!c.ok()) {
        export_ = std::make_unique<Export>();
        export_->error = "« " + d->name + " » ne peut pas être dupliquée : sa copie ne suivrait pas les règles du format.";
        for (const EnemyProblem& p : c.problems) export_->warnings.push_back(p.file + (p.line > 0 ? ", ligne " + std::to_string(p.line) : "") + " : " + p.text);
        return;
    }
    say_("Publication de « " + id + " »…", false);
    publish(online, true, 0, "duplicate", [this, id](bool ok, int, const std::string& error) {
        if (!ok) return say_("Dupliquer : " + error, true);
        select(id);
        say_("Copie « " + id + " » créée en ligne, avec sa propre animation et sa propre planche.", false);
    });
}

// ------------------------------------------------------------------ « Exporter »

void AdminEnemies::exportSelected() {
    const EnemyDefinition* d = g_.content.enemy(selected_);
    if (!d) return;
    if (g_.content.isNativeEnemy(selected_))
        if (const int rev = currentRevision(selected_); rev > 0)
            if (const EnemyDefinition* r = g_.content.enemyRevision(selected_, rev)) d = r;
    export_ = std::make_unique<Export>();
    std::string err;
    auto files = enemyFilesOf(*d, g_.app.resources(), &err);
    if (!files) {
        export_->error = "Export impossible : " + err;
        return;
    }
    const EnemyFiles pkg = packageForm(*files);
    // Where the game writes its exports (the .cplanet packages' folder): the package, and a folder of its three
    // files as the package has them (it imports again as it is), never over an older one.
    const EnemyExport out = exportEnemyFiles(pkg, Paths::exportsDir(), selected_);
    if (out.package.empty()) {
        export_->error = "Export impossible : " + out.error;
        return;
    }
    export_->path = Paths::toUtf8(out.package);
    if (!out.folder.empty()) export_->folder = Paths::toUtf8(out.folder);
    export_->folderError = out.folderError;
    // What its import would refuse (a native boss's sheet may be larger than the format allows).
    const EnemyCheck c = checkEnemyPackage(refs(), pkg);
    for (const EnemyProblem& p : c.problems) export_->warnings.push_back(p.file + (p.line > 0 ? ", ligne " + std::to_string(p.line) : "") + " : " + p.text);
}

AdminEnemies::ExportLayout AdminEnemies::exportLayout(UIContext& ui, const std::string& head, const std::vector<std::string>& paths, size_t warnings,
                                                      bool folder) {
    ExportLayout L;
    const float w = std::min(ui.screenW() - ui.s(48), ui.s(860)) - ui.s(52);
    const float headH = ui.text().measureWrapped(head, FontFace::Body, ui.s(16), w).y;
    const float warnH = warnings == 0 ? 0.0f : ui.s(22) * static_cast<float>(std::min<size_t>(warnings, 6) + 1);
    std::vector<float> rows = {headH};
    for (size_t i = 0; i < paths.size(); ++i) rows.push_back(ui.s(40));
    if (warnH > 0) rows.push_back(warnH);
    std::vector<std::string> buttons;
    if (folder) buttons.push_back("Ouvrir le dossier");
    buttons.push_back("Fermer");
    L.d = dialog(ui, ui.s(860), paths.empty() ? "Refusé" : "Entité exportée", rows, buttons);
    L.head = L.d.rows[0];
    // Each path: its kind (measured), its box, « Copier » (measured) at the right.
    float kindW = 0;
    for (const char* k : {"Paquet", "Dossier"}) kindW = std::max(kindW, ui.text().measure(k, FontFace::Bold, ui.s(L.kindSize)).x);
    kindW += ui.s(12);
    const float copyW = ui.text().measure("Copier", FontFace::Bold, ui.s(L.copySize)).x + ui.s(36);
    for (size_t i = 0; i < paths.size(); ++i) {
        const Rect& row = L.d.rows[1 + i];
        L.pathKind.push_back({row.x, row.y, kindW, row.h});
        L.pathCopy.push_back({row.right() - copyW, row.y, copyW, row.h});
        L.pathBox.push_back({row.x + kindW, row.y, row.w - kindW - copyW - ui.s(10), row.h});
    }
    if (warnH > 0) L.warnings = L.d.rows[1 + paths.size()];
    return L;
}

void AdminEnemies::drawExport() {
    UIContext& ui = g_.ui;
    Export& e = *export_;
    ui.r().fillRect({0, 0, ui.screenW(), ui.screenH()}, Color{0, 0, 0, 150});
    std::vector<std::string> paths;
    if (!e.path.empty()) paths.push_back(e.path);
    if (!e.folder.empty()) paths.push_back(e.folder);
    const std::string head =
        e.path.empty() ? e.error
        : !e.folder.empty()
            ? std::string("Le paquet .cenemy, et un dossier de ses trois fichiers (enemy.json, animation.json, sprite.png) qui s'importe tel quel, "
                          "sont écrits dans le dossier des exports :")
            : "Le paquet .cenemy est écrit dans le dossier des exports, mais pas le dossier de ses trois fichiers (" + e.folderError + ") :";
    const ExportLayout L = exportLayout(ui, head, paths, e.warnings.size(), !e.folder.empty());
    cframe::panel(ui, L.d.panel, true, 14);
    ui.label(e.path.empty() ? "Refusé" : "Entité exportée", {L.d.title.x, L.d.title.center().y}, L.d.titleSize, ui.theme().text, Align::Left,
             FontFace::Bold, VAlign::Middle);
    ui.labelWrapped(head, {L.head.x, L.head.y}, L.head.w, 16, e.path.empty() ? ui.theme().danger : ui.theme().textDim);
    ui.pushId("enemiesexport");
    for (size_t i = 0; i < paths.size(); ++i) {
        const bool isFolder = !e.folder.empty() && paths[i] == e.folder;
        ui.label(isFolder ? "Dossier" : "Paquet", {L.pathKind[i].x, L.pathKind[i].center().y}, L.kindSize, ui.theme().textDim, Align::Left, FontFace::Bold,
                 VAlign::Middle);
        const Rect& box = L.pathBox[i];
        ui.r().fillRoundedRect(box, ui.s(6), Color{10, 14, 30, 240});
        {
            i18n::Verbatim file;  // a path, as it is
            const float fs = ui.fitFont(paths[i], FontFace::Body, 15, box.w - ui.s(20), 0.7f);
            ui.label(ui.elide(paths[i], FontFace::Body, fs, box.w - ui.s(20)), {box.x + ui.s(10), box.center().y}, fs, ui.theme().accent, Align::Left,
                     FontFace::Body, VAlign::Middle);
        }
        UIContext::ButtonStyle st;
        st.small = true;
        st.fontSize = L.copySize;
        if (cframe::button(ui, "copy" + std::to_string(i), L.pathCopy[i], "Copier", st)) {
            SDL_SetClipboardText(paths[i].c_str());
            say_("Chemin copié.", false);
        }
    }
    if (L.warnings.h > 0) {
        const std::string t = e.path.empty() ? std::string("Problèmes :") : std::string("Son import serait refusé :");
        ui.label(t, {L.warnings.x, L.warnings.y + ui.s(11)}, 15, ui.theme().warm, Align::Left, FontFace::Bold, VAlign::Middle);
        for (size_t i = 0; i < e.warnings.size() && i < 6; ++i)
            ui.label(ui.elide(e.warnings[i], FontFace::Body, 14, L.warnings.w), {L.warnings.x, L.warnings.y + ui.s(33) + ui.s(22) * static_cast<float>(i)}, 14,
                     ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
    size_t b = 0;
    if (!e.folder.empty()) {
        UIContext::ButtonStyle st;
        st.small = true;
        st.enabled = !folderOpener_.pending();  // one opening at a time
        if (cframe::button(ui, "open", L.d.buttons[b++], "Ouvrir le dossier", st)) {
            // In the system's file manager, started off the main thread (it may take seconds to answer); draw() says
            // how it went.
            if (folderOpener_.open(UrlOpener::fileUrl(Paths::fromUtf8(e.folder)))) {
                say_("Ouverture du dossier…", false);
            } else {
                folderOpener_.poll();
                say_("Le dossier ne s'ouvre pas sur cet ordinateur.", true);
            }
        }
    }
    UIContext::ButtonStyle st;
    st.small = true;
    st.primary = true;
    if (!ui.hasFocus()) ui.setFocus("enemiesexport/close");
    const bool close = cframe::button(ui, "close", L.d.buttons[b], "Fermer", st) || ui.backPressed();
    ui.popId();
    if (close) {
        if (!e.path.empty()) say_("Exporté : " + (e.folder.empty() ? e.path : e.folder), false);
        export_.reset();
    }
}

// ------------------------------------------------------------------ « Importer… »

void AdminEnemies::openImport() {
    import_ = std::make_unique<Import>();
    g_.ui.setFocus("enemiesimport/src0");
}

int AdminEnemies::importStep() const { return import_ ? import_->step : -1; }

const EnemySlots* AdminEnemies::importSlots() const { return import_ ? &import_->slots : nullptr; }

std::string AdminEnemies::importMessage() const { return import_ ? import_->readError : std::string(); }

void AdminEnemies::backToSources() {
    EnemySlots keep = import_->slots;
    import_ = std::make_unique<Import>();
    import_->slots = std::move(keep);
}

namespace {
/// A .cenemy package: its name, or its content (a ZIP) whatever its name.
bool looksLikePackage(const fs::path& p) {
    if (FileUtil::extensionLower(p) == enemyformat::kExtension) return true;
    std::ifstream in(p, std::ios::binary);
    char head[4] = {};
    return in.read(head, 4) && head[0] == 'P' && head[1] == 'K' && head[2] == 3 && head[3] == 4;
}
}  // namespace

void AdminEnemies::takeFiles(const std::vector<std::string>& paths, int want) {
    if (import_->step != 0) backToSources();  // a new file: the preview gives way, the slots stay
    Import& im = *import_;
    im.readError.clear();
    std::vector<fs::path> loose, packages;
    std::vector<std::string> errors;
    for (const std::string& s : paths) {
        const fs::path p = Paths::fromUtf8(s);
        std::error_code ec;
        if (fs::is_directory(p, ec)) {
            // A folder: its .json and .png (its packages when it has none of those).
            std::vector<fs::path> files, pk;
            std::string err;
            const std::string name = Paths::toUtf8(p.filename());
            if (!listEnemyFolder(p, files, pk, &err)) errors.push_back(name + " : " + err);
            else if (files.empty() && pk.empty()) errors.push_back(name + " : aucun fichier .json, .png ni .cenemy dans ce dossier");
            loose.insert(loose.end(), files.begin(), files.end());
            if (files.empty()) packages.insert(packages.end(), pk.begin(), pk.end());
        } else if (want < 0 && looksLikePackage(p)) {
            packages.push_back(p);
        } else {
            loose.push_back(p);
        }
    }
    if (!packages.empty()) {
        // A package holds the three files: read at once (the first, when several were given).
        std::string err;
        auto files = readEnemyPackage(packages.front(), &err);
        if (files) return readImport(std::move(*files), Paths::toUtf8(packages.front()), false);
        errors.insert(errors.begin(), Paths::toUtf8(packages.front().filename()) + " : paquet refusé : " + err);
    }
    int taken = 0;
    for (const fs::path& p : loose) {
        std::string err;
        if (im.slots.add(p, want, &err) >= 0) ++taken;
        else errors.push_back(err);
    }
    if (!errors.empty()) {
        std::string all;
        for (const std::string& e : errors) all += (all.empty() ? "" : " · ") + e;
        im.readError = all;
    }
    // The three files there (one of them just given): checked and previewed at once.
    if (taken > 0 && im.slots.complete()) readImport(im.slots.files(), im.slots.names(), false);
}

void AdminEnemies::readImport(EnemyFiles files, const std::string& source, bool clipboard) {
    Import& im = *import_;
    im.step = 1;
    im.source = source;
    im.clipboard = clipboard;
    im.files = std::move(files);
    im.check = EnemyCheck{};
    im.readError.clear();
    im.error.clear();
    const EnemyRefs r = refs();
    if (clipboard) {
        // A definition alone: its animation one this game has (the natives', those made online).
        checkEnemyDefinition(r, im.files.enemy, im.check);
        if (auto a = r.animations.find(jstr(im.check.enemy, "animation")); a != r.animations.end()) checkEnemyClips(a->second, im.check);
        if (const std::string anim = jstr(im.check.enemy, "animation"); !anim.empty()) im.set = g_.app.resources().animation(anim);
        if (im.set) im.texture = im.set->texture;
    } else {
        im.check = checkEnemyPackage(r, im.files);
        // Its sheet, read from the PNG (only once the checks found it a PNG of the right size).
        if (im.check.animation.is_object()) {
            im.set = AnimationSet::fromJson(im.check.animation, "import");
            SDL_IOStream* io = SDL_IOFromConstMem(im.files.sprite.data(), im.files.sprite.size());
            if (SDL_Surface* s = io ? IMG_Load_IO(io, true) : nullptr) {
                im.texture = g_.app.renderer().textureFromSurface(s, "import", true);
                SDL_DestroySurface(s);
            }
            if (im.set) im.set->texture = im.texture;
        }
    }
    if (im.set) {
        im.anim.setSet(im.set);
        std::vector<const AnimationClip*> clips;
        for (const auto& [k, c] : im.set->clips) clips.push_back(&c);
        std::sort(clips.begin(), clips.end(), [](const auto* a, const auto* b) { return a->row < b->row; });
        for (const auto* c : clips) im.clips.push_back(c->name);
        if (!im.clips.empty()) im.anim.play(im.clips.front(), true);
    }
    // Its id: free, or taken (renamed; an entity made online may be replaced instead).
    const std::string id = jstr(im.check.enemy, "id");
    im.conflict = validEnemyId(id) && taken(id);
    im.conflictNative = im.conflict && g_.content.isNativeEnemy(id);
    if (im.conflict) im.newId = freeIdFor(id, [this](const std::string& x) { return taken(x); });
    g_.ui.setFocus(im.check.ok() && !im.conflict ? "enemiesimport/ok" : "enemiesimport/back");
}

void AdminEnemies::pollImport() {
    Import& im = *import_;
    if (!im.dialog) return;
    auto res = FileDialogs::result(im.dialog);
    if (!res) return;
    im.dialog = 0;
    const int slot = im.dialogSlot;
    im.dialogSlot = -1;
    if (res->empty()) return;  // cancelled
    if (!im.loose && slot < 0) {
        std::string err;
        auto files = readEnemyPackage(Paths::fromUtf8(*res), &err);
        if (!files) {
            im.readError = "Paquet refusé : " + err;
            return;
        }
        readImport(std::move(*files), *res, false);
        return;
    }
    // Files chosen (several, or the one of a slot): to their slots, like files dropped.
    std::vector<std::string> paths;
    size_t start = 0;
    while (start <= res->size()) {
        size_t nl = res->find('\n', start);
        const std::string one = res->substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        if (!one.empty()) paths.push_back(one);
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
    takeFiles(paths, slot);
}

void AdminEnemies::sendImport() {
    Import& im = *import_;
    if (!im.check.ok() || im.sending) return;
    const std::string id = jstr(im.check.enemy, "id");
    std::string useId = id;
    int base = 0;
    if (im.conflict) {
        if (im.replace) {
            if (im.conflictNative || !g_.content.isCreatedEnemy(id)) {
                im.error = "Une entité native ne se remplace pas : renommez l'import.";
                return;
            }
            base = g_.content.createdRevision(id);
        } else {
            if (!validEnemyId(im.newId)) {
                im.error = "Nouvel identifiant : 3 à 40 caractères parmi a-z, 0-9 et _.";
                return;
            }
            if (taken(im.newId)) {
                im.error = "« " + im.newId + " » est déjà pris : choisissez-en un autre.";
                return;
            }
            useId = im.newId;
        }
    }
    EnemyFiles f = im.files;
    f.enemy = renamedDefinition(f.enemy, useId);
    if (!im.clipboard) f = onlineForm(f, useId);
    // The files as they will be sent: checked again (paths rewritten), never sent when refused.
    EnemyCheck again;
    const EnemyRefs r = refs();
    if (im.clipboard) {
        checkEnemyDefinition(r, f.enemy, again);
    } else {
        checkEnemyDefinition(r, f.enemy, again, jstr(Json::parse(f.enemy, nullptr, false), "animation"));
        checkEnemyAnimation(f.animation, again, jstr(Json::parse(f.animation, nullptr, false), "texture"));
        checkEnemySprite(f.sprite, again);
    }
    if (!again.ok()) {
        im.error = again.summary(2);
        return;
    }
    im.sending = true;
    im.error.clear();
    publish(f, !im.clipboard, base, "import", [this, useId](bool ok, int revision, const std::string& error) {
        if (!import_) return;
        import_->sending = false;
        if (!ok) {
            import_->error = error;
            return;
        }
        import_.reset();
        select(useId);
        say_("« " + useId + " » importée et publiée en ligne (révision " + std::to_string(revision) + ") : chaque jeu la télécharge à sa connexion.", false);
    });
}

AdminEnemies::ImportLayout AdminEnemies::importLayout(UIContext& ui, int step, const std::vector<std::string>& problems, bool conflict, const std::string& message) {
    ImportLayout L;
    const float W = std::min(ui.screenW() - ui.s(48), ui.s(1040));
    const float inner = W - ui.s(52);
    if (step == 0) {
        const float introH = ui.text().measureWrapped(kImportIntro, FontFace::Body, ui.s(16), inner).y;
        const float msgH = message.empty() ? 0.0f : std::min(ui.s(66), ui.text().measureWrapped(message, FontFace::Body, ui.s(15), inner).y);
        // The drop zone (two lines), the three slots (a title, two lines of status, their buttons), the sources.
        const float dropH = ui.s(74);
        const float slotH = ui.s(10) + ui.s(24) + ui.s(4) + ui.s(40) + ui.s(8) + ui.s(38) + ui.s(10);
        std::vector<float> rows = {introH, dropH, slotH, ui.s(52)};
        if (msgH > 0) rows.push_back(msgH);
        L.d = dialog(ui, W, "Importer une entité", rows, {"Annuler"});
        L.intro = L.d.rows[0];
        L.drop = L.d.rows[1];
        const Rect dropIn = L.drop.expanded(-ui.s(14));
        L.dropSize = ui.fitFont(kDropLine, FontFace::Bold, 17, dropIn.w, 0.6f);
        L.dropSubSize = ui.fitFont(kDropSub, FontFace::Body, 14, dropIn.w, 0.7f);
        L.dropLine = {dropIn.x, dropIn.y + ui.s(2), dropIn.w, ui.s(24)};
        L.dropSub = {dropIn.x, L.dropLine.bottom() + ui.s(4), dropIn.w, ui.s(20)};
        const float gap = ui.s(12);
        {
            const Rect& row = L.d.rows[2];
            const float sw = (row.w - 2 * gap) / 3.0f;
            const float pad = ui.s(10);
            // « Choisir… » and « Retirer » side by side in each slot, at one size that fits both.
            const float half = (sw - 2 * pad - ui.s(8)) * 0.5f;
            L.slotButtonSize = std::min(ui.fitFont("Choisir…", FontFace::Bold, 15, half - ui.s(24), 0.6f),
                                        ui.fitFont("Retirer", FontFace::Bold, 15, half - ui.s(24), 0.6f));
            for (int i = 0; i < 3; ++i) {
                const Rect card{row.x + static_cast<float>(i) * (sw + gap), row.y, sw, row.h};
                L.slots.push_back(card);
                float y = card.y + pad;
                L.slotTitle.push_back({card.x + pad, y, card.w - 2 * pad, ui.s(24)});
                y += ui.s(24) + ui.s(4);
                L.slotName.push_back({card.x + pad, y, card.w - 2 * pad, ui.s(20)});
                L.slotState.push_back({card.x + pad, y + ui.s(20), card.w - 2 * pad, ui.s(20)});
                y += ui.s(40) + ui.s(8);
                L.slotChoose.push_back({card.x + pad, y, half, ui.s(38)});
                L.slotClear.push_back({card.right() - pad - half, y, half, ui.s(38)});
            }
        }
        const Rect& row = L.d.rows[3];
        const float bw = (row.w - 2 * gap) / 3.0f;
        L.sourceSize = 16;
        for (const char* l : {"Paquet .cenemy…", "Trois fichiers…", "Depuis le presse-papiers"})
            L.sourceSize = std::min(L.sourceSize, ui.fitFont(l, FontFace::Bold, 16, bw - ui.s(28), 0.65f));
        for (int i = 0; i < 3; ++i) L.sources.push_back({row.x + static_cast<float>(i) * (bw + gap), row.y, bw, row.h});
        if (msgH > 0) L.message = L.d.rows[4];
        return L;
    }
    const size_t shownProblems = std::min<size_t>(problems.size(), 5) + (problems.size() > 5 ? 1 : 0);
    const float probH = problems.empty() ? 0.0f : ui.s(12) + ui.s(20) * static_cast<float>(shownProblems);
    const float msgH = message.empty() ? 0.0f : std::min(ui.s(44), ui.text().measureWrapped(message, FontFace::Body, ui.s(15), inner).y);
    // The preview takes the room the rest leaves (title, rows and their gaps, buttons, margins).
    const float rest = ui.s(52) + ui.s(46) + ui.s(50) + ui.s(22) + probH + (conflict ? ui.s(46) : 0.0f) + msgH +
                       ui.s(12) * static_cast<float>(2 + (probH > 0) + (conflict ? 1 : 0) + (msgH > 0));
    const float previewH = std::clamp(ui.screenH() - ui.s(24) - rest, ui.s(150), ui.s(380));
    std::vector<float> rows = {ui.s(22), previewH};
    if (probH > 0) rows.push_back(probH);
    if (conflict) rows.push_back(ui.s(46));
    if (msgH > 0) rows.push_back(msgH);
    L.d = dialog(ui, W, "Importer une entité", rows, {"Importer", "Retour", "Annuler"});
    size_t i = 0;
    L.source = L.d.rows[i++];
    const Rect area = L.d.rows[i++];
    const float pw = std::min(area.h, area.w * 0.42f);
    L.preview = {area.x, area.y, pw, area.h - ui.s(52)};
    const float cb = ui.s(44), cy = L.preview.bottom() + ui.s(8);
    L.clipPrev = {area.x, cy, cb, cb};
    L.clipNext = {area.x + pw - cb, cy, cb, cb};
    L.clipName = {L.clipPrev.right() + ui.s(8), cy, pw - 2 * cb - ui.s(16), cb};
    L.stats = {area.x + pw + ui.s(18), area.y, area.w - pw - ui.s(18), area.h};
    if (probH > 0) {
        L.problems = L.d.rows[i++];
        for (size_t k = 0; k < std::min<size_t>(problems.size(), 5); ++k) L.problemLines.push_back(ui.elide(problems[k], FontFace::Body, L.problemSize, inner - ui.s(16)));
        if (problems.size() > 5)
            L.problemLines.push_back(ui.elide("… et " + std::to_string(problems.size() - 5) + " autres problèmes", FontFace::Body, L.problemSize, inner - ui.s(16)));
    }
    if (conflict) {
        const Rect row = L.d.rows[i++];
        const float lw = std::min(row.w * 0.42f, ui.text().measure("Identifiant déjà pris : renommer en", FontFace::Body, ui.s(15)).x + ui.s(12));
        L.conflictText = {row.x, row.y, lw, row.h};
        const float rw = std::min(row.w * 0.24f, ui.text().measure("Remplacer", FontFace::Bold, ui.s(16)).x + ui.s(44));
        L.replace = {row.right() - rw, row.y, rw, row.h};
        L.renameField = {L.conflictText.right(), row.y, L.replace.x - ui.s(12) - L.conflictText.right(), row.h};
    }
    if (msgH > 0) L.message = L.d.rows[i++];
    return L;
}

void AdminEnemies::drawImport() {
    UIContext& ui = g_.ui;
    pollImport();  // a file window answered (it may replace the window's state: read after)
    Import& im = *import_;
    ui.r().fillRect({0, 0, ui.screenW(), ui.screenH()}, Color{0, 0, 0, 150});
    ui.pushId("enemiesimport");
    if (im.step == 0) {
        const std::string message = im.readError;
        const ImportLayout L = importLayout(ui, 0, {}, false, message);
        cframe::panel(ui, L.d.panel, true, 14);
        ui.label("Importer une entité", {L.d.title.x, L.d.title.center().y}, L.d.titleSize, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        ui.labelWrapped(kImportIntro, {L.intro.x, L.intro.y}, L.intro.w, 16, ui.theme().textDim);
        // The drop zone: lit while files are dragged over the window.
        {
            const Color edge = dragging_ ? ui.theme().accent : ui.theme().textDim.withAlpha(140);
            ui.r().fillRoundedRect(L.drop, ui.s(10), dragging_ ? ui.theme().accentSoft : Color{10, 14, 30, 200});
            ui.r().drawRoundedRect(L.drop, ui.s(10), edge, ui.s(dragging_ ? 3.0f : 1.5f));
            ui.label(kDropLine, {L.dropLine.center().x, L.dropLine.center().y}, L.dropSize, dragging_ ? ui.theme().accent : ui.theme().text, Align::Center,
                     FontFace::Bold, VAlign::Middle);
            ui.label(kDropSub, {L.dropSub.center().x, L.dropSub.center().y}, L.dropSubSize, ui.theme().textDim, Align::Center, FontFace::Body, VAlign::Middle);
        }
        // The three slots: each its file (✓, or why it was refused), « Choisir… » (that one file), « Retirer ».
        for (int i = 0; i < 3; ++i) {
            const EnemySlots::Slot& sl = im.slots.slot[i];
            const Rect& card = L.slots[static_cast<size_t>(i)];
            const Color edge = sl.filled() ? ui.theme().success : !sl.error.empty() ? ui.theme().danger : ui.theme().border;
            ui.r().fillRoundedRect(card, ui.s(8), Color{12, 18, 36, 235});
            ui.r().drawRoundedRect(card, ui.s(8), edge, ui.s(1.5f));
            const Rect& t = L.slotTitle[static_cast<size_t>(i)];
            const std::string file = enemySlotFile(i);
            float roleX = t.x;
            {
                i18n::Verbatim name;  // a file's name
                ui.label(file, {t.x, t.center().y}, 16, ui.theme().accent, Align::Left, FontFace::Bold, VAlign::Middle);
                roleX += ui.text().measure(file, FontFace::Bold, ui.s(16)).x + ui.s(10);
            }
            const char* roles[] = {"la définition", "l'animation", "la planche"};
            if (t.right() - roleX >= ui.text().measure(roles[i], FontFace::Body, ui.s(14)).x)
                ui.label(roles[i], {roleX, t.center().y}, 14, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
            const Rect& n = L.slotName[static_cast<size_t>(i)];
            const Rect& st = L.slotState[static_cast<size_t>(i)];
            if (sl.empty()) {
                const std::string e = "vide : glissez-le ici ou « Choisir… »";
                const float fs = ui.fitFont(e, FontFace::Body, 14, n.w, 0.7f);
                ui.label(ui.elide(e, FontFace::Body, fs, n.w), {n.x, n.center().y}, fs, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
            } else {
                // Its name, with a tick (drawn: the font has none) when it is taken.
                float x = n.x;
                if (sl.filled()) {
                    const float u = ui.s(14) / 24.0f;
                    const Vec2 o{n.x + ui.s(7), n.center().y};
                    ui.r().drawLine({o.x - 6.0f * u, o.y}, {o.x - 2.0f * u, o.y + 5.0f * u}, ui.theme().success, std::max(1.5f, 2.6f * u));
                    ui.r().drawLine({o.x - 2.0f * u, o.y + 5.0f * u}, {o.x + 6.5f * u, o.y - 5.0f * u}, ui.theme().success, std::max(1.5f, 2.6f * u));
                    x += ui.s(20);
                }
                {
                    i18n::Verbatim name;  // a file's name, as it is
                    const float fs = ui.fitFont(sl.name, FontFace::Bold, 14, n.right() - x, 0.75f);
                    ui.label(ui.elide(sl.name, FontFace::Bold, fs, n.right() - x), {x, n.center().y}, fs, ui.theme().text, Align::Left, FontFace::Bold,
                             VAlign::Middle);
                }
                const std::string state = sl.filled() ? std::string("prêt") : sl.error;
                const float fs = ui.fitFont(state, FontFace::Body, 13, st.w, 0.8f);
                ui.label(ui.elide(state, FontFace::Body, fs, st.w), {st.x, st.center().y}, fs, sl.filled() ? ui.theme().success : ui.theme().danger,
                         Align::Left, FontFace::Body, VAlign::Middle);
            }
            UIContext::ButtonStyle cs;
            cs.small = true;
            cs.fontSize = L.slotButtonSize;
            cs.enabled = im.dialog == 0;
            if (cframe::button(ui, "slot" + std::to_string(i) + "choose", L.slotChoose[static_cast<size_t>(i)], "Choisir…", cs)) {
                im.readError.clear();
                im.loose = false;
                im.dialogSlot = i;
                const char* filters[] = {"Définition (enemy.json)", "Animation (animation.json)", "Planche (sprite.png)"};
                im.dialog = FileDialogs::openFile(g_.app.window(), filters[i], i == 2 ? "png" : "json", Paths::toUtf8(Paths::exportsDir()));
            }
            cs.enabled = !sl.empty();
            if (cframe::button(ui, "slot" + std::to_string(i) + "clear", L.slotClear[static_cast<size_t>(i)], "Retirer", cs)) {
                im.slots.clear(i);
                im.readError.clear();
            }
        }
        const char* labels[] = {"Paquet .cenemy…", "Trois fichiers…", "Depuis le presse-papiers"};
        for (int i = 0; i < 3; ++i) {
            UIContext::ButtonStyle st;
            st.small = true;
            st.primary = i == 0;
            st.fontSize = L.sourceSize;
            st.enabled = im.dialog == 0;
            if (!cframe::button(ui, "src" + std::to_string(i), L.sources[static_cast<size_t>(i)], labels[i], st)) continue;
            im.readError.clear();
            im.dialogSlot = -1;
            if (i == 0) {
                im.loose = false;
                im.dialog = FileDialogs::openFile(g_.app.window(), "Entité Cosmic Platformer", "cenemy", Paths::toUtf8(Paths::exportsDir()));
            } else if (i == 1) {
                im.loose = true;
                im.dialog = FileDialogs::openFiles(g_.app.window(), "Définition, animation et planche", "json;png", Paths::toUtf8(Paths::exportsDir()));
            } else {
                char* clip = SDL_GetClipboardText();
                std::string text = clip ? clip : "";
                if (clip) SDL_free(clip);
                if (text.empty()) im.readError = "Le presse-papiers est vide : copiez d'abord une définition JSON (format cosmic.enemy).";
                else {
                    EnemyFiles f;
                    f.enemy = text;
                    readImport(std::move(f), "presse-papiers", true);
                }
            }
        }
        if (L.message.h > 0 && im.step == 0) drawMessage(ui, message, L.message, ui.theme().danger);
        UIContext::ButtonStyle no;
        no.small = true;
        const bool cancel = cframe::button(ui, "cancel", L.d.buttons[0], "Annuler", no) || ui.backPressed();
        ui.popId();
        if (cancel) import_.reset();
        return;
    }
    // The preview: what was read, checked; its animations playing, its numbers, its attacks.
    std::vector<std::string> problems;
    for (const EnemyProblem& p : im.check.problems) problems.push_back(p.file + (p.line > 0 ? ", ligne " + std::to_string(p.line) : "") + " : " + p.text);
    const std::string message = !im.error.empty() ? im.error
                                : im.sending      ? std::string("Publication en ligne…")
                                : !im.check.ok()  ? std::string("Refusée : corrigez le fichier, puis importez-le de nouveau.")
                                                  : std::string();
    const ImportLayout L = importLayout(ui, 1, problems, im.conflict, message);
    cframe::panel(ui, L.d.panel, true, 14);
    ui.label("Importer une entité", {L.d.title.x, L.d.title.center().y}, L.d.titleSize, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
    {
        const std::string src = "Source : " + im.source;
        const float fs = ui.fitFont(src, FontFace::Body, 15, L.source.w, 0.75f);
        ui.label(ui.elide(src, FontFace::Body, fs, L.source.w), {L.source.x, L.source.center().y}, fs, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
    ui.r().fillRoundedRect(L.preview, ui.s(10), Color{10, 14, 30, 240});
    if (im.set && !im.clips.empty()) {
        // Each clip in turn (twice its length, at least a second), or the one chosen.
        im.anim.update(ui.dt());
        im.clipTime += ui.dt();
        const AnimationClip* c = im.set->clip(im.clips[static_cast<size_t>(im.clip)]);
        const float len = c ? std::max(1.0f, c->totalDuration() * 2.0f) : 1.0f;
        if (im.clipTime > len) {
            im.clipTime = 0;
            im.clip = (im.clip + 1) % static_cast<int>(im.clips.size());
            im.anim.play(im.clips[static_cast<size_t>(im.clip)], true);
        }
        drawFrame(ui, im.anim, im.texture, L.preview.expanded(-ui.s(10)));
    } else {
        ui.labelWrapped("Pas d'aperçu : l'animation ou la planche ne se lit pas.", {L.preview.x + ui.s(12), L.preview.y + ui.s(12)}, L.preview.w - ui.s(24), 15,
                        ui.theme().textDim);
    }
    UIContext::ButtonStyle cs;
    cs.small = true;
    cs.enabled = im.clips.size() > 1;
    if (cframe::button(ui, "clipprev", L.clipPrev, "<", cs)) {
        im.clip = (im.clip + static_cast<int>(im.clips.size()) - 1) % std::max(1, static_cast<int>(im.clips.size()));
        im.clipTime = 0;
        im.anim.play(im.clips[static_cast<size_t>(im.clip)], true);
    }
    if (cframe::button(ui, "clipnext", L.clipNext, ">", cs)) {
        im.clip = (im.clip + 1) % std::max(1, static_cast<int>(im.clips.size()));
        im.clipTime = 0;
        im.anim.play(im.clips[static_cast<size_t>(im.clip)], true);
    }
    if (!im.clips.empty()) {
        i18n::Verbatim name;  // a clip's name, as in the file
        const std::string cn = im.clips[static_cast<size_t>(im.clip)];
        ui.label(ui.elide(cn, FontFace::Bold, 16, L.clipName.w), L.clipName.center(), 16, ui.theme().accent, Align::Center, FontFace::Bold, VAlign::Middle);
    }
    // Its numbers and its attacks.
    {
        const EnemyDefinition& d = im.check.def;
        std::vector<std::pair<std::string, std::string>> facts = {
            {"Nom", d.name},
            {"Identifiant", jstr(im.check.enemy, "id")},
            {"Famille", familyLabel(d.family)},
            {"Points de vie", num(d.hp)},
            {"Dégâts au contact", num(d.contactDamage)},
            {"Vitesse", num(d.speed)},
            {"Déplacement", movementLabel(d.movement)},
            {"Réaction", reactionLabel(d.reaction)},
            {"Taille", num(d.size.x) + " × " + num(d.size.y) + (d.flying ? " · volante" : "")},
        };
        if (d.isBoss) facts.push_back({"Boss", std::to_string(d.phases.size()) + (d.phases.size() > 1 ? " phases" : " phase")});
        {
            // 2.109: its opt-in mechanics (docs/ENEMY_FORMAT.md § 2.3), named as the editor names them
            std::vector<const char*> m;
            if (d.egg) m.push_back("Œuf");
            if (d.enrage) m.push_back("Rage au seuil");
            if (d.fuse) m.push_back("Compte à rebours");
            if (d.movement == MovementType::Bounce) m.push_back("Rebond");
            if (d.link) m.push_back("Jumeaux liés");
            if (d.frontShield) m.push_back("Garde de face");
            if (d.disguise) m.push_back("Mimique");
            if (d.totem) m.push_back("Totem");
            if (d.shadow) m.push_back("Écho de Nova");
            if (d.packLeader) m.push_back("Chef de meute");
            if (!d.packId.empty()) m.push_back("Meute");
            if (d.stealPower) m.push_back("Voleur de pouvoir");
            if (std::any_of(d.damageMultipliers.begin(), d.damageMultipliers.end(), [](float x) { return x < 0.0f; })) m.push_back("Absorbeur");
            if (d.armorPlates) m.push_back("Armure cassable");
            if (d.phase) m.push_back("Phase");
            if (d.pullAura) m.push_back("Aura d'aimant");
            if (d.mount) m.push_back("Domptable");  // 2.155
            std::string joined;
            for (const char* s : m) joined += (joined.empty() ? "" : " · ") + std::string(s);
            if (!joined.empty()) facts.push_back({"Mécaniques", joined});
        }
        const float lh = ui.s(24);
        const float total = lh * static_cast<float>(facts.size() + 1 + std::max<size_t>(1, d.attacks.size()));
        ui.beginScroll("stats", L.stats, total);
        float y = L.stats.y - ui.scrollOffset();
        const float keyW = L.stats.w * 0.42f;
        for (const auto& [k, v] : facts) {
            if (y + lh >= L.stats.y && y <= L.stats.bottom()) {
                ui.label(ui.elide(k, FontFace::Body, 15, keyW - ui.s(8)), {L.stats.x, y + lh * 0.5f}, 15, ui.theme().textDim, Align::Left, FontFace::Body,
                         VAlign::Middle);
                i18n::Verbatim words(k == "Nom" || k == "Identifiant");
                ui.label(ui.elide(v, FontFace::Bold, 15, L.stats.w - keyW - ui.s(16)), {L.stats.x + keyW, y + lh * 0.5f}, 15, ui.theme().text, Align::Left,
                         FontFace::Bold, VAlign::Middle);
            }
            y += lh;
        }
        const std::string head = d.attacks.empty() ? std::string("Aucune attaque") : "Attaques (" + std::to_string(d.attacks.size()) + ")";
        ui.label(head, {L.stats.x, y + lh * 0.5f}, 16, ui.theme().warm, Align::Left, FontFace::Bold, VAlign::Middle);
        y += lh;
        for (const AttackDef& a : d.attacks) {
            if (y + lh >= L.stats.y && y <= L.stats.bottom()) {
                const std::string line = a.name + " · " + attackTypeLabel(a.type) + " · dégâts " + num(a.damage) + " · portée " + num(a.range);
                const float fs = ui.fitFont(line, FontFace::Body, 14, L.stats.w - ui.s(24), 0.8f);
                ui.label(ui.elide(line, FontFace::Body, fs, L.stats.w - ui.s(24)), {L.stats.x + ui.s(8), y + lh * 0.5f}, fs, ui.theme().text, Align::Left,
                         FontFace::Body, VAlign::Middle);
            }
            y += lh;
        }
        ui.endScroll();
    }
    if (L.problems.h > 0) {
        ui.r().fillRoundedRect(L.problems, ui.s(6), ui.theme().danger.withAlpha(30));
        for (size_t i = 0; i < L.problemLines.size(); ++i)
            ui.label(L.problemLines[i], {L.problems.x + ui.s(8), L.problems.y + ui.s(16) + ui.s(20) * static_cast<float>(i)}, L.problemSize, ui.theme().danger,
                     Align::Left, FontFace::Body, VAlign::Middle);
    }
    if (im.conflict) {
        const std::string t = "Identifiant déjà pris : renommer en";
        ui.label(t, {L.conflictText.x, L.conflictText.center().y}, ui.fitFont(t, FontFace::Body, 15, L.conflictText.w - ui.s(8), 0.7f), ui.theme().warm,
                 Align::Left, FontFace::Body, VAlign::Middle);
        std::string before = im.newId;
        ui.readOnly = im.replace;
        ui.textField("rename", L.renameField, im.newId, "nouvel identifiant", 40);
        ui.readOnly = false;
        UIContext::ButtonStyle rs;
        rs.small = true;
        rs.selected = im.replace;
        rs.enabled = !im.conflictNative && g_.content.isCreatedEnemy(jstr(im.check.enemy, "id"));
        if (cframe::button(ui, "replace", L.replace, "Remplacer", rs)) im.replace = !im.replace;
        if (im.newId != before) im.replace = false;
    }
    if (L.message.h > 0) drawMessage(ui, message, L.message, !im.error.empty() || !im.check.ok() ? ui.theme().danger : ui.theme().textDim);
    UIContext::ButtonStyle ok;
    ok.small = true;
    ok.primary = true;
    ok.enabled = im.check.ok() && !im.sending && g_.online.usable();
    const std::string okLabel = im.conflict && im.replace ? std::string("Remplacer") : std::string("Importer");
    if (cframe::button(ui, "ok", L.d.buttons[0], okLabel, ok)) sendImport();
    UIContext::ButtonStyle no;
    no.small = true;
    no.enabled = !im.sending;
    if (cframe::button(ui, "back", L.d.buttons[1], "Retour", no)) {
        backToSources();  // the slots kept: one file replaced, and the check runs again
        ui.setFocus("enemiesimport/src0");
        ui.popId();
        return;
    }
    const bool cancel = cframe::button(ui, "cancel", L.d.buttons[2], "Annuler", no) || (!im.sending && ui.backPressed());
    ui.popId();
    if (cancel) import_.reset();
}

}  // namespace cosmic
