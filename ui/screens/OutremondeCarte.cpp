#include "ui/screens/OutremondeCarte.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <map>
#include <set>

#include <SDL3/SDL.h>

#include "engine/core/Application.h"
#include "engine/input/InputManager.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/TeamArrows.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/OutremondeOutils.h"
#include "ui/widgets/Glyphs.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace outremonde::carte {

int cibleSuivante(const std::vector<Vec2>& points, int courante, Direction d) {
    if (courante < 0 || courante >= static_cast<int>(points.size())) return -1;
    const Vec2 de = points[static_cast<size_t>(courante)];
    int cone = -1, plan = -1;
    float coutCone = std::numeric_limits<float>::max(), coutPlan = coutCone;
    for (int i = 0; i < static_cast<int>(points.size()); ++i) {
        if (i == courante) continue;
        const Vec2 v = points[static_cast<size_t>(i)] - de;
        const float le = d == Droite ? v.x : d == Gauche ? -v.x : d == Bas ? v.y : -v.y;  // along the direction
        const float cote = std::abs(d == Droite || d == Gauche ? v.y : v.x);              // aside
        if (le <= 0.0f) continue;
        const float cout = le + cote;  // aside counted once: twice left targets no arrow reached (docs/OUTREMONDE_VOYAGE.md)
        if (cote <= le && cout < coutCone) cone = i, coutCone = cout;
        if (cout < coutPlan) plan = i, coutPlan = cout;
    }
    return cone >= 0 ? cone : plan;
}

namespace {
Trace g_trace;
}
const Trace& trace() { return g_trace; }

int etatSalle(const std::string& kind, const std::string& region, bool visitee, const std::vector<std::string>& lues) {
    if (visitee) return 2;
    return kind != "cachee" && std::find(lues.begin(), lues.end(), region) != lues.end() ? 1 : 0;
}

int salleSous(const Trace& t, Vec2 p) {
    if (!t.plan.contains(p)) return -1;
    for (const Trace::Salle& s : t.salles)
        if (s.visitee && s.r.contains(p)) return s.salle;
    return -1;
}

}  // namespace outremonde::carte

namespace {

using outremonde::Commande;
using outremonde::Layout;
using outremonde::Partie;
using outremonde::Room;
using outremonde::carte::Trace;
using namespace outremonde::outils;

constexpr const char* kSansBalise = "Aucune balise dans cette salle.";
/// Every sentence the panel may have to hold under its button: its room is the tallest one's.
constexpr const char* kPhrases[] = {
    "Rien n'est enregistré pendant cette visite : le voyage est fermé.",
    "Bats un premier gardien pour voyager.",
    "Tu n'as pas encore touché cette balise.",
    "Bats le gardien de cette région pour y voyager.",
    "Le gardien de cette région n'est pas encore là.",
    "Vers cette balise, on ne part que du Seuil.",
    "Tu y es déjà.",
    "Pas en plein combat, ni dans l'antre d'un gardien.",
    "Approche-toi d'une balise allumée, ou va au Seuil.",
    kSansBalise,
    "D'une balise allumée à une autre, sans rien dépenser.",
};

class CarteScene : public Scene {
public:
    CarteScene(GameServices& g, GameScene& game) : g_(g), game_(game) {}

    void onEnter() override {
        lire();
        touches_.reset();
        viserOuverture();
        centre_ = voulu();
    }
    void update(float dt) override { t_ += dt; }
    bool isOverlay() const override { return false; }  // nothing is drawn again under it: the pause's kept picture is left alone

    void render(float /*alpha*/) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        Partie* p = game_.outremondePartie();
        const GameWorld* world = game_.world();
        if (!p || !world || game_.outremondeLeaving()) {
            close();
            ui.end();
            return;
        }
        Trace& tr = outremonde::carte::g_trace;
        tr = {};
        tr.texteDe = g_.app.text().drawCount();
        tr.images = ++images_;
        ui.pushId("omcarte");
        const Layout& lay = game_.outremondeLayout();
        const float W = ui.screenW(), H = ui.screenH();
        ui.r().fillRect({0, 0, W, H}, Color{5, 8, 18, 255});

        // ------------------------------------------------------------------------------------------ the places, measured
        const float marge = ui.s(16), gap = ui.s(12);
        const float tfs = 30.0f, nfs = readable(ui, 20.0f), sfs = readable(ui, 15.0f), dfs = readable(ui, 16.0f), bfs = readable(ui, 18.0f);
        const float nh = lineHeight(ui, FontFace::Bold, nfs), sh = lineHeight(ui, FontFace::Body, sfs), dh = lineHeight(ui, FontFace::Body, dfs);
        // The head: the title (a quarter of the width at most), then the tab — its name, and under it its state.
        // Won, and usable: a visit where nothing is written (a later version's save) keeps it closed, and says so.
        const bool gagne = p->voyageGagne() && !p->voyageFerme();
        const std::string etatOnglet = p->voyageFerme() ? "fermé" : gagne ? "ouvert" : "bats un gardien";
        const float ongletH = nh + sh + ui.s(14);
        const float teteH = std::max(ongletH, lineHeight(ui, FontFace::Title, tfs) + ui.s(6));
        const float titreW = std::min(W * 0.25f, width(ui, "Grande carte", FontFace::Title, tfs));
        tr.titre = {marge, marge, titreW, teteH};
        ligne(ui, "Grande carte", {tr.titre.x, tr.titre.center().y}, tfs, titreW, kOr, FontFace::Title);
        const float cadenas = gagne ? 0.0f : ui.s(22);
        const float ongletW = std::min(W - 2.0f * marge - titreW - gap,
                                       std::max(width(ui, "Voyager", FontFace::Bold, nfs), width(ui, etatOnglet, FontFace::Body, sfs)) + cadenas + ui.s(36));
        tr.onglet = {tr.titre.right() + gap, marge + (teteH - ongletH) * 0.5f, ongletW, ongletH};
        {
            const Rect& o = tr.onglet;
            ui.r().fillRoundedRect(o, ui.s(8), Color{24, 40, 74, 255});
            ui.r().drawRoundedRect(o, ui.s(8), gagne ? kCyan : kBord, std::max(1.0f, ui.s(1.5f)));
            const float tx = o.x + ui.s(18) + cadenas, room = o.right() - ui.s(18) - tx;
            if (!gagne) dessinerCadenas(ui, {o.x + ui.s(18) + ui.s(7), o.y + ui.s(7) + nh * 0.5f}, ui.theme().textDim);
            ligne(ui, "Voyager", {tx, o.y + ui.s(7) + nh * 0.5f}, nfs, room, gagne ? Color::white() : ui.theme().text, FontFace::Bold);
            ligne(ui, etatOnglet, {tx, o.y + ui.s(7) + nh + sh * 0.5f}, sfs, room, gagne ? kCyan : ui.theme().warm);
            // The only tab, already chosen: a click answers all the same (closed: the sound of an error, the sentence below).
            if (ui.mouseClick("onglet", o) && t_ > 0.15f) {
                if (!gagne) refusA_ = t_;
                g_.uiSound(gagne ? "ui_move" : "ui_error", 0.5f);
            }
        }
        // The foot: one line of hints.
        const float aideH = std::max(ui.s(30), 11.5f / 0.62f);
        tr.pied = {marge, H - marge - aideH, W - 2.0f * marge, aideH};
        const float haut = marge + teteH + gap, bas = tr.pied.y - gap;
        // The panel at the right, the plan in what is left.
        const float panneauW = std::clamp(W * 0.28f, ui.s(320), ui.s(470));
        tr.panneau = {W - marge - panneauW, haut, panneauW, bas - haut};
        tr.plan = {marge, haut, tr.panneau.x - gap - marge, bas - haut};

        // ------------------------------------------------------------------------------------------ the plan's scale
        // One scale, no zoom: the largest that holds the widest region entered, a room of one cell 96 to 184 u wide.
        const float u = ui.scale();
        float k = 184.0f * u / celluleW_;
        for (const Rect& b : regionsBox_)
            if (b.w > 0.0f && b.h > 0.0f) k = std::min(k, std::min((tr.plan.w - ui.s(24)) / b.w, (tr.plan.h - ui.s(24)) / b.h));
        k = std::clamp(k, 96.0f * u / celluleW_, 184.0f * u / celluleW_);
        const Vec2 demi{tr.plan.w * 0.5f / k, tr.plan.h * 0.5f / k};
        auto borner = [&](Vec2 c) {
            // The view stays over the rooms drawn: a world smaller than the frame sits in its middle.
            const Rect& b = toutBox_;
            const float mx = ui.s(12) / k;
            c.x = b.w + 2.0f * mx <= 2.0f * demi.x ? b.center().x : std::clamp(c.x, b.x - mx + demi.x, b.right() + mx - demi.x);
            c.y = b.h + 2.0f * mx <= 2.0f * demi.y ? b.center().y : std::clamp(c.y, b.y - mx + demi.y, b.bottom() + mx - demi.y);
            return c;
        };
        if (!libre_) centre_ = centre_ + (borner(voulu()) - centre_) * std::min(1.0f, 14.0f * std::max(0.0f, g_.app.frameTime() / 1000.0f));
        centre_ = borner(centre_);
        auto ecran = [&](Vec2 m) { return Vec2{tr.plan.center().x + (m.x - centre_.x) * k, tr.plan.center().y + (m.y - centre_.y) * k}; };
        // A room's rectangle on screen. A room smaller than a sign can be read or clicked (a recoin) grows inside its own
        // cell: it stays against the wall of the room it was dug from.
        const float minW = ui.s(28), minH = ui.s(20), jeu = std::max(1.0f, ui.s(1.5f));
        auto dessinDe = [&](size_t i) {
            const Rect& m = lay.rooms[i].rect;
            const Vec2 a = ecran({m.x, m.y});
            Rect r{a.x + jeu, a.y + jeu, m.w * k - 2.0f * jeu, m.h * k - 2.0f * jeu};
            if (r.w >= minW && r.h >= minH) return r;
            const Rect c = cellule(m.center());
            const Vec2 ca = ecran({c.x, c.y});
            const Rect cs{ca.x + jeu, ca.y + jeu, c.w * k - 2.0f * jeu, c.h * k - 2.0f * jeu};
            const float w = std::max(r.w, minW), h = std::max(r.h, minH);
            const float x = std::clamp(r.center().x - w * 0.5f, cs.x, std::max(cs.x, cs.right() - w));
            const float y = std::clamp(r.center().y - h * 0.5f, cs.y, std::max(cs.y, cs.bottom() - h));
            return Rect{x, y, w, h};
        };
        // The rooms of the frame, the small ones first: drawn last, tried first by a click.
        for (int petites = 1; petites >= 0; --petites)
            for (size_t i = 0; i < lay.rooms.size(); ++i) {
                if (etats_[i] == 0 || (petite_[i] != 0) != (petites != 0)) continue;
                const Rect r = dessinDe(i);
                if (r.intersects(tr.plan)) tr.salles.push_back({static_cast<int>(i), r, etats_[i] == 2});
            }

        // ------------------------------------------------------------------------------------------ the keys, the mouse
        const float entree = 0.15f;  // the key that opened the screen is not this screen's
        if (ui.acceptsInput() && t_ > entree) {
            const InputManager& in = ui.input();
            // The arrows jump from target to target; the view follows.
            // … on a press of their own: a direction held since the screen opened (the pause's row reached with it) waits
            // for its release, or the aim chosen on opening would be left before she asked for anything.
            touches_.update(in);
            const bool gauche = touches_.pressed(in, Action::MenuLeft), droite = touches_.pressed(in, Action::MenuRight);
            const bool montee = touches_.pressed(in, Action::MenuUp), descente = touches_.pressed(in, Action::MenuDown);
            ui.consumeNavigation(true, true);
            if (gauche || droite || montee || descente) {
                using namespace outremonde::carte;
                const Direction d = droite ? Droite : gauche ? Gauche : descente ? Bas : Haut;
                sauter(d);
            }
            // The next region, the one before (Tab, Maj + Tab; Y, X).
            const bool suivante = in.keyPressedFor(Action::ViewPartNext, true), precedente = in.keyPressedFor(Action::ViewPartPrev, true);
            if (suivante || precedente) changerRegion(precedente || in.shift() ? -1 : 1);
            else if (in.padPressed(Action::ViewPartNext)) changerRegion(1);
            else if (in.padPressed(Action::ViewPartPrev)) changerRegion(-1);
            // The mouse: a click aims (it never travels), a drag of more than 6 px moves the view, the wheel too.
            const Vec2 souris = in.mousePos();
            if (in.mousePressed(SDL_BUTTON_LEFT) && tr.plan.contains(souris)) {
                appui_ = true;
                glisse_ = false;
                appuiA_ = dernier_ = souris;
            }
            if (appui_ && in.mouseDown(SDL_BUTTON_LEFT)) {
                if (!glisse_ && (souris - appuiA_).length() > 6.0f) glisse_ = true;
                if (glisse_) {
                    centre_ = borner(centre_ - (souris - dernier_) / k);
                    libre_ = true;
                }
                dernier_ = souris;
            }
            if (appui_ && in.mouseReleased(SDL_BUTTON_LEFT)) {
                appui_ = false;
                if (!glisse_ && (souris - appuiA_).length() <= 6.0f) {
                    if (const int s = outremonde::carte::salleSous(tr, souris); s >= 0 && s != viseeSalle_) {
                        viserSalle(s);
                        g_.uiSound("ui_move", 0.5f);
                    }
                }
            }
            if (!in.mouseDown(SDL_BUTTON_LEFT)) appui_ = false;
            if (const float molette = in.wheel(); molette != 0.0f && tr.plan.contains(souris)) {
                const float pas = molette * ui.s(90) / k;
                centre_ = borner(in.shift() ? Vec2{centre_.x - pas, centre_.y} : Vec2{centre_.x, centre_.y - pas});
                libre_ = true;
            }
            ui.claimWheel(tr.plan);
        }

        // ------------------------------------------------------------------------------------------ the plan
        ui.r().fillRoundedRect(tr.plan, ui.s(10), Color{9, 14, 30, 255});
        ui.r().pushClip(tr.plan);
        const int ici = game_.outremondeRoom();
        for (auto it = tr.salles.rbegin(); it != tr.salles.rend(); ++it) {
            const size_t i = static_cast<size_t>(it->salle);
            const outremonde::Region* region = lay.region(lay.rooms[i].region);
            const Color c = region ? region->color : Color{150, 160, 180, 255};
            const float rad = std::min(ui.s(6), it->r.h * 0.3f);
            if (it->visitee) ui.r().fillRoundedRect(it->r, rad, Color{static_cast<uint8_t>(c.r / 3), static_cast<uint8_t>(c.g / 3), static_cast<uint8_t>(c.b / 3), 255});
            // A hidden room found: its outline in gold, and a gold gem in its corner (where there is room for one).
            const bool secrete = it->visitee && lay.rooms[i].kind == "cachee";
            ui.r().drawRoundedRect(it->r, rad, secrete ? kOr : it->visitee ? c : c.withAlpha(120), std::max(1.0f, ui.s(it->visitee ? 2.0f : 1.0f)));
            if (secrete) {
                const float g = std::min({ui.s(7), it->r.w * 0.25f, it->r.h * 0.25f});
                if (g >= ui.s(3)) {
                    const Vec2 m{it->r.right() - g - ui.s(3), it->r.y + g + ui.s(3)};
                    ui.r().fillConvexPolygon({{m.x, m.y - g}, {m.x + g, m.y}, {m.x, m.y + g}, {m.x - g, m.y}}, kOr);
                }
            }
        }
        // The signs, one place each in the upper half of the room: the balise (or the Seuil's house) at the left, Nova
        // in the middle, the right one kept for a pin. A small room shows one: Nova.
        const float sw = ui.s(20), shh = ui.s(24);
        for (const Trace::Salle& s : tr.salles) {
            if (!s.visitee) continue;
            const bool etroite = s.r.w < 3.0f * sw + ui.s(16) || s.r.h < 2.0f * shh;
            const float sy = etroite ? s.r.center().y - shh * 0.5f : s.r.y + std::max(ui.s(2), (s.r.h * 0.5f - shh) * 0.5f);
            if (s.salle == ici) {
                const Rect m{s.r.center().x - sw * 0.5f, etroite ? std::clamp(sy, s.r.y, std::max(s.r.y, s.r.bottom() - shh)) : sy, sw, etroite ? std::min(shh, s.r.h) : shh};
                ui.r().drawRing(m.center(), std::min(m.w, m.h) * 0.36f, std::max(1.5f, ui.s(3)), ui.theme().accent);
                tr.signes.push_back({s.salle, Trace::Nova, m});
            }
            if (etroite) continue;
            const Rect m{s.r.x + ui.s(4), sy, sw, shh};
            for (const Cible& c : cibles_) {
                if (c.salle != s.salle) continue;
                const Trace::Signe signe = c.rang == Partie::kVersSeuil ? Trace::Seuil : c.etat == 0 ? Trace::BaliseOuverte : c.etat == 1 ? Trace::BaliseFermee : Trace::BaliseVue;
                dessinerSigne(ui, m, signe);
                tr.signes.push_back({s.salle, signe, m});
                break;  // one place: the first target of the room (its others are reached all the same, by the arrows)
            }
        }
        // The room aimed at: a thick frame around it.
        for (const Trace::Salle& s : tr.salles)
            if (s.salle == viseeSalle_) {
                const float pulse = 0.5f + 0.5f * std::sin(t_ * 5.0f);
                ui.r().drawRoundedRect(s.r.expanded(ui.s(2)), ui.s(7), Color::white().withAlphaF(0.75f + 0.25f * pulse), std::max(2.0f, ui.s(4)));
            }
        ui.r().popClip();
        ui.r().drawRoundedRect(tr.plan, ui.s(10), kBord, std::max(1.0f, ui.s(1.5f)));

        // ------------------------------------------------------------------------------------------ the panel
        ui.panel(tr.panneau, false, 12);
        const float pad = ui.s(14);
        const float x0 = tr.panneau.x + pad, inner = tr.panneau.w - 2.0f * pad;
        const float btnH = std::max(ui.s(44), lineHeight(ui, FontFace::Bold, bfs) + ui.s(14));
        // From the bottom, kept first: « Fermer », the button, the sentence under it (the tallest one's room).
        tr.fermer = {x0, tr.panneau.bottom() - pad - btnH, inner, btnH};
        float phraseH = 0.0f;
        for (const char* phrase : kPhrases) phraseH = std::max(phraseH, ui.text().measureWrapped(phrase, FontFace::Body, ui.s(dfs), inner).y);
        const Rect phrase{x0, tr.fermer.y - ui.s(10) - phraseH, inner, phraseH};
        tr.bouton = {x0, phrase.y - ui.s(8) - btnH, inner, btnH};
        const float limite = tr.bouton.y - ui.s(10);
        // From the top: the region, its rooms entered, its network, the room aimed at, what the tool does. A line that
        // has no room is not drawn.
        float y = tr.panneau.y + pad;
        const std::string regionId = viseeSalle_ >= 0 ? lay.rooms[static_cast<size_t>(viseeSalle_)].region : std::string();
        const outremonde::Region* region = lay.region(regionId);
        if (region && y + nh + ui.s(8) <= limite) {
            const float fl = regions_.size() > 1 ? ui.s(30) : 0.0f;  // the arrows: only where there is another region to go to
            const Rect line{x0, y, inner, nh + ui.s(8)};
            if (fl > 0.0f) {
                const Rect g{line.x, line.y, fl, line.h}, d{line.right() - fl, line.y, fl, line.h};
                bool sg = false, sd = false;
                const bool cg = ui.mouseClick("regprec", g, &sg), cd = ui.mouseClick("regsuiv", d, &sd);
                i18n::Verbatim signes;  // arrows, not words
                ui.label("‹", g.center(), nfs, sg ? Color::white() : ui.theme().textDim, Align::Center, FontFace::Bold, VAlign::Middle);
                ui.label("›", d.center(), nfs, sd ? Color::white() : ui.theme().textDim, Align::Center, FontFace::Bold, VAlign::Middle);
                if (t_ > entree && (cg || cd)) changerRegion(cg ? -1 : 1);
            }
            ligne(ui, region->name, {line.center().x, line.center().y}, nfs, inner - 2.0f * fl - ui.s(8), region->color, FontFace::Bold, Align::Center);
            y += line.h;
        }
        if (region && y + dh <= limite) {
            const auto [vues, total] = comptes_[regionId];
            ligne(ui, std::format("Salles visitées : {} / {}", vues, total), {x0, y + dh * 0.5f}, dfs, inner, ui.theme().text);
            y += dh + ui.s(2);
        }
        if (region && y + dh <= limite) {
            // The hidden rooms entered (how many there are is theirs to find: no total).
            ligne(ui, std::format("Secrets trouvés : {}", secrets_[regionId]), {x0, y + dh * 0.5f}, dfs, inner, kOr);
            y += dh + ui.s(2);
        }
        if (region && y + dh <= limite) {
            const bool allume = p->regionOuverte(regionId);
            ligne(ui, allume ? "Réseau allumé" : "Réseau éteint", {x0, y + dh * 0.5f}, dfs, inner, allume ? kCyan : ui.theme().textDim);
            y += dh + ui.s(8);
        }
        const Cible* cible = viseeCible_ >= 0 ? &cibles_[static_cast<size_t>(viseeCible_)] : nullptr;
        if (cible && y + ui.s(10) + nh <= limite) {
            ui.separator({x0, y}, inner);
            y += ui.s(10);
            const std::string nom = cible->rang == Partie::kVersSeuil                                              ? "Le Seuil"
                                    : !p->regionOuverte(regionId) && p->derniereDeSaRegion(cible->rang) && gagne ? "Dernière balise touchée"
                                                                                                                 : "Balise";
            const float loin = cible->salle == ici ? -1.0f : (cible->monde - world->player().feet()).length();
            ligne(ui, TeamArrows::label(nom, false, loin), {x0, y + nh * 0.5f}, nfs, inner, Color::white(), FontFace::Bold);
            y += nh + ui.s(4);
        }
        if (const char* mots = "D'une balise allumée à une autre, sans rien dépenser.";
            y + ui.text().measureWrapped(mots, FontFace::Body, ui.s(dfs), inner).y <= limite)
            ui.labelWrapped(mots, {x0, y}, inner, dfs, ui.theme().textDim);

        // The button: the travel aimed at. Refused, it says why and answers with the sound of an error: never a mute button.
        const bool permis = cible && refus_.empty();
        ui.setFocus("go");  // the only stop: Entrée always acts on the room aimed at
        const std::string action = p->voyageFerme() ? "Voyager : fermé pendant cette visite" : gagne ? "Voyager" : "Voyager : bats un gardien";
        const bool presse = ui.hotspot("go", tr.bouton);  // pressed even when refused: it answers
        {
            const Rect& b = tr.bouton;
            const float rad = std::min(b.h * 0.25f, ui.s(8));
            ui.r().fillRoundedRect(b, rad, permis ? Color{30, 70, 104, 255} : Color{14, 20, 40, 220});
            ui.r().drawRoundedRect(b, rad, permis ? kCyan : ui.theme().textDim, std::max(1.0f, ui.s(1.5f)));
            ligne(ui, action, b.center(), bfs, b.w - ui.s(20), permis ? Color::white() : ui.theme().textDim, FontFace::Bold, Align::Center);
        }
        const std::string dit = cible ? refus_ : std::string(kSansBalise);
        if (!dit.empty()) {
            const bool vif = t_ - refusA_ < 0.6f;
            ui.labelWrapped(dit, {phrase.x, phrase.y}, inner, dfs, vif ? ui.theme().danger : ui.theme().warm);
        }
        if (presse && t_ > entree) {
            if (permis) {
                game_.outremondeOrder(Commande::voyager(cible->rang).pack());
                if (game_.outremondeLeaving()) {
                    g_.uiSound("ui_confirm", 0.6f);
                } else {  // the rules changed their mind between the aim and the order: said, as any refusal
                    refus_ = p->refusVoyage(*world, cible->rang);
                    refusA_ = t_;
                    g_.uiSound("ui_error", 0.5f);
                }
            } else {
                refusA_ = t_;
                g_.uiSound("ui_error", 0.5f);
            }
        }
        bool survol = false;
        const bool fermer = ui.mouseClick("fermer", tr.fermer, &survol) && t_ > entree;
        ui.r().fillRoundedRect(tr.fermer, std::min(tr.fermer.h * 0.25f, ui.s(8)), survol ? Color{30, 70, 104, 255} : Color{18, 28, 56, 255});
        ui.r().drawRoundedRect(tr.fermer, std::min(tr.fermer.h * 0.25f, ui.s(8)), survol ? kCyan : kBord, std::max(1.0f, ui.s(1.5f)));
        ligne(ui, "Fermer", tr.fermer.center(), bfs, inner - ui.s(20), survol ? Color::white() : ui.theme().text, FontFace::Bold, Align::Center);

        // ------------------------------------------------------------------------------------------ the hints
        {
            struct Aide {
                std::vector<Action> touches;
                const char* mots;
            };
            std::vector<Aide> aides = {{{Action::MenuConfirm}, "Voyager"}, {{Action::MenuBack}, "Fermer"},
                                       {{Action::MenuLeft, Action::MenuRight, Action::MenuUp, Action::MenuDown}, "Viser"}};
            if (regions_.size() > 1) aides.push_back({{Action::ViewPartNext}, "Région suivante"});
            float x = tr.pied.x;
            const float espace = aideH * 0.9f;
            for (const Aide& a : aides) {
                float w = aideH * 0.3f + ui.text().measure(a.mots, FontFace::Body, aideH * 0.62f).x;
                for (const Action t : a.touches) w += Glyphs::measureAction(ui, t, aideH) + ui.s(2);
                if (x + w > tr.pied.right()) break;  // as many as there is room for
                float gx = x;
                for (size_t i = 0; i + 1 < a.touches.size(); ++i) gx += Glyphs::drawAction(ui, a.touches[i], {gx, tr.pied.center().y}, aideH) + ui.s(2);
                Glyphs::drawHint(ui, a.touches.back(), a.mots, {gx, tr.pied.center().y}, aideH);
                x += w + espace;
                ++tr.aides;
            }
        }

        tr.viseeSalle = viseeSalle_;
        tr.viseeRang = cible ? cible->rang : -1;
        tr.gagne = gagne;
        tr.refus = dit;
        tr.texteA = g_.app.text().drawCount();
        ui.popId();
        if (game_.outremondeLeaving() || fermer || (t_ > entree && ui.backPressed())) {
            if (!game_.outremondeLeaving()) g_.uiSound("ui_back", 0.6f);
            close();
        }
        ui.end();
    }

private:
    /// A target of « Voyager »: the Seuil, a balise touched or seen, in a room entered.
    struct Cible {
        int salle = -1;
        int rang = -1;  // in Partie::reseau, Partie::kVersSeuil the Seuil
        Vec2 monde;     // where the arrows jump from and to
        int etat = 0;   // 0 one can travel to (from somewhere), 1 touched in a region still closed, 2 seen, never touched
    };

    /// Read once, the world waiting under the pause: the rooms to draw, the regions, the targets.
    void lire() {
        const Layout& lay = game_.outremondeLayout();
        const Partie* p = game_.outremondePartie();
        const outremonde::Save& save = game_.outremondeSaveData();
        const size_t n = lay.rooms.size();
        etats_.assign(n, 0);
        petite_.assign(n, 0);
        cibles_.clear();
        regions_.clear();
        regionsBox_.clear();
        comptes_.clear();
        secrets_.clear();
        if (!p || n == 0) return;
        // A cell of the grid: the smallest room that is not a recoin (the generator's rooms are whole cells).
        celluleW_ = celluleH_ = 0.0f;
        origine_ = {lay.rooms[0].rect.x, lay.rooms[0].rect.y};
        for (const Room& r : lay.rooms) {
            if (r.id.starts_with("recoin_")) continue;
            celluleW_ = celluleW_ <= 0.0f ? r.rect.w : std::min(celluleW_, r.rect.w);
            celluleH_ = celluleH_ <= 0.0f ? r.rect.h : std::min(celluleH_, r.rect.h);
            origine_ = {std::min(origine_.x, r.rect.x), std::min(origine_.y, r.rect.y)};
        }
        if (celluleW_ <= 0.0f || celluleH_ <= 0.0f) celluleW_ = lay.rooms[0].rect.w, celluleH_ = lay.rooms[0].rect.h;
        celluleW_ = std::max(celluleW_, 16.0f);
        celluleH_ = std::max(celluleH_, 16.0f);
        const std::vector<std::string>& lues = p->etat.cartes;
        bool premier = true;
        for (size_t i = 0; i < n; ++i) {
            const Room& r = lay.rooms[i];
            const bool cachee = r.kind == "cachee";
            // Entered: full. Known from a region's map: its outline. A hidden room never entered: nothing, not even counted.
            etats_[i] = outremonde::carte::etatSalle(r.kind, r.region, save.visited.contains(r.id), lues);
            petite_[i] = r.rect.w < celluleW_ * 0.5f || r.rect.h < celluleH_ * 0.5f;
            auto& [vues, total] = comptes_[r.region];
            if (etats_[i] == 2) ++vues;
            if (etats_[i] == 2 && cachee) ++secrets_[r.region];
            if (etats_[i] == 2 || !cachee) ++total;
            if (etats_[i] == 0) continue;
            toutBox_ = premier ? r.rect : unir(toutBox_, r.rect);
            premier = false;
            if (etats_[i] != 2) continue;
            const auto it = std::find(regions_.begin(), regions_.end(), r.region);
            if (it == regions_.end()) {
                regions_.push_back(r.region);
                regionsBox_.push_back(r.rect);
            } else {
                Rect& b = regionsBox_[static_cast<size_t>(it - regions_.begin())];
                b = unir(b, r.rect);
            }
        }
        // The targets: the Seuil, then the balises of the network touched, or seen in a room entered.
        for (size_t i = 0; i < n; ++i)
            if (lay.rooms[i].kind == "seuil" && etats_[i] == 2) {
                cibles_.push_back({static_cast<int>(i), Partie::kVersSeuil, lay.rooms[i].rect.center(), 0});
                break;
            }
        const std::vector<Partie::Relais>& reseau = p->reseau();
        for (int rang = 0; rang < static_cast<int>(reseau.size()); ++rang) {
            const Partie::Relais& b = reseau[static_cast<size_t>(rang)];
            if (b.salle < 0 || static_cast<size_t>(b.salle) >= n || etats_[static_cast<size_t>(b.salle)] != 2) continue;
            const bool touchee = p->touchee(rang);
            if (!touchee && !game_.explored().seenPoint(b.pieds - Vec2{0.0f, 16.0f})) continue;
            const int etat = !touchee ? 2 : p->joignable(rang) && p->voyageGagne() && !p->voyageFerme() ? 0 : 1;
            cibles_.push_back({b.salle, rang, b.pieds, etat});
        }
    }

    static Rect unir(const Rect& a, const Rect& b) {
        const float x = std::min(a.x, b.x), y = std::min(a.y, b.y);
        return {x, y, std::max(a.right(), b.right()) - x, std::max(a.bottom(), b.bottom()) - y};
    }

    /// The cell of the grid holding this point of the world.
    Rect cellule(Vec2 m) const {
        const float cx = std::floor((m.x - origine_.x) / celluleW_), cy = std::floor((m.y - origine_.y) / celluleH_);
        return {origine_.x + cx * celluleW_, origine_.y + cy * celluleH_, celluleW_, celluleH_};
    }

    /// Where the view wants to be: on the room aimed at.
    Vec2 voulu() const {
        const Layout& lay = game_.outremondeLayout();
        if (viseeSalle_ >= 0 && static_cast<size_t>(viseeSalle_) < lay.rooms.size()) return lay.rooms[static_cast<size_t>(viseeSalle_)].rect.center();
        return toutBox_.center();
    }

    void viserCible(int c) {
        viseeCible_ = c;
        viseeSalle_ = cibles_[static_cast<size_t>(c)].salle;
        relire();
    }
    /// A room clicked: its target when it has one (the one a travel reaches first), else the room alone.
    void viserSalle(int salle) {
        viseeSalle_ = salle;
        viseeCible_ = -1;
        for (int etat = 0; etat <= 2 && viseeCible_ < 0; ++etat)
            for (size_t c = 0; c < cibles_.size() && viseeCible_ < 0; ++c)
                if (cibles_[c].salle == salle && cibles_[c].etat == etat) viseeCible_ = static_cast<int>(c);
        relire();
    }
    /// Why the travel aimed at is refused: asked when the aim changes, never at each frame (it reads every entity).
    void relire() {
        const Partie* p = game_.outremondePartie();
        const GameWorld* w = game_.world();
        refus_ = p && w && viseeCible_ >= 0 ? p->refusVoyage(*w, cibles_[static_cast<size_t>(viseeCible_)].rang) : std::string();
    }

    /// On opening, the aim is already the useful travel: at the Seuil, the last balise she stood at that she can go to; at a
    /// balise, the Seuil; else the target nearest to Nova.
    void viserOuverture() {
        const Partie* p = game_.outremondePartie();
        const GameWorld* w = game_.world();
        viseeSalle_ = game_.outremondeRoom();
        viseeCible_ = -1;
        if (!p || !w || cibles_.empty()) return;
        auto cibleDe = [&](int rang) {
            for (size_t c = 0; c < cibles_.size(); ++c)
                if (cibles_[c].rang == rang) return static_cast<int>(c);
            return -1;
        };
        int choix = -1;
        if (p->voyageGagne() && p->dansSeuil(*w)) {
            for (auto it = p->balises.rbegin(); it != p->balises.rend() && choix < 0; ++it)
                if (const int rang = p->rangDe(*it); rang >= 0 && p->refusDestination(rang, true).empty()) choix = cibleDe(rang);
        } else if (p->voyageGagne() && p->balisePres(*w)) {
            choix = cibleDe(Partie::kVersSeuil);
        }
        if (choix < 0) {
            const Vec2 nova = w->player().feet();
            float mieux = std::numeric_limits<float>::max();
            for (size_t c = 0; c < cibles_.size(); ++c)
                if (const float d = (cibles_[c].monde - nova).length(); d < mieux) mieux = d, choix = static_cast<int>(c);
        }
        viserCible(choix);
    }

    void sauter(outremonde::carte::Direction d) {
        if (cibles_.empty()) return;
        libre_ = false;  // the view moved with the mouse follows the aim again
        std::vector<Vec2> points;
        for (const Cible& c : cibles_) points.push_back(c.monde);
        int de = viseeCible_;
        if (de < 0) {
            // A room with no target is aimed at (a click): the jump starts from it.
            points.push_back(voulu());
            de = static_cast<int>(points.size()) - 1;
        }
        const int vers = outremonde::carte::cibleSuivante(points, de, d);
        if (vers < 0 || vers >= static_cast<int>(cibles_.size())) return;
        viserCible(vers);
        g_.uiSound("ui_move", 0.5f);
    }

    /// The next region entered (or the one before): its last balise touched, else its first room entered.
    void changerRegion(int sens) {
        if (regions_.size() < 2) return;
        const Layout& lay = game_.outremondeLayout();
        const Partie* p = game_.outremondePartie();
        const std::string ici = viseeSalle_ >= 0 ? lay.rooms[static_cast<size_t>(viseeSalle_)].region : std::string();
        const auto it = std::find(regions_.begin(), regions_.end(), ici);
        const size_t n = regions_.size();
        const size_t rang = it == regions_.end() ? 0 : (static_cast<size_t>(it - regions_.begin()) + n + static_cast<size_t>(sens > 0 ? 1 : n - 1)) % n;
        const std::string& region = regions_[rang];
        libre_ = false;
        g_.uiSound("ui_move", 0.5f);
        if (p)
            for (auto b = p->balises.rbegin(); b != p->balises.rend(); ++b) {
                const int r = p->rangDe(*b);
                if (r < 0 || p->reseau()[static_cast<size_t>(r)].region != region) continue;
                for (size_t c = 0; c < cibles_.size(); ++c)
                    if (cibles_[c].rang == r) return viserCible(static_cast<int>(c));
            }
        for (size_t c = 0; c < cibles_.size(); ++c)
            if (lay.rooms[static_cast<size_t>(cibles_[c].salle)].region == region) return viserCible(static_cast<int>(c));
        for (size_t i = 0; i < lay.rooms.size(); ++i)
            if (etats_[i] == 2 && lay.rooms[i].region == region) return viserSalle(static_cast<int>(i));
    }

    /// A sign in its place `m` (20 × 24 u): a shape each, not a colour alone.
    void dessinerSigne(UIContext& ui, const Rect& m, Trace::Signe signe) const {
        Renderer& r = ui.r();
        const float e = std::max(1.5f, ui.s(2.5f));
        if (signe == Trace::Seuil) {  // a house
            const Color c = kOr;
            const float w = m.w * 0.72f, top = m.y + m.h * 0.2f, mur = m.y + m.h * 0.52f, sol = m.y + m.h * 0.88f;
            r.fillTriangle({m.center().x, top}, {m.center().x - w * 0.62f, mur}, {m.center().x + w * 0.62f, mur}, c);
            r.fillRect({m.center().x - w * 0.42f, mur, w * 0.84f, sol - mur}, c);
            return;
        }
        // A flag: full (one can travel there), hollow (touched, its region still closed), grey and barred (seen, never touched).
        const Color c = signe == Trace::BaliseOuverte ? kCyan : signe == Trace::BaliseFermee ? Color{196, 214, 240, 255} : Color{128, 136, 156, 255};
        const float mx = m.x + m.w * 0.24f, top = m.y + m.h * 0.14f, sol = m.y + m.h * 0.88f;
        const Vec2 a{mx, top}, b{m.x + m.w * 0.92f, top + m.h * 0.2f}, d{mx, top + m.h * 0.4f};
        r.drawLine({mx, top}, {mx, sol}, c, e);
        if (signe == Trace::BaliseOuverte) {
            r.fillTriangle(a, b, d, c);
        } else {
            r.drawLine(a, b, c, e);
            r.drawLine(b, d, c, e);
        }
        if (signe == Trace::BaliseVue) r.drawLine({m.x + m.w * 0.08f, sol}, {m.x + m.w * 0.92f, top}, c, e);
    }

    /// A padlock, its middle at `m`.
    void dessinerCadenas(UIContext& ui, Vec2 m, Color c) const {
        Renderer& r = ui.r();
        const float w = ui.s(13), h = ui.s(10);
        r.drawArc({m.x, m.y - h * 0.2f}, w * 0.3f, std::max(1.5f, ui.s(2.2f)), kPi, 2.0f * kPi, c);
        r.fillRoundedRect({m.x - w * 0.5f, m.y - h * 0.2f, w, h}, ui.s(2), c);
    }

    void close() {
        if (closed_) return;
        closed_ = true;
        g_.app.popScene();
    }

    GameServices& g_;
    GameScene& game_;
    float t_ = 0.0f;
    FreshKeys touches_;
    uint64_t images_ = 0;
    bool closed_ = false;
    // Read on opening.
    std::vector<uint8_t> etats_;   // room by room: 0 not shown, 1 known from a region's map, 2 entered
    std::vector<uint8_t> petite_;  // smaller than half a cell (a recoin)
    std::vector<Cible> cibles_;
    std::vector<std::string> regions_;  // those with a room entered, in the order of the world
    std::vector<Rect> regionsBox_;
    std::map<std::string, int> secrets_;  // region -> hidden rooms entered (« Secrets trouvés »)
    std::map<std::string, std::pair<int, int>> comptes_;  // region -> rooms entered, rooms known to exist (the hidden ones never entered: not counted)
    Rect toutBox_;
    float celluleW_ = 1152.0f, celluleH_ = 640.0f;
    Vec2 origine_;
    // The aim, the view.
    int viseeSalle_ = -1, viseeCible_ = -1;
    std::string refus_;
    float refusA_ = -10.0f;
    Vec2 centre_;         // the point of the world at the middle of the plan
    bool libre_ = false;  // moved with the mouse: it stays there until the next aim with the arrows
    bool appui_ = false, glisse_ = false;
    Vec2 appuiA_, dernier_;
};

}  // namespace

std::unique_ptr<Scene> makeOutremondeCarte(GameServices& g, GameScene& game) { return std::make_unique<CarteScene>(g, game); }

}  // namespace cosmic
