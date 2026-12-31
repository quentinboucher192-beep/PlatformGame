#include "ui/widgets/CosmicFrame.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "ui/screens/AdminEnemies.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <set>
#include <vector>

#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/gameplay/BossBadge.h"
#include "game/online/OnlineSession.h"
#include "ui/screens/AdminEnemiesParts.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/FolderList.h"

namespace cosmic {

namespace {

/// "16/11/2026 · 02:14" (local time of this computer).
std::string stamp(const std::string& iso) {
    auto t = parseIsoUtc(iso);
    if (!t) return "—";
    std::time_t tt = std::chrono::system_clock::to_time_t(*t);
    std::tm m{};
#ifdef _WIN32
    localtime_s(&m, &tt);
#else
    localtime_r(&tt, &m);
#endif
    char b[40];
    std::snprintf(b, sizeof b, "%02d/%02d/%04d · %02d:%02d", m.tm_mday, m.tm_mon + 1, m.tm_year + 1900, m.tm_hour, m.tm_min);
    return b;
}

/// The list's folders (ui/widgets/FolderList.h): its id in the folders' file, and the folder of an entity this game
/// does not have yet (made online, still downloading), after the others.
const char* const kFolderList = "admin.enemies";
const char* const kNotDownloaded = "Pas encore téléchargées";

std::string who(const Json& by) { return by.is_object() ? jstr(by, "username", "un compte supprimé") : std::string("un admin"); }

/// A pill (its text measured) at `x`, centred on `cy`; returns its rect.
Rect pill(UIContext& ui, float x, float cy, const std::string& text, Color c, float size = 13) {
    HudArt art(ui.r(), ui.app().resources());
    const float pw = ui.text().measure(text, FontFace::Bold, ui.s(size)).x + ui.s(18);
    Rect pr{x, cy - ui.s(11), pw, ui.s(22)};
    art.panel(pr, ui.s(11), c.withAlphaF(0.15f));
    art.rim(pr, ui.s(11), c, ui.s(1));
    ui.label(text, pr.center(), size, c, Align::Center, FontFace::Bold, VAlign::Middle);
    return pr;
}

}  // namespace

AdminEnemies::AdminEnemies(GameServices& g, std::function<void(const std::string&, bool)> say, std::function<bool(const ApiResult&)> lostRole)
    : g_(g), say_(std::move(say)), lostRole_(std::move(lostRole)) {}

AdminEnemies::~AdminEnemies() = default;

void AdminEnemies::enter(bool force) {
    if (!loaded_ || force) load();
    if (!selected_.empty() && (force || !history_.is_object() || jstr(history_, "enemy_id") != selected_)) loadHistory(selected_);
}

void AdminEnemies::show(const std::string& id) {
    select(id);
    sideTab_ = 2;
}

void AdminEnemies::select(const std::string& id) {
    if (editingCode_) return;  // the code being edited stays (Appliquer, Annuler)
    if (selected_ != id) {
        selected_ = id;
        codeFor_.clear();
        codeProblems_.clear();
    }
    loadHistory(id);
}

void AdminEnemies::load() {
    busy_ = true;
    g_.online.get("/api/v1/admin/enemies", OnlineService::guard(life_, [this](const ApiResult& r) {
                      busy_ = false;
                      if (lostRole_(r)) return;
                      if (!r.ok) return say_(r.message, true);
                      enemies_ = jfield(r.data, "enemies", Json::array());
                      loaded_ = true;
                  }),
                  false);
}

void AdminEnemies::loadHistory(const std::string& id) {
    if (id.empty()) return;
    int gen = ++historyGen_;
    historyBusy_ = true;
    g_.online.get("/api/v1/admin/enemies/" + id + "/revisions", OnlineService::guard(life_, [this, gen](const ApiResult& r) {
                      if (gen != historyGen_) return;
                      historyBusy_ = false;
                      if (lostRole_(r)) return;
                      if (!r.ok) return;  // an entity the server does not know yet: no history
                      history_ = r.data;
                  }),
                  false);
}

const Json* AdminEnemies::serverRow(const std::string& id) const {
    if (!enemies_.is_array()) return nullptr;
    for (const Json& e : enemies_)
        if (jstr(e, "enemy_id") == id) return &e;
    return nullptr;
}

int AdminEnemies::currentRevision(const std::string& id) const {
    if (const Json* row = serverRow(id)) return jget<int>(jfield(*row, "current", Json()), "revision", 0);
    return g_.content.createdRevision(id);
}

std::vector<std::string> AdminEnemies::listed() const {
    std::vector<std::string> out;
    for (const EnemyDefinition* d : g_.content.enemies())
        if (d->builtin && !d->tutorial && d->raid.empty()) out.push_back(d->id);  // 2.64: the tutorial's creatures stay as they are; 2.68: a raid's too
    // The entities made online: those of this game, and those the server lists (still downloading).
    std::set<std::string> made;
    for (const std::string& id : g_.content.createdEnemies())
        if (!g_.content.isDeletedEnemy(id)) made.insert(id);  // deleted: no longer listed (its old levels keep it)
    if (enemies_.is_array())
        for (const Json& e : enemies_)
            if (jfield(e, "created", Json()).is_object()) made.insert(jstr(e, "enemy_id"));
    for (const std::string& id : made) out.push_back(id);
    return out;
}

std::string AdminEnemies::folderOf(const std::string& id) const {
    const EnemyDefinition* d = g_.content.enemy(id);
    return d ? folders::enemyFolder(*d) : std::string(kNotDownloaded);
}

bool AdminEnemies::taken(const std::string& id) const {
    if (g_.content.enemy(id) || g_.content.isCreatedEnemy(id)) return true;
    return serverRow(id) != nullptr;
}

EnemyRefs AdminEnemies::refs() const {
    EnemyRefs r = EnemyRefs::ofGame(g_.content, &g_.app.resources());
    if (enemies_.is_array())
        for (const Json& e : enemies_) r.enemies.insert(jstr(e, "enemy_id"));
    return r;
}

void AdminEnemies::edit(const std::string& id) {
    if (!loaded_) return say_("La liste du serveur n'est pas encore lue : actualisez.", true);
    const int cur = currentRevision(id);
    const bool created = g_.content.isCreatedEnemy(id) || (serverRow(id) && jfield(*serverRow(id), "created", Json()).is_object());
    if (created && !g_.content.isCreatedEnemy(id)) return say_("Cette entité n'est pas encore téléchargée : patientez, ou actualisez.", true);
    // The editor starts from the definition online: the game's own, or the revision downloaded.
    if (cur == 0 || g_.content.enemyRevision(id, cur)) return g_.app.pushScene(makeEnemyEditorAdmin(g_, id, cur));
    opening_ = true;
    say_("Téléchargement de la définition en ligne…", false);
    std::weak_ptr<int> life = life_;
    g_.refreshCampaignRevisions([this, life, id, cur](const std::string& err) {
        if (!life.lock()) return;
        opening_ = false;
        if (g_.content.enemyRevision(id, cur)) return g_.app.pushScene(makeEnemyEditorAdmin(g_, id, cur));
        say_(err.empty() ? std::string("La révision en ligne de cette entité ne se lit pas avec cette version du jeu : mettez le jeu à jour.") : err, true);
    });
}

bool AdminEnemies::capturesBack() const { return editingCode_ || modal(); }

void AdminEnemies::dropFile(const std::string& path) { drops_.push_back(path); }

// ------------------------------------------------------------------ layouts

AdminEnemies::TopBar AdminEnemies::topBar(UIContext& ui, const Rect& in) {
    TopBar t;
    t.labels = {"Créer nouveau", "Dupliquer", "Importer…", "Exporter", "Supprimer…", "Actualiser"};
    const float gap = ui.s(10), bh = ui.s(46);
    auto widths = [&](float fs) {
        std::vector<float> w;
        for (const std::string& l : t.labels) w.push_back(ui.text().measure(l, FontFace::Bold, ui.s(fs)).x + ui.s(40));
        return w;
    };
    t.fontSize = 16;
    std::vector<float> w = widths(t.fontSize);
    auto total = [&] {
        float s = gap * static_cast<float>(w.size());
        for (float x : w) s += x;
        return s;
    };
    while (total() > in.w && t.fontSize > 11) w = widths(t.fontSize -= 0.5f);
    float x = in.x;
    for (size_t i = 0; i + 1 < w.size(); ++i) {
        t.buttons.push_back({x, in.y, w[i], bh});
        x += w[i] + gap;
    }
    t.buttons.push_back({in.right() - w.back(), in.y, w.back(), bh});  // « Actualiser » at the right
    return t;
}

AdminEnemies::CodePanel AdminEnemies::codePanel(UIContext& ui, const Rect& r, const std::string& title, const std::string& pillText,
                                                const std::vector<std::string>& labels, const std::string& note, const std::vector<std::string>& problems) {
    CodePanel P;
    float y = r.y;
    const float pw = ui.text().measure(pillText, FontFace::Bold, ui.s(P.pillSize)).x + ui.s(18);
    const float titleRoom = std::max(ui.s(40), r.w - pw - ui.s(12));
    P.titleSize = ui.fitFont(title, FontFace::Bold, 21, titleRoom, 0.7f);
    {
        i18n::Verbatim name;  // an entity's name
        P.titleShown = ui.elide(title, FontFace::Bold, P.titleSize, titleRoom);
        const float tw = std::min(titleRoom, ui.text().measure(P.titleShown, FontFace::Bold, ui.s(P.titleSize)).x);
        P.title = {r.x, y, tw, ui.s(30)};
        P.pill = {r.x + tw + ui.s(12), y + ui.s(4), pw, ui.s(22)};
    }
    y += ui.s(38);
    P.tabs = {r.x, y, r.w, ui.s(40)};
    y += ui.s(48);
    // The buttons of the row, one after the other (smaller letters when they would not fit).
    const float gap = ui.s(10);
    P.buttonSize = 15;
    auto rowWidth = [&](float fs) {
        float w = 0;
        for (const std::string& l : labels) w += ui.text().measure(l, FontFace::Bold, ui.s(fs)).x + ui.s(36) + gap;
        return w - gap;
    };
    while (!labels.empty() && rowWidth(P.buttonSize) > r.w && P.buttonSize > 11) P.buttonSize -= 0.5f;
    float x = r.x;
    for (const std::string& l : labels) {
        const float w = std::min(r.w, ui.text().measure(l, FontFace::Bold, ui.s(P.buttonSize)).x + ui.s(36));
        P.buttons.push_back({x, y, w, ui.s(42)});
        x += w + gap;
    }
    P.actions = {r.x, y, r.w, ui.s(42)};
    y += ui.s(50);
    P.noteSize = ui.fitFont(note, FontFace::Body, 14, r.w, 0.8f);
    P.noteShown = ui.elide(note, FontFace::Body, P.noteSize, r.w);
    P.note = {r.x, y, r.w, ui.s(22)};
    y += ui.s(28);
    if (!problems.empty()) {
        // As many lines as leave the code its room (at least one, then « … et N autres »).
        size_t shownN = std::min<size_t>(problems.size(), 4);
        auto height = [&](size_t n) { return ui.s(10) + ui.s(20) * static_cast<float>(n + (problems.size() > n ? 1 : 0)) + ui.s(8); };
        while (shownN > 1 && r.bottom() - (y + height(shownN)) < ui.s(150)) --shownN;
        for (size_t i = 0; i < shownN; ++i) P.problemLines.push_back(ui.elide(problems[i], FontFace::Body, P.problemSize, r.w - ui.s(16)));
        if (problems.size() > shownN) P.problemLines.push_back(ui.elide("… et " + std::to_string(problems.size() - shownN) + " autres problèmes", FontFace::Body,
                                                                         P.problemSize, r.w - ui.s(16)));
        const float h = ui.s(10) + ui.s(20) * static_cast<float>(P.problemLines.size());
        P.problems = {r.x, y, r.w, h};
        y += h + ui.s(8);
    }
    P.code = {r.x, y, r.w, std::max(ui.s(60), r.bottom() - y)};
    return P;
}

AdminEnemies::Dialog AdminEnemies::dialog(UIContext& ui, float w, const std::string& title, const std::vector<float>& rowHeights,
                                          const std::vector<std::string>& buttons) {
    Dialog D;
    const float W = std::min(w, ui.screenW() - ui.s(48));
    const float pad = ui.s(26), inner = W - 2 * pad, gap = ui.s(12);
    D.titleSize = ui.fitFont(title, FontFace::Bold, 24, inner, 0.7f);
    float h = pad + ui.s(36) + ui.s(10);
    for (float rh : rowHeights) h += rh + gap;
    const float bh = buttons.empty() ? 0.0f : ui.s(50);
    h += bh + pad;
    h = std::min(h, ui.screenH() - ui.s(24));
    D.panel = {(ui.screenW() - W) * 0.5f, (ui.screenH() - h) * 0.5f, W, h};
    float y = D.panel.y + pad;
    D.title = {D.panel.x + pad, y, inner, ui.s(36)};
    y += ui.s(46);
    for (float rh : rowHeights) {
        D.rows.push_back({D.panel.x + pad, y, inner, rh});
        y += rh + gap;
    }
    // The buttons at the bottom, right-aligned, measured (equal letters, smaller when they would not fit).
    float fs = 18;
    auto width = [&](const std::string& l, float f) { return ui.text().measure(l, FontFace::Bold, ui.s(f)).x + ui.s(44); };
    auto total = [&](float f) {
        float t = 0;
        for (const std::string& l : buttons) t += width(l, f) + ui.s(12);
        return t - ui.s(12);
    };
    while (!buttons.empty() && total(fs) > inner && fs > 12) fs -= 0.5f;
    float x = D.panel.right() - pad;
    const float by = D.panel.bottom() - pad - bh;
    std::vector<Rect> rs;
    for (auto it = buttons.rbegin(); it != buttons.rend(); ++it) {
        const float bw = std::min(inner, width(*it, fs));
        x -= bw;
        rs.insert(rs.begin(), Rect{x, by, bw, bh});
        x -= ui.s(12);
    }
    D.buttons = rs;
    return D;
}

// ------------------------------------------------------------------ drawing

void AdminEnemies::draw(const Rect& in) {
    UIContext& ui = g_.ui;
    if (std::optional<bool> opened = folderOpener_.poll())
        say_(*opened ? "Dossier de l'entité ouvert." : "Le dossier ne s'ouvre pas sur cet ordinateur.", !*opened);
    ui.pushId("enemies");
    tooltip_.clear();
    // Files dropped on the window (this frame's, the import window open or not): « Importer… » takes them, a
    // .cenemy read at once, each .json or .png to its slot, a folder giving its files.
    if (!drops_.empty()) {
        std::vector<std::string> d = std::move(drops_);
        drops_.clear();
        if (create_) say_("Fichiers ignorés : fermez d'abord « Nouvelle entité ».", true);
        else if (delete_) say_("Fichiers ignorés : fermez d'abord la suppression.", true);
        else if (import_ && import_->sending) say_("Fichiers ignorés : une publication est en cours.", true);
        else {
            export_.reset();
            if (!import_) openImport();
            takeFiles(d, -1);
        }
    }
    // An entity just created: its editor once it is in this game.
    if (!openAfter_.empty() && g_.content.isCreatedEnemy(openAfter_)) {
        const std::string id = openAfter_;
        openAfter_.clear();
        g_.app.pushScene(makeEnemyEditorAdmin(g_, id, g_.content.createdRevision(id)));
    }
    drawTop(in);
    const float y = in.y + ui.s(46) + ui.s(14);
    const float gap = ui.s(20);
    const float lw = std::floor((in.w - gap) * 0.5f);
    drawList({in.x, y, lw, in.bottom() - y});
    drawSide({in.x + lw + gap, y, in.w - lw - gap, in.bottom() - y});
    ui.popId();
}

void AdminEnemies::drawTop(const Rect& in) {
    UIContext& ui = g_.ui;
    const TopBar T = topBar(ui, in);
    const bool have = !selected_.empty() && g_.content.enemy(selected_) != nullptr;
    const bool online = g_.online.usable() && loaded_;
    const char* names[] = {"create", "duplicate", "import", "export", "delete", "refresh"};
    // « Supprimer… »: an entity made online only (a native ships with the game: the campaign generated by
    // tools/levelgen uses it), online (the server keeps the tombstone and re-versions its levels).
    const bool created = have && g_.content.isCreatedEnemy(selected_) && !g_.content.isDeletedEnemy(selected_);
    const std::string deleteWhy = !have ? std::string()
                                  : g_.content.isNativeEnemy(selected_)
                                      ? std::string("Entité native : livrée avec le jeu, la campagne (générée par tools/levelgen) l'utilise. Elle ne se supprime pas.")
                                  : !created ? std::string("Seule une entité créée en ligne se supprime.")
                                  : !online  ? std::string("Hors ligne : la suppression passe par le serveur.")
                                             : std::string();
    for (size_t i = 0; i < T.buttons.size(); ++i) {
        UIContext::ButtonStyle st;
        st.small = true;
        st.fontSize = T.fontSize;
        st.primary = i == 0;
        st.enabled = !sending_ && !editingCode_;
        if (i == 0 || i == 2) st.enabled = st.enabled && online;
        if (i == 1) st.enabled = st.enabled && online && have;
        if (i == 3) st.enabled = st.enabled && have;
        if (i == 4) {
            st.danger = true;
            st.enabled = st.enabled && online && created;
        }
        if (i == 5) st.enabled = !busy_;
        const bool pressed = cframe::button(ui, names[i], T.buttons[i], T.labels[i], st);
        if (i == 4 && !st.enabled && !deleteWhy.empty() && (ui.mouseOver(T.buttons[i]) || ui.focused(names[i]))) {
            tooltip_ = deleteWhy;
            tooltipAt_ = T.buttons[i];
        }
        if (!pressed) continue;
        switch (i) {
            case 0: openCreate(); break;
            case 1: duplicate(); break;
            case 2: openImport(); break;
            case 3: exportSelected(); break;
            case 4: openDelete(); break;
            default:
                load();
                if (!selected_.empty()) loadHistory(selected_);
                codeFor_.clear();
                g_.refreshCampaignRevisions();
                break;
        }
    }
    // What the tab is, in the room between the buttons (when there is some).
    const float x0 = T.buttons[4].right() + ui.s(16), room = T.buttons[5].x - ui.s(16) - x0;
    if (room > ui.s(160)) {
        const std::string info = "Natives et entités créées en ligne : sélectionnez-en une pour voir son code.";
        const float fs = ui.fitFont(info, FontFace::Body, 15, room, 0.8f);
        ui.label(ui.elide(info, FontFace::Body, fs, room), {x0, T.buttons[0].center().y}, fs, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
}

void AdminEnemies::drawList(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const std::vector<std::string> ids = listed();
    if (ids.empty()) {
        ui.label("Aucune entité dans ce jeu.", {r.center().x, r.y + ui.s(40)}, 18, ui.theme().textDim, Align::Center, FontFace::Body, VAlign::Middle);
        return;
    }
    // Filed in folders by category (ui/widgets/FolderList.h): each family, « Boss », those not downloaded yet; alphabetical
    // inside each (the names as shown). An entity selected from elsewhere (ADMINISTRATION › Assets) opens its folder.
    auto isCreated = [&](const std::string& id, const Json* srv) {
        return g_.content.isCreatedEnemy(id) || (srv && jfield(*srv, "created", Json()).is_object());
    };
    if (selected_ != revealed_) {
        revealed_ = selected_;
        if (!selected_.empty()) folders::setOpen(kFolderList, folderOf(selected_), true);
    }
    std::vector<folders::Entry> entries;
    entries.reserve(ids.size());
    for (size_t i = 0; i < ids.size(); ++i) {
        const EnemyDefinition* d = g_.content.enemy(ids[i]);
        const Json* srv = serverRow(ids[i]);
        const std::string name = d ? d->name : srv ? jstr(*srv, "name", ids[i]) : ids[i];
        entries.push_back({folderOf(ids[i]), isCreated(ids[i], srv) ? name : i18n::tr(name), static_cast<int>(i)});
    }
    static const std::vector<std::string> order = [] {
        std::vector<std::string> o = folders::enemyFolderOrder();
        o.push_back(kNotDownloaded);
        return o;
    }();
    const std::vector<folders::Row> rows = folders::arrange(entries, order, [](const std::string& f) { return folders::isOpen(kFolderList, f); }, false);
    const float rowH = ui.s(76), headH = ui.s(40), gap = ui.s(6);
    ui.beginScroll("list", r, folders::contentHeight(rows, headH, rowH, gap));
    float yy = r.y - ui.scrollOffset();
    const float w = r.w - ui.s(16);
    const float editW = ui.text().measure("Modifier", FontFace::Bold, ui.s(16)).x + ui.s(36);
    const float histW = ui.text().measure("Historique", FontFace::Bold, ui.s(16)).x + ui.s(36);
    for (const folders::Row& fr : rows) {
        if (fr.header) {
            // The folder's header: a stop like the rows (off screen too), opened or closed by a click, Entrée or A.
            const Rect hr{r.x, yy, w, headH};
            yy += headH + gap;
            folders::HeaderOptions ho;
            ho.visible = !(hr.bottom() < r.y || hr.y > r.bottom());
            ho.size = 17;
            if (folders::header(ui, "fold" + fr.folder, hr, fr.folder, fr.count, fr.open, ho)) folders::setOpen(kFolderList, fr.folder, !fr.open);
            continue;
        }
        const std::string& id = ids[static_cast<size_t>(fr.index)];
        Rect row{r.x, yy, w, rowH};
        yy += rowH + gap;
        const EnemyDefinition* d = g_.content.enemy(id);
        const Json* srv = serverRow(id);
        const bool created = isCreated(id, srv);
        const bool sel = id == selected_;
        // Off screen: only its stops are registered (keyboard / gamepad reach every row).
        float bh = ui.s(40), by = row.center().y - bh * 0.5f;
        Rect hb{row.right() - ui.s(10) - histW, by, histW, bh};
        Rect eb{hb.x - ui.s(8) - editW, by, editW, bh};
        const bool visible = !(row.bottom() < r.y || row.y > r.bottom());
        bool hovered = false;
        // The row itself: selected (its code on the right). Drawn first: its buttons win their clicks.
        if (ui.hotspot("row" + id, {row.x, row.y, eb.x - row.x - ui.s(6), row.h}, &hovered) && !editingCode_) {
            select(id);
            if (sideTab_ == 2) sideTab_ = 0;
        }
        if (visible) {
            const bool focus = ui.focused("row" + id);
            art.panel(row, ui.s(8), sel ? Color{26, 38, 72, 240} : hovered || focus ? Color{22, 32, 60, 240} : Color{18, 26, 50, 235});
            if (sel || focus) art.rim(row, ui.s(8), ui.theme().accent.withAlphaF(sel ? 0.7f : 0.45f), ui.s(1));
        }
        UIContext::ButtonStyle es;
        es.small = true;
        es.primary = true;
        es.fontSize = 16;
        es.enabled = !opening_ && loaded_ && d != nullptr && !editingCode_;
        if (cframe::button(ui, "edit" + id, eb, "Modifier", es)) edit(id);
        UIContext::ButtonStyle hs;
        hs.small = true;
        hs.fontSize = 16;
        hs.selected = sel && sideTab_ == 2;
        hs.enabled = !editingCode_;
        if (cframe::button(ui, "hist" + id, hb, "Historique", hs)) {
            select(id);
            sideTab_ = 2;
        }
        if (!visible) continue;
        // 2.189: its picture before its name (the first image of its idle): which creature it is at a glance.
        const Rect ib{row.x + ui.s(10), row.y + ui.s(10), row.h - ui.s(20), row.h - ui.s(20)};
        art.panel(ib, ui.s(6), Color{8, 12, 26, 255});
        if (d) BossBadge::drawPortrait(ui.r(), g_.app.resources(), *d, {ib.x + ui.s(4), ib.y + ui.s(4), ib.w - ui.s(8), ib.h - ui.s(8)});
        const float tx = ib.right() + ui.s(12), room = eb.x - ui.s(14) - tx;
        const Json& cur = srv ? jfield(*srv, "current", Json()) : Json();
        const int rev = jget<int>(cur, "revision", 0);
        // Name and its pill: where its definition comes from.
        const std::string name = d ? d->name : srv ? jstr(*srv, "name", id) : id;
        std::string pillText = created ? std::string("Créée en ligne") : rev > 0 ? "Révision " + std::to_string(rev) : std::string("Définition du jeu");
        float pw = ui.text().measure(pillText, FontFace::Bold, ui.s(13)).x + ui.s(18);
        float nameRoom = std::max(ui.s(40), room - pw - ui.s(10));
        std::string shown;
        float nw = 0;
        {
            i18n::Verbatim words(created);  // a name an administrator wrote
            shown = ui.elide(name, FontFace::Bold, 18, nameRoom);
            nw = ui.text().measure(shown, FontFace::Bold, ui.s(18)).x;
            ui.label(shown, {tx, row.y + ui.s(24)}, 18, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        }
        if (nw + ui.s(10) + pw <= room) pill(ui, tx + nw + ui.s(10), row.y + ui.s(24), pillText, created ? ui.theme().violet : rev > 0 ? ui.theme().warm : Color{150, 170, 200, 255});
        std::string src = id + " · " + (!d ? std::string("pas encore téléchargée") : d->isBoss ? std::string("Boss") : std::string(familyLabel(d->family)));
        if (created && rev > 0) src += " · révision " + std::to_string(rev);
        if (const Json& c = srv ? jfield(*srv, "created", Json()) : Json(); c.is_object())
            src += " · créée par " + who(jfield(c, "by", Json())) + " le " + stamp(jstr(c, "at"));
        else if (rev > 0) src += " · publiée par " + who(jfield(cur, "published_by", Json())) + " le " + stamp(jstr(cur, "published_at"));
        float fs = ui.fitFont(src, FontFace::Body, 15, room, 0.8f);
        ui.label(ui.elide(src, FontFace::Body, fs, room), {tx, row.y + ui.s(54)}, fs, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
    ui.endScroll();
}

void AdminEnemies::drawSide(const Rect& r) {
    UIContext& ui = g_.ui;
    cframe::panel(ui, r, false, 12);
    Rect in{r.x + ui.s(16), r.y + ui.s(14), r.w - ui.s(32), r.h - ui.s(28)};
    const EnemyDefinition* d = selected_.empty() ? nullptr : g_.content.enemy(selected_);
    if (!d) {
        ui.labelWrapped("Sélectionnez une entité pour voir son code brut (sa définition JSON et son animation), à copier, ou « Historique » "
                        "pour ses révisions publiées. « Créer nouveau », « Dupliquer » et « Importer… » publient une entité en ligne : "
                        "chaque jeu la télécharge à sa connexion.",
                        {in.x, in.y + ui.s(8)}, in.w, 17, ui.theme().textDim);
        return;
    }
    drawCode(in);
}

void AdminEnemies::drawHistory(const Rect& in) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    float y = in.y;
    const bool fresh = history_.is_object() && jstr(history_, "enemy_id") == selected_;
    if (!fresh) {
        ui.label(historyBusy_ ? "Chargement…" : "Historique indisponible.", {in.x, y + ui.s(16)}, 17, ui.theme().textDim, Align::Left, FontFace::Body,
                 VAlign::Middle);
        return;
    }
    const Json& revs = jfield(history_, "revisions", Json::array());
    if (revs.empty()) {
        ui.labelWrapped("Aucune révision publiée : les jeux jouent la définition livrée avec eux.", {in.x, y + ui.s(4)}, in.w, 16, ui.theme().textDim);
        return;
    }
    const float rowH = ui.s(92), gap = ui.s(6);
    Rect list{in.x, y, in.w, in.bottom() - y};
    ui.beginScroll("history", list, static_cast<float>(revs.size()) * (rowH + gap));
    float yy = list.y - ui.scrollOffset();
    const float w = list.w - ui.s(16);
    for (const Json& rev : revs) {
        Rect row{list.x, yy, w, rowH};
        yy += rowH + gap;
        if (row.bottom() < list.y || row.y > list.bottom()) continue;
        const bool current = jget<bool>(rev, "is_current", false);
        art.panel(row, ui.s(8), current ? Color{30, 26, 22, 235} : Color{18, 26, 50, 235});
        const float tx = row.x + ui.s(12), room = row.w - ui.s(24);
        std::string head = "Révision " + std::to_string(jget<int>(rev, "revision", 0));
        float hw = ui.text().measure(head, FontFace::Bold, ui.s(18)).x;
        ui.label(ui.elide(head, FontFace::Bold, 18, room), {tx, row.y + ui.s(20)}, 18, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        std::string pillText = current ? "en ligne" : "archivée";
        float pw = ui.text().measure(pillText, FontFace::Bold, ui.s(13)).x + ui.s(18);
        if (hw + ui.s(10) + pw <= room) pill(ui, tx + hw + ui.s(10), row.y + ui.s(20), pillText, current ? ui.theme().success : Color{150, 170, 200, 255});
        std::string src = "Publiée par " + who(jfield(rev, "published_by", Json())) + " le " + stamp(jstr(rev, "published_at"));
        float fs = ui.fitFont(src, FontFace::Body, 15, room, 0.8f);
        ui.label(ui.elide(src, FontFace::Body, fs, room), {tx, row.y + ui.s(46)}, fs, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
        const Json& levels = jfield(rev, "levels", Json::array());
        int resets = 0, keeps = 0;
        for (const Json& l : levels) (jstr(l, "records") == "keep" ? keeps : resets)++;
        const int n = static_cast<int>(levels.size());
        std::string facts = n == 0 ? std::string("aucun niveau de la campagne")
                                   : std::to_string(n) + (n > 1 ? " niveaux republiés" : " niveau republié") + " · records réinitialisés : " +
                                         std::to_string(resets) + " · gardés : " + std::to_string(keeps);
        float fs2 = ui.fitFont(facts, FontFace::Body, 14, room, 0.8f);
        ui.label(ui.elide(facts, FontFace::Body, fs2, room), {tx, row.y + ui.s(70)}, fs2, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
    ui.endScroll();
}

// ------------------------------------------------------------------ the code

void AdminEnemies::readCode() {
    const int rev = currentRevision(selected_);
    if (codeFor_ == selected_ && codeRevision_ == rev) return;
    codeFor_ = selected_;
    codeRevision_ = rev;
    defText_.clear();
    animText_.clear();
    defView_ = animView_ = CodeViewState{};
    const EnemyDefinition* d = g_.content.enemy(selected_);
    if (!d) return;
    // A native: the revision online when this game has it, else the game's own file.
    if (g_.content.isNativeEnemy(selected_) && rev > 0)
        if (const EnemyDefinition* r = g_.content.enemyRevision(selected_, rev)) d = r;
    const bool created = g_.content.isCreatedEnemy(selected_);
    codeSource_ = created ? "Révision " + std::to_string(g_.content.createdRevision(selected_)) + " en ligne"
                  : (g_.content.isNativeEnemy(selected_) && rev > 0 && d != g_.content.enemy(selected_)) ? "Révision " + std::to_string(rev) + " en ligne"
                                                                                                         : std::string("Définition du jeu");
    auto text = d->sourcePath.empty() ? std::nullopt : FileUtil::readText(Paths::fromUtf8(d->sourcePath));
    defText_ = text ? prettyJson(*text) : d->toJson().dump(2);
    if (!d->assetRoot.empty()) g_.app.resources().pushMount(d->assetRoot);
    if (auto p = g_.app.resources().resolve(d->animation))
        if (auto a = FileUtil::readText(*p)) animText_ = prettyJson(*a);
    if (!d->assetRoot.empty()) g_.app.resources().popMount();
}

void AdminEnemies::startCodeEdit() {
    if (!g_.content.isCreatedEnemy(selected_) || sending_) return;
    editText_ = defText_;
    editView_ = CodeViewState{};
    editView_.startEdit = true;
    editView_.caret = editView_.anchor = 0;
    editingCode_ = true;
    codeProblems_.clear();
    sideTab_ = 0;
}

void AdminEnemies::applyCode() {
    if (!editingCode_ || sending_) return;
    // The real parser and every rule of the format: its id stays, its animation is one this game has.
    EnemyCheck c;
    checkEnemyDefinition(refs(), editText_, c);
    if (c.enemy.is_object() && jstr(c.enemy, "id") != selected_) {
        const auto lines = jsonLines(editText_);
        auto it = lines.find("id");
        c.add(enemyformat::kEnemyFile, "id : « " + selected_ + " » attendu (« Dupliquer » ou un import changent l'identifiant)", it == lines.end() ? 0 : it->second);
    }
    if (c.ok()) {
        const EnemyRefs r = refs();
        if (auto a = r.animations.find(jstr(c.enemy, "animation")); a != r.animations.end()) checkEnemyClips(a->second, c);
    }
    codeProblems_ = c.problems;
    editView_.markLine = c.problems.empty() ? 0 : c.problems.front().line;
    if (editView_.markLine > 0) editView_.scrollTo = editView_.markLine;
    if (!c.ok()) {
        say_("Définition refusée : " + std::to_string(c.problems.size()) + (c.problems.size() > 1 ? " problèmes" : " problème") + ", rien n'est publié.", true);
        return;
    }
    EnemyFiles f;
    f.enemy = editText_;
    const std::string id = selected_;
    publish(f, false, g_.content.createdRevision(id), "code", [this, id](bool ok, int revision, const std::string& error) {
        if (!ok) {
            codeProblems_.push_back({"", error, 0});
            return say_(error, true);
        }
        editingCode_ = false;
        g_.ui.stopEditing();
        codeFor_.clear();
        codeProblems_.clear();
        say_("Révision " + std::to_string(revision) + " de « " + id + " » publiée : chaque jeu la télécharge à sa connexion.", false);
    });
}

void AdminEnemies::drawCode(const Rect& in) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    readCode();
    const EnemyDefinition* d = g_.content.enemy(selected_);
    const bool created = g_.content.isCreatedEnemy(selected_);
    std::vector<std::string> labels = {"Copier"};
    if (created && sideTab_ == 0) {
        if (editingCode_) labels = {"Appliquer", "Annuler", "Copier"};
        else labels.push_back("Modifier le code");
    }
    if (sideTab_ == 2) labels.clear();
    std::string note;
    if (sideTab_ == 2) note = "Les révisions publiées de cette entité.";
    else if (editingCode_)
        note = sending_ ? std::string("Publication…") : std::string("« Appliquer » vérifie la définition (parseur du jeu, toutes les règles) puis la publie.");
    else if (sideTab_ == 1) note = created ? std::string("Son animation (lecture seule : un import la remplace).") : std::string("Son animation, celle du jeu (lecture seule).");
    else if (created) note = codeSource_ + " · modifiable : « Modifier le code »";
    else note = codeSource_ + " · entité native : lecture seule (son éditeur publie ses révisions)";
    std::vector<std::string> problems;
    for (const EnemyProblem& p : codeProblems_)
        problems.push_back((p.line > 0 ? "Ligne " + std::to_string(p.line) + " · " : std::string()) + (p.file.empty() ? std::string() : p.file + " : ") + p.text);
    const std::string pillText = created ? std::string("Créée en ligne") : std::string("Native · lecture seule");
    const CodePanel P = codePanel(ui, in, d->name, pillText, labels, note, editingCode_ ? problems : std::vector<std::string>{});
    {
        i18n::Verbatim words(created);
        ui.label(P.titleShown, {P.title.x, P.title.center().y}, P.titleSize, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
    }
    if (P.pill.right() <= in.right() + 0.5f) pill(ui, P.pill.x, P.pill.center().y, pillText, created ? ui.theme().violet : Color{150, 170, 200, 255});
    // The three views (buttons: Q / E stay the admin's tabs).
    {
        const std::vector<std::string> tabs = {"Définition", "Animation", "Historique"};
        const float tw = (P.tabs.w - ui.s(16)) / 3.0f;
        float fs = 16;
        for (const auto& t : tabs) fs = std::min(fs, ui.fitFont(t, FontFace::Bold, 16, tw - ui.s(24), 0.7f));
        for (int i = 0; i < 3; ++i) {
            UIContext::ButtonStyle st;
            st.small = true;
            st.fontSize = fs;
            st.selected = sideTab_ == i;
            st.enabled = !editingCode_ || i == 0;
            if (cframe::button(ui, "side" + std::to_string(i), {P.tabs.x + static_cast<float>(i) * (tw + ui.s(8)), P.tabs.y, tw, P.tabs.h}, tabs[i], st)) {
                sideTab_ = i;
                if (i == 2) loadHistory(selected_);
            }
        }
    }
    // The code first (its edit takes the keys before the buttons of the row read them).
    if (sideTab_ == 2) {
        drawHistory({in.x, P.note.y, in.w, in.bottom() - P.note.y});
        return;
    }
    std::string& text = editingCode_ ? editText_ : sideTab_ == 0 ? defText_ : animText_;
    CodeViewState& view = editingCode_ ? editView_ : sideTab_ == 0 ? defView_ : animView_;
    if (text.empty() && !editingCode_) {
        ui.labelWrapped(sideTab_ == 1 ? "Animation introuvable dans ce jeu." : "Définition illisible.", {P.code.x, P.code.y + ui.s(8)}, P.code.w, 16,
                        ui.theme().textDim);
    } else {
        codeView(ui, editingCode_ ? "codeedit" : sideTab_ == 0 ? "codedef" : "codeanim", P.code, text, view, editingCode_ && !sending_);
    }
    for (size_t i = 0; i < P.buttons.size(); ++i) {
        UIContext::ButtonStyle st;
        st.small = true;
        st.fontSize = P.buttonSize;
        st.primary = labels[i] == "Appliquer" || labels[i] == "Modifier le code";
        st.enabled = !sending_;
        if (labels[i] == "Modifier le code" || labels[i] == "Appliquer") st.enabled = st.enabled && g_.online.usable();
        if (!cframe::button(ui, "act" + std::to_string(i), P.buttons[i], labels[i], st)) continue;
        if (labels[i] == "Copier") {
            const std::string part = codeSelection(text, view);
            const std::string all = part.empty() ? text : part;
            SDL_SetClipboardText(all.c_str());
            size_t lines = 1;
            for (char c : all) lines += c == '\n';
            say_(std::string(part.empty() ? "Code copié" : "Sélection copiée") + " : " + std::to_string(lines) + (lines > 1 ? " lignes" : " ligne"), false);
        } else if (labels[i] == "Modifier le code") {
            startCodeEdit();
        } else if (labels[i] == "Appliquer") {
            applyCode();
        } else if (labels[i] == "Annuler") {
            editingCode_ = false;
            codeProblems_.clear();
            ui.stopEditing();
        }
    }
    ui.label(P.noteShown, {P.note.x, P.note.center().y}, P.noteSize, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    if (!P.problemLines.empty()) {
        art.panel(P.problems, ui.s(6), ui.theme().danger.withAlpha(30));
        for (size_t i = 0; i < P.problemLines.size(); ++i)
            ui.label(P.problemLines[i], {P.problems.x + ui.s(8), P.problems.y + ui.s(15) + ui.s(20) * static_cast<float>(i)}, P.problemSize, ui.theme().danger,
                     Align::Left, FontFace::Body, VAlign::Middle);
    }
}

}  // namespace cosmic
