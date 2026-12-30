// L'Outremonde, le mode admin de la pause (docs/OUTREMONDE_VOYAGE.md « Mode admin », 2.212): every room of the world
// filed in folders that open and close — its bosses, each type of room, the Seuil, the dens, the sanctuaries, the hidden
// rooms, the ordinary ones — and a click (Entrée, A) sends Nova there. Shown to an administrator's account only; the
// travel is an order given to the game (Ordre::Admin), and the scene places her only if the account is still one.
// 2.217: « Commenter cette salle » sends a remark on the room Nova stands in (POST /outremonde/comments); the site shows
// it with how far its handling went (Admin › Config › Commentaires des salles).
// 2.220: a boss of the list is fought again even if beaten (Commande::admin rejouer); the force shown is the site's
// (Admin › Config › Force selon la distance, outremonde::forceReglee).
// 2.228: « Éditer cette salle » opens the level editor on the room Nova stands in, cut from the world as built
// (outremonde::salleAEditer); the editor sends it to Cosmic Online as a touch-up (LevelEditorRetouche.cpp).
// 2.232: « Toutes les formes à l'essai » gives every playable form for her next visits (an order, Commande::adminFormes:
// the scene gives them to an administrator's account only); chosen again, she is back to the forms she won.
// 2.238: filed by region first (the world's order), then by kind of room inside each region (its bosses among them).
// 2.239: a room whose passages lead to another region says where (« → La Mer de nuages »), and is also in its region's
// « Passages entre régions », the first folder.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <memory>
#include <set>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "CosmicVersion.h"
#include "game/GameServices.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/Monde.h"
#include "game/outremonde/Partie.h"
#include "game/outremonde/Retouche.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondeCarte.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/FolderList.h"
#include "ui/widgets/Glyphs.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

constexpr const char* kBoss = "Boss";
constexpr const char* kFormes = "Formes de Nova";
constexpr const char* kPassages = "Passages entre régions";

/// The folder of a room without a type of the catalogue: its kind.
std::string dossierDeSorte(const std::string& sorte) {
    if (sorte == "seuil") return "Le Seuil";
    if (sorte == "gardien") return "Antres des gardiens";
    if (sorte == "sanctuaire") return "Sanctuaires";
    if (sorte == "cachee") return "Salles cachées";
    if (sorte == "salle") return "Salles ordinaires";
    return "Autres salles";
}

class OutremondeAdmin : public Scene {
public:
    OutremondeAdmin(GameServices& g, GameScene& game) : g_(g), game_(game) {
        const outremonde::Layout& layout = game_.outremondeLayout();
        if (const int i = game_.outremondeRoom(); i >= 0 && i < static_cast<int>(layout.rooms.size())) salle_ = layout.rooms[static_cast<size_t>(i)].id;
        const outremonde::Monde monde = outremonde::Monde::lire();
        auto regionName = [&](const std::string& id) {
            for (const outremonde::Monde::Lieu& l : monde.regions)
                if (l.region.id == id) return l.region.name;
            return id;
        };
        int rang = 0;
        for (const outremonde::Monde::Fichier& f : monde.fichiers)
            for (const outremonde::Monde::Fichier::Salle& s : f.liste) {
                const auto t = monde.types.find(s.type);
                const std::string region = regionName(s.region);
                // 2.216: how much stronger its creatures are than near the Seuil (outremonde.py force_de), before going.
                std::string detail = i18n::tr(region);
                const float force = outremonde::forceReglee(s.force);
                if (const int pv = static_cast<int>(std::lround((force - 1.0f) * 100.0f)); pv > 0)
                    detail += "   ·   " + i18n::tr("créatures : PV et coups +" + std::to_string(pv) + " %, attaques " +
                                                   std::to_string(static_cast<int>(std::lround((force - 1.0f) * 50.0f))) + " % plus fréquentes");
                if (s.id == salle_) rangIci_ = rang;
                if (std::find(regions_.begin(), regions_.end(), region) == regions_.end()) regions_.push_back(region);  // the world's order
                std::string titre = s.id;
                for (size_t i = 0; i < s.vers.size(); ++i) titre += (i ? ", " : "   → ") + i18n::tr(regionName(s.vers[i]));
                add(region, t != monde.types.end() ? t->second : dossierDeSorte(s.type), s.id, titre, detail, rang);
                if (!s.vers.empty()) add(region, kPassages, s.id, titre, detail, rang);
                for (const std::string& b : s.boss) {
                    const EnemyDefinition* d = g_.content.enemy(b);
                    const std::string nom = d ? i18n::tr(d->name) : b;
                    add(region, kBoss, nom, nom, s.id + " · " + i18n::tr(region) + " · " + i18n::tr("combat rejoué, même déjà battu"), rang, true);
                }
                ++rang;
            }
        // 2.232: the forms on trial (those the game plays), or back to hers.
        const outremonde::Partie* partie = game_.outremondePartie();
        const bool essai = partie && partie->etat.essaiFormes;
        std::string noms;
        for (int i = 1; i < outremonde::kFormes; ++i)
            if (outremonde::formesJouables() & outremonde::formeBit(static_cast<outremonde::Forme>(i)))
                noms += (noms.empty() ? "" : ", ") + i18n::tr(outremonde::formeInfo(static_cast<outremonde::Forme>(i)).name);
        regions_.insert(regions_.begin(), kFormes);
        entries_[kFormes].push_back({kFormes, "0", static_cast<int>(items_.size())});
        items_.push_back({i18n::tr(essai ? "Arrêter l'essai des formes" : "Toutes les formes à l'essai"),
                          essai ? i18n::tr("Nova reprend les formes qu'elle a gagnées") : noms, rangIci_, false, true});
    }

    bool isOverlay() const override { return false; }
    void onEnter() override { g_.ui.setFocus("omadmin/close"); }
    void onResume() override { g_.ui.setFocus(salle_.empty() ? "omadmin/close" : "omadmin/edit"); }  // back from the editor

    void render(float) override {
        UIContext& ui = g_.ui;
        const UITheme& th = ui.theme();
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        ui.r().fillRect({0, 0, ui.screenW(), ui.screenH()}, Color{4, 6, 14, 255});
        const float m = ui.s(48);
        const Rect panel{m, ui.s(36), ui.screenW() - 2 * m, ui.screenH() - ui.s(72)};
        ui.panel(panel, true, 18);
        ui.pushId("omadmin");
        const float x = panel.x + ui.s(30), w = panel.w - ui.s(60);
        float y = panel.y + ui.s(26);
        // Title, « Fermer ».
        UIContext::ButtonStyle cs;
        cs.small = true;
        const float cw = ui.text().measure(i18n::tr("Fermer"), FontFace::Bold, ui.s(20)).x + ui.s(48);
        const bool close = ui.button("close", {panel.right() - ui.s(30) - cw, y, cw, ui.s(46)}, "Fermer", cs);
        float used = cw + ui.s(24);
        if (!salle_.empty() && !ecrire_) {
            const float kw = ui.text().measure(i18n::tr("Commenter cette salle"), FontFace::Bold, ui.s(20)).x + ui.s(48);
            if (ui.button("comment", {panel.right() - ui.s(30) - cw - ui.s(12) - kw, y, kw, ui.s(46)}, "Commenter cette salle", cs)) {
                ecrire_ = true;
                etat_.clear();
                ouvert_ = g_.app.frameIndex();  // typing starts next frame: this Entrée must not end it
            }
            used += kw + ui.s(12);
            // 2.228: the room itself, in the level editor (the world as built: what was taken is there again).
            if (game_.outremondeBuilt()) {
                const float ew = ui.text().measure(i18n::tr("Éditer cette salle"), FontFace::Bold, ui.s(20)).x + ui.s(48);
                if (ui.button("edit", {panel.right() - ui.s(30) - cw - kw - ew - ui.s(24), y, ew, ui.s(46)}, "Éditer cette salle", cs)) editer_ = true;
                used += ew + ui.s(12);
            }
        }
        const std::string title = "MODE ADMIN";
        const float tf = ui.fitFont(title, FontFace::Title, 32, w - used, 0.6f);
        ui.label(title, {x, y + ui.s(23)}, tf, th.text, Align::Left, FontFace::Title, VAlign::Middle);
        y += ui.s(58);
        bool annuler = false;
        if (ecrire_) {
            const float bw = std::max(ui.text().measure(i18n::tr("Envoyer"), FontFace::Bold, ui.s(20)).x,
                                      ui.text().measure(i18n::tr("Annuler"), FontFace::Bold, ui.s(20)).x) + ui.s(48);
            const float fw = w - 2 * (bw + ui.s(12));
            if (ouvert_ != kJamais && g_.app.frameIndex() != ouvert_) {
                ouvert_ = kJamais;
                ui.editText("texte");
            }
            const bool enter = ui.editingText() && ui.focused("texte") && g_.app.input().keyPressed(SDL_SCANCODE_RETURN);
            ui.textField("texte", {x, y, fw, ui.s(46)}, texte_, i18n::tr("Ton commentaire sur la salle") + " " + salle_, 1000);
            if ((ui.button("send", {x + fw + ui.s(12), y, bw, ui.s(46)}, "Envoyer", cs) || enter) && !envoi_) envoyer();
            annuler = ui.button("cancel", {x + fw + bw + ui.s(24), y, bw, ui.s(46)}, "Annuler", cs);
            y += ui.s(56);
        }
        const std::string sub = !etat_.empty() ? etat_ : i18n::tr("Choisis une salle ou un boss : Nova y est envoyée aussitôt (tu gardes ce que tu portes).");
        const float sf = ui.fitFont(sub, FontFace::Body, 17, w, 0.7f);
        ui.label(ui.elide(sub, FontFace::Body, sf, w), {x, y}, sf, etat_.empty() ? th.textDim : th.text, Align::Left, FontFace::Body, VAlign::Top);
        y += ui.s(34);
        // The list.
        const float hintsH = ui.s(44);
        const Rect list{x, y, w, panel.bottom() - y - hintsH - ui.s(14)};
        // 2.238: by region (the world's order), then by kind of room inside each (the player's ask). A folder's key: its
        // region, then « region/kind » for a kind (its stop: "fold" + key).
        static const std::vector<std::string> order = {kPassages, kBoss, "Le Seuil", "Antres des gardiens", "Sanctuaires", "Salles cachées"};
        struct Ligne {
            folders::Row row;
            int depth = 0;
            std::string key;
        };
        std::vector<Ligne> lignes;
        std::vector<folders::Row> rows;
        for (const std::string& region : regions_) {
            const auto& es = entries_[region];
            if (es.empty()) continue;
            const bool open = ouverts_.contains(region);
            folders::Row h{true, region, static_cast<int>(es.size()), open, -1};
            lignes.push_back({h, 0, region});
            if (!open) continue;
            if (region == kFormes) {  // a single folder: its rows straight under it
                for (const folders::Entry& e : es) lignes.push_back({{false, region, 0, true, e.index}, 1, region});
                continue;
            }
            for (const folders::Row& r : folders::arrange(es, order, [&](const std::string& f) { return ouverts_.contains(region + "/" + f); }, false))
                lignes.push_back({r, r.header ? 1 : 2, region + "/" + r.folder});
        }
        for (const Ligne& l : lignes) rows.push_back(l.row);
        const float rowH = ui.s(44), headH = ui.s(40), gap = ui.s(6);
        ui.beginScroll("list", list, folders::contentHeight(rows, headH, rowH, gap));
        float yy = list.y - ui.scrollOffset();
        const float rw = list.w - ui.s(16);
        int choisi = -1;
        bool rejouer = false, formes = false;
        for (const Ligne& l : lignes) {
            const folders::Row& fr = l.row;
            const float indent = ui.s(18) * static_cast<float>(l.depth);
            if (fr.header) {
                const Rect hr{list.x + indent, yy, rw - indent, headH};
                yy += headH + gap;
                folders::HeaderOptions ho;
                ho.visible = !(hr.bottom() < list.y || hr.y > list.bottom());
                ho.size = l.depth == 0 ? 17 : 16;
                if (folders::header(ui, "fold" + l.key, hr, fr.folder, fr.count, fr.open, ho)) {
                    if (fr.open) ouverts_.erase(l.key);
                    else ouverts_.insert(l.key);
                }
                continue;
            }
            const Item& it = items_[static_cast<size_t>(fr.index)];
            const Rect row{list.x + indent, yy, rw - indent, rowH};
            yy += rowH + gap;
            UIContext::ButtonStyle bs;
            bs.small = true;
            bs.fontSize = 16;
            bs.align = Align::Left;
            // Off screen too: its stop is registered (keyboard and gamepad reach every row).
            const std::string text = it.titre + "   ·   " + it.detail;
            if (cframe::button(ui, "go" + std::to_string(fr.index), row, i18n::keep(ui.elide(text, FontFace::Bold, 16, row.w - ui.s(40))), bs)) {
                choisi = it.rang;
                rejouer = it.rejouer;
                formes = it.formes;
            }
        }
        ui.endScroll();
        Glyphs::drawHint(ui, Action::MenuBack, "Retour", {x, panel.bottom() - ui.s(32)}, ui.s(28));
        ui.popId();
        if (editer_) {
            editer_ = false;
            if (const LevelData* monde = game_.outremondeBuilt(); monde && game_.outremondeRoom() >= 0)
                g_.app.pushScene(makeLevelEditorRetouche(g_, outremonde::salleAEditer(*monde, game_.outremondeLayout(), game_.outremondeRoom())));
        } else if (formes) {
            game_.outremondeOrder(outremonde::Commande::adminFormes(choisi).pack());
            g_.app.popScene();
        } else if (choisi >= 0) {
            game_.outremondeOrder(outremonde::Commande::admin(choisi, rejouer).pack());
            g_.app.popScene();  // the pause closes behind it once the visit is leaving (PauseScene, omCarte_)
        } else if (ecrire_ && (annuler || ui.backPressed())) {
            ecrire_ = false;  // Retour leaves the remark first, the mode next
            ui.setFocus("omadmin/comment");
        } else if (close || ui.backPressed()) {
            g_.app.popScene();
        }
        ui.end();
    }

private:
    void envoyer() {
        std::string texte = texte_;
        while (!texte.empty() && std::isspace(static_cast<unsigned char>(texte.back()))) texte.pop_back();
        while (!texte.empty() && std::isspace(static_cast<unsigned char>(texte.front()))) texte.erase(texte.begin());
        if (texte.empty()) {
            etat_ = i18n::tr("Écris d'abord ton commentaire.");
            return;
        }
        envoi_ = true;
        etat_ = i18n::tr("Envoi…");
        const Json body{{"room", salle_}, {"text", texte}, {"version", COSMIC_VERSION_STRING}};
        g_.online.send("POST", "/api/v1/outremonde/comments", body, OnlineService::guard(life_, [this](const ApiResult& r) {
            envoi_ = false;
            if (r.ok) {
                ecrire_ = false;
                texte_.clear();
                etat_ = i18n::tr("Envoyé : son avancement est sur le site, Admin › Config › Commentaires des salles.");
                g_.ui.setFocus("omadmin/comment");
            } else {
                etat_ = i18n::tr("Pas envoyé :") + " " + i18n::tr(r.message);  // the server's words, in French: translated when known
            }
        }));
    }

    struct Item {
        std::string titre, detail;  // as shown (translated)
        int rang = 0;               // in the world's admin list
        bool rejouer = false;       // 2.220: a boss, fought again even if beaten
        bool formes = false;        // 2.232: the forms on trial turned on or off (rang: the room she is in, -1 none)
    };

    /// `titre` and `detail` as shown (translated already); the folder in French (FolderList translates it).
    void add(const std::string& region, const std::string& dossier, const std::string& tri, const std::string& titre, const std::string& detail, int rang,
             bool rejouer = false) {
        entries_[region].push_back({dossier, tri, static_cast<int>(items_.size())});
        items_.push_back({titre, detail, rang, rejouer});
    }

    GameServices& g_;
    GameScene& game_;
    std::map<std::string, std::vector<folders::Entry>> entries_;  // by region (French), then filed by kind
    std::vector<std::string> regions_;                             // the world's order, « Formes de Nova » first
    std::vector<Item> items_;
    std::set<std::string> ouverts_;  // every folder closed at first
    std::string salle_;              // the room Nova stands in ("": none, nothing to comment)
    int rangIci_ = -1;               // its rank in the admin list (-1: none, a nook)
    bool ecrire_ = false, envoi_ = false;
    bool editer_ = false;  // « Éditer cette salle » pressed this frame: the editor opens once the frame is drawn
    static constexpr uint64_t kJamais = ~uint64_t{0};
    uint64_t ouvert_ = kJamais;  // the frame « Commenter cette salle » was pressed in
    std::string texte_, etat_;       // the remark being written; the last answer (translated)
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
};

}  // namespace

std::unique_ptr<Scene> makeOutremondeAdmin(GameServices& g, GameScene& game) { return std::make_unique<OutremondeAdmin>(g, game); }

}  // namespace cosmic
