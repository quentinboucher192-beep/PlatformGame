#include "game/gameplay/InputFrame.h"

#include <algorithm>
#include <cstring>
#include <vector>

#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/outremonde/Partie.h"

namespace cosmic {

void stepWorld(GameWorld& world, const InputFrame& frame, float dt) {
    // 2.192, L'Outremonde: the order of this step (an object used, a purchase…), applied before the step; an order
    // given from the pause or a shop (kCommandStill) is the whole step: nothing else is simulated.
    outremonde::Partie* const om = world.outremonde.get();
    if (om && frame.command) om->ordre(world, frame.command);
    if (om && (frame.command & InputFrame::kCommandStill)) return;
    if (world.powerOffer()) {
        if (frame.choice == 0) return;
        world.resolvePowerOffer(frame.choice);
    }
    if (frame.flags & InputFrame::SkipCinematic) {
        if (world.cinematic().active() && world.cinematic().skippable()) world.cinematic().skip(world);
        world.fixedUpdate(PlayerInput{}, dt);
    } else {
        world.fixedUpdate(frame.toPlayerInput(), dt);
    }
    // 2.91: the marks of a training run, read after the step (never part of the simulation).
    if (frame.flags & InputFrame::kMarkFlags) world.noteMarks(frame.flags);
    if (om) om->apresPas(world, frame);  // 2.192: shards picked up, a life lost, the quick object
}

void stepTeam(GameWorld& world, const InputFrame* frames, int count, float dt) {
    if (world.teamSize() <= 1) {
        stepWorld(world, count > 0 ? frames[0] : InputFrame{}, dt);
        return;
    }
    if (const auto& offer = world.powerOffer()) {
        const int who = offer->player;
        uint8_t choice = who < count ? frames[who].choice : 0;
        if (choice == 0 && (who >= count || (frames[who].flags & (InputFrame::Standby | InputFrame::Vacant)))) choice = InputFrame::kChoiceLeave;
        if (choice == 0) return;
        world.resolvePowerOffer(choice);
    }
    if (world.offersSetAside()) {
        // Rules of cooperation 5 (raids included): each player set aside by a tablet answers with their own frame;
        // an absent one (or a frame missing) leaves the power on its tablet. The others never wait.
        for (int i = 0; i < world.teamSize(); ++i) {
            if (!world.member(i).offer) continue;
            uint8_t choice = i < count ? frames[i].choice : 0;
            if (choice == 0 && (i >= count || (frames[i].flags & (InputFrame::Standby | InputFrame::Vacant)))) choice = InputFrame::kChoiceLeave;
            if (choice != 0) world.resolvePowerOffer(i, choice);
        }
    }
    PlayerInput inputs[GameWorld::kMaxTeam];
    bool standby[GameWorld::kMaxTeam] = {};
    bool vacant[GameWorld::kMaxTeam] = {};
    bool anyVacant = false;
    bool skip = false;
    const int n = std::min(count, GameWorld::kMaxTeam);
    for (int i = 0; i < n; ++i) {
        // 2.65 (raids): a vacant seat is out of play like an absent one.
        vacant[i] = (frames[i].flags & InputFrame::Vacant) != 0;
        anyVacant = anyVacant || vacant[i];
        standby[i] = (frames[i].flags & (InputFrame::Standby | InputFrame::Vacant)) != 0;
        if (!standby[i] && (frames[i].flags & InputFrame::SkipCinematic)) skip = true;
    }
    if (skip) {
        if (world.cinematic().active() && world.cinematic().skippable()) world.cinematic().skip(world);
    } else {
        for (int i = 0; i < n; ++i)
            if (!standby[i]) inputs[i] = frames[i].toPlayerInput();
    }
    world.fixedUpdateTeam(inputs, standby, n, dt, anyVacant || world.raidMode() ? vacant : nullptr);
}

namespace {
constexpr uint64_t kFnvOffset = 1469598103934665603ULL;
constexpr uint64_t kFnvPrime = 1099511628211ULL;

struct Fnv {
    uint64_t h = kFnvOffset;
    void bytes(const void* p, size_t n) {
        const auto* b = static_cast<const uint8_t*>(p);
        for (size_t i = 0; i < n; ++i) {
            h ^= b[i];
            h *= kFnvPrime;
        }
    }
    void u64(uint64_t v) { bytes(&v, sizeof v); }
    void i32(int32_t v) { bytes(&v, sizeof v); }
    void f32(float f) {
        uint32_t v;
        std::memcpy(&v, &f, sizeof v);
        bytes(&v, sizeof v);
    }
    void rect(const Rect& r) {
        f32(r.x);
        f32(r.y);
        f32(r.w);
        f32(r.h);
    }
};
}  // namespace

uint64_t levelSeed(const std::string& levelId) {
    Fnv f;
    f.bytes("cosmic-seed:", 12);
    f.bytes(levelId.data(), levelId.size());
    return f.h;
}

uint64_t simulationStateHash(const GameWorld& w) {
    Fnv f;
    f.i32(static_cast<int32_t>(w.state()));
    f.f32(w.time());
    f.f32(w.timer().elapsed());
    f.u64(w.gameplayRngState());
    const Player& p = w.player();
    f.rect(p.box);
    f.f32(p.vel.x);
    f.f32(p.vel.y);
    f.i32(p.health);
    f.i32(static_cast<int32_t>(p.state()));
    f.i32(w.stats().deaths);
    f.i32(static_cast<int32_t>(p.powers().size()));
    for (const auto& pw : p.powers()) f.bytes(pw->id().data(), pw->id().size());
    f.i32(w.powerOffer() ? 1 : 0);
    f.f32(w.timeSlowRemaining());
    if (w.arenaTempo() != 1.0f) f.f32(w.arenaTempo());  // raid « L'Horloger »: only while the arena's time runs faster
    if (w.decoyActive()) {  // 2.19 (Leurre holographique), hashed only while there is one
        f.f32(w.decoyRemaining());
        f.f32(w.decoyPos().x);
        f.f32(w.decoyPos().y);
    }
    // 2.109 (« Voleur de pouvoir »): only hashed while a power is taken.
    if (p.stolenLeft() > 0.0f) {
        f.f32(p.stolenLeft());
        f.bytes(p.stolenPower().data(), p.stolenPower().size());
    }
    // Simulation 57: a poison, a burn, a vial's half heart owed, only hashed while there is one (every run of before: unchanged).
    if (p.poisoned() || p.burning() || p.vialCarry() > 0.0f) {
        f.f32(p.poisonLeft());
        f.f32(p.poisonClock());
        f.f32(p.burnLeft());
        f.f32(p.burnClock());
        f.f32(p.vialCarry());
    }
    // Simulation 50: the lava suit, only hashed while she wears it (every run of before: unchanged).
    if (p.lavaSuit) {
        f.f32(p.lavaReserve());
        f.i32(p.inLava ? 1 : 0);
    }
    if (p.geyserGrace > 0.0f) f.f32(p.geyserGrace);  // simulation 50: her lava mount burnt by a geyser
    // L'Outremonde, étape 3: only hashed for a player who owns a form (never a level of the campaign).
    if (const outremonde::FormeState& fs = p.formes(); fs.any() || fs.forme != 0) {
        f.i32(fs.forme);
        f.i32(fs.owned);
        f.i32((fs.wheel ? 1 : 0) | (fs.inEarth ? 2 : 0) | (fs.spinning ? 4 : 0) | (static_cast<int32_t>(fs.point) << 8) | (static_cast<int32_t>(fs.idle) << 16));
        if (fs.rail) {  // the Boule on a gutter
            f.i32(static_cast<int32_t>(fs.railKey));
            f.f32(fs.railS);
            f.f32(fs.railV);
        }
        if (fs.charge > 0.0f) f.f32(fs.charge);  // the Ressort charging her leap
        if (fs.springAir > 0.0f) f.f32(fs.springAir);    // 2.235: the Ressort's mega-bounce, pressed in the air…
        if (fs.springLand > 0.0f) f.f32(fs.springLand);  // … and just landed
        if (fs.melt > 0.0f) f.f32(fs.melt);      // the Ombre melting in a light
        if (fs.rotor > 0.0f) f.f32(fs.rotor);    // the Hélico's flight spent
        // 2.235: the visit's settings of the forms, only when the site changed one (the visits of before: unchanged).
        if (const outremonde::Reglages& r = w.formesReglages(); !r.origine())
            for (float x : r.v) f.f32(x);
    }
    // 2.155 (« Domptable »): only hashed while she rides or a creature waits, so the digests of runs without one are unchanged.
    if (const Mount* m = p.mount()) {
        f.bytes(m->def->id.data(), m->def->id.size());
        f.f32(m->hp);
        f.f32(m->stamina);
        for (float c : m->cooldown) f.f32(c);
    }
    if (!w.parkedMounts().empty()) {
        f.i32(static_cast<int32_t>(w.parkedMounts().size()));
        for (const ParkedMount& m : w.parkedMounts()) {
            f.f32(m.feet.x);
            f.f32(m.feet.y);
            f.f32(m.hp);
            f.f32(m.stamina);
        }
    }
    std::vector<float> mech;
    f.i32(static_cast<int32_t>(w.enemies().size()));
    for (const auto& e : w.enemies()) {
        f.rect(e->box);
        f.f32(e->vel.x);
        f.f32(e->vel.y);
        f.f32(e->hp());
        f.i32(static_cast<int32_t>(e->state()));
        // 2.19 (Nova de givre): only hashed while it applies, so the digests of runs
        // without it are unchanged.
        if (e->frozen() || e->slowed()) f.i32((e->frozen() ? 1 : 0) | (e->slowed() ? 2 : 0));
        // 2.107 (« L'œuf »): only hashed for an enemy that laid its egg, so the digests of runs without one are unchanged.
        if (e->eggStage() != 0) {
            f.i32(e->eggStage());
            f.f32(e->eggLeft());
        }
        // 2.109: what its opt-in mechanics hold (nothing for an entity without any: the digests of before unchanged).
        mech.clear();
        EnemyMechanics::digest(*e, mech);
        if (!mech.empty()) {
            f.i32(static_cast<int32_t>(mech.size()));
            for (float x : mech) f.f32(x);
        }
    }
    f.i32(static_cast<int32_t>(w.projectiles().size()));
    for (const auto& pr : w.projectiles()) {
        f.f32(pr.pos.x);
        f.f32(pr.pos.y);
        f.f32(pr.vel.x);
        f.f32(pr.vel.y);
    }
    f.i32(static_cast<int32_t>(w.entities().size()));
    for (const auto& e : w.entities()) {
        f.rect(e->box);
        uint8_t bits = static_cast<uint8_t>((e->active ? 1 : 0) | (e->removed ? 2 : 0) | (e->playerInside ? 4 : 0));
        f.bytes(&bits, 1);
    }
    if (w.clockwork().active()) {
        // Horlogerie (simulation 23): what the clockwork objects hold beyond their box (clocks, springs, phases), the
        // echoes of Nova and the frozen shots; only in a level that has some (every other digest stays the same).
        for (size_t k = 0; k < w.entities().size(); ++k) {
            mech.clear();
            w.entities()[k]->digest(mech);
            if (mech.empty()) continue;
            f.i32(static_cast<int32_t>(k));
            f.i32(static_cast<int32_t>(mech.size()));
            for (float x : mech) f.f32(x);
        }
        mech.clear();
        w.clockwork().digest(mech);
        for (float x : mech) f.f32(x);
    }
    if (w.ownStreams()) {
        // 2.112 (simulation 22): the zones of the level, which woke and when (the streams are in
        // gameplayRngState: every enemy's).
        const LevelZones& z = w.zones();
        f.i32(z.count());
        for (const LevelZones::Zone& zone : z.zones) {
            f.i32(zone.awake ? 1 : 0);
            f.f32(zone.wokeAt);
        }
    }
    if (w.teamSize() > 1) {
        // 2.62, a team only (the solo digests are unchanged): the other players, everyone's
        // team state, the revivals left and who is inside what.
        f.i32(w.teamSize());
        f.i32(w.revivesLeft());
        for (int i = 0; i < w.teamSize(); ++i) {
            const GameWorld::TeamMember& m = w.member(i);
            if (i > 0) {
                const Player& q = w.playerAt(i);
                f.rect(q.box);
                f.f32(q.vel.x);
                f.f32(q.vel.y);
                f.i32(q.health);
                f.i32(static_cast<int32_t>(q.state()));
                if (q.poisoned() || q.burning()) {  // simulation 57, while it lasts
                    f.f32(q.poisonLeft());
                    f.f32(q.burnLeft());
                }
                f.i32(static_cast<int32_t>(q.powers().size()));
                for (const auto& pw : q.powers()) f.bytes(pw->id().data(), pw->id().size());
            }
            f.i32(static_cast<int32_t>(m.presence));
            f.i32((m.absent ? 1 : 0) | (m.inFrame ? 2 : 0));
            f.i32(m.standbyTicks);
            f.f32(m.soul.x);
            f.f32(m.soul.y);
            f.f32(m.revive);
            f.f32(m.offFrame);
        }
        for (const auto& e : w.entities()) f.bytes(&e->insideMask, 1);
        // 2.80 (rules of cooperation 4): the passages waiting for the team before they close, hashed only
        // while one waits (every other digest stays the same).
        for (size_t k = 0; k < w.entities().size(); ++k)
            if (passageWaiting(*w.entities()[k])) f.i32(0x57414954 ^ static_cast<int32_t>(k));
    }
    return f.h;
}

}  // namespace cosmic
