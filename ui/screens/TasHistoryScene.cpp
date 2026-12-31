// « Historique des TAS »: every revision of a level's TAS in one category (tabs: its other categories), newest
// first — its number, its time, its gain over the previous revision of its version, the day it was published,
// what this game can do with it (« actuel », « rejouable », « ancienne version du niveau : non rejouable »…),
// and « Regarder » / « Comparer » for the ones played again on this computer (ui/screens/TasRevisions.h).
// Everything is measured: the columns fit their texts (the font smaller first, then the state shortened), the
// buttons their labels; nothing is drawn over anything else. Keyboard, gamepad and mouse: every action is a
// button; Q / E (LB / RB) change the category; Échap / B go back.

#include <algorithm>
#include <format>
#include <memory>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/ghost/GhostStore.h"
#include "game/tas/TasHistory.h"
#include "ui/screens/ReplayCompareNav.h"
#include "ui/screens/TasHistoryUi.h"
#include "ui/screens/TasUi.h"
#include "ui/widgets/Glyphs.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

using tasui::kTas;

/// Never below 11.5 pixels on screen (the font loses its spaces under that).
float fz(const UIContext& ui, float size) { return std::max(size, 11.5f / ui.s(1.0f)); }

class TasHistoryScene : public Scene {
public:
    TasHistoryScene(GameServices& g, std::string levelId, RunCategory c) : g_(g), levelId_(std::move(levelId)), cat_(c) {}
    bool isOverlay() const override { return true; }

    void onEnter() override {
        if (const LevelEntry* e = g_.content.level(levelId_)) levelName_ = e->name;
        if (levelName_.empty()) levelName_ = levelId_;
        refreshCategories();
        g_.ui.setFocus("tashist/back");
    }

    void update(float) override {
        // A revision downloaded and played again meanwhile: its row changes by itself (the lists are rebuilt).
        if (gen_ != g_.tasHistory.generation()) refreshCategories();
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{4, 6, 14, 252});
        const float m = ui.s(48);
        const Rect panel{m, ui.s(36), ui.screenW() - 2 * m, ui.screenH() - ui.s(72)};
        ui.panel(panel, true, 18);
        tasui::Pieces& P = tasui::pieces("history");
        P.clear(panel);
        ui.pushId("tashist");
        const float pad = ui.s(30);
        const float x0 = panel.x + pad, inner = panel.w - 2 * pad;
        const float top = drawHeader(x0, panel.y + ui.s(26), inner);
        const float by = panel.bottom() - ui.s(70);
        drawTable({x0, top, inner, by - ui.s(16) - top});
        const bool back = drawBottom({x0, by, inner, ui.s(54)});
        ui.popId();
        // The actions, once the frame's lists are no longer read (a scene pushed changes nothing under them).
        if (pending_ != Pending::None) {
            const Pending what = pending_;
            pending_ = Pending::None;
            if (const tas::Revision* r = tas::revision(g_, levelId_, cat_, pendingNumber_); r && r->playable()) {
                if (what == Pending::Watch) tasui::watchRevision(g_, *r);
                else tasui::compareRevision(g_, *r);
            }
        } else if (back || ui.backPressed()) {
            g_.app.popScene();
        }
        ui.end();
    }

private:
    void refreshCategories() {
        gen_ = g_.tasHistory.generation();
        cats_.clear();
        for (RunCategory c : kAllCategories)
            if (!tas::revisions(g_, levelId_, c).empty()) cats_.push_back(c);
        if (!cats_.empty() && std::find(cats_.begin(), cats_.end(), cat_) == cats_.end()) cat_ = cats_.front();
    }

    void selectCategory(RunCategory c) {
        if (c == cat_) return;
        cat_ = c;
        g_.uiSound("ui_move", 0.6f);
        g_.ui.setScroll("tashist/rows", 0.0f);
    }

    /// The title, its pill, the level, what the list is, and the categories (beside the title when they fit,
    /// else under the subtitle). Returns where the table starts.
    float drawHeader(float x, float y, float w) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        tasui::Pieces& P = tasui::pieces("history");
        const float tf = fz(ui, 17), th = ui.s(44), tg = ui.s(8);
        std::vector<float> tw;
        float tabsW = 0.0f;
        for (RunCategory c : cats_) {
            tw.push_back(std::max(ui.s(110), ui.text().measure(tasui::categoryName(c), FontFace::Bold, ui.s(tf)).x + ui.s(40)));
            tabsW += tw.back() + (tw.size() > 1 ? tg : 0.0f);
        }
        if (cats_.size() < 2) tabsW = 0.0f;  // one category: no tabs
        const std::string title = "HISTORIQUE DES TAS", pillText = "MACHINE · HORS CLASSEMENT";
        const float pf = fz(ui, 13);
        const float pillW = tasui::pill(ui, pillText, {0, 0}, pf, false);
        float titleF = 34.0f;
        float titleW = ui.text().measure(title, FontFace::Title, ui.s(titleF)).x;
        const bool beside = tabsW <= 0.0f || titleW + ui.s(16) + pillW + ui.s(30) + tabsW <= w;
        const float titleRoom = (beside && tabsW > 0.0f ? w - tabsW - ui.s(30) : w) - ui.s(16) - pillW;
        titleF = ui.fitFont(title, FontFace::Title, 34.0f, std::max(ui.s(80), titleRoom), 0.6f);
        titleW = ui.text().measure(title, FontFace::Title, ui.s(titleF)).x;
        const float cy = y + ui.s(22);
        ui.label(title, {x, cy}, titleF, ui.theme().text, Align::Left, FontFace::Title, VAlign::Middle);
        P.add("title", {x, cy - ui.s(titleF) * 0.6f, titleW, ui.s(titleF) * 1.2f});
        if (titleW + ui.s(16) + pillW <= (beside && tabsW > 0.0f ? w - tabsW - ui.s(30) : w)) {
            const float pw = tasui::pill(ui, pillText, {x + titleW + ui.s(16), cy}, pf);
            P.add("pill", {x + titleW + ui.s(16), cy - ui.s(pf), pw, ui.s(pf) * 2.0f});
        }
        // The level, then what this list is (the count of revisions the server has).
        const float sf = fz(ui, 18);
        float y2 = y + ui.s(62);
        {
            i18n::Verbatim asIs(!g_.content.level(levelId_));
            const std::string s = ui.elide(levelName_ + "  ·  " + tasui::categoryName(cat_), FontFace::Body, sf, w);
            ui.label(s, {x, y2 + ui.s(12)}, sf, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
            P.add("subtitle", {x, y2 + ui.s(12) - ui.s(sf) * 0.6f, ui.text().measure(s, FontFace::Body, ui.s(sf)).x, ui.s(sf) * 1.2f});
        }
        float tx = x + w - tabsW, tyy = y + ui.s(2);
        float below = y2 + ui.s(40);
        if (!beside) {
            tyy = below;
            tx = x;
            below = tyy + th + ui.s(12);
        }
        if (cats_.size() >= 2)
            for (size_t i = 0; i < cats_.size(); ++i) {
                const Rect r{tx, tyy, tw[i], th};
                UIContext::ButtonStyle st;
                st.small = true;
                st.selected = cats_[i] == cat_;
                st.fontSize = tf;
                if (ui.button("cat" + std::to_string(i), r, tasui::categoryName(cats_[i]), st)) selectCategory(cats_[i]);
                if (st.selected) art.rim(r, ui.s(8), kTas, std::max(1.5f, ui.s(2.5f)));
                P.add("tab" + std::to_string(i), r);
                tx += tw[i] + tg;
            }
        // Q / E, LB / RB: the previous, the next category.
        if (cats_.size() > 1 && ui.acceptsInput()) {
            InputManager& in = g_.app.input();
            const int k = static_cast<int>(std::find(cats_.begin(), cats_.end(), cat_) - cats_.begin());
            const int n = static_cast<int>(cats_.size());
            if (in.menuPressed(Action::MenuTabPrev)) selectCategory(cats_[static_cast<size_t>((k + n - 1) % n)]);
            else if (in.menuPressed(Action::MenuTabNext)) selectCategory(cats_[static_cast<size_t>((k + 1) % n)]);
        }
        // The summary: how many runs were published, from the first to the current one of this version.
        const std::string sum = summary();
        if (!sum.empty()) {
            const float qf = ui.fitFont(sum, FontFace::Body, fz(ui, 16), w, 0.8f);
            const std::string s = ui.elide(sum, FontFace::Body, qf, w);
            ui.label(s, {x, below + ui.s(12)}, qf, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
            P.add("summary", {x, below + ui.s(12) - ui.s(qf) * 0.6f, ui.text().measure(s, FontFace::Body, ui.s(qf)).x, ui.s(qf) * 1.2f});
            below += ui.s(34);
        }
        return below + ui.s(4);
    }

    /// « 5 courses publiées · de 1:23,900 (TAS n°1) à 1:12,925 (TAS n°5) sur cette version : −10,975 s ».
    std::string summary() const {
        const auto& list = tas::revisions(g_, levelId_, cat_);
        const TasHistoryPair* p = g_.tasHistory.store().pair(levelId_, cat_);
        const int total = p ? p->total : 0;
        if (total <= 0) return {};
        const std::string s = total > 1 ? std::format("{} courses publiées", total) : std::string("1 course publiée");
        const tas::Revision* cur = nullptr;
        for (const tas::Revision& r : list)
            if (r.current) cur = &r;
        if (!cur) return s;
        const tas::Revision* first = nullptr;  // the oldest of the current one's version
        for (const tas::Revision& r : list)
            if (r.number > 0 && r.number < cur->number && r.levelHash == cur->levelHash && r.simVersion == cur->simVersion) first = &r;
        if (!first) return s + " · " + std::format("actuel : {}, {}", cur->name(), tas::timeText(cur->timeMs));
        return s + " · " +
               std::format("de {} ({}) à {} ({}) sur cette version : {}", tas::timeText(first->timeMs), first->name(), tas::timeText(cur->timeMs), cur->name(),
                           tas::gapText(cur->timeMs - first->timeMs));
    }

    /// The revisions: a head, then one row each (scrolled), then what the list is (wrapped, measured).
    void drawTable(const Rect& a) {
        UIContext& ui = g_.ui;
        const UITheme& th = ui.theme();
        tasui::Pieces& P = tasui::pieces("history");
        const auto& list = tas::revisions(g_, levelId_, cat_);
        // What it is, under the table: its height first.
        const std::string note =
            !g_.tasHistory.fetching() || !g_.online.usable()
                ? "Chaque course publiée par un administrateur est gardée. Celles de la version installée du niveau sont téléchargées puis rejouées à "
                  "l'identique par ce jeu avant d'être proposées ; celles d'une autre version restent listées, non rejouables. Hors ligne : "
                  "l'historique est celui de la dernière connexion."
                : "Chaque course publiée par un administrateur est gardée. Celles de la version installée du niveau sont téléchargées puis rejouées à "
                  "l'identique par ce jeu avant d'être proposées ; celles d'une autre version restent listées, non rejouables.";
        const float nf = fz(ui, 14);
        const float noteH = ui.text().measureWrapped(note, FontFace::Body, ui.s(nf), a.w).y;
        const Rect area{a.x, a.y, a.w, std::max(ui.s(60), a.h - noteH - ui.s(12))};
        if (list.empty()) {
            const std::string none = "Aucun TAS publié pour ce niveau dans cette catégorie : l'historique vient de Cosmic Online (il s'affiche après la "
                                     "prochaine connexion).";
            const Vec2 s = ui.labelWrapped(none, {area.x, area.y + ui.s(8)}, area.w, fz(ui, 17), th.textDim);
            P.add("empty", {area.x, area.y + ui.s(8), std::min(area.w, s.x), s.y});
        } else {
            drawRows(list, area);
        }
        const float ny = area.bottom() + ui.s(12);
        const Vec2 ns = ui.labelWrapped(note, {a.x, ny}, a.w, nf, th.textDim);
        P.add("note", {a.x, ny, std::min(a.w, ns.x), noteH});
    }

    void drawRows(const std::vector<tas::Revision>& list, const Rect& area) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const UITheme& th = ui.theme();
        tasui::Pieces& P = tasui::pieces("history");
        const float hf = fz(ui, 12);
        float rf = fz(ui, 17);
        const std::string hName = "RÉVISION", hTime = "TEMPS", hGain = "GAIN", hDate = "PUBLIÉ LE", hState = "ÉTAT";
        const std::string bWatch = "Regarder", bCompare = "Comparer";
        // The columns, measured on every row: name | time | gain | date | state (the rest) | the two buttons.
        struct Cols {
            float name = 0, time = 0, gain = 0, date = 0, watch = 0, compare = 0;
        };
        auto widths = [&](float f) {
            Cols c;
            c.name = ui.text().measure(hName, FontFace::Bold, ui.s(hf)).x;
            c.time = ui.text().measure(hTime, FontFace::Bold, ui.s(hf)).x;
            c.gain = ui.text().measure(hGain, FontFace::Bold, ui.s(hf)).x;
            c.date = ui.text().measure(hDate, FontFace::Bold, ui.s(hf)).x;
            for (const tas::Revision& r : list) {
                c.name = std::max(c.name, ui.text().measure(r.name(), FontFace::Bold, ui.s(f)).x);
                c.time = std::max(c.time, ui.text().measure(tas::timeText(r.timeMs), FontFace::Bold, ui.s(f)).x);
                c.gain = std::max(c.gain, ui.text().measure(tas::gainText(r), FontFace::Body, ui.s(f)).x);
                c.date = std::max(c.date, ui.text().measure(tas::dateText(r.date), FontFace::Body, ui.s(f)).x);
            }
            c.watch = ui.text().measure(bWatch, FontFace::Bold, ui.s(f)).x + ui.s(28);
            c.compare = ui.text().measure(bCompare, FontFace::Bold, ui.s(f)).x + ui.s(28);
            return c;
        };
        const float gap = ui.s(20), stateMin = ui.s(140), padL = ui.s(16), padR = ui.s(10);
        auto need = [&](const Cols& c) { return padL + c.name + gap + c.time + gap + c.gain + gap + c.date + gap + stateMin + gap + c.watch + ui.s(8) + c.compare + padR; };
        const float rowW = area.w - ui.s(14);  // the scroll bar's lane
        Cols cw = widths(rf);
        if (need(cw) > rowW) {
            rf = std::max(fz(ui, 11.5f), rf * rowW / need(cw));
            cw = widths(rf);
        }
        const float xName = area.x + padL;
        const float xTimeR = xName + cw.name + gap + cw.time;  // right-aligned numbers
        const float xGainR = xTimeR + gap + cw.gain;
        const float xDate = xGainR + gap;
        const float xState = xDate + cw.date + gap;
        const float xCompare = area.x + rowW - padR - cw.compare;
        const float xWatch = xCompare - ui.s(8) - cw.watch;
        const float stateW = std::max(0.0f, xWatch - gap - xState);
        // The head.
        const float headY = area.y + ui.s(hf) * 0.65f;
        auto head = [&](const std::string& s, float hx, Align al, const std::string& id) {
            const float hw = ui.text().measure(s, FontFace::Bold, ui.s(hf)).x;
            ui.label(s, {hx, headY}, hf, th.textDim, al, FontFace::Bold, VAlign::Middle);
            P.add("head/" + id, {al == Align::Right ? hx - hw : hx, headY - ui.s(hf) * 0.6f, hw, ui.s(hf) * 1.2f});
        };
        head(hName, xName, Align::Left, "name");
        head(hTime, xTimeR, Align::Right, "time");
        head(hGain, xGainR, Align::Right, "gain");
        head(hDate, xDate, Align::Left, "date");
        if (stateW >= ui.text().measure(hState, FontFace::Bold, ui.s(hf)).x) head(hState, xState, Align::Left, "state");
        const float headH = ui.s(hf) * 1.3f + ui.s(10);
        const Rect view{area.x, area.y + headH, area.w, area.h - headH};
        const float rh = std::max(ui.s(46), ui.s(rf) * 2.0f), rg = ui.s(6);
        ui.beginScroll("rows", view, static_cast<float>(list.size()) * (rh + rg));
        float y = view.y - ui.scrollOffset();
        for (size_t i = 0; i < list.size(); ++i, y += rh + rg) {
            const tas::Revision& r = list[i];
            const Rect row{area.x, y, rowW, rh};
            const bool visible = row.y >= view.y - 0.5f && row.bottom() <= view.bottom() + 0.5f;
            const std::string id = "row" + std::to_string(i) + "/";
            // The buttons first (focusable even when scrolled out: the region follows the focus).
            UIContext::ButtonStyle st;
            st.small = true;
            st.fontSize = rf;
            st.enabled = r.playable();
            const Rect wb{xWatch, row.y + ui.s(5), cw.watch, rh - ui.s(10)}, cb{xCompare, row.y + ui.s(5), cw.compare, rh - ui.s(10)};
            if (ui.button("watch" + std::to_string(i), wb, bWatch, st) && st.enabled) {
                pending_ = Pending::Watch;
                pendingNumber_ = r.number;
            }
            if (ui.button("cmp" + std::to_string(i), cb, bCompare, st) && st.enabled) {
                pending_ = Pending::Compare;
                pendingNumber_ = r.number;
            }
            if (row.bottom() < view.y || row.y > view.bottom()) continue;
            art.panel(row, ui.s(8), r.current ? tasui::kTasDeep.withAlpha(150) : Color{14, 20, 40, 200});
            if (r.current) art.rim(row, ui.s(8), kTas, std::max(1.0f, ui.s(1.5f)));
            const float cy = row.center().y;
            const bool other = r.state == tas::Revision::State::OtherLevel || r.state == tas::Revision::State::OtherSim;
            const Color base = other ? th.textDim : th.text;
            auto cell = [&](const std::string& s, float cx, Align al, FontFace f, Color col, const std::string& name) {
                ui.label(s, {cx, cy}, rf, col, al, f, VAlign::Middle);
                const float sw = ui.text().measure(s, f, ui.s(rf)).x;
                if (visible) P.add(id + name, {al == Align::Right ? cx - sw : cx, cy - ui.s(rf) * 0.6f, sw, ui.s(rf) * 1.2f});
            };
            cell(r.name(), xName, Align::Left, FontFace::Bold, r.current ? kTas : base, "name");
            cell(tas::timeText(r.timeMs), xTimeR, Align::Right, FontFace::Bold, r.current ? kTas : base, "time");
            cell(tas::gainText(r), xGainR, Align::Right, FontFace::Body, r.hasGain && r.gainMs > 0 ? th.success : th.textDim, "gain");
            const std::string d = tas::dateText(r.date);
            cell(d.empty() ? std::string("—") : d, xDate, Align::Left, FontFace::Body, th.textDim, "date");
            if (stateW > ui.s(24)) {
                const std::string sText = r.stateText() + (r.state == tas::Revision::State::Refused && !r.why.empty() ? " · " + r.why : std::string());
                const Color sc = r.current ? kTas : r.playable() ? th.success : r.state == tas::Revision::State::Refused ? th.danger : th.warm;
                const float sf = ui.fitFont(sText, FontFace::Body, rf, stateW, 0.8f);
                const std::string s = ui.elide(sText, FontFace::Body, sf, stateW);
                ui.label(s, {xState, cy}, sf, sc, Align::Left, FontFace::Body, VAlign::Middle);
                if (visible) P.add(id + "state", {xState, cy - ui.s(sf) * 0.6f, ui.text().measure(s, FontFace::Body, ui.s(sf)).x, ui.s(sf) * 1.2f});
            }
            if (visible) {
                P.add(id + "watch", wb);
                P.add(id + "compare", cb);
            }
        }
        ui.endScroll();
    }

    /// « Retour » at the right, the hints (category, back) at the left when they fit.
    bool drawBottom(const Rect& bar) {
        UIContext& ui = g_.ui;
        tasui::Pieces& P = tasui::pieces("history");
        const float bf = fz(ui, 20);
        const std::string backText = "Retour";
        const float bw = ui.text().measure(backText, FontFace::Bold, ui.s(bf)).x + ui.s(60);
        const Rect br{bar.right() - bw, bar.y, bw, bar.h};
        UIContext::ButtonStyle st;
        st.fontSize = bf;
        const bool back = ui.button("back", br, backText, st);
        P.add("button/back", br);
        const float hh = ui.s(30), hfz = fz(ui, 17);
        const float cy = bar.center().y;
        float hx = bar.x;
        const bool withCats = cats_.size() > 1;
        const float catsW = Glyphs::measureAction(ui, Action::MenuTabPrev, hh) + ui.s(4) + Glyphs::measureAction(ui, Action::MenuTabNext, hh) + ui.s(8) +
                            ui.text().measure("Catégorie", FontFace::Body, ui.s(hfz)).x;
        const float backW = Glyphs::measureAction(ui, Action::MenuBack, hh) + ui.s(8) + ui.text().measure("Retour", FontFace::Body, ui.s(hfz)).x;
        const float needW = (withCats ? catsW + ui.s(26) : 0.0f) + backW;
        if (hx + needW <= br.x - ui.s(20)) {
            if (withCats) {
                const float x0 = hx;
                hx += Glyphs::drawAction(ui, Action::MenuTabPrev, {hx, cy}, hh) + ui.s(4);
                hx += Glyphs::drawAction(ui, Action::MenuTabNext, {hx, cy}, hh) + ui.s(8);
                const Vec2 s = ui.label("Catégorie", {hx, cy}, hfz, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
                hx += s.x;
                P.add("hint/cats", {x0, cy - hh * 0.5f, hx - x0, hh});
                hx += ui.s(26);
            }
            const float x0 = hx;
            hx += Glyphs::drawAction(ui, Action::MenuBack, {hx, cy}, hh) + ui.s(8);
            const Vec2 s = ui.label("Retour", {hx, cy}, hfz, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
            P.add("hint/back", {x0, cy - hh * 0.5f, hx + s.x - x0, hh});
        }
        return back;
    }

    GameServices& g_;
    std::string levelId_, levelName_;
    RunCategory cat_ = RunCategory::AnyPercent;
    std::vector<RunCategory> cats_;
    uint64_t gen_ = 0;
    /// The action pressed this frame, done once the frame's lists are no longer read.
    enum class Pending { None, Watch, Compare } pending_ = Pending::None;
    int pendingNumber_ = 0;  // its revision's number (0: the run no history names)
};

}  // namespace

namespace tasui {

std::unique_ptr<Scene> makeHistory(GameServices& g, const std::string& levelId, RunCategory c) {
    return std::make_unique<TasHistoryScene>(g, levelId, c);
}

bool hasHistory(GameServices& g, const std::string& levelId) {
    for (RunCategory c : kAllCategories)
        if (!tas::revisions(g, levelId, c).empty()) return true;
    return false;
}

bool openHistory(GameServices& g, const std::string& levelId, RunCategory c) {
    RunCategory pick = c;
    if (tas::revisions(g, levelId, pick).empty()) {
        bool found = false;
        for (RunCategory k : kAllCategories)
            if (!tas::revisions(g, levelId, k).empty()) {
                pick = k;
                found = true;
                break;
            }
        if (!found) return false;
    }
    g.app.pushScene(makeHistory(g, levelId, pick));
    return true;
}

bool watchRevision(GameServices& g, const tas::Revision& r, double at) {
    if (!r.playable()) return false;
    // 2.126: read (exact, of this level version and simulation only) by the viewer's loading, off the main thread.
    std::error_code ec;
    if (!fs::is_regular_file(tasReplayPath(*r.run, r.run->sourceRoot), ec)) return false;
    g.app.pushScene(makeTasRevisionViewer(g, r, at));
    return true;
}

void compareRevision(GameServices& g, const tas::Revision& r) {
    ReplayCompareRequest req;
    req.levelId = r.levelId;
    req.preselect.push_back(r.key());
    // B: the current TAS, else the previous revision of its version, else my record.
    const auto& list = tas::revisions(g, r.levelId, r.category);
    const tas::Revision* other = nullptr;
    for (const tas::Revision& x : list)
        if (x.current && x.playable() && x.number != r.number) other = &x;
    if (!other)
        for (const tas::Revision& x : list)
            if (x.playable() && x.number != r.number && x.number < r.number && x.levelHash == r.levelHash) {
                other = &x;
                break;
            }
    req.preselect.push_back(other ? other->key() : std::string("pb"));
    g.app.pushScene(makeReplayCompareSetup(g, std::move(req)));
}

}  // namespace tasui

}  // namespace cosmic
