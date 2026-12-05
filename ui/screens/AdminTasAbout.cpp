// ADMINISTRATION › TAS › IA › « À propos »: a window that explains how the TAS's AI works, opened by
// the button at the right of the sub-tabs of « IA ». A list of seven topics at its left, the topic at its right:
// the principle, the front of the testers, judging at the finish, the memory, the advice, what it optimizes (and
// never does), a glossary. What it says is docs/TAS.md's (« L'IA du TAS », « Le front », « Où en est un conseil »,
// « Configurations mémorisées »…): the numbers shown are examples, said to be (« exemple »), except the 0,58 s of
// a real training; nothing live is made up. The diagrams are drawn with the renderer's primitives (rects, lines,
// triangles) and the texts of the screen, measured and scaled to the window: the text is first laid out without
// drawing at the largest size that fits the area (per language), then drawn; nothing over anything.
// Keys: Échap / B / « Fermer » close it; the list of topics has the focus (arrows, LB / RB, click); what is
// under the window does not react while it is open (AdminTas::draw, AdminTas::capturesKeys).

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "engine/core/I18n.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/AdminTas.h"
#include "ui/screens/AdminTasParts.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

const Color kVeil{4, 7, 16, 205};
const Color kWindow{14, 21, 42, 252};
const Color kNavBg{10, 15, 33, 255};
const Color kCard{24, 34, 62, 245};
const Color kLine{39, 50, 92, 255};
const Color kCyan{89, 215, 255, 255};
const Color kGood{91, 227, 143, 255};
const Color kBad{255, 107, 122, 255};
const Color kWarn{255, 195, 92, 255};
const Color kAlarm{255, 138, 76, 255};

}  // namespace

void AdminTas::openAbout(int topic) {
    aboutOpen_ = true;
    aboutFresh_ = true;
    aboutFocus_ = 2;
    setAboutTopic(topic);
}

void AdminTas::drawAbout() {
    UIContext& ui = g_.ui;
    Renderer& R = ui.r();
    const UITheme& th = ui.theme();
    InputManager& input = ui.input();
    // The frame that opened it: the click that did it is not the window's.
    const bool fresh = aboutFresh_;
    aboutFresh_ = false;
    const bool inputWas = ui.inputEnabled;
    if (fresh) ui.inputEnabled = false;
    // What is under the veil is not placed: only the window's texts and buttons count (the fit tests).
    layout_.texts.clear();
    layout_.buttons.clear();
    layout_.aboutTopics.clear();
    layout_.aboutDiagram = Rect{};
    layout_.aboutShapes = 0;

    const Rect screen{0.0f, 0.0f, ui.screenW(), ui.screenH()};
    R.fillRect(screen, kVeil);
    const float W = std::min(ui.screenW() - ui.s(96), ui.s(1320)), H = std::min(ui.screenH() - ui.s(80), ui.s(800));
    const Rect box{(ui.screenW() - W) * 0.5f, (ui.screenH() - H) * 0.5f, W, H};
    layout_.about = box;
    R.fillRoundedRect(box, ui.s(12), kWindow);
    R.drawRoundedRect(box, ui.s(12), th.accent.withAlpha(150), std::max(1.0f, ui.s(1.5f)));

    // Header: the title and « Fermer ».
    const float hh = ui.s(40), headY = box.y + ui.s(12);
    const std::string closeLabel = "Fermer";
    const float closeW = ui.text().measure(closeLabel, FontFace::Bold, ui.s(15)).x + ui.s(34);
    const Rect closeR{box.right() - ui.s(20) - closeW, headY, closeW, hh};
    layout_.aboutClose = closeR;
    text("À propos de l'IA du TAS", {box.x + ui.s(24), headY, std::max(0.0f, closeR.x - box.x - ui.s(48)), hh}, 22, th.text, FontFace::Bold);
    const bool closeClicked = button("about_close", closeR, closeLabel, true);
    const float sepY = headY + hh + ui.s(12);
    R.drawLine({box.x + ui.s(1), sepY}, {box.right() - ui.s(1), sepY}, kLine, 1.0f);

    // The topics.
    static const char* const kNames[kAboutTopics] = {"Le principe",      "Le front des essayeurs", "Juger à l'arrivée", "La mémoire",
                                                     "Tes conseils", "Ce qu'elle optimise", "Mots à connaître"};
    const float navW = std::clamp(box.w * 0.24f, ui.s(220), ui.s(310));
    const Rect nav{box.x, sepY, navW, box.bottom() - sepY};
    layout_.aboutNav = nav;
    R.fillRect({nav.x + ui.s(1), nav.y + ui.s(1), nav.w, nav.h - ui.s(1.5f)}, kNavBg);
    R.drawLine({nav.right(), nav.y}, {nav.right(), nav.bottom()}, kLine, 1.0f);
    if (ui.acceptsInput()) {
        int t = aboutTopic_;
        if (input.menuPressed(Action::MenuTabPrev)) t = (t + kAboutTopics - 1) % kAboutTopics;
        if (input.menuPressed(Action::MenuTabNext)) t = (t + 1) % kAboutTopics;
        if (t != aboutTopic_) {
            aboutTopic_ = t;
            ui.setFocus("about_t" + std::to_string(t));
        } else if (aboutFocus_ > 0) {
            --aboutFocus_;
            ui.setFocus("about_t" + std::to_string(aboutTopic_));
        }
    }
    float iy = nav.y + ui.s(14);
    const float ih = ui.s(46), ig = ui.s(5);
    for (int i = 0; i < kAboutTopics; ++i) {
        const Rect ir{nav.x + ui.s(10), iy, nav.w - ui.s(20), ih};
        iy += ih + ig;
        const std::string id = "about_t" + std::to_string(i);
        bool hover = false;
        const bool hit = ui.hotspot(id, ir, &hover);
        const bool focusNow = ui.acceptsInput() && ui.focused(id) && !ui.usingPointer();
        if (hit || focusNow) aboutTopic_ = i;
        const bool on = i == aboutTopic_;
        R.fillRoundedRect(ir, ui.s(7), on ? Color{28, 52, 96, 250} : hover ? Color{22, 34, 64, 240} : Color{16, 22, 44, 235});
        R.drawRoundedRect(ir, ui.s(7), focusNow ? th.text : on ? Color{70, 130, 190, 255} : kLine, focusNow ? 2.0f : 1.0f);
        if (on) R.fillRect({ir.x + ui.s(1), ir.y + ui.s(8), ui.s(3), ir.h - ui.s(16)}, kCyan);
        text(std::to_string(i + 1), {ir.x + ui.s(10), ir.y, ui.s(22), ir.h}, 15, on ? kCyan : th.textDim, FontFace::Bold, Align::Center);
        text(kNames[i], {ir.x + ui.s(38), ir.y, std::max(0.0f, ir.w - ui.s(46)), ir.h}, 15, on ? th.text : th.textDim, FontFace::Bold);
        layout_.buttons.push_back(ir);
        layout_.aboutTopics.push_back(ir);
    }
    layout_.aboutTopic = aboutTopic_;

    // The topic: its text at the largest size that fits (found once per size of the area and language).
    const float bx = nav.right() + ui.s(26), by = nav.y + ui.s(18);
    const Rect body{bx, by, box.right() - ui.s(26) - bx, box.bottom() - ui.s(18) - by};
    layout_.aboutBody = body;
    const std::string key = std::to_string(aboutTopic_) + ":" + std::to_string(static_cast<int>(body.w)) + "x" + std::to_string(static_cast<int>(body.h)) + ":" +
                            i18n::code(i18n::language());
    float fs = 10.0f;
    if (auto it = aboutFit_.find(key); it != aboutFit_.end()) {
        fs = it->second;
    } else {
        for (float c : {17.0f, 16.0f, 15.0f, 14.0f, 13.0f, 12.0f, 11.0f, 10.0f}) {
            fs = c;
            if (drawAboutTopic(aboutTopic_, body, c, false) <= body.h) break;
        }
        aboutFit_[key] = fs;
    }
    layout_.aboutFont = fs;
    drawAboutTopic(aboutTopic_, body, fs, true);

    ui.inputEnabled = inputWas;
    if (closeClicked || (ui.acceptsInput() && ui.backPressed())) closeAbout();
}

// What the topic says and draws, in `r`, at text size `fs`; `draw` false: nothing drawn, only measured. Returns the
// height used from the top of `r` (the topic fits when it is no more than r.h).
float AdminTas::drawAboutTopic(int topic, const Rect& r, float fs, bool draw) {
    UIContext& ui = g_.ui;
    Renderer& R = ui.r();
    const UITheme& th = ui.theme();
    const Color ink = th.text, dim = th.textDim;
    const float g = ui.s(8);
    auto lineH = [&](float size) { return ui.s(size + 5.0f); };
    // The height of a paragraph wrapped to `w` (translated first), and the paragraph drawn.
    auto H = [&](const std::string& t, float w, float size, FontFace face = FontFace::Body) {
        return lineH(size) * static_cast<float>(raidui::wrap(ui, t, face, size, w, 60).size());
    };
    auto P = [&](const std::string& t, float x, float y, float w, float size, Color c, FontFace face = FontFace::Body, Align a = Align::Left) {
        const auto lines = raidui::wrap(ui, t, face, size, w, 60);
        const float lh = lineH(size);
        if (draw)
            for (size_t i = 0; i < lines.size(); ++i) text(lines[i], {x, y + lh * static_cast<float>(i), w, lh}, size, c, face, a, true);
        return lh * static_cast<float>(lines.size());
    };
    auto T = [&](const std::string& t, const Rect& b, float size, Color c, FontFace face = FontFace::Body, Align a = Align::Center) {
        if (draw) text(t, b, size, c, face, a);
    };
    auto shape = [&] { ++layout_.aboutShapes; };
    auto fillBox = [&](const Rect& b, Color c, float rad = 7.0f) {
        if (!draw) return;
        R.fillRoundedRect(b, ui.s(rad), c);
        shape();
    };
    auto edge = [&](const Rect& b, Color c, float w = 1.0f, float rad = 7.0f) {
        if (!draw) return;
        R.drawRoundedRect(b, ui.s(rad), c, std::max(1.0f, ui.s(w)));
        shape();
    };
    auto line = [&](Vec2 a, Vec2 b, Color c, float w = 1.5f) {
        if (!draw) return;
        R.drawLine(a, b, c, std::max(1.0f, ui.s(w)));
        shape();
    };
    auto arrow = [&](Vec2 a, Vec2 b, Color c) {
        if (!draw) return;
        const float len = std::max(1.0f, std::hypot(b.x - a.x, b.y - a.y));
        const Vec2 d{(b.x - a.x) / len, (b.y - a.y) / len}, p{-d.y, d.x};
        const float hs = ui.s(9);
        R.drawLine(a, {b.x - d.x * hs * 0.6f, b.y - d.y * hs * 0.6f}, c, std::max(1.0f, ui.s(2.0f)));
        R.fillTriangle(b, {b.x - d.x * hs + p.x * hs * 0.55f, b.y - d.y * hs + p.y * hs * 0.55f}, {b.x - d.x * hs - p.x * hs * 0.55f, b.y - d.y * hs - p.y * hs * 0.55f}, c);
        shape();
    };
    auto dot = [&](Vec2 c, float rad, Color col) {
        if (!draw) return;
        R.fillCircle(c, ui.s(rad), col);
        shape();
    };
    // Title of the topic.
    float y = r.y;
    auto title = [&](const std::string& t) { y += P(t, r.x, y, r.w, fs + 6.0f, ink, FontFace::Bold) + ui.s(10); };
    auto para = [&](const std::string& t, Color c = Color::transparent()) { y += P(t, r.x, y, r.w, fs, c.a == 0 ? ink : c) + g; };
    auto begin = [&] {
        if (draw) layout_.aboutDiagram = Rect{};
    };
    begin();

    switch (topic) {
        // ---------------------------------------------------------------- 1. Le principe
        case 0: {
            title("Le jeu est rejoué à l'identique, image par image");
            para("La partie tourne à 120 images par seconde et donne toujours le même résultat pour les mêmes touches. L'IA essaie donc des millions de suites de touches dans la vraie simulation, et garde seulement ce qui va plus vite.");
            para("Une course n'est jamais estimée : avant d'être écrite, elle est rejouée en entier, comme un replay. Aucun modèle de langage, aucun service en ligne : tout tourne sur cet ordinateur.");
            // 2.113: the two phases of a training (the line under the tabs says which one runs).
            para("Deux phases. Sans course encore, le faisceau cherche une première course complète, section par section : on le voit avancer d'onglet en onglet, ses essais comptés dans chaque section. Dès qu'une course est vérifiée, les tours l'améliorent une section à la fois.");
            y += ui.s(10);
            const float top = y;
            const float arrowW = ui.s(46);
            const float bw = (r.w - 3.0f * arrowW) / 4.0f, bh = ui.s(58);
            struct Stage {
                const char* name;
                const char* sub;
                Color c;
            };
            const Stage stages[4] = {{"Essayeurs", "un par cœur du processeur : chacun essaie des suites de touches", kCyan},
                                     {"Candidates", "la course en tête, même partielle, pas encore vérifiée", kWarn},
                                     {"Vérification", "rejouée en entier, au temps annoncé, sans mur traversé", kGood},
                                     {"TAS", "écrite seulement si elle est vérifiée et plus rapide", Color{180, 140, 255, 255}}};
            float subH = 0.0f;
            for (const Stage& s : stages) subH = std::max(subH, H(s.sub, bw, fs - 1.5f));
            for (int i = 0; i < 4; ++i) {
                const Rect b{r.x + static_cast<float>(i) * (bw + arrowW), top, bw, bh};
                fillBox(b, Color{27, 37, 71, 255}, 9);
                edge(b, stages[i].c, 2.0f, 9);
                T(stages[i].name, {b.x + ui.s(8), b.y, b.w - ui.s(16), b.h}, fs + 3.0f, ink, FontFace::Bold);
                P(stages[i].sub, b.x, b.bottom() + g, bw, fs - 1.5f, dim, FontFace::Body, Align::Center);
                if (i < 3) arrow({b.right() + ui.s(8), b.center().y}, {b.right() + arrowW - ui.s(8), b.center().y}, dim);
            }
            y = top + bh + g + subH + ui.s(14);
            y += P("Rien n'est écrit sans la vérification.", r.x, y, r.w, fs + 1.0f, kGood, FontFace::Bold, Align::Center);
            if (draw) layout_.aboutDiagram = Rect{r.x, top, r.w, y - top};
            break;
        }
        // ---------------------------------------------------------------- 2. Le front des essayeurs
        case 1: {
            title("Tous les essayeurs travaillent au même endroit");
            para("Le niveau est découpé en sections entre les points de contrôle. Un entraînement met tous les essayeurs sur la même section : le front, la première qui peut encore gagner du temps. Ce qu'ils trouvent est jugé à l'arrivée, puis adopté aussitôt ; le reste du niveau suit la meilleure course.");
            para("Un tour qui gagne garde le front sur sa section (trois tours de suite au plus) ; un tour sans gain le fait avancer d'une section ; après la dernière, une nouvelle passe repart du début, plus profonde.");
            para("Exceptions : quand la meilleure course attend devant un mécanisme (un récepteur, un levier), un tour va d'abord sur cette section, la touche essayée plus tôt ; de même quand un combat planifié vide une de ses arènes plus vite qu'elle.");
            y += ui.s(6);
            const float top = y;
            y += P("Exemple : un niveau de 7 sections", r.x, y, r.w, fs - 1.0f, dim, FontFace::Bold) + ui.s(6);
            const int n = 7, front = 2;
            const float sg = ui.s(6), bw = (r.w - sg * (n - 1)) / n, bh = ui.s(48), markH = ui.s(24);
            // The marker over the front.
            const float fx = r.x + front * (bw + sg) + bw * 0.5f;
            const float mw = std::min(bw * 3.4f, r.w);
            const Rect mark{std::clamp(fx - mw * 0.5f, r.x, r.right() - mw), y, mw, markH - ui.s(6)};
            T("front : tous les essayeurs ici", mark, fs - 1.0f, kCyan, FontFace::Bold);
            if (draw) {
                R.fillTriangle({fx - ui.s(7), y + markH - ui.s(4)}, {fx + ui.s(7), y + markH - ui.s(4)}, {fx, y + markH + ui.s(4)}, kCyan);
                shape();
            }
            y += markH + ui.s(6);
            for (int k = 0; k < n; ++k) {
                const Rect b{r.x + k * (bw + sg), y, bw, bh};
                const bool isFront = k == front, done = k < front;
                fillBox(b, isFront ? Color{28, 60, 96, 255} : done ? Color{26, 56, 50, 255} : Color{22, 30, 58, 255}, 6);
                edge(b, isFront ? kCyan : done ? kGood.withAlpha(170) : kLine, isFront ? 2.5f : 1.0f, 6);
                T(tasmap::sectionTabName(k, n - 1), {b.x + ui.s(4), b.y, b.w - ui.s(8), b.h}, fs - 1.0f, isFront ? ink : done ? kGood : dim, FontFace::Bold);
            }
            const float yb = y + bh;
            y = yb + ui.s(22);
            // The new pass: from the last section back to the first.
            const float xl = r.x + (n - 1) * (bw + sg) + bw * 0.5f, xf = r.x + bw * 0.5f;
            line({xl, yb + ui.s(2)}, {xl, y}, dim, 1.8f);
            line({xl, y}, {xf, y}, dim, 1.8f);
            arrow({xf, y}, {xf, yb + ui.s(3)}, dim);
            y += ui.s(6);
            y += P("puis une nouvelle passe, plus profonde", r.x + ui.s(60), y, r.w - ui.s(120), fs - 1.0f, dim, FontFace::Body, Align::Center) + ui.s(10);
            // The legend, side by side while it fits.
            struct Key {
                const char* label;
                Color fill, edgeC;
            };
            const Key keys[3] = {{"déjà cherchée dans cette passe", Color{26, 56, 50, 255}, kGood.withAlpha(170)},
                                 {"front : cherchée par tous", Color{28, 60, 96, 255}, kCyan},
                                 {"pas encore cherchée dans cette passe", Color{22, 30, 58, 255}, kLine}};
            float lx = r.x, ly = y;
            const float sw = ui.s(14), lh = lineH(fs - 1.0f);
            for (const Key& kk : keys) {
                const float tw = ui.text().measure(kk.label, FontFace::Body, ui.s(fs - 1.0f)).x + ui.s(6);
                if (lx > r.x && lx + sw + g + tw > r.right()) lx = r.x, ly += lh + ui.s(4);
                const Rect sr{lx, ly + (lh - sw) * 0.5f, sw, sw};
                fillBox(sr, kk.fill, 3);
                edge(sr, kk.edgeC, 1.5f, 3);
                T(kk.label, {sr.right() + g, ly, tw, lh}, fs - 1.0f, dim, FontFace::Body, Align::Left);
                lx += sw + g + tw + ui.s(22);
            }
            y = ly + lh;
            if (draw) layout_.aboutDiagram = Rect{r.x, top, r.w, y - top};
            break;
        }
        // ---------------------------------------------------------------- 3. Juger à l'arrivée
        case 2: {
            title("Un gain ne compte que s'il tient jusqu'à l'arrivée");
            para("Arriver plus tôt à une plateforme mobile ne sert à rien si on l'attend plus longtemps : l'avance est absorbée. L'IA juge donc chaque essai sur l'arrivée du niveau, jamais sur le temps de la section seule.");
            para("Une avance qui ne tient pas jusqu'au bout n'est pas perdue pour autant : une branche la porte, section après section, jusqu'à l'arrivée.");
            const std::string note = "Cas réel d'un entraînement : 0,58 s d'avance à la section 3, entièrement perdues à attendre la plateforme. Le tracé est un schéma ; les 0,58 s sont mesurés.";
            const float noteH = H(note, r.w, fs - 0.5f);
            const float minC = ui.s(230), maxC = ui.s(360);
            const float chartH = draw ? std::clamp(r.bottom() - y - noteH - g, minC, maxC) : minC;
            const Rect c{r.x, y, r.w, chartH};
            const float lm = ui.s(64), rm = ui.s(64), tm = ui.s(28), bm = ui.s(30);
            const Rect plot{c.x + lm, c.y + tm, c.w - lm - rm, c.h - tm - bm};
            fillBox(c, kCard, 8);
            edge(c, kLine, 1.0f, 8);
            const float half = plot.h * 0.5f - ui.s(4), zeroY = plot.y + plot.h * 0.5f;
            auto X = [&](float k) { return plot.x + plot.w * k / 7.0f; };
            auto Y = [&](float v) { return zeroY - v * half; };  // v in seconds, ±1 s on the axis
            // The axes: +1 s, 0, −1 s; the points of control.
            const struct {
                float v;
                const char* label;
            } ticks[3] = {{1.0f, "+1 s"}, {0.0f, "0"}, {-1.0f, "−1 s"}};
            for (const auto& t : ticks) {
                line({plot.x, Y(t.v)}, {plot.right(), Y(t.v)}, t.v == 0.0f ? dim : kLine, t.v == 0.0f ? 1.5f : 1.0f);
                T(t.label, {c.x + ui.s(6), Y(t.v) - ui.s(9), lm - ui.s(12), ui.s(18)}, fs - 2.0f, dim, FontFace::Body, Align::Right);
            }
            const float lw = plot.w / 7.0f - ui.s(6);
            for (int k = 0; k <= 7; ++k) {
                line({X(static_cast<float>(k)), plot.bottom() - ui.s(4)}, {X(static_cast<float>(k)), plot.bottom() + ui.s(4)}, dim, 1.0f);
                const std::string name = k == 0 ? "DÉPART" : k == 7 ? "ARRIVÉE" : "CP" + std::to_string(k);
                T(name, {X(static_cast<float>(k)) - lw * 0.5f, plot.bottom() + ui.s(6), lw, ui.s(18)}, fs - 2.5f, dim, FontFace::Body);
            }
            // The platform: where the lead is lost, waiting.
            const float p0 = X(3.3f), p1 = X(3.7f);
            if (draw) {
                R.fillRect({p0, plot.y, p1 - p0, plot.h}, kWarn.withAlpha(40));
                shape();
            }
            T("plateforme", {(p0 + p1) * 0.5f - ui.s(70), c.y + ui.s(3), ui.s(140), ui.s(20)}, fs - 1.5f, kWarn, FontFace::Bold);
            // The lead on the TAS along the level: gained, held, then absorbed.
            const float lead[4] = {0.0f, 0.14f, 0.38f, 0.58f};
            for (int k = 0; k < 3; ++k) line({X(static_cast<float>(k)), Y(lead[k])}, {X(static_cast<float>(k + 1)), Y(lead[k + 1])}, kGood, 3.0f);
            line({X(3.0f), Y(0.58f)}, {p0, Y(0.58f)}, kGood, 3.0f);
            line({p0, Y(0.58f)}, {p1, Y(0.0f)}, kBad, 3.0f);
            line({p1, Y(0.0f)}, {plot.right(), Y(0.0f)}, kBad.withAlpha(150), 3.0f);
            dot({X(3.0f), Y(0.58f)}, 5.0f, kGood);
            T("+0,58 s", {X(3.0f) - ui.s(42), Y(0.58f) - ui.s(26), ui.s(84), ui.s(20)}, fs - 0.5f, kGood, FontFace::Bold);
            T("avance gagnée sur le TAS", {plot.x + ui.s(8), plot.y + ui.s(2), std::max(0.0f, X(3.0f) - plot.x - ui.s(126)), ui.s(20)}, fs - 1.5f, kGood, FontFace::Body, Align::Left);
            T("absorbée : 0 s d'avance à l'arrivée", {p1 + ui.s(14), Y(0.0f) - ui.s(28), std::max(0.0f, plot.right() - p1 - ui.s(22)), ui.s(20)}, fs - 1.5f, kBad, FontFace::Body, Align::Left);
            if (draw) layout_.aboutDiagram = c;
            y = c.bottom() + g;
            y += P(note, r.x, y, r.w, fs - 0.5f, kWarn);
            break;
        }
        // ---------------------------------------------------------------- 4. La mémoire
        case 3: {
            title("Elle se souvient de ce qui marche");
            const float colGap = ui.s(28);
            const float lw = (r.w - colGap) * 0.55f, rw = r.w - colGap - lw;
            const float top = y;
            // Left: what a configuration is, and its two marks.
            float ly = top;
            ly += P("Chaque passage résolu qui fait gagner au moins 6 images devient une configuration mémorisée : la situation (sol devant Nova, vitesse, au sol ou en l'air, sauts et énergie restants, pouvoirs prêts) et les touches qui l'ont résolue. La mémoire sert dans tous les niveaux ; elle garde 4 000 configurations au plus.", r.x, ly, lw, fs, ink) + g;
            const std::string bullets[4] = {"Retrouvée plus tard, elle est rejouée aussitôt au lieu de refaire des milliers d'essais ; si elle ne rejoint pas la course à cet endroit, la recherche complète reprend.",
                                            "« améliorable » : une meilleure manœuvre existe maintenant. Les courses qui utilisent l'ancienne restent valides, mais peuvent aller plus vite.",
                                            "« essayée 3 fois sans gain » : après trois entraînements sans course plus rapide vérifiée, l'IA ne l'applique plus à cet endroit. « Réessayer » la relance.",
                                            "Chaque configuration se rejoue pour de vrai, sur la vraie carte, avec le replay de la course où elle a été apprise."};
            for (const std::string& b : bullets) {
                dot({r.x + ui.s(5), ly + lineH(fs) * 0.5f}, 3.0f, kCyan);
                ly += P(b, r.x + ui.s(18), ly, lw - ui.s(18), fs, ink) + ui.s(6);
            }
            // Right: a configuration drawn as an example.
            const float rx = r.x + lw + colGap, pad = ui.s(14), inW = rw - 2.0f * pad;
            const std::string l1 = "situation : au sol, 180 px/s, double saut prêt";
            const std::string l2 = "manœuvre : saut tenu 9 images, puis double saut tenu 12 images";
            const std::string l3 = "avance : 0,071 s";
            const float pic = ui.s(120), pg = ui.s(10);
            const float hTitle = lineH(fs), h1 = H(l1, inW, fs - 1.0f), h2 = H(l2, inW, fs - 1.0f), h3 = H(l3, inW, fs - 1.0f);
            // The marks, side by side while they fit.
            const std::string marks[2] = {"améliorable", "essayée 3 fois sans gain"};
            const float ph = ui.s(fs + 8.0f);
            float mw[2];
            for (int i = 0; i < 2; ++i) mw[i] = ui.text().measure(marks[i], FontFace::Bold, ui.s(fs - 1.5f)).x + ui.s(18);
            const bool sameRow = mw[0] + g + mw[1] <= inW;
            const float hMarks = sameRow ? ph : 2.0f * ph + ui.s(6);
            const float cardH = pad + hTitle + pg + pic + pg + h1 + h2 + h3 + pg + hMarks + pad;
            const Rect card{rx, top, rw, cardH};
            fillBox(card, kCard, 9);
            edge(card, kLine, 1.0f, 9);
            float cy = card.y + pad;
            T("Une configuration (exemple)", {card.x + pad, cy, inW, hTitle}, fs, ink, FontFace::Bold, Align::Left);
            cy += hTitle + pg;
            // The ground, a ledge and the maneuver: a jump held, then a double jump onto the ledge.
            const Rect pr{card.x + pad, cy, inW, pic};
            if (draw) {
                R.fillRoundedRect(pr, ui.s(6), Color{12, 18, 38, 255});
                shape();
                const float gy = pr.bottom() - ui.s(16);
                R.fillRect({pr.x, gy, pr.w * 0.6f, pr.bottom() - gy}, Color{56, 72, 120, 255});
                R.fillRect({pr.x + pr.w * 0.66f, gy - pr.h * 0.34f, pr.w * 0.34f, pr.bottom() - gy + pr.h * 0.34f}, Color{56, 72, 120, 255});
                shape();
                shape();
                auto up = [&](float fx, float h) { return Vec2{pr.x + pr.w * fx, gy - h * pr.h}; };
                auto arc = [&](float x0, float y0, float x1, float y1, float apex, Color col) {
                    Vec2 prev = up(x0, y0);
                    for (int i = 1; i <= 24; ++i) {
                        const float t = static_cast<float>(i) / 24.0f;
                        const Vec2 q = up(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t + 4.0f * apex * t * (1.0f - t));
                        R.drawLine(prev, q, col, std::max(1.0f, ui.s(2.5f)));
                        prev = q;
                    }
                    shape();
                };
                arc(0.10f, 0.0f, 0.42f, 0.26f, 0.42f, kCyan);
                arc(0.42f, 0.26f, 0.74f, 0.34f, 0.48f, kWarn);
                R.fillCircle(up(0.10f, 0.0f), ui.s(4.5f), kCyan);
                R.fillCircle(up(0.42f, 0.26f), ui.s(4.5f), kWarn);
                R.fillCircle(up(0.74f, 0.34f), ui.s(4.5f), kGood);
                shape();
            }
            cy += pic + pg;
            cy += P(l1, card.x + pad, cy, inW, fs - 1.0f, ink);
            cy += P(l2, card.x + pad, cy, inW, fs - 1.0f, ink);
            cy += P(l3, card.x + pad, cy, inW, fs - 1.0f, kGood) + pg;
            float mx = card.x + pad, my = cy;
            for (int i = 0; i < 2; ++i) {
                if (!sameRow && i == 1) mx = card.x + pad, my += ph + ui.s(6);
                const Rect pill{mx, my, mw[i], ph};
                const Color pc = i == 0 ? kAlarm : dim;
                fillBox(pill, pc.withAlpha(36), ph * 0.5f);
                edge(pill, pc.withAlpha(190), 1.0f, ph * 0.5f);
                T(marks[i], {pill.x + ui.s(6), pill.y, pill.w - ui.s(12), pill.h}, fs - 1.5f, pc, FontFace::Bold);
                mx += mw[i] + g;
            }
            if (draw) layout_.aboutDiagram = card;
            y = std::max(ly, top + cardH);
            break;
        }
        // ---------------------------------------------------------------- 5. Tes conseils
        case 4: {
            title("Tu peux lui donner des conseils");
            para("Encadre une zone de la carte (touche E, ou X à la manette) ou clique un ennemi, puis écris ce que l'IA doit essayer, en français ou en anglais : « double saut maintenu longtemps », « tue le volant de gauche en premier », « glissade plus tôt ».");
            para("L'IA du TAS n'est pas un modèle de langage : elle reconnaît le vocabulaire du TAS et montre ce qu'elle a compris en étiquettes. Les mots qu'elle ne comprend pas sont en orange, et ne sont pas envoyés.");
            para("Un essayeur teste ton conseil en priorité, sur un cœur à lui. Une course plus rapide trouvée ainsi passe par la même vérification que toutes les autres. Tu suis son état en direct :");
            const float top = y;
            y += P("Exemple de suivi (les chiffres sont un exemple)", r.x, y, r.w, fs - 1.0f, dim, FontFace::Bold) + ui.s(8);
            const float arrowW = ui.s(44), pad = ui.s(10);
            const float w1 = (r.w - 2.0f * arrowW) * 0.22f, w2 = (r.w - 2.0f * arrowW) * 0.40f, w3 = r.w - 2.0f * arrowW - w1 - w2;
            const std::string s1 = "reçu par l'IA", s2 = "en cours : 1 essayeur, 12 345 essais, meilleur −0,050 s";
            const std::string s3a = "terminé : gain de 0,025 s", s3b = "terminé : aucun gain (raison)";
            const float fz = fs - 0.5f;
            const float h1 = H(s1, w1 - 2.0f * pad, fz, FontFace::Bold) + 2.0f * pad, h2 = H(s2, w2 - 2.0f * pad, fz, FontFace::Bold) + 2.0f * pad;
            const float h3a = H(s3a, w3 - 2.0f * pad, fz, FontFace::Bold) + 2.0f * pad, h3b = H(s3b, w3 - 2.0f * pad, fz, FontFace::Bold) + 2.0f * pad;
            const float stackH = h3a + ui.s(10) + h3b, rowH = std::max({h1, h2, stackH});
            auto stage = [&](const Rect& b, const std::string& s, Color c) {
                fillBox(b, c.withAlpha(34), 9);
                edge(b, c, 1.5f, 9);
                P(s, b.x + pad, b.y + (b.h - H(s, b.w - 2.0f * pad, fz, FontFace::Bold)) * 0.5f, b.w - 2.0f * pad, fz, c, FontFace::Bold, Align::Center);
            };
            const Rect b1{r.x, y + (rowH - h1) * 0.5f, w1, h1}, b2{b1.right() + arrowW, y + (rowH - h2) * 0.5f, w2, h2};
            const float x3 = b2.right() + arrowW;
            const Rect b3a{x3, y + (rowH - stackH) * 0.5f, w3, h3a}, b3b{x3, b3a.bottom() + ui.s(10), w3, h3b};
            stage(b1, s1, kCyan);
            stage(b2, s2, kWarn);
            stage(b3a, s3a, kGood);
            stage(b3b, s3b, kAlarm);
            arrow({b1.right() + ui.s(6), b1.center().y}, {b2.x - ui.s(6), b2.center().y}, dim);
            const float fx = b2.right() + arrowW * 0.5f;
            line({b2.right() + ui.s(6), b2.center().y}, {fx, b2.center().y}, dim, 2.0f);
            line({fx, b3a.center().y}, {fx, b3b.center().y}, dim, 2.0f);
            arrow({fx, b3a.center().y}, {x3 - ui.s(6), b3a.center().y}, dim);
            arrow({fx, b3b.center().y}, {x3 - ui.s(6), b3b.center().y}, dim);
            y += rowH + ui.s(14);
            para("« Concentrer les essayeurs ici », dans l'onglet d'une section, y envoie le front tout de suite.");
            if (draw) layout_.aboutDiagram = Rect{r.x, top, r.w, y - top};
            break;
        }
        // ---------------------------------------------------------------- 6. Ce qu'elle optimise
        case 5: {
            title("Ce qu'elle optimise, et ce qu'elle ne fait jamais");
            const float colGap = ui.s(30), cw = (r.w - colGap) * 0.5f;
            const std::string doList[6] = {"Le moment de chaque saut, à l'image près, et le temps pendant lequel il est tenu.",
                                           "Le double saut : quand, et tenu combien de temps.",
                                           "La glissade, la chute rapide, le lâcher d'une plateforme.",
                                           "Les pouvoirs prêts (dash, onde, impulsion…) : quand, dans quelle direction, tenus combien de temps.",
                                           "L'ordre des ennemis d'une arène, quand tu le lui conseilles.",
                                           "Chaque section l'une après l'autre en commençant par le front, jusqu'à l'arrivée."};
            const std::string neverList[5] = {"Traverser un mur : une course qui touche un solide est refusée, rien n'est écrit.",
                                              "Changer les règles du jeu : elle ne joue que des touches, comme un joueur.",
                                              "Garder une mort, ou une course qui ne finit pas la catégorie.",
                                              "Écrire une course non vérifiée : elle est rejouée en entier avant.",
                                              "Annoncer un gain qui n'a pas été mesuré : un conseil ne compte que sa propre course vérifiée."};
            const float top = y;
            auto head = [&](float x, const std::string& t, Color c) {
                const Rect hb{x, top, cw, lineH(fs + 2.0f)};
                T(t, hb, fs + 2.0f, c, FontFace::Bold, Align::Left);
                return hb.h + ui.s(8);
            };
            float yl = top + head(r.x, "Ce qu'elle fait", kGood), yr = top + head(r.x + cw + colGap, "Ce qu'elle ne fait jamais", kBad);
            const float ix = ui.s(26);
            for (const std::string& t : doList) {
                const float lh = lineH(fs);
                if (draw) {  // a check mark
                    const Vec2 o{r.x + ui.s(4), yl + lh * 0.5f};
                    line({o.x, o.y}, {o.x + ui.s(5), o.y + ui.s(6)}, kGood, 2.5f);
                    line({o.x + ui.s(5), o.y + ui.s(6)}, {o.x + ui.s(14), o.y - ui.s(6)}, kGood, 2.5f);
                }
                yl += P(t, r.x + ix, yl, cw - ix, fs, ink) + ui.s(8);
            }
            for (const std::string& t : neverList) {
                const float lh = lineH(fs), xx = r.x + cw + colGap;
                if (draw) {  // a cross
                    const Vec2 o{xx + ui.s(4), yr + lh * 0.5f - ui.s(6)};
                    line({o.x, o.y}, {o.x + ui.s(12), o.y + ui.s(12)}, kBad, 2.5f);
                    line({o.x + ui.s(12), o.y}, {o.x, o.y + ui.s(12)}, kBad, 2.5f);
                }
                yr += P(t, xx + ix, yr, cw - ix, fs, ink) + ui.s(8);
            }
            if (draw) layout_.aboutDiagram = Rect{};
            y = std::max(yl, yr);
            break;
        }
        // ---------------------------------------------------------------- 7. Mots à connaître
        default: {
            title("Mots à connaître");
            const struct {
                const char* term;
                const char* def;
            } words[12] = {{"Essayeur", "Un cœur du processeur qui essaie des suites de touches. Tu choisis leur nombre (« Essayeurs − / + »), même pendant un entraînement."},
                          {"Front", "La section où travaillent les essayeurs en ce moment : la première qui peut encore gagner du temps."},
                          {"Passe", "Un parcours du front, de la première section à la dernière ; la suivante cherche plus profond."},
                          {"Candidate", "La course en tête que calculent les essayeurs, même partielle : pas encore vérifiée jusqu'à l'arrivée."},
                          {"Potentiel", "La somme des meilleurs temps de chaque section : un objectif, pas une course réelle."},
                          {"Plancher", "Le plus court possible pour une section avec les pouvoirs déjà obtenus, l'énergie et les recharges ; ignore les ennemis et les plateformes à attendre."},
                          {"Avance absorbée", "Du temps gagné puis perdu à attendre plus loin : une plateforme, un cycle."},
                          {"Branche", "Une avance qui ne tient pas jusqu'au bout : l'IA la porte, section après section, jusqu'à l'arrivée."},
                          {"Combat planifié", "Dans une arène : quel ennemi d'abord, où se placer, quand frapper ou tirer ; joué dans le vrai jeu et proposé aux essayeurs."},
                          {"Graphe des routes", "Les endroits où Nova peut se tenir, reliés par les sauts et dashs de la vraie physique : ses itinéraires les plus rapides, joués dans le vrai jeu et proposés aux essayeurs."},
                          {"Configuration", "Une manœuvre mémorisée avec la situation où elle marche, réutilisable dans tous les niveaux."},
                          {"Vérification", "La course rejouée en entier par la lecture normale des replays : au temps annoncé, sans mur traversé."}};
            float termW = 0.0f;
            for (const auto& w : words) termW = std::max(termW, ui.text().measure(w.term, FontFace::Bold, ui.s(fs)).x);
            termW = std::min(termW + ui.s(18), r.w * 0.28f);
            for (int i = 0; i < 12; ++i) {
                const float hd = H(words[i].def, r.w - termW, fs), rh = std::max(hd, lineH(fs));
                if (i > 0) line({r.x, y - ui.s(4)}, {r.right(), y - ui.s(4)}, kLine, 1.0f);
                T(words[i].term, {r.x, y, termW - ui.s(10), lineH(fs)}, fs, kCyan, FontFace::Bold, Align::Left);
                P(words[i].def, r.x + termW, y, r.w - termW, fs, ink);
                y += rh + ui.s(9);
            }
            if (draw) layout_.aboutDiagram = Rect{};
            break;
        }
    }
    return y - r.y;
}

}  // namespace cosmic
