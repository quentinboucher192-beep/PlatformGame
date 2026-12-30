#include "game/outremonde/ObjetsMonde.h"

#include <algorithm>
#include <format>

#include "engine/core/DetMath.h"
#include "game/gameplay/EntityFactory.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/BaseMonde.h"
#include "game/outremonde/Partie.h"

namespace cosmic::outremonde {

namespace {
template <typename T>
EntityFactory::Creator make() {
    return [](const LevelObject& o) { return std::make_unique<T>(o); };
}

const Color kKinds[] = {{255, 206, 120, 255}, {190, 215, 255, 255}, {125, 227, 255, 255}};
Color glowOf(const std::string& sorte) { return kKinds[sorte == "fer" ? 1 : sorte == "cristal" ? 2 : 0]; }
}  // namespace

void declarer(std::map<std::string, EntityFactory::Creator>& registry) {
    registry[kCoffre] = make<CoffreEntity>();
    registry[kObjet] = make<ObjetEntity>();
    registry[kSacTombe] = make<SacTombeEntity>();
    registry[kMarchand] = make<MarchandEntity>();
    registry[kCouronne] = make<CouronneEntity>();
    registry[kSerrure] = make<SerrureEntity>();
    declarerBase(registry);  // étape 4: the plot of the base and its hand
}

bool objetGarde(const LevelObject& o) { return o.type == kCoffre || o.type == kObjet; }

bool resteVisible(const LevelObject& o) { return o.type == kCoffre; }

std::vector<Pile> butin(const LevelObject& coffre) {
    std::vector<Pile> out;
    const Json b = jfield(coffre.props, "butin");
    if (!b.is_array()) return out;
    for (const Json& e : b)
        if (e.is_array() && e.size() == 2 && e[0].is_string() && e[1].is_number_integer() && e[1].get<int>() > 0)
            out.push_back({e[0].get<std::string>(), e[1].get<int>()});
    return out;
}

void appliquerObjets(LevelData& level, const Save& s) {
    for (LevelObject& o : level.objects)
        if (o.type == kCoffre && s.taken.contains(o.id)) o.props["ouvert"] = true;
    // The bags left on the ground: one object each, named by its place.
    const Etat e = Etat::fromJson(s.objets, 0);
    for (const Chute& c : e.chutes) {
        if (!level.bounds.contains({c.x, c.y - 1.0f})) continue;  // a bag left in another file of the world: it waits there
        LevelObject o;
        o.id = c.id();
        o.type = kSacTombe;
        o.layer = "gameplay";
        o.rect = Rect{c.x - 12.0f, c.y - 24.0f, 24.0f, 24.0f};
        if (!level.findObject(o.id)) level.objects.push_back(std::move(o));
    }
    // The crown of 99 lives, in the world of L'Outremonde only (it shows itself when the lives are there).
    if (jfield(level.metadata, "outremonde").is_object() && !level.findObject(kCouronne)) {
        LevelObject o;
        o.id = kCouronne;
        o.type = kCouronne;
        o.layer = "gameplay";
        o.z = 50;
        o.rect = Rect{0.0f, 0.0f, 32.0f, 32.0f};
        level.objects.push_back(std::move(o));
    }
    appliquerBase(level);  // étape 4: the hand of the base, where the world has a plot
}

// ------------------------------------------------------------------------------------------------------- a chest

void CoffreEntity::init(GameWorld& w) {
    sorte_ = obj_.propStr("sorte", "bois");
    if (sorte_ != "fer" && sorte_ != "cristal") sorte_ = "bois";
    ouvert_ = obj_.prop<bool>("ouvert", false);
    sprite_.load(w.resources(), "animations/outremonde_coffre.json", sorte_ + (ouvert_ ? "_ouvert" : "_ferme"));
}

void CoffreEntity::fixedUpdate(GameWorld&, float dt) {
    sprite_.anim.update(dt);
}

std::string sansCle(const std::string& sorte, const Partie* partie) {
    // Her keys lie in the bag she dropped with her last life: the world holds one key a chest, so « look elsewhere »
    // would be false. Said with the region where the bag waits.
    if (partie) {
        // The bag holding the chest's own key first; else one holding a skeleton key. What is named is what lies there.
        for (const std::string& wanted : {Partie::cle(sorte), std::string("passe")}) {
            for (const Chute& c : partie->etat.chutes) {
                const bool held = std::any_of(c.piles.begin(), c.piles.end(), [&](const Pile& p) { return !p.vide() && p.id == wanted; });
                if (!held) continue;
                const Objet* o = partie->catalogue().objet(wanted);
                const std::string name = o ? o->name : wanted;
                const std::string where = partie->regionDe({c.x, c.y - 8.0f});
                const char* chest = sorte == "fer" ? "Coffre en fer" : sorte == "cristal" ? "Coffre en cristal" : "Coffre en bois";
                if (where.empty()) return std::format("{} : ta clé ({}) est dans ton sac tombé. Va le reprendre.", chest, name);
                return std::format("{} : ta clé ({}) est dans ton sac tombé — {}. Va le reprendre.", chest, name, where);
            }
        }
    }
    if (sorte == "fer") return "Coffre en fer : il faut une Clé d'argent. Des coffres en bois en gardent, quelques salles aussi.";
    if (sorte == "cristal") return "Coffre en cristal : il faut une Clé de cristal. Des coffres en fer en gardent.";
    return "Coffre en bois : il faut une Clé de bronze. Il y en a par terre, dans d'autres salles.";
}

void CoffreEntity::interact(GameWorld& w) {
    Partie* p = w.outremonde.get();
    if (!p || ouvert_) return;
    if (!w.player().canTake()) {
        w.hint("Une ombre n'ouvre pas de coffre : reprends ta forme.", 3.0f);
        w.playSound("sounds/ui_back.wav", box.center(), 0.5f);
        return;
    }
    const Catalogue& cat = p->catalogue();
    const std::vector<Pile> loot = butin(obj_);
    if (p->etat.sac.compte(Partie::cle(sorte_)) + p->etat.sac.compte("passe") <= 0) {
        // Which key, and where it is found in the world as delivered (tools/levelgen/outremonde_om_objets.py, LIVRES).
        w.hint(sansCle(sorte_, p), 5.5f);
        w.playSound("sounds/ui_back.wav", box.center(), 0.5f);
        return;
    }
    // Everything it holds must fit before the key is spent (the key itself frees its slot when it is the last one).
    Conteneur essai = p->etat.sac;
    if (!essai.retirer(Partie::cle(sorte_), 1)) essai.retirer("passe", 1);
    for (const Pile& pile : loot)
        if (pile.id != "eclat" && !Partie::portee(pile.id) && essai.ajouter(cat, pile.id, pile.n) > 0) {  // the suit: worn, not bagged
            w.hint("Le sac est plein : fais de la place avant d'ouvrir ce coffre.", 3.2f);
            return;
        }
    if (!p->ouvrir(w, sorte_)) return;
    ouvert_ = true;
    w.player().setInvulnerable(kCoffreAbri);  // never hurt while she opens it, nor as she comes back from its opening
    // Open at once, without the world's own sound or burst: its opening is shown over the world, which waits under it
    // (ui/screens/OutremondeCoffre.cpp has the shaking, the burst and the sounds).
    sprite_.anim.play(sorte_ + "_ouvert", true);
    std::string list;
    for (const Pile& pile : loot) {
        p->donner(w, pile.id, pile.n);
        const Objet* o = cat.objet(pile.id);
        if (!o) continue;
        if (!list.empty()) list += ", ";
        list += pile.n > 1 ? std::format("{} × {}", o->name, pile.n) : o->name;
    }
    WorldMessage m;
    m.style = WorldMessage::Style::Secret;
    m.text = "Coffre ouvert !";
    m.duration = 3.6f;
    w.message(m);
    if (!list.empty()) w.hint(list, 3.6f);  // the Secret style draws no subtitle
    w.emit(id(), "collected");
    w.emit(id(), kButinCoffre);
}

void CoffreEntity::render(RenderContext& ctx) {
    sprite_.draw(ctx, box.bottomCenter());
    if (!ouvert_) {
        const float pulse = 0.75f + 0.25f * dmath::sin(ctx.time * 2.4f + box.x);
        ctx.lights.add(box.center(), 40.0f * pulse, glowOf(sorte_));
    }
}

// ------------------------------------------------------------------------------------------ an object lying there

void ObjetEntity::init(GameWorld& w) {
    const std::string what = obj_.propStr("objet");
    sprite_.load(w.resources(), "animations/outremonde_objets.json", what);
    if (obj_.prop<bool>("hidden", false)) {  // a guardian's gift: shown when she is beaten (Outremonde.cpp, bossDefeated)
        active = false;
        visible = false;
    }
}

bool ObjetEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action != "spawn") return false;
    if (active || removed) return true;
    active = true;
    visible = true;
    w.particles().emit("enemy_spawn", box.center(), 0.8f);
    w.playSound("sounds/collect_orb.wav", box.center(), 0.6f, 0.7f);
    return true;
}

void ObjetEntity::fixedUpdate(GameWorld&, float dt) {
    clock_ += dt;
    if (retry_ > 0.0f) retry_ -= dt;
    sprite_.anim.update(dt);
}

void ObjetEntity::onPlayerEnter(GameWorld& w) {
    Partie* p = w.outremonde.get();
    if (!p || removed || retry_ > 0.0f || !w.player().canTake()) {
        playerInside = false;  // looked at again at the next step
        return;
    }
    const Objet* o = p->catalogue().objet(obj_.propStr("objet"));
    const int n = std::max(1, obj_.prop<int>("n", 1));
    if (!o || p->donner(w, o->id, n) > 0) {
        // (An object in several pieces is taken whole or not at all: the world places them one by one.)
        if (o) w.hint("Le sac est plein.", 2.4f);
        retry_ = 2.5f;
        playerInside = false;
        return;
    }
    w.playSound("sounds/collect_relic.wav", box.center(), 0.7f, 1.3f);
    w.particles().emit("collect_shard", box.center(), 1.0f);
    if (!Partie::portee(o->id))  // the suit, the ember lantern: worn at once (Partie::donner says it)
        w.hint(n > 1 ? std::format("{} × {} : dans le sac.", o->name, n) : std::format("{} : dans le sac.", o->name), 2.6f);
    w.emit(id(), "collected");
    removed = true;
}

void ObjetEntity::render(RenderContext& ctx) {
    const Vec2 c = box.center() + Vec2{0.0f, dmath::sin(clock_ * 2.5f) * 2.0f};
    sprite_.draw(ctx, c);
    ctx.lights.add(c, 34.0f, {255, 226, 150, 255});
    ctx.r.drawWorldGlow(c, 11.0f, Color{255, 226, 150, 80});
}

// ------------------------------------------------------------------------------------------------------ a lock

void SerrureEntity::init(GameWorld& w) {
    objet_ = obj_.propStr("objet", "clecoeur");
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::Gate, this);
    sprite_.load(w.resources(), "animations/outremonde_serrure.json", "fermee");
}

void SerrureEntity::ouvrir(GameWorld& w) {
    ouverte_ = true;
    fondu_ = 1.0f;
    w.physics().setEnabled(collider_, false);
    w.playSound("sounds/door_open.wav", box.center(), 0.9f, 0.8f);
    w.particles().emit("heal_hearts", {box.center().x, box.bottom() - 40.0f}, 1.2f);
    w.shake(0.2f);
    w.emit(id(), "activate");
}

void SerrureEntity::fixedUpdate(GameWorld& w, float dt) {
    sprite_.anim.update(dt);
    fondu_ = std::max(0.0f, fondu_ - dt * 1.5f);
    rappel_ = std::max(0.0f, rappel_ - dt);
    if (ouverte_) return;
    Partie* p = w.outremonde.get();
    if (!p || !w.anyPlayerWhere([&](const Player& pl) { return pl.alive() && box.expanded(24.0f).intersects(pl.box); })) return;
    const Objet* o = p->catalogue().objet(objet_);
    const std::string nom = o ? o->name : objet_;
    if (p->etat.sac.compte(objet_) > 0) {
        ouvrir(w);
        w.hint(std::format("{} tourne dans la serrure : le passage s'ouvre.", nom), 3.4f);
        return;
    }
    if (rappel_ > 0.0f) return;
    rappel_ = 6.0f;
    const bool tombee = std::any_of(p->etat.chutes.begin(), p->etat.chutes.end(), [&](const Chute& c) {
        return std::any_of(c.piles.begin(), c.piles.end(), [&](const Pile& pi) { return !pi.vide() && pi.id == objet_; });
    });
    if (tombee) w.hint(std::format("Une serrure : ta {} est dans ton sac tombé. Va le reprendre.", nom), 3.6f);
    else if (o && !o->where.empty()) w.hint(std::format("Une serrure : il faut la {} ({}).", nom, o->where), 3.6f);
    else w.hint(std::format("Une serrure : il faut la {}.", nom), 3.6f);
}

void SerrureEntity::render(RenderContext& ctx) {
    // A column of heart stone tiled down the lock, its keyhole near the floor (where Nova stands); once opened, it fades.
    if (!sprite_.set || !sprite_.set->texture) return;
    const float a = ouverte_ && !ctx.editor ? fondu_ : 1.0f;
    if (a <= 0.0f) return;
    const auto* pierre = sprite_.set->clip("fermee");
    const auto* trou = sprite_.set->clip("serrure");
    if (!pierre) return;
    const int frame = std::max(0, sprite_.anim.frame());
    const Rect src = sprite_.set->frameRect(*pierre, frame % std::max(1, pierre->frameCount()));
    const Color tint = Color::white().withAlphaF(a);
    for (float y = box.y; y < box.bottom() - 0.5f; y += src.h) {
        const float h = std::min(src.h, box.bottom() - y);
        for (float x = box.x; x < box.right() - 0.5f; x += src.w) {
            const float wd = std::min(src.w, box.right() - x);
            const Rect s{src.x, src.y, wd, h};
            ctx.r.drawWorldTexture(*sprite_.set->texture, &s, {x, y, wd, h}, tint);
        }
    }
    const Vec2 at{box.center().x, std::max(box.y + 16.0f, box.bottom() - 40.0f)};
    if (trou) {
        const Rect ts = sprite_.set->frameRect(*trou, frame % std::max(1, trou->frameCount()));
        ctx.r.drawWorldTexture(*sprite_.set->texture, &ts, Rect::fromCenter(at, {ts.w, ts.h}), tint);
    }
    ctx.lights.add(at, 60.0f, {240, 160, 208, 255});
}

// ----------------------------------------------------------------------------------- the bag left on the ground

void SacTombeEntity::init(GameWorld& w) { sprite_.load(w.resources(), "animations/outremonde_sac.json", "idle"); }

void SacTombeEntity::fixedUpdate(GameWorld&, float dt) {
    if (retry_ > 0.0f) retry_ -= dt;
    sprite_.anim.update(dt);
}

void SacTombeEntity::onPlayerEnter(GameWorld& w) {
    Partie* p = w.outremonde.get();
    if (!p || removed || retry_ > 0.0f || !w.player().canTake()) {
        playerInside = false;
        return;
    }
    if (p->reprendre(w, id())) {
        w.playSound("sounds/collect_relic.wav", box.center(), 0.9f);
        w.particles().emit("collect_relic", box.center(), 1.0f);
        removed = true;
    } else {
        retry_ = 2.5f;  // what did not fit waits here
        playerInside = false;
    }
}

void SacTombeEntity::render(RenderContext& ctx) {
    sprite_.draw(ctx, box.bottomCenter());
    ctx.lights.add(box.center(), 52.0f, {242, 195, 107, 255});
}

// ------------------------------------------------------------------------------------------------ a shop's keeper

void MarchandEntity::init(GameWorld& w) {
    const std::string shop = obj_.propStr("boutique", "epicerie");
    boutique_ = Catalogue::jeu().rangBoutique(shop);
    // Written in full for each shop there is: tools/assets/code_refs.py does not guess a path built in pieces.
    sprite_.load(w.resources(),
                 shop == "epicerie"   ? "animations/outremonde_epicerie.json"
                 : shop == "brocante" ? "animations/outremonde_brocante.json"  // étape 4 (tools/assetgen/outremonde_base.py)
                 : shop == "cartographe" ? "animations/outremonde_cartographe.json"  // tools/assetgen/outremonde_boutiques.py
                 : shop == "ardoise" ? "animations/outremonde_ardoise.json"
                                      : "animations/outremonde_" + shop + ".json",
                 "idle");
}

void MarchandEntity::fixedUpdate(GameWorld& w, float dt) {
    sprite_.anim.update(dt);
    // Nova in front of the stall: the keeper greets her, and the shop sells (Partie::aLaBoutique).
    const bool here = playerInside && w.player().alive();
    if (here && w.outremonde && boutique_ >= 0) w.outremonde->pres(w, boutique_);
    const char* clip = here ? "salut" : "idle";
    if (sprite_.anim.current() != clip && sprite_.anim.has(clip)) sprite_.anim.play(clip, true);
}

void MarchandEntity::interact(GameWorld& w) {
    if (!w.outremonde || boutique_ < 0) return;
    w.outremonde->entrer(w, boutique_);
    w.emit(id(), kOuvrirBoutique);
}

void MarchandEntity::render(RenderContext& ctx) {
    sprite_.draw(ctx, box.bottomCenter());
    const float flick = 0.85f + 0.15f * dmath::sin(ctx.time * 5.0f);
    ctx.lights.add({box.center().x, box.bottom() - 44.0f}, 120.0f * flick, {255, 214, 130, 255});
}

// ------------------------------------------------------------------------------------ the crown of 99 lives

void CouronneEntity::init(GameWorld& w) { sprite_.load(w.resources(), "animations/outremonde_couronne.json", "idle"); }

void CouronneEntity::fixedUpdate(GameWorld& w, float dt) {
    const Partie* p = w.outremonde.get();
    const Player& nova = w.player();
    nova_ = &nova;
    portee_ = p && p->etat.vies >= kViesMax && nova.alive();
    box = Rect{nova.box.center().x - 16.0f, nova.box.y - 27.0f, 32.0f, 32.0f};  // over her head, whatever her form's size
    sprite_.anim.update(dt);
}

void CouronneEntity::render(RenderContext& ctx) {
    if (!portee_) return;
    // Where Nova is drawn at this image (between two steps), not where she was at the last one: at the Boule's speed
    // (300 px/s, on a gutter too) it would trail and jump. Always upright over her box, whichever way she turns.
    const Vec2 at = posee(ctx.alpha);
    sprite_.draw(ctx, at);
    ctx.lights.add({at.x, at.y - 16.0f}, 36.0f, {255, 226, 150, 255});
}

Vec2 CouronneEntity::posee(float alpha) const {
    if (!nova_) return box.bottomCenter();
    const Rect &a = nova_->prevBox, &b = nova_->box;
    const float dip = nova_->forme() == Forme::Boule ? 2.0f : 5.0f;  // in Nova's hair; just on top of the ball
    return {lerpf(a.center().x, b.center().x, alpha), lerpf(a.y, b.y, alpha) + dip};
}

}  // namespace cosmic::outremonde
