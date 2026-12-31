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
        // 2.244: the armours shown (Partie::armureMontree: none of a region not built yet), each a stop; the Unisson worn, the
        // others owned have a second stop, « Lier ».
        std::vector<Armure> liste;
        for (int i = 1; i < static_cast<int>(Armure::Count); ++i)
            if (p->armureMontree(static_cast<Armure>(i))) liste.push_back(static_cast<Armure>(i));
        const bool unisson = v.portee == Armure::Unisson;
        auto liable = [&](Armure a) { return unisson && a != Armure::Unisson && v.possede(a); };
        std::vector<Arret> arrets;
        std::vector<int> lierDe(liste.size(), -1);  // the stop « Lier » of each row
        for (size_t r = 0; r < liste.size(); ++r) {
            const int i = static_cast<int>(liste[r]);
            arrets.push_back({"a" + std::to_string(i), Commande::vif(v.possede(liste[r]) ? Ordre::VifPorter : Ordre::VifForger, i), {}});
            if (liable(liste[r])) {
                lierDe[r] = static_cast<int>(arrets.size());
                arrets.push_back({"l" + std::to_string(i), Commande::vif(Ordre::VifLier, i), {}});
            }
        }
        const size_t n = arrets.size();
        cotes_.clear();
        for (size_t r = 0; r < liste.size(); ++r)
            if (lierDe[r] >= 0) cotes_.push_back(static_cast<int>(liste[r]));
        arrets.push_back({"verser", Commande::vif(Ordre::VifVerser), {}});
        arrets.push_back({"reparer", Commande::vif(Ordre::VifReparer), {}});
        for (Arret& a : arrets) a.refus = p->refusVif(*world, a.k);
        const Arret& verser = arrets[n];
        const Arret& reparer = arrets[n + 1];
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

        // The rows of the armours: the room of the right side first (a price, « Porter », « Portée », « Lier »), the effect and
        // what forging takes wrapped in what is left; each row as high as its own words. Many: the list scrolls.
        const float inner = W - 2.0f * pad, gaucheW = ui.s(300), ic = ui.s(64), ps = ui.s(28);
        const float droiteW = std::max({ps + ui.s(4) + width(ui, "88", FontFace::Bold, nfs), width(ui, "\x1F" "armure|Porter", FontFace::Bold, nfs),
                                        width(ui, "\x1F" "armure|Portée", FontFace::Bold, nfs)});
        const float lierW = unisson ? std::max(width(ui, "\x1F" "armure|Lier", FontFace::Bold, bfs), width(ui, "\x1F" "armure|Liée", FontFace::Bold, bfs)) + ui.s(28) : 0.0f;
        const float listeW = inner - gaucheW - ui.s(20);
        const float barreW = ui.s(14);  // the scroll bar's lane, kept whether it shows or not
        const float motsW = listeW - barreW - ui.s(10) - ic - ui.s(14) - ui.s(18) - droiteW - ui.s(16) - (lierW > 0.0f ? lierW + ui.s(10) : 0.0f);
        std::vector<std::string> besoins;  // what forging it takes, for an armour not owned ("": nothing to say)
        std::vector<float> hauteurs;
        float listeH = -gap;
        for (const Armure armure : liste) {
            std::string b;
            if (!v.possede(armure) && *outremonde::armureInfo(armure).plan) {
                b = v.connait(armure) ? std::string("Plan appris") : "Plan : dans un détour de " + p->nomRegion(outremonde::armureInfo(armure).region);
                for (const auto& [id, nb] : outremonde::materiaux(armure)) {
                    const outremonde::Objet* o = p->catalogue().objet(id);
                    b += " · " + (o ? o->name : id) + " " + std::to_string(std::min(nb, p->etat.sac.compte(id))) + "/" + std::to_string(nb);
                }
            }
            besoins.push_back(b);
            const float eh = ui.text().measureWrapped(outremonde::armureInfo(armure).effet, FontFace::Body, ui.s(dfs), motsW).y;
            const float bh = b.empty() ? 0.0f : ui.text().measureWrapped(b, FontFace::Body, ui.s(dfs), motsW).y + ui.s(4);
            hauteurs.push_back(std::max(ic, nh + eh + bh) + ui.s(20));
            listeH += hauteurs.back() + gap;
        }
        // The panel fits the screen: what the list cannot show scrolls.
        const float autour = pad + titleH + nextH + sepH + gap + btnH + gap + avisH + btnH + pad;
        const float corpsH = std::max(std::min(listeH, ui.screenH() - ui.s(40) - autour), ui.s(230) + nextH);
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
            const auto liens = v.liens;
            game_.outremondeOrder(a.k.pack());
            visee_ = a.id;
            avisA_ = t_;
            bon_ = v.reserve() != avant || v.portee != portee || v.liens != liens;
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

        // The armours: icon, name, effect and what forging takes; at the right the price, « Porter » or « Portée » (« Lier »).
        const Rect vue{x1 - listeW, y, listeW, corpsH};
        if (const std::string f = focusId(ui, arrets); f != suivi_) {  // the keys went to another row: it comes into view
            suivi_ = f;
            float top = 0.0f;
            for (size_t r = 0; r < liste.size(); ++r) {
                const std::string id = "a" + std::to_string(static_cast<int>(liste[r]));
                if (!ui.usingPointer() && (f == id || f == "l" + id.substr(1)))
                    ui.setScroll("liste", std::clamp(ui.scrollOffset(), top + hauteurs[r] - corpsH, top));
                top += hauteurs[r] + gap;
            }
        }
        ui.beginScroll("liste", vue, listeH);
        float ry = y - ui.scrollOffset();
        for (size_t r = 0; r < liste.size(); ++r) {
            const auto armure = liste[r];
            const int i = static_cast<int>(armure);
            const Arret& a = *std::find_if(arrets.begin(), arrets.end(), [&](const Arret& x) { return x.id == "a" + std::to_string(i); });
            const ArmureInfo& info = outremonde::armureInfo(armure);
            const Rect rangee{vue.x, ry, listeW - barreW, hauteurs[r]};
            ry += rangee.h + gap;
            const Rect lierR = lierDe[r] >= 0 ? Rect{rangee.right() - ui.s(10) - lierW, rangee.center().y - btnH * 0.4f, lierW, btnH * 0.8f} : Rect{};
            const Rect clic = lierDe[r] >= 0 ? Rect{rangee.x, rangee.y, lierR.x - ui.s(6) - rangee.x, rangee.h} : rangee;
            const bool visible = rangee.intersects(vue);
            const bool pressed = visible && ui.hotspot(a.id, clic) && t_ > 0.15f;
            if (!visible) continue;
            const bool on = ui.focused(a.id), portee = v.portee == armure;
            const bool lie = std::find(v.liens.begin(), v.liens.end(), armure) != v.liens.end();
            art.panel(rangee, ui.s(10), on ? Color{30, 56, 96, 255} : Color{16, 24, 50, 230});
            art.rim(rangee, ui.s(10), on ? kCyan : portee || (unisson && lie) ? kOr : kBord, std::max(1.0f, ui.s(on ? 2.0f : 1.0f)));
            outremonde::icone(ui, outremonde::kVifSheet, cellule(info.icone, on ? t_ : 0.0f), {rangee.x + ui.s(10), rangee.center().y - ic * 0.5f, ic, ic});
            const float right = (lierDe[r] >= 0 ? lierR.x - ui.s(10) : rangee.right()) - ui.s(16);
            if (v.possede(armure)) {
                ui.label(portee ? "\x1F" "armure|Portée" : "\x1F" "armure|Porter", {right, rangee.center().y}, nfs, portee ? kOr : ui.theme().text, Align::Right,
                         FontFace::Bold, VAlign::Middle);
            } else {
                const int prix = p->prixVif(a.k);
                const std::string nombre = std::to_string(prix);
                ui.label(nombre, {right, rangee.center().y}, nfs, v.reserve() >= prix ? kRose : ui.theme().danger, Align::Right, FontFace::Bold, VAlign::Middle);
                outremonde::icone(ui, outremonde::kVifSheet, cellule(outremonde::VifGoutte, 0.0f),
                                  {right - width(ui, nombre, FontFace::Bold, nfs) - ui.s(4) - ps, rangee.center().y - ps * 0.5f, ps, ps});
            }
            const float tx = rangee.x + ui.s(10) + ic + ui.s(14);
            ligne(ui, info.nom, {tx, rangee.y + ui.s(10) + nh * 0.5f}, nfs, motsW, ui.theme().text, FontFace::Bold);
            const float eh = ui.text().measureWrapped(info.effet, FontFace::Body, ui.s(dfs), motsW).y;
            ui.labelWrapped(info.effet, {tx, rangee.y + ui.s(10) + nh}, motsW, dfs, ui.theme().textDim);
            if (!besoins[r].empty()) ui.labelWrapped(besoins[r], {tx, rangee.y + ui.s(10) + nh + eh + ui.s(4)}, motsW, dfs, v.connait(armure) ? kRose : ui.theme().warm);
            if (pressed && a.refus.empty()) {
                donner(a, v.possede(armure) ? "ui_confirm" : "story_clang");
            } else if (pressed) {
                avis_ = p->avisCompte();  // its refusal shows at once, not the last notice
                g_.uiSound("ui_back", 0.6f);
            }
            if (lierDe[r] >= 0) {
                const Arret& l = arrets[static_cast<size_t>(lierDe[r])];
                if (bouton(ui, l.id, lierR, lie ? "\x1F" "armure|Liée" : "\x1F" "armure|Lier", l.refus.empty(), bfs) && t_ > 0.15f) {
                    if (l.refus.empty()) donner(l, "ui_confirm");
                    else avis_ = p->avisCompte();
                }
            }
        }
        ui.endScroll();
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
    /// The focus is on a row that has its « Lier », or on that button: ← → go between the two.
    bool lierPres(const UIContext& ui) const {
        return std::any_of(cotes_.begin(), cotes_.end(), [&](int i) { return ui.focused("a" + std::to_string(i)) || ui.focused("l" + std::to_string(i)); });
    }

    template <class Liste>
    static std::string focusId(const UIContext& ui, const Liste& arrets) {
        for (const auto& a : arrets)
            if (ui.focused(a.id)) return a.id;
        return {};
    }

    /// ↑ ↓ go through every stop in order, around (the spatial move would never reach the second of two buttons side by
    /// side); ← → go between those two only.
    template <class Nom>
    void naviguer(UIContext& ui, size_t n, Nom nom) {
        if (!ui.acceptsInput()) return;
        const InputManager& in = ui.input();
        const bool up = in.menuPressed(Action::MenuUp), down = in.menuPressed(Action::MenuDown);
        // ← → between the two buttons, and between a row and its « Lier »
        ui.consumeNavigation(!ui.focused("verser") && !ui.focused("reparer") && !lierPres(ui), true);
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
    std::string suivi_;   // the stop the list was last scrolled to
    std::vector<int> cotes_;  // the armours whose row has a « Lier » (the Unisson worn)
    bool bon_ = false;    // the last order was carried out
    bool closed_ = false;
};

}  // namespace

std::unique_ptr<Scene> makeOutremondeArmure(GameServices& g, GameScene& game) { return std::make_unique<ArmureScene>(g, game); }

}  // namespace cosmic
