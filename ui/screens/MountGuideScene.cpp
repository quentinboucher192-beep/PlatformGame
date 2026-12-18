// « Guide de la monture » (2.157, pause menu): the creatures of this level Nova rides or can tame, read from their
// definitions: health, endurance, how it moves and with which keys, each attack with its key, cost, recharge and reach,
// and the rules of riding. Everything is measured before it is drawn (fitFont, measureWrapped, elide).

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "game/GameServices.h"
#include "game/enemies/EnemyDefinition.h"
#include "engine/input/InputManager.h"
#include "game/player/MountFeel.h"
#include "game/player/Player.h"
#include "game/player/PlayerConfig.h"
#include "ui/screens/MenuBackground.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/Glyphs.h"

namespace cosmic {

namespace {

constexpr const char* kIcons = "ui/icons_mount.png";  // tools/assetgen/environment/ui_icons_mount.py

/// French decimal comma, no trailing « ,0 ».
std::string num(float v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.1f", static_cast<double>(v));
    std::string s = b;
    if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2);
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

std::string pct(float v) { return std::to_string(static_cast<int>(v * 100.0f + 0.5f)) + " %"; }

int attackIcon(const std::string& kind) {
    if (kind == "charge") return 1;
    if (kind == "stomp") return 2;
    if (kind == "breath") return 3;
    return 0;  // bite
}

std::string attackText(const MountAttack& a) {
    if (a.kind == "charge") return "Fonce droit devant sur " + num(a.range) + " px et frappe tout ce qu'il traverse.";
    if (a.kind == "stomp") return "Frappe le sol : touche tout ce qui l'entoure, jusqu'à " + num(a.range) + " px de ses pattes.";
    if (a.kind == "breath")
        return a.count > 1 ? "Crache " + std::to_string(a.count) + " tirs en éventail vers la direction visée, jusqu'à " + num(a.range) + " px."
                           : "Crache un tir vers la direction visée, jusqu'à " + num(a.range) + " px.";
    return "Mord juste devant lui, jusqu'à " + num(a.range) + " px.";
}

struct Move {
    int icon = -1;
    std::string text;
    std::vector<std::pair<Action, std::string>> keys;
};

/// 2.168 (simulation 26): how it moves, its own way (game/player/MountFeel.h).
Move movement(const EnemyMount& m, const MountFeel& f) {
    switch (m.kind) {
        case MountKind::Flyer:
            return {4, "En l'air, chaque battement d'ailes coûte de l'endurance ; sinon il plane et reprend son souffle, plus lentement qu'au sol.",
                    {{Action::Jump, "tenu en l'air : bat des ailes"}, {Action::MoveUp, "avec Saut : battements plus forts"}, {Action::MoveDown, "en l'air : pique"}}};
        case MountKind::Climber:
            return {5, "Il s'agrippe au mur qu'il touche et y tient presque sans effort ; arrivé en haut, il se hisse sur le rebord.",
                    {{Action::MoveUp, "au mur : grimpe"}, {Action::MoveDown, "au mur : descend"}, {Action::Jump, "au mur : s'élance (avec Haut : bond)"}}};
        case MountKind::Swimmer:
            return {6, "Dans l'eau, il nage avec élan dans toutes les directions à " + num(f.swim) + " px/s et remonte flotter à la surface.",
                    {{Action::Jump, "dans l'eau : coup de queue"}, {Action::MoveUp, "dans l'eau : remonte"}, {Action::MoveDown, "dans l'eau : plonge"}}};
        default: return {-1, "Après un peu d'élan dans la même direction, il passe au galop et bondit plus haut.", {{Action::Jump, "saute"}}};
    }
}

/// Largest size (≤ `size`, ≥ 11) at which `t` wrapped to `width` fits in `height`; 0 if none does.
float fitWrapped(UIContext& ui, const std::string& t, float width, float height, float size) {
    for (float f = size; f >= 11.0f; f -= 1.0f)
        if (ui.text().measureWrapped(t, FontFace::Body, ui.s(f), width).y <= height) return f;
    return 0.0f;
}

/// « Label ……… value » on one row (value right-aligned, shrunk to fit).
void statRow(UIContext& ui, const std::string& label, const std::string& value, float x, float y, float w, float size) {
    const Vec2 ls = ui.label(label, {x, y}, size, ui.theme().textDim);
    const float room = w - ls.x - ui.s(12);
    if (room <= 0.0f) return;
    const float f = ui.fitFont(value, FontFace::Bold, size, room, 0.6f);
    ui.label(ui.elide(value, FontFace::Bold, f, room), {x + w, y}, f, ui.theme().text, Align::Right, FontFace::Bold);
}

class MountGuideScene : public Scene {
public:
    MountGuideScene(GameServices& g, std::vector<EnemyDefinition> defs) : g_(g), defs_(std::move(defs)) {}

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        bg_.render(g_, 0.6f);
        const float margin = ui.s(48), W = ui.screenW(), H = ui.screenH();
        ui.pushId("mountguide");
        const Rect backR{W - margin - ui.s(180), ui.s(34), ui.s(180), ui.s(52)};
        const bool back = ui.button("back", backR, "Retour") || ui.backPressed();
        {
            const std::string title = "GUIDE DE LA MONTURE";
            const float f = ui.fitFont(title, FontFace::Title, 40, backR.x - ui.s(24) - margin, 0.5f);
            ui.label(title, {margin, ui.s(34)}, f, ui.theme().text, Align::Left, FontFace::Title);
        }
        float y = ui.s(104);
        const int n = static_cast<int>(defs_.size());
        if (n > 1) {
            std::vector<std::string> names;
            for (const auto& d : defs_) names.push_back(d.name);
            InputManager& in = g_.app.input();
            if (in.menuPressed(Action::MenuTabPrev)) page_ = (page_ - 1 + n) % n;
            if (in.menuPressed(Action::MenuTabNext)) page_ = (page_ + 1) % n;
            ui.tabs("mounts", {margin, y, W - margin * 2.0f, ui.s(52)}, names, page_);
            y += ui.s(68);
        }
        page_ = std::clamp(page_, 0, std::max(0, n - 1));

        // The rules of riding, at the bottom.
        const std::string rules =
            "Ses points de vie encaissent les coups à la place de Nova ; à zéro, il s'enfuit. Interagir : descendre (au sol, "
            "sauf un volant) puis remonter. Les pouvoirs de Nova se reposent pendant qu'elle le monte. Son endurance revient "
            "au repos sur le sol (dans l'eau pour un nageur, en vol plané aussi pour un volant).";
        const float rw = W - margin * 2.0f;
        const float rf = fitWrapped(ui, rules, rw, ui.s(80), 17);
        const float rh = rf > 0.0f ? ui.text().measureWrapped(rules, FontFace::Body, ui.s(rf), rw).y : 0.0f;
        const float bottom = H - ui.s(28) - rh;
        if (rf > 0.0f) ui.labelWrapped(rules, {margin, bottom}, rw, rf, ui.theme().textDim);

        if (n > 0) {
            const EnemyDefinition& d = defs_[static_cast<size_t>(page_)];
            const Rect area{margin, y, rw, bottom - ui.s(20) - y};
            const Rect left{area.x, area.y, area.w * 0.34f, area.h};
            drawCreature(ui, d, left);
            drawAttacks(ui, *d.mount, {left.right() + ui.s(20), area.y, area.right() - left.right() - ui.s(20), area.h});
        }
        ui.popId();
        ui.end();
        if (back) g_.app.popScene();
    }

private:
    void drawCreature(UIContext& ui, const EnemyDefinition& d, const Rect& r) {
        const EnemyMount& m = *d.mount;
        ui.panel(r, false, ui.s(14));
        const float pad = ui.s(20), x = r.x + pad, w = r.w - pad * 2.0f;
        float y = r.y + pad;
        const float nf = ui.fitFont(d.name, FontFace::Title, 32, w, 0.6f);
        y += ui.label(ui.elide(d.name, FontFace::Title, nf, w), {x, y}, nf, ui.theme().text, Align::Left, FontFace::Title).y;
        y += ui.label(mountKindLabel(m.kind), {x, y + ui.s(2)}, 20, ui.theme().accent, Align::Left, FontFace::Bold).y + ui.s(14);
        // 2.168: what its data are worth in the rules of today (simulation 26), against Nova's run and jump.
        const MountFeel f = mountFeel(m);
        const PlayerConfig nova = PlayerConfig::fromJson(g_.content.playerConfig());
        const float run = std::max(1.0f, nova.maxRunSpeed);
        const float jr = m.jump / f.refJump;
        const float row = ui.s(30);
        statRow(ui, "Points de vie", num(m.hp), x, y, w, 18), y += row;
        statRow(ui, "Endurance", num(m.stamina), x, y, w, 18), y += row;
        const std::string regen = m.kind == MountKind::Swimmer ? "+" + num(f.regen) + "/s dans l'eau"
                                  : m.kind == MountKind::Flyer ? "+" + num(f.regen) + "/s au sol, +" + num(f.regen * kMountAirRegen) + "/s en vol"
                                                               : "+" + num(f.regen) + "/s au sol";
        statRow(ui, "Récupération", regen, x, y, w, 18), y += row;
        const std::string speed = m.kind == MountKind::Runner  ? pct(f.speed / run) + ", galop " + pct(f.gallopSpeed / run)
                                  : m.kind == MountKind::Flyer ? pct(f.speed / run) + ", en vol " + pct(f.glideSpeed / run)
                                                               : pct(f.speed / run);
        statRow(ui, "Vitesse (Nova = 100 %)", speed, x, y, w, 18), y += row;
        statRow(ui, "Saut (Nova = 100 %)", pct(f.height * jr * jr / std::max(1.0f, nova.jumpHeight)), x, y, w, 18), y += row;
        if (m.kind == MountKind::Flyer) statRow(ui, "Effort", num(f.beatCost) + " d'endurance par battement", x, y, w, 18), y += row;
        if (m.kind == MountKind::Climber) statRow(ui, "Effort", num(f.climbCost) + " d'endurance/s en grimpant", x, y, w, 18), y += row;
        if (m.kind == MountKind::Swimmer) statRow(ui, "Effort", num(f.strokeCost) + " d'endurance par coup de queue", x, y, w, 18), y += row;
        y += ui.s(10);

        // How it moves: its icon, a sentence, then its keys one per line.
        const Move mv = movement(m, f);
        const float ic = ui.s(44);
        float tx = x;
        if (mv.icon >= 0) {
            ui.icon(kIcons, mv.icon, 32, {x, y, ic, ic});
            tx = x + ic + ui.s(12);
        }
        ui.label("Déplacement", {tx, y + ic * 0.5f}, 22, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        y += ic + ui.s(10);
        const float keyH = ui.s(30), keyRow = ui.s(38);
        const float textRoom = r.bottom() - pad - y - static_cast<float>(mv.keys.size()) * keyRow;
        const float mf = fitWrapped(ui, mv.text, w, textRoom, 17);
        if (mf > 0.0f) y += ui.labelWrapped(mv.text, {x, y}, w, mf, ui.theme().textDim).y + ui.s(10);
        for (const auto& [a, t] : mv.keys) {
            if (y + keyRow > r.bottom() - pad + ui.s(4)) break;
            const float kw = Glyphs::drawAction(ui, a, {x, y + keyH * 0.5f}, keyH);
            const float room = w - kw - ui.s(10);
            if (room > ui.s(40)) {
                const float f = ui.fitFont(t, FontFace::Body, 17, room, 0.7f);
                ui.label(ui.elide(t, FontFace::Body, f, room), {x + kw + ui.s(10), y + keyH * 0.5f}, f, ui.theme().text, Align::Left,
                         FontFace::Body, VAlign::Middle);
            }
            y += keyRow;
        }
    }

    void drawAttacks(UIContext& ui, const EnemyMount& m, const Rect& r) {
        const size_t n = std::min(m.attacks.size(), EnemyMount::kMaxAttacks);
        if (n == 0) {
            ui.label("Cette créature n'attaque pas.", {r.x, r.y}, 20, ui.theme().textDim);
            return;
        }
        const int cols = n == 1 ? 1 : 2, rows = static_cast<int>((n + 1) / 2);
        const float gap = ui.s(16);
        const float cw = (r.w - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
        const float ch = std::min(ui.s(240), (r.h - gap * static_cast<float>(rows - 1)) / static_cast<float>(rows));  // no empty half-card
        for (size_t i = 0; i < n; ++i) {
            const Rect c{r.x + static_cast<float>(i % 2) * (cw + gap), r.y + static_cast<float>(i / 2) * (ch + gap), cw, ch};
            drawAttack(ui, m.attacks[i], kMountAttackKeys[i], c);
        }
    }

    void drawAttack(UIContext& ui, const MountAttack& a, Action key, const Rect& c) {
        ui.panel(c, false, ui.s(14));
        const float pad = ui.s(16), x = c.x + pad, w = c.w - pad * 2.0f;
        float y = c.y + pad;
        const float ic = ui.s(56);
        ui.icon(kIcons, attackIcon(a.kind), 32, {x, y, ic, ic});
        // Its key at the top right, its name and kind between.
        // A slot key no power of hers gives: a free key, given when she rides (applyPowerSlotKeys).
        const InputBindings& b = g_.app.input().bindings();
        const size_t ki = static_cast<size_t>(key);
        const bool bound = b.keys[ki][0] != SDL_SCANCODE_UNKNOWN || b.pad[ki][0].kind != PadBinding::Kind::None;
        const float keyH = ui.s(36);
        float kw = 0.0f;
        if (bound) {
            kw = Glyphs::measureAction(ui, key, keyH);
            Glyphs::drawAction(ui, key, {c.right() - pad - kw, y + keyH * 0.5f}, keyH);
        } else {
            const std::string t = "Touche : en selle";
            const float f = ui.fitFont(t, FontFace::Body, 16, w * 0.4f, 0.7f);
            kw = ui.label(t, {c.right() - pad, y + keyH * 0.5f}, f, ui.theme().textDim, Align::Right, FontFace::Body, VAlign::Middle).x;
        }
        const float tx = x + ic + ui.s(14), room = c.right() - pad - kw - ui.s(12) - tx;
        if (room > ui.s(40)) {
            const float f = ui.fitFont(a.name, FontFace::Bold, 24, room, 0.6f);
            const Vec2 ns = ui.label(ui.elide(a.name, FontFace::Bold, f, room), {tx, y}, f, ui.theme().text, Align::Left, FontFace::Bold);
            const std::string kind = mountAttackKindLabel(a.kind);
            const float kf = ui.fitFont(kind, FontFace::Body, 17, room, 0.7f);
            ui.label(ui.elide(kind, FontFace::Body, kf, room), {tx, y + ns.y + ui.s(2)}, kf, ui.theme().warm);
        }
        y += ic + ui.s(12);
        // Its numbers, two per row.
        const std::string reach = a.kind == "stomp" ? "Rayon" : (a.kind == "bite" ? "Allonge" : "Portée");
        const std::pair<std::string, std::string> stats[4] = {
            {"Dégâts", num(a.damage)}, {"Endurance", num(a.stamina)}, {"Recharge", num(a.cooldown) + " s"}, {reach, num(a.range) + " px"}};
        const float half = (w - ui.s(20)) * 0.5f, row = ui.s(28);
        for (int k = 0; k < 4; ++k) {
            if (y + static_cast<float>(k / 2) * row + row > c.bottom() - pad) break;
            statRow(ui, stats[k].first, stats[k].second, x + static_cast<float>(k % 2) * (half + ui.s(20)), y + static_cast<float>(k / 2) * row,
                    half, 17);
        }
        y += row * 2.0f + ui.s(8);
        const std::string t = attackText(a);
        const float f = fitWrapped(ui, t, w, c.bottom() - pad - y, 17);
        if (f > 0.0f) ui.labelWrapped(t, {x, y}, w, f, ui.theme().textDim);
    }

    GameServices& g_;
    std::vector<EnemyDefinition> defs_;
    MenuBackground bg_;
    int page_ = 0;
};

}  // namespace

std::unique_ptr<Scene> makeMountGuide(GameServices& g, std::vector<EnemyDefinition> defs) {
    return std::make_unique<MountGuideScene>(g, std::move(defs));
}

}  // namespace cosmic
