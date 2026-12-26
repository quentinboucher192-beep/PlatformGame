// L'Outremonde, le mode admin de la pause (docs/OUTREMONDE_VOYAGE.md « Mode admin », 2.212): every room of the world
// filed in folders that open and close — its bosses, each type of room, the Seuil, the dens, the sanctuaries, the hidden
// rooms, the ordinary ones — and a click (Entrée, A) sends Nova there. Shown to an administrator's account only; the
// travel is an order given to the game (Ordre::Admin), and the scene places her only if the account is still one.

#include <cmath>
#include <set>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Monde.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/OutremondeCarte.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/FolderList.h"
#include "ui/widgets/Glyphs.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

constexpr const char* kBoss = "Boss";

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
                if (const int pv = static_cast<int>(std::lround((s.force - 1.0f) * 100.0f)); pv > 0)
                    detail += "   ·   " + i18n::tr("créatures : PV et coups +" + std::to_string(pv) + " %, attaques " +
                                                   std::to_string(static_cast<int>(std::lround((s.force - 1.0f) * 50.0f))) + " % plus fréquentes");
                add(t != monde.types.end() ? t->second : dossierDeSorte(s.type), s.id, s.id, detail, rang);
                for (const std::string& b : s.boss) {
                    const EnemyDefinition* d = g_.content.enemy(b);
                    const std::string nom = d ? i18n::tr(d->name) : b;
                    add(kBoss, nom, nom, s.id + " · " + i18n::tr(region), rang);
                }
                ++rang;
            }
    }

    bool isOverlay() const override { return false; }
    void onEnter() override { g_.ui.setFocus("omadmin/close"); }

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
        const std::string title = "MODE ADMIN";
        const float tf = ui.fitFont(title, FontFace::Title, 32, w - cw - ui.s(24), 0.6f);
        ui.label(title, {x, y + ui.s(23)}, tf, th.text, Align::Left, FontFace::Title, VAlign::Middle);
        y += ui.s(58);
        const std::string sub = "Choisis une salle ou un boss : Nova y est envoyée aussitôt (tu gardes ce que tu portes).";
        const float sf = ui.fitFont(sub, FontFace::Body, 17, w, 0.7f);
        ui.label(ui.elide(i18n::tr(sub), FontFace::Body, sf, w), {x, y}, sf, th.textDim, Align::Left, FontFace::Body, VAlign::Top);
        y += ui.s(34);
        // The list.
        const float hintsH = ui.s(44);
        const Rect list{x, y, w, panel.bottom() - y - hintsH - ui.s(14)};
        static const std::vector<std::string> order = {kBoss, "Le Seuil", "Antres des gardiens", "Sanctuaires", "Salles cachées"};
        const std::vector<folders::Row> rows = folders::arrange(entries_, order, [this](const std::string& f) { return ouverts_.contains(f); }, false);
        const float rowH = ui.s(44), headH = ui.s(40), gap = ui.s(6);
        ui.beginScroll("list", list, folders::contentHeight(rows, headH, rowH, gap));
        float yy = list.y - ui.scrollOffset();
        const float rw = list.w - ui.s(16);
        int choisi = -1;
        for (const folders::Row& fr : rows) {
            if (fr.header) {
                const Rect hr{list.x, yy, rw, headH};
                yy += headH + gap;
                folders::HeaderOptions ho;
                ho.visible = !(hr.bottom() < list.y || hr.y > list.bottom());
                ho.size = 17;
                if (folders::header(ui, "fold" + fr.folder, hr, fr.folder, fr.count, fr.open, ho)) {
                    if (fr.open) ouverts_.erase(fr.folder);
                    else ouverts_.insert(fr.folder);
                }
                continue;
            }
            const Item& it = items_[static_cast<size_t>(fr.index)];
            const Rect row{list.x + ui.s(18), yy, rw - ui.s(18), rowH};
            yy += rowH + gap;
            UIContext::ButtonStyle bs;
            bs.small = true;
            bs.fontSize = 16;
            bs.align = Align::Left;
            // Off screen too: its stop is registered (keyboard and gamepad reach every row).
            const std::string text = it.titre + "   ·   " + it.detail;
            if (cframe::button(ui, "go" + std::to_string(fr.index), row, i18n::keep(ui.elide(text, FontFace::Bold, 16, row.w - ui.s(40))), bs))
                choisi = it.rang;
        }
        ui.endScroll();
        Glyphs::drawHint(ui, Action::MenuBack, "Retour", {x, panel.bottom() - ui.s(32)}, ui.s(28));
        ui.popId();
        if (choisi >= 0) {
            game_.outremondeOrder(outremonde::Commande::admin(choisi).pack());
            g_.app.popScene();  // the pause closes behind it once the visit is leaving (PauseScene, omCarte_)
        } else if (close || ui.backPressed()) {
            g_.app.popScene();
        }
        ui.end();
    }

private:
    struct Item {
        std::string titre, detail;  // as shown (translated)
        int rang = 0;               // in the world's admin list
    };

    /// `titre` and `detail` as shown (translated already); the folder in French (FolderList translates it).
    void add(const std::string& dossier, const std::string& tri, const std::string& titre, const std::string& detail, int rang) {
        entries_.push_back({dossier, tri, static_cast<int>(items_.size())});
        items_.push_back({titre, detail, rang});
    }

    GameServices& g_;
    GameScene& game_;
    std::vector<folders::Entry> entries_;
    std::vector<Item> items_;
    std::set<std::string> ouverts_;  // every folder closed at first
};

}  // namespace

std::unique_ptr<Scene> makeOutremondeAdmin(GameServices& g, GameScene& game) { return std::make_unique<OutremondeAdmin>(g, game); }

}  // namespace cosmic
