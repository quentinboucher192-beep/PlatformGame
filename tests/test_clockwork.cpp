// Horlogerie (simulation 23, docs/LEVEL_FORMAT.md « Horlogerie »): the eighteen mechanisms of the Échappement as level
// objects. For each one: what it does, that a replay of a run with it plays again to the bit (ReplaySimulator, every
// digest checked), and in a team when it matters. A level without any of them keeps its digests (test_determinism).

#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/ClockworkEntities.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/ObjectTypes.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/Replay.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

constexpr float kGround = 800.0f;  // LevelData::makeEmpty's ground (its top)

InputFrame keys(std::initializer_list<Action> held, int moveX = 0, int moveY = 0) {
    InputFrame f;
    for (Action a : held) f.held |= 1u << static_cast<int>(a);
    f.moveX = static_cast<int8_t>(moveX);
    f.moveY = static_cast<int8_t>(moveY);
    return f;
}
InputFrame right() { return keys({Action::MoveRight}, 127); }
InputFrame left() { return keys({Action::MoveLeft}, -127); }

/// A flat level (LevelData::makeEmpty) and the clockwork objects a test puts in it.
struct Lab {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    LevelData level;
    std::unique_ptr<GameWorld> w;
    std::vector<InputFrame> prev;
    int team = 1;
    int next = 100;
    std::vector<std::pair<std::string, std::string>> events;  // what the world signalled (source, trigger)

    Lab() {
        content.reload();
        res.init(nullptr, &audio);
        level = LevelData::makeEmpty("clockwork_lab", "Laboratoire d'horlogerie", "sylvanox");
        level.timerMode = TimerMode::Unlimited;  // (a limited clock would end the run)
    }
    std::string add(const std::string& type, Rect r, Json props = Json::object()) {
        LevelObject o;
        o.id = type + "_" + std::to_string(next++);
        o.type = type;
        o.layer = "gameplay";
        o.rect = r;
        if (const ObjectTypeInfo* t = ObjectTypes::find(type)) {
            Json p = t->defaultProps();
            for (auto it = props.begin(); it != props.end(); ++it) p[it.key()] = it.value();
            o.props = p;
        } else {
            o.props = props;
        }
        level.objects.push_back(o);
        return o.id;
    }
    void event(const std::string& source, const std::string& trigger, const std::string& action, const std::string& target) {
        LevelEvent e;
        e.id = "ev" + std::to_string(next++);
        e.source = source;
        e.trigger = trigger;
        e.once = false;
        EventAction a;
        a.type = action;
        a.target = target;
        e.actions.push_back(a);
        level.events.push_back(e);
    }
    GameWorld& start(int players = 1, bool firstStep = true) {
        team = players;
        w = std::make_unique<GameWorld>(WorldServices{res, audio, content, nullptr, 0.0f, 1.0f}, WorldMode::Play);
        if (players > 1) w->setTeamSize(players);
        w->setKeysPerSlot(true);
        w->load(level);
        w->seedGameplay(levelSeed(level.id));
        w->eventObserver = [this](const std::string& s, const std::string& t) { events.push_back({s, t}); };
        prev.assign(static_cast<size_t>(players), InputFrame{});
        if (firstStep) step();  // the level starts (no intro)
        return *w;
    }
    void step(std::vector<InputFrame> frames = {}) {
        frames.resize(static_cast<size_t>(team));
        for (size_t i = 0; i < frames.size(); ++i) {
            frames[i].pressed = frames[i].held & ~prev[i].held;
            frames[i].released = prev[i].held & ~frames[i].held;
            prev[i] = frames[i];
        }
        if (team > 1) stepTeam(*w, frames.data(), team, kSimDt);
        else stepWorld(*w, frames[0], kSimDt);
    }
    void run(int steps, InputFrame f = {}) {
        for (int i = 0; i < steps; ++i) step({f});
    }
    Player& nova(int i = 0) { return w->playerAt(i); }
    void put(Vec2 feet, int i = 0) {
        nova(i).teleportTo(feet);
        nova(i).vel = {};
    }
    template <class T>
    T* get(const std::string& id) {
        return dynamic_cast<T*>(w->entity(id));
    }
    bool fired(const std::string& source, const std::string& trigger) const {
        for (const auto& e : events)
            if (e.first == source && e.second == trigger) return true;
        return false;
    }
    bool inSolid(int i = 0) { return w->physics().overlapsSolid(nova(i).box.expanded(-0.5f), nova(i).moveOptions()); }
};

/// Plays `inputs` on the lab's level while recording its replay, then plays the replay on a fresh world: every digest
/// of the recording is found again (no desynchronisation). `players` > 1: a team (one input list per player).
bool replayHolds(Lab& lab, const std::vector<std::vector<InputFrame>>& inputs, const std::function<void(Lab&)>& setup = {}) {
    const int players = static_cast<int>(inputs.size());
    lab.start(players, false);
    if (setup) setup(lab);
    ReplayRecorder rec;
    rec.begin(lab.level.id, "lab", "attempt", levelSeed(lab.level.id));
    if (players > 1) rec.beginTeam(players);
    std::vector<InputFrame> prev(static_cast<size_t>(players));
    const size_t n = inputs[0].size();
    for (size_t t = 0; t < n; ++t) {
        std::vector<InputFrame> frames(static_cast<size_t>(players));
        for (int p = 0; p < players; ++p) {
            InputFrame f = inputs[static_cast<size_t>(p)][t];
            f.pressed = f.held & ~prev[static_cast<size_t>(p)].held;
            f.released = prev[static_cast<size_t>(p)].held & ~f.held;
            prev[static_cast<size_t>(p)] = f;
            frames[static_cast<size_t>(p)] = f;
        }
        if (players > 1) {
            rec.recordTeamInputs(frames.data(), players);
            stepTeam(*lab.w, frames.data(), players, kSimDt);
        } else {
            rec.recordInput(frames[0]);
            stepWorld(*lab.w, frames[0], kSimDt);
        }
        // Display updates at uneven rates never change the run.
        if (t % 3 == 0) lab.w->update(1.0f / 37.0f);
        rec.tick(*lab.w);
    }
    const ReplayData data = rec.take();
    auto back = ReplayData::decode(data.encode());
    if (!back || back->checks.empty()) return false;
    Lab again;
    again.level = lab.level;
    again.w = std::make_unique<GameWorld>(WorldServices{again.res, again.audio, again.content, nullptr, 0.0f, 1.0f}, WorldMode::Play);
    if (players > 1) again.w->setTeamSize(players);
    again.w->setKeysPerSlot(true);
    again.w->load(again.level);
    again.team = players;
    ReplaySimulator sim(*back, *again.w);
    if (setup) setup(again);  // as the recording's world, before its first step
    while (!sim.finished())
        if (!sim.step()) break;
    if (sim.desynced() || sim.checksPassed() != back->checks.size())
        std::printf("  replay : désynchronisé au pas %u (%zu sommes vérifiées sur %zu, simVersion %d, %zu entrées)\n", sim.desyncTick(), sim.checksPassed(),
                    back->checks.size(), static_cast<int>(back->simVersion), back->inputs.size());
    return !sim.desynced() && sim.checksPassed() == back->checks.size() && sim.checksPassed() > 0;
}

std::vector<InputFrame> pattern(int steps, uint32_t seed) {
    std::vector<InputFrame> out;
    uint32_t s = seed;
    InputFrame cur;
    int hold = 0;
    for (int i = 0; i < steps; ++i) {
        if (hold-- <= 0) {
            s = s * 1664525u + 1013904223u;
            const int dir = static_cast<int>((s >> 8) % 3) - 1;
            cur = dir > 0 ? right() : dir < 0 ? left() : InputFrame{};
            if ((s >> 16) % 3 == 0) cur.held |= 1u << static_cast<int>(Action::Jump);
            if ((s >> 20) % 4 == 0) cur.held |= 1u << static_cast<int>(Action::Attack);
            hold = 10 + static_cast<int>((s >> 24) % 30);
        }
        out.push_back(cur);
    }
    return out;
}

}  // namespace

TEST_CASE("clockwork: every mechanism is an object of the editor's « Horlogerie », with its sheet and its world") {
    int n = 0;
    for (const ObjectTypeInfo& t : ObjectTypes::all()) {
        if (t.category != ObjCategory::Clockwork) continue;
        ++n;
        CHECK(t.prop("world") != nullptr);
        CHECK(t.assets.size() == 2);
        CHECK(!t.help.empty());
    }
    CHECK(n == 19);  // the eighteen mechanisms, the suspended second's pages apart
    CHECK(std::string(categoryLabel(ObjCategory::Clockwork)) == "Horlogerie");
    CHECK(kSimulationVersion == 53 && kRankingGeneration == 9);
}

TEST_CASE("clockwork H1: a gear carries Nova along its crown; a driven gear turns the other way by the ratio of their teeth") {
    Lab lab;
    const std::string g1 = lab.add("gear", {552, 652, 96, 96}, {{"teeth", 12}, {"speed", 60}, {"solid", true}});
    const std::string g2 = lab.add("gear", {648, 676, 48, 48}, {{"teeth", 6}, {"master", g1}, {"solid", false}});
    lab.start();
    lab.put({600, 652});
    lab.run(2);
    const float x0 = lab.nova().feet().x;
    bool grounded = true, clean = true;
    for (int i = 0; i < 40; ++i) {
        lab.run(1);
        grounded = grounded && lab.nova().grounded();
        clean = clean && !lab.inSolid();
    }
    CHECK(grounded && clean);
    CHECK(lab.nova().feet().x - x0 > 10.0f);           // clockwise: the top goes right (about ω R t = 1.05 × 48 × 0.33)
    CHECK(std::abs(lab.nova().feet().y - 652.0f) < 6.0f);  // on its crown
    auto* a = lab.get<GearEntity>(g1);
    auto* b = lab.get<GearEntity>(g2);
    CHECK(a && b);
    // The driven one: the other way, twice as fast (12 teeth for 6).
    CHECK(std::abs(b->omega() + 2.0f * a->omega()) < 1e-2f);
    // Carried to its edge, she falls off it, never through it.
    for (int i = 0; i < 360; ++i) {
        lab.run(1);
        CHECK(!lab.inSolid());
    }
    CHECK(lab.nova().feet().y > 700.0f);
    CHECK(replayHolds(lab, {pattern(900, 3)}, [](Lab& l) { l.put({600, 652}); }));
}

TEST_CASE("clockwork H2: a pendulum carries Nova on its weight, lets her hold its rod, and a jump keeps its momentum") {
    auto make = [](Lab& lab, bool active) {
        return lab.add("pendulum", {876, 500, 48, 168}, {{"amplitude", 40}, {"period", 2.0}, {"active", active}});
    };
    Lab lab;
    const std::string p = make(lab, true);
    lab.start();
    auto* pe = lab.get<PendulumEntity>(p);
    CHECK(pe != nullptr);
    lab.put({pe->bob().x, pe->bob().y - 6.0f});
    lab.run(3);
    CHECK(lab.nova().grounded());
    CHECK(std::abs(lab.nova().feet().x - pe->bob().x) < 8.0f);
    // At the bottom of its swing, the weight is fastest: a jump there keeps its momentum.
    lab.run(1, keys({Action::Jump}));
    lab.run(1, keys({Action::Jump}));
    const float vx = lab.nova().vel.x;
    CHECK(vx > 60.0f);
    Lab still;
    const std::string q = make(still, false);
    still.start();
    auto* qe = still.get<PendulumEntity>(q);
    still.put({qe->bob().x, qe->bob().y - 6.0f});
    still.run(3);
    still.run(2, keys({Action::Jump}));
    CHECK(std::abs(still.nova().vel.x) < 1.0f);
    // Held by its rod (Haut), carried with it.
    Lab grip;
    const std::string r = make(grip, true);
    grip.start();
    auto* re = grip.get<PendulumEntity>(r);
    const Rect g = re->gripRect();
    grip.put({g.center().x, g.bottom() - 2.0f});
    grip.run(2, keys({Action::MoveUp}, 0, -127));
    CHECK(grip.nova().state() == PlayerState::Climb);
    grip.run(30);
    CHECK(std::abs(grip.nova().center().x - re->gripRect().center().x) < 10.0f);
    CHECK(replayHolds(lab, {pattern(700, 5)}, [p](Lab& l) {
        auto* e = l.get<PendulumEntity>(p);
        l.put({e->bob().x, e->bob().y - 6.0f});
    }));
}

TEST_CASE("clockwork H3: an escapement moves by notches (tic, stop, tac) and carries or pushes Nova") {
    Lab lab;
    const std::string e = lab.add("escapement", {1000, 760, 48, 16}, {{"dx", 0}, {"dy", -16}, {"steps", 4}, {"interval", 1.0}, {"move", 0.12}});
    const std::string wall = lab.add("escapement", {400, 736, 16, 64}, {{"dx", 16}, {"dy", 0}, {"steps", 3}, {"interval", 0.5}, {"solid", true}});
    lab.start();
    auto* es = lab.get<EscapementEntity>(e);
    CHECK(es != nullptr);
    // Still between its notches, one notch per second, then back the same way.
    const float want[] = {744, 728, 712, 696, 712, 728};
    for (int k = 0; k < 6; ++k) {
        CHECK(std::abs(es->posAt(0.5f + static_cast<float>(k)).y - want[k]) < 0.01f);
        CHECK(std::abs(es->posAt(0.9f + static_cast<float>(k)).y - want[k]) < 0.01f);
    }
    lab.put({1024, es->box.y});
    lab.run(2);
    const float y0 = lab.nova().feet().y;
    lab.run(240);
    CHECK(lab.nova().grounded());
    CHECK(y0 - lab.nova().feet().y > 20.0f);  // carried up the notches
    // The solid wall pushes Nova ahead of it (never into the level's walls).
    Lab push;
    const std::string w2 = push.add("escapement", {400, 736, 16, 64}, {{"dx", 16}, {"dy", 0}, {"steps", 3}, {"interval", 0.5}, {"solid", true}});
    push.start();
    push.put({430, kGround});
    push.run(150);
    auto* we = push.get<EscapementEntity>(w2);
    CHECK(push.nova().box.x >= we->box.right() - 0.6f);
    CHECK(!push.inSolid());
    (void)wall;
    CHECK(replayHolds(lab, {pattern(600, 7)}, [e](Lab& l) { l.put({1024, l.get<EscapementEntity>(e)->box.y}); }));
}

TEST_CASE("clockwork H4: a winding key struck drives its mechanisms, which slow down and stop when its spring is flat") {
    Lab lab;
    const std::string door = lab.add("door", {360, 736, 16, 64});
    const std::string gear = lab.add("gear", {600, 600, 64, 64}, {{"speed", 90}});
    const std::string key = lab.add("winding_key", {292, 776, 16, 24}, {{"targets", door + ", " + gear}, {"duration", 2.0}, {"ramp", 1.0}});
    lab.start();
    auto* k = lab.get<WindingKeyEntity>(key);
    auto* d = lab.get<DoorEntity>(door);
    auto* g = lab.get<GearEntity>(gear);
    lab.run(10);
    CHECK(!d->isOpen());
    CHECK(std::abs(g->omega()) < 1e-4f);  // flat: nothing it drives runs
    lab.put({274, kGround});
    lab.nova().facing = 1.0f;
    lab.run(2, keys({Action::Attack}));
    lab.run(20);
    CHECK(k->spring() > 1.0f);
    CHECK(lab.fired(key, "wound"));
    CHECK(d->isOpen());
    const float full = g->omega();
    CHECK(full > 1.4f);  // 90°/s
    lab.run(160);  // 1.5 s after the hit: the spring is in its last second
    CHECK(g->omega() > 0.0f && g->omega() < full * 0.6f);  // it slows down…
    lab.run(90);
    CHECK(std::abs(g->omega()) < 1e-4f);  // …then stops
    CHECK(!d->isOpen());
    CHECK(lab.fired(key, "unwound"));
    CHECK(replayHolds(lab, {pattern(600, 11)}, [](Lab& l) { l.put({274, kGround}); }));
}

TEST_CASE("clockwork H5: in a time field everything runs at its pace — Nova, shots, platforms — and she keeps her speed out of it") {
    Lab lab;
    lab.add("time_field", {800, 500, 400, 300}, {{"factor", 0.5}});
    const std::string in = lab.add("moving_platform", {976, 626, 48, 16}, {{"dx", 64}, {"dy", 64}, {"speed", 60}, {"orbit", true}});
    const std::string out = lab.add("moving_platform", {300, 640, 48, 16}, {{"dx", 64}, {"dy", 64}, {"speed", 60}, {"orbit", true}});
    lab.start();
    const Vec2 in0 = lab.w->entity(in)->box.pos(), out0 = lab.w->entity(out)->box.pos();
    lab.run(60);
    const float movedIn = distance(lab.w->entity(in)->box.pos(), in0), movedOut = distance(lab.w->entity(out)->box.pos(), out0);
    CHECK(movedOut > 10.0f);
    CHECK(std::abs(movedIn - 0.5f * movedOut) < 1.0f);
    // An enemy's shot crosses it at half speed; with the time slow power on top, a quarter.
    auto shot = [&](Vec2 at) {
        Projectile p;
        p.pos = p.prevPos = at;
        p.vel = {100.0f, 0.0f};
        p.life = 10.0f;
        lab.w->spawnProjectile(p);
    };
    shot({850, 560});
    shot({200, 560});
    lab.run(2);
    float a0 = lab.w->projectiles()[0].pos.x, b0 = lab.w->projectiles()[1].pos.x;
    lab.run(24);
    float a1 = lab.w->projectiles()[0].pos.x, b1 = lab.w->projectiles()[1].pos.x;
    CHECK(std::abs((a1 - a0) - 0.5f * (b1 - b0)) < 1.0f);
    lab.w->slowTime(5.0f, 0.5f);
    a0 = lab.w->projectiles()[0].pos.x, b0 = lab.w->projectiles()[1].pos.x;
    lab.run(24);
    a1 = lab.w->projectiles()[0].pos.x, b1 = lab.w->projectiles()[1].pos.x;
    CHECK(std::abs((a1 - a0) - 0.5f * (b1 - b0)) < 1.0f);  // the shot outside slowed by the power, the one inside twice
    // Nova runs through it at half her pace, and comes out at her own speed.
    Lab run;
    run.add("time_field", {400, 500, 200, 400}, {{"factor", 0.5}});
    run.start();
    run.put({430, kGround});
    run.run(40, right());  // up to her speed, in her time
    const float speed = run.nova().config().maxRunSpeed;
    CHECK(std::abs(run.nova().vel.x - speed) < 1.0f);
    const float x0 = run.nova().box.x;
    run.run(30, right());  // a quarter of a second: half the way
    CHECK(std::abs((run.nova().box.x - x0) - speed * 0.25f * 0.5f) < 2.0f);
    run.run(260, right());  // out again: her own speed
    CHECK(run.nova().box.x > 600.0f);
    CHECK(std::abs(run.nova().vel.x - speed) < 1.0f);
    CHECK(replayHolds(lab, {pattern(500, 13)}));
}

TEST_CASE("clockwork H6: a flash vine grows, forms a ladder (or a bridge) for a moment, withers and grows again") {
    Lab lab;
    const std::string v = lab.add("flash_vine", {496, 640, 16, 160}, {{"grow", 0.8}, {"hold", 1.6}, {"wither", 0.6}, {"rest", 1.2}});
    const std::string b = lab.add("flash_vine", {700, 700, 96, 16}, {{"form", "bridge"}, {"grow", 0.5}, {"hold", 1.0}, {"wither", 0.5}, {"rest", 1.0}});
    lab.start();
    auto* vine = lab.get<FlashVineEntity>(v);
    CHECK(vine->grownAt(0.4f) > 0.2f && vine->grownAt(0.4f) < 0.8f);
    CHECK(vine->grownAt(1.5f) == 1.0f && vine->grownAt(3.5f) == 0.0f);
    lab.put({504, kGround});
    lab.run(120);  // 1 s: grown
    lab.run(30, keys({Action::MoveUp}, 0, -127));
    CHECK(lab.nova().state() == PlayerState::Climb);
    CHECK(lab.nova().feet().y < kGround - 10.0f);
    lab.run(200, keys({Action::MoveUp}, 0, -127));  // it withers under her: she falls
    CHECK(lab.nova().state() != PlayerState::Climb);
    // The bridge holds while grown, and drops whoever stands on it when it withers.
    Lab br;
    const std::string b2 = br.add("flash_vine", {700, 700, 96, 16}, {{"form", "bridge"}, {"grow", 0.5}, {"hold", 1.0}, {"wither", 0.5}, {"rest", 1.0}});
    br.start();
    br.run(70);
    br.put({720, 700});
    br.run(30);
    CHECK(br.nova().grounded() && std::abs(br.nova().feet().y - 700.0f) < 1.0f);
    br.run(170);
    CHECK(br.nova().feet().y > 720.0f);
    (void)b;
    (void)b2;
    CHECK(replayHolds(lab, {pattern(600, 17)}, [](Lab& l) { l.put({504, kGround}); }));
}

TEST_CASE("clockwork H7: a bud opens into a platform when Nova comes near, withers after a while, then grows again") {
    Lab lab;
    const std::string b = lab.add("bud", {600, 720, 48, 16}, {{"radius", 80}, {"stay", 1.0}, {"regrow", 1.0}});
    lab.start();
    auto* bud = lab.get<BudEntity>(b);
    lab.run(30);
    CHECK(bud->phase() == BudEntity::Phase::Closed);
    lab.put({580, kGround});
    lab.run(2);
    CHECK(bud->phase() == BudEntity::Phase::Opening);
    lab.run(40);
    CHECK(bud->phase() == BudEntity::Phase::Open);
    lab.put({620, 720});
    lab.run(10);
    CHECK(lab.nova().grounded() && std::abs(lab.nova().feet().y - 720.0f) < 1.0f);
    lab.run(180);
    CHECK(bud->phase() == BudEntity::Phase::Regrowing);
    CHECK(lab.nova().feet().y > 740.0f);  // it gave way
    lab.put({1500, kGround});
    lab.run(130);
    CHECK(bud->phase() == BudEntity::Phase::Closed);
    CHECK(replayHolds(lab, {pattern(600, 19)}, [](Lab& l) { l.put({500, kGround}); }));
}

TEST_CASE("clockwork H8: invading thorns advance once an event sets them off, stop at their end, hurt, and start again after a fall") {
    Lab lab;
    const std::string trig = lab.add("trigger", {700, 600, 32, 200});
    const std::string th = lab.add("thorn_wall", {400, 672, 32, 128}, {{"dx", 192}, {"speed", 96}, {"damage", 1}});
    lab.event(trig, "enter", "activate", th);
    lab.start();
    auto* t = lab.get<ThornWallEntity>(th);
    lab.run(60);
    CHECK(t->box.x == 400.0f && !t->moving());
    lab.put({716, kGround});
    lab.run(2);
    CHECK(t->moving());
    lab.put({1200, kGround});
    lab.run(300);
    CHECK(std::abs(t->box.x - 592.0f) < 0.01f && !t->moving());  // its end
    const int hp = lab.nova().health;
    lab.put({600, kGround});
    lab.run(3);
    CHECK(lab.nova().health < hp);
    CHECK(replayHolds(lab, {pattern(600, 23)}, [](Lab& l) { l.put({600, kGround}); }));
}

TEST_CASE("clockwork H8, 2.219: hidden thorns are neither there nor harmful at rest, come out when set off, vanish at their end") {
    Lab lab;
    const std::string trig = lab.add("trigger", {900, 600, 32, 200});
    const std::string th = lab.add("thorn_wall", {400, 672, 32, 128}, {{"dx", 192}, {"speed", 96}, {"damage", 1}, {"hidden", true}});
    lab.event(trig, "enter", "activate", th);
    lab.start();
    auto* t = lab.get<ThornWallEntity>(th);
    const int hp = lab.nova().health;
    lab.put({416, kGround});  // standing where they wait: nothing
    lab.run(60);
    CHECK(t->asleep());
    CHECK(lab.nova().health == hp);
    lab.put({916, kGround});
    lab.run(2);
    CHECK(t->moving());
    CHECK(!t->asleep());
    lab.put({1400, kGround});
    lab.run(20);
    lab.put({t->box.x + 16.0f, kGround});  // in their way: hurt
    lab.run(3);
    CHECK(lab.nova().health < hp);
    lab.put({1400, kGround});
    lab.run(300);
    CHECK(std::abs(t->box.x - 592.0f) < 0.01f && t->asleep());  // their end: gone
    const int now = lab.nova().health;
    lab.put({608, kGround});
    lab.run(3);
    CHECK(lab.nova().health == now);
    CHECK(replayHolds(lab, {pattern(600, 31)}, [](Lab& l) { l.put({916, kGround}); }));
}

TEST_CASE("clockwork H9: a carrying snowflake comes down slowly with Nova on it, melts at the bottom and forms again at the top") {
    Lab lab;
    const std::string s = lab.add("snowflake", {600, 600, 48, 16}, {{"fall", 160}, {"speed", 40}, {"respawn", 0.5}, {"sway", 0}});
    lab.start();
    auto* f = lab.get<SnowflakeEntity>(s);
    lab.put({624, f->box.y});
    lab.run(3);
    const float y0 = lab.nova().feet().y;
    lab.run(120);
    CHECK(lab.nova().grounded());
    CHECK(std::abs((lab.nova().feet().y - y0) - 40.0f) < 3.0f);
    bool there = true;
    float form = 0.0f;
    f->posAt(4.2f, there, form);
    CHECK(!there);  // melted, forming again at the top
    CHECK(f->posAt(4.6f, there, form).y < 606.0f && there);
    CHECK(replayHolds(lab, {pattern(700, 29)}, [s](Lab& l) { l.put({624, l.w->entity(s)->box.y}); }));
}

TEST_CASE("clockwork H10: a frozen hourglass struck freezes enemies, shots and platforms around it; a frozen shot is a harmless step") {
    Lab lab;
    const std::string hg = lab.add("frozen_hourglass", {588, 768, 24, 32}, {{"radius", 200}, {"duration", 2.0}});
    const std::string mp = lab.add("moving_platform", {700, 700, 48, 16}, {{"dx", 128}, {"speed", 80}, {"wait", 0.0}});
    lab.start();
    lab.put({570, kGround});
    lab.nova().facing = 1.0f;
    lab.run(2, keys({Action::Attack}));
    lab.run(10);
    auto* h = lab.get<FrozenHourglassEntity>(hg);
    CHECK(h->freezing());
    CHECK(lab.fired(hg, "frozen"));
    const float px = lab.w->entity(mp)->box.x;
    Projectile p;
    p.pos = p.prevPos = {500, 784};
    p.vel = {-200.0f, 0.0f};
    p.life = 10.0f;
    lab.w->spawnProjectile(p);
    lab.run(2);
    const Vec2 shotAt = lab.w->projectiles()[0].pos;
    lab.put({500, shotAt.y - 4.0f - 1.0f - 3.0f});  // just above the frozen shot: she comes down onto it
    lab.run(30);
    CHECK(lab.w->entity(mp)->box.x == px);
    CHECK(lab.w->projectiles()[0].pos.x == shotAt.x);
    CHECK(lab.nova().grounded() && std::abs(lab.nova().feet().y - (shotAt.y - 5.0f)) < 0.6f);  // the shot is a step
    CHECK(lab.nova().health == lab.nova().maxHealth());
    lab.run(240);  // the time comes back
    CHECK(!h->freezing());
    CHECK(lab.w->entity(mp)->box.x != px);
    CHECK(replayHolds(lab, {pattern(600, 31)}, [](Lab& l) { l.put({570, kGround}); }));
}

TEST_CASE("clockwork H11: a loop brings what it holds back to its start every turn, never the players") {
    Lab lab;
    const std::string loop = lab.add("time_loop", {500, 600, 400, 200}, {{"period", 2.0}});
    const std::string cr = lab.add("crumble_platform", {560, 720, 48, 16}, {{"respawn", 0.0}});
    const std::string mp = lab.add("moving_platform", {700, 700, 48, 16}, {{"dx", 96}, {"speed", 60}, {"wait", 0.0}});
    const std::string en = lab.add("enemy", {820, 784, 16, 16}, {{"enemy", "glowmite"}, {"patrol", 0}});
    lab.start();
    lab.w->entity(cr)->handleAction(*lab.w, "break", Json::object());
    auto* spawn = lab.get<EnemySpawnEntity>(en);
    if (Enemy* e = spawn->enemy(*lab.w)) e->takeDamage(*lab.w, DamageInfo{100.0f});
    lab.put({1200, kGround});
    lab.run(100);
    CHECK(lab.get<CrumblePlatformEntity>(cr)->crumblePhase() == 2);
    const float moved = lab.w->entity(mp)->box.x;
    CHECK(moved > 710.0f);
    lab.run(160);  // past the turn (2 s)
    CHECK(lab.get<TimeLoopEntity>(loop)->turns() >= 1);
    CHECK(lab.fired(loop, "loop"));
    CHECK(lab.get<CrumblePlatformEntity>(cr)->crumblePhase() == 0);
    CHECK(spawn->enemyAlive(*lab.w));
    CHECK(lab.w->entity(mp)->box.x < moved);
    // Nova inside a turning loop stays where she is.
    Lab in;
    in.add("time_loop", {500, 600, 400, 200}, {{"period", 1.0}});
    in.start();
    in.put({700, kGround});
    in.run(100);
    const Vec2 at = in.nova().feet();
    in.run(40);
    CHECK(std::abs(in.nova().feet().x - at.x) < 0.01f);
    CHECK(replayHolds(lab, {pattern(700, 37)}, [](Lab& l) { l.put({600, kGround}); }));
}

TEST_CASE("clockwork H12: each turn of a loop, an echo of Nova plays her inputs of the turn before, holds a plate, is never hurt nor counted") {
    Lab lab;
    const std::string loop = lab.add("time_loop", {300, 500, 700, 300}, {{"period", 2.0}});
    lab.add("nova_echo", {320, 520, 24, 24}, {{"loop", loop}});
    const std::string door = lab.add("door", {1100, 736, 16, 64});
    const std::string plate = lab.add("pressure_plate", {450, 792, 32, 8}, {{"targets", door}});
    lab.start();
    lab.put({400, kGround});
    // Turn 1: Nova walks onto the plate's place… and on past it.
    for (int i = 0; i < 225; ++i) lab.step({i < 60 ? right() : (i < 200 ? InputFrame{} : left())});
    CHECK(lab.w->clockwork().echoes().empty());
    lab.put({900, kGround});
    lab.run(20);  // the turn (2 s): her echo appears where she came in
    CHECK(lab.w->clockwork().echoes().size() == 1);
    const EchoBody& e = lab.w->clockwork().echoes()[0];
    lab.run(60);
    CHECK(e.box.x > 440.0f);  // it walked right as she did
    bool pressed = false;
    for (int i = 0; i < 100; ++i) {
        lab.run(1);
        pressed = pressed || lab.get<PressurePlateEntity>(plate)->pressed();
    }
    CHECK(pressed);  // it stood on the plate (as she did at that moment of her turn)
    CHECK(lab.nova().health == lab.nova().maxHealth());
    CHECK(lab.w->teamSize() == 1);
    // A team: one echo per player who came in.
    Lab duo;
    const std::string l2 = duo.add("time_loop", {300, 500, 700, 300}, {{"period", 1.5}});
    duo.add("nova_echo", {320, 520, 24, 24}, {{"loop", l2}});
    duo.start(2);
    duo.put({400, kGround}, 0);
    duo.put({600, kGround}, 1);
    for (int i = 0; i < 200; ++i) duo.step({right(), left()});
    CHECK(duo.w->clockwork().echoes().size() == 2);
    CHECK(replayHolds(lab, {pattern(800, 41)}, [](Lab& l) { l.put({400, kGround}); }));
    Lab duo2;
    duo2.level = duo.level;
    CHECK(replayHolds(duo2, {pattern(500, 43), pattern(500, 47)}, [](Lab& l) {
        l.put({400, kGround}, 0);
        l.put({600, kGround}, 1);
    }));
}

TEST_CASE("clockwork H13: a pressure plate opens its targets while someone stands on it, closes them when they leave") {
    Lab lab;
    const std::string door = lab.add("door", {900, 736, 16, 64});
    const std::string plate = lab.add("pressure_plate", {600, 792, 32, 8}, {{"targets", door}});
    const std::string door2 = lab.add("door", {1000, 736, 16, 64});
    const std::string inv = lab.add("pressure_plate", {700, 792, 32, 8}, {{"targets", door2}, {"invert", true}});
    lab.start();
    auto* d = lab.get<DoorEntity>(door);
    auto* d2 = lab.get<DoorEntity>(door2);
    lab.run(5);
    CHECK(!d->isOpen() && d2->isOpen());
    lab.put({616, 792});
    lab.run(5);
    CHECK(d->isOpen());
    CHECK(lab.fired(plate, "pressed"));
    lab.put({400, kGround});
    lab.run(5);
    CHECK(!d->isOpen());
    CHECK(lab.fired(plate, "released"));
    lab.put({716, 792});
    lab.run(5);
    CHECK(!d2->isOpen());
    (void)inv;
    // A teammate weighs on it as well.
    Lab duo;
    duo.level = lab.level;
    duo.start(2);
    duo.put({300, kGround}, 0);
    duo.put({616, 792}, 1);
    duo.run(5);
    CHECK(duo.get<DoorEntity>(door)->isOpen());
    CHECK(replayHolds(lab, {pattern(500, 53)}, [](Lab& l) { l.put({560, kGround}); }));
}

TEST_CASE("clockwork H14: a rewind stone rises back into its place as Nova comes near: the bridge rebuilds under her feet") {
    Lab lab;
    const std::string s = lab.add("rewind_stone", {600, 700, 32, 16}, {{"drop", 96}, {"rise", 0.4}, {"radius", 64}});
    const std::string c = lab.add("rewind_stone", {800, 700, 32, 16}, {{"mode", "cycle"}, {"period", 2.0}, {"rise", 0.5}, {"drop", 64}});
    lab.start();
    auto* st = lab.get<RewindStoneEntity>(s);
    CHECK(st->box.y > 780.0f);  // fallen
    lab.run(30);
    CHECK(st->up() == 0.0f);
    lab.put({560, kGround});
    lab.run(80);
    CHECK(st->up() == 1.0f && st->box.y == 700.0f);
    lab.put({616, 690});
    lab.run(20);
    CHECK(lab.nova().grounded() && std::abs(lab.nova().feet().y - 700.0f) < 1.0f);
    auto* cy = lab.get<RewindStoneEntity>(c);
    float lo = 1.0f, hi = 0.0f;
    for (int i = 0; i < 240; ++i) {
        lab.run(1);
        lo = std::min(lo, cy->up());
        hi = std::max(hi, cy->up());
    }
    CHECK(lo == 0.0f && hi == 1.0f);  // its cycle
    CHECK(replayHolds(lab, {pattern(600, 59)}, [](Lab& l) { l.put({560, kGround}); }));
}

TEST_CASE("clockwork H15: rising rubble lifts Nova like a lift, hurts from below, and forms again at the bottom") {
    Lab lab;
    const std::string r = lab.add("rising_rubble", {600, 500, 32, 300}, {{"count", 2}, {"speed", 40}, {"damage", 1}});
    lab.start();
    auto* rb = lab.get<RisingRubbleEntity>(r);
    float shown = 0.0f;
    const Vec2 s0 = rb->stoneAt(0, 2.0f, shown);
    lab.run(240);  // at 2 s
    lab.put({616, s0.y - 80.0f * kSimDt * 0.0f});
    lab.run(3);
    const float y0 = lab.nova().feet().y;
    lab.run(60);
    CHECK(lab.nova().grounded());
    CHECK(y0 - lab.nova().feet().y > 15.0f);  // lifted
    // From below: a stone coming up into her head hurts her.
    Lab hit;
    const std::string r2 = hit.add("rising_rubble", {600, 500, 32, 300}, {{"count", 1}, {"speed", 60}, {"damage", 1}});
    hit.start();
    hit.run(240);
    auto* rb2 = hit.get<RisingRubbleEntity>(r2);
    const int hp = hit.nova().health;
    float sh = 0.0f;
    const Vec2 st = rb2->stoneAt(0, hit.w->time(), sh);
    hit.put({616, st.y + 48.0f});  // under it, her head in its jagged underside
    hit.nova().vel = {0.0f, -300.0f};
    hit.run(20);
    CHECK(hit.nova().health < hp);
    CHECK(replayHolds(lab, {pattern(600, 61)}, [](Lab& l) { l.put({616, kGround}); }));
}

TEST_CASE("clockwork H16: a suspended second freezes its zone (not the players) and its pages are platforms meanwhile") {
    Lab lab;
    const std::string sec = lab.add("suspended_second", {500, 500, 500, 300}, {{"frozen", 1.0}, {"running", 1.0}});
    const std::string page = lab.add("suspended_page", {600, 700, 32, 8}, {{"distance", 80}});
    const std::string mp = lab.add("moving_platform", {800, 650, 48, 16}, {{"dx", 96}, {"speed", 60}, {"wait", 0.0}});
    lab.start();
    auto* s = lab.get<SuspendedSecondEntity>(sec);
    CHECK(s->frozenNow());
    const float px = lab.w->entity(mp)->box.x;
    lab.put({616, 700});
    lab.run(60);
    CHECK(lab.w->entity(mp)->box.x == px);  // frozen
    CHECK(lab.nova().grounded() && std::abs(lab.nova().feet().y - 700.0f) < 1.0f);  // the page holds her
    lab.run(1, right());  // the players move
    lab.run(70);           // the time comes back: the page falls (and her with it)
    CHECK(!s->frozenNow());
    CHECK(lab.w->entity(mp)->box.x != px);
    CHECK(lab.w->entity(page)->box.y > 701.0f);
    lab.run(140);
    CHECK(s->frozenNow());
    CHECK(lab.w->entity(page)->box.y == 700.0f);  // back at its place
    CHECK(replayHolds(lab, {pattern(600, 67)}, [](Lab& l) { l.put({616, 700}); }));
}

TEST_CASE("clockwork H17: a hand turns about its axis: Nova runs on it, slides when it is too steep, never through it nor a wall") {
    Lab lab;
    const std::string h = lab.add("clock_hand", {792, 592, 16, 16}, {{"length", 200}, {"back", 32}, {"speed", 15}, {"angle", 80}, {"maxSlope", 35}});
    lab.start();
    auto* hand = lab.get<ClockHandEntity>(h);
    float y = 0.0f, slope = 0.0f;
    CHECK(hand->surfaceAt(900.0f, y, slope));
    lab.put({900, y});
    lab.run(3);
    CHECK(lab.nova().grounded());
    // Running up and down it.
    lab.run(30, left());
    CHECK(lab.nova().grounded());
    lab.run(30, right());
    CHECK(lab.nova().grounded());
    bool clean = true;
    float maxY = 0.0f;
    for (int i = 0; i < 600; ++i) {
        lab.run(1);
        clean = clean && !lab.inSolid();
        maxY = std::max(maxY, lab.nova().feet().y);
    }
    CHECK(clean);
    // The hand tipped past its slope: she slid off it to the ground.
    CHECK(std::abs(lab.nova().feet().y - kGround) < 1.0f);
    CHECK(replayHolds(lab, {pattern(700, 71)}, [h](Lab& l) {
        float yy = 0.0f, ss = 0.0f;
        l.get<ClockHandEntity>(h)->surfaceAt(900.0f, yy, ss);
        l.put({900, yy});
    }));
}

TEST_CASE("clockwork H18: the hours of a clock open or switch on its targets at some hours only") {
    CHECK(hourInWindow("3-5", 4) && !hourInWindow("3-5", 6) && hourInWindow("11-1", 12) && hourInWindow("9, 2", 2) && !hourInWindow("", 3));
    Lab lab;
    const std::string door = lab.add("door", {900, 736, 16, 64});
    const std::string laser = lab.add("laser", {1000, 700, 160, 16}, {{"active", false}});
    const std::string clock = lab.add("hour_clock", {600, 600, 48, 48}, {{"hour", 0.5}, {"start", 12}, {"targets", door + "@3-5, " + laser}, {"hours", "6-7"}, {"mode", "open"}});
    lab.start();
    auto* c = lab.get<HourClockEntity>(clock);
    auto* d = lab.get<DoorEntity>(door);
    CHECK(c->hourAt(0.0f) == 12 && c->hourAt(0.6f) == 1 && c->hourAt(1.6f) == 3);
    lab.run(160);  // 1.33 s: two o'clock
    CHECK(c->hour() == 2 && !d->isOpen());
    lab.run(40);  // 1.67 s: three
    CHECK(c->hour() == 3 && d->isOpen());
    CHECK(lab.fired(clock, "hour"));
    lab.run(180);  // 3.17 s: six
    CHECK(c->hour() == 6 && !d->isOpen());
    (void)laser;
    CHECK(replayHolds(lab, {pattern(900, 73)}));
}

TEST_CASE("clockwork: a level with every mechanism plays again to the bit, alone and as a team, and the editor's preview is its step") {
    Lab lab;
    const std::string g = lab.add("gear", {300, 600, 64, 64}, {{"speed", 45}});
    lab.add("gear", {364, 616, 32, 32}, {{"teeth", 6}, {"master", g}});
    lab.add("pendulum", {500, 400, 32, 160});
    lab.add("escapement", {640, 700, 48, 16});
    const std::string key = lab.add("winding_key", {700, 776, 16, 24}, {{"targets", g}});
    lab.add("time_field", {760, 600, 160, 200}, {{"factor", 1.6}});
    lab.add("flash_vine", {960, 640, 16, 160});
    lab.add("bud", {1000, 720, 48, 16});
    lab.add("thorn_wall", {1060, 700, 32, 100}, {{"active", true}, {"dx", 64}});
    lab.add("snowflake", {1150, 560, 32, 16});
    lab.add("frozen_hourglass", {1250, 768, 24, 32});
    const std::string loop = lab.add("time_loop", {1300, 600, 300, 200}, {{"period", 3.0}});
    lab.add("nova_echo", {1310, 610, 24, 24}, {{"loop", loop}});
    lab.add("pressure_plate", {1400, 792, 32, 8});
    lab.add("rewind_stone", {1650, 700, 32, 16});
    lab.add("rising_rubble", {1720, 500, 32, 300});
    const std::string sec = lab.add("suspended_second", {1780, 500, 200, 300});
    lab.add("suspended_page", {1800, 700, 32, 8}, {{"second", sec}});
    lab.add("clock_hand", {2020, 600, 16, 16}, {{"length", 120}});
    lab.add("hour_clock", {2100, 600, 48, 48});
    (void)key;
    CHECK(replayHolds(lab, {pattern(1500, 79)}));
    Lab duo;
    duo.level = lab.level;
    CHECK(replayHolds(duo, {pattern(900, 83), pattern(900, 89)}));
    // A raid's zone (three seats, raid mode): the same run twice, the same digests.
    auto raidRun = [&](Lab& l) {
        l.w = std::make_unique<GameWorld>(WorldServices{l.res, l.audio, l.content, nullptr, 0.0f, 1.0f}, WorldMode::Play);
        l.w->setTeamSize(3);
        l.w->setRaidMode(true);
        l.w->setKeysPerSlot(true);
        l.w->load(l.level);
        l.w->seedGameplay(levelSeed(l.level.id));
        l.team = 3;
        l.prev.assign(3, InputFrame{});
        const auto a = pattern(600, 97), b = pattern(600, 101), c = pattern(600, 103);
        std::vector<uint64_t> out;
        for (size_t t = 0; t < a.size(); ++t) {
            l.step({a[t], b[t], c[t]});
            if (t % 60 == 59) out.push_back(simulationStateHash(*l.w));
        }
        return out;
    };
    Lab raidA, raidB;
    raidA.level = raidB.level = lab.level;
    const auto ra = raidRun(raidA), rb = raidRun(raidB);
    CHECK(!ra.empty() && ra == rb);
    // The editor's preview: each mechanism as its step leaves it, nobody touching it.
    Lab a;
    a.level = lab.level;
    a.start();
    a.put({100, kGround});
    a.run(359);  // 3 s after the start step
    auto editor = std::make_unique<GameWorld>(WorldServices{a.res, a.audio, a.content, nullptr, 0.0f, 1.0f}, WorldMode::Editor);
    editor->load(a.level);
    const float t = a.w->time();
    for (auto& e : editor->entities()) {
        auto* c = dynamic_cast<ClockworkEntity*>(e.get());
        if (!c) continue;
        const std::string& ty = c->type();
        if (ty != "pendulum" && ty != "escapement" && ty != "snowflake" && ty != "clock_hand" && ty != "rising_rubble" && ty != "flash_vine")
            continue;  // (the gears: driven by the key, still in the game while its spring is flat)
        c->preview(*editor, t);
        const LevelEntity* live = a.w->entity(c->id());
        CHECK(live != nullptr);
        if (!live) continue;
        if (std::abs(live->box.x - c->box.x) > 0.6f || std::abs(live->box.y - c->box.y) > 0.6f)
            std::printf("  aperçu ≠ jeu : %s (%.1f, %.1f) / (%.1f, %.1f)\n", c->id().c_str(), c->box.x, c->box.y, live->box.x, live->box.y);
        CHECK(std::abs(live->box.x - c->box.x) <= 0.6f && std::abs(live->box.y - c->box.y) <= 0.6f);
        if (auto* hand = dynamic_cast<const ClockHandEntity*>(c)) CHECK(std::abs(hand->angleDeg() - static_cast<const ClockHandEntity*>(live)->angleDeg()) < 0.2f);
        if (auto* pend = dynamic_cast<const PendulumEntity*>(c)) CHECK(distance(pend->bob(), static_cast<const PendulumEntity*>(live)->bob()) < 0.6f);
    }
}
