#include "game/outremonde/BaseMonde.h"

#include <algorithm>

#include "engine/core/DetMath.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelData.h"
#include "game/outremonde/Partie.h"

namespace cosmic::outremonde {

namespace {
template <typename T>
EntityFactory::Creator make() {
    return [](const LevelObject& o) { return std::make_unique<T>(o); };
}

Base* baseDe(GameWorld& w) { return w.outremonde ? w.outremonde->base.get() : nullptr; }

/// What « Interagir » does at a piece ("": nothing, the plot is laid out instead).
const char* invite(Usage u) {
    switch (u) {
        case Usage::Coffre:
        case Usage::CoffreLie: return "Ouvrir";
        case Usage::Fontaine: return "Boire";
        case Usage::Lit: return "Dormir";
        case Usage::Vitrine: return "Regarder";
        case Usage::Niche: return "Appeler";  // étape 5: its screen (ui/screens/OutremondeNiche.h)
        case Usage::Etabli: return "Fabriquer";
        case Usage::Serre: return "Regarder";  // (what it does now: Base::inviteSerre)
        default: return "";
    }
}
}  // namespace

const std::vector<std::string>& clipsImages() {
    // The rows of the sheet, as tools/assetgen/outremonde_base.py writes them (tests/test_outremonde_base.cpp reads
    // the animation file against this list).
    static const std::vector<std::string> clips = {
        "cbois", "cbois_ouvert", "cfer", "cfer_ouvert", "ccristal", "ccristal_ouvert", "clie", "clie_ouvert", "lit",
        "etabli", "serre", "vitrine", "telep", "fontaine", "niche", "lampe", "pot", "tapis", "statue", "vitrine_trophee",
        "serre_pousse", "serre_mure", "dalle", "borne",
    };
    return clips;
}

int rangImage(const std::string& clip) {
    const auto& all = clipsImages();
    const auto it = std::find(all.begin(), all.end(), clip);
    return it == all.end() ? -1 : static_cast<int>(it - all.begin());
}

Rect srcImage(int rang, float time, int w, int h) {
    const int frame = static_cast<int>(std::max(0.0f, time) * kMeubleFps) % kMeubleFrames;
    return {static_cast<float>(frame * kMeubleW), static_cast<float>(rang * kMeubleH) + (kMeubleH - h * kBaseCase), w * kBaseCase, h * kBaseCase};
}

const std::vector<std::string>& clipsAtelier() {
    // The rows of the sheet, as tools/assetgen/outremonde_atelier.py writes them.
    static const std::vector<std::string> clips = {"etabli_travail", "serre_fond", "serre_devant", "plante_1", "plante_2", "plante_3", "plante_mure"};
    return clips;
}

int rangAtelier(const std::string& clip) {
    const auto& all = clipsAtelier();
    const auto it = std::find(all.begin(), all.end(), clip);
    return it == all.end() ? -1 : static_cast<int>(it - all.begin());
}

std::vector<ImagePiece> imagesPiece(const Base& b, size_t piece, float time, const Rect& at, bool travail) {
    std::vector<ImagePiece> out;
    if (piece >= b.etat.meubles.size()) return out;
    const Pose& p = b.etat.meubles[piece];
    const Meuble* m = meuble(p.id);
    if (!m) return out;
    const float phase = time + static_cast<float>(piece) * 0.37f;
    if (m->usage == Usage::Serre) {
        // Its glass and its earth, a plant a seed (each 20 pixels further right, cut at the frame's edge), its frame.
        out.push_back({true, srcImage(rangAtelier("serre_fond"), phase, m->w, m->h), at});
        const float k = at.w / (m->w * kBaseCase);  // the screen draws it larger than the world
        for (size_t i = 0; i < b.etat.graines.size() && i < static_cast<size_t>(kSerreGraines); ++i) {
            const int g = b.etat.graines[i];
            const char* clip = g >= kSerrePas ? "plante_mure" : g >= kSerrePas / 3 * 2 ? "plante_3" : g >= kSerrePas / 3 ? "plante_2" : "plante_1";
            const float shift = 20.0f * static_cast<float>(i);
            Rect src = srcImage(rangAtelier(clip), phase + static_cast<float>(i) * 0.21f, m->w, m->h);
            src.w -= shift;
            out.push_back({true, src, {at.x + shift * k, at.y, at.w - shift * k, at.h}});
        }
        out.push_back({true, srcImage(rangAtelier("serre_devant"), phase, m->w, m->h), at});
        return out;
    }
    if (m->usage == Usage::Etabli && travail) {
        // A cell higher than the workbench: the sparks fly above its top.
        out.push_back({true, srcImage(rangAtelier("etabli_travail"), time, m->w, m->h + 1), {at.x, at.y - at.h / m->h, at.w, at.h + at.h / m->h}});
        return out;
    }
    const int row = rangImage(clipDe(p, b.coffreOuvert() == static_cast<int>(piece), !b.etat.trophees.empty()));
    if (row >= 0) out.push_back({false, srcImage(row, phase, m->w, m->h), at});
    return out;
}

std::string clipDe(const Pose& p, bool ouvert, bool garnie) {
    const Meuble* m = meuble(p.id);
    if (m && m->usage == Usage::Vitrine && garnie) return "vitrine_trophee";
    const bool chest = m && (m->usage == Usage::Coffre || m->usage == Usage::CoffreLie);
    return chest && ouvert ? p.id + "_ouvert" : p.id;
}

void declarerBase(std::map<std::string, EntityFactory::Creator>& registry) {
    registry[kTerrain] = make<TerrainEntity>();
    registry[kBaseMain] = make<MainEntity>();
}

void appliquerBase(LevelData& level) {
    const LevelObject* plot = nullptr;
    for (const LevelObject& o : level.objects)
        if (o.type == kTerrain) plot = &o;
    if (!plot || level.findObject(kBaseMain)) return;
    LevelObject o;
    o.id = kBaseMain;
    o.type = kBaseMain;
    o.layer = plot->layer;
    o.rect = Rect{plot->rect.x, plot->rect.bottom() - 16.0f, 16.0f, 16.0f};
    level.objects.push_back(std::move(o));
}

// ------------------------------------------------------------------------------------------------------- the plot

void TerrainEntity::init(GameWorld& w) {
    sheet_ = w.resources().texture(kMeublesSheet);
    atelier_ = w.resources().texture(kAtelierSheet);
    base_ = baseDe(w);
}

void TerrainEntity::fixedUpdate(GameWorld& w, float dt) {
    base_ = baseDe(w);
    clock_ += dt;
}

void TerrainEntity::render(RenderContext& ctx) {
    if (!sheet_ || !base_ || !base_->placee()) return;
    const Base& b = *base_;
    const float t = ctx.time;
    auto image = [&](const std::string& clip, const Rect& at, int w, int h, float phase) {
        const int row = rangImage(clip);
        if (row < 0) return;
        const Rect src = srcImage(row, t + phase, w, h);
        ctx.r.drawWorldTexture(*sheet_, &src, at);
    };
    // The paving under each column of the plot as it is now, and the post at its end.
    for (int x = 0; x < b.colonnes(); ++x) image("dalle", b.caseRect(x, 0), 1, 1, static_cast<float>(x % 4) * 0.25f);
    const Rect plot = b.terrain();
    image("borne", {plot.right() - kBaseCase * 0.5f, plot.bottom() - 2.0f * kBaseCase, kBaseCase, 2.0f * kBaseCase}, 1, 2, 0.0f);
    ctx.lights.add({plot.right(), plot.bottom() - 31.0f}, 46.0f, {255, 224, 138, 255});
    for (size_t i = 0; i < b.etat.meubles.size(); ++i) {
        const Pose& p = b.etat.meubles[i];
        const Meuble* m = meuble(p.id);
        if (!m) continue;
        const Rect at = b.rect(p);
        for (const ImagePiece& im : imagesPiece(b, i, t, at, m->usage == Usage::Etabli && b.auTravail(t)))
            if (const TexturePtr& tex = im.atelier ? atelier_ : sheet_) ctx.r.drawWorldTexture(*tex, &im.src, im.dst);
        // What gives light: the lamp, the fountain's crystal, the teleporter's gate, a linked chest's rune.
        if (p.id == "lampe") {
            const float flick = 0.85f + 0.15f * dmath::sin(t * 5.0f + static_cast<float>(i));
            ctx.lights.add({at.center().x, at.y + 10.0f}, 110.0f * flick, {255, 224, 138, 255});
        } else if (m->usage == Usage::Fontaine) {
            ctx.lights.add({at.center().x, at.y + 10.0f}, 60.0f, {125, 227, 255, 255});
        } else if (m->usage == Usage::Teleporteur) {
            ctx.lights.add(at.center(), 70.0f, {57, 240, 216, 255});
        } else if (m->usage == Usage::CoffreLie) {
            ctx.lights.add(at.center(), 30.0f, {167, 139, 250, 255});
        }
    }
}

// ------------------------------------------------------------------------------------------------------- the hand

void MainEntity::fixedUpdate(GameWorld& w, float) {
    Base* b = baseDe(w);
    active_ = false;
    cible_ = -1;
    if (!b || !b->placee()) return;
    b->veiller(w);
    if (!b->surPlace(w)) return;
    b->accueillir(w);
    // While the sentence of the first visit is on screen, nothing to interact with: the invitation (« Aménager »)
    // would be drawn under it. Eight seconds, once in a save, on a plot still empty.
    if (b->accueilDit()) return;
    const Player& nova = w.player();
    // The piece she stands at that does something (the closest); else the plot itself — and always the plot at its
    // post (its right end): on ground filled with useful pieces, the one place left to lay it out or make it grow.
    const bool auPoteau = nova.center().x >= b->terrain().right() - 6.0f;
    float best = 1.0e9f;
    for (size_t i = 0; !auPoteau && i < b->etat.meubles.size(); ++i) {
        const Pose& p = b->etat.meubles[i];
        const Meuble* m = meuble(p.id);
        if (!m || !*invite(m->usage)) continue;
        const Rect at = b->rect(p);
        if (!at.expanded(2.0f).intersects(nova.box)) continue;
        const float d = distance(at.center(), nova.center());
        if (d < best) {
            best = d;
            cible_ = static_cast<int>(i);
            box = at;
            prompt_ = m->usage == Usage::Lit && b->etat.dort ? "Se lever" : m->usage == Usage::Serre ? b->inviteSerre() : invite(m->usage);
        }
    }
    if (cible_ < 0) {
        // Up held, a quick object chosen and no piece aimed at: the hand gives way, Haut + Interagir is the quick
        // object's (Partie::apresPas). With none chosen, Interagir still lays the plot out.
        if (w.outremonde->hautTenu() && !w.outremonde->etat.rapide().empty()) return;
        box = Rect{nova.box.center().x - 8.0f, nova.box.bottom() - 16.0f, 16.0f, 16.0f};
        prompt_ = "Aménager";
    }
    active_ = true;
}

void MainEntity::interact(GameWorld& w) {
    Base* b = baseDe(w);
    if (!b || !active_) return;
    b->taire(w);
    if (cible_ < 0 || cible_ >= static_cast<int>(b->etat.meubles.size())) {
        w.emit(id(), kBaseAmenager);
        return;
    }
    const Pose& p = b->etat.meubles[static_cast<size_t>(cible_)];
    const Meuble* m = meuble(p.id);
    if (m && (m->usage == Usage::Coffre || m->usage == Usage::CoffreLie)) {
        b->ordre(w, coffre(p.x, p.y));
        if (b->coffreOuvert() == cible_) {
            w.playSound("sounds/ui_confirm.wav", box.center(), 0.6f, 0.8f);
            w.emit(id(), kBaseCoffre);
        }
    } else if (m && m->usage == Usage::Niche) {
        w.emit(id(), "base_niche");  // étape 5 (game/outremonde/Niche.h: kBaseNiche)
    } else if (m && m->usage == Usage::Etabli) {
        w.playSound("sounds/ui_confirm.wav", box.center(), 0.6f, 0.9f);
        w.emit(id(), kBaseEtabli);
    } else {
        b->utiliser(w, cible_);
    }
}

}  // namespace cosmic::outremonde
