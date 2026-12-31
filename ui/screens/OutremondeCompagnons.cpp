#include "ui/screens/OutremondeCompagnons.h"

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/rendering/Renderer.h"
#include "game/gameplay/HudFade.h"

#include <algorithm>
#include <cmath>
#include <format>

#include "engine/animation/Animation.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/companion/Companion.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/Partie.h"
#include "game/player/Player.h"
#include "ui/screens/PauseMenu.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

using outremonde::Role;
using outremonde::Worker;

namespace {
/// A sentence of the game with a companion's name in it (its first slot): the model in the language in use, the name as
/// its player wrote it — never translated (« Clé » is not « Key ») —, each other text translated whole, by itself (cut
/// with the rest, « Crache des braises sur l'ennemi… » read « … sur … » as a model). The model is translated with a
/// number in each slot (a part every model accepts), then the slots are filled; drawn as it stands (i18n::keep).
[[maybe_unused]] std::string slotText(const std::string& s) { return i18n::tr(s); }
std::string slotText(const char* s) { return i18n::tr(s); }
std::string slotText(int n) { return std::to_string(n); }

template <class... A>
std::string say(std::string_view model, const std::string& name, const A&... a) {
    const std::vector<std::string> parts{name, slotText(a)...};
    std::string fr(model);
    const auto stand = [](size_t i) { return std::to_string(90817260 + i); };
    for (size_t i = 0; i < parts.size(); ++i) {
        const std::string slot = "{" + std::to_string(i) + "}";
        if (const size_t at = fr.find(slot); at != std::string::npos) fr.replace(at, slot.size(), stand(i));
    }
    std::string out = i18n::tr(fr);
    for (size_t i = 0; i < parts.size(); ++i)
        if (const size_t at = out.find(stand(i)); at != std::string::npos) out.replace(at, stand(i).size(), parts[i]);
    return i18n::keep(std::move(out));
}


constexpr const char* kSheet = "animations/outremonde_compagnons.json";
constexpr const char* kNicheSheet = "animations/outremonde_niche.json";  // tools/assetgen/outremonde_niche.py
constexpr float kPi = 3.14159265f;

/// A frame of the roles' sheet: `clip` at `time` (a loop wraps, a one-shot stops after its last frame: false then).
bool frame(ResourceManager& res, const char* clip, float time, std::shared_ptr<Texture>& tex, Rect& src) {
    AnimationSetPtr set = res.animation(kSheet);
    const AnimationClip* c = set ? set->clip(clip) : nullptr;
    if (!c) {  // the niche's own sheet (sleep, call, arrive, collar)
        set = res.animation(kNicheSheet);
        c = set ? set->clip(clip) : nullptr;
    }
    if (!c || c->frameCount() <= 0) return false;
    tex = set->texturePath.empty() ? set->texture : res.texture(set->texturePath, false);  // smooth: it is turned and scaled
    if (!tex) return false;
    float u = std::max(0.0f, time);
    if (c->loop) u = std::fmod(u, std::max(0.001f, c->totalDuration()));
    else if (u >= c->totalDuration()) return false;
    int f = 0;
    while (f + 1 < c->frameCount() && u >= c->durations[static_cast<size_t>(f)]) u -= c->durations[static_cast<size_t>(f++)];
    src = set->frameRect(*c, f);
    return true;
}

/// `clip` centred on the world point `at`, `size` world pixels wide, turned by `angle` radians.
void fx(Renderer& r, ResourceManager& res, const WorldView& view, const char* clip, float time, Vec2 at, float size, float angle = 0.0f,
        float alpha = 1.0f, bool flipY = false) {
    std::shared_ptr<Texture> tex;
    Rect src;
    if (alpha <= 0.0f || !frame(res, clip, time, tex, src)) return;
    const Vec2 c = view.toScreen(at);
    const float s = size * view.scale;
    r.drawTexture(*tex, &src, {c.x - s * 0.5f, c.y - s * 0.5f, s, s}, Color::white().withAlphaF(alpha), BlendMode::Alpha, false, flipY,
                  angle * 180.0f / kPi);
}

float angleOf(Vec2 d) { return std::atan2(d.y, d.x); }

}  // namespace

void OutremondeCompanions::drawCollar(Renderer& r, ResourceManager& res, Vec2 centre, float size, float alpha) const {
    std::shared_ptr<Texture> tex;
    Rect src;
    if (alpha <= 0.0f || size <= 0.0f || !frame(res, "worn", t_, tex, src)) return;
    // Under its chin: the band as wide as its body, the medal hanging below (the frame's collar is 40 of its 64 px).
    const float s = size * 1.6f;
    r.drawTexture(*tex, &src, {centre.x - s * 0.5f, centre.y + size * 0.36f - s * 0.5f, s, s}, Color::white().withAlphaF(alpha), BlendMode::Alpha);
}

void OutremondeCompanions::start(GameWorld& w, Companion& c, bool shown, outremonde::Save& save, Kind kind) {
    roles_.clear();
    told_.clear();
    sensed_ = 0;
    w.blowGuard = nullptr;
    species_.clear();
    profile_ = &c;
    save_ = &save;
    persist_ = kind == Kind::Visit;
    answer_.clear();
    answers_ = 0;
    arrived_ = whistled_ = collared_ = -100.0f;
    // Her hatched companions (the niche, the whistle) and the roles their collars gave: conditions of the visit's start.
    std::vector<std::string> hatched;
    for (const outremonde::RoleInfo& r : outremonde::roles())
        if (kind != Kind::Trial && c.hatchedOf(r.species)) hatched.push_back(r.species);
    roles_.kennel(std::move(hatched));
    roles_.wear(save.companions);
    if (w.outremonde) {
        // The objects of the bag that are the companions' (étape 2): the treat one eats, the whistle that calls another.
        w.outremonde->autreUsage = [this, &save](GameWorld& world, const outremonde::Objet& o, std::string& avis) {
            if (o.usage == "sifflet") return whistle(world, save, avis);
            return o.usage == "friandise" && feed(save, avis);
        };
        w.outremonde->autreRefus = [this, &save](GameWorld& world, const outremonde::Objet& o) { return outremonde::refusAchat(world, roles_, save.companions, o); };
        w.outremonde->surOrdre(outremonde::Ordre::Compagnons, static_cast<outremonde::Ordre>(47),
                               [this, &save](GameWorld& world, outremonde::Commande k) { order(world, save, k); });
    }
    if (shown) roles_.start(c.species, save.companions.level(c.species));
    guard(w);
    list(save);
    if (!roles_.active()) return;
    name_ = c.displayName();
    species_ = c.species;
    const Worker& k = roles_.workers().front();
    if (const outremonde::RoleInfo* info = k.role != Role::None ? outremonde::roleInfo(k.role) : nullptr) {
        // Its name as written, its role and what it does translated whole, each by itself; the colon of the language.
        const char* colon = i18n::language() == Language::French ? " : " : ": ";
        // A « Porteuse » beside a bag already at its greatest has nothing to lend: the badge's words, not the « +6 » of her role.
        const bool full = k.role == Role::Porteuse && w.outremonde && w.outremonde->etat.capacite >= outremonde::kSacMax;
        w.hint(i18n::keep(name_ + " · " + i18n::tr(info->name) + colon + i18n::tr(full ? "Sac déjà au maximum" : info->text)), 6.0f);
    }
}

std::string OutremondeCompanions::nameOf(const std::string& species) const {
    if (profile_ && species == profile_->species) return profile_->displayName();
    std::string name;
    if (profile_ && profile_->stable.contains(species)) name = jget<std::string>(profile_->stable[species], "name", "");
    return name.empty() ? std::string(Companion::speciesOf(species).defaultName) : name;
}

void OutremondeCompanions::list(const outremonde::Save& save) {
    residents_.clear();
    const std::string along = roles_.active() ? roles_.workers().front().species : std::string();
    for (const std::string& species : roles_.hatched()) {
        const outremonde::RoleInfo* own = outremonde::roleOf(species);
        if (!own) continue;
        CompanionPose pose;
        if (profile_) {
            if (species == profile_->species) {
                pose = companionPose(*profile_);
            } else {  // the one of its stable, as it would be were it chosen
                Companion other = *profile_;
                other.choose(species);
                pose = companionPose(other);
            }
        }
        residents_.push_back({species, nameOf(species), save.companions.worn(species), own->role, save.companions.level(species), species == along,
                              save.companions.collars.count(species) > 0, pose});
    }
}

std::string OutremondeCompanions::residentLine(const Resident& o) const {
    const outremonde::RoleInfo* info = outremonde::roleInfo(o.role);
    if (!info) return i18n::keep(o.name);
    if (o.role == Role::Porteuse || o.role == Role::Copieur) return say("{0} · {1}", o.name, info->name);  // no level of their own
    return say("{0} · {1} · niveau {2}", o.name, info->name, o.level);
}

std::string OutremondeCompanions::answerText(outremonde::Appel a, const std::string& name) const {
    using outremonde::Appel;
    switch (a) {
        case Appel::Fait: {  // who comes, and what it does here
            const Worker* k = roles_.active() ? &roles_.workers().front() : nullptr;
            const outremonde::RoleInfo* info = k && k->role != Role::None ? outremonde::roleInfo(k->role) : nullptr;
            return info ? say("{0} te rejoint : {1}.", name, info->name) : say("{0} te rejoint.", name);
        }
        case Appel::PasLa: return i18n::tr("Approche-toi de la niche de ta base.");
        case Appel::Inconnu: return i18n::tr("Ce compagnon n'est pas encore éclos.");
        case Appel::PasAppris: return i18n::tr("Ce rôle ne s'apprend pas avec un collier.");
        case Appel::SansRole: return say("{0} n'a pas encore de rôle à changer : garde le collier pour un autre.", name);
        case Appel::DejaEquipe: return say("{0} porte déjà son collier.", name);
        case Appel::DejaLa: return say("{0} est déjà avec toi.", name);
        case Appel::Seul:
            return i18n::tr(roles_.hatched().empty() ? "Aucun compagnon à appeler : fais d'abord éclore un œuf."
                                                     : "Tu n'as qu'un compagnon : ton sifflet n'appelle personne d'autre.");
        case Appel::Personne: return i18n::tr("Aucun compagnon ne t'accompagne : appelle-en un d'abord.");
        case Appel::SansCollier: return say("{0} ne porte pas de collier : la Brocante en vend.", name);
        case Appel::DejaCeRole: return say("{0} a déjà ce rôle.", name);
        case Appel::SansMaitre: return i18n::tr("Aucun de tes compagnons éclos n'a ce rôle à lui apprendre.");
    }
    return {};
}

void OutremondeCompanions::order(GameWorld& w, outremonde::Save& save, outremonde::Commande k) {
    using outremonde::Appel;
    using outremonde::OrdreCompagnon;
    const auto& all = outremonde::roles();
    const bool known = k.a < all.size();
    Appel done = Appel::Inconnu;
    std::string text;
    switch (static_cast<OrdreCompagnon>(k.ordre)) {
        case OrdreCompagnon::Emmener: {
            done = outremonde::emmener(w, roles_, save.companions, k.a, false);
            text = answerText(done, known ? nameOf(all[k.a].species) : std::string());
            if (done == Appel::Fait) w.playSound("sounds/story_glow.wav", w.player().center(), 0.7f, 1.2f);
            break;
        }
        case OrdreCompagnon::Role: {
            const std::string who = roles_.active() ? nameOf(roles_.workers().front().species) : std::string();
            done = outremonde::apprendre(w, roles_, save.companions, k.a);
            if (done == Appel::Fait) {
                const Worker& now = roles_.workers().front();
                const outremonde::RoleInfo* own = outremonde::roleOf(now.species);
                const char* role = known ? all[k.a].name : "";
                text = own && own->role == now.role ? say("{0} reprend son rôle : {1}.", who, role) : say("{0} devient {1}.", who, role);
                collared_ = t_;
                w.playSound("sounds/ui_confirm.wav", w.player().center(), 0.8f, 1.3f);
            } else {
                text = answerText(done, who);
            }
            break;
        }
        case OrdreCompagnon::Collier: {
            const std::string who = roles_.active() ? nameOf(roles_.workers().front().species) : std::string();
            done = outremonde::equiper(w, roles_, save.companions);
            if (done == Appel::Fait) {
                text = say("{0} porte son collier : choisis-lui un rôle quand tu veux.", who);
                collared_ = t_;
                w.playSound("sounds/ui_confirm.wav", w.player().center(), 0.8f, 1.3f);
            } else {
                // (no collar to put on: not « it wears none », which is what the same refusal means for a role)
                text = done == Appel::SansCollier ? i18n::tr("Il te faut un Collier de rôle : la Brocante en vend.") : answerText(done, who);
            }
            break;
        }
        default: return;  // an order of a later version
    }
    answer_ = text;
    answerGood_ = done == Appel::Fait;
    ++answers_;
    list(save);
}

bool OutremondeCompanions::whistle(GameWorld& w, outremonde::Save& save, std::string& avis) {
    std::string called;
    const outremonde::Appel done = outremonde::siffler(w, roles_, save.companions, &called);
    avis = answerText(done, nameOf(called));
    if (done == outremonde::Appel::Fait) {
        whistled_ = t_;
        w.playSound("sounds/story_glow.wav", w.player().center(), 0.8f, 1.5f);
        list(save);
    }
    return false;  // never used up: the whistle stays in the bag
}

void OutremondeCompanions::guard(GameWorld& w) {
    // Asked at each blow, whoever is along then. None along (left at home, the trial): no guard at all.
    if (roles_.active() && !w.blowGuard) w.blowGuard = [this, &w](Player& p, const DamageInfo& d) { return roles_.guard(w, p, d); };
}

void OutremondeCompanions::sync(GameWorld& w) {
    guard(w);  // (a companion called where none was along)
    if (!roles_.active() || !profile_) return;
    const std::string along = roles_.workers().front().species;
    if (along == species_ && profile_->species == along && profile_->shown) return;
    // The profile follows: one companion « along », the same in the menus and here (as its own screen does it).
    if (profile_->hatchedOf(along) && profile_->takeAlong(along) && persist_) profile_->save();
    species_ = along;
    name_ = nameOf(along);
    arrived_ = t_;
    sensed_ = 0;
    told_.clear();
    if (save_) list(*save_);
}

bool OutremondeCompanions::feed(outremonde::Save& save, std::string& avis) {
    const Worker* k = roles_.active() ? &roles_.workers().front() : nullptr;
    const outremonde::RoleInfo* own = species_.empty() ? nullptr : outremonde::roleOf(species_);
    // A role still waiting (the Mirage) has no level to gain, nor the one a level changes nothing to (the « Porteuse »).
    // (The role it plays: a collar's counts, at the level of the one that wears it.)
    if (k && own && k->role == Role::Porteuse) {
        avis = say("Le rôle de {0} n'a pas de niveau : garde la friandise pour un autre compagnon.", name_);
        return false;
    }
    if (!k || k->role == Role::None || !own) {
        avis = "Aucun compagnon ne peut la manger ici.";
        return false;
    }
    const int before = save.companions.level(species_);
    if (save.companions.feed(species_, 1) < 1) {
        avis = say("{0} est déjà au niveau {1}.", name_, outremonde::kMaxRoleLevel);
        return false;
    }
    const int level = save.companions.level(species_);
    if (level > before) {
        roles_.setLevel(species_, level);
        avis = say("{0} passe au niveau {1} !", name_, level);
    } else {
        const int left = save.companions.treatsToNext(species_), next = level + 1;
        avis = say("{0} se régale : encore {1} avant le niveau {2}.", name_, left, next);
    }
    return true;
}

void OutremondeCompanions::step(GameWorld& w, const outremonde::Layout& layout, const outremonde::Save& save) {
    if (roles_.active()) roles_.step(w, layout, save.visited, 1.0f / 120.0f);
}

void OutremondeCompanions::update(GameWorld& w, float dt) {
    t_ += dt;
    sync(w);
    if (!roles_.active()) return;
    lent_ = w.outremonde ? std::max(0, w.outremonde->capaciteSac() - w.outremonde->etat.capacite) : -1;
    // The scout says once what it found (each place once per visit).
    for (const Worker& k : roles_.workers()) {
        if (k.role != Role::Eclaireur || k.acts == sensed_) continue;
        sensed_ = k.acts;
        const std::string key = std::format("{}:{}:{}", static_cast<int>(k.sense), static_cast<int>(k.senseAt.x), static_cast<int>(k.senseAt.y));
        if (std::find(told_.begin(), told_.end(), key) != told_.end()) continue;
        told_.push_back(key);
        const std::string who = k.species == roles_.workers().front().species ? name_ : std::string(Companion::speciesOf(k.species).defaultName);
        w.hint(k.sense == Worker::Sense::HiddenRoom ? say("{0} flaire une salle cachée dans les environs.", who) : say("{0} a repéré un mur à briser.", who),
               4.0f);
    }
}

void OutremondeCompanions::drawWorld(Renderer& r, ResourceManager& res, const GameWorld& w, const WorldView& view, float alpha,
                                     const Companion& c, CompanionMood mood) {
    // The niche of the base: her hatched companions that stayed rest there, side by side, asleep (display only).
    if (const std::optional<Rect> home = outremonde::niche(w)) {
        // No more of them than the niche holds without leaving its cells: four, or three and a « +N » for the rest.
        constexpr int kPlaces = 4;
        int resting = 0, i = 0;
        for (const Resident& o : residents_) resting += o.along ? 0 : 1;
        const int shown = resting > kPlaces ? kPlaces - 1 : resting;
        const float place = home->w / static_cast<float>(kPlaces), size = std::min(place * 0.8f, home->h * 0.42f);
        const float x0 = home->x + (home->w - place * static_cast<float>(std::min(resting, kPlaces))) * 0.5f;
        for (const Resident& o : residents_) {
            if (o.along) continue;
            if (i >= shown) break;
            const Vec2 at{x0 + place * (static_cast<float>(i) + 0.5f), home->y + home->h - size * 0.6f};
            CompanionPose pose = o.pose;
            pose.mood = CompanionMood::Sleep;
            pose.moodTime = t_ + static_cast<float>(i) * 0.7f;
            pose.lookX = 0.0f;
            drawCompanion(r, view.toScreen(at), size * view.scale, pose, t_ + static_cast<float>(i) * 1.3f);  // each on its own breath
            if (o.collar) drawCollar(r, res, view.toScreen(at), size * view.scale);
            ++i;
        }
        // The others: how many, on the last place (frames « +1 » to « +9 » of the sheet, still).
        if (resting > shown)
            fx(r, res, view, "more", (static_cast<float>(std::min(resting - shown, 9)) - 0.5f) / 10.0f, {x0 + place * (static_cast<float>(shown) + 0.5f), home->y + home->h - place * 0.5f}, place);
        // Their sleep, inside the niche too: nothing of it over a piece put above or beside.
        if (resting > 0) fx(r, res, view, "sleep", t_, {home->x + home->w * 0.5f, home->y + home->h * 0.42f}, home->h * 0.8f);
    }
    if (!roles_.active()) return;
    alpha = w.bodiesAlpha(alpha);
    const Player& p = w.player();
    const Vec2 nova = lerpv(p.prevBox.center(), p.box.center(), alpha);
    fx(r, res, view, "call", t_ - whistled_, nova + Vec2{0.0f, -p.box.h * 0.35f}, 60.0f);
    // The embers and where they burst.
    for (const outremonde::Ember& m : roles_.embers())
        fx(r, res, view, "ember", t_, lerpv(m.prev, m.pos, alpha), 26.0f, angleOf(m.vel));
    for (const outremonde::EmberHit& h : roles_.emberHits()) fx(r, res, view, "ember_burst", h.age, h.at, 30.0f);
    int index = 0;
    for (const Worker& k : roles_.workers()) {
        const Vec2 at = lerpv(k.prev, k.pos, alpha);
        switch (k.role) {
            case Role::Soigneur: fx(r, res, view, "heal", k.sinceAct, nova + Vec2{0.0f, -p.box.h * 0.2f}, 52.0f); break;
            case Role::Gardien:
                if (k.ready() && p.alive() && p.state() != PlayerState::Hidden) fx(r, res, view, "guard", t_, nova, std::max(p.box.w, p.box.h) * 1.45f, 0.0f, 0.75f);
                fx(r, res, view, "parry", k.sinceAct, nova, std::max(p.box.w, p.box.h) * 1.6f);
                break;
            case Role::Lourd:
                if (k.act == Worker::Act::Charge) fx(r, res, view, "rush", t_, at, 46.0f, angleOf(k.target - at), 1.0f, k.target.x < at.x);
                fx(r, res, view, "hit", k.sinceAct, k.actAt, 54.0f);
                break;
            case Role::Leurre:
                if (k.act == Worker::Act::Lure) fx(r, res, view, "decoy", t_, k.target, 58.0f, 0.0f, std::clamp(k.actLeft * 4.0f, 0.0f, 1.0f));
                break;
            case Role::Eclaireur:
                if (k.senseLeft > 0.0f) {
                    const float a = std::clamp(k.senseLeft * 2.0f, 0.0f, 1.0f);
                    fx(r, res, view, "signal", t_, k.senseAt, 56.0f, 0.0f, a);
                    const Vec2 d = k.senseAt - at;
                    const float l = std::sqrt(d.x * d.x + d.y * d.y);
                    if (l > 60.0f) fx(r, res, view, "arrow", t_, at + d * (30.0f / l), 30.0f, angleOf(d), a, d.x < 0.0f);
                }
                break;
            case Role::Chercheuse:
                if (k.pulled > 0) fx(r, res, view, "magnet", t_, nova, 60.0f);
                break;
            default: break;
        }
        // The companion itself, where its role takes it: glad for a moment after each act.
        CompanionPose pose = index == 0 && c.species == k.species ? companionPose(c) : companionPose(CompanionLook{});
        ++index;
        if (index > 1 && c.species != k.species) continue;  // shortcut: the second nest is not open yet (its look comes with it)
        pose.mood = k.sinceAct < 1.0f ? CompanionMood::Happy : mood;
        pose.moodTime = k.sinceAct < 1.0f ? k.sinceAct : 1.0f + t_;
        pose.velocity = (k.pos - k.prev) * (120.0f * view.scale);
        pose.lookX = k.act == Worker::Act::Follow ? p.facing : (k.target.x >= at.x ? 1.0f : -1.0f);
        drawCompanion(r, view.toScreen(at), 13.0f * view.scale * formScale(p.formes()), pose, t_);
        if (index == 1) {  // the one along: the collar it wears, its arrival, the collar put on or turned
            const bool worn = std::any_of(residents_.begin(), residents_.end(), [&](const Resident& o) { return o.along && o.collar; });
            const float body = 13.0f * view.scale * formScale(p.formes());
            if (worn && t_ - collared_ > 1.0f) drawCollar(r, res, view.toScreen(at), body);
            fx(r, res, view, "arrive", t_ - arrived_, at, 44.0f);
            fx(r, res, view, "collar", t_ - collared_, at + Vec2{0.0f, 2.0f}, 34.0f);
        }
    }
}

void OutremondeCompanions::pause(PauseMenu& menu) const {
    if (!roles_.active()) return;
    const Worker& k = roles_.workers().front();
    const outremonde::RoleInfo* info = k.role != Role::None ? outremonde::roleInfo(k.role) : nullptr;
    if (!info || menu.room() < menu.sectionHeight() * 2.4f) return;  // its title and a line of text, or nothing
    if (k.role == Role::Porteuse)
        menu.section("Compagnon", say("{0} · {1}", name_, info->name));  // her role has no level
    else
        menu.section("Compagnon", say("{0} · {1} · niveau {2}", name_, info->name, k.level));
    if (k.role == Role::Porteuse && lent_ >= 0 && lent_ < static_cast<int>(k.tune.power)) {
        menu.text(stateText(k, lent_), 2);  // not the « +6 » of her role: what the bag could take
        return;
    }
    menu.text(info->text, 2);
}

float OutremondeCompanions::formScale(const outremonde::FormeState& f) {
    const PlayerConfig base;
    auto of = [&](uint8_t forme) {
        const outremonde::Forme form = forme < outremonde::kFormes ? static_cast<outremonde::Forme>(forme) : outremonde::Forme::Nova;
        return std::clamp(outremonde::formeConfig(base, form).size.y / std::max(1.0f, base.size.y), 0.25f, 1.0f);
    };
    const float now = of(f.forme);
    if (f.morph <= 0.0f) return now;
    const float t = std::clamp(1.0f - f.morph / outremonde::kMorphTime, 0.0f, 1.0f);
    const float from = of(f.from);
    return from + (now - from) * t;
}

std::string OutremondeCompanions::stateText(const Worker& k, int lent) {
    switch (k.role) {
        case Role::Chercheuse: return k.pulled > 0 ? "Attire les éclats" : "Actif";
        case Role::Eclaireur:
            if (k.senseLeft > 0.0f) return k.sense == Worker::Sense::HiddenRoom ? "Salle cachée dans les environs" : "Mur à briser dans les environs";
            return "À l'affût";
        case Role::Porteuse: {
            // What she really lends: the bag stops at its greatest size (four pockets bought: nothing left to lend).
            const int n = lent < 0 ? static_cast<int>(k.tune.power) : lent;
            return n > 0 ? std::format("+{} cases au sac", n) : std::string("Sac déjà au maximum");
        }
        case Role::Lourd:
            if (k.act == Worker::Act::Charge) return "Charge !";
            break;
        case Role::Leurre:
            if (k.act == Worker::Act::Lure) return "Leurre en place";
            break;
        default: break;
    }
    if (k.cooldown <= 0.0f) return "Prêt";
    return std::format("{} s", static_cast<int>(std::ceil(k.cooldown)));
}

Rect OutremondeCompanions::placeHud(const UIContext& ui, const std::vector<Rect>& taken) {
    const float w = ui.s(400), h = ui.s(54) + 2 * ui.s(9), m = ui.s(14), gap = ui.s(8);
    // A fixed place, the bottom right corner (the form's badge has the left one). Where a block of the HUD stands there
    // (moved by its player), it slides along the bottom, to the left — never up, into the band Nova stands in.
    Rect box{ui.screenW() - w - m, ui.screenH() - h - m, w, h};
    for (int pass = 0; pass < 8; ++pass) {
        const Rect* hit = nullptr;
        for (const Rect& t : taken)
            if (t.w > 0.0f && t.h > 0.0f && t.intersects(box) && (!hit || t.x < hit->x)) hit = &t;
        if (!hit) return box;
        box.x = hit->x - w - gap;
        if (box.x < m) break;
    }
    // No room on the left: its corner (the blocks of the HUD keep off the place it had, GameScene).
    return {ui.screenW() - w - m, ui.screenH() - h - m, w, h};
}

Rect OutremondeCompanions::drawHud(UIContext& ui, ResourceManager& res, const std::vector<Rect>& taken, const Rect& nova) {
    HudArt art(ui.r(), ui.app().resources());
    if (!roles_.active()) return {};
    const Worker& k = roles_.workers().front();
    const outremonde::RoleInfo* info = k.role != Role::None ? outremonde::roleInfo(k.role) : nullptr;
    if (!info) return {};  // a companion without a role in service: it only follows
    const float pad = ui.s(9), icon = ui.s(54), gap = ui.s(12);
    const Rect box = placeHud(ui, taken);
    // Nova behind it (the camera held at a room's edge): it fades as the blocks of the HUD do, never opaque over her.
    hudFade_ = HudFade::step(hudFade_, HudFade::hides(box, nova), std::clamp(t_ - hudAt_, 0.0f, 0.1f));
    hudAt_ = t_;
    DrawGroup faded(ui.r(), hudFade_);
    art.panel(box, ui.s(10), Color{12, 10, 29, 215});
    art.rim(box, ui.s(10), Color{46, 40, 88, 255}, 1.0f);
    std::shared_ptr<Texture> tex;
    Rect src;
    const std::string clip = std::string("role_") + info->id;
    // Its icon alive (a glint, its rim breathing).
    if (frame(res, clip.c_str(), t_, tex, src)) ui.r().drawTexture(*tex, &src, {box.x + pad, box.y + pad, icon, icon});
    // « Name · role » on the first line (the name as its player wrote it); under it the gauge on the left and what the
    // companion does now on the right, each in its own share of the line.
    const float tx = box.x + pad + icon + gap, room = box.right() - pad - tx;
    const float nameSize = 22.0f, stateSize = 17.0f;
    const std::string title =
        k.role == Role::Porteuse ? say("{0} · {1}", name_, info->name) : say("{0} · {1} · niv. {2}", name_, info->name, k.level);
    const float titleSize = ui.fitFont(title, FontFace::Body, nameSize, room, 0.7f);  // smaller before it is cut
    ui.label(ui.elide(title, FontFace::Body, titleSize, room), {tx, box.y + pad}, titleSize, ui.theme().text);
    const float barW = std::floor(room * 0.4f), barH = ui.s(9);
    const std::string state = stateText(k, lent_);
    const float stateRoom = room - barW - gap, stateFont = ui.fitFont(state, FontFace::Body, stateSize, stateRoom);
    // The middle of what is left, never over the title's own line (at 540 its line is taller than its size).
    const float lineY = std::max(box.y + pad + ui.s(nameSize) + ui.s(6) + (icon - ui.s(nameSize) - ui.s(6)) * 0.5f,
                                 box.y + pad + ui.text().measure(title, FontFace::Body, ui.s(titleSize)).y + ui.s(2) +
                                     ui.text().measure(state, FontFace::Body, ui.s(stateFont)).y * 0.5f);
    const Color role = k.ready() || !k.timed() ? Color{111, 213, 138, 255} : Color{242, 195, 107, 255};
    art.panel({tx, lineY - barH * 0.5f, barW, barH}, barH * 0.5f, Color{42, 36, 79, 255});
    const float fill = std::clamp(k.act == Worker::Act::Follow ? k.charge() : 1.0f, 0.0f, 1.0f);
    if (fill > 0.02f) art.panel({tx, lineY - barH * 0.5f, std::max(barH, barW * fill), barH}, barH * 0.5f, role);
    ui.label(state, {box.right() - pad, lineY}, stateFont, ui.theme().textDim, Align::Right, FontFace::Body, VAlign::Middle);
    return box;
}

}  // namespace cosmic
