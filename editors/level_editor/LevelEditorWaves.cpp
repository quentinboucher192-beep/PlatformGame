// 2.162.1: the waves of a combat arena (« Arène de combat », its "waves" property: enemy ids, ',' between them, ';'
// between the waves) chosen in the view instead of typed: each wave listed with its enemies, « Choisir » to click
// them in the level (again: out of the wave), the arena's enemies left in one click, a tag over each enemy.

#include <algorithm>
#include <cmath>
#include <format>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

using Waves = std::vector<std::vector<std::string>>;

Waves parseArenaWaves(const std::string& s) {
    Waves out(1);
    std::string id;
    auto endId = [&]() {
        if (!id.empty()) out.back().push_back(id);
        id.clear();
    };
    for (char c : s) {
        if (c == ';') {
            endId();
            out.emplace_back();
        } else if (c == ',') {
            endId();
        } else if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
            id.push_back(c);
        }
    }
    endId();
    std::erase_if(out, [](const auto& w) { return w.empty(); });
    return out;
}

std::string joinArenaWaves(const Waves& waves) {
    std::string s;
    for (const auto& w : waves) {
        if (w.empty()) continue;
        if (!s.empty()) s += ';';
        for (size_t i = 0; i < w.size(); ++i) s += (i ? "," : "") + w[i];
    }
    return s;
}

namespace {

Color waveColor(int k) {
    static const Color c[] = {{255, 138, 60, 255}, {86, 172, 255, 255}, {120, 230, 140, 255}, {255, 122, 217, 255},
                              {255, 210, 74, 255}, {176, 76, 255, 255}};
    return c[static_cast<size_t>(k) % std::size(c)];
}

}  // namespace

std::vector<std::string> LevelEditorScene::arenaEnemiesLeft(const LevelObject& zone) const {
    const Waves waves = parseArenaWaves(zone.propStr("waves"));
    std::vector<std::string> left;
    for (const auto& o : level_.objects) {
        if (o.type != "enemy" || !zone.rect.contains(o.rect.center())) continue;
        bool taken = false;
        for (const auto& w : waves) taken = taken || std::find(w.begin(), w.end(), o.id) != w.end();
        if (!taken) left.push_back(o.id);
    }
    return left;
}

bool LevelEditorScene::drawArenaWaves(LevelObject& zone, float x, float& y, float w) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const float top = y;
    Waves waves = parseArenaWaves(zone.propStr("waves"));
    bool changed = false;
    const bool picking = pickWave_ >= 0 && pickWaveZone_ == zone.id;
    hoverWaveEnemy_.clear();
    ui.label("Vagues d'ennemis", {x, y}, 17, ui.theme().accent, Align::Left, FontFace::Bold);
    y += ui.s(28);
    const std::vector<std::string> left = arenaEnemiesLeft(zone);
    if (waves.empty() && !picking) {
        int inside = 0;
        for (const auto& o : level_.objects) inside += o.type == "enemy" && zone.rect.contains(o.rect.center());
        const std::string note = inside > 0 ? std::format("Aucune vague choisie : les {} ennemis placés dans l'arène arrivent ensemble.", inside)
                                            : std::string("Aucune vague : placez des ennemis dans l'arène ou choisissez-les avec « Nouvelle vague ».");
        y += ui.labelWrapped(note, {x, y}, w, 16, ui.theme().textDim).y + ui.s(8);
    }
    UIContext::ButtonStyle small;
    small.small = true;
    small.fontSize = 15;
    small.enabled = !readOnly_;
    const size_t shown = waves.size() + (picking && pickWave_ >= static_cast<int>(waves.size()) ? 1 : 0);
    int removeWave = -1;
    for (size_t k = 0; k < shown; ++k) {
        ui.pushId("wave" + std::to_string(k));
        const bool pending = k >= waves.size();
        const bool here = picking && pickWave_ == static_cast<int>(k);
        const Color col = waveColor(static_cast<int>(k));
        const float rowH = ui.s(34), del = ui.s(34), pickW = ui.s(104);
        art.panel({x, y + ui.s(6), ui.s(5), rowH - ui.s(12)}, ui.s(2), col);
        const int n = pending ? 0 : static_cast<int>(waves[k].size());
        const std::string head = pending ? std::format("Vague {} : cliquez ses ennemis", k + 1)
                         : n > 1 ? std::format("Vague {} · {} ennemis", k + 1, n)
                                 : std::format("Vague {} · {} ennemi", k + 1, n);
        const float room = w - pickW - del - ui.s(24);
        const float fs = ui.fitFont(head, FontFace::Bold, 16, room, 0.7f);
        ui.label(ui.elide(head, FontFace::Bold, fs, room), {x + ui.s(12), y + rowH * 0.5f}, fs, ui.theme().text, Align::Left,
                 FontFace::Bold, VAlign::Middle);
        UIContext::ButtonStyle pickSt = small;
        pickSt.selected = here;
        if (ui.button("pick", {x + w - pickW - del - ui.s(6), y, pickW, rowH}, here ? "Terminer" : "Choisir", pickSt)) {
            pickWave_ = here ? -1 : static_cast<int>(k);
            pickWaveZone_ = zone.id;
            if (!here) flash("Cliquez les ennemis de la vague dans le niveau (encore : retirés ; Échap ou clic droit : fini)");
        }
        UIContext::ButtonStyle delSt = small;
        delSt.danger = true;
        if (!pending && ui.button("del", {x + w - del, y, del, rowH}, "×", delSt)) removeWave = static_cast<int>(k);
        y += rowH + ui.s(6);
        // Its enemies: a chip each (its id and kind; a click takes it out of the wave), placed one after the other.
        if (!pending) {
            float cx = x + ui.s(12);
            const float chipH = ui.s(30), gap = ui.s(6), maxW = w - ui.s(12);
            std::string out;
            for (const auto& id : waves[k]) {
                const LevelObject* e = level_.findObject(id);
                std::string kind = e ? e->propStr("enemy", "?") : i18n::tr("introuvable");
                if (const EnemyDefinition* d = e ? g_.content.enemy(kind) : nullptr; d && !d->name.empty()) kind = i18n::tr(d->name);
                i18n::Verbatim asIs;  // an id and a name already in the language in use
                std::string text = id + " · " + kind + "  ×";
                float tw = ui.text().measure(text, FontFace::Bold, ui.s(14)).x + ui.s(22);
                if (tw > maxW) {
                    text = ui.elide(id + " · " + kind, FontFace::Bold, 14, maxW - ui.s(22) - ui.text().measure("  ×", FontFace::Bold, ui.s(14)).x) + "  ×";
                    tw = maxW;
                }
                if (cx + tw > x + w && cx > x + ui.s(12)) {
                    cx = x + ui.s(12);
                    y += chipH + gap;
                }
                UIContext::ButtonStyle chip = small;
                chip.fontSize = 14;
                const Rect cr{cx, y, tw, chipH};
                if (ui.button("e" + id, cr, text, chip)) out = id;
                if (ui.mouseOver(cr)) hoverWaveEnemy_ = id;
                if (!e) art.rim(cr, ui.s(6), Color{255, 90, 90, 220}, ui.s(1.5f));  // an id no longer in the level
                cx += tw + gap;
            }
            if (!waves[k].empty()) y += chipH + ui.s(10);
            if (!out.empty() && !readOnly_) {
                std::erase(waves[k], out);
                changed = true;
            }
        }
        ui.popId();
    }
    if (removeWave >= 0 && !readOnly_) {
        waves.erase(waves.begin() + removeWave);
        if (picking && pickWave_ == removeWave) pickWave_ = -1;
        else if (picking && pickWave_ > removeWave) --pickWave_;
        changed = true;
    }
    // A new wave: clicked enemy by enemy, or every enemy of the arena not in a wave yet.
    UIContext::ButtonStyle add = small;
    add.fontSize = 16;
    if (ui.button("newwave", {x, y, w, ui.s(38)}, "+ Nouvelle vague (cliquer ses ennemis)", add)) {
        pickWave_ = static_cast<int>(waves.size());
        pickWaveZone_ = zone.id;
        flash("Cliquez les ennemis de la nouvelle vague dans le niveau (Échap ou clic droit : fini)");
    }
    y += ui.s(44);
    add.enabled = !readOnly_ && !left.empty();
    const std::string fill = left.empty() ? std::string("Tous les ennemis de l'arène sont dans une vague")
                                          : std::format("+ Vague des ennemis restants de l'arène ({})", left.size());
    if (ui.button("fill", {x, y, w, ui.s(38)}, fill, add)) {
        waves.push_back(left);
        changed = true;
    }
    y += ui.s(48);
    if (changed) {
        zone.props["waves"] = joinArenaWaves(waves);
        markChanged("Vagues de l'arène");
    }
    arenaWavesH_ = y - top;
    return changed;
}

bool LevelEditorScene::pickArenaWave(Vec2 world) {
    LevelObject* zone = primary();
    if (pickWave_ < 0 || !zone || zone->id != pickWaveZone_ || zone->type != "combat_zone" || readOnly_) {
        pickWave_ = -1;
        return false;
    }
    InputManager& in = g_.app.input();
    if (in.mousePressed(SDL_BUTTON_RIGHT)) {
        pickWave_ = -1;
        return true;
    }
    if (!in.mousePressed(SDL_BUTTON_LEFT)) return true;
    // The enemy under the pointer (the smallest, an arena covering them all).
    const LevelObject* hit = nullptr;
    for (const auto& o : level_.objects)
        if (o.type == "enemy" && o.rect.expanded(4).contains(world) && (!hit || o.rect.w * o.rect.h < hit->rect.w * hit->rect.h)) hit = &o;
    if (!hit) {
        flash("Cliquez sur un ennemi (Échap ou clic droit : fini)", true);
        return true;
    }
    Waves waves = parseArenaWaves(zone->propStr("waves"));
    const auto k = static_cast<size_t>(pickWave_);
    const bool inIt = k < waves.size() && std::find(waves[k].begin(), waves[k].end(), hit->id) != waves[k].end();
    if (inIt) {
        std::erase(waves[k], hit->id);
        flash(hit->id + " retiré de la vague " + std::to_string(k + 1));
    } else {
        for (auto& w : waves) std::erase(w, hit->id);  // one wave each
        if (k >= waves.size()) waves.emplace_back();
        waves[std::min(k, waves.size() - 1)].push_back(hit->id);
        flash(hit->id + " ajouté à la vague " + std::to_string(std::min(k, waves.size() - 1) + 1));
    }
    // Its place once the emptied waves are gone (the game drops them too).
    int at = 0;
    for (size_t i = 0; i < std::min(k, waves.size()); ++i) at += !waves[i].empty();
    pickWave_ = at;
    zone->props["waves"] = joinArenaWaves(waves);
    markChanged("Vagues de l'arène");
    return true;
}

void LevelEditorScene::drawArenaWaveTags(const WorldView& view) {
    const LevelObject* zone = selection_.size() == 1 ? level_.findObject(*selection_.begin()) : nullptr;
    if (!zone || zone->type != "combat_zone") return;
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    Renderer& r = ui.r();
    const Waves waves = parseArenaWaves(zone->propStr("waves"));
    TextStyle st;
    st.face = FontFace::Bold;
    st.size = ui.s(14);
    st.color = {16, 12, 24, 255};
    for (size_t k = 0; k < waves.size(); ++k)
        for (const auto& id : waves[k]) {
            const LevelObject* e = level_.findObject(id);
            if (!e) continue;
            const Color col = waveColor(static_cast<int>(k));
            r.drawWorldRect(e->rect.expanded(2), col.withAlphaF(id == hoverWaveEnemy_ ? 1.0f : 0.7f), id == hoverWaveEnemy_ ? 3.0f : 1.5f);
            const std::string tag = "V" + std::to_string(k + 1);
            const Vec2 size = ui.text().measure(tag, FontFace::Bold, st.size);
            const Vec2 c = view.toScreen({e->rect.center().x, e->rect.y});
            const Rect pill{c.x - size.x * 0.5f - ui.s(6), c.y - size.y - ui.s(10), size.x + ui.s(12), size.y + ui.s(4)};
            art.panel(pill, pill.h * 0.5f, col);
            ui.text().draw(tag, {pill.x + ui.s(6), pill.y + ui.s(2)}, st);
        }
}


// 2.171.1: the steps of a rising lava (prop « speeds », « h:v,... » as DamageZoneEntity reads it): a row each — from
// which height (tiles above the zone's bottom) which speed (tiles a second) — and the time it takes to fill the zone.
bool LevelEditorScene::drawLavaSpeeds(LevelObject& zone, float x, float& y, float w) {
    UIContext& ui = g_.ui;
    const float top = y;
    std::vector<std::pair<float, float>> steps;
    {
        const std::string text = zone.propStr("speeds", "0:1");
        size_t at = 0;
        while (at < text.size()) {
            size_t end = text.find(',', at);
            if (end == std::string::npos) end = text.size();
            const std::string part = text.substr(at, end - at);
            if (const size_t colon = part.find(':'); colon != std::string::npos)
                steps.push_back({std::strtof(part.c_str(), nullptr), std::strtof(part.c_str() + colon + 1, nullptr)});
            at = end + 1;
        }
    }
    bool changed = false;
    ui.label("Vitesses de la lave", {x, y}, 17, ui.theme().accent, Align::Left, FontFace::Bold);
    y += ui.s(28);
    const float del = ui.s(40), gap = ui.s(8), col = (w - del - gap * 2) * 0.5f;
    const std::string headH = i18n::tr("Dès la hauteur (cases)"), headV = i18n::tr("Vitesse (cases/s)");
    const float fs = std::min(ui.fitFont(headH, FontFace::Body, 15, col, 0.7f), ui.fitFont(headV, FontFace::Body, 15, col, 0.7f));
    {
        i18n::Verbatim asIs;  // already translated above
        ui.label(headH, {x, y}, fs, ui.theme().textDim);
        ui.label(headV, {x + col + gap, y}, fs, ui.theme().textDim);
    }
    y += ui.s(24);
    UIContext::ButtonStyle small;
    small.small = true;
    small.enabled = !readOnly_;
    int remove = -1;
    for (size_t k = 0; k < steps.size(); ++k) {
        ui.pushId("lava" + std::to_string(k));
        changed |= ui.numberField("h", {x, y, col, ui.s(42)}, steps[k].first, 5, 0, 2000, "%.0f");
        changed |= ui.numberField("v", {x + col + gap, y, col, ui.s(42)}, steps[k].second, 0.05f, 0, 20, "%.2f");
        UIContext::ButtonStyle d = small;
        d.danger = true;
        d.enabled = !readOnly_ && steps.size() > 1;  // one step at least: the lava needs a speed
        if (ui.button("del", {x + w - del, y, del, ui.s(42)}, "×", d)) remove = static_cast<int>(k);
        ui.popId();
        y += ui.s(48);
    }
    if (remove >= 0) {
        steps.erase(steps.begin() + remove);
        changed = true;
    }
    if (ui.button("addstep", {x, y, w, ui.s(38)}, "+ Ajouter un palier", small)) {
        const auto last = steps.empty() ? std::pair<float, float>{-20.0f, 1.0f} : steps.back();
        steps.push_back({last.first + 20.0f, last.second});
        changed = true;
    }
    y += ui.s(44);
    // The time to fill the zone from its starting level, step by step (as riseSpeed: the speed of the height reached).
    {
        auto sorted = steps;
        std::sort(sorted.begin(), sorted.end());
        const float total = zone.rect.h / 16.0f;
        float h = std::clamp(zone.prop<float>("level", 0.0f), 0.0f, 1.0f) * total, secs = 0.0f;
        std::string note;
        while (h < total && !sorted.empty()) {
            float v = sorted.front().second, next = total;
            for (const auto& [sh, sv] : sorted) {
                if (h >= sh) v = sv;
                else {
                    next = std::min(next, sh);
                    break;
                }
            }
            if (v <= 0.0f) {
                note = std::format("La lave s'arrête à {} cases (vitesse nulle).", static_cast<int>(h));
                break;
            }
            secs += (next - h) / v;
            h = next;
        }
        if (note.empty()) {
            const int s = static_cast<int>(std::lround(secs));
            note = std::format("Zone remplie ({} cases) en {} min {} s.", static_cast<int>(total), s / 60, s % 60);
        }
        y += ui.labelWrapped(note, {x, y}, w, 15, ui.theme().textDim).y + ui.s(8);
    }
    if (changed && !readOnly_) {
        std::string text;
        for (const auto& [h, v] : steps) text += (text.empty() ? "" : ",") + std::format("{}:{}", std::lround(h), std::round(v * 100.0f) / 100.0f);
        zone.props["speeds"] = text;
        markChanged("Vitesses de la lave");
    }
    lavaSpeedsH_ = y - top;
    return changed;
}

}  // namespace cosmic
