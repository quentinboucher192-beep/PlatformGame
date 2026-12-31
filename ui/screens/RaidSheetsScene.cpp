// 2.73: the sheets of Asterion and of its seven gigaboss (ui/screens/RaidSheetsScene.h).

#include "ui/screens/RaidSheetsScene.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/content/CreaturePlaces.h"
#include "game/enemies/BossAttackSheet.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/Raids.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidSheets.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/AsterionFilm.h"
#include "ui/screens/CreatureArt.h"
#include "ui/screens/MenuBackground.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/RaidSheetSketch.h"
#include "ui/widgets/AsterionFigure.h"
#include "ui/widgets/BossSheetWidgets.h"
#include "ui/widgets/GigabossStatsView.h"
#include "ui/widgets/HeartSheetView.h"
#include "ui/widgets/HitPartsView.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

using namespace raidui;

/// Never below 11.5 pixels on screen (the font loses its spaces under that).
float fz(const UIContext& ui, float size) { return std::max(size, 11.5f / ui.s(1.0f)); }

/// `t` fitted to `r` (smaller down to `minScale`, never under 11.5 px, then shortened).
RaidSheetText fitted(UIContext& ui, const std::string& t, const Rect& r, FontFace face, float size, float minScale = 0.7f) {
    RaidSheetText out;
    out.r = r;
    out.size = std::max(ui.fitFont(t, face, fz(ui, size), r.w, minScale), 11.5f / ui.s(1.0f));
    out.text = ui.elide(t, face, out.size, r.w);
    out.px = ui.s(out.size);
    out.face = face;
    return out;
}

std::string num(float v, int decimals = 1) { return sheetNumber(v, decimals); }

constexpr const char* kTitan = "asterion";
const std::vector<std::string> kTitanTabs = {"Le titan", "Les sept parties", "Récompenses"};
const std::vector<std::string> kBossTabs = {"Combat", "Mécanismes", "Lieu et récompenses"};
const std::vector<std::string> kHeartTabs = {"Combat", "Où frapper", "Lieu et récompenses"};  // 2.77.3

bool isHeart(const raid::GigabossSheet* g) { return g && g->part == raid::kHeartPart; }

std::string rowName(const raid::RaidSheets& s, const std::string& id) {
    if (id == kTitan) return s.asterion.title;
    const raid::GigabossSheet* g = s.find(id);
    return g ? g->name : id;
}

std::string rowSub(const raid::RaidSheets& s, const std::string& id) {
    if (id == kTitan) return "Le titan · " + std::to_string(s.asterion.parts.size()) + " parties et son cœur";
    const raid::GigabossSheet* g = s.find(id);
    if (!g) return {};
    // Raid 2: the list holds one raid's bosses (its title names it): each row says its part or world only.
    return g->stars > 0 ? g->partName + " · difficulté " + std::to_string(g->stars) + " / 10" : g->partName;
}

/// The tab of a raid over the list: its name (« Asterion », « L'Horloger »), as its sheets name it.
std::string raidTabLabel(const raid::RaidSheets& s, const std::string& raid) {
    if (raid == raids::kAsterion || raid == raids::kHorloger) return raids::raidName(raid);
    for (const raid::GigabossSheet& g : s.others)
        if (g.raid == raid && !g.raidName.empty()) return g.raidName;
    return raid;
}

}  // namespace

RaidSheetsLayout layoutRaidSheets(UIContext& ui, const raid::RaidSheets& sheets, const std::string& id, const std::vector<std::string>& raids) {
    RaidSheetsLayout L;
    const float W = ui.screenW(), H = ui.screenH(), m = ui.s(28);
    L.screen = {0.0f, 0.0f, W, H};
    L.raid = raid::sheetsRaid(sheets, raid::raidOfSheet(sheets, id), id);
    // The header: « ‹ Retour », then the title in the room left.
    const float bw = ui.text().measure("‹ Retour", FontFace::Bold, ui.s(fz(ui, 17))).x + ui.s(40);
    L.back = {m, ui.s(20), bw, ui.s(44)};
    const float tx = L.back.right() + ui.s(18);
    // Raid 2: the sheets of the raid listed (« FICHES D'ASTERION », « FICHES DE L'HORLOGER »), never both lists mixed.
    L.title = fitted(ui, raids::sheetsTitle(L.raid), {tx, ui.s(20), W - m - tx, ui.s(44)}, FontFace::Title, 30, 0.6f);
    // The list of the sheets, under the raids' tabs when the screen offers them (opened with no raid named).
    const float top = ui.s(80);
    L.list = {m, top, std::min(ui.s(360), W * 0.27f), H - top - ui.s(24)};
    if (raids.size() > 1) {
        const float gap = ui.s(8), tabH = ui.s(44), tw = (L.list.w - ui.s(14) - gap * static_cast<float>(raids.size() - 1)) / static_cast<float>(raids.size());
        for (size_t i = 0; i < raids.size(); ++i) {
            const Rect r{L.list.x + static_cast<float>(i) * (tw + gap), top, tw, tabH};
            // The label inside the button's own padding (ui.button draws it centred at this size).
            RaidSheetText t = fitted(ui, raidTabLabel(sheets, raids[i]), {r.x + ui.s(10), r.y, r.w - ui.s(20), r.h}, FontFace::Bold, 16, 0.7f);
            t.r = r;
            L.raidTabs.push_back(std::move(t));
        }
        L.raids = raids;
        const float listTop = top + tabH + ui.s(12);
        L.list = {L.list.x, listTop, L.list.w, H - listTop - ui.s(24)};
    }
    L.rowH = ui.s(76);
    const std::vector<std::string> ids = raid::sheetIdsOf(sheets, L.raid);
    for (size_t i = 0; i < ids.size(); ++i) {
        RaidSheetsLayout::Row row;
        row.r = {L.list.x, L.list.y + static_cast<float>(i) * (L.rowH + ui.s(8)), L.list.w - ui.s(14), L.rowH};
        row.portrait = {row.r.x + ui.s(8), row.r.y + ui.s(8), L.rowH - ui.s(16), L.rowH - ui.s(16)};
        const float rx = row.portrait.right() + ui.s(12), room = row.r.right() - ui.s(12) - rx;
        row.name = fitted(ui, rowName(sheets, ids[i]), {rx, row.r.y + ui.s(10), room, ui.s(28)}, FontFace::Bold, 19, 0.75f);
        row.sub = fitted(ui, rowSub(sheets, ids[i]), {rx, row.r.y + ui.s(42), room, ui.s(24)}, FontFace::Body, 14, 0.8f);
        L.rows.push_back(std::move(row));
    }
    // The sheet shown.
    L.panel = {L.list.right() + ui.s(18), top, W - m - (L.list.right() + ui.s(18)), H - top - ui.s(24)};
    const float pad = ui.s(22), x = L.panel.x + pad, w = L.panel.w - 2.0f * pad, y = L.panel.y + pad;
    auto chips = [&](const std::vector<std::string>& texts, float cx, float cy, float right) {
        for (const std::string& t : texts) {
            const float size = fz(ui, 14);
            const float tw = ui.text().measure(t, FontFace::Bold, ui.s(size)).x;
            const Rect r{cx, cy, tw + ui.s(24), ui.s(30)};
            if (r.right() > right) break;  // the others are in the tabs
            RaidSheetText c;
            c.r = r;
            c.text = t;
            c.size = size;
            c.px = ui.s(size);
            c.face = FontFace::Bold;
            L.chips.push_back(c);
            cx = r.right() + ui.s(8);
        }
    };
    if (id == kTitan) {
        const raid::AsterionSheet& a = sheets.asterion;
        L.titan = true;
        const float fw = std::min(w * 0.45f, ui.s(520)), capH = ui.s(30);
        L.box = {x, y, fw, L.panel.bottom() - pad - capH - ui.s(10) - y};
        L.caption = fitted(ui, "Clic, Entrée ou A sur une partie : la fiche de son gigaboss", {x, L.box.bottom() + ui.s(10), fw, capH}, FontFace::Body, 14, 0.75f);
        const float rx = L.box.right() + ui.s(24), rw = x + w - rx;
        L.name = fitted(ui, a.title, {rx, y, rw, ui.s(50)}, FontFace::Title, 40, 0.6f);
        L.subtitle = fitted(ui, a.subtitle, {rx, y + ui.s(52), rw, ui.s(30)}, FontFace::Title, 20, 0.7f);
        chips({std::to_string(a.branches) + " branches", std::to_string(a.zones) + " zones", "Instances de " + std::to_string(a.players) + " joueurs"}, rx,
              y + ui.s(92), rx + rw);
        L.tabs = {rx, y + ui.s(136), std::min(rw, ui.s(600)), ui.s(40)};
        L.tabLabels = kTitanTabs;
        L.content = {rx, L.tabs.bottom() + ui.s(12), rw, L.panel.bottom() - pad - (L.tabs.bottom() + ui.s(12))};
        return L;
    }
    const raid::GigabossSheet* g = sheets.find(id);
    const float topH = std::clamp(L.panel.h * 0.3f, ui.s(170), ui.s(230));
    L.box = {x, y, std::min(ui.s(280), w * 0.28f), topH};
    const float rx = L.box.right() + ui.s(22), rw = x + w - rx;
    L.name = fitted(ui, g ? g->name : id, {rx, y, rw, ui.s(42)}, FontFace::Title, 34, 0.6f);
    L.subtitle = fitted(ui, g ? g->title : std::string(), {rx, y + ui.s(44), rw, ui.s(26)}, FontFace::Body, 17, 0.75f);
    if (g) {
        std::vector<std::string> facts = {(g->raid != "asterion" ? "Monde : " : "Partie : ") + g->partName};  // raid « L'Horloger » : son monde
        if (!g->lairName.empty()) facts.push_back("Antre : " + g->lairName);
        if (!g->rewards.empty() && g->rewards.front().kind == "badge") facts.push_back("Badge : " + g->rewards.front().name);
        chips(facts, rx, y + ui.s(78), rx + rw);
    }
    L.difficulty = {rx, y + ui.s(120), rw, ui.s(40)};
    L.caption.r = {L.box.x + ui.s(10), L.box.bottom() - ui.s(36), L.box.w - ui.s(20), ui.s(32)};  // its phase, fitted as it is drawn
    L.tabs = {x, L.box.bottom() + ui.s(14), std::min(w, ui.s(640)), ui.s(40)};
    L.tabLabels = isHeart(g) ? kHeartTabs : kBossTabs;
    L.content = {x, L.tabs.bottom() + ui.s(12), w, L.panel.bottom() - pad - (L.tabs.bottom() + ui.s(12))};
    return L;
}

namespace {

class RaidSheetsScene : public Scene {
public:
    /// `raid`: the raid named by the caller (an event of it: its sheets kept); `chooser`: no raid named (the raids' tabs).
    RaidSheetsScene(GameServices& g, std::string sheet, int tab, bool preview, std::string raid, bool chooser)
        : g_(g), wanted_(std::move(sheet)), wantedTab_(tab), preview_(preview), pinned_(std::move(raid)), chooser_(chooser), attacks_(g) {}

    void onEnter() override {
        bg_.init(g_);
        sheets_ = raid::loadRaidSheets(g_.content, g_.achievementCatalog, g_.cosmetics);
        if (!preview_) {
            // Raid 2: another raid's sheets only while the server publishes one of its world events (the last state known),
            // then that state asked again (its answer may show them, or hide them). The raid of the event the screen was
            // opened from keeps its sheets (that event is published).
            shown_ = raidSheetsShown(g_);
            raid::keepRaids(sheets_, keptRaids());
            askShown();
        }
        // The raid listed: the one named, else the raid of the sheet asked, else the first (Asterion).
        raid_ = raid::sheetsRaid(sheets_, pinned_, wanted_);
        ids_ = raid::sheetIdsOf(sheets_, raid_);
        if (ids_.empty()) ids_ = {kTitan};  // no sheet could be read: Asterion's sheet says so
        for (size_t i = 0; i < ids_.size(); ++i)
            if (ids_[i] == wanted_) selected_ = static_cast<int>(i);
        tabs_[ids_[static_cast<size_t>(selected_)]] = std::clamp(wantedTab_, 0, 2);
        g_.ui.setFocus("sheets/row" + std::to_string(selected_));
        // Automated screenshots (--raid-sheets <sheet>:<tab>:attaque=<id>): that attack (or mechanism
        // « m:<id> ») of the sheet unfolded with its example, at the top of the list.
        if (g_.onlineOpen.rfind("sheet-unfold:", 0) == 0) {
            const std::string item = g_.onlineOpen.substr(13);
            attacks_.fold(ids_[static_cast<size_t>(selected_)]).expand(item);
            attacks_.scrollTo(item);
            g_.onlineOpen.clear();
        }
        // 2.75.2 (--raid-sheets <sheet>:1:frapper=<n>[:pose=<attack>]): the n-th phase and state of its
        // « Où frapper » diagram (the first chips of its « Mécanismes »), on the pose of that attack.
        if (g_.onlineOpen.rfind("sheet-hit:", 0) == 0) {
            const std::string rest = g_.onlineOpen.substr(10);
            const size_t c = rest.find(':');
            hitOf_ = ids_[static_cast<size_t>(selected_)];
            hitView_ = std::max(0, std::atoi(rest.substr(0, c).c_str()) - 1);
            hitPose_ = c == std::string::npos ? std::string() : rest.substr(c + 1);
            g_.onlineOpen.clear();
        }
        titan_.setOpenHint("Clic ou validation : la fiche de son gigaboss");
        heartFigure_.setOpenHint("Clic ou validation : simuler sa chute (ou la relever)");  // 2.77.3
        atlas_ = officialCreatureAtlas(g_.content);  // the examples of the attacks (a neutral arena for a gigaboss)
        attacks_.setAtlas(atlas_);
        if (raid_ == kTitan) asterionfilm::hold(g_);  // Asterion's film first (its first viewing), as every screen of the titan
    }

    void fixedUpdate(float) override { attacks_.fixedUpdate(); }

    void update(float dt) override {
        t_ += dt;
        dt_ = dt;
        bg_.update(dt);
        if (!atlas_) {
            atlas_ = officialCreatureAtlas(g_.content);
            attacks_.setAtlas(atlas_);
        }
        attacks_.update(dt);
    }

    void render(float alpha) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        bg_.render(g_, 0.6f);
        const bool top = g_.app.topScene() == this;
        ui.inputEnabled = top;
        ui.pushId("sheets");
        const std::string id = ids_[static_cast<size_t>(selected_)];
        const std::vector<std::string> raids = chooser_ ? raid::sheetRaids(sheets_) : std::vector<std::string>{};
        const RaidSheetsLayout L = layoutRaidSheets(ui, sheets_, id, raids);
        UIContext::ButtonStyle bs;
        bs.small = true;
        bool back = ui.button("back", L.back, "‹ Retour", bs);
        ui.label(L.title.text, {L.title.r.x, L.title.r.center().y}, L.title.size, ui.theme().text, Align::Left, FontFace::Title, VAlign::Middle);
        const std::string chosen = drawRaidTabs(L);
        drawList(L);
        view_ = RaidSheetsView{};
        view_.valid = true;
        view_.sheet = id;  // the sheet drawn this frame (a row selected now shows on the next)
        view_.tab = tabs_[view_.sheet];
        view_.raid = raid_;
        view_.listed = ids_;
        view_.raidTabs = L.raids;
        ui.panel(L.panel, true, 16);
        if (L.titan) drawTitan(L);
        else if (const raid::GigabossSheet* g = sheets_.find(id)) drawGigaboss(L, *g, alpha);
        ui.popId();
        titan_.drawTooltip(g_);  // over everything (only when the titan was drawn this frame)
        hitStage_.drawTip(ui);   // 2.77.1: the tooltip of a part of « Où frapper » (only when drawn this frame)
        heartFigure_.drawTooltip(g_);       // 2.77.3: a part of the titan on the heart's sheet
        gbstats::drawTip(ui, statsTip_);    // 2.77.3: a number of the statistics
        if (!back && ui.backPressed()) back = true;
        ui.end();
        if (back) g_.app.popScene();
        else if (!chosen.empty()) showRaid(chosen);
    }

    RaidSheetsView view() const { return view_; }

private:
    // ------------------------------------------------------------------ the raid listed
    /// The raids whose sheets stay: those with a world event published, and the raid named by the caller.
    std::set<std::string> keptRaids() const {
        std::set<std::string> keep = shown_;
        if (!pinned_.empty()) keep.insert(pinned_);
        return keep;
    }

    /// The raids' tabs over the list (opened with no raid named, two raids or more): keyboard, gamepad and mouse (buttons);
    /// the raid chosen, "" when none was.
    std::string drawRaidTabs(const RaidSheetsLayout& L) {
        UIContext& ui = g_.ui;
        std::string chosen;
        for (size_t i = 0; i < L.raidTabs.size() && i < L.raids.size(); ++i) {
            const RaidSheetText& t = L.raidTabs[i];
            UIContext::ButtonStyle st;
            st.small = true;
            st.fontSize = t.size;
            st.selected = L.raids[i] == raid_;
            if (ui.button("raid" + std::to_string(i), t.r, t.text, st) && L.raids[i] != raid_) chosen = L.raids[i];
        }
        return chosen;
    }

    /// Another raid's sheets in the list: its first sheet open, its examples and phases from the start.
    void showRaid(const std::string& r) {
        const std::vector<std::string> ids = raid::sheetIdsOf(sheets_, r);
        if (ids.empty()) return;
        raid_ = r;
        ids_ = ids;
        selected_ = 0;
        attacks_.stop();
        phaseShown_ = 0;
        phaseT_ = 0.0f;
        g_.ui.setScroll("sheets/list", 0.0f);
    }

    // ------------------------------------------------------------------ the list
    void drawList(const RaidSheetsLayout& L) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        Renderer& r = ui.r();
        const float gap = ui.s(8);
        ui.beginScroll("list", L.list, static_cast<float>(L.rows.size()) * (L.rowH + gap));
        const float off = ui.scrollOffset();
        for (size_t i = 0; i < L.rows.size() && i < ids_.size(); ++i) {
            const RaidSheetsLayout::Row& row0 = L.rows[i];
            const auto moved = [&](Rect rc) {
                rc.y -= off;
                return rc;
            };
            const Rect row = moved(row0.r);
            const std::string rowId = "row" + std::to_string(i);
            UIContext::ButtonStyle st;
            st.selected = static_cast<int>(i) == selected_;
            if (ui.button(rowId, row, "", st)) select(static_cast<int>(i));
            if (ui.focused(rowId) && static_cast<int>(i) != selected_) select(static_cast<int>(i));
            ui.newBadge(rowId, row, "raids.sheet." + ids_[i], true, true);  // « NOUVEAU » (2.73)
            if (row.bottom() < L.list.y || row.y > L.list.bottom()) continue;
            // Its portrait: the gigaboss (its first look), the titan's heart for Asterion.
            const Rect p = moved(row0.portrait);
            art.panel(p, ui.s(8), Color{10, 14, 32, 255});
            if (ids_[i] == kTitan) {
                const float beat = 0.5f + 0.5f * std::sin(t_ * 3.2f);
                r.drawGlow(p.center(), p.w * (0.42f + 0.08f * beat), Color{255, 140, 60, static_cast<uint8_t>(120 + 80 * beat)});
                art.dot(p.center(), p.w * 0.16f, Color{255, 190, 120, 255});
                art.ring(p.center(), p.w * 0.34f, std::max(1.0f, ui.s(2)), kOrange.withAlpha(180));
            } else if (const raid::GigabossSheet* g = sheets_.find(ids_[i]); g && g->def) {
                r.pushClip(p);
                drawCreature(g_, *g->def, p.expanded(-ui.s(4)), t_, Color::white(), "idle");
                r.popClip();
            }
            const RaidSheetText& n = row0.name;
            const RaidSheetText& s = row0.sub;
            ui.label(n.text, {n.r.x, n.r.center().y - off}, n.size, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
            ui.label(s.text, {s.r.x, s.r.center().y - off}, s.size, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
        }
        ui.endScroll();
    }

    void select(int i) {
        if (i == selected_ || i < 0 || i >= static_cast<int>(ids_.size())) return;
        selected_ = i;
        attacks_.stop();
        phaseShown_ = 0;
        phaseT_ = 0.0f;
    }
    void open(const std::string& sheet) {
        for (size_t i = 0; i < ids_.size(); ++i)
            if (ids_[i] == sheet) {
                select(static_cast<int>(i));
                g_.ui.setFocus("sheets/row" + std::to_string(i));
            }
    }

    // ------------------------------------------------------------------ blocks of a tab
    struct Line {
        std::string text;
        Color color;
        FontFace face = FontFace::Body;
    };
    struct Card {
        std::string title, right;
        Color accent{255, 179, 71, 200};
        std::vector<Line> lines;
        std::vector<raid::SheetFact> facts;
        std::string button, buttonId;  // a button at the title's right ("" none)
    };

    /// A card from `y`, `w` wide: its title (and a right part, or a button), its lines wrapped, its
    /// facts (label at the left, value wrapped at the right). Returns its height; `pressed` when its
    /// button was activated.
    float card(const Rect& view, float y, float w, const Card& c, bool* pressed = nullptr) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const float pad = ui.s(12), inner = w - 2.0f * pad - ui.s(4);
        const float lineSize = fz(ui, 15), factSize = fz(ui, 14);
        const float titleH = c.title.empty() ? 0.0f : ui.s(32);
        float h = pad + titleH;
        std::vector<float> lineH;
        for (const Line& l : c.lines) {
            lineH.push_back(ui.text().measureWrapped(l.text, l.face, ui.s(lineSize), inner).y);
            h += lineH.back() + ui.s(6);
        }
        const float labelW = inner * 0.42f, valueW = inner - labelW - ui.s(10);
        std::vector<float> factH;
        for (const raid::SheetFact& f : c.facts) {
            factH.push_back(std::max(ui.s(26), ui.text().measureWrapped(f.value, FontFace::Body, ui.s(factSize), valueW).y + ui.s(8)));
            h += factH.back() + ui.s(2);
        }
        h += pad;
        const Rect b{view.x, y, w, h};
        // The button first (a focus stop even out of sight: the scroll follows the focus).
        float buttonW = 0.0f;
        if (!c.button.empty()) {
            UIContext::ButtonStyle st;
            st.small = true;
            const float bf = fz(ui, 15);
            buttonW = std::min(inner * 0.45f, ui.text().measure(c.button, FontFace::Bold, ui.s(bf)).x + ui.s(32));
            st.fontSize = std::max(ui.fitFont(c.button, FontFace::Bold, bf, buttonW - ui.s(16), 0.75f), 11.5f / ui.s(1.0f));
            const Rect br{b.right() - pad - buttonW, b.y + pad - ui.s(4), buttonW, ui.s(32)};
            if (ui.button(c.buttonId, br, c.button, st) && pressed) *pressed = true;
        }
        if (b.bottom() < view.y || b.y > view.bottom()) return h;
        ++view_.blocks;
        art.panel(b, ui.s(8), Color{12, 18, 38, 225});
        art.flat({b.x, b.y + ui.s(6), ui.s(3), b.h - ui.s(12)}, 0.0f, c.accent);
        const float x = b.x + pad + ui.s(4);
        float cy = b.y + pad;
        if (!c.title.empty()) {
            float room = inner - (buttonW > 0.0f ? buttonW + ui.s(12) : 0.0f);
            if (!c.right.empty() && buttonW == 0.0f) {
                const float rf = std::max(ui.fitFont(c.right, FontFace::Body, fz(ui, 14), inner * 0.45f, 0.75f), 11.5f / ui.s(1.0f));
                const std::string rt = ui.elide(c.right, FontFace::Body, rf, inner * 0.45f);
                const float rw = ui.text().measure(rt, FontFace::Body, ui.s(rf)).x;
                ui.label(rt, {b.right() - pad, cy + ui.s(12)}, rf, ui.theme().textDim, Align::Right, FontFace::Body, VAlign::Middle);
                room -= rw + ui.s(12);
            }
            const float tf = std::max(ui.fitFont(c.title, FontFace::Bold, fz(ui, 18), room, 0.75f), 11.5f / ui.s(1.0f));
            ui.label(ui.elide(c.title, FontFace::Bold, tf, room), {x, cy + ui.s(12)}, tf, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
            cy += titleH;
        }
        for (size_t i = 0; i < c.lines.size(); ++i) {
            ui.labelWrapped(c.lines[i].text, {x, cy}, inner, lineSize, c.lines[i].color);
            cy += lineH[i] + ui.s(6);
        }
        for (size_t i = 0; i < c.facts.size(); ++i) {
            const Rect row{x, cy, inner, factH[i]};
            art.panel(row, ui.s(4), i % 2 ? Color{14, 20, 42, 160} : Color{20, 29, 56, 200});
            const float lf = std::max(ui.fitFont(c.facts[i].label, FontFace::Body, factSize, labelW - ui.s(8), 0.8f), 11.5f / ui.s(1.0f));
            ui.label(ui.elide(c.facts[i].label, FontFace::Body, lf, labelW - ui.s(8)), {row.x + ui.s(6), row.y + ui.s(13)}, lf, ui.theme().textDim, Align::Left,
                     FontFace::Body, VAlign::Middle);
            ui.labelWrapped(c.facts[i].value, {row.x + labelW + ui.s(4), row.y + ui.s(4)}, valueW, factSize, ui.theme().text);
            cy += factH[i] + ui.s(2);
        }
        return h;
    }

    /// The scroll region of a tab: its content measured on the previous frame; back at its top
    /// when another sheet or tab is shown.
    void beginContent(const Rect& view, const std::string& key) {
        UIContext& ui = g_.ui;
        if (contentOf_ != key) {
            contentOf_ = key;
            contentH_ = view.h;
            ui.setScroll("content", 0.0f);
        }
        ui.beginScroll("content", view, contentH_);
    }
    void endContent(float top, float y) {
        contentH_ = std::max(1.0f, y - top);
        g_.ui.endScroll();
    }

    void tabsOf(const RaidSheetsLayout& L, const std::string& sheet) {
        int& tab = tabs_[sheet];
        g_.ui.tabs("tabs", L.tabs, L.tabLabels, tab);
        view_.tab = tab;
    }

    // ------------------------------------------------------------------ Asterion
    void drawTitan(const RaidSheetsLayout& L) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const raid::AsterionSheet& a = sheets_.asterion;
        // The titan: a part activated opens its gigaboss's sheet.
        std::vector<std::string> openable;
        for (const raid::AsterionPart& p : a.parts)
            if (!p.sheet.empty()) openable.push_back(p.id);
        if (!a.heartSheet.empty()) openable.push_back(a.heart.id);
        art.panel(L.box, ui.s(12), Color{10, 12, 30, 230});
        const std::string part = titan_.draw(g_, "asterion", L.box.expanded(-ui.s(10)), {}, openable);
        ui.label(L.caption.text, {L.caption.r.x, L.caption.r.center().y}, L.caption.size, kDim, Align::Left, FontFace::Body, VAlign::Middle);
        if (!part.empty()) {
            const std::string sheet = part == a.heart.id ? a.heartSheet : sheets_.ofPart(part) ? sheets_.ofPart(part)->id : std::string();
            if (!sheet.empty()) open(sheet);
        }
        ui.label(L.name.text, {L.name.r.x, L.name.r.center().y}, L.name.size, ui.theme().text, Align::Left, FontFace::Title, VAlign::Middle);
        ui.label(L.subtitle.text, {L.subtitle.r.x, L.subtitle.r.center().y}, L.subtitle.size, kPeach, Align::Left, FontFace::Title, VAlign::Middle);
        drawChips(L);
        tabsOf(L, kTitan);
        const int tab = tabs_[kTitan];
        const Rect view = L.content;
        beginContent(view, std::string(kTitan) + "#" + std::to_string(tab));
        const float top = view.y - ui.scrollOffset();
        float y = top;
        const float w = view.w - ui.s(16);
        const Color text{216, 222, 240, 255};
        if (tab == 0) {
            Card lore{"Le Dévoreur de mondes", "", kOrange, {}, {}, {}, {}};
            for (const std::string& l : a.lore) lore.lines.push_back({l, text});
            y += card(view, y, w, lore) + ui.s(8);
            Card raid{"Le raid", "", kSky, {}, {}, {}, {}};
            raid.lines.push_back({std::to_string(a.branches) + " branches de " + std::to_string(a.branches > 0 ? a.zones / a.branches : 0) +
                                      " zones : une antre de gigaboss au bout de chacune, puis le cœur.",
                                  text});
            raid.lines.push_back({"Des instances de " + std::to_string(a.players) +
                                      " joueurs au plus : chaque groupe joue la sienne, et tout ce qu'il valide compte pour le même titan.",
                                  text});
            if (a.maxMinutes > 0.0f)
                raid.lines.push_back({"Une branche sans son gigaboss : environ " + num(a.minMinutes, 0) + " à " + num(a.maxMinutes, 0) +
                                          " min à huit joueurs (l'estimation de ses zones).",
                                      text});
            raid.lines.push_back({"Les parties détruites et leurs effets viennent des résultats validés par le serveur, pour tous les groupes.", kDim});
            y += card(view, y, w, raid) + ui.s(8);
            bool pressed = false;
            Card heart{a.heart.name.empty() ? std::string("Le cœur cosmique") : a.heart.name, "", Color{255, 120, 90, 230}, {}, {}, {}, {}};
            if (!a.heart.effect.empty()) heart.lines.push_back({a.heart.effect, kPeach, FontFace::Bold});
            for (const std::string& l : a.heartText) heart.lines.push_back({l, text});
            if (!a.heartSheet.empty()) {
                heart.button = "Sa fiche";
                heart.buttonId = "heart";
            }
            y += card(view, y, w, heart, &pressed) + ui.s(8);
            if (pressed) open(a.heartSheet);
        } else if (tab == 1) {
            for (size_t i = 0; i < a.parts.size(); ++i) {
                const raid::AsterionPart& p = a.parts[i];
                Card c{p.name, "", kGold, {}, {}, {}, {}};
                c.lines.push_back({"Gigaboss : " + p.boss, kPeach, FontFace::Bold});
                if (!p.effect.empty()) c.lines.push_back({p.effect, text});
                for (const std::string& l : p.links) c.lines.push_back({"Pendant le raid : " + l, kDim});
                if (!p.sheet.empty()) {
                    c.button = "Fiche de " + p.boss;
                    c.buttonId = "sheet" + std::to_string(i);
                }
                bool pressed = false;
                y += card(view, y, w, c, &pressed) + ui.s(8);
                if (pressed) open(p.sheet);
            }
            Card heart{a.heart.name, "", Color{255, 120, 90, 230}, {}, {}, {}, {}};
            if (!a.heart.effect.empty()) heart.lines.push_back({a.heart.effect, text});
            y += card(view, y, w, heart) + ui.s(8);
        } else {
            auto rewards = [&](const std::string& kind, const std::string& title, Color accent) {
                Card c{title, "", accent, {}, {}, {}, {}};
                for (const raid::SheetReward& rw : a.rewards)
                    if (rw.kind == kind) {
                        c.lines.push_back({rw.name, kGold, FontFace::Bold});
                        c.lines.push_back({rw.text, text});
                    }
                if (!c.lines.empty()) y += card(view, y, w, c) + ui.s(8);
            };
            rewards("badge", "Badges des gigaboss (présent à sa chute)", kGold);
            rewards("title", "Titres", kSky);
            rewards("suit", "Combinaisons des événements mondiaux", kGreen);
            Card c{"Ce qui compte dans les contributions", "", kOrange, {}, {}, {}, {}};
            for (const std::string& l : a.contributions) c.lines.push_back({l, text});
            c.lines.push_back({"Les récompenses sont accordées par le serveur, d'après les résultats validés ; elles se récupèrent dans CLANS › RAIDS.", kDim});
            y += card(view, y, w, c) + ui.s(8);
        }
        endContent(top, y);
    }

    void drawChips(const RaidSheetsLayout& L) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        for (const RaidSheetText& c : L.chips) {
            art.panel(c.r, c.r.h * 0.5f, Color{36, 44, 92, 255});
            ui.label(c.text, c.r.center(), c.size, kText, Align::Center, FontFace::Bold, VAlign::Middle);
        }
    }

    // ------------------------------------------------------------------ a gigaboss
    /// Its look in each phase (the definition's own sheet, then each phase's).
    const EnemyDefinition* phaseLook(const raid::GigabossSheet& g, int phase) {
        if (looksOf_ != g.id) {
            looksOf_ = g.id;
            looks_.clear();
            for (const BossPhase& ph : g.def->phases) {
                EnemyDefinition d = *g.def;
                if (!ph.animation.empty()) d.animation = ph.animation;
                looks_.push_back(std::move(d));
            }
        }
        return looks_.empty() ? g.def : &looks_[static_cast<size_t>(std::clamp(phase, 0, static_cast<int>(looks_.size()) - 1))];
    }

    void drawSprite(const RaidSheetsLayout& L, const raid::GigabossSheet& g) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        Renderer& r = ui.r();
        const int phases = std::max(1, static_cast<int>(g.phases.size()));
        bool hovered = false;
        // Each phase's look in turn (2.4 s each); activated: the next one.
        if (ui.hotspot("sprite", L.box, &hovered)) {
            phaseShown_ = (phaseShown_ + 1) % phases;
            phaseT_ = 0.0f;
        }
        phaseT_ += dt_;
        if (phaseT_ >= 2.4f) {
            phaseT_ = 0.0f;
            phaseShown_ = (phaseShown_ + 1) % phases;
        }
        const bool focus = ui.focused("sprite");
        art.panel(L.box, ui.s(12), Color{11, 18, 38, 255});
        art.rim(L.box, ui.s(12), focus || hovered ? ui.theme().accent : ui.theme().accent.withAlpha(50), std::max(1.0f, ui.s(focus ? 2.0f : 1.2f)));
        const Rect stage{L.box.x + ui.s(10), L.box.y + ui.s(10), L.box.w - ui.s(20), L.box.h - ui.s(52)};
        if (g.def) {
            r.pushClip(L.box);
            drawCreature(g_, *phaseLook(g, phaseShown_), stage, t_, Color::white(), "idle");
            r.popClip();
        }
        const Rect cap{L.box.x + ui.s(1), L.box.bottom() - ui.s(40), L.box.w - ui.s(2), ui.s(39)};
        art.flat(cap, 0.0f, Color{6, 10, 22, 200});
        std::string text = "Phase " + std::to_string(phaseShown_ + 1) + " / " + std::to_string(phases);
        if (phaseShown_ < static_cast<int>(g.phases.size())) text += " · " + g.phases[static_cast<size_t>(phaseShown_)].name;
        const float room = cap.w - ui.s(20);
        const float f = std::max(ui.fitFont(text, FontFace::Body, fz(ui, 14), room, 0.75f), 11.5f / ui.s(1.0f));
        ui.label(ui.elide(text, FontFace::Body, f, room), cap.center(), f, ui.theme().text, Align::Center, FontFace::Body, VAlign::Middle);
    }

    Color tintOf(const raid::GigabossSheet& g) const {
        if (!g.def) return kOrange;
        if (!g.def->phases.empty() && g.def->phases.front().lightColor.a > 0) return g.def->phases.front().lightColor;
        return g.def->lightColor;
    }

    /// The rows of its attacks list: the mechanisms of its routine, then its engine attacks.
    const std::vector<AttackListItem>& items(const raid::GigabossSheet& g) {
        if (itemsOf_ == g.id) return items_;
        itemsOf_ = g.id;
        items_.clear();
        const int phases = std::max(1, static_cast<int>(g.phases.size()));
        for (const raid::SheetMechanic& m : g.mechanics) {
            AttackListItem it;
            it.id = "m:" + m.id;
            it.name = m.name;
            it.where = raid::phasesLabel(m.phases, phases);
            it.summary = m.summary;
            it.description = m.text;
            if (!m.players.empty()) it.description += "\n" + m.players;  // a line each (each translated)
            it.avoid = m.hint;
            for (const raid::SheetFact& f : m.facts) it.facts.push_back({f.label, f.value});
            for (const raid::SheetFact& f : m.byPlayers) it.facts.push_back({m.byPlayersLabel + " · " + f.label, f.value});
            it.showable = !m.sketch.kind.empty();
            it.unshown = "Pas d'exemple animé pour ce mécanisme : sa description dit tout.";
            it.caption = raidSketchCaption(m.sketch);
            items_.push_back(std::move(it));
        }
        if (g.def) {
            std::vector<AttackListItem> engine = attackListItems(bossAttackEntries(*g.def, [this](const std::string& id) {
                const EnemyDefinition* e = g_.content.enemy(id);
                return e ? e->name : id;
            }));
            for (AttackListItem& it : engine) {
                if (const AttackDef* a = g.def->attack(it.id)) it.avoid = sheets_.avoidOf(attackTypeId(a->type));
                items_.push_back(std::move(it));
            }
        }
        return items_;
    }

    void drawGigaboss(const RaidSheetsLayout& L, const raid::GigabossSheet& g, float alpha) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        drawSprite(L, g);
        ui.label(L.name.text, {L.name.r.x, L.name.r.center().y}, L.name.size, ui.theme().text, Align::Left, FontFace::Title, VAlign::Middle);
        ui.label(L.subtitle.text, {L.subtitle.r.x, L.subtitle.r.center().y}, L.subtitle.size, kPeach, Align::Left, FontFace::Body, VAlign::Middle);
        drawChips(L);
        if (g.stars > 0) drawBossDifficulty(ui, L.difficulty, g.stars, "d'après sa définition, pour un joueur : il grandit avec le groupe");
        tabsOf(L, g.id);
        const int tab = tabs_[g.id];
        if (tab != 0) attacks_.stop();
        const Rect view = L.content;
        beginContent(view, g.id + "#" + std::to_string(tab));
        const float top = view.y - ui.scrollOffset();
        float y = top;
        const float w = view.w - ui.s(16);
        const Color text{216, 222, 240, 255};
        const int phaseCount = std::max(1, static_cast<int>(g.phases.size()));
        if (tab == 0 && isHeart(&g)) {
            // 2.77.3: the clan's work, its statistics, its attacks by the parts fallen (ui/widgets/HeartSheetView);
            // then its attacks, each unfolding as on every sheet.
            y += drawHeartCombat(view, y, w) + ui.s(14);
            view_.blocks += 3;
        } else if (tab == 0) {
            Card about{"", "", tintOf(g), {}, {}, {}, {}};
            if (!g.description.empty()) about.lines.push_back({g.description, text});
            if (!g.summary.empty()) about.lines.push_back({"En bref : " + g.summary, kGold, FontFace::Bold});
            // Titan 13: what the event's « Difficulté » changes (its health and its damage; the numbers below: 3 / 5).
            about.lines.push_back({"Difficulté de l'événement : 1 / 5 : " + raids::difficultyEffects(1) + " ; 3 / 5 (les chiffres ci-dessous) : " +
                                       raids::difficultyEffects(3) + " ; 5 / 5 : " + raids::difficultyEffects(5) + ".",
                                   kSky});
            y += card(view, y, w, about) + ui.s(8);
            // 2.77.3: its numbers (health by the group, phases, damage in hearts, parts, speed, size, rhythm).
            if (!g.stats.health.empty()) {
                const float pad = ui.s(14);
                const gbstats::Layout S = gbstats::layoutStats(ui, g.stats, view.x + pad, y + pad, w - 2.0f * pad);
                const Rect box{view.x, y, w, S.height + 2.0f * pad};
                art.panel(box, ui.s(12), Color{18, 26, 54, 235});
                art.rim(box, ui.s(12), kGold.withAlpha(150), ui.s(1.2f));
                gbstats::drawStats(ui, S, "stats/" + g.id + "/", statsTip_);
                y = box.bottom() + ui.s(10);
            }
            for (const raid::SheetPhase& p : g.phases) {
                Card c{std::to_string(p.number) + ". " + p.name, p.from, Color{255, 179, 71, 200}, {}, {}, {}, {}};
                if (!p.enterText.empty()) c.lines.push_back({"« " + p.enterText + " »", kPeach});
                if (!p.attacks.empty()) c.lines.push_back({"Attaques : " + join(p.attacks), text});
                if (!p.mechanics.empty()) c.lines.push_back({"Mécanismes : " + join(p.mechanics), kSky});
                y += card(view, y, w, c) + ui.s(8);
            }
            if (!g.lastStand.empty()) {
                Card c{"Dernier souffle", "à 0 PV, invincible", ui.theme().danger.withAlpha(220), {}, {}, {}, {}};
                if (!g.lastStandText.empty()) c.lines.push_back({g.lastStandText, kPeach});
                c.lines.push_back({"Attaques : " + join(g.lastStand), text});
                y += card(view, y, w, c) + ui.s(8);
            }
        }
        if (tab == 0) {
            y += ui.s(6);
            AttackList::Options o;
            o.scroll = "content";
            o.boss = g.def;
            o.engineShown = true;  // visible without having met it
            o.alpha = alpha;
            const Color tint = tintOf(g);
            o.drawExample = [this, &g, tint](const Rect& frame, const AttackListItem& it, float t) {
                for (const raid::SheetMechanic& m : g.mechanics)
                    if ("m:" + m.id == it.id) drawRaidSketch(g_, frame, m.sketch, g.fx, g.def, tint, t);
            };
            y = attacks_.draw(view, top, y, w, g.id, items(g), o);
            view_.attackRows = attacks_.rows();
        } else if (tab == 1) {
            y += drawHitboxes(view, y, w, g) + ui.s(10);  // 2.75: where to hit it, by phase and state
            for (const raid::SheetMechanic& m : g.mechanics) {
                if (m.kind != "collective") continue;
                Card c{m.name, raid::phasesLabel(m.phases, phaseCount), kGold, {}, {}, {}, {}};
                c.lines.push_back({m.text, text});
                if (!m.players.empty()) c.lines.push_back({m.players, kSky});
                if (!m.hint.empty()) c.lines.push_back({"Comment s'y prendre : " + m.hint, Color{196, 240, 210, 255}});
                c.facts = m.facts;
                for (const raid::SheetFact& f : m.byPlayers) c.facts.push_back({m.byPlayersLabel + " · " + f.label, f.value});
                y += card(view, y, w, c) + ui.s(8);
            }
            Card weak{"Points faibles", "À nu " + num(g.exposed) + " s · dégâts × " + num(g.exposedMult, 2), Color{255, 120, 150, 230}, {}, {}, {}, {}};
            for (const raid::SheetWeakPoint& p : g.weak) {
                // Not stuck to it (no count: the Pèlerin's hanging hands): its name alone.
                weak.lines.push_back({p.count > 0 ? std::to_string(p.count) + " × " + p.name : p.name, kPeach, FontFace::Bold});
                if (!p.description.empty()) weak.lines.push_back({p.description, text});
            }
            if (g.weak.empty() && !g.bare.empty()) weak.lines.push_back({g.bare, text});  // L'Horloger: bared whole (la Sentinelle)
            if (g.weakShare > 0.0f)
                weak.lines.push_back({"Chacun brisé lui ôte " + num(g.weakShare * 100.0f) + " % de sa vie, et compte pour qui le brise.", kGold});
            y += card(view, y, w, weak) + ui.s(8);
            Card scale{"Sa force selon le groupe", "", kSky, {}, {}, {}, {}};
            for (const std::string& l : g.scaling) scale.lines.push_back({l, text});
            y += card(view, y, w, scale) + ui.s(8);
            Card counts{"Ce qui compte dans vos contributions", "", kGreen, {}, {}, {}, {}};
            for (const std::string& l : g.contributions) counts.lines.push_back({l, text});
            y += card(view, y, w, counts) + ui.s(8);
        } else if (g.raid != "asterion") {
            // Raid « L'Horloger »: a gigaboss of another raid, the guardian of its world (its arena opens once the world is
            // repaired), also fought in its trial arena.
            Card where{"Où il vit", "", kSky, {}, {}, {}, {}};
            where.facts.push_back({"Raid", g.raidName});
            where.facts.push_back({"Son monde", g.partName});
            where.facts.push_back({"Son arène", "« " + g.lairName + " »"});
            if (!g.objective.empty()) where.facts.push_back({"Objectif", g.objective});
            where.lines.push_back({"Il garde son monde dans le raid « " + g.raidName +
                                       " » : réparé à 100 %, le monde ouvre le portail de son arène. Il se combat aussi dans son arène d'essai "
                                       "(ADMINISTRATION › Raids › Tester le raid).",
                                   kPeach});
            y += card(view, y, w, where) + ui.s(8);
            Card fall{"Sa chute", "", Color{255, 120, 90, 230}, {}, {}, {}, {}};
            if (!g.fallText.empty()) fall.lines.push_back({g.fallText, kPeach, FontFace::Bold});
            if (!g.effect.empty()) fall.lines.push_back({g.effect, text});
            y += card(view, y, w, fall) + ui.s(8);
            // Its badge (present at its validated fall) and its own rewards, then the raid's (docs/HORLOGER.md « Les récompenses
            // de l'Horloger »), as Asterion's sheet shows its own.
            Card rewards{"Récompenses", "", kGold, {}, {}, {}, {}};
            for (const raid::SheetReward& rw : g.rewards) {
                if (rw.kind == "badge") rewards.lines.push_back({"Badge « " + rw.name + " »", kGold, FontFace::Bold});
                else rewards.lines.push_back({rw.name, kGold, FontFace::Bold});
                rewards.lines.push_back({rw.text, text});
            }
            if (g.rewards.empty()) rewards.lines.push_back({"Aucune pour l'instant : son combat d'essai ne compte pour aucun classement.", kDim});
            else
                rewards.lines.push_back({"Accordées par le serveur d'après les résultats validés d'un événement du raid (jamais son combat d'essai), "
                                         "à récupérer dans CLANS › RAIDS.",
                                         kDim});
            y += card(view, y, w, rewards) + ui.s(8);
            if (auto it = sheets_.raidRewards.find(g.raid); it != sheets_.raidRewards.end() && !it->second.empty()) {
                Card common{"Récompenses de tout le raid", g.raidName, kSky, {}, {}, {}, {}};
                for (const raid::SheetReward& rw : it->second) {
                    common.lines.push_back({rw.name, kGold, FontFace::Bold});
                    common.lines.push_back({rw.text, text});
                }
                y += card(view, y, w, common) + ui.s(8);
            }
        } else {
            Card where{"Où il vit", "", kSky, {}, {}, {}, {}};
            where.facts.push_back({"Branche", g.branchName + " · " + std::to_string(g.zones) + " zones"});
            if (g.branchMinutes > 0.0f) where.facts.push_back({"Durée de la branche", "environ " + num(g.branchMinutes, 0) + " min à huit joueurs, hors gigaboss"});
            if (!g.expedition.empty())
                where.facts.push_back({"L'expédition", "« " + g.expedition + " », environ " + num(g.expeditionMinutes, 0) + " min à huit joueurs"});
            where.facts.push_back({"Son antre", "zone " + std::to_string(g.lairZone) + ", « " + g.lairName + " »"});
            if (!g.objective.empty()) where.facts.push_back({"Objectif", g.objective});
            if (!g.lairSub.empty()) where.lines.push_back({g.lairSub, kPeach});
            y += card(view, y, w, where) + ui.s(8);
            Card fall{"Sa chute et Asterion", "", Color{255, 120, 90, 230}, {}, {}, {}, {}};
            if (!g.fallText.empty()) fall.lines.push_back({g.fallText, kPeach, FontFace::Bold});
            if (!g.effect.empty()) fall.lines.push_back({"Sur Asterion : " + g.effect, text});
            fall.lines.push_back({"La partie est détruite pour tout l'événement dès que le serveur valide sa chute.", kDim});
            y += card(view, y, w, fall) + ui.s(8);
            if (!g.links.empty()) {
                Card links{"Liens avec le reste du titan", "", Color{255, 138, 184, 230}, {}, {}, {}, {}};
                for (const std::string& l : g.links) links.lines.push_back({l, text});
                y += card(view, y, w, links) + ui.s(8);
            }
            Card rewards{"Récompenses", "", kGold, {}, {}, {}, {}};
            for (const raid::SheetReward& rw : g.rewards) {
                if (rw.kind == "badge") rewards.lines.push_back({"Badge « " + rw.name + " »", kGold, FontFace::Bold});
                else rewards.lines.push_back({rw.name, kGold, FontFace::Bold});
                rewards.lines.push_back({rw.text, text});
            }
            rewards.lines.push_back({"Les récompenses communes à tout le raid sont sur la fiche d'Asterion.", kDim});
            rewards.button = "Fiche d'Asterion";
            rewards.buttonId = "asterion";
            bool pressed = false;
            y += card(view, y, w, rewards, &pressed) + ui.s(8);
            if (pressed) open(kTitan);
        }
        endContent(top, y);
    }

    // ------------------------------------------------------------- 2.77.3: the heart's « Combat »

    /// Its three columns: the clan's state (real while an event runs and its titan's map was received, else a
    /// simulation the player changes), its statistics, its attacks by the parts fallen. The height used.
    float drawHeartCombat(const Rect& view, float y, float w) {
        bool ok = false;
        const heartsheet::State real = heartsheet::realState(sheets_, raids::lastTitan(), &ok);
        heartsheet::State st = ok && !heartSimulated_ ? real : heartSim_;
        st.realAvailable = ok;
        if (!(ok && !heartSimulated_)) st.real = false;
        const heartsheet::Layout L = heartsheet::layoutHeart(g_.ui, sheets_, st, {view.x, y, w, 0.0f});
        const heartsheet::Action a = heartsheet::drawHeart(g_, sheets_, st, L, heartFigure_, statsTip_);
        auto simulate = [&] {
            if (!heartSimulated_) {
                heartSim_ = heartsheet::State{};
                if (ok) heartSim_.fallen = real.fallen;  // from the clan's state (its relics: the map does not say which)
                heartSimulated_ = true;
            }
        };
        if (a.toggleFall >= 0) {
            simulate();
            heartSim_.fallen ^= static_cast<uint8_t>(1u << a.toggleFall);
        }
        if (a.toggleRelic >= 0) {
            simulate();
            heartSim_.relics ^= static_cast<uint8_t>(1u << a.toggleRelic);
        }
        if (a.reset) heartSimulated_ = false;
        return L.height;
    }

    // ------------------------------------------------------------- 2.75: where to hit it

    static constexpr Color kSource{255, 120, 220, 255};  // 2.75.2: where an attack leaves its body

    static Color hitColor(raid::HitPart::Kind k) {
        switch (k) {
            case raid::HitPart::Kind::Weak: return Color{124, 240, 168, 255};
            case raid::HitPart::Kind::Armour: return Color{150, 156, 176, 255};
            case raid::HitPart::Kind::Hurt: return Color{255, 84, 84, 255};
            case raid::HitPart::Kind::Mechanism: return Color{255, 210, 122, 255};
        }
        return kText;
    }

    /// « OÙ FRAPPER »: a chip per phase and state, then (2.75.2) a chip per pose — at rest, or one of
    /// the attacks of that phase on its own animation (its wind-up, then its blow) with what it sends
    /// from its body (game/raid/BossHitboxes::hitAttack) — (keyboard, gamepad, mouse); its real sprite
    /// (the sheet of its phase, its pivot and scale as Enemy::render) with the rectangles of its fight
    /// over it and the sprites of its weak points and targets where the fight sticks them; the legend
    /// measured at its right, the plates of its mechanism in its arena under it, « Frappez ici quand… ».
    /// Returns the height used.
    float drawHitboxes(const Rect& view, float y0, float w, const raid::GigabossSheet& g) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        Renderer& r = ui.r();
        const raid::BossHitboxes& hb = g.hitboxes;
        if (hb.views.empty() || !g.def) return 0.0f;
        if (hitOf_ != g.id) {
            hitOf_ = g.id;
            hitView_ = 0;
            hitPose_.clear();
            hitStage_.reset();  // 2.77.1: playing, at 1×, no part chosen
        }
        hitStage_.advance(dt_);
        const float x = view.x, pad = ui.s(12);
        float y = y0;
        // Its title, then the chips.
        // (« · » is not in the title font: a colon)
        fit(ui, "OÙ FRAPPER : selon la phase, l'état et la pose", {x + pad, y + ui.s(16)}, 16, w - 2 * pad, kGold, FontFace::Title);
        y += ui.s(34);
        std::vector<std::string> labels;
        std::vector<bool> on;
        hitView_ = std::clamp(hitView_, 0, static_cast<int>(hb.views.size()) - 1);
        for (size_t i = 0; i < hb.views.size(); ++i) {
            labels.push_back("Phase " + std::to_string(hb.views[i].phase) + " · " + hb.views[i].stateName);
            on.push_back(static_cast<int>(i) == hitView_);
        }
        float bottom = y;
        const int clicked = chips(ui, "hitbox", x + pad, y, x + w - pad, labels, on, bottom);
        if (clicked >= 0 && clicked != hitView_) {
            hitView_ = clicked;
            hitStage_.restart();
        }
        y = bottom + ui.s(8);
        const raid::HitboxView& v = hb.views[static_cast<size_t>(hitView_)];
        // 2.75.2: the poses of this phase: at rest, then its attacks (those of its definition).
        std::vector<const raid::HitAttack*> poses;
        for (const raid::HitAttack& a : hb.attacks)
            if (std::find(a.phases.begin(), a.phases.end(), v.phase) != a.phases.end()) poses.push_back(&a);
        const raid::HitAttack* pose = nullptr;
        for (const raid::HitAttack* a : poses)
            if (a->id == hitPose_) pose = a;
        {
            const float lab = std::min(ui.s(70), textW(ui, "Pose :", fz(ui, 14), FontFace::Bold) + ui.s(12));
            fit(ui, "Pose :", {x + pad, y + ui.s(18)}, fz(ui, 14), lab, kDim, FontFace::Bold);
            std::vector<std::string> pl = {"Au repos"};
            std::vector<bool> pon = {pose == nullptr};
            for (const raid::HitAttack* a : poses) {
                pl.push_back(a->name);
                pon.push_back(a == pose);
            }
            float pb = y;
            const int pc = chips(ui, "hitpose", x + pad + lab, y, x + w - pad, pl, pon, pb);
            if (pc == 0 && pose) {
                hitPose_.clear();
                pose = nullptr;
                hitStage_.restart();
            } else if (pc > 0 && poses[static_cast<size_t>(pc - 1)] != pose) {
                pose = poses[static_cast<size_t>(pc - 1)];
                hitPose_ = pose->id;
                hitStage_.restart();
            }
            y = pb + ui.s(10);
        }
        // 2.77.1: the stage (its bar, its drawing, its keys) at the left, the legend at its right.
        const float legendW = std::min(ui.s(320), w * 0.42f), gap = ui.s(12);
        const float sx = x + pad, sw = w - 2 * pad - legendW - gap;
        const EnemyDefinition* look = phaseLook(g, v.phase - 1);
        AnimationSetPtr set = g_.app.resources().animation(look->animation);
        // The frames of the pose: at rest its idle; a pose its wind-up, then its blow (their own durations), a breath, again.
        std::vector<std::pair<const AnimationClip*, int>> seq;
        std::vector<float> durations;
        float rest = 0.0f;
        if (set && set->texture) {
            const AnimationClip* idle = set->clip("idle");
            if (!idle && !set->clips.empty()) idle = &set->clips.begin()->second;
            const AnimationClip* tele = pose ? set->clip(pose->telegraphClip) : nullptr;
            const AnimationClip* blow = pose ? set->clip(pose->attackClip) : nullptr;
            auto add = [&](const AnimationClip* c) {
                if (!c) return;
                for (int f = 0; f < c->frameCount(); ++f) {
                    seq.push_back({c, f});
                    durations.push_back(c->durations[static_cast<size_t>(f)]);
                }
            };
            if (tele || blow) {
                add(tele);
                add(blow);
                rest = 0.6f;
            } else {
                add(idle);
            }
        }
        const int fi = hitStage_.frame(durations, rest);
        float cy = y + hitStage_.controls(ui, "hitstage", sx, y, sw) + ui.s(8);
        const Rect stage{sx, cy, sw, ui.s(320)};
        Rect win = hb.body;
        Rect sprite{};
        if (set) {
            sprite = {-set->pivot.x * look->scale, -set->pivot.y * look->scale, static_cast<float>(set->frameWidth) * look->scale,
                      static_cast<float>(set->frameHeight) * look->scale};
            win = win.united(sprite);
        }
        for (const raid::HitPart& p : v.parts) win = win.united(p.rect);
        const float big = std::max(win.w, win.h);
        if (pose)
            for (const raid::HitShape& sh : pose->shapes) {
                switch (sh.kind) {
                    case raid::HitShape::Kind::Area: win = win.united(sh.rect); break;
                    case raid::HitShape::Kind::Origin: win = win.united(Rect::fromCenter(sh.at, {40.0f, 40.0f})); break;
                    case raid::HitShape::Kind::Wave: win = win.united(Rect{std::min(sh.at.x, sh.to.x), sh.at.y - 20.0f, std::abs(sh.to.x - sh.at.x), 40.0f}); break;
                    case raid::HitShape::Kind::Ring:  // a crown close to it in the frame; an immense ring drawn cut
                        if (sh.radius <= big * 0.75f) win = win.united(Rect::fromCenter(sh.at, {sh.radius * 2.0f, sh.radius * 2.0f}));
                        break;
                    case raid::HitShape::Kind::Beam: break;  // its start (the origin) is in; the beam drawn cut
                }
            }
        const float margin = std::max(win.w, win.h) * 0.06f;
        win = {win.x - margin, win.y - margin, win.w + 2 * margin, win.h + 2 * margin};
        hitStage_.place(stage, win, ui.s(8));
        hitStage_.input(ui, "hitstage", dt_);
        const float k = hitStage_.pixels();
        auto toScreen = [&](const Rect& wr) { return hitStage_.toScreen(wr); };
        auto at = [&](Vec2 p) { return hitStage_.toScreen(p); };
        // Its body's own rectangles (its box: the fight's when it fights with it, never drawn when it fights by parts).
        auto isBody = [&](const raid::HitPart& p) {
            return p.enemy.empty() && p.rect.x == hb.body.x && p.rect.y == hb.body.y && p.rect.w == hb.body.w && p.rect.h == hb.body.h;
        };
        const bool armour = v.state == "armour";
        bool partsShown = false;  // 2.76.0
        // 2.76.2: a Gigaboss that fights by its parts: its parts in the colour of their role.
        const PartRules& partRules = PartRules::of(g.def->id);
        const bool partsFight = partRules.fromVersion > 0 && partRules.fromVersion <= kSimulationVersion;
        const HitPartsSheet* hp = HitPartsSheet::of(look->animation);
        const AnimationClip* c = fi < static_cast<int>(seq.size()) ? seq[static_cast<size_t>(fi)].first : nullptr;
        const int f = fi < static_cast<int>(seq.size()) ? seq[static_cast<size_t>(fi)].second : 0;
        const std::vector<HitPartPiece>* pieces = hp && set && c ? hp->frame(*set, *c, f) : nullptr;
        const Vec2 pv = set ? set->pivot : Vec2{};
        const float sc = look->scale;
        auto pieceToScreen = [&](Vec2 p) { return hitStage_.toScreen(Vec2{(p.x - pv.x) * sc, (p.y - pv.y) * sc}); };
        if (pieces) hitStage_.parts(ui, *hp, *pieces, pieceToScreen);
        art.panel(stage, ui.s(10), Color{11, 18, 38, 255});
        r.pushClip(stage);
        if (set && set->texture && c && c->frameCount() > 0) {
            const Rect src = set->frameRect(*c, f);
            r.drawTexture(*set->texture, &src, toScreen(sprite), armour ? Color{200, 200, 215, 255} : Color::white());
            // 2.76.0: its hit parts on this very frame (assets/hitparts); the part under the mouse outlined in white.
            if (pieces) {
                drawHitPieces(r, std::max(1.0f, ui.s(1.5f)), *hp, *pieces, partRules, pieceToScreen, partsFight ? 90 : 40, hitStage_.shownPart());
                partsShown = true;
            }
        }
        // 2.75.2: the sprites of its weak points and targets, their feet where the fight sticks them (on the stage's clock).
        for (const raid::HitPart& p : v.parts) {
            if (p.enemy.empty()) continue;
            const EnemyDefinition* d = g_.content.enemy(p.enemy);
            AnimationSetPtr ps = d ? g_.app.resources().animation(d->animation) : nullptr;
            if (!ps || !ps->texture) continue;
            const AnimationClip* ic = ps->clip("idle");
            if (!ic && !ps->clips.empty()) ic = &ps->clips.begin()->second;
            if (!ic || ic->frameCount() <= 0) continue;
            const Rect src = ps->frameRect(*ic, static_cast<int>(hitStage_.clock() * 6.0f) % ic->frameCount());
            const Vec2 feet = p.rect.bottomCenter();
            r.drawTexture(*ps->texture, &src,
                          toScreen({feet.x - ps->pivot.x * d->scale, feet.y - ps->pivot.y * d->scale, static_cast<float>(ps->frameWidth) * d->scale,
                                    static_cast<float>(ps->frameHeight) * d->scale}));
        }
        // The rectangles: what to hit (green), armour (grey), what hurts (red outline), in that order. 2.77.1: a body
        // that fights by its parts has no box drawn (its parts above are what takes and gives the blows).
        bool rolesDrawn[4] = {false, false, false, false};
        for (int pass = 0; pass < 2; ++pass)
            for (const raid::HitPart& p : v.parts) {
                const bool hurt = p.kind == raid::HitPart::Kind::Hurt;
                if ((pass == 0) == hurt) continue;
                if (partsFight && partsShown && isBody(p)) continue;
                const Rect sr = toScreen(p.rect);
                const Color hc = hitColor(p.kind);
                if (!hurt) art.flat(sr, 0.0f, hc.withAlpha(p.kind == raid::HitPart::Kind::Armour ? 120 : 80));
                art.rim(sr, 0.0f, hc, std::max(1.5f, ui.s(hurt ? 2.5f : 2.0f)));
                if (p.kind == raid::HitPart::Kind::Weak) rolesDrawn[static_cast<int>(PartRole::Weak)] = true;
                if (p.kind == raid::HitPart::Kind::Armour) rolesDrawn[static_cast<int>(PartRole::Armour)] = true;
                if (hurt) rolesDrawn[static_cast<int>(PartRole::Hurt)] = true;
            }
        // 2.75.2: what the attack of the pose sends: red what hurts, pink where it leaves from.
        bool sourceShown = false, hurtShown = false;
        if (pose)
            for (const raid::HitShape& sh : pose->shapes) {
                const Color sc2 = sh.hurts ? hitColor(raid::HitPart::Kind::Hurt) : kSource;
                (sh.hurts ? hurtShown : sourceShown) = true;
                const float th = std::max(2.0f, ui.s(3.0f));
                switch (sh.kind) {
                    case raid::HitShape::Kind::Area: {
                        const Rect sr = toScreen(sh.rect);
                        art.flat(sr, 0.0f, sc2.withAlpha(60));
                        art.rim(sr, 0.0f, sc2, th);
                        break;
                    }
                    case raid::HitShape::Kind::Origin:
                        art.dot(at(sh.at), std::max(4.0f, ui.s(8)), Color::white());
                        art.dot(at(sh.at), std::max(3.0f, ui.s(6)), sc2);
                        break;
                    case raid::HitShape::Kind::Ring: art.ring(at(sh.at), sh.radius * k, th, sc2.withAlpha(230)); break;
                    case raid::HitShape::Kind::Beam: art.line(at(sh.at), at(sh.to), std::max(3.0f, ui.s(5.0f)), sc2.withAlpha(230)); break;
                    case raid::HitShape::Kind::Wave:
                        art.line(at(sh.at), at(sh.to), th, sc2);
                        art.dot(at(sh.to), std::max(3.0f, ui.s(6)), sc2);
                        break;
                }
            }
        r.popClip();
        hitStage_.drawFocus(ui);
        // 2.77.1: the tooltip of the part under the mouse (or chosen with Tab / Y): what it does, from its data; the
        // state shown first when it changes the blows (armour, bare).
        if (!hitStage_.shownPart().empty()) {
            std::string context;
            if (v.state != "fight")
                for (const raid::HitPart& p : v.parts)
                    if (isBody(p) && p.kind != raid::HitPart::Kind::Hurt && context.empty()) context = p.label;
            hitStage_.setTip(partTip(partFacts(hitStage_.shownPart(), partRules, *g.def), context));
        }
        cy = stage.bottom() + ui.s(8);
        cy += hitStage_.help(ui, sx, cy, sw);
        hitStage_.layout().boxes.push_back(stage);
        // The legend, as tall as the stage: one entry per role (its colour, its pattern), the parts named, the zones of the
        // pose, the plates; how its fight uses them, whole; each part of its sheet named. It scrolls when it is longer.
        const Rect leg{sx + sw + gap, y, legendW, cy - y};
        hitStage_.layout().boxes.push_back(leg);
        std::vector<HitLegendLine> lines;
        auto plain = [&](const std::string& text, Color swatch) {
            HitLegendLine l;
            l.text = text;
            l.swatch = swatch;
            l.gapBefore = lines.empty() ? 0.0f : 6.0f;
            lines.push_back(l);
        };
        if (partsShown && partsFight) {
            lines = partsLegend(hp, partRules, *g.def, rolesDrawn, false);
            // The zones of its pose and its plates before the sentence of its rule (the last line).
            HitLegendLine how = lines.back();
            lines.pop_back();
            if (hurtShown) plain("Zone rouge : ce que l'attaque de la pose blesse", hitColor(raid::HitPart::Kind::Hurt));
            if (sourceShown) plain("Rose : d'où part l'attaque", kSource);
            if (!v.plates.empty()) plain("Or : plaques du mécanisme collectif", hitColor(raid::HitPart::Kind::Mechanism));
            lines.push_back(how);
        } else {
            struct Entry {
                raid::HitPart::Kind kind;
                const char* text;
            };
            static const Entry kEntries[] = {{raid::HitPart::Kind::Weak, "Vert : à frapper"},
                                             {raid::HitPart::Kind::Armour, "Gris : blindé, ne prend aucun dégât"},
                                             {raid::HitPart::Kind::Hurt, "Rouge : blesse au contact ou attaque"},
                                             {raid::HitPart::Kind::Mechanism, "Or : plaques du mécanisme collectif"}};
            for (const Entry& e : kEntries) {
                bool present = false;
                for (const raid::HitPart& p : v.parts) present = present || p.kind == e.kind;
                if (e.kind == raid::HitPart::Kind::Mechanism) present = !v.plates.empty();
                if (e.kind == raid::HitPart::Kind::Hurt) present = present || hurtShown;
                if (present) plain(e.text, hitColor(e.kind).withAlpha(e.kind == raid::HitPart::Kind::Hurt ? 255 : 200));
            }
            if (sourceShown) plain("Rose : d'où part l'attaque", kSource);
            if (partsShown) {
                HitLegendLine l;
                l.text = "Bleu : ses parties (affichage ; son combat se joue sur sa boîte)";
                l.role = static_cast<int>(PartRole::Normal);
                l.gapBefore = 6.0f;
                lines.push_back(l);
            }
        }
        // Each element of this phase and state, named (whole: the legend scrolls).
        std::vector<std::string> named;
        for (const raid::HitPart& p : v.parts)
            if (std::find(named.begin(), named.end(), p.label) == named.end()) named.push_back(p.label);
        for (size_t i = 0; i < named.size(); ++i) {
            HitLegendLine l;
            l.text = "• " + named[i];
            l.color = kDim;
            l.face = FontFace::Body;
            l.size = 12.5f;
            l.gapBefore = i == 0 ? 8.0f : 2.0f;
            lines.push_back(l);
        }
        drawHitLegend(ui, "hitlegend", leg, lines, &hitStage_.layout());
        hitStage_.layout().body = toScreen(hb.body);  // where its box would be: never drawn when it fights by parts (tests)
        y = cy + ui.s(10);
        // 2.75.2: the attack of the pose, in a sentence.
        if (pose) {
            const auto ls = wrap(ui, "« " + pose->name + " » : " + pose->reach, FontFace::Bold, fz(ui, 14), w - 2 * pad, 2);
            drawLines(ui, ls, {x + pad, y}, fz(ui, 14), ui.s(20), kPeach, FontFace::Bold);
            y += static_cast<float>(ls.size()) * ui.s(20) + ui.s(6);
        }
        // The arena: its plates (gold) and where it stands (red), on a strip measured to the box.
        if (!v.plates.empty() && hb.arena.w > 0.0f && hb.arena.h > 0.0f) {
            const Rect strip{x + pad, y, w - 2 * pad, ui.s(90)};
            art.panel(strip, ui.s(10), Color{14, 20, 44, 255});
            const std::string cap = "Dans l'arène : " + std::to_string(v.plates.size()) + " " + hb.mechanism + " (en or) à tenir ensemble · le gigaboss en rouge";
            fit(ui, cap, {strip.x + ui.s(12), strip.y + ui.s(14)}, fz(ui, 13), strip.w - ui.s(24), kDim, FontFace::Body);
            const Rect area{strip.x + ui.s(12), strip.y + ui.s(28), strip.w - ui.s(24), strip.h - ui.s(36)};
            const float ka = std::min(area.w / hb.arena.w, area.h / hb.arena.h);
            const Vec2 ao{area.center().x - hb.arena.center().x * ka, area.center().y - hb.arena.center().y * ka};
            auto arena = [&](const Rect& wr) { return Rect{ao.x + wr.x * ka, ao.y + wr.y * ka, std::max(ui.s(4), wr.w * ka), std::max(ui.s(4), wr.h * ka)}; };
            art.rim(arena(hb.arena), 0.0f, Color{80, 90, 140, 255}, 1.0f);
            for (const raid::HitPart& p : v.plates) art.flat(arena(p.rect), 0.0f, hitColor(raid::HitPart::Kind::Mechanism));
            const Rect bossAt = arena(Rect::fromBottomCenter(hb.feet, hb.body.size()));
            art.rim(bossAt, 0.0f, hitColor(raid::HitPart::Kind::Hurt), std::max(1.5f, ui.s(2)));
            y += strip.h + ui.s(10);
        }
        // « Frappez ici quand… »
        const auto ls = wrap(ui, v.hitWhen, FontFace::Bold, fz(ui, 14), w - 2 * pad, 3);
        drawLines(ui, ls, {x + pad, y}, fz(ui, 14), ui.s(20), Color{196, 240, 210, 255}, FontFace::Bold);
        y += static_cast<float>(ls.size()) * ui.s(20) + ui.s(6);
        return y - y0;
    }

    static std::string join(const std::vector<std::string>& v) {
        std::string out;
        for (const std::string& s : v) out += (out.empty() ? "" : " · ") + s;
        return out;
    }

    /// Raid 2: the world events asked again (GET /raids, signed in only): another raid's sheets shown or hidden by its answer,
    /// the sheet open kept when it still is.
    void askShown() {
        if (!g_.online.loggedIn()) return;
        g_.online.get("/api/v1/raids", OnlineService::guard(life_, [this](const ApiResult& r) {
                          if (!r.ok) return;
                          const std::set<std::string> now = raids::raidsWithWorldEvent(r.data, nowUtc(r.fromCache ? 0 : skewOf(r.data)));
                          if (now == shown_) return;
                          shown_ = now;
                          const std::string open = ids_.empty() ? wanted_ : ids_[static_cast<size_t>(std::clamp(selected_, 0, static_cast<int>(ids_.size()) - 1))];
                          sheets_ = raid::loadRaidSheets(g_.content, g_.achievementCatalog, g_.cosmetics);
                          raid::keepRaids(sheets_, keptRaids());
                          // The raid listed stays while it has sheets; its event over (no raid named), Asterion's.
                          raid_ = raid::sheetsRaid(sheets_, raid_, open);
                          ids_ = raid::sheetIdsOf(sheets_, raid_);
                          if (ids_.empty()) ids_ = {kTitan};
                          selected_ = 0;
                          for (size_t i = 0; i < ids_.size(); ++i)
                              if (ids_[i] == open) selected_ = static_cast<int>(i);
                          if (ids_.empty() || ids_[static_cast<size_t>(selected_)] != open) {
                              // The sheet open is gone (its event over): the first one, its examples and phases from the start.
                              attacks_.stop();
                              phaseShown_ = 0;
                              phaseT_ = 0.0f;
                          }
                          g_.ui.setFocus("sheets/row" + std::to_string(selected_));
                      }));
    }

    GameServices& g_;
    std::string wanted_;
    int wantedTab_ = 0;
    bool preview_ = false;          // ADMINISTRATION › Raids, captures: every raid's sheets
    std::string pinned_;            // the raid named by the caller (an event of it): its sheets kept
    bool chooser_ = false;          // opened with no raid named: the raids' tabs over the list
    std::string raid_;              // the raid listed (its bosses only)
    std::set<std::string> shown_;   // raid 2: the raids whose sheets are shown (a world event published, not over)
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
    MenuBackground bg_;
    raid::RaidSheets sheets_;
    std::vector<std::string> ids_;
    int selected_ = 0;
    std::map<std::string, int> tabs_;
    float t_ = 0.0f, dt_ = 0.0f;
    AsterionFigure titan_;
    AttackList attacks_;
    std::shared_ptr<const CreatureAtlas> atlas_;
    std::string itemsOf_;
    std::vector<AttackListItem> items_;
    std::string looksOf_;
    std::vector<EnemyDefinition> looks_;
    int phaseShown_ = 0;
    float phaseT_ = 0.0f;
    std::string hitOf_;  // 2.75: the sheet whose diagram is shown, and its phase and state chosen
    int hitView_ = 0;
    std::string hitPose_;  // 2.75.2: the attack whose pose is shown ("" at rest)
    HitStage hitStage_;    // 2.77.1: its pause and frames, zoom and pan, the tooltip of a part
    std::string contentOf_;
    float contentH_ = 0.0f;
    RaidSheetsView view_;
    // 2.77.3: the statistics' tooltip, the heart's titan and its simulation (the clan's real state otherwise).
    gbstats::Tip statsTip_;
    AsterionFigure heartFigure_;
    heartsheet::State heartSim_;
    bool heartSimulated_ = false;
};

}  // namespace

RaidSheetsView raidSheetsView(const Scene* s) {
    const auto* r = dynamic_cast<const RaidSheetsScene*>(s);
    return r ? r->view() : RaidSheetsView{};
}

std::unique_ptr<Scene> makeRaidSheets(GameServices& g, const std::string& sheet, int tab, bool preview) {
    return std::make_unique<RaidSheetsScene>(g, sheet, tab, preview, std::string(), false);
}

std::unique_ptr<Scene> makeRaidSheetsOf(GameServices& g, const std::string& raid) {
    return std::make_unique<RaidSheetsScene>(g, std::string(), 0, false, raid, raid.empty());
}

std::string raidOfEventKnown(GameServices& g, const std::string& eventId) {
    if (eventId.empty()) return {};
    const auto sheet = g.online.cached("/api/v1/raids/events/" + eventId);
    const auto overview = g.online.cached("/api/v1/raids");
    return raids::raidOfEvent(eventId, sheet ? sheet->data : Json(), overview ? overview->data : Json());
}

std::set<std::string> raidSheetsShown(GameServices& g) {
    // The last GET /raids known (this session's, else the cache's: offline too); the local clock (a cached copy's skew is stale).
    const auto c = g.online.cached("/api/v1/raids");
    return c ? raids::raidsWithWorldEvent(c->data, nowUtc(0)) : std::set<std::string>{};
}

}  // namespace cosmic
