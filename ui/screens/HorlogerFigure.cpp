// Raid 2: the Dôme on the raids' cards (ui/screens/HorlogerFigure.h).

#include "ui/screens/HorlogerFigure.h"

#include <algorithm>

#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/HorlogerDome.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {
constexpr float kAskEvery = 60.0f;  // seconds: the state of a running event asked again
}  // namespace

HorlogerFigure::Shows HorlogerFigure::showsFor(raids::State st, bool serverKnown) {
    switch (st) {
        case raids::State::Draft:
        case raids::State::Open:
        case raids::State::Scheduled:
        case raids::State::Imminent: return Shows::Start;
        case raids::State::Running:
        case raids::State::Finished: return serverKnown ? Shows::Server : Shows::Mechanism;
        case raids::State::Cancelled: break;
    }
    return Shows::Mechanism;
}

raid::DomeState HorlogerFigure::startState(const raid::Horloger& h) {
    raid::DomeState d;
    for (const raid::HorlogerWorld& w : h.worlds) {
        raid::DomeWorld x;
        x.world = &w;
        x.open = raid::Horloger::branchOf(w) != nullptr;
        if (!x.open) x.reason = w.reason;
        x.boss = raid::BossState::Asleep;
        d.worlds.push_back(std::move(x));
    }
    d.innomme = raid::InnommeState::Sealed;
    return d;
}

void HorlogerFigure::ask(GameServices& g, const std::string& eventId) {
    asking_ = true;
    askedFor_ = eventId;
    askedAt_ = g.ui.time();
    const int gen = ++gen_;
    g.online.get("/api/v1/raids/events/" + eventId + "/horloger", OnlineService::guard(life_, [this, gen, eventId](const ApiResult& r) {
                     if (gen != gen_) return;
                     asking_ = false;
                     const raid::Horloger* h = raid::Horloger::builtin();
                     if (!r.ok || !h) return;  // not allowed (not registered, clan not in it), offline: the mechanism alone
                     server_ = raid::domeFromServer(*h, r.data);
                     serverOf_ = eventId;
                 }));
}

bool HorlogerFigure::draw(GameServices& g, const std::string& id, const Rect& r, const std::string& eventId, raids::State st, bool openable) {
    UIContext& ui = g.ui;
    HudArt art(ui.r(), ui.app().resources());
    bounds_ = {};
    const raid::Horloger* h = raid::Horloger::builtin();
    if (r.w < ui.s(40) || r.h < ui.s(40)) return false;
    // Its state: asked of the server once the event runs or ran (again every minute while it runs).
    const bool live = st == raids::State::Running || st == raids::State::Finished;
    if (live && h && g.online.loggedIn() && !eventId.empty() && !asking_ &&
        (askedFor_ != eventId || (st == raids::State::Running && ui.time() - askedAt_ >= kAskEvery)))
        ask(g, eventId);
    shown_ = h ? showsFor(st, serverOf_ == eventId && !eventId.empty()) : Shows::Mechanism;
    raid::DomeState d;  // the mechanism alone: no world, no Montée
    if (shown_ == Shows::Start) d = startState(*h);
    else if (shown_ == Shows::Server) d = server_;
    // Its clock: the frames' own time (the particles and the hands), never the game's.
    const float now = ui.time();
    const float dt = last_ < 0.0f ? 0.0f : std::clamp(now - last_, 0.0f, 0.05f);
    last_ = now;
    clock_ += dt;
    stage_.update(dt, d);
    // The stage fitted and centred (the maquette's 888 × 740 units).
    horlogerdome::Layout l;
    l.unit = std::min(r.w / domeart::kStageW, r.h / domeart::kStageH);
    l.stage = {r.center().x - domeart::kStageW * l.unit * 0.5f, r.center().y - domeart::kStageH * l.unit * 0.5f, domeart::kStageW * l.unit,
               domeart::kStageH * l.unit};
    bounds_ = l.stage;
    bool hovered = false, pressed = false;
    if (openable) pressed = ui.hotspot(id, l.stage, &hovered);
    stage_.draw(ui, g.app.resources(), l, d, -1, clock_);
    if (openable) {
        const bool focus = ui.focused(id);
        if (focus || hovered) {
            art.rim(l.stage, ui.s(10), ui.theme().accent, std::max(1.0f, ui.s(2.0f)));
            // What activating it does, in a strip at its bottom (measured into it).
            const float capH = std::min(ui.s(30), l.stage.h * 0.25f);
            const Rect cap{l.stage.x + ui.s(2), l.stage.bottom() - ui.s(2) - capH, l.stage.w - ui.s(4), capH};
            art.flat(cap, 0.0f, Color{6, 10, 22, 210});
            raidui::fit(ui, "Clic ou validation : le Dôme", cap.center(), 14, cap.w - ui.s(12), ui.theme().text, FontFace::Bold, Align::Center);
        }
    }
    return pressed;
}

}  // namespace cosmic
