// ADMINISTRATION › Modération (ui/screens/AdminModeration, server/src/moderation.ts): the reports' reasons and a
// rejection in words, the Journal's sentences of its decisions (in French and in English, the players' words as
// written), and the layouts measured at 1280 x 720 and 1920 x 1080, in French and in English: no text over another
// nor out of its room (the head, a reported comment folded and unfolded, a record, the two confirmations, a tooltip).

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Scene.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "tests/TestFramework.h"
#include "ui/screens/AdminModeration.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
using namespace cosmic::moderationui;

namespace {

struct Blank : Scene {
    void render(float) override {}
};

bool inside(const Rect& outer, const Rect& in) { return in.w <= 0.0f || outer.expanded(0.5f).containsRect(in); }
bool apart(const Rect& a, const Rect& b) {
    if (a.w <= 0.0f || b.w <= 0.0f) return true;
    return !a.expanded(-0.25f).intersects(b.expanded(-0.25f));
}
/// A fitted text no wider than its box (measured as it is drawn: translated, or verbatim).
bool fits(UIContext& ui, const Text& t, FontFace face) {
    if (t.shown.empty()) return true;
    i18n::Verbatim v(t.verbatim);
    return ui.text().measure(t.shown, face, ui.s(t.size)).x <= t.box.w + 0.5f;
}
/// Lines drawn as they are (already wrapped from the text as shown) no wider than `w`.
bool linesFit(UIContext& ui, const std::vector<std::string>& lines, float size, float w) {
    i18n::Verbatim v(true);
    for (const std::string& l : lines)
        if (ui.text().measure(l, FontFace::Body, ui.s(size)).x > w + 0.5f) return false;
    return true;
}
/// A button's label fits its button (cframe::button keeps a margin of about 10 px a side).
bool labelFits(UIContext& ui, const std::string& label, float size, const Rect& r) {
    return r.w <= 0.0f || ui.text().measure(label, FontFace::Bold, ui.s(size)).x <= r.w - ui.s(20) + 0.5f;
}

Json commentEntry(const std::string& action) {
    return {{"action", action},
            {"target", {{"id", "p-1"}, {"username", "Rocket_Léa"}}},
            {"moderation",
             {{"comment",
               {{"id", "c-1"},
                {"kind", "level"},
                {"level_id", "sylvanox_1"},
                {"level_title", "Les Plaines de Givre"},
                {"players", Json::array()},
                {"excerpt", "Jouer ce niveau est une perte de temps"},
                {"report_count", 3},
                {"reasons", Json::array({"spam", "harassment", "spam"})}}},
              {"record", nullptr}}}};
}

Json recordEntry(const std::string& action, const std::string& reason) {
    Json e = {{"action", action},
              {"target", {{"id", "p-2"}, {"username", "Nova"}}},
              {"moderation",
               {{"comment", nullptr},
                {"record", {{"id", "r-1"}, {"level_id", "sylvanox_1"}, {"level_name", "Les Plaines de Givre"}, {"category", "ANY_PERCENT"}, {"time_ms", 83250}}}}}};
    if (!reason.empty()) e["reason"] = reason;
    return e;
}

}  // namespace

TEST_CASE("moderation: the reports' reasons and a rejection in words") {
    CHECK(reasonLabel("spam") == "spam");
    CHECK(reasonLabel("harassment") == "harcèlement");
    CHECK(reasonLabel("inappropriate") == "contenu inapproprié");
    CHECK(reasonLabel("spoiler") == "divulgation de la solution");
    CHECK(reasonLabel("other") == "autre");
    CHECK(reasonLabel("whatever") == "autre");  // a reason this game does not know yet
    CHECK(reportsLine(0, {}) == "Aucun signalement");
    CHECK(reportsLine(1, {"spam"}) == "1 signalement : spam");
    // Counted, in the server's order of the reasons (« autre » last), whatever order they came in.
    CHECK(reportsLine(4, {"other", "spam", "harassment", "spam"}) == "4 signalements : spam ×2, harcèlement, autre");
    CHECK(reportsLine(2, {}) == "2 signalements");
    bool verbatim = true;
    CHECK(rejectionText("REPLAY_INVALID", &verbatim) == "replay non conforme");
    CHECK(!verbatim);
    CHECK(rejectionText("MODERATION", &verbatim) == "décision d'un administrateur");
    CHECK(rejectionText("", &verbatim) == "décision d'un administrateur");
    CHECK(rejectionText("Raccourci par le mur", &verbatim) == "Raccourci par le mur");
    CHECK(verbatim);  // the administrator's own words: never translated
}

TEST_CASE("moderation: the Journal's sentences, in French and in English") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        i18n::setLanguage(Language::French);
        bool removal = true;
        // Any other entry: not this section's.
        CHECK(AdminModeration::journalText(Json{{"action", "admin_role_granted"}}, &removal).empty());
        std::string t = AdminModeration::journalText(commentEntry("admin_comment_removed"), &removal);
        CHECK(removal);
        CHECK(t == "a supprimé le commentaire de Rocket_Léa sur le niveau officiel « Les Plaines de Givre » · 3 signalements : spam ×2, "
                   "harcèlement · « Jouer ce niveau est une perte de temps »");
        t = AdminModeration::journalText(commentEntry("admin_comment_restored"), &removal);
        CHECK(!removal);
        CHECK(t.rfind("a rétabli le commentaire de Rocket_Léa sur le niveau officiel", 0) == 0);
        t = AdminModeration::journalText(recordEntry("admin_record_rejected", "Raccourci par le mur"), &removal);
        CHECK(removal);
        CHECK(t == "a rejeté le record de Nova sur « Les Plaines de Givre » (ANY%, 1:23.250) · Motif : « Raccourci par le mur »");
        t = AdminModeration::journalText(recordEntry("admin_record_verified", ""), &removal);
        CHECK(!removal);
        CHECK(t == "a validé le record de Nova sur « Les Plaines de Givre » (ANY%, 1:23.250)");
        // A comment of a community level (its title: the player's words), of a run (its players).
        Json c = commentEntry("admin_comment_removed");
        c["moderation"]["comment"]["kind"] = "community";
        c["moderation"]["comment"]["level_title"] = "Mon niveau";
        CHECK(AdminModeration::journalText(c, nullptr).find("sur le niveau communautaire « Mon niveau »") != std::string::npos);
        c["moderation"]["comment"]["kind"] = "run";
        c["moderation"]["comment"]["players"] = Json::array({"Nova"});
        CHECK(AdminModeration::journalText(c, nullptr).find("sur une course de Nova sur « Mon niveau »") != std::string::npos);
        // A deleted account.
        Json d = recordEntry("admin_record_verified", "");
        d["target"] = nullptr;
        CHECK(AdminModeration::journalText(d, nullptr) == "a validé le record d'un compte supprimé sur « Les Plaines de Givre » (ANY%, 1:23.250)");

        i18n::setLanguage(Language::English);
        t = AdminModeration::journalText(commentEntry("admin_comment_removed"), nullptr);
        CHECK(t.rfind("removed Rocket_Léa's comment on", 0) == 0);
        CHECK(t.find("supprimé") == std::string::npos && t.find("signalement") == std::string::npos);
        // The excerpt as its author wrote it (« Jouer » is a French word of the dictionary: never translated here).
        CHECK(t.find("\"Jouer ce niveau est une perte de temps\"") != std::string::npos);
        t = AdminModeration::journalText(recordEntry("admin_record_rejected", "Raccourci par le mur"), nullptr);
        CHECK(t.rfind("rejected Nova's record on", 0) == 0);
        CHECK(t.find("Reason: \"Raccourci par le mur\"") != std::string::npos);
        t = AdminModeration::journalText(recordEntry("admin_record_verified", ""), nullptr);
        CHECK(t.rfind("approved Nova's record on", 0) == 0);
        CHECK(i18n::tr(reportsLine(3, {"spam", "harassment", "spam"})) == "3 reports: spam ×2, harassment");
        CHECK(i18n::tr("Commentaires signalés (12)") == "Reported comments (12)");
        CHECK(i18n::tr("Records à vérifier (3)") == "Records to check (3)");
        CHECK(i18n::tr("\x1F" "modération|Rétablir") == "Restore");
        CHECK(i18n::tr("\x1F" "record|Valider") == "Approve");
        i18n::setLanguage(Language::French);
    }
    app.shutdown();
}

TEST_CASE("moderation: layouts measured, nothing overlaps (1280×720, 1920×1080, FR / EN)") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        app.pushScene(std::make_unique<Blank>());
        const std::string longName = "Capitaine_Nébuleuse_du_Cœur";
        const std::string longBody =
            "Ce niveau est vraiment une catastrophe du début à la fin, les plateformes glissent sans raison et le boss triche avec ses "
            "attaques impossibles à esquiver.\nJe ne comprends pas comment il a pu être publié !!! Supprimez-le, ou au moins corrigez les "
            "pics du deuxième passage, c'est injouable même avec le bouclier et le dash aérien.\n\nVraiment nul.";
        const std::string longWord = std::string(400, 'A');  // one « word » wider than the row
        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            for (const Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
                app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                app.renderer().refreshOutputSize();
                app.runFrames(1);
                app.renderer().refreshOutputSize();
                UIContext& ui = g.ui;
                ui.begin(app, 1.0f / 60.0f);
                const float W = ui.screenW(), H = ui.screenH();
                CHECK(W == size.x && H == size.y);
                const Rect screen{0.0f, 0.0f, W, H};
                // The body ADMINISTRATION gives a section (its tabs on a line of their own: the smallest).
                const float adminW = std::min(W - ui.s(96), ui.s(1760));
                const Rect in{(W - adminW) * 0.5f + ui.s(22), ui.s(180), adminW - ui.s(44), H - ui.s(180) - ui.s(100)};

                // The head: the two views and « Actualiser »; the records' filters, their count and their pages.
                const std::vector<std::string> views = {"Commentaires signalés (128)", "Records à vérifier (1024)"};
                for (const bool records : {false, true}) {
                    const std::vector<std::string> filters =
                        records ? std::vector<std::string>{"En attente", "Validés", "Rejetés"} : std::vector<std::string>{};
                    const std::string info = records ? "1024 records en attente de vérification"
                                                     : "128 commentaires signalés · 37 masqués aux joueurs · les 100 premiers";
                    const HeadLayout L = headLayout(ui, in, views, "Actualiser", filters, info, records, "Précédents", "Suivants", "21 à 40 sur 1024");
                    std::vector<Rect> all = L.views;
                    all.push_back(L.refresh);
                    for (const Rect& r : L.filters) all.push_back(r);
                    all.push_back(L.info.box);
                    all.push_back(L.list);
                    if (records) {
                        all.push_back(L.prev);
                        all.push_back(L.next);
                        all.push_back(L.page.box);
                    }
                    for (size_t i = 0; i < all.size(); ++i) {
                        CHECK(inside(in, all[i]));
                        for (size_t j = i + 1; j < all.size(); ++j) CHECK(apart(all[i], all[j]));
                    }
                    for (size_t i = 0; i < views.size(); ++i) CHECK(labelFits(ui, views[i], L.viewSize, L.views[i]));
                    CHECK(labelFits(ui, "Actualiser", L.refreshSize, L.refresh));
                    for (size_t i = 0; i < L.filters.size(); ++i) CHECK(labelFits(ui, filters[i], L.filterSize, L.filters[i]));
                    CHECK(fits(ui, L.info, FontFace::Body));
                    CHECK(!L.info.shown.empty());
                    CHECK(fits(ui, L.page, FontFace::Body));
                    CHECK(labelFits(ui, "Précédents", 15, L.prev));
                    CHECK(labelFits(ui, "Suivants", 15, L.next));
                    CHECK(L.list.h > ui.s(300));
                }

                // A reported comment: everything at its longest, folded then unfolded; a short one; one long word.
                const float rowW = in.w - ui.s(16);
                for (const std::string& body : {longBody, std::string("Nul."), longWord}) {
                    for (const bool hidden : {true, false}) {
                        CommentTexts t;
                        t.author = longName;
                        t.date = "12/12/2025 · 21:58 · modifié";
                        t.kind = "Course à la vérification";
                        t.level = "Les Profondeurs Cristallines du Noyau stellaire";
                        t.players = longName + " · Rocket_Léa";
                        t.reply = true;
                        t.hidden = hidden;
                        t.reports = reportsLine(12, {"spam", "harassment", "inappropriate", "spoiler", "other", "spam"});
                        t.body = body;
                        t.keepLabel = hidden ? "\x1F" "modération|Rétablir" : "Garder";
                        t.removeLabel = "Supprimer…";
                        t.expandLabel = "Afficher tout";
                        t.foldLabel = "Réduire";
                        t.hiddenLabel = "Masqué";
                        for (const bool expanded : {false, true}) {
                            const CommentLayout L = commentLayout(ui, in.x, in.y, rowW, t, expanded);
                            const Rect card = L.card;
                            const float iw = rowW - 2 * ui.s(14);
                            CHECK(card.w == rowW);
                            std::vector<Rect> texts = {L.author.box, L.date.box, L.hiddenPill, L.reports.box};
                            for (const Text& s : L.where) texts.push_back(s.box);
                            for (size_t i = 0; i < texts.size(); ++i) {
                                CHECK(inside(card, texts[i]));
                                for (size_t j = i + 1; j < texts.size(); ++j) CHECK(apart(texts[i], texts[j]));
                            }
                            CHECK(inside(L.hiddenPill, L.hiddenText.box));
                            CHECK(fits(ui, L.author, FontFace::Bold) && fits(ui, L.date, FontFace::Body));
                            CHECK(fits(ui, L.hiddenText, FontFace::Bold) && fits(ui, L.reports, FontFace::Body));
                            for (const Text& s : L.where) CHECK(fits(ui, s, FontFace::Body));
                            CHECK(L.where.size() >= 3);  // the reply, the kind and the level at least
                            CHECK(hidden == (L.hiddenPill.w > 0.0f));
                            // The text: within the card, under the reports, above the buttons, no line wider than the row.
                            CHECK(linesFit(ui, L.body, L.bodySize, iw));
                            const Rect text{card.x + ui.s(14), L.bodyY, iw, static_cast<float>(L.body.size()) * L.bodyLineH};
                            CHECK(inside(card, text));
                            CHECK(L.bodyY >= L.reports.box.bottom() - 0.5f);
                            if (L.foldable && !expanded) CHECK(static_cast<int>(L.body.size()) == kFoldLines);
                            if (body == longBody) CHECK(L.foldable);
                            if (body == "Nul.") CHECK((!L.foldable && L.body.size() == 1));
                            if (body == longWord) {
                                CHECK(L.body.size() >= 2);  // cut, never out of the card
                            }
                            std::vector<Rect> buttons = {L.keep, L.remove, L.toggle};
                            for (size_t i = 0; i < buttons.size(); ++i) {
                                CHECK(inside(card, buttons[i]));
                                CHECK(apart(text, buttons[i]));
                                for (size_t j = i + 1; j < buttons.size(); ++j) CHECK(apart(buttons[i], buttons[j]));
                            }
                            CHECK(L.foldable == (L.toggle.w > 0.0f));
                            CHECK(labelFits(ui, t.keepLabel, L.buttonSize, L.keep));
                            CHECK(labelFits(ui, t.removeLabel, L.buttonSize, L.remove));
                            CHECK(labelFits(ui, L.toggleLabel, L.buttonSize, L.toggle));
                        }
                        // Unfolded: every line of the text.
                        const CommentLayout folded = commentLayout(ui, in.x, in.y, rowW, t, false);
                        const CommentLayout open = commentLayout(ui, in.x, in.y, rowW, t, true);
                        if (folded.foldable) CHECK((open.body.size() > folded.body.size() && open.h > folded.h));
                    }
                }

                // A record held for review, a decided one.
                for (const bool pending : {true, false}) {
                    RecordTexts t;
                    t.player = longName;
                    t.level = "Les Profondeurs Cristallines du Noyau stellaire";
                    t.category = "100 %";
                    t.time = "1:23:45.250";
                    t.date = "12/12/2025 · 21:58";
                    t.state = pending ? "Temps proche du record du monde : vérification manuelle demandée par le serveur avant le classement."
                                      : "Rejeté : " + std::string(200, 'x');
                    t.stateVerbatim = !pending;
                    t.analysis = "Analyse du replay : durée du replay différente du temps soumis · nombre d'images incohérent avec la durée · "
                                 "départ éloigné du point de départ · fin du niveau absente du replay · dégâts présents dans le replay";
                    t.analysisBad = true;
                    t.watchLabel = "Regarder le replay";
                    if (pending) {
                        t.rejectLabel = "Rejeter…";
                        t.verifyLabel = "\x1F" "record|Valider";
                    }
                    const RecordLayout L = recordLayout(ui, in.x, in.y, rowW, t);
                    const Rect card = L.card;
                    const float iw = rowW - 2 * ui.s(14);
                    const std::vector<Rect> texts = {L.player.box, L.level.box, L.category.box, L.time.box, L.date.box};
                    for (size_t i = 0; i < texts.size(); ++i) {
                        CHECK(inside(card, texts[i]));
                        CHECK(texts[i].w > 0.0f);
                        for (size_t j = i + 1; j < texts.size(); ++j) CHECK(apart(texts[i], texts[j]));
                    }
                    for (const Text* s : {&L.level, &L.date}) CHECK(fits(ui, *s, FontFace::Body));
                    for (const Text* s : {&L.player, &L.category, &L.time}) CHECK(fits(ui, *s, FontFace::Bold));
                    CHECK(L.state.size() <= 2 && L.analysis.size() <= 3 && !L.analysis.empty());
                    CHECK(linesFit(ui, L.state, L.lineSize, iw) && linesFit(ui, L.analysis, L.lineSize, iw));
                    const Rect lines{card.x + ui.s(14), L.stateY, iw, L.analysisY + static_cast<float>(L.analysis.size()) * L.lineH - L.stateY};
                    CHECK(inside(card, lines));
                    CHECK(L.stateY >= L.player.box.bottom() - 0.5f);
                    const std::vector<Rect> buttons = {L.watch, L.reject, L.verify};
                    for (size_t i = 0; i < buttons.size(); ++i) {
                        CHECK(inside(card, buttons[i]));
                        CHECK(apart(lines, buttons[i]));
                        for (size_t j = i + 1; j < buttons.size(); ++j) CHECK(apart(buttons[i], buttons[j]));
                    }
                    CHECK(pending == (L.verify.w > 0.0f && L.reject.w > 0.0f));
                    CHECK(labelFits(ui, t.watchLabel, L.buttonSize, L.watch));
                    CHECK(labelFits(ui, t.rejectLabel, L.buttonSize, L.reject));
                    CHECK(labelFits(ui, t.verifyLabel, L.buttonSize, L.verify));
                }

                // The two confirmations: a comment removed (its excerpt), a record rejected (the reason's field).
                for (const bool remove : {true, false}) {
                    DialogTexts t;
                    if (remove) {
                        t.title = "Supprimer ce commentaire ?";
                        t.intro = "Le commentaire de " + longName +
                                  " disparaît pour tout le monde (avec des réponses, il reste affiché comme « supprimé »). Le Journal garde la trace et "
                                  "un extrait.";
                        t.excerpt = longBody;
                        t.ok = "Supprimer";
                    } else {
                        t.title = "Rejeter ce record ?";
                        t.intro = "Le record de " + longName + " sur « Les Profondeurs Cristallines du Noyau stellaire » (100 %, 1:23:45.250) ne "
                                  "comptera pas au classement. Le Journal garde la trace et le motif.";
                        t.caption = "Motif (facultatif, 200 caractères au plus)";
                        t.placeholder = "Raccourci impossible, replay incohérent…";
                        t.ok = "Rejeter";
                    }
                    t.cancel = "Annuler";
                    const DialogLayout L = dialogLayout(ui, t);
                    const float tw = L.box.w - ui.s(60);
                    CHECK(inside(screen, L.box));
                    CHECK(inside(L.box, L.title.box) && fits(ui, L.title, FontFace::Title));
                    CHECK(!L.intro.empty() && linesFit(ui, L.intro, L.introSize, tw));
                    const Rect intro{L.box.x + ui.s(30), L.introY, tw, static_cast<float>(L.intro.size()) * L.introLineH};
                    CHECK(inside(L.box, intro));
                    CHECK(apart(L.title.box, intro));
                    std::vector<Rect> parts = {intro, L.excerptBox, L.caption.box, L.field, L.error, L.ok, L.cancel};
                    for (size_t i = 0; i < parts.size(); ++i) {
                        CHECK(inside(L.box, parts[i]));
                        for (size_t j = i + 1; j < parts.size(); ++j) CHECK(apart(parts[i], parts[j]));
                    }
                    if (remove) {
                        CHECK(L.excerptBox.w > 0.0f && L.excerpt.size() <= 4);
                        CHECK(linesFit(ui, L.excerpt, L.excerptSize, L.excerptBox.w - ui.s(24)));
                        CHECK(static_cast<float>(L.excerpt.size()) * L.excerptLineH + ui.s(8) <= L.excerptBox.h);
                        CHECK(L.field.w <= 0.0f);
                    } else {
                        CHECK(L.field.w > 0.0f && fits(ui, L.caption, FontFace::Body));
                        CHECK(L.excerptBox.w <= 0.0f);
                    }
                    CHECK(labelFits(ui, t.ok, L.buttonSize, L.ok) && labelFits(ui, t.cancel, L.buttonSize, L.cancel));
                }

                // A tooltip near the bottom right corner: inside the screen, its text inside its box.
                const std::string tip = "Le record compte au classement : meilleurs temps, rangs et confiance du compte mis à jour. Inscrit au Journal.";
                for (const Rect& anchor : {Rect{W - ui.s(120), H - ui.s(60), ui.s(110), ui.s(38)}, Rect{in.x, in.y, ui.s(160), ui.s(38)}}) {
                    const TooltipLayout T = tooltipLayout(ui, anchor, tip);
                    CHECK(inside(screen, T.box) && inside(T.box, T.text));
                    CHECK(apart(T.box, anchor));
                    CHECK(ui.text().measureWrapped(tip, FontFace::Body, ui.s(T.size), T.text.w).y <= T.text.h + 0.5f);
                }
                ui.end();
            }
        }
        i18n::setLanguage(Language::French);
    }
    app.shutdown();
}

TEST_CASE("moderation: offline, the section says so; its texts in English, nothing left in French") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        app.pushScene(std::make_unique<Blank>());
        std::vector<std::string> said;
        int lost = 0;
        AdminModeration m(
            g, [&](const std::string& s, bool) { said.push_back(s); },
            [&](const ApiResult& r) {
                lost += r.status == 404 && r.code == "NOT_FOUND";
                return false;
            });
        CHECK(m.pending() == -1);  // unknown until the server answered
        i18n::setLanguage(Language::English);
        i18n::startAudit();
        for (const std::string view : {"comments", "records"}) {
            m.open(view);
            m.enter(true);
            for (int frame = 0; frame < 2; ++frame) {
                app.runFrames(1);
                UIContext& ui = g.ui;
                ui.begin(app, 1.0f / 60.0f);
                const float W = ui.screenW(), H = ui.screenH();
                const float adminW = std::min(W - ui.s(96), ui.s(1760));
                m.draw({(W - adminW) * 0.5f + ui.s(22), ui.s(180), adminW - ui.s(44), H - ui.s(180) - ui.s(100)});
                CHECK(!m.modal());
                m.drawTooltip();
                ui.end();
            }
        }
        CHECK(m.pending() == -1);  // nothing read: no count made up
        CHECK(lost == 0);
        // What the section composes, as it composes it (the counts, the pages, the rows, the confirmations, the answers).
        const std::vector<std::string> texts = {
            "Commentaires signalés (12)", "Records à vérifier (3)", "Commentaires signalés", "Records à vérifier",
            "12 commentaires signalés · 3 masqués aux joueurs · les 100 premiers", "1 commentaire signalé · 1 masqué aux joueurs",
            "4 records en attente de vérification", "1 record validé", "2 records rejetés", "21 à 40 sur 64",
            "Niveau officiel", "Niveau communautaire", "Course du classement", "Course en équipe", "Fil inconnu", "Masqué", "Réponse",
            reportsLine(3, {"spam", "harassment", "spoiler"}), reportsLine(1, {"inappropriate"}), reportsLine(2, {"other"}),
            "Afficher tout", "Réduire", "Garder", "\x1F" "modération|Rétablir", "Supprimer…", "Regarder le replay", "Rejeter…",
            "\x1F" "record|Valider", "En attente", "Validés", "Rejetés", "Actualiser", "Précédents", "Suivants", "Réessayer",
            "En attente de vérification.", "Validé le 12/12 · 21:58", "Analyse du replay : conforme.",
            "Analyse du replay : durée du replay différente du temps soumis · départ éloigné du point de départ",
            "Aucun replay reçu : rien à regarder.", "Replay reçu, pas encore analysé par le serveur.",
            "Aucun commentaire signalé.", "Aucun record en attente de vérification.", "Aucun record validé.", "Aucun record rejeté.",
            "Supprimer ce commentaire ?", "Rejeter ce record ?",
            "Le commentaire de Nova disparaît pour tout le monde (avec des réponses, il reste affiché comme « supprimé »). Le Journal "
            "garde la trace et un extrait.",
            "Le record de Nova sur « Les Plaines de Givre » (ANY%, 1:23.250) ne comptera pas au classement. Le Journal garde la trace et "
            "le motif.",
            "Motif (facultatif, 200 caractères au plus)", "Raccourci impossible, replay incohérent…",
            "Commentaire supprimé (inscrit au Journal).", "Record validé : n°3 du classement (inscrit au Journal).",
            "Ce record n'est plus en attente : retiré de la liste.", "Déjà traité par un autre administrateur : retiré de la liste.",
            "Serveur injoignable : la liste n'a pas pu être lue. Vérifiez la connexion, puis réessayez.",
            rejectionText("REPLAY_INVALID", nullptr), rejectionText("IMPOSSIBLE_TIME", nullptr), rejectionText("TIME_OVER_LIMIT", nullptr),
            rejectionText("MODERATION", nullptr), "Rejeté", "Modération"};
        for (const std::string& t : texts) (void)i18n::tr(t);
        for (const char* action : {"admin_comment_restored", "admin_comment_removed"}) (void)AdminModeration::journalText(commentEntry(action), nullptr);
        for (const char* action : {"admin_record_verified", "admin_record_rejected"}) (void)AdminModeration::journalText(recordEntry(action, "Mur"), nullptr);
        std::vector<i18n::AuditFinding> found;
        for (const auto& f : i18n::auditFindings())
            if (f.reason != "inséré" || std::string("Rocket_Léa").find(f.part) == std::string::npos)  // a player's name
                found.push_back(f);
        for (const auto& f : found) std::fprintf(stderr, "  [%s] %s -> %s (%s)\n", f.reason.c_str(), f.text.c_str(), f.shown.c_str(), f.part.c_str());
        CHECK(found.empty());
        i18n::stopAudit();
        i18n::setLanguage(Language::French);
    }
    app.shutdown();
}
