// « Touches de ce niveau » (2.31): the keys of the level's powers for this player.
//
// Each power used with a key of its own keeps that key wherever it sits in the HUD. The level
// chose it (editor, « Touches des pouvoirs »), or it is the power's suggestion; the player may
// change it for this level only (saves/power_keys.json) and go back with « Par défaut ».
// 2.60: a change also goes to the levels whose keys were exactly the same (an option, on by
// default): the player sets them once, not in every level.

#include "ui/screens/LevelPowerKeysScene.h"

#include <algorithm>
#include <atomic>
#include <future>
#include <memory>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/core/Tasks.h"
#include "game/GameServices.h"
#include "game/powers/Power.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/Glyphs.h"

namespace cosmic {

PowerKeyMap playerPowerKeys(GameServices& g, const LevelData& level, const std::vector<std::string>& extra) {
    return levelPowerKeys(level, g.content, g.settings.input, &g.powerKeyOverrides, extra);
}

ResolvedPowerKey playerPowerKey(GameServices& g, const LevelData& level, const std::string& power, const std::vector<std::string>& extra) {
    return levelPowerKey(power, level, g.content, g.settings.input, &g.powerKeyOverrides, extra);
}

namespace {

/// Never below 11.5 pixels on screen (the font loses its spaces under that).
float fz(const UIContext& ui, float size) { return std::max(size, 11.5f / ui.s(1.0f)); }

class LevelPowerKeysScene : public Scene {
public:
    LevelPowerKeysScene(GameServices& g, LevelData level, std::vector<std::string> extra, std::vector<std::string> carried, int player)
        : g_(g), level_(std::move(level)), extra_(std::move(extra)), carried_(std::move(carried)), startPlayer_(player) {}
    bool isOverlay() const override { return true; }

    void onEnter() override {
        // 2.65: a team on this PC: one tab per player (solo: player 1, no tab).
        team_ = startPlayer_ >= 0 && g_.localTeam.size() >= 2;
        player_ = team_ ? std::clamp(startPlayer_, 0, static_cast<int>(g_.localTeam.size()) - 1) : 0;
        refresh();
        if (!keys_.powers.empty()) g_.ui.setFocus("lpk/k" + keys_.powers.front().power);
        else g_.ui.setFocus("lpk/back");
        startTwins();
        // Automated screenshots: --online-open powerkeys[:<power>=<key>,…] (keys set first, as
        // the player would).
        if (g_.onlineOpen.rfind("powerkeys", 0) == 0) {
            std::string spec = g_.onlineOpen.size() > 10 ? g_.onlineOpen.substr(10) : std::string{};
            g_.onlineOpen.clear();
            while (!spec.empty()) {
                size_t comma = spec.find(',');
                std::string one = spec.substr(0, comma);
                spec = comma == std::string::npos ? std::string{} : spec.substr(comma + 1);
                size_t eq = one.find('=');
                if (eq == std::string::npos) continue;
                SDL_Scancode sc = bindingFromName(one.substr(eq + 1));
                if (sc != SDL_SCANCODE_UNKNOWN) setKey(one.substr(0, eq), sc);
            }
        }
    }

    void onExit() override {
        g_.app.input().cancelCapture();
        stopTwins();
    }

    void update(float dt) override {
        t_ += dt;
        if (twinsJob_.valid() && twinsJob_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            twins_ = task::take(twinsJob_, "Niveaux jumeaux").value_or(std::vector<Twin>{});  // failed (told): none listed
            twinsReady_ = true;
        }
        if (captureTimer_ > 0.0f) {
            captureTimer_ -= dt;
            if (captureTimer_ <= 0.0f) g_.app.input().cancelCapture();
        }
        if (msgTimer_ > 0.0f) msgTimer_ -= dt;
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        InputManager& in = g_.app.input();
        handleCapture();
        const bool capturing = in.capturing();
        ui.inputEnabled = !capturing;
        art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{3, 5, 12, 235});
        const UITheme& th = ui.theme();

        // Sizes first: the panel is as tall as what it holds (the rows scroll beyond).
        const float W = std::min(ui.s(1320), ui.screenW() - ui.s(80));
        const float pad = ui.s(34), innerW = W - 2.0f * pad;
        const std::string intro =
            "Chaque pouvoir garde sa touche dans tout le niveau, quel que soit son emplacement. Vos choix ne valent que pour vous : pour ce "
            "niveau, et pour les niveaux qui ont exactement les mêmes touches si l'option ci-dessous est cochée ; « Par défaut » reprend la "
            "touche du niveau.";
        const float introH = ui.text().measureWrapped(intro, FontFace::Body, ui.s(fz(ui, 17)), innerW).y;
        const float shareH = ui.s(48) + ui.s(14);  // 2.60: the levels with the same keys
        const float headH = ui.s(26) + ui.s(48) + ui.s(30) + teamBarHeight() + introH + ui.s(18) + shareH + ui.s(30);
        const float footH = ui.s(96);
        const float rowsW = innerW - ui.s(14);  // the scroll bar
        // 2.50: with many powers (a giga boss arena offers them all), compact rows; the powers
        // in hand first, with the key and the button they use right now.
        compact_ = keys_.powers.size() > 6;
        std::vector<int> hand;
        for (int s = 0; s < static_cast<int>(carried_.size()) && s < kPowerSlotKeys; ++s)
            if (!carried_[static_cast<size_t>(s)].empty() && keys_.find(carried_[static_cast<size_t>(s)])) hand.push_back(s);
        const std::string sharedNote =
            keys_.sharedPad ? "Manette : ce niveau offre plus de pouvoirs que de boutons libres, deux pouvoirs peuvent partager un bouton. Si vous "
                              "les portez ensemble, le second prend un bouton libre : « En main » montre celui qu'il utilise."
                            : std::string();
        const float noteH = sharedNote.empty() ? 0.0f : ui.text().measureWrapped(sharedNote, FontFace::Body, ui.s(fz(ui, 15)), rowsW).y + ui.s(12);
        const float sectionH = ui.s(34), handRowH = ui.s(52);
        float rowsH = noteH;
        if (!hand.empty()) rowsH += sectionH + static_cast<float>(hand.size()) * (handRowH + ui.s(6)) + ui.s(8) + sectionH;
        std::vector<float> heights;
        for (const auto& r : keys_.powers) {
            heights.push_back(rowHeight(r, rowsW));
            rowsH += heights.back() + ui.s(8);
        }
        if (keys_.powers.empty()) rowsH = ui.s(60);
        const float H = std::min(ui.screenH() - ui.s(60), headH + rowsH + footH);
        Rect panel{(ui.screenW() - W) * 0.5f, (ui.screenH() - H) * 0.5f, W, H};
        ui.panel(panel, true, 18);
        ui.pushId("lpk");
        const float x = panel.x + pad;
        float y = panel.y + ui.s(26);
        const std::string title = "TOUCHES DE CE NIVEAU";
        ui.label(title, {x, y}, ui.fitFont(title, FontFace::Title, 38, innerW, 0.6f), th.text, Align::Left, FontFace::Title);
        y += ui.s(48);
        const std::string name = level_.name.empty() ? level_.id : level_.name;
        ui.label(ui.elide(name, FontFace::Bold, fz(ui, 19), innerW), {x, y}, fz(ui, 19), th.accent, Align::Left, FontFace::Bold);
        y += ui.s(30);
        if (team_) {
            drawTeamBar(x, y, innerW);
            y += teamBarHeight();
        }
        ui.labelWrapped(intro, {x, y}, innerW, fz(ui, 17), th.textDim);
        y += introH + ui.s(18);
        drawShare({x, y, innerW, ui.s(48)});
        y += shareH;
        // Column titles.
        const Cols c = cols(x, rowsW);
        auto head = [&](const std::string& t, float cx, float cw) {
            float f = std::max(ui.fitFont(t, FontFace::Bold, fz(ui, 16), cw, 0.7f), fz(ui, 11.5f));
            ui.label(ui.elide(t, FontFace::Bold, f, cw), {cx, y + ui.s(12)}, f, th.textDim, Align::Left, FontFace::Bold, VAlign::Middle);
        };
        head("Pouvoir", c.nameX, c.nameW);
        if (showKey()) head("Clavier / souris", c.keyX, c.keyW);
        if (showPad()) head(team_ ? padTypeName(padStyle()) : std::string("Manette"), c.padX, c.padW);
        y += ui.s(30);

        Rect area{x, y, innerW, panel.bottom() - footH - y};
        ui.beginScroll("rows", area, rowsH);
        float ry = area.y - ui.scrollOffset();
        if (keys_.powers.empty())
            ui.labelWrapped("Aucun pouvoir de ce niveau ne s'utilise avec une touche à lui.", {x, ry + ui.s(10)}, innerW, fz(ui, 18), th.textDim);
        if (!sharedNote.empty()) {
            ui.labelWrapped(sharedNote, {x, ry}, rowsW, fz(ui, 15), th.warm);
            ry += noteH;
        }
        auto section = [&](const std::string& t) {
            float f = std::max(ui.fitFont(t, FontFace::Bold, fz(ui, 18), rowsW, 0.7f), fz(ui, 11.5f));
            ui.label(ui.elide(t, FontFace::Bold, f, rowsW), {x, ry + sectionH * 0.5f}, f, th.accent, Align::Left, FontFace::Bold, VAlign::Middle);
            ry += sectionH;
        };
        if (!hand.empty()) {
            section("En main : les touches utilisées maintenant");
            for (int s : hand) {
                drawHandRow(s, *keys_.find(carried_[static_cast<size_t>(s)]), {x, ry, rowsW, handRowH}, c);
                ry += handRowH + ui.s(6);
            }
            ry += ui.s(8);
            section("Tous les pouvoirs du niveau");
        }
        for (size_t i = 0; i < keys_.powers.size(); ++i) {
            drawRow(keys_.powers[i], {x, ry, rowsW, heights[i]}, c);
            ry += heights[i] + ui.s(8);
        }
        ui.endScroll();

        // Footer: what just happened (or the hints), Retour.
        const float by = panel.bottom() - footH + ui.s(22);
        UIContext::ButtonStyle back;
        back.primary = true;
        Rect backR{panel.right() - pad - ui.s(240), by, ui.s(240), ui.s(54)};
        const bool leave = !capturing && ui.button("back", backR, "Retour", back);
        const float room = backR.x - ui.s(24) - x;
        if (msgTimer_ > 0.0f) {
            float f = std::max(ui.fitFont(msg_, FontFace::Body, fz(ui, 17), room * 2.0f, 0.8f), fz(ui, 11.5f));
            ui.labelWrapped(msg_, {x, by + ui.s(4)}, room, f, msgWarn_ ? th.warm : th.success);
        } else {
            float hx = x;
            hx += Glyphs::drawHint(ui, Action::MenuConfirm, "Changer", {hx, backR.center().y}, ui.s(30)) + ui.s(36);
            Glyphs::drawHint(ui, Action::MenuBack, "Retour", {hx, backR.center().y}, ui.s(30));
        }
        ui.popId();
        ui.inputEnabled = true;
        if (capturing) drawCaptureModal();
        if (!capturing && (leave || ui.backPressed())) g_.app.popScene();
        ui.end();
    }

private:
    struct Cols {
        float nameX, nameW, keyX, keyW, padX, padW, resetX, resetW;
    };

    Cols cols(float x, float w) const {
        const UIContext& ui = g_.ui;
        const float gap = ui.s(16);
        Cols c{};
        c.nameX = x + ui.s(12);
        c.nameW = w * 0.30f - ui.s(12);
        c.keyX = x + w * 0.30f + gap;
        c.keyW = w * 0.25f - gap;
        c.padX = c.keyX + c.keyW + gap;
        c.padW = w * 0.25f - gap;
        if (team_) {
            // 2.65: one device per tab: its column takes both places.
            c.keyW = c.padW = w * 0.50f - gap;
            c.padX = c.keyX;
        }
        c.resetX = c.padX + c.padW + gap;
        c.resetW = x + w - ui.s(12) - c.resetX;
        return c;
    }

    std::string powerName(const std::string& id) const {
        const PowerDefinition* d = g_.content.power(id);
        return d ? d->name : id;
    }

    /// What is said under a row: why a power has no key or another key than asked.
    std::vector<std::string> warnings(const ResolvedPowerKey& r) const {
        std::vector<std::string> out;
        const GamepadStyle style = padStyle();
        if (!showKey()) {
        } else if (!r.keyCommand.empty())
            out.push_back("Clavier : « " + keyName(r.wantedKey) + " » est la touche de « " + r.keyCommand +
                          " » : la commande l'emporte, ce pouvoir n'a pas de touche.");
        else if (!r.keyPower.empty())
            out.push_back("Clavier : « " + keyName(r.wantedKey) + " » est déjà prise par « " + powerName(r.keyPower) + " » : « " + keyName(r.key) +
                          " » à la place.");
        if (!showPad()) {
        } else if (!r.padCommand.empty())
            out.push_back("Manette : « " + padBindingName(r.wantedPad, style) + " » est le bouton de « " + r.padCommand +
                          " » : la commande l'emporte, ce pouvoir n'a pas de bouton.");
        else if (!r.padPower.empty())
            out.push_back("Manette : « " + padBindingName(r.wantedPad, style) + " » est déjà pris par « " + powerName(r.padPower) + " » : « " +
                          padBindingName(r.pad, style) + " » à la place.");
        return out;
    }

    float rowHeight(const ResolvedPowerKey& r, float w) const {
        UIContext& ui = g_.ui;
        float h = compact_ ? ui.s(62) : ui.s(88);
        for (const auto& t : warnings(r)) h += ui.text().measureWrapped(t, FontFace::Body, ui.s(fz(ui, 15)), w - ui.s(24)).y + ui.s(4);
        return h + ui.s(6);
    }

    void drawRow(const ResolvedPowerKey& r, const Rect& row, const Cols& c) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const UITheme& th = ui.theme();
        const PowerDefinition* def = g_.content.power(r.power);
        const bool mine = myKeys().has(level_.id, r.power);
        art.panel(row, ui.s(10), Color{14, 20, 40, 200});
        if ((showKey() && r.keyConflict()) || (showPad() && r.padConflict())) art.rim(row, ui.s(10), th.warm.withAlpha(150), std::max(1.0f, ui.s(1.5f)));
        // Icon and name; under the name, whose keys these are.
        const float isz = compact_ ? ui.s(40) : ui.s(48);
        Rect icon{c.nameX, row.y + (compact_ ? ui.s(11) : ui.s(16)), isz, isz};
        art.panel(icon, ui.s(8), {7, 11, 24, 255});
        if (def) {
            art.rim(icon, ui.s(8), def->color, std::max(1.0f, ui.s(1.5f)));
            ui.icon("ui/icons_powers.png", def->icon, 32, icon.expanded(-ui.s(6)));
        }
        const float tx = icon.right() + ui.s(12), troom = c.nameX + c.nameW - tx;
        const std::string name = powerName(r.power);
        float nf = std::max(ui.fitFont(name, FontFace::Bold, fz(ui, 20), troom, 0.7f), fz(ui, 11.5f));
        ui.label(ui.elide(name, FontFace::Bold, nf, troom), {tx, row.y + (compact_ ? ui.s(22) : ui.s(30))}, nf, def ? def->color : th.text, Align::Left,
                 FontFace::Bold, VAlign::Middle);
        const bool suggested = r.levelKeySource != PowerKeySource::Level && r.levelPadSource != PowerKeySource::Level;
        const std::string whose = mine ? "Vos touches" : suggested ? "Touches suggérées" : "Touches du niveau";
        float wf = std::max(ui.fitFont(whose, FontFace::Body, fz(ui, 15), troom, 0.75f), fz(ui, 11.5f));
        ui.label(ui.elide(whose, FontFace::Body, wf, troom), {tx, row.y + (compact_ ? ui.s(44) : ui.s(58))}, wf, mine ? th.accent : th.textDim,
                 Align::Left, FontFace::Body, VAlign::Middle);

        const GamepadStyle style = padStyle();
        // What is held right now lights its key / button, outside any rebinding (2.65: on the
        // pad of the tab's player).
        const bool check = !g_.app.input().capturing();
        const HeldInputs held = heldNow();
        const float by = row.y + ui.s(12), bh = ui.s(46);
        // Keyboard / mouse: the key used, the level's below.
        if (showKey()) {
            Rect b{c.keyX, by, c.keyW, bh};
            UIContext::ButtonStyle st;
            st.small = true;
            st.selected = r.keySource == PowerKeySource::Player;
            st.lit = check && keyBindingHeld(r.key, held);  // the key held right now (a check)
            std::string label = keyName(r.key);
            if (std::string detail = mouseBindingDetail(r.key); !detail.empty()) {
                std::string full = label + " · " + detail;
                if (ui.text().measure(full, FontFace::Bold, ui.s(18)).x <= b.w - ui.s(20)) label = full;
            }
            st.fontSize = std::max(ui.fitFont(label, FontFace::Bold, 20, b.w - ui.s(20), 0.6f), fz(ui, 11.5f));
            if (ui.button("k" + r.power, b, label, st)) beginCapture(r.power, false);
            const std::string lv = r.levelKeySource == PowerKeySource::Level ? "Niveau : " + keyName(r.levelKey) : "Suggérée : " + keyName(r.levelKey);
            float lf = std::max(ui.fitFont(lv, FontFace::Body, fz(ui, 14), b.w, 0.8f), fz(ui, 11.5f));
            // Compact rows: the level's key only when the player chose another one.
            if (!compact_ || r.keySource == PowerKeySource::Player)
                ui.label(ui.elide(lv, FontFace::Body, lf, b.w), {b.x, b.bottom() + ui.s(compact_ ? 8 : 14)}, lf, th.textDim, Align::Left, FontFace::Body,
                         VAlign::Middle);
        }
        // Gamepad: the button used (its icon on the left), the level's below.
        if (showPad()) {
            Rect b{c.padX, by, c.padW, bh};
            UIContext::ButtonStyle st;
            st.small = true;
            st.selected = r.padSource == PowerKeySource::Player;
            st.lit = check && padBindingHeld(r.pad, held);
            const bool icon = r.pad.kind != PadBinding::Kind::None && glyphIndex(r.pad) >= 0;
            const std::string label = padBindingName(r.pad, style);
            const float room = b.w - ui.s(20) - (icon ? 2.0f * (ui.s(8) + ui.s(30) + ui.s(4)) : 0.0f);
            st.fontSize = std::max(ui.fitFont(label, FontFace::Bold, 20, std::max(ui.s(24), room), 0.6f), fz(ui, 11.5f));
            if (ui.button("p" + r.power, b, label, st)) beginCapture(r.power, true);
            if (icon) Glyphs::drawPadButton(ui, r.pad, {b.x + ui.s(8), b.center().y}, ui.s(30), style);
            const std::string lv =
                r.levelPadSource == PowerKeySource::Level ? "Niveau : " + padBindingName(r.levelPad, style) : "Suggéré : " + padBindingName(r.levelPad, style);
            float lf = std::max(ui.fitFont(lv, FontFace::Body, fz(ui, 14), b.w, 0.8f), fz(ui, 11.5f));
            if (!compact_ || r.padSource == PowerKeySource::Player)
                ui.label(ui.elide(lv, FontFace::Body, lf, b.w), {b.x, b.bottom() + ui.s(compact_ ? 8 : 14)}, lf, th.textDim, Align::Left, FontFace::Body,
                         VAlign::Middle);
        }
        // « Par défaut »: the level's key and button again (only when the player changed them).
        {
            Rect b{c.resetX, by, c.resetW, bh};
            UIContext::ButtonStyle st;
            st.small = true;
            st.enabled = mine;
            const std::string label = "Par défaut";
            st.fontSize = std::max(ui.fitFont(label, FontFace::Bold, 17, b.w - ui.s(14), 0.6f), fz(ui, 11.5f));
            if (ui.button("r" + r.power, b, label, st) && mine) {
                myKeys().reset(level_.id, r.power);
                const std::string also = shareChange();
                g_.savePowerKeys(player_);
                refresh();
                say("« " + powerName(r.power) + " » reprend les touches du niveau." + also, false);
                g_.uiSound("ui_confirm");
            }
        }
        // Why a key is not the one asked.
        float wy = row.y + (compact_ ? ui.s(62) : ui.s(88));
        for (const auto& t : warnings(r)) {
            Vec2 sz = ui.labelWrapped(t, {row.x + ui.s(12), wy}, row.w - ui.s(24), fz(ui, 15), th.warm);
            wy += sz.y + ui.s(4);
        }
    }

    /// A power in hand: its slot, its name, the key and the button it uses now (read from the
    /// slots: a shared gamepad button may have been moved to a free one).
    void drawHandRow(int slot, const ResolvedPowerKey& r, const Rect& row, const Cols& c) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const UITheme& th = ui.theme();
        const PowerDefinition* def = g_.content.power(r.power);
        const InputBindings& b = g_.app.input().bindings();
        const size_t a = static_cast<size_t>(powerSlotAction(slot));
        const SDL_Scancode key = b.keys[a][0];
        const PadBinding pad = b.pad[a][0];
        art.panel(row, ui.s(10), Color{20, 34, 60, 220});
        art.rim(row, ui.s(10), th.accent.withAlpha(90), std::max(1.0f, ui.s(1.0f)));
        Rect slotR{c.nameX, row.center().y - ui.s(14), ui.s(28), ui.s(28)};
        art.panel(slotR, ui.s(6), th.accent.withAlpha(60));
        ui.label(std::to_string(slot + 1), slotR.center(), fz(ui, 16), th.text, Align::Center, FontFace::Bold, VAlign::Middle);
        Rect icon{slotR.right() + ui.s(8), row.center().y - ui.s(17), ui.s(34), ui.s(34)};
        if (def) ui.icon("ui/icons_powers.png", def->icon, 32, icon);
        const float tx = icon.right() + ui.s(10), troom = c.nameX + c.nameW - tx;
        const std::string name = powerName(r.power);
        float nf = std::max(ui.fitFont(name, FontFace::Bold, fz(ui, 18), troom, 0.7f), fz(ui, 11.5f));
        ui.label(ui.elide(name, FontFace::Bold, nf, troom), {tx, row.center().y}, nf, def ? def->color : th.text, Align::Left, FontFace::Bold,
                 VAlign::Middle);
        const GamepadStyle style = padStyle();
        // The key / button held right now is lit (a check): a mark around what is written, inside
        // its column and the row (the columns are ui.s(16) apart), nothing moves.
        const bool check = !g_.app.input().capturing();
        const HeldInputs held = heldNow();
        const auto mark = [&](float x0, float x1) {
            ui.heldHighlight({x0 - ui.s(7), row.center().y - ui.s(17), x1 - x0 + ui.s(14), ui.s(34)});
        };
        const std::string k = key == SDL_SCANCODE_UNKNOWN ? std::string("—") : keyName(key);
        float kf = std::max(ui.fitFont(k, FontFace::Bold, fz(ui, 18), c.keyW, 0.7f), fz(ui, 11.5f));
        const std::string ks = ui.elide(k, FontFace::Bold, kf, c.keyW);
        const bool keyLit = check && keyBindingHeld(key, held);
        if (keyLit) mark(c.keyX, c.keyX + std::min(c.keyW, ui.text().measure(ks, FontFace::Bold, ui.s(kf)).x));
        ui.label(ks, {c.keyX, row.center().y}, kf, keyLit ? Color::white() : th.text, Align::Left, FontFace::Bold, VAlign::Middle);
        float px = c.padX;
        const bool glyph = pad.kind != PadBinding::Kind::None && glyphIndex(pad) >= 0;
        const std::string p = pad.kind == PadBinding::Kind::None ? std::string("—") : padBindingName(pad, style);
        const float proom = c.padX + c.padW - (glyph ? px + ui.s(34) : px);
        float pf = std::max(ui.fitFont(p, FontFace::Bold, fz(ui, 18), proom, 0.7f), fz(ui, 11.5f));
        const std::string ps = ui.elide(p, FontFace::Bold, pf, proom);
        const bool padLit = check && padBindingHeld(pad, held);
        if (padLit) mark(c.padX, (glyph ? px + ui.s(34) : px) + std::min(proom, ui.text().measure(ps, FontFace::Bold, ui.s(pf)).x));
        if (glyph) {
            Glyphs::drawPadButton(ui, pad, {px, row.center().y}, ui.s(28));
            px += ui.s(34);
        }
        ui.label(ps, {px, row.center().y}, pf, padLit ? Color::white() : th.text, Align::Left, FontFace::Bold, VAlign::Middle);
        // A shared button given to another power in hand: this one uses a free button for now.
        if (!(pad == r.pad) && r.pad.kind != PadBinding::Kind::None) {
            const std::string why = "au lieu de « " + padBindingName(r.pad, style) + " » (partagé)";
            float wf = std::max(ui.fitFont(why, FontFace::Body, fz(ui, 14), c.resetW, 0.75f), fz(ui, 11.5f));
            ui.label(ui.elide(why, FontFace::Body, wf, c.resetW), {c.resetX, row.center().y}, wf, th.warm, Align::Left, FontFace::Body, VAlign::Middle);
        }
    }

    void refresh() {
        keys_ = levelPowerKeys(level_, g_.content, base(), &myKeys(), extra_);
        shownTab_ = player_;
    }

    // 2.65: whose keys: the player of the tab (player 1 alone).
    const InputBindings& base() const { return g_.settings.playerInput(player_); }
    PowerKeyOverrides& myKeys() { return g_.powerKeysOf(player_); }
    const PowerKeyOverrides& myKeys() const { return const_cast<GameServices&>(g_).powerKeysOf(player_); }
    GamepadStyle padStyle() const { return team_ ? g_.playerPadStyle(player_) : g_.app.input().gamepadStyle(); }
    /// Which columns: both alone; in a team, the device of the tab's player only.
    bool showKey() const { return !team_ || !g_.localTeam[static_cast<size_t>(player_)].device.isPad(); }
    bool showPad() const { return !team_ || g_.localTeam[static_cast<size_t>(player_)].device.isPad(); }
    /// What is held now: the keyboard and the mouse, and the pad of the tab's player (alone: the
    /// pad in use).
    HeldInputs heldNow() const {
        InputManager& in = g_.app.input();
        if (!team_ || !g_.localTeam[static_cast<size_t>(player_)].device.isPad()) return in.heldInputs();
        const PadEntry* p = in.devices().byNumber(g_.localTeam[static_cast<size_t>(player_)].device.pad);
        return in.heldInputs(p && p->connected ? p->id : 0, base().gamepad.triggerThreshold);
    }
    std::string deviceLabel(int player) const {
        const LocalDevice& d = g_.localTeam[static_cast<size_t>(player)].device;
        if (d.isKeyboard()) return "Clavier + souris";
        if (d.isPad())
            if (const PadEntry* p = g_.app.input().devices().byNumber(d.pad)) return padLabel(*p);
        return "Aucun périphérique";
    }

    /// « Copier les touches de Jn »: this level's keys of player `from` (its own choices) for the
    /// player of the tab.
    void copyFrom(int from) {
        PowerKeyOverrides& src = g_.powerKeysOf(from);
        PowerKeyOverrides& dst = myKeys();
        const Json& theirs = src.level(level_.id);
        for (const auto& r : keys_.powers) {
            dst.reset(level_.id, r.power);
            if (!src.has(level_.id, r.power)) continue;
            if (SDL_Scancode k = powerKeyEntryKey(theirs, r.power); k != SDL_SCANCODE_UNKNOWN) dst.setKey(level_.id, r.power, k);
            if (PadBinding b = powerKeyEntryPad(theirs, r.power); b.kind != PadBinding::Kind::None) dst.setPad(level_.id, r.power, b);
        }
        g_.savePowerKeys(player_);
        refresh();
        say("Les touches de ce niveau de J" + std::to_string(from + 1) + " sont maintenant celles de J" + std::to_string(player_ + 1) + ".", false);
        g_.uiSound("ui_confirm");
    }

    /// « Par défaut »: every power of this level takes the level's keys again (this player).
    void resetAll() {
        for (const auto& r : keys_.powers) myKeys().reset(level_.id, r.power);
        g_.savePowerKeys(player_);
        refresh();
        say("Toutes les touches de ce niveau reprennent celles du niveau pour J" + std::to_string(player_ + 1) + ".", false);
        g_.uiSound("ui_confirm");
    }

    /// The tabs of the players, the device of the one shown, its actions; returns the height.
    float teamBarHeight() const { return team_ ? g_.ui.s(52) + g_.ui.s(10) + g_.ui.s(30) + g_.ui.s(46) + g_.ui.s(14) : 0.0f; }
    void drawTeamBar(float x, float y, float w) {
        UIContext& ui = g_.ui;
        const UITheme& th = ui.theme();
        std::vector<std::string> labels;
        for (size_t i = 0; i < g_.localTeam.size(); ++i) labels.push_back("J" + std::to_string(i + 1) + " · " + g_.localTeam[i].name);
        int tab = player_;
        ui.tabs("players", {x, y, w, ui.s(52)}, labels, tab);
        if (tab != player_ && !g_.app.input().capturing()) {
            player_ = tab;
            refresh();
            startTwins();
        }
        y += ui.s(52) + ui.s(10);
        // « J2 · Joueur 2 · Manette Xbox (n° 1) »: the device whose keys are shown (its glyphs).
        const std::string head = "J" + std::to_string(player_ + 1) + " · " + g_.localTeam[static_cast<size_t>(player_)].name + " · " + deviceLabel(player_);
        const float hf = std::max(ui.fitFont(head, FontFace::Bold, fz(ui, 17), w, 0.7f), fz(ui, 11.5f));
        ui.label(ui.elide(head, FontFace::Bold, hf, w), {x, y + ui.s(15)}, hf, g_.localTeam[static_cast<size_t>(player_)].color, Align::Left, FontFace::Bold,
                 VAlign::Middle);
        y += ui.s(30);
        // The actions: copy another player's keys, all back to the level's, the commands.
        std::vector<std::pair<std::string, int>> acts;  // label, what (-1 default, -2 commands, n: copy from n)
        for (int i = 0; i < static_cast<int>(g_.localTeam.size()); ++i)
            if (i != player_) acts.emplace_back("Copier les touches de J" + std::to_string(i + 1), i);
        acts.emplace_back("Par défaut", -1);
        acts.emplace_back("Commandes de J" + std::to_string(player_ + 1) + "…", -2);
        const float gap = ui.s(10);
        const float bw = (w - gap * static_cast<float>(acts.size() - 1)) / static_cast<float>(acts.size());
        float fs = 17.0f;
        for (const auto& a : acts) fs = std::min(fs, ui.fitFont(a.first, FontFace::Bold, 17, bw - ui.s(16), 0.55f));
        ui.pushId("team");
        for (size_t k = 0; k < acts.size(); ++k) {
            UIContext::ButtonStyle st;
            st.small = true;
            st.fontSize = fs;
            const Rect b{x + static_cast<float>(k) * (bw + gap), y, bw, ui.s(46)};
            if (!ui.button("a" + std::to_string(k), b, acts[k].first, st)) continue;
            if (acts[k].second >= 0) copyFrom(acts[k].second);
            else if (acts[k].second == -1) resetAll();
            else g_.app.pushScene(makeSettingsScene(g_, true, showPad() ? 3 : 2, player_));
        }
        // « NOUVEAU » on « Commandes de Jn… » (its settings: one button per player).
        const size_t last = acts.size() - 1;
        ui.newBadge("a" + std::to_string(last), {x + static_cast<float>(last) * (bw + gap), y, bw, ui.s(46)}, "keys.players");
        ui.popId();
        (void)th;
    }

    // ------------------------------------------------------------ 2.60: the same keys elsewhere
    struct Twin {
        std::string id, name;
        PowerKeyMap keys;  // its keys when found (its levels' own keys never change)
    };

    /// Looks, off the main thread, for the other levels whose keys are exactly this level's.
    void startTwins() {
        stopTwins();
        twins_.clear();
        twinsReady_ = false;
        const std::string sig = powerKeySignature(levelPowerKeys(level_, g_.content, base(), &myKeys()));
        if (sig.empty()) {
            twinsReady_ = true;  // no key power: nothing to share
            return;
        }
        std::vector<std::string> ids;
        for (const LevelEntry* e : g_.content.levels())
            if (e && e->id != level_.id) ids.push_back(e->id);
        twinsCancel_ = std::make_shared<std::atomic<bool>>(false);
        twinsJob_ = COSMIC_ASYNC([content = &g_.content, ids = std::move(ids), overrides = myKeys(),
                                                    base = base(), sig, cancel = twinsCancel_]() {
            std::vector<Twin> out;
            for (const std::string& id : ids) {
                if (cancel->load()) break;
                std::optional<LevelData> l = content->loadLevel(id);
                if (!l) continue;
                PowerKeyMap m = levelPowerKeys(*l, *content, base, &overrides);
                if (powerKeySignature(m) == sig) out.push_back({id, l->name.empty() ? id : l->name, std::move(m)});
            }
            return out;
        });
    }

    void stopTwins() {
        if (twinsCancel_) twinsCancel_->store(true);
        if (twinsJob_.valid()) twinsJob_.wait();  // at most the level being read
        twinsJob_ = {};
    }

    /// After a change of this level's keys (stored, not yet saved): the levels that had the
    /// same keys follow when the option is on. Returns what to add to the message.
    std::string shareChange() {
        if (!g_.settings.gameplay.powerKeysShared || !twinsReady_) {
            // The keys of this level are no longer those of the levels found: look again.
            startTwins();
            return {};
        }
        const PowerKeyMap mine = levelPowerKeys(level_, g_.content, base(), &myKeys());
        int n = 0;
        for (const Twin& t : twins_) n += matchPowerKeys(myKeys(), t.id, t.keys, mine) ? 1 : 0;
        if (n == 0) return {};
        return n == 1 ? " Aussi dans 1 autre niveau aux mêmes touches." : " Aussi dans " + std::to_string(n) + " autres niveaux aux mêmes touches.";
    }

    /// The option, with how many levels share these keys (or that none does, or the search).
    void drawShare(const Rect& r) {
        UIContext& ui = g_.ui;
        const UITheme& th = ui.theme();
        if (!twinsReady_ || twins_.empty()) {
            const std::string t = !twinsReady_ ? "Recherche des niveaux qui ont exactement les mêmes touches…"
                                               : "Aucun autre niveau n'a exactement les mêmes touches : vos choix valent pour ce niveau.";
            const float f = std::max(ui.fitFont(t, FontFace::Body, fz(ui, 16), r.w, 0.75f), fz(ui, 11.5f));
            ui.label(ui.elide(t, FontFace::Body, f, r.w), {r.x, r.center().y}, f, th.textDim, Align::Left, FontFace::Body, VAlign::Middle);
            return;
        }
        const size_t n = twins_.size();
        std::string t = "Appliquer aussi " + (n == 1 ? std::string("à l'autre niveau qui a") : "aux " + std::to_string(n) + " autres niveaux qui ont") +
                        " exactement les mêmes touches";
        // Which ones, when there is room (the toggle fits its label, never under its switch).
        std::string names;
        for (size_t i = 0; i < n && i < 3; ++i) names += (i ? ", " : "") + i18n::tr(twins_[i].name);
        if (n > 3) names += "…";
        const std::string full = i18n::keep(i18n::tr(t) + " (" + names + ")");  // composed: no model knows « … (names) »
        if (ui.text().measure(full, FontFace::Body, ui.s(22.0f * 0.6f)).x <= r.w - ui.s(20) - ui.s(96)) t = full;
        bool on = g_.settings.gameplay.powerKeysShared;
        if (ui.toggle("share", r, t, on)) {
            g_.settings.gameplay.powerKeysShared = on;
            g_.saveSettings();
        }
        ui.newBadge("share", r, "keys.shared_levels");
    }

    void say(const std::string& m, bool warn) {
        msg_ = m;
        msgWarn_ = warn;
        msgTimer_ = 4.0f;
    }

    void beginCapture(const std::string& power, bool pad) {
        capPower_ = power;
        capPad_ = pad;
        captureTimer_ = 6.0f;
        g_.app.input().beginCapture(pad ? InputDevice::Gamepad : InputDevice::Keyboard);
    }

    void handleCapture() {
        InputManager& in = g_.app.input();
        if (!in.captureDone()) return;
        in.cancelCapture();
        if (capPower_.empty()) return;
        if (!capPad_) {
            SDL_Scancode sc = in.capturedKey();
            if (sc == SDL_SCANCODE_ESCAPE) say("Modification annulée", true);
            else if (sc != SDL_SCANCODE_UNKNOWN) setKey(capPower_, sc);
        } else {
            PadBinding b = in.capturedPad();
            if (b.kind != PadBinding::Kind::None) setPad(capPower_, b);
        }
        in.consumePlayerInput();
        capPower_.clear();
        g_.uiSound("ui_confirm");
    }

    /// The player's key for a power; a power of the level that had it takes the old key of
    /// this one (they swap). The level's own key is no choice to keep.
    void setKey(const std::string& power, SDL_Scancode sc) {
        const ResolvedPowerKey* me = keys_.find(power);
        if (!me) return;
        const SDL_Scancode old = me->key;
        std::string swapped;
        for (const auto& o : keys_.powers)
            if (o.power != power && o.key == sc && old != SDL_SCANCODE_UNKNOWN && old != sc) {
                storeKey(o, old);
                swapped = o.power;
            }
        storeKey(*me, sc);
        const std::string also = shareChange();
        g_.savePowerKeys(player_);
        refresh();
        if (std::string cmd = baseCommandOfKey(base(), sc, powerKeyScope(level_)); !cmd.empty())
            say("« " + keyName(sc) + " » est la touche de « " + cmd + " » : la commande l'emporte, choisissez une autre touche.", true);
        else if (!swapped.empty())
            say("« " + powerName(swapped) + " » prend « " + keyName(old) + " » : les deux pouvoirs échangent leurs touches." + also, false);
        else
            say("« " + powerName(power) + " » : « " + keyName(sc) + " » dans ce niveau." + also, false);
    }

    void setPad(const std::string& power, const PadBinding& b) {
        const ResolvedPowerKey* me = keys_.find(power);
        if (!me) return;
        const PadBinding old = me->pad;
        const GamepadStyle style = padStyle();
        std::string swapped;
        for (const auto& o : keys_.powers)
            if (o.power != power && o.pad == b && old.kind != PadBinding::Kind::None && !(old == b)) {
                storePad(o, old);
                swapped = o.power;
            }
        storePad(*me, b);
        const std::string also = shareChange();
        g_.savePowerKeys(player_);
        refresh();
        if (std::string cmd = baseCommandOfPad(base(), b, powerKeyScope(level_)); !cmd.empty())
            say("« " + padBindingName(b, style) + " » est le bouton de « " + cmd + " » : la commande l'emporte, choisissez un autre bouton.", true);
        else if (!swapped.empty())
            say("« " + powerName(swapped) + " » prend « " + padBindingName(old, style) + " » : les deux pouvoirs échangent leurs boutons." + also,
                false);
        else
            say("« " + powerName(power) + " » : « " + padBindingName(b, style) + " » dans ce niveau." + also, false);
    }

    void storeKey(const ResolvedPowerKey& r, SDL_Scancode sc) {
        myKeys().setKey(level_.id, r.power, sc == r.levelKey ? SDL_SCANCODE_UNKNOWN : sc);
    }
    void storePad(const ResolvedPowerKey& r, const PadBinding& b) {
        myKeys().setPad(level_.id, r.power, b == r.levelPad ? PadBinding{} : b);
    }

    void drawCaptureModal() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        ui.dim(Color{0, 0, 0, 150});
        Rect m = Rect::fromCenter({ui.screenW() * 0.5f, ui.screenH() * 0.5f}, {std::min(ui.s(760), ui.screenW() - ui.s(40)), ui.s(240)});
        ui.panel(m, true, 16);
        const std::string title = (capPad_ ? "Nouveau bouton : " : "Nouvelle touche : ") + powerName(capPower_);
        const float room = m.w - ui.s(60);
        float tf = std::max(ui.fitFont(title, FontFace::Bold, 28, room, 0.6f), fz(ui, 11.5f));
        ui.label(ui.elide(title, FontFace::Bold, tf, room), {m.center().x, m.y + ui.s(40)}, tf, ui.theme().text, Align::Center, FontFace::Bold);
        const std::string ask = capPad_ ? "Appuyez sur un bouton ou une gâchette de la manette"
                                        : "Appuyez sur une touche ou un bouton de la souris, ou tournez la molette (Échap : annuler)";
        ui.labelWrapped(ask, {m.x + ui.s(30), m.y + ui.s(84)}, room, std::max(ui.fitFont(ask, FontFace::Body, 22, room * 2.0f, 0.75f), fz(ui, 11.5f)),
                        ui.theme().textDim);
        float k = std::max(0.0f, captureTimer_ / 6.0f);
        art.flat({m.x + ui.s(40), m.bottom() - ui.s(50), (m.w - ui.s(80)) * k, ui.s(6)}, 0.0f, ui.theme().accent);
    }

    GameServices& g_;
    LevelData level_;
    std::vector<std::string> extra_;
    std::vector<std::string> carried_;
    bool compact_ = false;
    PowerKeyMap keys_;
    float t_ = 0.0f;
    std::string capPower_;
    bool capPad_ = false;
    float captureTimer_ = 0.0f;
    std::string msg_;
    bool msgWarn_ = false;
    float msgTimer_ = 0.0f;
    std::future<std::vector<Twin>> twinsJob_;
    std::shared_ptr<std::atomic<bool>> twinsCancel_;
    std::vector<Twin> twins_;
    bool twinsReady_ = false;
    int startPlayer_ = -1;
    bool team_ = false;  // 2.65: a team on this PC, one tab per player
    int player_ = 0;
    int shownTab_ = 0;
};

}  // namespace

std::unique_ptr<Scene> makeLevelPowerKeys(GameServices& g, LevelData level, std::vector<std::string> extra, std::vector<std::string> carried, int player) {
    return std::make_unique<LevelPowerKeysScene>(g, std::move(level), std::move(extra), std::move(carried), player);
}

}  // namespace cosmic
