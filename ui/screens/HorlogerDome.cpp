// Raid 2 « L'HORLOGER » (docs/HORLOGER.md): LE DÔME, the hub of the raid (see HorlogerDome.h).

#include "ui/screens/HorlogerDome.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "engine/core/Application.h"
#include "engine/core/Scene.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/raid/InnommeRoutine.h"
#include "game/raid/RaidBranch.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/DomeArt.h"
#include "ui/screens/RaidContribScene.h"
#include "ui/screens/RaidMarkArt.h"

namespace cosmic {

namespace horlogerdome {

using namespace raidui;

namespace {

int missionsDone(const raid::DomeWorld& w) {
    int n = 0;
    for (const raid::DomeMission& m : w.missions) n += m.done ? 1 : 0;
    return n;
}
}  // namespace

namespace {
/// The centre's panel: the final route, l'Innommé, its phases in the order the worlds were repaired.
std::vector<std::string> coreLines(const raid::DomeState& d) {
    std::vector<std::string> out;
    const raid::Horloger* h = raid::Horloger::builtin();
    if (!h) return out;
    out.push_back(h->finalDescription);
    const std::string total = std::to_string(d.worlds.size());
    out.push_back(d.finalOpen ? std::string("La Montée : ouverte") : "La Montée : scellée · " + std::to_string(d.fallen) + " / " + total + " gardiens tombés");
    out.push_back(d.innomme == raid::InnommeState::Pushed ? std::string("L'Innommé : repoussé derrière la montre")
                  : d.innomme == raid::InnommeState::Open ? "L'Innommé : ouvert · vie partagée " + std::to_string(d.innommeHealth / 100) + " %"
                                                          : std::string("L'Innommé : scellé"));
    // Its phases: one per world in the order they were repaired (the worlds not repaired yet in the order of the hours).
    std::vector<int> order = d.order;
    for (int k = 0; k < static_cast<int>(d.worlds.size()); ++k)
        if (std::find(order.begin(), order.end(), k) == order.end()) order.push_back(k);
    for (size_t n = 0; n < order.size() && n < 6; ++n) {
        const int k = order[n];
        if (k < 0 || k >= static_cast<int>(d.worlds.size()) || !d.worlds[static_cast<size_t>(k)].world) continue;
        out.push_back("Phase " + std::to_string(n + 1) + " : " + raid::InnommeRoutine::lawName(k) + " (" + d.worlds[static_cast<size_t>(k)].world->name + ")");
    }
    out.push_back("Phase 7 : la dernière seconde (l'Horloger retient la montre)");
    if (d.local) out.push_back("Test local : vous et vos joueurs simulés, rien n'est envoyé");
    else out.push_back("Groupes sur la Montée : " + std::to_string(d.finalGroups) + (d.finalMine ? " · le vôtre y est" : ""));
    return out;
}
}  // namespace

std::vector<std::string> panelLines(const raid::DomeState& d, int k) {
    std::vector<std::string> out;
    if (k == coreIndex(d)) return coreLines(d);
    if (k < 0 || k >= static_cast<int>(d.worlds.size()) || !d.worlds[static_cast<size_t>(k)].world) return out;
    const raid::DomeWorld& w = d.worlds[static_cast<size_t>(k)];
    const raid::HorlogerWorld& hw = *w.world;
    out.push_back("Loi du temps : " + (w.repair >= 100 && !hw.calm.empty() ? hw.calm : hw.law));
    if (!w.open) {
        out.push_back("Fermé : " + w.reason);
        out.push_back("Gardien : " + hw.boss + " — prochaine version");
        return out;
    }
    out.push_back("Réparation : " + std::to_string(w.repair) + " % (" + std::to_string(missionsDone(w)) + " / " + std::to_string(w.missions.size()) + " missions)");
    // Whole lines (one model each: translated as they are drawn, their parts in their places).
    out.push_back(w.boss == raid::BossState::Awake    ? "Gardien : " + hw.boss + " — éveillé · vie partagée " + std::to_string(w.bossHealth / 100) + " %"
                  : w.boss == raid::BossState::Fallen ? "Gardien : " + hw.boss + " — tombé"
                                                      : "Gardien : " + hw.boss + " — endormi (il s'éveille à 100 %)");
    for (const raid::DomeMission& m : w.missions) {
        const std::string name = m.label.substr(0, m.label.find(" (")), weight = std::to_string(m.weight);
        out.push_back(m.done && !m.by.empty() ? "OK · " + name + " (" + weight + " %) — " + m.by
                      : m.done                ? "OK · " + name + " (" + weight + " %)"
                                              : "• " + name + " (" + weight + " %)");
    }
    if (d.local) out.push_back("Test local : vous et vos joueurs simulés, rien n'est envoyé");
    else out.push_back("Groupes dans ce monde : " + std::to_string(w.groups) + (w.mine ? " · le vôtre y est" : ""));
    return out;
}

std::string itemStatus(const raid::DomeState& d, int k) {
    if (k == coreIndex(d)) {
        if (d.innomme == raid::InnommeState::Pushed) return "repoussé";
        if (d.finalOpen) return "ouverte";
        return "scellée · " + std::to_string(d.fallen) + " / " + std::to_string(d.worlds.size());
    }
    if (k < 0 || k >= static_cast<int>(d.worlds.size())) return {};
    const raid::DomeWorld& w = d.worlds[static_cast<size_t>(k)];
    if (!w.open) return "fermé";
    if (w.boss == raid::BossState::Fallen) return "gardien tombé";
    if (w.boss == raid::BossState::Awake) return "gardien éveillé";
    return "réparé à " + std::to_string(w.repair) + " %";
}

namespace {
/// The size of the card's lines (unscaled); the first (the law of time) may take two lines.
constexpr float kLineSize = 15.0f, kLineH = 20.0f, kItemSize = 16.0f, kItemStatus = 14.0f;
}  // namespace

Layout layout(UIContext& ui, const raid::DomeState& d, int selected, float W, float H) {
    Layout l;
    const float pad = ui.s(16);
    l.title = {pad, pad, W * 0.6f - pad, ui.s(34)};
    // 2.142: « Contributions » at the title's right (the title keeps the rest, never under it).
    const float cw = std::min(textW(ui, "Contributions", 16.0f, FontFace::Bold) + ui.s(36), l.title.w * 0.4f);
    l.contrib = {l.title.right() - cw, l.title.y, cw, l.title.h};
    l.title.w = std::max(0.0f, l.title.w - cw - ui.s(12));
    l.note = {pad, l.title.bottom() + ui.s(2), W * 0.6f - pad, ui.s(20)};
    l.keys = {pad, H - pad - ui.s(22), W - pad * 2, ui.s(22)};
    // The stage (the maquette's 888 × 740 units): the left part of the screen, under the title, over the keys.
    const Rect area{pad, l.note.bottom() + ui.s(10), W * 0.58f - pad, l.keys.y - ui.s(10) - (l.note.bottom() + ui.s(10))};
    const float k = std::max(0.05f, std::min(area.w / domeart::kStageW, area.h / domeart::kStageH));
    l.unit = k;
    l.stage = {area.center().x - domeart::kStageW * k * 0.5f, area.center().y - domeart::kStageH * k * 0.5f, domeart::kStageW * k, domeart::kStageH * k};
    auto at = [&](Vec2 u) { return Vec2{l.stage.x + u.x * k, l.stage.y + u.y * k}; };
    l.centre = at({domeart::kCentreX, domeart::kCentreY});
    l.radius = domeart::kDialR * k;
    const float one = std::max(0.01f, ui.s(1.0f));
    l.plateTitle = domeart::kPlateTitle * k / one;
    l.plateSub = domeart::kPlateSub * k / one;
    // A label: as wide as its two lines measured in the language shown (its dot and margins), never past `maxW`.
    const float plateH = domeart::kPlateH * k, edge = 6.0f * k;
    auto plateW = [&](const std::string& title, const std::string& sub, float maxW) {
        const float w = std::max(textW(ui, title, l.plateTitle, FontFace::Bold), textW(ui, sub, l.plateSub)) + 34.0f * k;
        return std::max(0.0f, std::min(std::ceil(w), maxW));
    };
    for (const raid::DomeWorld& w : d.worlds) {
        const int hour = w.world ? w.world->hour : 12;
        const Vec2 p = at(domeart::portalAt(hour));
        const float half = domeart::kPortalRing * k;
        l.nodes.push_back({p.x - half, p.y - half, half * 2.0f, half * 2.0f});
        const domeart::Anchor a = domeart::labelAt(hour);
        const Vec2 ap = at(a.at);
        const float maxW = a.side > 0   ? l.stage.right() - edge - ap.x
                           : a.side < 0 ? ap.x - (l.stage.x + edge)
                                        : std::min(300.0f * k, 2.0f * std::min(ap.x - (l.stage.x + edge), l.stage.right() - edge - ap.x));
        const float pw = plateW(w.world ? w.world->name : std::string("?"), domeart::worldSub(w), maxW);
        const float x0 = a.side > 0 ? ap.x : a.side < 0 ? ap.x - pw : ap.x - pw * 0.5f;
        l.labels.push_back({x0, ap.y - plateH * 0.5f, pw, plateH});
    }
    // The centre: la Montée and l'Innommé, its label at its foot (inside it).
    const Vec2 c0 = at({domeart::kCoreX0, domeart::kCoreY0}), c1 = at({domeart::kCoreX1, domeart::kCoreY1});
    l.core = {c0.x, c0.y, c1.x - c0.x, c1.y - c0.y};
    if (const raid::Horloger* h = raid::Horloger::builtin()) {
        const float cw = plateW(h->finalName, domeart::coreSub(d), l.core.w - 2.0f * edge);
        l.coreLabel = {l.core.center().x - cw * 0.5f, at({0.0f, domeart::kCoreLabelY}).y - plateH * 0.5f, cw, plateH};
    }
    // The panel, at the right: the list of the worlds and la Montée, then the card of the one chosen.
    l.panel = {W * 0.6f, l.title.y, W - pad - W * 0.6f, l.keys.y - ui.s(10) - l.title.y};
    const float ip = ui.s(16), itemH = ui.s(34), itemGap = ui.s(5);
    float y = l.panel.y + ip;
    for (size_t i = 0; i <= d.worlds.size(); ++i) {
        l.items.push_back({l.panel.x + ip, y, l.panel.w - ip * 2, itemH});
        y += itemH + itemGap;
    }
    y += ui.s(7);
    l.detail = {l.panel.x + ip, y, l.panel.w - ip * 2, std::max(0.0f, l.panel.bottom() - ip - y)};
    const float dp = ui.s(14), bh = ui.s(48), gap = ui.s(10);
    l.back = {l.detail.x + dp, l.detail.bottom() - dp - bh, (l.detail.w - dp * 2 - gap) * 0.35f, bh};
    l.enter = {l.back.right() + gap, l.back.y, l.detail.right() - dp - (l.back.right() + gap), bh};
    // The centre in the local test: the administrators' button over the two others.
    if (selected == coreIndex(d) && d.local) l.admin = {l.detail.x + dp, l.back.y - gap - bh, l.detail.w - dp * 2, bh};
    const float bottom = l.admin.w > 0.0f ? l.admin.y : l.back.y;
    y = l.detail.y + dp + ui.s(32);  // under its title
    const std::vector<std::string> lines = panelLines(d, selected);
    const float rowW = l.detail.w - dp * 2;
    for (size_t i = 0; i < lines.size(); ++i) {
        // The law of time on two lines when it needs them; the repair's line has its gauge under it.
        float h = ui.s(24);
        if (i == 0) h = ui.s(kLineH) * static_cast<float>(std::max<size_t>(1, wrap(ui, lines[0], FontFace::Body, kLineSize, rowW, 2).size())) + ui.s(4);
        else if (i == 1 && selected >= 0 && selected < static_cast<int>(d.worlds.size()) && d.worlds[static_cast<size_t>(selected)].open) h = ui.s(24) + ui.s(14);
        if (y + h > bottom - ui.s(8)) break;
        l.rows.push_back({l.detail.x + dp, y, rowW, h});
        y += h + ui.s(4);
    }
    return l;
}

}  // namespace horlogerdome

namespace {

using namespace raidui;
using horlogerdome::kItemSize, horlogerdome::kItemStatus, horlogerdome::kLineH, horlogerdome::kLineSize;

class HorlogerDomeScene : public Scene {
public:
    HorlogerDomeScene(GameServices& g, HorlogerDomeSetup s) : g_(g), setup_(std::move(s)) {}

    void onEnter() override {
        refresh();
        // 2.134: once the six guardians fell, the Dôme opens on its centre (the final route to climb).
        g_.ui.setFocus(state_.finalOpen && state_.innomme == raid::InnommeState::Open ? "dome/core" : "dome/world0");
        if (state_.finalOpen && state_.innomme == raid::InnommeState::Open) selected_ = horlogerdome::coreIndex(state_);
    }
    void onResume() override { refresh(); }

    void update(float dt) override {
        clock_ += dt;
        stage_.update(dt, state_);
        if (!setup_.eventId.empty() && clock_ >= nextFetch_) fetch();
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        const float W = ui.screenW(), H = ui.screenH();
        ui.inputEnabled = g_.app.topScene() == this && !leaving_;
        ui.pushId("dome");
        if (local_) state_ = raid::localDome(*horloger_, raid::localMasks());
        selected_ = std::clamp(selected_, 0, horlogerdome::coreIndex(state_));  // the worlds, then the centre
        const horlogerdome::Layout l = horlogerdome::layout(ui, state_, selected_, W, H);
        fit(ui, "L'HORLOGER · LE DÔME", {l.title.x, l.title.center().y}, 28, l.title.w, kGold, FontFace::Bold);
        {
            // 2.142: every boss of the raid, every group of the clan, each player's numbers (ui/screens/RaidContribScene).
            UIContext::ButtonStyle cs;
            cs.fontSize = ui.fitFont("Contributions", FontFace::Bold, 16, l.contrib.w - ui.s(16));
            if (ui.button("contrib", l.contrib, "Contributions", cs)) {
                RaidContribSetup c;
                c.eventId = setup_.eventId;
                c.raid = "horloger";
                g_.app.pushScene(makeRaidContributions(g_, c));
            }
        }
        fit(ui, note(), {l.note.x, l.note.center().y}, 14, l.note.w, kDim);
        pickOnDial(l);
        stage_.draw(ui, g_.app.resources(), l, state_, selected_, clock_);
        drawPanel(l);
        fit(ui, "Flèches ou stick : choisir un monde ou le centre · Entrée / A : entrer · Échap / B : retour", l.keys.center(), 14, l.keys.w, kDim, FontFace::Body,
            Align::Center);
        ui.popId();
        ui.end();
        if (ui.inputEnabled && ui.backPressed()) leave();
    }

private:
    std::string note() const {
        if (local_) return "Test des administrateurs · local, rien n'est envoyé · le raid dure " + std::to_string(horloger_->minutes / 60) + " h";
        if (!error_.empty()) return error_;
        return "Le centre de l'Échappement : six mondes comme les heures d'un cadran";
    }

    void refresh() {
        local_ = setup_.eventId.empty();
        horloger_ = raid::Horloger::builtin();
        static const raid::Horloger kEmpty;
        if (!horloger_) horloger_ = &kEmpty;
        if (local_) state_ = raid::localDome(*horloger_, raid::localMasks());
        else fetch();
    }

    void fetch() {
        nextFetch_ = clock_ + 10.0f;
        g_.online.get("/api/v1/raids/events/" + setup_.eventId + "/horloger", OnlineService::guard(life_, [this](const ApiResult& r) {
                          if (!r.ok) {
                              error_ = r.message.empty() ? std::string("Le Dôme est injoignable pour l'instant.") : r.message;
                              return;
                          }
                          error_.clear();
                          state_ = raid::domeFromServer(*horloger_, r.data);
                      }),
                      false);
    }

    /// Chosen on the dial: pointed at (the mouse) or reached (arrows, stick); its activation (Entrée, A, a click) chooses it
    /// and, from the keyboard or a gamepad, goes on to « Entrer » (a second press enters).
    void choose(int k) {
        selected_ = k;
        if (!g_.ui.usingPointer()) g_.ui.setFocus("enter");
    }

    void pickOnDial(const horlogerdome::Layout& l) {
        UIContext& ui = g_.ui;
        bool hover = false;
        if (ui.hotspot("core", l.core.expanded(ui.s(4)), &hover)) choose(horlogerdome::coreIndex(state_));
        else if (hover || ui.focused("core")) selected_ = horlogerdome::coreIndex(state_);
        for (size_t k = 0; k < state_.worlds.size() && k < l.nodes.size(); ++k) {
            const std::string id = "world" + std::to_string(k);
            hover = false;
            if (ui.hotspot(id, l.nodes[k], &hover)) choose(static_cast<int>(k));
            else if (hover || ui.focused(id)) selected_ = static_cast<int>(k);
        }
    }

    /// The list of the worlds and la Montée (each its dot, its name, its short state): chosen by a click or by the
    /// keyboard and the gamepad (never by the mouse passing over it, on its way to « Entrer »).
    void drawItems(const horlogerdome::Layout& l) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        ResourceManager& res = g_.app.resources();
        const int core = horlogerdome::coreIndex(state_);
        for (size_t i = 0; i < l.items.size(); ++i) {
            const int k = static_cast<int>(i);
            const Rect& box = l.items[i];
            const std::string id = "item" + std::to_string(i);
            bool hover = false;
            if (ui.hotspot(id, box, &hover)) choose(k);
            else if (ui.focused(id) && !ui.usingPointer()) selected_ = k;
            const bool sel = selected_ == k, focus = ui.focused(id);
            const raid::DomeWorld* w = k < core ? &state_.worlds[i] : nullptr;
            const Color color = w && w->world ? w->world->color : Color{180, 140, 255, 255};
            stage_.card(r, res, box, ui.s(10), sel ? color : focus || hover ? kGold.withAlpha(200) : Color{36, 48, 77, 255}, sel || focus);
            if (sel) {
                // The one chosen: its glass lit by its colour (inside its line only).
                r.pushClip(box);
                r.drawGlow(box.center(), box.w * 0.45f, color.withAlpha(30), BlendMode::Additive);
                r.popClip();
            }
            stage_.dot(r, res, {box.x + ui.s(17), box.center().y}, ui.s(10), color);
            const std::string name = w ? (w->world ? w->world->name : std::string("?")) : horloger_->finalName;
            const std::string status = horlogerdome::itemStatus(state_, k);
            // The state at the right (measured: never more than half the line), the name in what remains.
            const float right = box.right() - ui.s(12);
            const float sw = std::min(textW(ui, status, kItemStatus), (box.w - ui.s(40)) * 0.5f);
            fit(ui, status, {right, box.center().y}, kItemStatus, sw, Color{184, 194, 218, 255}, FontFace::Body, Align::Right);
            const float nx = box.x + ui.s(30);
            fit(ui, name, {nx, box.center().y}, kItemSize, right - sw - ui.s(10) - nx, Color{238, 241, 248, 255}, FontFace::Bold);
        }
    }

    void drawPanel(const horlogerdome::Layout& l) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        ResourceManager& res = g_.app.resources();
        stage_.card(r, res, l.panel, ui.s(16), kBorder, false);
        if (state_.worlds.empty()) {
            fit(ui, "Le catalogue du raid est illisible.", l.panel.center(), 16, l.panel.w - ui.s(32), kDim, FontFace::Body, Align::Center);
            return;
        }
        drawItems(l);
        const bool coreSel = selected_ == horlogerdome::coreIndex(state_);
        const raid::DomeWorld* w = coreSel ? nullptr : &state_.worlds[static_cast<size_t>(selected_)];
        const Color color = w && w->world ? w->world->color : Color{180, 140, 255, 255};
        stage_.card(r, res, l.detail, ui.s(12), color, false);
        const float dp = ui.s(14);
        const std::string title = w ? (w->world ? w->world->name : std::string()) : horloger_->finalName;
        fit(ui, title, {l.detail.x + dp, l.detail.y + dp + ui.s(12)}, 21, l.detail.w - dp * 2, Color{243, 245, 251, 255}, FontFace::Bold);
        if (coreSel) drawCore(l);
        else drawWorld(l, *w);
    }

    /// The card's first line: the law of time (or the route's description), on two lines when it needs them.
    void drawFirst(const Rect& row, const std::string& line) {
        UIContext& ui = g_.ui;
        const std::vector<std::string> wrapped = wrap(ui, line, FontFace::Body, kLineSize, row.w, 2);
        drawLines(ui, wrapped, {row.x, row.y}, kLineSize, ui.s(kLineH), kSky);
    }

    void drawWorld(const horlogerdome::Layout& l, const raid::DomeWorld& w) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        const std::vector<std::string> lines = horlogerdome::panelLines(state_, selected_);
        for (size_t i = 0; i < l.rows.size() && i < lines.size(); ++i) {
            const Rect& row = l.rows[i];
            if (i == 0) {
                drawFirst(row, lines[0]);
                continue;
            }
            const bool missionRow = w.open && i >= 3 && i < 3 + w.missions.size();
            const bool done = missionRow && w.missions[i - 3].done;
            const Color c = missionRow ? (done ? kGreen : kText) : (i == 2 && w.boss == raid::BossState::Awake ? kOrange : kText);
            fit(ui, lines[i], {row.x, row.y + ui.s(11)}, missionRow ? 14 : 15, row.w, c, i == 1 ? FontFace::Bold : FontFace::Body);
            if (i == 1 && w.open) {
                const Color fill = w.repair >= 100 ? kGreen : (w.world ? w.world->color : kGold);
                markart::bar(r, g_.app.resources(), {row.x, row.y + ui.s(24), row.w, ui.s(9)}, 0.0f, static_cast<float>(w.repair) / 100.0f, fill);
            }
        }
        UIContext::ButtonStyle bs;
        bs.fontSize = ui.fitFont("Retour", FontFace::Bold, 18, l.back.w - ui.s(16));
        if (ui.button("back", l.back, "Retour", bs)) leave();
        UIContext::ButtonStyle es;
        es.primary = true;
        es.enabled = w.open && !joining_;
        const std::string label = w.open ? (joining_ ? std::string("Connexion…") : std::string("Entrer dans le monde")) : std::string("Monde fermé");
        es.fontSize = ui.fitFont(label, FontFace::Bold, 18, l.enter.w - ui.s(16));
        if (ui.button("enter", l.enter, label, es) && w.open) enter(w);
    }

    /// The centre's card: the final route, l'Innommé and its phases; « Gravir la Montée » once the six guardians fell.
    void drawCore(const horlogerdome::Layout& l) {
        UIContext& ui = g_.ui;
        const std::vector<std::string> lines = horlogerdome::panelLines(state_, horlogerdome::coreIndex(state_));
        for (size_t i = 0; i < l.rows.size() && i < lines.size(); ++i) {
            const Rect& row = l.rows[i];
            if (i == 0) {
                drawFirst(row, lines[0]);
                continue;
            }
            const Color c = i == 1   ? (state_.finalOpen ? kGreen : kDim)
                            : i == 2 ? (state_.innomme == raid::InnommeState::Pushed ? kGreen : state_.innomme == raid::InnommeState::Open ? kOrange : kDim)
                                     : kText;
            fit(ui, lines[i], {row.x, row.y + ui.s(11)}, i >= 3 ? 14 : 15, row.w, c, i == 1 || i == 2 ? FontFace::Bold : FontFace::Body);
        }
        if (l.admin.w > 0.0f) {
            // The administrators' test state (never online): the six guardians fallen, the final route open in the test.
            UIContext::ButtonStyle as;
            as.enabled = !raid::localSixFallen();
            const std::string label = as.enabled ? std::string("Marquer les six gardiens tombés (test)") : std::string("Six gardiens tombés (test)");
            as.fontSize = ui.fitFont(label, FontFace::Bold, 16, l.admin.w - ui.s(16));
            if (ui.button("six", l.admin, label, as) && as.enabled) {
                raid::markSixFallen(*horloger_);
                state_ = raid::localDome(*horloger_, raid::localMasks());
            }
        }
        UIContext::ButtonStyle bs;
        bs.fontSize = ui.fitFont("Retour", FontFace::Bold, 18, l.back.w - ui.s(16));
        if (ui.button("back", l.back, "Retour", bs)) leave();
        UIContext::ButtonStyle es;
        es.primary = true;
        const bool pushed = state_.innomme == raid::InnommeState::Pushed;
        // The local test may climb again once it is pushed back (online: once for the raid).
        es.enabled = state_.finalOpen && (!pushed || local_) && !joining_;
        const std::string label = pushed && local_ ? std::string("Regravir la Montée (test)")
                                  : pushed           ? std::string("L'Innommé est repoussé")
                                  : !state_.finalOpen ? std::string("Scellée")
                                  : joining_          ? std::string("Connexion…")
                                                      : std::string("Gravir la Montée");
        es.fontSize = ui.fitFont(label, FontFace::Bold, 18, l.enter.w - ui.s(16));
        if (ui.button("enter", l.enter, label, es) && es.enabled) enterFinal();
    }

    void enterFinal() {
        if (local_) {
            raid::localMasks().erase(raid::kInnommePart);  // climbed again: l'Innommé stands anew in the test
            RaidTestSetup t = setup_.test;
            t.branch = raid::kInnommePart;
            t.zone = 1;
            g_.app.pushScene(makeRaidTest(g_, t));
            return;
        }
        joining_ = true;
        g_.online.send("POST", "/api/v1/raids/events/" + setup_.eventId + "/horloger/worlds/" + std::string(raid::kInnommePart) + "/join", Json::object(),
                       OnlineService::guard(life_, [this](const ApiResult& r) {
                           joining_ = false;
                           if (!r.ok) {
                               error_ = r.message;
                               return;
                           }
                           RaidEntry e;
                           e.eventId = setup_.eventId;
                           readRaidEntry(e, r.data);
                           leaving_ = true;
                           g_.app.switchScene(makeRaidGame(g_, e), 0.3f);
                       }));
    }

    void enter(const raid::DomeWorld& w) {
        if (!w.world) return;
        if (local_) {
            RaidTestSetup t = setup_.test;
            t.branch = w.world->part;
            t.zone = 1;
            // Le Cadran Central: each entry deals the rules of its rooms again (a seed of its own, never the generator's order).
            static uint32_t entries = 0;
            if (t.ruleSeed == 0) t.ruleSeed = ++entries * 2654435761u | 1u;
            g_.app.pushScene(makeRaidTest(g_, t));
            return;
        }
        joining_ = true;
        g_.online.send("POST", "/api/v1/raids/events/" + setup_.eventId + "/horloger/worlds/" + w.world->part + "/join", Json::object(),
                       OnlineService::guard(life_, [this](const ApiResult& r) {
                           joining_ = false;
                           if (!r.ok) {
                               error_ = r.message;
                               return;
                           }
                           RaidEntry e;
                           e.eventId = setup_.eventId;
                           readRaidEntry(e, r.data);
                           leaving_ = true;
                           g_.app.switchScene(makeRaidGame(g_, e), 0.3f);
                       }));
    }

    void leave() {
        if (leaving_) return;
        leaving_ = true;
        g_.app.popScene();
    }

    GameServices& g_;
    HorlogerDomeSetup setup_;
    domeart::DomeStage stage_;
    const raid::Horloger* horloger_ = nullptr;
    raid::DomeState state_;
    bool local_ = true;
    int selected_ = 0;
    float clock_ = 0.0f, nextFetch_ = 0.0f;
    bool joining_ = false, leaving_ = false;
    std::string error_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
};

}  // namespace

std::unique_ptr<Scene> makeHorlogerDome(GameServices& g, HorlogerDomeSetup setup) { return std::make_unique<HorlogerDomeScene>(g, std::move(setup)); }

std::unique_ptr<Scene> makeRaidHub(GameServices& g, const std::string& hub, RaidTestSetup test) {
    if (hub != "dome") return nullptr;
    HorlogerDomeSetup s;
    s.test = std::move(test);
    return makeHorlogerDome(g, std::move(s));
}

}  // namespace cosmic
