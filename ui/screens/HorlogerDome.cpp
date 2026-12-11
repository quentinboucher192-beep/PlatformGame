// Raid 2 « L'HORLOGER » (docs/HORLOGER.md): LE DÔME, the hub of the raid (see HorlogerDome.h).

#include "ui/screens/HorlogerDome.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "engine/core/Application.h"
#include "engine/core/Scene.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/raid/InnommeRoutine.h"
#include "game/raid/RaidBranch.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/MenuBackground.h"

namespace cosmic {

namespace horlogerdome {

using namespace raidui;

namespace {
constexpr float kPi = 3.14159265f;

std::string worldLine(const raid::DomeWorld& w) {
    if (!w.open) return "fermé · prochaine étape";
    return "réparé à " + std::to_string(w.repair) + " % · boss " + raid::bossStateText(w.boss);
}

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

Layout layout(UIContext& ui, const raid::DomeState& d, int selected, float W, float H) {
    Layout l;
    const float pad = ui.s(16);
    l.title = {pad, pad, W * 0.6f - pad, ui.s(34)};
    l.note = {pad, l.title.bottom() + ui.s(2), W * 0.6f - pad, ui.s(20)};
    l.keys = {pad, H - pad - ui.s(22), W - pad * 2, ui.s(22)};
    // The dial: the left part of the screen, under the title, over the keys.
    const Rect area{pad, l.note.bottom() + ui.s(10), W * 0.58f - pad, l.keys.y - ui.s(10) - (l.note.bottom() + ui.s(10))};
    const float labelH = ui.s(40);
    // The radius: each node's picture (0,34 R wide, 16:9) and its label inside the area.
    float R = std::min(area.w / 2.0f / 1.2f, (area.h / 2.0f - labelH - ui.s(6)) / 1.1f);
    R = std::max(R, ui.s(60));
    l.radius = R;
    l.centre = area.center();
    const float nw = 0.34f * R, nh = nw * 9.0f / 16.0f;
    const float lw = std::min(0.62f * R * 1.0f, area.w * 0.3f);
    for (const raid::DomeWorld& w : d.worlds) {
        const int hour = w.world ? w.world->hour : 12;
        const float a = static_cast<float>(hour) / 12.0f * 2.0f * kPi - kPi * 0.5f;
        const Vec2 c{l.centre.x + std::cos(a) * R, l.centre.y + std::sin(a) * R};
        l.nodes.push_back({c.x - nw * 0.5f, c.y - nh * 0.5f, nw, nh});
        Rect lab{c.x - lw * 0.5f, c.y + nh * 0.5f + ui.s(4), lw, labelH};
        lab.x = std::clamp(lab.x, area.x, area.right() - lab.w);
        l.labels.push_back(lab);
    }
    // The centre: the final route and l'Innommé (narrower than the labels beside it).
    const float cw = std::min(1.0f * R, 2.0f * (0.87f * R - lw * 0.5f) - ui.s(12));
    l.core = {l.centre.x - cw * 0.5f, l.centre.y - 0.28f * R, cw, 0.56f * R};
    // The panel of the world chosen, at the right.
    l.panel = {W * 0.6f, l.title.y, W - pad - W * 0.6f, l.keys.y - ui.s(10) - l.title.y};
    const float bh = ui.s(48), gap = ui.s(10), ip = ui.s(16);
    l.back = {l.panel.x + ip, l.panel.bottom() - ip - bh, (l.panel.w - ip * 2 - gap) * 0.35f, bh};
    l.enter = {l.back.right() + gap, l.back.y, l.panel.right() - ip - (l.back.right() + gap), bh};
    // The centre in the local test: the administrators' button over the two others.
    if (selected == coreIndex(d) && d.local) l.admin = {l.panel.x + ip, l.back.y - gap - bh, l.panel.w - ip * 2, bh};
    const float bottom = l.admin.w > 0.0f ? l.admin.y : l.back.y;
    float y = l.panel.y + ip + ui.s(40);  // under its title
    const std::vector<std::string> lines = panelLines(d, selected);
    const float rowH = ui.s(24);
    for (size_t i = 0; i < lines.size(); ++i) {
        // The repair's line has its gauge under it.
        const float h = i == 1 && selected >= 0 && selected < static_cast<int>(d.worlds.size()) && d.worlds[static_cast<size_t>(selected)].open ? rowH + ui.s(14) : rowH;
        if (y + h > bottom - ui.s(8)) break;
        l.rows.push_back({l.panel.x + ip, y, l.panel.w - ip * 2, h});
        y += h + ui.s(4);
    }
    return l;
}

}  // namespace horlogerdome

namespace {

using namespace raidui;

class HorlogerDomeScene : public Scene {
public:
    HorlogerDomeScene(GameServices& g, HorlogerDomeSetup s) : g_(g), setup_(std::move(s)) {}

    void onEnter() override {
        bg_.init(g_);
        refresh();
        // 2.134: once the six guardians fell, the Dôme opens on its centre (the final route to climb).
        g_.ui.setFocus(state_.finalOpen && state_.innomme == raid::InnommeState::Open ? "dome/core" : "dome/world0");
    }
    void onResume() override { refresh(); }

    void update(float dt) override {
        bg_.update(dt);
        clock_ += dt;
        if (!setup_.eventId.empty() && clock_ >= nextFetch_) fetch();
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        bg_.render(g_, 0.5f);
        Renderer& r = ui.r();
        const float W = ui.screenW(), H = ui.screenH();
        r.fillRect({0, 0, W, H}, Color{6, 8, 22, 170});
        ui.inputEnabled = g_.app.topScene() == this && !leaving_;
        ui.pushId("dome");
        if (local_) state_ = raid::localDome(*horloger_, raid::localMasks());
        selected_ = std::clamp(selected_, 0, horlogerdome::coreIndex(state_));  // the worlds, then the centre
        const horlogerdome::Layout l = horlogerdome::layout(ui, state_, selected_, W, H);
        fit(ui, "L'HORLOGER · LE DÔME", {l.title.x, l.title.center().y}, 28, l.title.w, kGold, FontFace::Bold);
        fit(ui, note(), {l.note.x, l.note.center().y}, 14, l.note.w, kDim);
        drawDial(l);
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

    void drawDial(const horlogerdome::Layout& l) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        // The dial: a ghost of a dial, its ring, its twelve hours.
        if (auto tex = g_.app.resources().texture("stories/horloger/cadran_fantome.png"))
            r.drawTexture(*tex, nullptr, {l.centre.x - l.radius * 1.15f, l.centre.y - l.radius * 1.15f, l.radius * 2.3f, l.radius * 2.3f}, Color{255, 255, 255, 70});
        r.drawRing(l.centre, l.radius, std::max(1.0f, ui.s(2)), Color{255, 210, 122, 120});
        for (int h = 1; h <= 12; ++h) {
            const float a = static_cast<float>(h) / 12.0f * 2.0f * 3.14159265f - 3.14159265f * 0.5f;
            const Vec2 o{std::cos(a), std::sin(a)};
            r.drawLine(l.centre + o * (l.radius * 0.92f), l.centre + o * (l.radius * 1.0f), Color{255, 210, 122, 150}, std::max(1.0f, ui.s(2)));
        }
        // The centre: the final route and l'Innommé, sealed until the six guardians fell (chosen as a world is).
        {
            bool hover = false;
            if (ui.hotspot("core", l.core.expanded(ui.s(4)), &hover)) selected_ = horlogerdome::coreIndex(state_);
            if (hover || ui.focused("core")) selected_ = horlogerdome::coreIndex(state_);
        }
        const bool coreSel = selected_ == horlogerdome::coreIndex(state_);
        r.fillRoundedRect(l.core, ui.s(12), Color{14, 18, 40, 230});
        r.drawRoundedRect(l.core, ui.s(12), coreSel ? kGold : state_.finalOpen ? kGreen : Color{150, 120, 255, 200}, std::max(1.0f, ui.s(coreSel ? 3.0f : 1.5f)));
        {
            const float iw = l.core.w - ui.s(16);
            const float lh = l.core.h / 4.0f;
            float y = l.core.y + lh * 0.5f;
            fit(ui, horloger_->finalName, {l.core.center().x, y}, 15, iw, kGold, FontFace::Bold, Align::Center);
            y += lh;
            fit(ui, state_.finalOpen ? std::string("ouverte") : "scellée · " + std::to_string(state_.fallen) + " / " + std::to_string(state_.worlds.size()) + " gardiens tombés",
                {l.core.center().x, y}, 13, iw, kDim, FontFace::Body, Align::Center);
            y += lh;
            fit(ui, horloger_->innommeName, {l.core.center().x, y}, 15, iw, Color{200, 160, 255, 255}, FontFace::Bold, Align::Center);
            y += lh;
            fit(ui, raid::innommeStateText(state_.innomme), {l.core.center().x, y}, 13, iw,
                state_.innomme == raid::InnommeState::Pushed ? kGreen : state_.innomme == raid::InnommeState::Open ? kOrange : kDim, FontFace::Body, Align::Center);
        }
        for (size_t k = 0; k < state_.worlds.size() && k < l.nodes.size(); ++k) {
            const raid::DomeWorld& w = state_.worlds[k];
            const Rect& n = l.nodes[k];
            const std::string id = "world" + std::to_string(k);
            bool hover = false;
            if (ui.hotspot(id, n.expanded(ui.s(4)), &hover)) selected_ = static_cast<int>(k);
            if (hover || ui.focused(id)) selected_ = static_cast<int>(k);
            const bool sel = selected_ == static_cast<int>(k);
            const Color c = w.world ? w.world->color : kGold;
            if (auto tex = g_.app.resources().texture("stories/horloger/monde_" + (w.world ? w.world->dir : std::string()) + ".png"))
                r.drawTexture(*tex, nullptr, n, w.open ? Color::white() : Color{120, 120, 140, 255});
            else r.fillRect(n, c.withAlpha(120));
            if (!w.open) r.fillRect(n, Color{8, 10, 24, 140});
            r.drawRoundedRect(n.expanded(ui.s(2)), ui.s(6), sel ? kGold : c.withAlpha(200), std::max(1.0f, ui.s(sel ? 3.0f : 1.5f)));
            // Its repair as an arc around the picture's corner: a gauge under it.
            if (w.open) {
                const Rect bar{n.x, n.bottom() - ui.s(5), n.w, ui.s(5)};
                r.fillRect(bar, Color{10, 12, 26, 220});
                r.fillRect({bar.x, bar.y, bar.w * static_cast<float>(w.repair) / 100.0f, bar.h}, w.repair >= 100 ? kGreen : kGold);
            }
            const Rect& lab = l.labels[k];
            fit(ui, w.world ? w.world->name : std::string("?"), {lab.center().x, lab.y + ui.s(10)}, 15, lab.w, sel ? kGold : kText, FontFace::Bold, Align::Center);
            fit(ui, horlogerdome::worldLine(w), {lab.center().x, lab.y + ui.s(30)}, 12, lab.w,
                !w.open ? kDim : w.boss == raid::BossState::Fallen ? kGreen : w.boss == raid::BossState::Awake ? kOrange : kDim, FontFace::Body, Align::Center);
        }
    }

    void drawPanel(const horlogerdome::Layout& l) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        r.fillRoundedRect(l.panel, ui.s(16), kPanel);
        r.drawRoundedRect(l.panel, ui.s(16), kBorder, std::max(1.0f, ui.s(1.2f)));
        if (state_.worlds.empty()) {
            fit(ui, "Le catalogue du raid est illisible.", l.panel.center(), 16, l.panel.w - ui.s(32), kDim, FontFace::Body, Align::Center);
            return;
        }
        if (selected_ == horlogerdome::coreIndex(state_)) {
            drawCore(l);
            return;
        }
        const raid::DomeWorld& w = state_.worlds[static_cast<size_t>(selected_)];
        const float ip = ui.s(16);
        fit(ui, w.world ? w.world->name : std::string(), {l.panel.x + ip, l.panel.y + ip + ui.s(16)}, 24, l.panel.w - ip * 2,
            w.world ? w.world->color : kGold, FontFace::Bold);
        const std::vector<std::string> lines = horlogerdome::panelLines(state_, selected_);
        for (size_t i = 0; i < l.rows.size() && i < lines.size(); ++i) {
            const Rect& row = l.rows[i];
            const bool missionRow = w.open && i >= 3 && i < 3 + w.missions.size();
            const bool done = missionRow && w.missions[i - 3].done;
            const Color c = i == 0 ? kSky : missionRow ? (done ? kGreen : kText) : (i == 2 && w.boss == raid::BossState::Awake ? kOrange : kText);
            fit(ui, lines[i], {row.x, row.y + ui.s(11)}, missionRow ? 14 : 15, row.w, c, i == 1 ? FontFace::Bold : FontFace::Body);
            if (i == 1 && w.open) {
                const Rect bar{row.x, row.y + ui.s(24), row.w, ui.s(9)};
                r.fillRoundedRect(bar, ui.s(4), Color{10, 12, 26, 230});
                r.fillRoundedRect({bar.x, bar.y, bar.w * static_cast<float>(w.repair) / 100.0f, bar.h}, ui.s(4), w.repair >= 100 ? kGreen : kGold);
            }
        }
        if (l.rows.size() < lines.size()) {
            // What did not fit, counted on the last row drawn (never over the buttons).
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

    /// The centre's panel: the final route, l'Innommé and its phases; « Gravir la Montée » once the six guardians fell.
    void drawCore(const horlogerdome::Layout& l) {
        UIContext& ui = g_.ui;
        const float ip = ui.s(16);
        fit(ui, horloger_->finalName, {l.panel.x + ip, l.panel.y + ip + ui.s(16)}, 24, l.panel.w - ip * 2, kGold, FontFace::Bold);
        const std::vector<std::string> lines = horlogerdome::panelLines(state_, horlogerdome::coreIndex(state_));
        for (size_t i = 0; i < l.rows.size() && i < lines.size(); ++i) {
            const Rect& row = l.rows[i];
            const Color c = i == 0 ? kSky
                            : i == 1 ? (state_.finalOpen ? kGreen : kDim)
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
    MenuBackground bg_;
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
