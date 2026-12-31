// « COMPAGNON » (2.160, docs/COMPANION.md): Nova's cosmic companion. The egg hatches here; then its level and its lumen,
// the day's bonus and the streak of days (with the time left before the next bonus), its five stages, its colours, its
// name and whether it follows Nova in the levels. Everything is measured before it is drawn (fitFont, elide).

#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>

#include "engine/core/I18n.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "game/GameServices.h"
#include "game/companion/Companion.h"
#include "ui/screens/MenuBackground.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/CompanionView.h"

namespace cosmic {

namespace {

constexpr float kHatchTime = 2.4f;

/// Seconds left before the next local midnight.
int secondsToMidnight() {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    return std::max(1, 24 * 3600 - (tm.tm_hour * 3600 + tm.tm_min * 60 + tm.tm_sec));
}

std::string hoursText(int s) {
    const int h = s / 3600, m = (s % 3600) / 60;
    return h > 0 ? std::to_string(h) + " h " + (m < 10 ? "0" : "") + std::to_string(m) + " min" : std::to_string(std::max(1, m)) + " min";
}

/// `t` at the largest size up to `size` that fits `room`, shortened if it still does not.
void fitted(UIContext& ui, const std::string& t, Vec2 pos, float size, float room, Color c, Align a = Align::Left, FontFace face = FontFace::Body,
            VAlign va = VAlign::Top) {
    if (room <= 0.0f) return;
    const float f = ui.fitFont(t, face, size, room, 0.6f);
    ui.label(ui.elide(t, face, f, room), pos, f, c, a, face, va);
}

class CompanionScene : public Scene {
public:
    explicit CompanionScene(GameServices& g) : g_(g) {}
    int announcementMoment() const override { return 1; }  // 2.170: a menu

    void onEnter() override {
        Companion& c = g_.companion;
        nameEdit_ = c.name;
        taken_ = c.shown ? c.species : std::string();  // an egg not hatched yet keeps gaining its lumen
        // A level gained since the last visit: celebrated now (an evolution louder).
        if (c.hatched && c.level() > c.seenLevel) {
            celebrate_ = 3.0f;
            evolved_ = Companion::stageOf(c.level()) > Companion::stageOf(c.seenLevel);
            mood_ = CompanionMood::Cheer;
            moodT_ = 0.0f;
            c.seenLevel = c.level();
            c.save();
            g_.uiSound(evolved_ ? "medal" : "ui_confirm", 0.7f);
        }
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        const float dt = g_.app.frameTime() / 1000.0f;
        ui.begin(g_.app, dt);
        t_ += dt;
        moodT_ += dt;
        celebrate_ = std::max(0.0f, celebrate_ - dt);
        bg_.render(g_, 0.6f);
        Companion& c = g_.companion;
        updateHatch(dt);
        if (mood_ != CompanionMood::Idle && moodT_ > (mood_ == CompanionMood::Cheer ? 3.0f : 1.4f)) mood_ = CompanionMood::Idle;

        const float margin = ui.s(48), W = ui.screenW(), H = ui.screenH();
        ui.pushId("companion");
        const Rect backR{W - margin - ui.s(180), ui.s(34), ui.s(180), ui.s(52)};
        const bool back = ui.button("back", backR, "Retour") || ui.backPressed();
        fitted(ui, "COMPAGNON", {margin, ui.s(34)}, 40, backR.x - ui.s(24) - margin, ui.theme().text, Align::Left, FontFace::Title);

        // How lumen comes, at the bottom.
        const std::string how =
            "Lumen : terminer un niveau, le terminer pour la première fois, ses éclats, reliques et secrets, les boss vaincus, la médaille. "
            "Le premier niveau terminé chaque jour compte double, triple dès 7 jours d'affilée ; après 5 niveaux dans la journée, "
            "chacun rapporte moitié moins. Les entraînements ne comptent pas.";
        const float hw = W - margin * 2.0f;
        float hf = 16.0f;
        while (hf > 11.0f && ui.text().measureWrapped(how, FontFace::Body, ui.s(hf), hw).y > ui.s(50)) hf -= 1.0f;
        const float hh = ui.text().measureWrapped(how, FontFace::Body, ui.s(hf), hw).y;
        const float bottom = H - ui.s(24) - hh;
        ui.labelWrapped(how, {margin, bottom}, hw, hf, ui.theme().textDim);

        // 2.162: the companions, one row across the top; the one chosen below.
        const Rect strip{margin, ui.s(100), hw, ui.s(84)};
        drawSpecies(ui, c, strip);
        const float top = strip.bottom() + ui.s(16), gap = ui.s(18);
        const Rect area{margin, top, hw, bottom - ui.s(16) - top};
        const Rect left{area.x, area.y, area.w * 0.42f, area.h};
        const Rect right{left.right() + gap, area.y, area.right() - left.right() - gap, area.h};
        drawCreature(ui, c, left);
        if (c.hatched) drawColumn(ui, c, right);
        else drawEggInfo(ui, right);
        ui.popId();
        ui.end();
        if (back) {
            commitName();
            takeAlong();
            if (g_.app.sceneCount() > 1) g_.app.popScene();
            else g_.app.switchScene(makeMainMenu(g_), 0.3f);
        }
    }

    void onExit() override {
        commitName();
        takeAlong();
    }

private:
    /// 2.166: the companion ticked « L'emmener dans les niveaux » becomes the one that follows Nova and gains the lumen
    /// (the others browsed here only shown); none ticked: none follows her.
    void takeAlong() {
        if (g_.companion.takeAlong(taken_)) g_.companion.save();
    }

    void commitName() {
        Companion& c = g_.companion;
        std::string n = nameEdit_;
        while (!n.empty() && n.back() == ' ') n.pop_back();
        while (!n.empty() && n.front() == ' ') n.erase(n.begin());
        if (n == c.speciesInfo().defaultName) n.clear();
        if (n != c.name || dirty_) {
            c.name = n;
            c.save();
            dirty_ = false;
        }
    }

    void updateHatch(float dt) {
        if (hatchT_ < 0.0f) return;
        hatchT_ += dt;
        if (hatchT_ >= kHatchTime && !g_.companion.hatched) {
            g_.companion.hatched = true;
            g_.companion.seenLevel = g_.companion.level();
            g_.companion.save();
            g_.checkAchievements(true);  // 2.167: « Éclosion »
            mood_ = CompanionMood::Cheer;
            moodT_ = 0.0f;
            celebrate_ = 3.0f;
            g_.uiSound("medal", 0.8f);
        }
    }

    void pet() {
        if (!g_.companion.hatched) return;
        mood_ = CompanionMood::Happy;
        moodT_ = 0.0f;
        ++g_.companion.pets;
        dirty_ = true;
        g_.uiSound("ui_move", 0.7f);
    }

    void drawCreature(UIContext& ui, Companion& c, const Rect& r) {
        HudArt art(ui.r(), ui.app().resources());
        ui.panel(r, celebrate_ > 0.0f, 14.0f);
        const float pad = ui.s(22), x = r.x + pad, w = r.w - pad * 2.0f;
        // Below the creature: its name, its stage and level, its lumen, the buttons.
        const float btnH = ui.s(52), barH = ui.s(16);
        const float infoH = ui.s(44) + ui.s(30) + ui.s(28) + barH + ui.s(18) + btnH;
        const Rect stage{x, r.y + pad, w, std::max(ui.s(80), r.h - pad * 2.0f - infoH)};
        const Vec2 centre = stage.center();
        const float size = std::min(stage.w, stage.h) * 0.36f;
        ui.r().drawGlow(centre, size * 2.4f, ui.theme().accent.withAlphaF(0.08f + (celebrate_ > 0.0f ? 0.12f : 0.0f)));
        CompanionPose p = companionPose(c);
        if (!c.hatched) {
            p.stage = 0;
            p.hatch = hatchT_ >= 0.0f ? std::min(1.0f, hatchT_ / kHatchTime) : 0.0f;
        }
        p.mood = mood_;
        p.moodTime = moodT_;
        p.lookX = std::sin(t_ * 0.5f) * 0.6f;
        drawCompanion(ui.r(), centre, size, p, t_);
        // The hatching's flash: the panel goes white, then the companion is there.
        if (c.hatched && hatchT_ >= kHatchTime && hatchT_ < kHatchTime + 0.6f)
            art.panel(r, ui.s(14), Color::white().withAlphaF(1.0f - (hatchT_ - kHatchTime) / 0.6f));
        if (c.hatched && ui.mouseClick("creature", Rect::fromCenter(centre, {size * 1.6f, size * 1.6f}))) pet();

        float y = stage.bottom() + ui.s(6);
        if (celebrate_ > 0.0f) {  // over the creature's area, at its top: the news
            std::string news;
            if (hatchT_ >= kHatchTime) news = "Bienvenue, " + c.displayName() + " !";
            else if (evolved_) news = std::string("Évolution : ") + Companion::stageName(c.stage()) + " !";
            else news = "Niveau " + std::to_string(c.level()) + " !";
            const float f = ui.fitFont(news, FontFace::Title, 34, w, 0.5f);
            ui.label(ui.elide(news, FontFace::Title, f, w), {stage.center().x, stage.y + ui.s(4)}, f,
                     ui.theme().warm.withAlphaF(std::min(1.0f, celebrate_ * 2.0f)), Align::Center, FontFace::Title);
        }
        {
            i18n::Verbatim name;
            const std::string n = c.hatched ? c.displayName() : i18n::tr("Œuf stellaire");  // a name chosen by the player, as written
            fitted(ui, n, {centre.x, y}, 32, w, ui.theme().text, Align::Center, FontFace::Title);
        }
        y += ui.s(44);
        if (c.hatched) {
            std::string line = std::string(Companion::stageName(c.stage())) + " · niveau " + std::to_string(c.level());
            if (c.stars() == 1) line += " · 1 étoile";
            else if (c.stars() > 1) line += " · " + std::to_string(c.stars()) + " étoiles";
            fitted(ui, line, {centre.x, y}, 20, w, ui.theme().accent, Align::Center, FontFace::Bold);
        } else {
            fitted(ui, "Quelque chose bouge à l'intérieur…", {centre.x, y}, 20, w, ui.theme().accent, Align::Center, FontFace::Bold);
        }
        y += ui.s(30);
        // Lumen: this level's bar.
        const int lv = c.level(), from = Companion::xpForLevel(lv), to = Companion::xpForLevel(lv + 1);
        const std::string xpText = std::to_string(c.xp - from) + " / " + std::to_string(to - from) + " lumen" +
                                   (lv >= Companion::kSupernovaLevel ? " · prochaine étoile" : "");
        fitted(ui, xpText, {centre.x, y}, 17, w, ui.theme().textDim, Align::Center);
        y += ui.s(28);
        const Rect bar{x, y, w, barH};
        const float k = std::clamp(static_cast<float>(c.xp - from) / static_cast<float>(std::max(1, to - from)), 0.0f, 1.0f);
        art.panel(bar, barH * 0.5f, Color{30, 40, 64, 255});
        if (k > 0.0f) {
            const Rect fill{bar.x, bar.y, std::max(barH, bar.w * k), bar.h};
            art.panel(fill, barH * 0.5f, Color::lerp(ui.theme().accent, Color{20, 60, 80, 255}, 0.4f));
            art.gradientH({fill.x + barH * 0.5f, fill.y, std::max(0.0f, fill.w - barH), fill.h}, ui.theme().accent.withAlpha(0), ui.theme().accent);
            const float shine = std::fmod(t_ * 0.35f, 1.0f);  // a light running along it
            ui.r().drawGlow({fill.x + fill.w * shine, fill.center().y}, barH * 1.4f, Color::white().withAlphaF(0.25f));
        }
        y += barH + ui.s(18);
        const Rect btn{x, y, w, btnH};
        UIContext::ButtonStyle st;
        st.primary = true;
        if (!c.hatched) {
            st.enabled = hatchT_ < 0.0f;
            if (ui.button("hatch", btn, "Faire éclore", st)) {
                hatchT_ = 0.0f;
                g_.uiSound("ui_confirm", 0.7f);
            }
            if (hatchT_ < 0.0f && !ui.hasFocus()) ui.setFocus("hatch");
        } else if (ui.button("pet", btn, "Caresser", st)) {
            pet();
        }
    }

    /// 2.162: the companions in a row: the one that follows Nova framed, the others to choose (their level, their egg),
    /// the ones still locked with the planet to finish (2.168: an event's, with the event that gives it).
    void drawSpecies(UIContext& ui, Companion& c, const Rect& r) {
        HudArt art(ui.r(), ui.app().resources());
        const auto& all = Companion::allSpecies();
        const float gap = ui.s(10), cell = (r.w - gap * static_cast<float>(all.size() - 1)) / static_cast<float>(all.size());
        for (size_t i = 0; i < all.size(); ++i) {
            const CompanionSpecies& sp = all[i];
            const Rect cr{r.x + (cell + gap) * static_cast<float>(i), r.y, cell, r.h};
            const bool active = c.species == sp.id, open = c.speciesUnlocked(sp, g_.progression, g_.content);
            const bool met = active || c.stable.contains(sp.id), hatched = c.hatchedOf(sp.id);
            const std::string id = std::string("species#") + sp.id;
            bool hovered = false;
            if (ui.hotspot(id, cr, &hovered)) {
                if (!open) {
                    g_.uiSound("ui_error");
                    if (sp.event)  // 2.168: how it is won, said honestly
                        g_.online.notify(OnlineService::Notification::Kind::Info, "Œuf d'événement",
                                         "Ce compagnon ne s'obtient que pendant un événement « Œuf mystère » de Cosmic Online : "
                                         "terminer un niveau de la campagne (partie vérifiée, avec un compte).");
                } else if (!active) {
                    commitName();
                    c.choose(sp.id);
                    c.save();
                    nameEdit_ = c.name;
                    hatchT_ = -1.0f;
                    celebrate_ = 0.0f;
                    mood_ = CompanionMood::Happy;
                    moodT_ = 0.0f;
                    g_.uiSound("ui_confirm", 0.7f);
                }
            }
            const bool focus = ui.focused(id);
            art.panel(cr, ui.s(10), active ? Color{24, 52, 72, 235} : Color{14, 20, 40, 215});
            if (hovered || focus) art.panel(cr, ui.s(10), Color{40, 70, 110, 110});
            art.rim(cr, ui.s(10), active ? ui.theme().accent : (focus ? ui.theme().text.withAlpha(140) : ui.theme().border), std::max(1.0f, ui.s(active ? 2.5f : 1.5f)));
            if (taken_ == sp.id) art.dot({cr.right() - ui.s(12), cr.y + ui.s(12)}, ui.s(5), ui.theme().success);  // 2.166: taken along
            // Its portrait: itself once hatched, its egg before, a dim egg while locked.
            const float size = std::min(cr.h * 0.42f, cell * 0.22f);
            const Vec2 pc{cr.x + ui.s(10) + size, cr.center().y};
            CompanionPose p;
            p.species = static_cast<int>(i);
            p.core = sp.core;
            p.glow = sp.glow;
            p.stage = hatched ? Companion::stageOf(c.levelOfSpecies(sp.id)) : 0;
            if (active) p = companionPose(c), p.stage = c.stage();
            if (!open) p.stage = 0, p.alpha = 0.3f, p.core = p.glow = Color{120, 130, 160, 255};
            drawCompanion(ui.r(), pc, size * 1.2f, p, t_ + static_cast<float>(i) * 0.9f);
            const float tx = pc.x + size * 1.3f + ui.s(6), tw = cr.right() - ui.s(8) - tx;
            std::string line2;
            Color c2 = ui.theme().textDim;
            if (!open && sp.event) {
                line2 = "Œuf d'événement";
            } else if (!open) {
                const PlanetData* planet = g_.content.planet(sp.planet);
                line2 = "Terminer " + (planet ? planet->name : std::string(sp.planet));
            } else if (!met) {
                line2 = "Nouvel œuf !";
                c2 = ui.theme().warm;
            } else if (!hatched) {
                line2 = "Œuf à faire éclore";
            } else {
                line2 = "Niveau " + std::to_string(c.levelOfSpecies(sp.id));
                c2 = active ? ui.theme().accent : ui.theme().textDim;
            }
            {
                i18n::Verbatim v;  // a name chosen by the player, as written
                const Json& kept = c.stable;
                std::string n = active ? c.displayName() : std::string(sp.defaultName);
                if (!active && kept.contains(sp.id) && !jstr(kept[sp.id], "name").empty()) n = jstr(kept[sp.id], "name");
                fitted(ui, open ? n : std::string("?"), {tx, cr.center().y - ui.s(2)}, 18, tw, open ? ui.theme().text : ui.theme().textDim, Align::Left,
                       FontFace::Bold, VAlign::Bottom);
            }
            fitted(ui, open ? std::string(sp.kind) : line2, {tx, cr.center().y + ui.s(2)}, 13, tw, ui.theme().textDim, Align::Left, FontFace::Body,
                   VAlign::Top);
            if (open) fitted(ui, line2, {tx, cr.center().y + ui.s(20)}, 13, tw, c2, Align::Left, FontFace::Bold, VAlign::Top);
        }
    }

    void drawEggInfo(UIContext& ui, const Rect& r) {
        ui.panel(r, false, 14.0f);
        const float pad = ui.s(26), w = r.w - pad * 2.0f;
        float y = r.y + pad;
        const CompanionSpecies& sp = g_.companion.speciesInfo();
        fitted(ui, *sp.planet || sp.event ? std::string(sp.kind) : std::string("Un compagnon pour Nova"), {r.x + pad, y}, 30, w, ui.theme().text,
               Align::Left, FontFace::Title);
        y += ui.s(52);
        const std::string text =
            std::string(sp.story) +
            "\nUne fois éclos, ce compagnon suit Nova dans chaque niveau, se "
            "réjouit de chaque éclat, la console quand elle tombe et fête chaque arrivée.\n\n"
            "Il grandit avec les niveaux que tu termines et évolue cinq fois : Étincelle, Lueur, Feu follet, Astre, puis Supernova. "
            "Chaque palier lui ouvre une nouvelle couleur.\n\n"
            "Reviens chaque jour : le premier niveau terminé de la journée lui rapporte double, et triple dès sept jours d'affilée.\n\n"
            "Chaque planète terminée confie à Nova un nouvel œuf. Un seul compagnon la suit à la fois ; chacun garde son niveau, "
            "son nom et sa couleur, et seul celui qui la suit gagne des lumen.";
        float f = 20.0f;
        while (f > 12.0f && ui.text().measureWrapped(text, FontFace::Body, ui.s(f), w).y > r.bottom() - pad - y) f -= 1.0f;
        ui.labelWrapped(text, {r.x + pad, y}, w, f, ui.theme().text);
    }

    void drawColumn(UIContext& ui, Companion& c, const Rect& r) {
        const float gap = ui.s(16);
        const float want[4] = {ui.s(150), ui.s(176), ui.s(132), ui.s(140)};
        float total = gap * 3.0f;
        for (float h : want) total += h;
        const float k = std::min(1.0f, r.h / total);
        float y = r.y;
        Rect rows[4];
        for (int i = 0; i < 4; ++i) {
            rows[i] = {r.x, y, r.w, want[i] * k};
            y += want[i] * k + gap * k;
        }
        drawStreak(ui, c, rows[0]);
        drawStages(ui, c, rows[1]);
        drawColours(ui, c, rows[2]);
        drawOptions(ui, c, rows[3]);
    }

    void heading(UIContext& ui, const std::string& t, const Rect& r, float pad) {
        fitted(ui, t, {r.x + pad, r.y + ui.s(14)}, 20, r.w - pad * 2.0f, ui.theme().accent, Align::Left, FontFace::Bold);
    }

    void drawStreak(UIContext& ui, Companion& c, const Rect& r) {
        HudArt art(ui.r(), ui.app().resources());
        ui.panel(r, false, 12.0f);
        const float pad = ui.s(20), w = r.w - pad * 2.0f;
        heading(ui, "Série et bonus du jour", r, pad);
        const int today = Companion::localDay(static_cast<long long>(std::time(nullptr)));
        const int alive = c.lastDay == today || (c.lastDay > 0 && c.lastDay == today - 1) ? c.streak : 0;
        const bool available = c.lastDay != today;
        const int next = available ? (c.lastDay > 0 && c.lastDay == today - 1 ? c.streak + 1 : 1) : c.streak + 1;
        const int mult = next >= 7 ? 3 : 2;
        // Seven flames: the days of the streak towards the triple bonus.
        const float dotY = r.y + ui.s(62), dotR = std::min(ui.s(11), (w * 0.45f) / 14.0f);
        for (int i = 0; i < 7; ++i) {
            const Vec2 d{r.x + pad + dotR + i * dotR * 3.0f, dotY};
            const bool on = i < std::min(alive, 7);
            if (on) ui.r().drawGlow(d, dotR * 2.4f, ui.theme().warm.withAlphaF(0.45f));
            art.dot(d, dotR, on ? ui.theme().warm : Color{40, 50, 72, 255});
        }
        const float tx = r.x + pad + dotR * 21.0f + ui.s(10);
        const std::string s = alive > 1 ? std::to_string(alive) + " jours d'affilée" : alive == 1 ? std::string("1 jour d'affilée") : std::string("Pas de série en cours");
        fitted(ui, s, {tx, dotY}, 22, r.right() - pad - tx, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        float y = dotY + ui.s(24);
        std::string l1, l2;
        if (available) {
            l1 = "Bonus du jour disponible : ton premier niveau terminé aujourd'hui rapporte ×" + std::to_string(mult) + ".";
            l2 = "Il reste " + hoursText(secondsToMidnight()) + " pour le prendre.";
        } else {
            l1 = "Bonus du jour obtenu. Prochain bonus (×" + std::to_string(mult) + ") dans " + hoursText(secondsToMidnight()) + ".";
            const int best = std::max(c.bestStreak, alive);
            l2 = "Meilleure série : " + std::to_string(best) + (best > 1 ? " jours." : " jour.");
        }
        fitted(ui, l1, {r.x + pad, y}, 17, w, available ? ui.theme().warm : ui.theme().text);
        y += ui.s(26);
        if (y + ui.s(20) <= r.bottom()) fitted(ui, l2, {r.x + pad, y}, 16, w, ui.theme().textDim);
    }

    void drawStages(UIContext& ui, Companion& c, const Rect& r) {
        HudArt art(ui.r(), ui.app().resources());
        ui.panel(r, false, 12.0f);
        const float pad = ui.s(20), w = r.w - pad * 2.0f;
        heading(ui, "Évolution", r, pad);
        const float cy = r.y + ui.s(48) + (r.h - ui.s(48) - ui.s(48)) * 0.5f, cell = w / 5.0f;
        const float size = std::min(cell * 0.42f, (r.h - ui.s(100)) * 0.8f);
        const int stage = c.stage();
        for (int i = 1; i <= 5; ++i) {
            const Vec2 ctr{r.x + pad + cell * (static_cast<float>(i) - 0.5f), cy};
            if (i < 5) {
                const Vec2 nx{ctr.x + cell, cy};
                art.line({ctr.x + size * 0.8f, cy}, {nx.x - size * 0.8f, cy}, std::max(1.0f, ui.s(2)), i < stage ? ui.theme().accent : Color{50, 60, 84, 255});
            }
            CompanionPose p = companionPose(c);
            p.stage = i;
            p.alpha = i <= stage ? 1.0f : 0.18f;
            if (i > stage) p.core = p.glow = Color{120, 130, 160, 255};
            drawCompanion(ui.r(), ctr, size, p, t_ + i * 0.7f);
            const float ty = r.bottom() - ui.s(44);
            fitted(ui, Companion::stageName(i), {ctr.x, ty}, 16, cell - ui.s(6), i <= stage ? ui.theme().text : ui.theme().textDim, Align::Center,
                   FontFace::Bold);
            fitted(ui, "Niv. " + std::to_string(Companion::stageLevel(i)), {ctr.x, ty + ui.s(20)}, 14, cell - ui.s(6),
                   ui.theme().textDim, Align::Center);
        }
    }

    void drawColours(UIContext& ui, Companion& c, const Rect& r) {
        HudArt art(ui.r(), ui.app().resources());
        ui.panel(r, false, 12.0f);
        const float pad = ui.s(20), w = r.w - pad * 2.0f;
        heading(ui, "Couleurs", r, pad);
        const std::vector<CompanionColour> list = c.palette();  // 2.162: its own colour first
        const float cell = w / static_cast<float>(list.size());
        const float top = r.y + ui.s(44), h = r.bottom() - ui.s(10) - top;
        const float rad = std::min(cell * 0.3f, h * 0.26f);
        for (size_t i = 0; i < list.size(); ++i) {
            const CompanionColour& col = list[i];
            const Rect cr{r.x + pad + cell * static_cast<float>(i) + ui.s(2), top, cell - ui.s(4), h};
            const bool unlocked = c.colourUnlocked(col), chosen = c.colourInfo().id == std::string(col.id);
            bool hovered = false;
            if (ui.hotspot(std::string("colour#") + col.id, cr, &hovered) && unlocked && !chosen) {
                c.colour = col.id;
                dirty_ = true;
                pet();
            }
            const bool focus = ui.focused(std::string("colour#") + col.id);
            if (hovered || focus) art.panel(cr, ui.s(8), Color{40, 70, 110, 120});
            const Vec2 dot{cr.center().x, cr.y + rad + ui.s(4)};
            if (unlocked) {
                ui.r().drawGlow(dot, rad * 2.0f, col.glow.withAlphaF(0.4f));
                art.dot(dot, rad, col.glow);
                art.dot({dot.x - rad * 0.1f, dot.y - rad * 0.1f}, rad * 0.78f, col.core);
            } else {
                art.dot(dot, rad, Color{36, 44, 64, 255});
            }
            if (chosen) art.ring(dot, rad + ui.s(4), std::max(1.0f, ui.s(2.5f)), Color::white());
            const float ty = dot.y + rad + ui.s(8);
            if (unlocked) fitted(ui, col.name, {cr.center().x, ty}, 14, cr.w, chosen ? Color::white() : ui.theme().textDim, Align::Center);
            else fitted(ui, "Niv. " + std::to_string(col.level), {cr.center().x, ty}, 14, cr.w, ui.theme().textDim, Align::Center);
        }
    }

    void drawOptions(UIContext& ui, Companion& c, const Rect& r) {
        ui.panel(r, false, 12.0f);
        const float pad = ui.s(20), w = r.w - pad * 2.0f;
        const float rowH = std::min(ui.s(48), (r.h - pad * 2.0f - ui.s(10)) * 0.5f);
        // 2.166: one companion at a time: ticking this one unticks the one taken before.
        bool shown = taken_ == c.species;
        if (ui.toggle("shown", {r.x + pad, r.y + pad, w, rowH}, "L'emmener dans les niveaux", shown)) taken_ = shown ? c.species : std::string();
        const float y = r.y + pad + rowH + ui.s(10);
        const float lw = std::min(w * 0.3f, ui.s(140));
        fitted(ui, "Son nom", {r.x + pad, y + rowH * 0.5f}, 18, lw - ui.s(8), ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
        ui.textField("name", {r.x + pad + lw, y, w - lw, rowH}, nameEdit_, c.speciesInfo().defaultName, 20);
    }

    GameServices& g_;
    MenuBackground bg_;
    float t_ = 0.0f, moodT_ = 0.0f, celebrate_ = 0.0f, hatchT_ = -1.0f;
    bool evolved_ = false, dirty_ = false;
    std::string taken_;  // 2.166: the companion taken along in the levels ("": none), set on leaving (takeAlong)
    CompanionMood mood_ = CompanionMood::Idle;
    std::string nameEdit_;
};

}  // namespace

std::unique_ptr<Scene> makeCompanionScene(GameServices& g) { return std::make_unique<CompanionScene>(g); }

}  // namespace cosmic
