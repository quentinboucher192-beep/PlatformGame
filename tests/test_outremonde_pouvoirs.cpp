// L'Outremonde, its powers (docs/OUTREMONDE_POUVOIRS.md): found one by one, for good; the player chooses which ones Nova
// carries (Ordre::Pouvoir, an order on the inputs), at any moment — the world takes the choice at the first moment
// nothing is gained by it. The real world holds few tablets: a small level here holds six.

#include <algorithm>
#include <cstdlib>
#include <set>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "game/powers/PowerKeys.h"
#include "game/powers/Powers.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using outremonde::Commande;
using outremonde::Ordre;
using outremonde::Partie;
using outremonde::Save;

namespace {
constexpr float kDt = 1.0f / 120.0f;
using Ids = std::vector<std::string>;
const Ids kSix{"dash", "triple_jump", "shield", "time_slow", "air_dash", "wave"};

ContentDatabase& content() {
    static ContentDatabase c;
    static bool loaded = false;
    if (!loaded) {
        c.reload();
        loaded = true;
    }
    return c;
}

/// A flat ground (its top at 800), six tablets 200 pixels apart from x = 400, a wall of crystal a Dash breaks at 1800.
LevelData petitMonde() {
    LevelData l = LevelData::makeEmpty("om_pouvoirs", "Test", "sylvanox");
    l.intro.steps.clear();
    for (size_t i = 0; i < kSix.size(); ++i) {
        LevelObject o;
        o.id = "tablette_" + kSix[i];
        o.type = "power_unlock";
        o.layer = "gameplay";
        o.rect = {400.0f + 200.0f * static_cast<float>(i), 776, 24, 24};
        o.props = {{"power", kSix[i]}};
        l.objects.push_back(o);
    }
    LevelObject mur;
    mur.id = "mur";
    mur.type = "power_gate";
    mur.layer = "gameplay";
    mur.rect = {1800, 704, 32, 96};
    mur.props = {{"power", "dash"}};
    l.objects.push_back(mur);
    return l;
}

/// A visit of that level as GameScene sets it up: the save applied, the keys per slot, the rules.
struct Visite {
    ResourceManager res;
    AudioSystem audio;
    LevelData level = petitMonde();
    std::unique_ptr<GameWorld> w;
    std::shared_ptr<Partie> p = std::make_shared<Partie>();

    explicit Visite(const Save& s = {}, bool outremonde = true) {
        res.init(nullptr, &audio);
        const outremonde::Start st = outremonde::apply(level, s);
        w = std::make_unique<GameWorld>(WorldServices{res, audio, content(), nullptr, 0.0f, 1.0f}, WorldMode::Play);
        w->setKeysPerSlot(true);  // before the start powers are granted, as GameScene does
        CHECK(w->load(level));
        w->setTraining(true);
        w->startAt({100, 800});
        if (outremonde) {
            p->trouves = st.trouves;
            p->tablettes = st.tablettes;
            w->outremonde = p;
            p->demarrer(*w, 0);
        }
        step(30);
    }
    Player& nova() { return w->player(); }
    void step(int n = 1, const InputFrame& f = {}) {
        for (int i = 0; i < n; ++i) stepWorld(*w, f, kDt);
    }
    void order(Commande k) {
        InputFrame f;
        f.command = k.surPlace().pack();
        stepWorld(*w, f, kDt);
    }
    /// The order the tab gives for this power.
    void porter(const std::string& id, bool oui) {
        const auto it = std::find(p->trouves.begin(), p->trouves.end(), id);
        CHECK(it != p->trouves.end());
        if (it != p->trouves.end()) order(Commande::pouvoir(static_cast<int>(it - p->trouves.begin()), oui));
    }
    /// Nova set down on the ground at `x`, the world stepped until she stands.
    void poser(float x) {
        w->startAt({x, 800});
        step(30);
    }
    /// Nova in the air, high above `x`.
    void lacher(float x) {
        w->startAt({x, 500});
        step(2);
    }
    bool auSol(int max = 600) {
        for (int i = 0; i < max && !nova().grounded(); ++i) step();
        return nova().grounded();
    }
    Ids portes() {
        Ids out;
        for (const auto& pw : nova().powers()) out.push_back(pw->id());
        return out;
    }
    int dits(const std::string& text) {
        int n = 0;
        for (const WorldMessage& m : w->messages()) n += m.text == text ? 1 : 0;
        return n;
    }
    static InputFrame press(Action a) {
        PlayerInput in;
        in.pressed[static_cast<int>(a)] = true;
        in.held[static_cast<int>(a)] = true;
        return InputFrame::fromPlayerInput(in);
    }
};

Save sauve(Ids powers) {
    Save s;
    s.powers = std::move(powers);
    return s;
}
}  // namespace

TEST_CASE("outremonde pouvoirs: the save — the choice read back as written, the first four when never chosen, an empty choice kept, a hostile one cut down") {
    // Written and read back; a save of before has no key and writes none.
    {
        Save s = sauve(kSix);
        CHECK(!s.toJson().contains("equipped"));
        CHECK(!Save::fromJson(s.toJson()).equipes.has_value());
        s.equipes = Ids{"wave", "dash"};
        const Save back = Save::fromJson(s.toJson());
        CHECK(back.equipes.has_value());
        if (back.equipes) CHECK(*back.equipes == (Ids{"wave", "dash"}));
        CHECK(back.powers == kSix);
        s.equipes = Ids{};
        const Save none = Save::fromJson(s.toJson());
        CHECK(none.equipes.has_value());
        if (none.equipes) CHECK(none.equipes->empty());
    }
    // Never chosen: the first four found, in the order found; the level keeps four slots with six found.
    {
        LevelData l = petitMonde();
        const outremonde::Start st = outremonde::apply(l, sauve(kSix));
        CHECK(l.startPowers == (Ids{"dash", "triple_jump", "shield", "time_slow"}));
        CHECK(l.powerSlots() == 4);
        CHECK(st.trouves == kSix);
        Ids all = kSix;
        std::sort(all.begin(), all.end());
        CHECK(st.tablettes == all);
    }
    // Chosen: those, in that order. Everything put away: nothing carried.
    {
        LevelData l = petitMonde();
        Save s = sauve(kSix);
        s.equipes = Ids{"wave", "air_dash"};
        outremonde::apply(l, s);
        CHECK(l.startPowers == (Ids{"wave", "air_dash"}));
        LevelData l2 = petitMonde();
        s.equipes = Ids{};
        outremonde::apply(l2, s);
        CHECK(l2.startPowers.empty());
    }
    // A file changed by hand: a number, a name twice, a power not found, one this world does not give, six names.
    {
        Json j = sauve({"dash", "triple_jump", "shield", "time_slow", "air_dash", "grapple"}).toJson();
        j["equipped"] = Json::array({7, "dash", "dash", "wave", "grapple", std::string(80, 'x'), "shield", "time_slow", "air_dash", "triple_jump"});
        const Save s = Save::fromJson(j);
        CHECK(s.equipes.has_value());
        LevelData l = petitMonde();
        const outremonde::Start st = outremonde::apply(l, s);
        CHECK(l.startPowers == (Ids{"dash", "shield", "time_slow", "air_dash"}));  // wave: not found; grapple: not of this world
        CHECK(l.powerSlots() == 4);
        CHECK(st.trouves == (Ids{"dash", "triple_jump", "shield", "time_slow", "air_dash"}));
        // Not a list at all: as never chosen, and the key is not written back as it was.
        j["equipped"] = "dash";
        const Save odd = Save::fromJson(j);
        CHECK(!odd.equipes.has_value());
        CHECK(!odd.toJson().contains("equipped"));
    }
    // The world as shipped: its tablets, whatever the save says.
    {
        std::string err;
        auto l = outremonde::loadLevel(&err);
        CHECK(l.has_value());
        if (l) {
            Ids given;
            for (const LevelObject& o : l->objects)
                if (o.type == "power_unlock") given.push_back(o.propStr("power"));
            // And those of the world's other files (2.211: Tir chargé and Bouclier, in the second), named in « ailleurs ».
            for (const Json& p : l->metadata.value(Json::json_pointer("/outremonde/ailleurs/pouvoirs"), Json::array()))
                given.push_back(p.get<std::string>());
            std::sort(given.begin(), given.end());
            given.erase(std::unique(given.begin(), given.end()), given.end());
            const outremonde::Start st = outremonde::apply(*l, Save{});
            CHECK(st.tablettes == given);
            CHECK(std::find(given.begin(), given.end(), "dash") != given.end());
            CHECK(std::find(given.begin(), given.end(), "triple_jump") != given.end());
            CHECK(st.trouves.empty());
        }
    }
}

TEST_CASE("outremonde pouvoirs: the order — packed in an input, refused out of the list, a fifth power, nothing said over the world") {
    {
        const Commande k = Commande::unpack(Commande::pouvoir(5, true).surPlace().pack());
        CHECK(k.ordre == Ordre::Pouvoir);
        CHECK(static_cast<int>(k.ordre) == 48);
        CHECK(k.a == 5);
        CHECK(k.b == 1);
        CHECK(k.immobile);
        CHECK(Commande::unpack(Commande::pouvoir(0, false).pack()).b == 0);
    }
    Visite v(sauve(kSix));
    const Ids four{"dash", "triple_jump", "shield", "time_slow"};
    CHECK(v.portes() == four);
    CHECK(v.p->equipes == four);
    CHECK(v.p->trouves == kSix);
    (void)v.p->prendModifie();
    const float t = v.w->time();
    const size_t messages = v.w->messages().size();
    // Out of the list, already carried, already put away: nothing changes, nothing to save.
    v.order(Commande::pouvoir(6, true));
    v.order(Commande::pouvoir(200, false));
    v.porter("dash", true);
    v.porter("wave", false);
    CHECK(v.portes() == four);
    CHECK(!v.p->prendModifie());
    // A fifth: refused, and said to the tab only.
    const int avis = v.p->avisCompte();
    v.porter("wave", true);
    CHECK(v.portes() == four);
    CHECK(v.p->equipes == four);
    CHECK(v.p->avisCompte() == avis + 1);
    CHECK(v.p->avis() == "Tous tes emplacements sont pris : retire d'abord un pouvoir.");
    CHECK(!v.p->prendModifie());
    // Ten changes from the pause, feet on the ground: done at once, each one to save, the world's clock still, no message.
    for (int i = 0; i < 5; ++i) {
        v.porter("shield", false);
        CHECK(!v.nova().hasPower("shield"));
        CHECK(v.p->prendModifie());
        CHECK(v.p->avis() == "Retiré : Bouclier.");
        v.porter("wave", true);
        CHECK(v.nova().hasPower("wave"));
        CHECK(v.p->avis() == "Équipé : Onde énergétique.");
        v.porter("wave", false);
        v.porter("shield", true);
        CHECK(v.p->prendModifie());
    }
    CHECK(v.w->time() == t);
    CHECK(v.w->messages().size() == messages);
    CHECK(!v.p->pouvoirsEnAttente());
    // The order found never changes; what is carried is the choice, in the order chosen.
    CHECK(v.p->trouves == kSix);
    CHECK(v.portes() == (Ids{"dash", "triple_jump", "time_slow", "shield"}));
    CHECK(v.portes() == v.p->equipes);
    // Every slot keeps its own key.
    for (size_t i = 0; i < v.nova().powers().size(); ++i) {
        const Power& pw = *v.nova().powers()[i];
        if (pw.trigger() == PowerTrigger::SlotKey) CHECK(pw.key() == powerSlotAction(static_cast<int>(i)));
    }
    // Everything put away, then a power the tab never listed.
    for (const std::string& id : four) v.porter(id, false);
    CHECK(v.portes().empty());
    CHECK(v.p->equipes.empty());
}

TEST_CASE("outremonde pouvoirs: the fifth tablet — found for good, never a choice that stops the world; the campaign still asks") {
    {
        Visite v(sauve({"dash", "triple_jump", "shield", "time_slow"}));
        CHECK(v.portes().size() == 4);
        CHECK(v.w->entity("tablette_air_dash") != nullptr);
        v.poser(1212);  // on the tablet of the Ruée aérienne
        v.step(5);
        CHECK(!v.w->powerOffer().has_value());
        CHECK(v.w->entity("tablette_air_dash") == nullptr);
        CHECK(v.p->trouves == (Ids{"dash", "triple_jump", "shield", "time_slow", "air_dash"}));
        CHECK(v.portes() == (Ids{"dash", "triple_jump", "shield", "time_slow"}));
        CHECK(v.p->prendModifie());
        bool told = false;
        for (const WorldMessage& m : v.w->messages())
            if (m.style == WorldMessage::Style::Title) {
                told = m.subtitle == "Tous tes emplacements sont pris : équipe-le depuis la pause, onglet « Pouvoirs »." && m.power.empty();
            }
        CHECK(told);
        // … then carried in place of another, from the pause.
        v.porter("shield", false);
        v.porter("air_dash", true);
        CHECK(v.portes() == (Ids{"dash", "triple_jump", "time_slow", "air_dash"}));
    }
    // With a free slot: carried at once, its slot's key shown.
    {
        Visite v(sauve({"dash"}));
        v.poser(612);  // the tablet of the Triple saut
        v.step(5);
        CHECK(v.portes() == (Ids{"dash", "triple_jump"}));
        CHECK(v.p->equipes == (Ids{"dash", "triple_jump"}));
        CHECK(v.w->entity("tablette_triple_jump") == nullptr);
    }
    // A power put away in the air, then a tablet touched before the ground: the new one is found, chosen, and carried
    // once she stands — the one put away is gone by then.
    {
        Visite v(sauve({"dash", "triple_jump", "shield", "time_slow"}));
        v.lacher(1212);
        CHECK(!v.nova().grounded());
        v.porter("shield", false);
        CHECK(v.nova().hasPower("shield"));  // still: she is in the air
        CHECK(v.p->pouvoirsEnAttente());
        CHECK(v.auSol());
        v.step(5);
        CHECK(!v.w->powerOffer().has_value());
        CHECK(v.p->trouve("air_dash"));
        CHECK(v.portes() == (Ids{"dash", "triple_jump", "time_slow", "air_dash"}));
        CHECK(v.p->equipes == v.portes());
    }
    // The campaign (no rules of the Outremonde): the window « Lequel remplacer ? » as ever.
    {
        Save s = sauve({"dash", "triple_jump", "shield", "time_slow"});
        Visite v(s, false);
        v.poser(1212);
        v.step(5);
        CHECK(v.w->powerOffer().has_value());
        CHECK(v.w->entity("tablette_air_dash") != nullptr);
    }
}

TEST_CASE("outremonde pouvoirs: nothing is gained by changing — the cooldown kept, no jump given back in the air, a shield worn to its end, the Ruée counted") {
    // The Ralenti used, put away, carried again: what is left of its cooldown is still there.
    {
        Visite v(sauve(kSix));
        Power* slow = v.nova().power("time_slow");
        CHECK(slow != nullptr);
        if (slow) {
            v.nova().addEnergy(100.0f);
            slow->activate(v.nova(), *v.w);
            const float left = slow->cooldownRemaining();
            CHECK(left > 1.0f);
            v.porter("time_slow", false);
            CHECK(!v.nova().hasPower("time_slow"));
            v.porter("time_slow", true);
            Power* again = v.nova().power("time_slow");
            CHECK(again != nullptr);
            if (again) CHECK(again->cooldownRemaining() == left);  // the pause: no time went by
            // … and the time that goes by while it is put away counts.
            v.porter("time_slow", false);
            v.step(120);
            v.porter("time_slow", true);
            again = v.nova().power("time_slow");
            if (again) CHECK(again->cooldownRemaining() < left - 0.9f);
            if (again) CHECK(again->cooldownRemaining() > left - 1.2f);
        }
    }
    // The Triple saut put on in the air: not before the ground, then said once.
    {
        Save s = sauve(kSix);
        s.equipes = Ids{"dash"};
        Visite v(s);
        v.lacher(200);
        v.porter("triple_jump", true);
        const int avis = v.p->avisCompte();
        CHECK(!v.nova().hasPower("triple_jump"));
        CHECK(v.p->equipes == (Ids{"dash", "triple_jump"}));
        CHECK(v.p->avis() == "Ce sera fait dès que possible : pieds au sol, aucun pouvoir en cours.");
        CHECK(v.p->pouvoirsEnAttente());
        for (int i = 0; i < 20 && !v.nova().grounded(); ++i) {
            v.step();
            if (!v.nova().grounded()) CHECK(!v.nova().hasPower("triple_jump"));
        }
        CHECK(v.auSol());
        v.step(2);
        CHECK(v.nova().hasPower("triple_jump"));
        CHECK(!v.p->pouvoirsEnAttente());
        v.step(30);
        CHECK(v.dits("Tes pouvoirs sont prêts.") == 1);
        CHECK(v.p->avisCompte() == avis + 1);  // said once (a hint said again would only be made younger)
        CHECK(v.p->avis() == "Tes pouvoirs sont prêts.");
    }
    // Put away and on again before the ground: nothing to wait for, nothing said, the slots keep their order.
    {
        Visite v(sauve({"dash", "triple_jump", "shield", "time_slow"}));
        v.lacher(200);
        v.porter("dash", false);
        CHECK(v.p->pouvoirsEnAttente());
        v.porter("dash", true);
        CHECK(!v.p->pouvoirsEnAttente());
        CHECK(v.p->avis() == "Équipé : Dash.");
        CHECK(v.p->equipes == (Ids{"dash", "triple_jump", "shield", "time_slow"}));
        const int avis = v.p->avisCompte();
        CHECK(v.auSol());
        v.step(30);
        CHECK(v.p->avisCompte() == avis);
        CHECK(v.portes() == v.p->equipes);
    }
    // A power the world itself gives (an event, a trial that lends one) is found and chosen: the next change keeps it.
    {
        Visite v(sauve({"dash"}));
        v.nova().grantPower(*content().power("grapple"));
        v.step(2);
        CHECK(v.p->trouve("grapple"));
        v.porter("dash", false);
        CHECK(v.portes() == (Ids{"grapple"}));
    }
    // A shield put away while it protects: worn to its end, then gone.
    {
        Visite v(sauve(kSix));
        Power* shield = v.nova().power("shield");
        CHECK(shield != nullptr);
        if (shield) {
            v.nova().addEnergy(100.0f);
            shield->activate(v.nova(), *v.w);
            CHECK(shield->active());
            v.porter("shield", false);
            CHECK(v.nova().hasPower("shield"));
            CHECK(v.p->pouvoirsEnAttente());
            v.step(60);
            CHECK(v.nova().hasPower("shield"));  // half a second: it still protects
            v.step(600);
            CHECK(!v.nova().hasPower("shield"));
            CHECK(!v.nova().shieldActive());
            CHECK(v.dits("Tes pouvoirs sont prêts.") == 1);
        }
    }
    // The Ruée aérienne put on, feet on the ground: two Dash from the first jump; put away: one again.
    {
        Save s = sauve(kSix);
        s.equipes = Ids{"dash"};
        Visite v(s);
        const auto* dash = dynamic_cast<const DashPower*>(v.nova().power("dash"));
        CHECK(dash != nullptr);
        if (dash) {
            CHECK(dash->airUsesLeft() == 1);
            v.porter("air_dash", true);
            v.step(2);
            dash = dynamic_cast<const DashPower*>(v.nova().power("dash"));
            CHECK(dash && dash->airUsesLeft() == 2);
            // … and still two once she has left the ground.
            v.step(1, Visite::press(Action::Jump));
            v.step(12);
            CHECK(!v.nova().grounded());
            CHECK(dash && dash->airUsesLeft() == 2);
            CHECK(v.auSol());
            v.step(2);
            v.porter("air_dash", false);
            v.step(2);
            dash = dynamic_cast<const DashPower*>(v.nova().power("dash"));
            CHECK(dash && dash->airUsesLeft() == 1);
        }
    }
    // Nova fallen: the choice is noted and saved, for the next visit.
    {
        Visite v(sauve(kSix));
        v.nova().kill(*v.w);
        v.step(2);
        CHECK(!v.nova().alive());
        (void)v.p->prendModifie();
        v.porter("shield", false);
        CHECK(v.p->equipes == (Ids{"dash", "triple_jump", "time_slow"}));
        CHECK(v.p->prendModifie());
    }
}

TEST_CASE("outremonde pouvoirs: a guardian's fight does not forbid the change (« à tout moment »)") {
    Visite v(sauve(kSix));
    Enemy* e = v.w->spawnEnemy("sentinel", {2000, 800}, true);
    CHECK(e != nullptr);
    if (e) {
        v.w->startBoss(*e);
        CHECK(v.w->activeBoss() != nullptr);
        v.porter("shield", false);
        v.porter("wave", true);
        CHECK(v.portes() == (Ids{"dash", "triple_jump", "time_slow", "wave"}));
    }
    // Nor does a form: Mini keeps the powers, and the choice changes there as well.
    v.nova().setFormes(*v.w, outremonde::formeBit(outremonde::Forme::Mini), outremonde::Forme::Nova);
    if (v.nova().takeForme(*v.w, outremonde::Forme::Mini, true)) {
        v.step(30);
        CHECK(v.nova().forme() == outremonde::Forme::Mini);
        CHECK(v.portes() == v.p->equipes);
        v.porter("wave", false);
        v.porter("shield", true);
        CHECK(v.auSol());
        v.step(2);
        CHECK(v.portes() == (Ids{"dash", "triple_jump", "time_slow", "shield"}));
        CHECK(v.portes() == v.p->equipes);
    } else {
        std::printf("  la forme Mini n'a pas été prise\n");
        CHECK(false);
    }
}

TEST_CASE("outremonde pouvoirs: the wall of crystal says to put the Dash on when it is found and not carried") {
    const std::string ancien = "Ce cristal est trop solide... un Dash pourrait le briser.";
    const std::string neuf = "Tu as le pouvoir qu'il faut : équipe-le depuis la pause, onglet « Pouvoirs ».";
    auto frapper = [](Visite& v, const std::string& power) {
        auto* mur = v.w->entity("mur");
        CHECK(mur != nullptr);
        return mur ? mur->onPowerHit(*v.w, power, mur->box) : false;
    };
    // Not found: the hint of ever.
    {
        Visite v(sauve({}));
        CHECK(!frapper(v, "melee"));
        CHECK(v.dits(ancien) == 1);
        CHECK(v.dits(neuf) == 0);
    }
    // Found, put away: where to put it on. Carried again: the wall breaks.
    {
        Save s = sauve({"dash", "wave"});
        s.equipes = Ids{"wave"};
        Visite v(s);
        CHECK(!v.nova().hasPower("dash"));
        CHECK(!frapper(v, "melee"));
        CHECK(v.dits(neuf) == 1);
        CHECK(v.dits(ancien) == 0);
        v.porter("dash", true);
        CHECK(v.nova().hasPower("dash"));
        CHECK(frapper(v, "dash"));
    }
}

TEST_CASE("outremonde pouvoirs: on a mount — a shield put away is ended at once, nothing of it left on Nova") {
    Visite v(sauve({"dash", "shield"}));
    const EnemyDefinition* monture = nullptr;
    for (const EnemyDefinition* d : content().enemies())
        if (d && d->mount && !monture) monture = d;
    CHECK(monture != nullptr);
    Power* shield = v.nova().power("shield");
    CHECK(shield != nullptr);
    if (!monture || !shield) return;
    v.nova().addEnergy(100.0f);
    shield->activate(v.nova(), *v.w);
    CHECK(shield->active());
    CHECK(v.nova().shieldActive());
    CHECK(v.nova().mountUp(*v.w, std::make_shared<const EnemyDefinition>(*monture), monture->mount->hp, monture->mount->stamina, v.nova().feet(), 1.0f));
    v.step(2);
    CHECK(v.nova().mounted());
    if (!v.nova().mounted()) return;
    v.porter("shield", false);
    for (int i = 0; i < 240 && v.nova().hasPower("shield"); ++i) v.step();  // the ground under the mount, at the latest
    CHECK(v.nova().mounted());  // no key reaches the powers there: the change does not wait for the shield's end
    CHECK(!v.nova().hasPower("shield"));
    CHECK(!v.nova().shieldActive());  // ended (Power::cancel), not left on her for the rest of the visit
    CHECK(v.portes() == (Ids{"dash"}));
}

TEST_CASE("outremonde pouvoirs: what the world gives and takes back — a power put away handed again stays, a loan taken back is not given again") {
    // Found, put away, then given again by the world (an event's « givePower »): chosen again, the next change keeps it.
    {
        Visite v(sauve({"dash", "shield", "wave"}));
        v.porter("shield", false);
        CHECK(v.portes() == (Ids{"dash", "wave"}));
        v.nova().grantPower(*content().power("shield"));  // what EventSystem does
        v.step();
        CHECK(v.p->equipes == (Ids{"dash", "wave", "shield"}));
        v.porter("wave", false);
        v.step(2);
        CHECK(v.portes() == (Ids{"dash", "shield"}));
        CHECK(v.p->trouves == (Ids{"dash", "shield", "wave"}));
    }
    // … the same while a change waits for the ground: what is given is not what leaves.
    {
        Visite v(sauve({"dash", "shield", "wave"}));
        v.porter("shield", false);
        v.lacher(200);
        v.porter("wave", false);
        CHECK(v.p->pouvoirsEnAttente());
        v.nova().grantPower(*content().power("shield"));
        v.step();
        CHECK(v.auSol());
        v.step(2);
        CHECK(v.portes() == (Ids{"dash", "shield"}));
        CHECK(v.p->equipes == (Ids{"dash", "shield"}));
    }
    // A power the world lends (never found on a tablet): found and chosen while she has it; taken back, it is neither
    // — the next change does not give it again.
    {
        Visite v(sauve({"dash"}));
        v.nova().grantPower(*content().power("wave"));
        v.step();
        CHECK(v.p->trouve("wave"));
        CHECK(v.p->equipes == (Ids{"dash", "wave"}));
        v.nova().removePower("wave");
        v.step();
        CHECK(!v.p->trouve("wave"));
        CHECK(v.p->equipes == (Ids{"dash"}));
        v.porter("dash", false);
        v.porter("dash", true);
        v.step(2);
        CHECK(v.portes() == (Ids{"dash"}));
    }
    // A power found on a tablet and taken from her by the world: still found, no longer carried until she chooses it.
    {
        Visite v(sauve({"dash", "shield"}));
        v.nova().removePower("shield");
        v.step();
        CHECK(v.p->trouve("shield"));
        CHECK(v.p->equipes == (Ids{"dash"}));
        v.porter("dash", false);
        v.step(2);
        CHECK(v.portes().empty());
        v.porter("shield", true);
        v.step(2);
        CHECK(v.portes() == (Ids{"shield"}));
    }
}

TEST_CASE("outremonde pouvoirs: a hit-stop holds the cooldown of a power put away, as it holds a carried one's") {
    Visite v(sauve(kSix));
    Power* slow = v.nova().power("time_slow");
    CHECK(slow != nullptr);
    if (!slow) return;
    v.nova().addEnergy(100.0f);
    slow->activate(v.nova(), *v.w);
    const float left = slow->cooldownRemaining();
    CHECK(left > 1.0f);
    // Carried: the steps of a hit-stop are no time for it.
    v.w->hitStop(0.5f);
    v.step(30);
    CHECK(slow->cooldownRemaining() == left);
    // Put away: the same.
    v.porter("time_slow", false);
    CHECK(!v.nova().hasPower("time_slow"));
    v.step(20);
    v.porter("time_slow", true);
    Power* again = v.nova().power("time_slow");
    CHECK(again != nullptr);
    if (again) CHECK(again->cooldownRemaining() == left);
}

TEST_CASE("outremonde pouvoirs: a power a thief holds — put away and on again, the theft goes on and ends as it would have") {
    Visite v(sauve({"dash", "shield"}));
    v.nova().stealPower("shield", 2.0f, 7);
    CHECK(v.nova().powerStolen("shield"));
    v.porter("shield", false);
    CHECK(!v.nova().hasPower("shield"));
    v.porter("shield", true);
    CHECK(v.nova().hasPower("shield"));
    CHECK(v.nova().powerStolen("shield"));  // carried again, still out of reach
    CHECK(v.p->equipes == (Ids{"dash", "shield"}));
    v.step(300);
    CHECK(!v.nova().powerStolen("shield"));
    CHECK(v.portes() == (Ids{"dash", "shield"}));
}

#ifdef _WIN32
#define COSMIC_OMT_NULL "NUL"
#else
#define COSMIC_OMT_NULL "/dev/null"
#endif

TEST_CASE("outremonde pouvoirs: the plan of the tablets (tools/levelgen/outremonde_tablettes.py --check) holds — every door opens with what its way gives, each power once, the three delivered where they are") {
    if (std::system("python3 -c \"import json\" > " COSMIC_OMT_NULL " 2>&1") != 0) {
        std::printf("  (python3 absent : vérification du plan des tablettes sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/levelgen/outremonde_tablettes.py --check > " COSMIC_OMT_NULL " 2>&1") == 0);
    // The check is not a formality: a plan whose door asks for what lies behind it is refused, and so is a power
    // placed twice (the plan's own data, changed in memory).
    const char* casse =
        "python3 -c \"import sys; sys.path.insert(0, 'tools/levelgen'); import outremonde_tablettes as t; "
        "g = t.TABLETTES['sables'].pop(); t.TABLETTES['forge'].append(g); sys.exit(0 if t.verifier() else 1)\" > " COSMIC_OMT_NULL " 2>&1";
    CHECK(std::system(casse) == 0);
    const char* deuxFois =
        "python3 -c \"import sys; sys.path.insert(0, 'tools/levelgen'); import outremonde_tablettes as t; "
        "t.TABLETTES['ciel'].append(dict(t.TABLETTES['racines'][0], livree=None)); sys.exit(0 if t.verifier() else 1)\" > " COSMIC_OMT_NULL " 2>&1";
    CHECK(std::system(deuxFois) == 0);
    const char* deplacee =
        "python3 -c \"import sys; sys.path.insert(0, 'tools/levelgen'); import outremonde_tablettes as t; "
        "t.TABLETTES['racines'][1]['livree'] = 'r0_0'; sys.exit(0 if t.verifier() else 1)\" > " COSMIC_OMT_NULL " 2>&1";
    CHECK(std::system(deplacee) == 0);
}

TEST_CASE("outremonde pouvoirs: nineteen tablets in the world — every power with a key has one of its own on the keyboard; past ten the pad's buttons are shared") {
    // The world as the plan fills it: one tablet for each power of the game.
    LevelData l = LevelData::makeEmpty(outremonde::kLevelId, "Test", "sylvanox");
    int avecTouche = 0;
    for (const PowerDefinition* def : content().powers()) {
        LevelObject o;
        o.id = "tablette_" + def->id;
        o.type = "power_unlock";
        o.layer = "gameplay";
        o.rect = {400.0f, 776, 24, 24};
        o.props = {{"power", def->id}};
        l.objects.push_back(o);
        avecTouche += powerUsesKey(*def) ? 1 : 0;
    }
    CHECK(content().powers().size() == 19);  // the plan places nineteen: a twentieth power asks for its tablet
    const PowerKeyMap m = levelPowerKeys(l, content(), InputBindings::defaults(), nullptr);
    CHECK(static_cast<int>(m.powers.size()) == avecTouche);
    std::set<int> touches;
    int sansTouche = 0, sansBouton = 0;
    for (const ResolvedPowerKey& r : m.powers) {
        if (r.key == SDL_SCANCODE_UNKNOWN) {
            ++sansTouche;
            std::printf("  sans touche au clavier : %s (demandée par la commande « %s »)\n", r.power.c_str(), r.keyCommand.c_str());
        } else {
            CHECK(touches.insert(static_cast<int>(r.key)).second);  // never one key for two powers
        }
        sansBouton += r.pad.kind == PadBinding::Kind::None ? 1 : 0;
    }
    std::printf("  %d pouvoirs à touche sur %zu ; clavier : %d sans touche ; manette : %d sans bouton, boutons partagés : %s\n", avecTouche,
                content().powers().size(), sansTouche, sansBouton, m.sharedPad ? "oui" : "non");
    CHECK(sansTouche == 0);
    CHECK(m.sharedPad == padsShared(static_cast<size_t>(avecTouche)));
    if (!m.sharedPad) CHECK(sansBouton == 0);
}
