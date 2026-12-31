#include "ui/screens/OutremondeArmure.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/rendering/HudArt.h"
#include "engine/animation/Animation.h"
#include "engine/core/Application.h"
#include "engine/core/Easing.h"
#include "engine/input/InputManager.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/Partie.h"
#include "game/outremonde/Vif.h"
#include "game/outremonde/VifDessin.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/OutremondeHud.h"
#include "ui/screens/OutremondeOutils.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

using outremonde::Armure;
using outremonde::ArmureInfo;
using outremonde::Commande;
using outremonde::Ordre;
using outremonde::Partie;
using outremonde::Vif;
using namespace outremonde::outils;

constexpr Color kRose{232, 176, 200, 255};
constexpr float kAvisDuree = 3.0f;

/// The cell of a row of outremonde::kVifSheet at `time`.
int cellule(int rangee, float time) {
    return rangee * outremonde::kIconFrames + static_cast<int>(std::max(0.0f, time) * outremonde::kIconFps) % outremonde::kIconFrames;
}

class ArmureScene : public Scene {
public:
    ArmureScene(GameServices& g, GameScene& game) : g_(g), game_(game) {}
    void onEnter() override {
        const Partie* p = game_.outremondePartie();
        if (p) avis_ = p->avisCompte();
        g_.ui.setFocus("omarm/a" + std::to_string(p && p->vif.portee != Armure::Aucune ? static_cast<int>(p->vif.portee) : 1));
    }
    void update(float dt) override { t_ += dt; }
    bool isOverlay() const override { return true; }

    void render(float /*alpha*/) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        Partie* p = game_.outremondePartie();
        const GameWorld* world = game_.world();
        if (!p || !world || game_.outremondeLeaving()) {
            close();
            ui.end();
            return;
        }
        const Vif& v = p->vif;
        ui.pushId("omarm");

        // The stops, in the order of ↑ ↓: the armours, the two buttons (« Fermer » comes last). What each orders, and why the
        // game would refuse it now ("": it would not).
        struct Arret {
            std::string id;
            Commande k;
            std::string refus;
        };
        std::vector<Arret> arrets;
        const int n = static_cast<int>(Armure::Count) - 1;
        for (int i = 1; i <= n; ++i)
            arrets.push_back({"a" + std::to_string(i), Commande::vif(v.possede(static_cast<Armure>(i)) ? Ordre::VifPorter : Ordre::VifForger, i), {}});
        arrets.push_back({"verser", Commande::vif(Ordre::VifVerser), {}});
        arrets.push_back({"reparer", Commande::vif(Ordre::VifReparer), {}});
        for (Arret& a : arrets) a.refus = p->refusVif(*world, a.k);
        const Arret& verser = arrets[static_cast<size_t>(n)];
        const Arret& reparer = arrets[static_cast<size_t>(n) + 1];
        naviguer(ui, arrets.size() + 1, [&](size_t i) { return i < arrets.size() ? arrets[i].id : std::string("close"); });

        const float k = std::min(1.0f, t_ / 0.2f);
        art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{3, 5, 12, 255}.withAlphaF(0.72f * k));
        const float pad = ui.s(28), gap = ui.s(10);
        const float W = std::min(ui.s(1100), ui.screenW() - ui.s(40));
        const float tfs = 30.0f, vfs = readable(ui, 24.0f), nfs = readable(ui, 21.0f), dfs = readable(ui, 17.0f), bfs = readable(ui, 19.0f);
        const float nh = lineHeight(ui, FontFace::Bold, nfs), dh = lineHeight(ui, FontFace::Body, dfs);
        const float gs = ui.s(36);
        const float titleH = std::max({lineHeight(ui, FontFace::Title, tfs), lineHeight(ui, FontFace::Bold, vfs), gs}) + ui.s(6);
        const float nextH = dh + ui.s(12), sepH = ui.s(14), btnH = std::max(ui.s(48), lineHeight(ui, FontFace::Bold, bfs) + ui.s(14));
        const float avisH = 2.0f * dh + ui.s(12);

        // The rows of the armours: the room of the right side first (a price, « Porter », « Portée »), the effect wrapped in what
        // is left; each row as high as its own words.
        // shortcut: every armour is shown at once, put the list in beginScroll when a third one comes.
        const float inner = W - 2.0f * pad, gaucheW = ui.s(300), ic = ui.s(64), ps = ui.s(28);
        const float droiteW = std::max({ps + ui.s(4) + width(ui, "88", FontFace::Bold, nfs), width(ui, "\x1F" "armure|Porter", FontFace::Bold, nfs),
                                        width(ui, "\x1F" "armure|Portée", FontFace::Bold, nfs)});
        const float listeW = inner - gaucheW - ui.s(20);
        const float motsW = listeW - ui.s(10) - ic - ui.s(14) - ui.s(18) - droiteW - ui.s(16);
        std::vector<float> hauteurs;
        float listeH = -gap;
        for (int i = 1; i <= n; ++i) {
            const float eh = ui.text().measureWrapped(outremonde::armureInfo(static_cast<Armure>(i)).effet, FontFace::Body, ui.s(dfs), motsW).y;
            hauteurs.push_back(std::max(ic, nh + eh) + ui.s(20));
            listeH += hauteurs.back() + gap;
        }
        const float corpsH = std::max(listeH, ui.s(230) + nextH);
        // Mini has one plate, whatever the count says: told under it, in the room of the portrait (the panel keeps its height).
        const std::string miniMots = v.portee != Armure::Aucune && world->player().forme() == outremonde::Forme::Mini
                                         ? "En Mini, une seule plaque te suit ; brisée, elle ne revient qu'à la réparation."
                                         : "";
        const float miniH = ui.text().measureWrapped(miniMots, FontFace::Body, ui.s(dfs), gaucheW).y;
        const float H = pad + titleH + nextH + sepH + corpsH + gap + btnH + gap + avisH + btnH + pad;
        const Rect panel{(ui.screenW() - W) * 0.5f, (ui.screenH() - H) * 0.5f + (1.0f - applyEase(Ease::OutCubic, k)) * ui.s(24), W, H};
        ui.panel(panel, true, 18);
        const float x0 = panel.x + pad, x1 = panel.right() - pad;
        float y = panel.y + pad;

        // The title; the reserve at its right (its room kept first).
        const bool pleine = v.reserve() >= outremonde::kReserveMax;
        const Color teinte = pleine ? kOr : Color::white();
        const std::string reserve = std::to_string(v.reserve());
        const float reserveW = gs + ui.s(6) + width(ui, reserve, FontFace::Bold, vfs);
        outremonde::icone(ui, outremonde::kVifSheet, cellule(outremonde::VifGoutte, t_), {x1 - reserveW, y + (titleH - gs) * 0.5f, gs, gs}, teinte);
        ui.label(reserve, {x1, y + titleH * 0.5f}, vfs, pleine ? kOr : kRose, Align::Right, FontFace::Bold, VAlign::Middle);
        ligne(ui, "Armure", {x0, y + titleH * 0.5f}, tfs, x1 - x0 - reserveW - ui.s(24), kOr, FontFace::Title);
        y += titleH;

        // Toward the next vif: its words, then the bar in what is left of the line.
        {
            const int gagnes = outremonde::gagnes(v.points);
            const int64_t bas = outremonde::seuil(gagnes), prix = std::max<int64_t>(1, outremonde::seuil(gagnes + 1) - bas), acquis = v.points - bas;
            const std::string mots = pleine ? std::string("Réserve pleine") : "Prochain vif : " + std::to_string(acquis) + " / " + std::to_string(prix);
            const float mw = std::min(width(ui, mots, FontFace::Body, dfs), inner * 0.6f);
            ligne(ui, mots, {x0, y + nextH * 0.5f}, dfs, mw, pleine ? kOr : ui.theme().textDim);
            const float bh = ui.s(12);
            const Rect bar{x0 + mw + ui.s(18), y + (nextH - bh) * 0.5f, inner - mw - ui.s(18), bh};
            const float part = pleine ? 1.0f : std::clamp(static_cast<float>(acquis) / static_cast<float>(prix), 0.0f, 1.0f);
            art.panel(bar, bh * 0.5f, Color{42, 36, 79, 255});
            if (part > 0.0f) art.panel({bar.x, bar.y, std::max(bh, bar.w * part), bh}, bh * 0.5f, pleine ? kOr : kRose);
        }
        y += nextH;
        ui.separator({x0, y}, inner);
        y += sepH;

        // An order given: what the game answered is under the buttons until another stop is aimed at, or for a while.
        auto donner = [&](const Arret& a, const char* son) {
            const int avant = v.reserve();
            const Armure portee = v.portee;
            game_.outremondeOrder(a.k.pack());
            visee_ = a.id;
            avisA_ = t_;
            bon_ = v.reserve() != avant || v.portee != portee;
            g_.uiSound(bon_ ? son : "ui_back", 0.6f);
        };

        // Nova and her plates, how many are whole under her.
        const Rect cadre{x0, y, gaucheW, corpsH - nextH - miniH};
        art.panel(cadre, ui.s(10), kCase);
        art.rim(cadre, ui.s(10), kBord, std::max(1.0f, ui.s(1.0f)));
        portrait(ui, *p, *world, cadre.expanded(-ui.s(8)));
        ligne(ui,
              v.plaques() > 0 ? "Plaques : " + std::to_string(v.entieres) + " / " + std::to_string(v.plaques()) : std::string("Pas encore d'armure"),
              {cadre.center().x, cadre.bottom() + nextH * 0.5f}, dfs, gaucheW, ui.theme().text, FontFace::Body, Align::Center);
        if (miniH > 0.0f) ui.labelWrapped(miniMots, {x0, cadre.bottom() + nextH}, gaucheW, dfs, ui.theme().textDim);

        // The armours: icon, name and effect; at the right the price, « Porter » or « Portée ».
        float ry = y;
        for (int i = 1; i <= n; ++i) {
            const Arret& a = arrets[static_cast<size_t>(i) - 1];
            const auto armure = static_cast<Armure>(i);
            const ArmureInfo& info = outremonde::armureInfo(armure);
            const Rect r{x1 - listeW, ry, listeW, hauteurs[static_cast<size_t>(i) - 1]};
            ry += r.h + gap;
            const bool pressed = ui.hotspot(a.id, r) && t_ > 0.15f;
            const bool on = ui.focused(a.id), portee = v.portee == armure;
            art.panel(r, ui.s(10), on ? Color{30, 56, 96, 255} : Color{16, 24, 50, 230});
            art.rim(r, ui.s(10), on ? kCyan : portee ? kOr : kBord, std::max(1.0f, ui.s(on ? 2.0f : 1.0f)));
            outremonde::icone(ui, outremonde::kVifSheet, cellule(info.icone, on ? t_ : 0.0f), {r.x + ui.s(10), r.center().y - ic * 0.5f, ic, ic});
            const float right = r.right() - ui.s(16);
            if (v.possede(armure)) {
                ui.label(portee ? "\x1F" "armure|Portée" : "\x1F" "armure|Porter", {right, r.center().y}, nfs, portee ? kOr : ui.theme().text, Align::Right,
                         FontFace::Bold, VAlign::Middle);
            } else {
                const int prix = p->prixVif(a.k);
                const std::string nombre = std::to_string(prix);
                ui.label(nombre, {right, r.center().y}, nfs, v.reserve() >= prix ? kRose : ui.theme().danger, Align::Right, FontFace::Bold, VAlign::Middle);
                outremonde::icone(ui, outremonde::kVifSheet, cellule(outremonde::VifGoutte, 0.0f),
                                  {right - width(ui, nombre, FontFace::Bold, nfs) - ui.s(4) - ps, r.center().y - ps * 0.5f, ps, ps});
            }
            const float tx = r.x + ui.s(10) + ic + ui.s(14);
            ligne(ui, info.nom, {tx, r.y + ui.s(10) + nh * 0.5f}, nfs, motsW, ui.theme().text, FontFace::Bold);
            ui.labelWrapped(info.effet, {tx, r.y + ui.s(10) + nh}, motsW, dfs, ui.theme().textDim);
            if (pressed && a.refus.empty()) {
                donner(a, v.possede(armure) ? "ui_confirm" : "story_clang");
            } else if (pressed) {
                avis_ = p->avisCompte();  // its refusal shows at once, not the last notice
                g_.uiSound("ui_back", 0.6f);
            }
        }
        y += corpsH + gap;

        // A vif poured into the next plate; the plates repaired.
        const float bw = (inner - gap) * 0.5f;
        const bool deuxieme = v.verses < outremonde::kPrixPlaque2;
        const int faits = deuxieme ? v.verses : v.verses - outremonde::kPrixPlaque2, total = deuxieme ? outremonde::kPrixPlaque2 : outremonde::kPrixPlaque3;
        const std::string versement = v.plaques() >= outremonde::kPlaquesMax ? std::string("Trois plaques")
                                                                             : "Verser un vif : " + std::to_string(faits) + " / " + std::to_string(total);
        if (bouton(ui, verser.id, {x0, y, bw, btnH}, versement, verser.refus.empty(), bfs) && t_ > 0.15f) donner(verser, "ui_confirm");
        if (bouton(ui, reparer.id, {x1 - bw, y, bw, btnH}, "Réparer : 1 vif", reparer.refus.empty(), bfs) && t_ > 0.15f) donner(reparer, "ui_confirm");
        y += btnH + gap;

        // The last answer of the game; else why the stop aimed at waits; else what no armour stops.
        const Arret* vise = nullptr;
        for (const Arret& a : arrets)
            if (ui.focused(a.id)) vise = &a;
        if (const std::string id = vise ? vise->id : std::string(); id != visee_ || t_ - avisA_ > kAvisDuree) {
            visee_ = id;
            avis_ = p->avisCompte();
        }
        const bool recent = p->avisCompte() != avis_;
        const std::string message = recent                         ? p->avis()
                                    : vise && !vise->refus.empty() ? vise->refus
                                                                   : std::string("La lave et les liquides mortels ignorent l'armure.");
        const Color mc = recent ? (bon_ ? ui.theme().success : ui.theme().warm) : vise && !vise->refus.empty() ? ui.theme().warm : ui.theme().textDim;
        if (ui.text().measureWrapped(message, FontFace::Body, ui.s(dfs), inner).y <= avisH) ui.labelWrapped(message, {x0, y}, inner, dfs, mc);
        else ligne(ui, message, {x0, y + dh * 0.5f}, dfs, inner, mc);
        y += avisH;

        const float cw = std::min(inner, ui.s(260));
        const bool shut = bouton(ui, "close", {x1 - cw, y, cw, btnH}, "Fermer", true, bfs) && t_ > 0.15f;
        ui.popId();
        if (shut || (t_ > 0.15f && ui.backPressed())) {
            g_.uiSound("ui_back", 0.6f);
            close();
        }
        ui.end();
    }

private:
    /// ↑ ↓ go through every stop in order, around (the spatial move would never reach the second of two buttons side by
    /// side); ← → go between those two only.
    template <class Nom>
    void naviguer(UIContext& ui, size_t n, Nom nom) {
        if (!ui.acceptsInput()) return;
        const InputManager& in = ui.input();
        const bool up = in.menuPressed(Action::MenuUp), down = in.menuPressed(Action::MenuDown);
        ui.consumeNavigation(!ui.focused("verser") && !ui.focused("reparer"), true);
        if (!up && !down) return;
        size_t i = 0;
        while (i < n && !ui.focused(nom(i))) ++i;
        const size_t next = i == n ? (down ? 0 : n - 1) : (i + (down ? 1 : n - 1)) % n;
        ui.setFocus(nom(next));
        g_.uiSound("ui_move", 0.5f);
    }

    /// Nova as she is (her form, her suit), standing, at the largest whole zoom, and the plates that follow her now: the
    /// orbit of outremonde::dessinerVif at that zoom.
    void portrait(UIContext& ui, const Partie& p, const GameWorld& world, const Rect& r) const {
        const Player& nova = world.player();
        const AnimationSetPtr& set = nova.anim.set();
        const AnimationClip* clip = set && set->texture ? set->clip("idle") : nullptr;
        if (!clip) return;
        const outremonde::Forme forme = nova.formes().current();
        const bool mini = forme == outremonde::Forme::Mini;
        const float cote = mini ? 8.0f : 16.0f, rx = std::min(22.0f, nova.box.w * 0.5f + 9.0f);
        const float fw = static_cast<float>(set->frameWidth), fh = static_cast<float>(set->frameHeight);
        const float zoom = std::max(1.0f, std::floor(std::min(r.w / std::max(fw, 2.0f * rx + cote), r.h / (fh + cote))));
        int frame = 0;
        if (const float total = clip->totalDuration(); total > 0.0f) {
            float t = std::fmod(t_, total);
            while (frame + 1 < clip->frameCount() && t >= clip->durations[static_cast<size_t>(frame)]) t -= clip->durations[static_cast<size_t>(frame++)];
        }
        const Vec2 pieds{std::round(r.center().x), std::round(r.center().y + fh * zoom * 0.5f)};
        const Vec2 buste{pieds.x, pieds.y - nova.box.h * 0.5f * zoom};

        ResourceManager& res = g_.app.resources();
        const int n = p.vif.portee == Armure::Aucune ? 0 : p.plaquesVisibles(world);
        const TexturePtr planche = n > 0 ? res.texture(outremonde::armureInfo(p.vif.portee).planche) : nullptr;
        const int pose = static_cast<int>(t_ * outremonde::kIconFps) % outremonde::kIconFrames;
        const Rect* plaque = planche ? outremonde::cadreArmure(res, p.vif.portee, (mini ? "flotte_p" : "flotte_g") + std::to_string(pose)) : nullptr;
        auto plaques = [&](bool devant) {
            if (!plaque) return;
            for (int i = 0; i < n; ++i) {
                const float a = t_ * 1.6f + static_cast<float>(i) * 2.0f * kPi / static_cast<float>(n);
                if ((std::sin(a) > 0.0f) != devant) continue;
                const Vec2 c = buste + Vec2{std::cos(a) * rx, std::sin(a) * 4.0f} * zoom;
                ui.r().drawTexture(*planche, plaque, Rect::fromCenter({std::round(c.x), std::round(c.y)}, {plaque->w * zoom, plaque->h * zoom}));
            }
        };
        plaques(false);
        const Rect src = set->frameRect(*clip, frame);
        const Texture& tenue = nova.skin && forme == outremonde::Forme::Nova ? *nova.skin : *set->texture;  // a suit dresses Nova's own sheet only
        ui.r().drawTexture(tenue, &src, {pieds.x - set->pivot.x * zoom, pieds.y - set->pivot.y * zoom, fw * zoom, fh * zoom});
        plaques(true);
    }

    void close() {
        if (closed_) return;
        closed_ = true;
        g_.app.popScene();
    }

    GameServices& g_;
    GameScene& game_;
    float t_ = 0.0f;
    int avis_ = 0;        // Partie::avisCompte(): only a newer notice is shown
    float avisA_ = 0.0f;  // when the last order was given
    std::string visee_;   // the stop that had the focus at the last frame
    bool bon_ = false;    // the last order was carried out
    bool closed_ = false;
};

}  // namespace

std::unique_ptr<Scene> makeOutremondeArmure(GameServices& g, GameScene& game) { return std::make_unique<ArmureScene>(g, game); }

}  // namespace cosmic
