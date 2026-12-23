#include "ui/screens/OutremondeCompagnons.h"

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
constexpr float kPi = 3.14159265f;

/// A frame of the roles' sheet: `clip` at `time` (a loop wraps, a one-shot stops after its last frame: false then).
bool frame(ResourceManager& res, const char* clip, float time, std::shared_ptr<Texture>& tex, Rect& src) {
    const AnimationSetPtr set = res.animation(kSheet);
    const AnimationClip* c = set ? set->clip(clip) : nullptr;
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

void OutremondeCompanions::start(GameWorld& w, const Companion& c, bool shown, outremonde::Save& save) {
    roles_.clear();
    told_.clear();
    sensed_ = 0;
    w.blowGuard = nullptr;
    species_.clear();
    // The treats of the bag (étape 2): eaten by the companion along, or kept when there is none to eat them.
    if (w.outremonde)
        w.outremonde->autreUsage = [this, &save](GameWorld&, const outremonde::Objet& o, std::string& avis) {
            return o.usage == "friandise" && feed(save, avis);
        };
    if (!shown) return;
    roles_.start(c.species, save.companions.level(c.species));
    if (!roles_.active()) return;
    name_ = c.displayName();
    species_ = c.species;
    w.blowGuard = [this, &w](Player& p, const DamageInfo& d) { return roles_.guard(w, p, d); };
    const Worker& k = roles_.workers().front();
    if (const outremonde::RoleInfo* info = k.role != Role::None ? outremonde::roleOf(k.species) : nullptr)
        {
        // Its name as written, its role and what it does translated whole, each by itself; the colon of the language.
        const char* colon = i18n::language() == Language::French ? " : " : ": ";
        // A « Porteuse » beside a bag already at its greatest has nothing to lend: the badge's words, not the « +6 » of her role.
        const bool full = k.role == Role::Porteuse && w.outremonde && w.outremonde->etat.capacite >= outremonde::kSacMax;
        w.hint(i18n::keep(name_ + " · " + i18n::tr(info->name) + colon + i18n::tr(full ? "Sac déjà au maximum" : info->text)), 6.0f);
    }
}

bool OutremondeCompanions::feed(outremonde::Save& save, std::string& avis) {
    const Worker* k = roles_.active() ? &roles_.workers().front() : nullptr;
    const outremonde::RoleInfo* own = species_.empty() ? nullptr : outremonde::roleOf(species_);
    // A role still waiting (the Mirage) has no level to gain, nor the one a level changes nothing to (the « Porteuse »).
    if (k && own && own->inService && k->role == Role::Porteuse) {
        avis = say("Le rôle de {0} n'a pas de niveau : garde la friandise pour un autre compagnon.", name_);
        return false;
    }
    if (!k || k->role == Role::None || !own || !own->inService) {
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
    if (!roles_.active()) return;
    alpha = w.bodiesAlpha(alpha);
    const Player& p = w.player();
    const Vec2 nova = lerpv(p.prevBox.center(), p.box.center(), alpha);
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
    ui.r().fillRoundedRect(box, ui.s(10), Color{12, 10, 29, 215});
    ui.r().drawRoundedRect(box, ui.s(10), Color{46, 40, 88, 255}, 1.0f);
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
    const float lineY = box.y + pad + ui.s(nameSize) + ui.s(6) + (icon - ui.s(nameSize) - ui.s(6)) * 0.5f;  // the middle of what is left
    const Color role = k.ready() || !k.timed() ? Color{111, 213, 138, 255} : Color{242, 195, 107, 255};
    ui.r().fillRoundedRect({tx, lineY - barH * 0.5f, barW, barH}, barH * 0.5f, Color{42, 36, 79, 255});
    const float fill = std::clamp(k.act == Worker::Act::Follow ? k.charge() : 1.0f, 0.0f, 1.0f);
    if (fill > 0.02f) ui.r().fillRoundedRect({tx, lineY - barH * 0.5f, std::max(barH, barW * fill), barH}, barH * 0.5f, role);
    const std::string state = stateText(k, lent_);
    const float stateRoom = room - barW - gap;
    ui.label(state, {box.right() - pad, lineY}, ui.fitFont(state, FontFace::Body, stateSize, stateRoom), ui.theme().textDim, Align::Right,
             FontFace::Body, VAlign::Middle);
    return box;
}

}  // namespace cosmic
