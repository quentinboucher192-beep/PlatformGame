#pragma once
// Raid 2 « L'HORLOGER » on the raids' cards (CLANS › RAIDS, the sheet of an event): the counterpart of Asterion's titan
// (ui/widgets/AsterionFigure) for an event of L'Horloger — the Dôme's living mechanism (ui/screens/DomeArt: the gears of its
// corners, its pendulum, its dial and hands, its six portals and their guardians, la Montée), fitted in a rect, without its
// labels (the Dôme itself has them). What it shows is the event's own state, never invented:
//
// * before its start (registrations open, scheduled, imminent), the Dôme as every event of it starts: each world with a map
//   open, nothing repaired, every guardian asleep, l'Innommé sealed (startState);
// * once it runs or ran, the server's (GET /raids/events/{id}/horloger: a registered player or a member of a clan taking
//   part), asked again every minute while it runs and the figure is drawn;
// * otherwise (not allowed, offline, not answered yet, cancelled): the mechanism alone — no world, no Montée.
//
// While the event runs it is a focus stop (keyboard, gamepad, mouse): activated, the caller opens the event's Dôme (choose a
// world, enter it); hovered or focused, a strip at its bottom says so. Display only (no simulation, nothing sent).

#include <cstdint>
#include <memory>
#include <string>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "game/online/Raids.h"
#include "game/raid/Horloger.h"
#include "ui/screens/DomeArt.h"

namespace cosmic {

class GameServices;

class HorlogerFigure {
public:
    /// What the figure shows.
    enum class Shows { Mechanism, Start, Server };
    /// The state an event shows in its state `st`: the start before it runs (Draft, Open, Scheduled, Imminent), the server's
    /// once it runs or ran when `serverKnown`, else the mechanism alone.
    static Shows showsFor(raids::State st, bool serverKnown);
    /// The Dôme as every event of `h` starts: its worlds in the order of the hours, each with a map open, none repaired, every
    /// guardian asleep, l'Innommé sealed.
    static raid::DomeState startState(const raid::Horloger& h);

    /// Drawn fitted and centred in `r` for event `eventId` in state `st` (its state asked of the server when it runs or ran).
    /// `openable`: a focus stop `id` whose activation returns true (the caller opens the event's Dôme).
    bool draw(GameServices& g, const std::string& id, const Rect& r, const std::string& eventId, raids::State st, bool openable);
    /// What the last draw showed (tests).
    Shows shown() const { return shown_; }
    /// Where the last draw put the stage (empty when nothing was drawn).
    Rect bounds() const { return bounds_; }

private:
    void ask(GameServices& g, const std::string& eventId);

    domeart::DomeStage stage_;
    raid::DomeState server_;
    std::string serverOf_;   // the event whose state `server_` is ("" none)
    std::string askedFor_;   // the event last asked
    float askedAt_ = -1000.0f;
    bool asking_ = false;
    int gen_ = 0;
    float last_ = -1.0f;
    float clock_ = 0.0f;
    Shows shown_ = Shows::Mechanism;
    Rect bounds_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
};

}  // namespace cosmic
