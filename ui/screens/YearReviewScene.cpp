// « Ton année » (main menu in December and January, Statistiques all year): the player's year told in full-screen cards
// over a field of stars — the time played and its days, the levels, the records, the bosses, the falls and the dodges,
// the achievements, the companion —, then a summary that can be saved as a picture (<user folder>/Galerie, as the
// Collection's planets: drawn here, written by a worker). Everything comes from the player's own saves
// (game/records/YearReview.h): a card without data is left out, the time card says why it is empty. Display only.
// ← → (LB / RB, the d-pad, a click on either side) change the card, Valider goes on, Retour leaves.

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <functional>
#include <future>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Easing.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/core/Tasks.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/online/Raids.h"
#include "game/records/YearReview.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/StatisticsArt.h"
#include "ui/screens/StatisticsScene.h"
#include "ui/widgets/CompanionView.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/CosmicStyle.h"
#include "ui/widgets/Glyphs.h"

namespace cosmic {

namespace {

using statsui::duration;
using statsui::lineHeight;

enum class Card { Intro, Time, Levels, Records, Bosses, Falls, Achievements, Companion, Summary };

/// One number of a card: its key, its value, a line under it.
struct Fact {
    std::string key, value, detail;
};

/// A card: a kicker, a big number (counted up as it appears), its caption, up to three facts, a remark; its picture at
/// the right.
struct Page {
    std::string kicker, caption, sub, note;
    double value = -1.0;  // < 0: `big` as it is
    bool hours = false;   // the number is a time (« 42 h 17 »)
    std::string big;
    bool bigVerbatim = false;  // `big` is the player's own words (the companion's name)
    std::vector<Fact> facts;
    Color accent{94, 224, 255, 255};
    std::function<void(const Rect&)> picture;
    bool calendar = false;  // the year's days under the facts
};

struct Star {
    float x, y, z, phase;  // place (0..1), depth (nearer: bigger, brighter, faster), twinkle
};

float ease(float t) { return applyEase(Ease::OutCubic, std::clamp(t, 0.0f, 1.0f)); }

float hash01(uint32_t n) {
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n ^= n >> 4;
    n *= 0x27d4eb2du;
    n ^= n >> 15;
    return static_cast<float>(n & 0xFFFFu) / 65535.0f;
}

/// A star turned by `turn` radians: the frame « etoile » of ui/hud_parts.png (tips at 30 px of its 64 px frame).
void star(HudArt& art, Vec2 c, float radius, float turn, Color col) {
    art.sprite("etoile", c, radius * 64.0f / 30.0f, col, BlendMode::Alpha, turn * 57.29578f);
}

class YearReviewScene : public Scene {
public:
    YearReviewScene(GameServices& g, int card, int year, int month) : g_(g), at_(card), year_(year), month_(month) {
        uint32_t seed = 2026u;
        auto next = [&seed] {
            seed = seed * 1664525u + 1013904223u;
            return static_cast<float>(seed >> 8) / 16777216.0f;
        };
        for (int i = 0; i < 240; ++i) {
            const float x = next(), y = next(), z = next();
            stars_.push_back({x, y, 0.15f + 0.85f * z * z, next() * 6.2832f});
        }
    }

    void onEnter() override {
        const int today = g_.playStats.today();
        YearReviewInputs in;
        in.year = year_ > 0 ? year_ : reviewYear(today);
        in.month = std::clamp(month_, 0, 12);
        in.today = today;
        in.stats = &g_.playStats.data();
        in.records = &g_.records;
        for (const LevelEntry* e : g_.content.levels()) in.levels[e->id] = g_.content.campaignPlanetOf(e->id);
        in.catalog = &g_.achievementCatalog;
        in.book = &g_.achievements;
        rv_ = computeYearReview(in);
        if (rv_.month > 0) {
            // « Ton mois » against the month before it (its time alone: that is all a comparison needs).
            YearReviewInputs before;
            before.year = rv_.month == 1 ? rv_.year - 1 : rv_.year;
            before.month = rv_.month == 1 ? 12 : rv_.month - 1;
            before.today = today;
            before.stats = in.stats;
            prevSec_ = computeYearReview(before).total.playSec;
            // The month just ended, opened: the main menu stops announcing it (here or from Statistiques).
            if (monthKey(rv_.year, rv_.month) == previousMonth(today) && g_.progression.recapMonth != previousMonth(today)) {
                g_.progression.recapMonth = previousMonth(today);
                g_.progression.save();
            }
        }
        name_ = g_.online.username().empty() ? g_.online.device().boundUsername : g_.online.username();
        cards_ = {Card::Intro, Card::Time};
        if (rv_.levelsFinished > 0) cards_.push_back(Card::Levels);
        if (rv_.pbBeaten > 0 || medals() > 0) cards_.push_back(Card::Records);
        if (rv_.bossesBeaten > 0) cards_.push_back(Card::Bosses);
        if (rv_.total.dodged + falls() + rv_.total.deaths > 0) cards_.push_back(Card::Falls);
        if (rv_.achievements > 0) cards_.push_back(Card::Achievements);
        if (g_.companion.hatched && rv_.month == 0) cards_.push_back(Card::Companion);  // its state today: not a month's
        cards_.push_back(Card::Summary);
        at_ = std::clamp(at_, 0, static_cast<int>(cards_.size()) - 1);
        focusSave_ = cards_[static_cast<size_t>(at_)] == Card::Summary;
        calm_ = cframe::motion(g_).reduced;
        g_.playMusic("music/planet_map.ogg");
        // « NOUVEAU » (the main menu's entry, Statistiques' button): seen once opened.
        if (g_.ui.featureSeen && g_.ui.isNew("stats.year_review")) g_.ui.featureSeen("stats.year_review");
    }

    void update(float dt) override {
        t_ += dt;
        cardT_ += dt;
        statusT_ = std::max(0.0f, statusT_ - dt);
        if (saving_.valid() && saving_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            const std::optional<bool> ok = task::take(saving_, "Enregistrement de l'image de l'année");
            saved_ = ok && *ok;
            status_ = saved_ ? "Enregistrée : " + Paths::toUtf8(file_) : std::string("Impossible d'enregistrer l'image.");
            statusT_ = 8.0f;
        }
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        if (shotWanted_) {
            shotWanted_ = false;
            saveImage();
        }
        const float W = ui.screenW(), H = ui.screenH();
        const Card card = cards_[static_cast<size_t>(at_)];
        const bool summary = card == Card::Summary;
        drawSky(W, H, accentOf(card), calm_);
        ui.pushId("year");
        // A click on the left third goes back, elsewhere on: these zones first, so the buttons drawn over them win.
        const Rect band{0.0f, ui.s(80), W, H - ui.s(140)};
        const bool clickBack = ui.mouseClick("prev", {band.x, band.y, band.w / 3.0f, band.h});
        const bool clickOn = !summary && ui.mouseClick("next", {band.w / 3.0f, band.y, band.w * 2.0f / 3.0f, band.h});
        const Rect footer = drawFooter(summary);
        const float mx = ui.s(110);
        const Rect area{mx, ui.s(96), W - 2.0f * mx, footer.y - ui.s(16) - ui.s(96)};
        // The card slides in from the side it comes from, its pieces one after the other.
        const float k = calm_ ? 1.0f : ease(cardT_ / 0.5f);
        const Rect shown{area.x + (1.0f - k) * ui.s(70) * static_cast<float>(dir_), area.y, area.w, area.h};
        switch (card) {
            case Card::Intro: drawIntro(shown); break;
            case Card::Summary: drawSummaryCard(shown); break;
            default: drawPage(pageOf(card), shown); break;
        }
        ui.r().setOpacity(1.0f);
        drawProgress(W);
        if (!leaving_) handleInput(summary, clickBack, clickOn);
        ui.popId();
        ui.end();
    }

private:
    // ------------------------------------------------------------------ the year's numbers

    int falls() const { return rv_.total.hurt[static_cast<size_t>(HurtOrigin::Fall)]; }
    int medals() const { return rv_.medals[1] + rv_.medals[2] + rv_.medals[3] + rv_.medals[4]; }
    std::string year() const { return std::to_string(rv_.year); }
    /// The period told: « 2026 », or « novembre 2026 ».
    std::string period() const { return rv_.month > 0 ? raids::monthName(rv_.month) + " " + year() : year(); }
    /// The French form for `n` (singular at 0 and 1); English says « 0 dodged attacks ». Its caption is drawn apart from
    /// its number, so the dictionary cannot choose (docs/I18N.md, plurals).
    static const char* forms(double n, const char* one, const char* many) {
        return n > 1.0 || (n < 0.5 && i18n::language() == Language::English) ? many : one;
    }
    static std::string count(double v) { return raids::groupDigits(std::llround(v)); }

    std::string levelName(const std::string& id) const {
        if (const LevelEntry* e = g_.content.level(id); e && !e->name.empty()) return e->name;
        if (auto it = g_.playStats.data().runs.find(id); it != g_.playStats.data().runs.end() && !it->second.name.empty()) return it->second.name;
        return id;
    }
    std::string bossName(const std::string& id) const {
        if (auto it = g_.playStats.data().bosses.find(id); it != g_.playStats.data().bosses.end() && !it->second.name.empty()) return it->second.name;
        if (const EnemyDefinition* d = g_.content.enemy(id)) return d->name;
        return id;
    }
    std::string achievementName(const std::string& id) const {
        const AchievementDef* a = g_.achievementCatalog.find(id);
        return a ? a->name : id;
    }

    static Color accentOf(Card c) {
        switch (c) {
            case Card::Levels: return {110, 225, 150, 255};
            case Card::Records: return {255, 214, 90, 255};
            case Card::Bosses: return {255, 112, 136, 255};
            case Card::Falls: return {190, 150, 255, 255};
            case Card::Achievements: return {255, 179, 71, 255};
            case Card::Companion: return {120, 240, 255, 255};
            default: return {94, 224, 255, 255};
        }
    }

    Page pageOf(Card c) {
        Page p;
        p.accent = accentOf(c);
        const StatsCounters& t = rv_.total;
        switch (c) {
            case Card::Time:
                p.kicker = "TEMPS DE JEU";
                if (t.playSec < 1.0) {
                    p.big = "—";
                    p.caption = "Aucune partie enregistrée en " + period();
                    p.note = g_.playStats.enabled ? std::string("Ta rétrospective se remplira au fil de tes parties.")
                                                  : std::string("Statistiques désactivées dans les options : Paramètres › Jeu › « Enregistrer mes statistiques ».");
                    break;
                }
                p.value = t.playSec;
                p.hours = true;
                p.caption = "de jeu en " + period();
                if (t.trainSec >= 60.0) p.sub = "entraînement, compté à part : " + duration(t.trainSec);
                p.facts.push_back({"JOURS JOUÉS", count(rv_.daysPlayed), {}});
                if (rv_.month > 0 && prevSec_ >= 1.0) {
                    // Strava's way: the month against the one before it.
                    const double gap = t.playSec - prevSec_;
                    p.facts.push_back({"LE MOIS D'AVANT", duration(prevSec_), (gap >= 0.0 ? "+" + duration(gap) : "−" + duration(-gap)) + " ce mois-ci"});
                } else {
                    p.facts.push_back({"PLUS LONGUE SÉRIE", std::to_string(rv_.streak) + forms(rv_.streak, " jour d'affilée", " jours d'affilée"), {}});
                }
                if (rv_.bestDay > 0) p.facts.push_back({"JOURNÉE RECORD", statsui::dayLong(rv_.bestDay), duration(rv_.bestDaySec)});
                if (rv_.byMonth)
                    p.note = rv_.month > 0 ? "Une partie de ce mois n'est gardée qu'en total : elle compte dans le temps de jeu, pas dans les jours."
                                           : "Le début de l'année n'est gardé que mois par mois : il compte dans le temps de jeu, pas dans les jours.";
                if (!g_.playStats.enabled) p.note = "Statistiques désactivées dans les options : les parties jouées depuis ne sont pas comptées.";
                if (rv_.month > 0) p.picture = [this](const Rect& r) { monthCalendar(r); };
                else p.calendar = true;
                break;
            case Card::Levels: {
                p.kicker = "NIVEAUX";
                p.value = rv_.levelsFinished;
                p.caption = forms(rv_.levelsFinished, "niveau terminé", "niveaux terminés");
                const int n = rv_.topLevelRuns;
                // Only the last runs of a level are kept: past them, « at least ».
                const std::string runs = n >= static_cast<int>(playstats::kFinishesKept) ? "terminé au moins " + std::to_string(n) + " fois"
                                                                                         : "terminé " + std::to_string(n) + " fois";
                p.facts.push_back({"TON NIVEAU FÉTICHE", levelName(rv_.topLevel), runs});
                if (const PlanetData* pl = g_.content.planet(rv_.topPlanet)) {
                    const int m = rv_.topPlanetRuns;
                    p.facts.push_back({"PLANÈTE LA PLUS VISITÉE", pl->name, std::to_string(m) + (m > 1 ? " parties terminées" : " partie terminée")});
                    p.picture = [this, pl](const Rect& r) { drawPlanet(*pl, r); };
                }
                break;
            }
            case Card::Records:
                p.kicker = "RECORDS";
                if (rv_.pbBeaten > 0) {
                    p.value = rv_.pbBeaten;
                    p.caption = forms(rv_.pbBeaten, "record personnel battu", "records personnels battus");
                    p.facts.push_back({"NIVEAUX AMÉLIORÉS", count(rv_.pbLevels), {}});
                    if (medals() > 0) p.facts.push_back({"NIVEAUX MÉDAILLÉS", count(medals()), {}});
                } else {
                    p.value = medals();
                    p.caption = forms(medals(), "niveau médaillé", "niveaux médaillés");
                }
                if (rv_.gain > 0.0f) p.facts.push_back({"PLUS BEAU GAIN", levelName(rv_.gainLevel), "−" + statsui::clockTime(rv_.gain)});
                if (medals() > 0) p.picture = [this](const Rect& r) { drawMedals(r); };
                break;
            case Card::Bosses:
                p.kicker = "BOSS";
                p.value = rv_.bossesBeaten;
                p.caption = forms(rv_.bossesBeaten, "boss vaincu", "boss vaincus");
                p.facts.push_back({"VICTOIRES", count(rv_.bossWins), {}});
                if (rv_.toughTries >= 2)
                    p.facts.push_back({"LE PLUS CORIACE", bossName(rv_.toughBoss), "vaincu au bout de " + std::to_string(rv_.toughTries) + " essais"});
                p.picture = [this](const Rect& r) { statsart::drawEnemy(g_, rv_.toughBoss, r, t_, "idle", true); };
                break;
            case Card::Falls:
                p.kicker = "CHUTES ET ESQUIVES";
                p.value = t.dodged;
                p.caption = forms(t.dodged, "attaque esquivée", "attaques esquivées");
                if (t.threats > 0) p.facts.push_back({"TAUX D'ESQUIVE", statsui::pct(static_cast<double>(t.dodged) / t.threats), {}});
                p.facts.push_back({"CHUTES DANS LE VIDE", count(falls()), {}});
                p.facts.push_back({"MORTS", count(t.deaths), {}});
                p.picture = [this](const Rect& r) { statsart::drawSpriteAt(g_, "animations/nova.json", "dash", t_, r, Color::white(), false, true); };
                break;
            case Card::Achievements:
                p.kicker = "SUCCÈS";
                p.value = rv_.achievements;
                p.caption = forms(rv_.achievements, "succès débloqué", "succès débloqués");
                p.facts.push_back({"ÉTOILES GAGNÉES", "+" + count(rv_.stars), {}});
                if (!rv_.firstAchievement.empty())
                    p.facts.push_back({"LE PREMIER", achievementName(rv_.firstAchievement), statsui::dayLong(rv_.firstAchievementDay)});
                if (!rv_.hardestAchievement.empty() && rv_.hardestAchievement != rv_.firstAchievement)
                    if (const AchievementDef* a = g_.achievementCatalog.find(rv_.hardestAchievement))
                        p.facts.push_back({"LE PLUS DIFFICILE", a->name, std::to_string(a->stars) + (a->stars > 1 ? " étoiles" : " étoile")});
                p.picture = [this](const Rect& r) { drawStars(r); };
                break;
            case Card::Companion: {
                const Companion& cp = g_.companion;
                p.kicker = "TON COMPAGNON";
                p.big = cp.displayName();
                p.bigVerbatim = true;  // the player's name for it, or its species' (never translated either)
                p.caption = "Niveau " + std::to_string(cp.level()) + " · " + Companion::stageName(cp.stage());
                p.facts.push_back({"MEILLEURE SÉRIE", std::to_string(cp.bestStreak) + (cp.bestStreak > 1 ? " jours d'affilée" : " jour d'affilée"), {}});
                p.facts.push_back({"LUMEN AU TOTAL", count(cp.xp), {}});
                p.facts.push_back({"ESPÈCE", cp.speciesInfo().kind, {}});
                p.picture = [this](const Rect& r) {
                    CompanionPose pose = companionPose(g_.companion);
                    pose.mood = CompanionMood::Cheer;
                    pose.moodTime = cardT_;
                    drawCompanion(g_.ui.r(), r.center(), std::min(r.w, r.h) * 0.42f, pose, t_);
                };
                break;
            }
            default: break;
        }
        return p;
    }

    // ------------------------------------------------------------------ drawing

    /// The opacity of a piece that appears `delay` seconds into its card.
    void appear(float delay) const { g_.ui.r().setOpacity(calm_ ? 1.0f : ease((cardT_ - delay) / 0.45f)); }

    /// `t` on one line from `pos`, fitted to `room` (smaller down to `least`, then cut with « … »): its height.
    float line(const std::string& t, Vec2 pos, float size, float room, Color c, FontFace f, Align a = Align::Left, bool draw = true,
               float least = 0.6f) {
        UIContext& ui = g_.ui;
        const float fs = ui.fitFont(t, f, size, room, least);
        if (draw) ui.label(ui.elide(t, f, fs, room), pos, fs, c, a, f);
        return lineHeight(ui, f, ui.s(fs));
    }

    void drawSky(float W, float H, Color accent, bool still) {
        HudArt art(g_.app.renderer(), g_.app.resources());
        Renderer& r = g_.ui.r();
        const float t = still ? 0.0f : t_;
        art.gradientV({0.0f, 0.0f, W, H}, Color{4, 6, 18, 255}, Color{14, 10, 36, 255});
        r.drawGlow({W * (0.22f + 0.04f * std::sin(t * 0.13f)), H * 0.32f}, H * 0.75f, accent.withAlpha(30));
        r.drawGlow({W * (0.82f + 0.03f * std::cos(t * 0.11f)), H * 0.78f}, H * 0.6f, Color{190, 150, 255, 24});
        for (const Star& s : stars_) {
            const float x = std::fmod(s.x + t * 0.005f * s.z, 1.0f) * W, y = s.y * H;
            const float tw = still ? 0.8f : 0.55f + 0.45f * std::sin(t * (0.7f + 1.8f * s.z) + s.phase);
            const float size = std::max(1.0f, g_.ui.s(1.0f + 2.4f * s.z));
            art.flat({x - size * 0.5f, y - size * 0.5f, size, size}, 0.0f, Color{226, 236, 255, 255}.withAlphaF((0.2f + 0.8f * s.z) * tw));
            if (s.z > 0.8f) r.drawGlow({x, y}, size * 5.0f, Color{150, 200, 255, 255}.withAlphaF(0.3f * tw));
        }
        if (still) return;
        // A shooting star now and then.
        const float period = 6.5f, k = std::fmod(t_, period) / 0.9f;
        if (k < 1.0f) {
            const uint32_t n = static_cast<uint32_t>(t_ / period);
            const Vec2 a{W * (0.1f + 0.6f * hash01(n)) + k * W * 0.22f, H * (0.06f + 0.3f * hash01(n * 7u + 3u)) + k * H * 0.1f};
            art.line({a.x - W * 0.07f, a.y - H * 0.032f}, a, std::max(1.0f, g_.ui.s(2.0f)), Color{230, 244, 255, 255}.withAlphaF(0.85f * (1.0f - k)));
            r.drawGlow(a, g_.ui.s(14), Color{200, 230, 255, 255}.withAlphaF(0.6f * (1.0f - k)));
        }
    }

    /// One segment per card at the top, the current one filling; the close cross at the right (the mouse's).
    void drawProgress(float W) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const Rect close{W - ui.s(40) - ui.s(52), ui.s(14), ui.s(52), ui.s(52)};
        const int n = static_cast<int>(cards_.size());
        const float x0 = ui.s(60), gap = ui.s(8), h = std::max(2.0f, ui.s(5));
        const float w = (close.x - ui.s(24) - x0 - gap * static_cast<float>(n - 1)) / static_cast<float>(n);
        const Color accent = accentOf(cards_[static_cast<size_t>(at_)]);
        for (int i = 0; i < n; ++i) {
            const Rect seg{x0 + static_cast<float>(i) * (w + gap), close.center().y - h * 0.5f, w, h};
            art.panel(seg, h * 0.5f, Color{255, 255, 255, 40});
            const float fill = i < at_ ? 1.0f : i > at_ ? 0.0f : (calm_ ? 1.0f : ease(cardT_ / 0.6f));
            if (fill > 0.0f) art.panel({seg.x, seg.y, seg.w * fill, seg.h}, h * 0.5f, i == at_ ? accent : Color{226, 236, 245, 200});
        }
        bool over = false;
        if (ui.mouseClick("close", close, &over)) leave();
        const Color c = over ? accent : Color{226, 236, 245, 200};
        art.ring(close.center(), close.w * 0.5f, std::max(1.0f, ui.s(2)), c.withAlphaF(over ? 1.0f : 0.5f));
        const float d = close.w * 0.18f;
        art.line({close.center().x - d, close.center().y - d}, {close.center().x + d, close.center().y + d}, std::max(1.0f, ui.s(3)), c);
        art.line({close.center().x - d, close.center().y + d}, {close.center().x + d, close.center().y - d}, std::max(1.0f, ui.s(3)), c);
    }

    /// The hints at the bottom (each one only when it fits after the others): returns their band.
    Rect drawFooter(bool summary) {
        UIContext& ui = g_.ui;
        const float W = ui.screenW(), H = ui.screenH(), m = ui.s(44), hh = ui.s(28), fy = H - ui.s(30);
        struct Hint {
            Action a;
            const char* text;
        };
        const Hint hints[] = {{Action::MenuLeft, "/"}, {Action::MenuRight, "Cartes"}, {Action::MenuConfirm, summary ? "Valider" : "Suivante"},
                              {Action::MenuBack, "Fermer"}};
        float x = m;
        for (const Hint& h : hints) {
            const float need = Glyphs::measureAction(ui, h.a, hh) + hh * 0.3f + ui.text().measure(h.text, FontFace::Body, hh * 0.62f).x;
            if (x + need > W - m) break;
            x += Glyphs::drawHint(ui, h.a, h.text, {x, fy}, hh) + (h.a == Action::MenuLeft ? ui.s(6) : ui.s(32));
        }
        return {0.0f, fy - hh * 0.5f - ui.s(6), W, H - (fy - hh * 0.5f - ui.s(6))};
    }

    void drawIntro(const Rect& area) {
        UIContext& ui = g_.ui;
        const float cx = area.center().x;
        const Color accent = accentOf(Card::Intro);
        // Nova runs at the bottom, the companion behind her shoulder.
        appear(0.5f);
        const float nh = std::min(ui.s(170), area.h * 0.24f);
        const Rect nova{cx - nh * 0.5f, area.bottom() - nh, nh, nh};
        statsart::drawSpriteAt(g_, "animations/nova.json", "run", t_, nova, Color::white(), false, true);
        if (g_.companion.hatched) {
            CompanionPose pose = companionPose(g_.companion);
            pose.velocity = {ui.s(260), 0.0f};
            pose.lookX = 1.0f;
            drawCompanion(ui.r(), {nova.x - nh * 0.12f, nova.y + nh * 0.18f}, nh * 0.2f, pose, t_);
        }
        // The words, centred above her (measured as they are drawn).
        const float room = area.w;
        const std::string kicker = "TA RÉTROSPECTIVE", title = rv_.month > 0 ? "Ton mois" : "Ton année", outro = "Voici ce que tes parties racontent.";
        const float kh = line(kicker, {}, 26, room, {}, FontFace::Bold, Align::Center, false);
        const float th = line(title, {}, 76, room, {}, FontFace::Title, Align::Center, false);
        // The year counts up to this one as the card opens.
        std::string y = std::to_string(cardT_ < 1.4f && !calm_ ? 2000 + static_cast<int>((rv_.year - 2000) * ease(cardT_ / 1.4f)) : rv_.year);
        if (rv_.month > 0) y = period(), y[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(y[0])));  // « Novembre 2026 »
        const float yf = ui.fitFont(y, FontFace::Title, rv_.month > 0 ? 150 : 230, room, 0.3f), yh = lineHeight(ui, FontFace::Title, ui.s(yf));
        float nameH = 0.0f;
        if (!name_.empty()) {
            i18n::Verbatim theirs;  // a pseudonym
            nameH = ui.s(10) + line(name_, {}, 40, room, {}, FontFace::Bold, Align::Center, false);
        }
        const float lh = line(outro, {}, 30, room, {}, FontFace::Body, Align::Center, false);
        const float total = kh + ui.s(14) + th + yh + nameH + ui.s(18) + lh;
        float top = area.y + std::max(0.0f, (nova.y - ui.s(20) - area.y - total) * 0.5f);
        appear(0.0f);
        top += line(kicker, {cx, top}, 26, room, accent, FontFace::Bold, Align::Center) + ui.s(14);
        appear(0.1f);
        top += line(title, {cx, top}, 76, room, ui.theme().text, FontFace::Title, Align::Center);
        TextStyle st;
        st.face = FontFace::Title;
        st.size = ui.s(yf);
        st.color = Color{255, 236, 170, 255};
        st.align = Align::Center;
        st.glow = ui.s(yf) * 0.18f;
        st.glowColor = Color{255, 205, 110, 70};
        appear(0.2f);
        ui.text().draw(y, {cx, top}, st);
        top += yh;
        if (!name_.empty()) {
            appear(0.6f);
            i18n::Verbatim theirs;
            line(name_, {cx, top + ui.s(10)}, 40, room, ui.theme().text, FontFace::Bold, Align::Center);
        }
        appear(0.8f);
        line(outro, {cx, top + nameH + ui.s(18)}, 30, room, ui.theme().textDim, FontFace::Body, Align::Center);
    }

    /// A card from its Page: the words at the left (centred in height), its picture at the right.
    void drawPage(const Page& p, const Rect& area) {
        UIContext& ui = g_.ui;
        const float colW = p.picture ? area.w * 0.6f : area.w;
        const float calH = p.calendar ? std::min(ui.s(230), area.h * 0.3f) : 0.0f;
        auto pass = [&](float y0, bool draw) {
            const float x = area.x;
            float y = y0;
            if (draw) appear(0.0f);
            y += line(p.kicker, {x, y}, 26, colW, p.accent, FontFace::Bold, Align::Left, draw) + ui.s(6);
            {
                i18n::Verbatim theirs(p.bigVerbatim);  // a name, measured and drawn as it is
                const std::string full = p.value < 0.0 ? p.big : p.hours ? duration(p.value) : count(p.value);
                const float bf = ui.fitFont(full, FontFace::Title, 118, colW, 0.35f);
                if (draw) {
                    appear(0.1f);
                    const float k = calm_ ? 1.0f : ease((cardT_ - 0.15f) / 1.1f);
                    const std::string now = p.value < 0.0 ? p.big : p.hours ? duration(p.value * k) : count(p.value * k);
                    TextStyle st;
                    st.face = FontFace::Title;
                    st.size = ui.s(bf);
                    st.color = ui.theme().text;
                    st.glow = ui.s(bf) * 0.16f;
                    st.glowColor = p.accent.withAlpha(70);
                    ui.text().draw(ui.elide(now, FontFace::Title, bf, colW), {x, y}, st);
                }
                y += lineHeight(ui, FontFace::Title, ui.s(bf));
            }
            if (draw) appear(0.25f);
            y += line(p.caption, {x, y}, 34, colW, ui.theme().text, FontFace::Body, Align::Left, draw);
            if (!p.sub.empty()) y += ui.s(4) + line(p.sub, {x, y + ui.s(4)}, 24, colW, ui.theme().textDim, FontFace::Body, Align::Left, draw);
            if (!p.facts.empty()) {
                y += ui.s(30);
                if (draw) appear(0.45f);
                y += facts(p.facts, {x, y, colW, 0.0f}, p.accent, draw);
            }
            if (!p.note.empty()) {
                y += ui.s(22);
                if (draw) {
                    appear(0.6f);
                    y += ui.labelWrapped(p.note, {x, y}, colW, 23, ui.theme().textDim).y;
                } else {
                    y += ui.text().measureWrapped(p.note, FontFace::Body, ui.s(23), colW).y;
                }
            }
            if (p.calendar) {
                y += ui.s(30);
                if (draw) {
                    appear(0.7f);
                    calendar({x, y, area.w, calH});
                }
                y += calH;
            }
            return y - y0;
        };
        const float h = pass(0.0f, false);
        pass(area.y + std::max(0.0f, (area.h - h) * 0.45f), true);
        if (p.picture) {
            appear(0.3f);
            const float pw = area.w - colW - ui.s(40), side = std::min(pw, area.h * 0.75f);
            const float bob = calm_ ? 0.0f : std::sin(t_ * 1.3f) * ui.s(6);
            p.picture({area.right() - pw * 0.5f - side * 0.5f, area.y + (area.h - side) * 0.5f + bob, side, side});
        }
    }

    /// Up to three numbers side by side in `r` (its width): their height.
    float facts(const std::vector<Fact>& fs, const Rect& r, Color accent, bool draw) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const float gap = ui.s(18), pad = ui.s(16);
        const float n = static_cast<float>(fs.size()), w = (r.w - gap * (n - 1.0f)) / n, room = w - 2.0f * pad - ui.s(4);
        bool detail = false;
        for (const Fact& f : fs) detail = detail || !f.detail.empty();
        const float kh = lineHeight(ui, FontFace::Bold, ui.s(19)), vh = lineHeight(ui, FontFace::Bold, ui.s(36));
        const float dh = detail ? lineHeight(ui, FontFace::Body, ui.s(21)) + ui.s(2) : 0.0f;
        const float h = pad + kh + ui.s(4) + vh + dh + pad;
        if (!draw) return h;
        for (size_t i = 0; i < fs.size(); ++i) {
            const Rect t{r.x + static_cast<float>(i) * (w + gap), r.y, w, h};
            art.panel(t, ui.s(12), Color{20, 28, 56, 200});
            art.panel({t.x, t.y + ui.s(12), ui.s(4), t.h - ui.s(24)}, ui.s(2), accent);
            const float x = t.x + pad + ui.s(4);
            float y = t.y + pad;
            y += line(fs[i].key, {x, y}, 19, room, ui.theme().textDim, FontFace::Bold) + ui.s(4);
            y += line(fs[i].value, {x, y}, 36, room, ui.theme().text, FontFace::Bold);
            if (!fs[i].detail.empty()) line(fs[i].detail, {x, y + ui.s(2)}, 21, room, ui.theme().textDim, FontFace::Body);
        }
        return h;
    }

    /// The year's days, one square each (a column per week), lighter for more time played; its caption under it.
    void calendar(const Rect& r) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const int first = rv_.from, last = daysFromCivil(rv_.year, 12, 31);
        const int lead = ((first % 7) + 7 + 3) % 7;  // Monday first (1970-01-01 was a Thursday)
        const int cols = (lead + last - first) / 7 + 1;
        const float cf = 18.0f, ch = lineHeight(ui, FontFace::Body, ui.s(cf));
        const float gap = std::max(1.0f, ui.s(4));
        const float cell = std::max(2.0f, std::min((r.w - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols), (r.h - ch - ui.s(8) - gap * 6.0f) / 7.0f));
        const PlayStatsData& d = g_.playStats.data();
        double most = 1.0;
        for (const StatsDay& s : d.days)
            if (s.day >= first && s.day <= rv_.to) most = std::max(most, s.c.playSec);
        const Color accent = accentOf(Card::Time);
        const int shown = calm_ ? cols : static_cast<int>(static_cast<float>(cols) * ease((cardT_ - 0.6f) / 1.2f)) + 1;
        for (int day = first; day <= last; ++day) {
            const int i = lead + day - first, col = i / 7;
            if (col >= shown) break;
            const Rect c{r.x + static_cast<float>(col) * (cell + gap), r.y + static_cast<float>(i % 7) * (cell + gap), cell, cell};
            const StatsDay* s = day <= rv_.to ? d.find(day) : nullptr;
            const Color col0 = day > rv_.to ? Color{18, 24, 44, 160} : Color{26, 36, 66, 255};
            const Color fill = s && s->c.played() ? accent.withAlphaF(0.25f + 0.75f * static_cast<float>(s->c.playSec / most)) : col0;
            art.panel(c, std::min(ui.s(3), cell * 0.3f), fill);
        }
        const float y = r.y + 7.0f * cell + 6.0f * gap + ui.s(8);
        line("un carré par jour · plus clair = plus de temps de jeu", {r.x, y}, cf, r.w, ui.theme().textDim, FontFace::Body);
    }

    /// 2.169, a month: its days in a grid of weeks (Monday first), a square each with its number, lighter for more time
    /// played (the days after today dimmed); fitted in the card's picture square.
    void monthCalendar(const Rect& r) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const int first = rv_.from, last = rv_.last, lead = ((first % 7) + 7 + 3) % 7;  // 1970-01-01 was a Thursday
        const int rows = (lead + last - first) / 7 + 1;
        const float gap = std::max(1.0f, ui.s(6)), cell = std::min((r.w - gap * 6.0f) / 7.0f, (r.h - gap * 5.0f) / 6.0f);
        const float x0 = r.center().x - (cell * 7.0f + gap * 6.0f) * 0.5f, y0 = r.center().y - (cell * rows + gap * (rows - 1)) * 0.5f;
        const PlayStatsData& d = g_.playStats.data();
        double most = 1.0;
        for (const StatsDay& s : d.days)
            if (s.day >= first && s.day <= rv_.to) most = std::max(most, s.c.playSec);
        const Color accent = accentOf(Card::Time);
        const int shown = calm_ ? last - first + 1 : static_cast<int>(static_cast<float>(last - first + 1) * ease((cardT_ - 0.4f) / 1.0f));
        for (int day = first; day <= last && day - first < shown; ++day) {
            const int i = lead + day - first;
            const Rect c{x0 + static_cast<float>(i % 7) * (cell + gap), y0 + static_cast<float>(i / 7) * (cell + gap), cell, cell};
            const StatsDay* s = day <= rv_.to ? d.find(day) : nullptr;
            const bool played = s && s->c.played();
            const Color fill = played ? accent.withAlphaF(0.25f + 0.75f * static_cast<float>(s->c.playSec / most))
                                      : day > rv_.to ? Color{18, 24, 44, 160} : Color{26, 36, 66, 255};
            art.panel(c, std::min(ui.s(6), cell * 0.2f), fill);
            i18n::Verbatim number;  // a day's number, centred in its square
            const float size = std::max(8.0f, cell * 0.36f / ui.scale());
            line(std::to_string(day - first + 1), {c.center().x, c.y + (cell - lineHeight(ui, FontFace::Bold, ui.s(size))) * 0.5f}, size, cell * 0.9f,
                 played ? Color{8, 14, 32, 255} : ui.theme().textDim, FontFace::Bold, Align::Center);
        }
    }

    void drawPlanet(const PlanetData& p, const Rect& r) {
        ResourceManager& res = g_.app.resources();
        g_.ui.r().drawGlow(r.center(), r.w * 0.62f, p.color.withAlpha(70));
        if (!p.illustration.empty() && res.exists(p.illustration))
            if (TexturePtr tex = res.texture(p.illustration, false)) {
                g_.ui.r().drawTexture(*tex, nullptr, Rect::fromCenter(r.center(), {r.w * 0.8f, r.w * 0.8f}));
                return;
            }
        HudArt(g_.ui.r(), res).disc(r.center(), r.w * 0.34f, p.color);
    }

    /// The best medal of each level this year: a medal per tier with its count under it.
    void drawMedals(const Rect& r) {
        UIContext& ui = g_.ui;
        std::vector<int> tiers;
        for (int m = 4; m >= 1; --m)
            if (rv_.medals[static_cast<size_t>(m)] > 0) tiers.push_back(m);
        const float n = static_cast<float>(tiers.size()), size = std::min(r.w / std::max(1.0f, n) * 0.7f, r.h * 0.4f);
        const float numH = lineHeight(ui, FontFace::Title, ui.s(44));
        const float y = r.center().y - (size + ui.s(10) + numH) * 0.5f;
        for (size_t i = 0; i < tiers.size(); ++i) {
            const float cx = r.x + r.w * (static_cast<float>(i) + 0.5f) / n;
            const float bob = calm_ ? 0.0f : std::sin(t_ * 2.0f + static_cast<float>(i)) * ui.s(5);
            ui.r().drawGlow({cx, y + size * 0.5f}, size * 0.8f, Color{255, 214, 90, 40});
            ui.icon("ui/icons_medals.png", tiers[i], 32, Rect::fromCenter({cx, y + size * 0.5f + bob}, {size, size}));
            line(count(rv_.medals[static_cast<size_t>(tiers[i])]), {cx, y + size + ui.s(10)}, 44, r.w / n, ui.theme().text, FontFace::Title, Align::Center);
        }
    }

    void drawStars(const Rect& r) {
        HudArt art(g_.app.renderer(), g_.app.resources());
        Renderer& rd = g_.ui.r();
        const Vec2 c = r.center();
        const float spin = calm_ ? 0.0f : t_ * 0.4f;
        rd.drawGlow(c, r.w * 0.5f, Color{255, 205, 110, 60});
        star(art, c, r.w * 0.22f, calm_ ? 0.0f : std::sin(t_) * 0.15f, Color{255, 205, 110, 255});
        const int n = std::min(rv_.stars, 30);  // one per star earned (the number itself is beside it)
        for (int i = 0; i < n; ++i) {
            const float a = spin + static_cast<float>(i) * 6.2832f / static_cast<float>(n);
            star(art, {c.x + std::cos(a) * r.w * 0.4f, c.y + std::sin(a) * r.w * 0.4f}, r.w * 0.035f, spin * 3.0f, Color{255, 205, 110, 170});
        }
    }

    // ------------------------------------------------------------------ the summary

    struct Tile {
        std::string key, value;
        Card card;  // its colour
    };

    /// The tiles of the summary: the main number of each card shown.
    std::vector<Tile> summaryTiles() const {
        auto has = [this](Card c) { return std::find(cards_.begin(), cards_.end(), c) != cards_.end(); };
        std::vector<Tile> out;
        out.push_back({"TEMPS DE JEU", rv_.total.playSec >= 1.0 ? duration(rv_.total.playSec) : std::string("—"), Card::Time});
        out.push_back({"JOURS JOUÉS", count(rv_.daysPlayed), Card::Time});
        if (has(Card::Levels)) out.push_back({"NIVEAUX TERMINÉS", count(rv_.levelsFinished), Card::Levels});
        if (rv_.pbBeaten > 0) out.push_back({"RECORDS BATTUS", count(rv_.pbBeaten), Card::Records});
        else if (has(Card::Records)) out.push_back({"NIVEAUX MÉDAILLÉS", count(medals()), Card::Records});
        if (has(Card::Bosses)) out.push_back({"BOSS VAINCUS", count(rv_.bossesBeaten), Card::Bosses});
        if (has(Card::Falls)) out.push_back({"ATTAQUES ESQUIVÉES", count(rv_.total.dodged), Card::Falls});
        if (has(Card::Achievements)) out.push_back({"SUCCÈS DÉBLOQUÉS", count(rv_.achievements), Card::Achievements});
        if (has(Card::Companion)) out.push_back({"COMPAGNON", "Niveau " + std::to_string(g_.companion.level()), Card::Companion});
        return out;
    }

    /// The title, the player's name and the tiles, centred in `area` with `below` kept under them (the buttons, the
    /// signature of the picture): where the tiles end.
    float drawSummary(const Rect& area, float below, bool image) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const float cx = area.center().x;
        const std::string title = rv_.month > 0 ? "Ton mois · " + period() : "Ton année " + year();
        const float titleH = lineHeight(ui, FontFace::Title, ui.s(ui.fitFont(title, FontFace::Title, 64, area.w, 0.6f)));
        float nameH = 0.0f;
        if (!name_.empty()) {
            i18n::Verbatim theirs;  // a pseudonym
            nameH = ui.s(6) + lineHeight(ui, FontFace::Bold, ui.s(ui.fitFont(name_, FontFace::Bold, 30, area.w, 0.6f)));
        }
        const std::vector<Tile> tiles = summaryTiles();
        const int n = static_cast<int>(tiles.size()), cols = n <= 4 ? n : (n + 1) / 2, rows = (n + cols - 1) / cols;
        const float gap = ui.s(18), head = titleH + nameH + ui.s(26);
        const float w = std::min(ui.s(420), (area.w - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols));
        const float h = std::clamp((area.h - below - head - gap * static_cast<float>(rows - 1)) / static_cast<float>(rows), ui.s(110), ui.s(170));
        const float total = head + h * static_cast<float>(rows) + gap * static_cast<float>(rows - 1) + below;
        float y = area.y + std::max(0.0f, (area.h - total) * 0.5f);
        if (!image) appear(0.0f);
        y += line(title, {cx, y}, 64, area.w, Color{255, 236, 170, 255}, FontFace::Title, Align::Center);
        if (!name_.empty()) {
            i18n::Verbatim theirs;
            line(name_, {cx, y + ui.s(6)}, 30, area.w, ui.theme().text, FontFace::Bold, Align::Center);
        }
        y += nameH + ui.s(26);
        const float pad = ui.s(16), room = w - 2.0f * pad;
        const float kh = lineHeight(ui, FontFace::Bold, ui.s(18));
        // The value as large as the tile allows (a line is about 1.4 times its font).
        const float vf = std::clamp((h - 2.0f * pad - kh - ui.s(6)) / ui.scale() / 1.4f, 20.0f, 54.0f);
        for (int i = 0; i < n; ++i) {
            if (!image) appear(0.15f + 0.06f * static_cast<float>(i));
            const int row = i / cols, inRow = std::min(cols, n - row * cols);
            const float rowX = area.x + (area.w - (w * static_cast<float>(inRow) + gap * static_cast<float>(inRow - 1))) * 0.5f;
            const Rect t{rowX + static_cast<float>(i % cols) * (w + gap), y + static_cast<float>(row) * (h + gap), w, h};
            const Color accent = accentOf(tiles[i].card);
            art.panel(t, ui.s(14), Color{16, 22, 48, 225});
            art.rim(t, ui.s(14), accent.withAlpha(90), std::max(1.0f, ui.s(1.5f)));
            art.panel({t.x + ui.s(14), t.y, t.w - ui.s(28), ui.s(3)}, ui.s(1.5f), accent);
            const float vh = lineHeight(ui, FontFace::Title, ui.s(ui.fitFont(tiles[i].value, FontFace::Title, vf, room, 0.4f)));
            const float ty = t.y + (t.h - kh - ui.s(6) - vh) * 0.5f;
            line(tiles[i].key, {t.center().x, ty}, 18, room, ui.theme().textDim, FontFace::Bold, Align::Center);
            line(tiles[i].value, {t.center().x, ty + kh + ui.s(6)}, vf, room, ui.theme().text, FontFace::Title, Align::Center, true, 0.4f);
        }
        return y + h * static_cast<float>(rows) + gap * static_cast<float>(rows - 1);
    }

    void drawSummaryCard(const Rect& area) {
        UIContext& ui = g_.ui;
        const float bh = ui.s(64), statusH = lineHeight(ui, FontFace::Body, ui.s(20));
        const float end = drawSummary(area, ui.s(28) + bh + ui.s(10) + statusH, false);
        appear(0.5f);
        // « Enregistrer l'image » and « Fermer » side by side under the tiles (their labels fitted by cframe::button).
        const std::string save = saving_.valid() ? "Enregistrement…" : "Enregistrer l'image";
        const float bw = std::min(ui.s(420), (area.w - ui.s(20)) * 0.5f), by = end + ui.s(28);
        const Rect saveR{area.center().x - ui.s(10) - bw, by, bw, bh}, closeR{area.center().x + ui.s(10), by, bw, bh};
        if (focusSave_) {
            ui.setFocus("save");
            focusSave_ = false;
        }
        UIContext::ButtonStyle st;
        st.primary = true;
        st.enabled = !saving_.valid();
        if (cframe::button(ui, "save", saveR, save, st)) shotWanted_ = true;
        if (cframe::button(ui, "done", closeR, "Fermer")) leave();
        if (statusT_ > 0.0f && !status_.empty())
            line(status_, {area.center().x, by + bh + ui.s(10)}, 20, area.w, saved_ ? ui.theme().success : ui.theme().danger, FontFace::Body, Align::Center);
    }

    /// The summary drawn alone (no buttons) at the screen's size, read back here, written by a worker.
    void saveImage() {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        TexturePtr target = r.createTarget(r.width(), r.height(), true);
        SDL_Surface* s = nullptr;
        if (target) {
            r.setTarget(target);
            const float W = ui.screenW(), H = ui.screenH(), mx = ui.s(110);
            drawSky(W, H, accentOf(Card::Summary), true);
            const float signH = lineHeight(ui, FontFace::Bold, ui.s(20));
            const float end = drawSummary({mx, ui.s(60), W - 2.0f * mx, H - ui.s(120)}, ui.s(36) + signH, true);
            i18n::Verbatim name;  // the game's name
            line("COSMIC PLATFORMER", {W * 0.5f, end + ui.s(36)}, 20, W, ui.theme().textDim, FontFace::Bold, Align::Center);
            s = SDL_RenderReadPixels(r.sdl(), nullptr);
            r.setTarget(nullptr);
        }
        if (!s) {
            status_ = "Impossible d'enregistrer l'image.";
            saved_ = false;
            statusT_ = 8.0f;
            return;
        }
        char tag[8];
        std::snprintf(tag, sizeof tag, "-%02d", rv_.month);
        file_ = Paths::userDir() / "Galerie" / (rv_.month > 0 ? "ton_mois_" + year() + tag + ".png" : "ton_annee_" + year() + ".png");
        saving_ = COSMIC_ASYNC([s, file = file_]() -> bool {
            std::error_code ec;
            fs::create_directories(file.parent_path(), ec);
            const bool ok = IMG_SavePNG(s, Paths::toUtf8(file).c_str());
            SDL_DestroySurface(s);
            return ok;
        });
    }

    // ------------------------------------------------------------------ input

    void handleInput(bool summary, bool clickBack, bool clickOn) {
        UIContext& ui = g_.ui;
        const InputManager& in = ui.input();
        if (ui.backPressed()) leave();
        else if (clickOn || in.menuPressed(Action::MenuTabNext) || (!summary && (in.menuPressed(Action::MenuRight) || in.menuPressed(Action::MenuConfirm))))
            go(at_ + 1);
        // On the summary, ← moves between its buttons (UIContext) and leaves it from the first one.
        else if (clickBack || in.menuPressed(Action::MenuTabPrev) || (in.menuPressed(Action::MenuLeft) && (!summary || ui.focused("save"))))
            go(at_ - 1);
        if (!summary) ui.consumeNavigation(true, true);
    }

    void go(int to) {
        to = std::clamp(to, 0, static_cast<int>(cards_.size()) - 1);
        if (to == at_) return;
        dir_ = to > at_ ? 1 : -1;
        at_ = to;
        cardT_ = 0.0f;
        focusSave_ = cards_[static_cast<size_t>(at_)] == Card::Summary;
        g_.uiSound("ui_move");
    }

    void leave() {
        if (leaving_) return;
        leaving_ = true;
        g_.uiSound("ui_back");
        g_.playMusic(g_.menuMusic());
        g_.app.popScene();
    }

    GameServices& g_;
    YearReview rv_;
    std::vector<Card> cards_;
    std::vector<Star> stars_;
    std::string name_;  // the account's pseudonym ("" without one)
    int at_ = 0, dir_ = 1;
    int year_ = 0, month_ = 0;  // the period asked (year 0: reviewYear; month 0: the whole year)
    double prevSec_ = 0.0;      // a month: the time played the month before it
    float t_ = 0.0f, cardT_ = 0.0f;
    bool calm_ = false;  // reduced motion (Paramètres: no screen shake)
    bool focusSave_ = false;
    bool leaving_ = false;
    bool shotWanted_ = false;
    std::future<bool> saving_;
    fs::path file_;
    std::string status_;  // where the picture went, or why it did not
    bool saved_ = false;
    float statusT_ = 0.0f;
};

}  // namespace

std::unique_ptr<Scene> makeYearReview(GameServices& g, int card, int year, int month) {
    return std::make_unique<YearReviewScene>(g, card, year, month);
}

}  // namespace cosmic
