// 2.150 « Nouvelles entités natives » (docs/online/ENEMY_REVISIONS.md § 6): what the update modal says of an entity
// downloaded from Cosmic Online — « CE QUI CHANGE » read from two definitions, the records choice of its levels, its
// category —, the modal's layout at the smallest window and a large one (French and English, long names), and the
// « moment sûr »: never in a level; a native changed, downloaded, checked, installed and shown before → after.

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Json.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "game/content/AssetOverrides.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/online/EnemyChanges.h"
#include "game/online/EnemySync.h"
#include "game/planets/PlanetData.h"
#include "packaging/Sha256.h"
#include "tests/TestFramework.h"
#include "ui/screens/AssetUpdateScene.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

bool inside(const Rect& outer, const Rect& in) { return in.w <= 0.0f || outer.expanded(0.5f).containsRect(in); }
bool apart(const Rect& a, const Rect& b) {
    if (a.w <= 0.0f || a.h <= 0.0f || b.w <= 0.0f || b.h <= 0.0f) return true;
    return a.right() <= b.x + 0.5f || b.right() <= a.x + 0.5f || a.bottom() <= b.y + 0.5f || b.bottom() <= a.y + 0.5f;
}
bool allApart(const std::vector<Rect>& rs) {
    for (size_t i = 0; i < rs.size(); ++i)
        for (size_t k = i + 1; k < rs.size(); ++k)
            if (!apart(rs[i], rs[k])) {
                std::cout << "       overlap: " << i << " {" << rs[i].x << "," << rs[i].y << "," << rs[i].w << "," << rs[i].h << "} and " << k << " {"
                          << rs[k].x << "," << rs[k].y << "," << rs[k].w << "," << rs[k].h << "}\n";
                return false;
            }
    return true;
}

/// A screen that draws nothing and says whether it is a menu of the « moment sûr » ("" : a level, a replay…).
struct Menu final : Scene {
    explicit Menu(const char* name) : name_(name) {}
    void render(float) override {}
    const char* safeMomentName() const override { return name_; }
    const char* name_;
};

void key(SDL_Scancode sc, SDL_Keycode k) {
    SDL_Event down{};
    down.type = SDL_EVENT_KEY_DOWN;
    down.key.scancode = sc;
    down.key.key = k;
    down.key.down = true;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_KEY_UP;
    up.key.down = false;
    SDL_PushEvent(&up);
}

AttackDef attack(const std::string& id, const std::string& name, float damage, float cooldown) {
    AttackDef a;
    a.id = id;
    a.name = name;
    a.damage = damage;
    a.cooldown = cooldown;
    return a;
}

const enemychanges::Line* lineOf(const enemychanges::Comparison& c, const std::string& label) {
    for (const auto& l : c.lines)
        if (l.label == label) return &l;
    return nullptr;
}

}  // namespace

TEST_CASE("Entity updates: « CE QUI CHANGE » read from two definitions, the numbers written the French way") {
    using enemychanges::number;
    CHECK(number(12.0f) == "12");
    CHECK(number(2.8f) == "2,8");
    CHECK(number(0.35f) == "0,35");
    CHECK(number(22.04f, 1) == "22");
    CHECK(number(-0.001f) == "0");
    CHECK(enemychanges::seconds(2.2f) == "2,2 s");

    EnemyDefinition before;
    before.id = "golem_test";
    before.name = "Golem des ruines";
    before.hp = 12;
    before.speed = 22;
    before.attacks = {attack("quake", "Frappe sismique", 2, 2.8f)};
    EnemyDefinition after = before;
    after.hp = 16;
    after.attacks[0].cooldown = 2.2f;

    // The mock-up's example: the hit points and the recharge change, the speed and the damage do not.
    enemychanges::Comparison c = enemychanges::compare(&before, after);
    CHECK(c.hasBefore && !c.otherChanges);
    CHECK(c.lines.size() == 4 && c.changedCount() == 2);
    if (c.lines.size() == 4) {
        CHECK(c.lines[0].label == "Points de vie" && c.lines[0].before == "12" && c.lines[0].after == "16" && c.lines[0].changed);
        CHECK(c.lines[1].label == "Vitesse (px/s)" && c.lines[1].before == "22" && c.lines[1].after == "22" && !c.lines[1].changed);
        CHECK(c.lines[2].label == "Frappe sismique : dégâts" && c.lines[2].before == "2" && c.lines[2].after == "2" && !c.lines[2].changed);
        CHECK(c.lines[3].label == "Frappe sismique : recharge" && c.lines[3].before == "2,8 s" && c.lines[3].after == "2,2 s" && c.lines[3].changed);
    }

    // An attack replaced (matched by its id: the new one « — » before, the old one « — » after), another setting changed.
    EnemyDefinition third = after;
    third.attacks = {attack("roar", "Rugissement", 1, 4)};
    third.contactDamage = after.contactDamage + 1;
    c = enemychanges::compare(&after, third);
    CHECK(c.lines.size() == 6 && c.otherChanges);
    const enemychanges::Line* roar = lineOf(c, "Rugissement : recharge");
    CHECK(roar && roar->before == "—" && roar->after == "4 s" && roar->changed);
    const enemychanges::Line* quake = lineOf(c, "Frappe sismique : dégâts");
    CHECK(quake && quake->before == "2" && quake->after == "—" && quake->changed);
    CHECK(lineOf(c, "Points de vie") && !lineOf(c, "Points de vie")->changed);

    // Only another setting: no value changes, the modal says so.
    EnemyDefinition fourth = after;
    fourth.detectionRange += 10;
    c = enemychanges::compare(&after, fourth);
    CHECK(c.changedCount() == 0 && c.otherChanges);
    c = enemychanges::compare(&after, after);
    CHECK(c.changedCount() == 0 && !c.otherChanges);

    // Nothing to compare with (an entity made online, new to this game): every « before » absent, nothing marked.
    c = enemychanges::compare(nullptr, after);
    CHECK(!c.hasBefore && !c.otherChanges && c.changedCount() == 0 && c.lines.size() == 4);
    CHECK(std::all_of(c.lines.begin(), c.lines.end(), [](const enemychanges::Line& l) { return l.before == "—" && l.after != "—"; }));
}

TEST_CASE("Entity updates: the records choice of the levels in a few words (reset, kept, mixed, unknown), the category") {
    using enemychanges::records;
    enemychanges::Records r = records({{"l1", true}, {"l2", true}}, true);
    CHECK(r.known && r.reset == 2 && r.keep == 0);
    CHECK(r.head == "Records des niveaux où il apparaît :" && r.value == "remis à zéro");
    CHECK(r.tail == "(choix de l'administrateur). Les anciens records restent archivés.");
    r = records({{"l1", false}}, true);
    CHECK(r.value == "gardés" && r.tail == "(choix de l'administrateur). Ton record et les classements restent valables.");
    r = records({{"l1", true}, {"l2", false}, {"l3", false}, {"l4", false}, {"l5", true}}, true);
    CHECK(r.reset == 2 && r.keep == 3 && r.value == "remis à zéro dans 2 niveaux sur 5");
    CHECK(r.tail == "(choix de l'administrateur), gardés dans les autres. Les anciens records restent archivés.");
    r = records({{"l1", true}, {"l2", false}}, true);
    CHECK(r.value == "remis à zéro dans 1 niveau sur 2");
    r = records({}, true);
    CHECK(r.known && r.value == "inchangés" && r.head == "Records des niveaux de la campagne :");
    // A server before 2.150 does not say: nothing shown, never guessed.
    r = records({{"l1", true}}, false);
    CHECK(!r.known && r.head.empty() && r.value.empty() && r.tail.empty());

    // Several revisions of one entity: a level reset by any of them is reset.
    std::vector<EnemyLevelRecords> merged = {{"l1", false}};
    enemychanges::mergeLevels(merged, {{"l1", true}, {"l2", false}});
    CHECK(merged.size() == 2 && merged[0].levelId == "l1" && merged[0].reset && merged[1].levelId == "l2" && !merged[1].reset);

    CHECK(enemychanges::category(false, {}) == "Ennemis");
    CHECK(enemychanges::category(true, {"Glacior"}) == "Boss · Glacior");
    CHECK(enemychanges::category(false, {"Sylvanox", "Glacior"}) == "Ennemis · Sylvanox, Glacior");
    CHECK(enemychanges::category(false, {"A", "B", "C"}) == "Ennemis · 3 planètes");

    // Every text in English too.
    i18n::setLanguage(Language::English);
    for (const std::string& s : {std::string("Records des niveaux où il apparaît :"), std::string("remis à zéro"), std::string("gardés"),
                                 std::string("remis à zéro dans 2 niveaux sur 5"), std::string("remis à zéro dans 1 niveau sur 2"),
                                 std::string("(choix de l'administrateur). Les anciens records restent archivés."),
                                 std::string("(choix de l'administrateur), gardés dans les autres. Les anciens records restent archivés."),
                                 std::string("(choix de l'administrateur). Ton record et les classements restent valables."),
                                 std::string("Records des niveaux de la campagne :"), std::string("inchangés"),
                                 std::string("(aucun niveau n'est republié avec cette version)."), std::string("Frappe sismique : recharge"),
                                 std::string("Points de vie"), std::string("Vitesse (px/s)"), std::string("Ennemis · 3 planètes")}) {
        const std::string en = i18n::tr(s);
        if (en == s) std::cout << "       not translated: " << s << "\n";
        CHECK(en != s);
    }
    CHECK(i18n::tr("2,8 s") == "2.8 s");
    i18n::setLanguage(Language::French);
}

TEST_CASE("Entity updates: the modal at 960×540, 1280×720 and 1920×1080 (FR / EN), long names, nothing overlaps") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 960;
    cfg.height = 540;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        app.pushScene(std::make_unique<Menu>("main_menu"));
        const std::string longName = "Gardien des Cristaux Chantants de la Forêt Profonde d'Aethra";
        const std::string longAttack = "Déferlante glaciaire des profondeurs oubliées";
        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            for (const Vec2 size : {Vec2{960, 540}, Vec2{1280, 720}, Vec2{1920, 1080}}) {
                app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                app.renderer().refreshOutputSize();
                app.runFrames(1);
                app.renderer().refreshOutputSize();
                UIContext& ui = g.ui;
                ui.begin(app, 1.0f / 60.0f);
                const float W = ui.screenW(), H = ui.screenH();
                CHECK(W == size.x && H == size.y);
                const Rect screen{0, 0, W, H};
                for (int stage = 0; stage < 5; ++stage) {
                    assetupdate::Texts t;
                    t.body = assetupdate::Body::Entities;
                    t.title = stage == 3 ? "Nouvelles entités et textures" : "Nouvelles entités natives";
                    t.subtitle = "L'équipe a modifié 14 entités du jeu. Elles sont téléchargées avant ta prochaine partie.";
                    if (stage == 3) {
                        t.tabs = {"Entités", "Textures"};
                        t.tabBadges = {-14, -3};
                        t.tab = 0;
                    }
                    assetupdate::EntityCard& e = t.entity;
                    e.name = stage == 3 ? longName : stage == 0 ? "Golem des ruines" : "Hydre de Givre";
                    e.verbatim = stage == 3;
                    e.category = stage == 0 ? "Ennemis · Sylvanox" : "Boss · Glacior, Pyralis";
                    auto stat = [&](const std::string& label, const std::string& b, const std::string& a, bool changed) {
                        e.stats.push_back({label, b, a, changed});
                    };
                    if (stage == 0) {
                        stat("Points de vie", "12", "16", true);
                        stat("Vitesse (px/s)", "22", "22", false);
                        stat("Frappe sismique : dégâts", "2", "2", false);
                        stat("Frappe sismique : recharge", "2,8 s", "2,2 s", true);
                    } else if (stage == 1 || stage == 2) {
                        // A boss of nine attacks: 20 values, three changed (stage 1) or all (stage 2).
                        stat("Points de vie", "88", stage == 2 ? "96" : "88", stage == 2);
                        stat("Vitesse (px/s)", "0", stage == 2 ? "12,5" : "0", stage == 2);
                        for (int i = 0; i < 9; ++i) {
                            const std::string n = i == 4 ? longAttack : "Souffle de givre " + std::to_string(i + 1);
                            const bool ch = stage == 2 || i == 2 || i == 7;
                            stat(n + " : dégâts", "3", ch ? "4,5" : "3", ch);
                            stat(n + " : recharge", "12,25 s", stage == 2 ? "10,75 s" : "12,25 s", stage == 2 || (ch && i == 7));
                        }
                    } else if (stage == 3) {
                        // An entity made online, new to this game: nothing to compare with.
                        e.comparable = false;
                        e.message = "Nouvelle entité : elle n'existait pas dans ton jeu, rien à comparer.";
                        stat("Points de vie", "—", "1200", false);
                        stat("Vitesse (px/s)", "—", "35,5", false);
                        stat(longAttack + " : dégâts", "—", "12", false);
                        stat(longAttack + " : recharge", "—", "3,25 s", false);
                    } else {
                        e.message = "Refusée par les vérifications du jeu : attacks[3].projectile : projectile « boule_de_feu_geante_des_abysses » "
                                    "introuvable dans le jeu";
                        e.messageDanger = true;
                    }
                    if (stage == 0 || stage == 2) e.other = "D'autres réglages changent aussi (comportement, apparence…), non détaillés ici.";
                    if (stage == 4) {
                        e.recordsHead = "Records des niveaux où il apparaît :";
                        e.recordsValue = "remis à zéro dans 12 niveaux sur 15";
                        e.recordsTail = "(choix de l'administrateur), gardés dans les autres. Les anciens records restent archivés.";
                        e.recordsReset = true;
                    } else if (stage == 3) {
                        e.recordsHead = "Records des niveaux de la campagne :";
                        e.recordsValue = "inchangés";
                        e.recordsTail = "(aucun niveau n'est republié avec cette version).";
                    } else {
                        e.recordsHead = "Records des niveaux où il apparaît :";
                        e.recordsValue = "remis à zéro";
                        e.recordsTail = "(choix de l'administrateur). Les anciens records restent archivés.";
                        e.recordsReset = true;
                    }
                    for (int i = 0; i < 14; ++i) {
                        assetupdate::Row row;
                        row.name = i == 5 ? longName : i % 2 ? "Hydre de Givre" : "Golem des ruines";
                        row.verbatim = i == 5;
                        row.thumbnail = false;
                        row.sub = i % 3 == 0 ? "Boss · Glacior, Pyralis" : i % 3 == 1 ? "Ennemis · 3 planètes" : "Ennemis · entité créée en ligne";
                        row.tick = i < 4;
                        row.state = i < 4 ? "" : i == 4 ? "58 %" : i == 6 ? "Vérification…" : i == 7 ? "Refusé" : "En attente";
                        row.tone = i < 4 ? 2 : i == 4 || i == 6 ? 1 : i == 7 ? 3 : 0;
                        t.rows.push_back(row);
                    }
                    t.selected = 9;
                    t.note = "Tes défis déjà tirés gardent l'ancienne version : ils restent exacts. Tes anciens replays et fantômes des niveaux "
                             "concernés ne sont jamais rejoués avec la nouvelle : ils sont marqués « autre version ».";
                    t.step = stage == 4 ? "Le serveur ne répond plus depuis 31 s." : "Téléchargement : " + longName + "…";
                    t.stepDanger = stage == 4;
                    t.amount = "999,9 Mo / 999,9 Mo · 100 %";
                    t.footer = stage == 4 ? "Tu peux attendre, réessayer ou jouer avec l'ancienne version : le jeu réessaiera plus tard, à un moment sûr."
                                          : "Ne ferme pas le jeu : l'installation se termine dans un instant.";
                    t.buttons = stage == 4 ? std::vector<std::string>{"Réessayer", "Jouer avec l'ancienne version"} : std::vector<std::string>{"Continuer"};
                    t.fraction = 0.79f;
                    const assetupdate::Layout L = assetupdate::layout(ui, t);

                    // The panel's parts.
                    CHECK(inside(screen, L.panel));
                    std::vector<Rect> top = {L.icon, L.title, L.subtitle, L.card, L.list, L.note, L.step, L.amount, L.bar, L.footer};
                    if (stage == 3) top.push_back(L.tabs);
                    CHECK((L.tabs.w > 0) == (stage == 3));
                    for (const Rect& b : L.buttons) top.push_back(b);
                    for (const Rect& r : top) CHECK(inside(L.panel, r));
                    CHECK(allApart(top));

                    // The card: every part inside, none over another.
                    std::vector<Rect> parts = {L.entName, L.entCategory, L.heading, L.colBefore, L.colAfter, L.message, L.more, L.other,
                                               L.recordsHead, L.recordsValue, L.recordsTail};
                    for (const assetupdate::StatLayout& S : L.stats)
                        for (const Rect& r : {S.label, S.before, S.arrow, S.after}) parts.push_back(r);
                    for (const Rect& r : parts) CHECK(inside(L.card, r));
                    CHECK(allApart(parts));
                    CHECK(L.recordsHead.h > 0 && L.recordsValue.h > 0);
                    CHECK(L.entName.h > 0 && L.heading.h > 0);
                    CHECK((L.message.h > 0) == !e.message.empty());
                    CHECK((L.other.h > 0) == !e.other.empty());
                    // The values: all of them, or the unchanged ones left out first, what is not shown counted.
                    const int n = static_cast<int>(e.stats.size());
                    CHECK(static_cast<int>(L.stats.size()) + L.statsHidden == n);
                    CHECK((L.statsHidden > 0) == (L.more.h > 0));
                    if (L.unchangedHidden)
                        for (const assetupdate::StatLayout& S : L.stats) CHECK(e.stats[static_cast<size_t>(S.index)].changed);
                    if (stage == 0) CHECK(L.statsHidden == 0);  // the mock-up's four lines: all shown
                    if (stage == 1) CHECK(L.statsHidden == 0 || L.unchangedHidden);
                    if (stage == 1 && L.unchangedHidden) CHECK(L.stats.size() == 3);  // the three changes, the 17 others counted
                    if (stage == 2 && L.statsHidden > 0) CHECK(!L.unchangedHidden && L.moreText.find("autres changements") != std::string::npos);
                    CHECK(stage == 4 ? L.stats.empty() : !L.stats.empty());
                    // Every text in its room.
                    {
                        i18n::Verbatim v(e.verbatim);
                        CHECK(ui.text().measure(L.entNameShown, FontFace::Bold, ui.s(L.entNameSize)).x <= L.entName.w + 0.5f);
                    }
                    CHECK(ui.text().measure(L.entCategoryShown, FontFace::Body, ui.s(L.entCategorySize)).x <= L.entCategory.w + 0.5f);
                    CHECK(ui.text().measure(ui.elide(e.heading, FontFace::Bold, L.headingSize, L.heading.w), FontFace::Bold, ui.s(L.headingSize)).x <=
                          L.heading.w + 0.5f);
                    if (L.colBefore.w > 0) {
                        CHECK(ui.text().measure(e.before, FontFace::Bold, ui.s(L.headingSize)).x <= L.colBefore.w + 0.5f);
                        CHECK(ui.text().measure(e.after, FontFace::Bold, ui.s(L.headingSize)).x <= L.colAfter.w + 0.5f);
                    }
                    for (const assetupdate::StatLayout& S : L.stats) {
                        const assetupdate::Stat& st = e.stats[static_cast<size_t>(S.index)];
                        CHECK(ui.text().measure(S.labelShown, FontFace::Body, ui.s(L.statSize)).x <= S.label.w + 0.5f);
                        CHECK(ui.text().measure(st.before, FontFace::Body, ui.s(L.statSize)).x <= S.before.w + 0.5f);
                        CHECK(ui.text().measure(st.after, FontFace::Bold, ui.s(L.statSize)).x <= S.after.w + 0.5f);
                        CHECK(S.labelShown.find("…") == std::string::npos || S.label.w >= ui.s(60));
                    }
                    if (L.more.h > 0) CHECK(ui.text().measure(L.moreShown, FontFace::Body, ui.s(L.statSize)).x <= L.more.w + 0.5f);
                    if (L.message.h > 0) CHECK(ui.text().measureWrapped(e.message, FontFace::Body, ui.s(L.messageSize), L.message.w).y <= L.message.h + 0.5f);
                    if (L.other.h > 0) CHECK(ui.text().measureWrapped(e.other, FontFace::Body, ui.s(L.otherSize), L.other.w).y <= L.other.h + 0.5f);
                    CHECK(ui.text().measure(L.recordsHeadShown, FontFace::Body, ui.s(L.recordsSize)).x <= L.recordsHead.w + 0.5f);
                    CHECK(ui.text().measure(L.recordsValueShown, FontFace::Bold, ui.s(L.recordsSize)).x <= L.recordsValue.w + 0.5f);
                    CHECK(L.recordsValueShown.find("…") == std::string::npos);  // the choice is read whole
                    CHECK(ui.text().measureWrapped(e.recordsTail, FontFace::Body, ui.s(L.recordsTailSize), L.recordsTail.w).y <= L.recordsTail.h + 0.5f);

                    // The list: the selected row shown, each row's parts inside it and apart.
                    CHECK(L.visibleRows >= 3);
                    CHECK(L.firstRow <= 9 && 9 < L.firstRow + L.visibleRows);
                    std::vector<Rect> rows;
                    for (const assetupdate::RowLayout& R : L.rows) {
                        const assetupdate::Row& row = t.rows[static_cast<size_t>(R.index)];
                        CHECK(inside(L.list, R.box));
                        rows.push_back(R.box);
                        CHECK(R.thumb.w == 0.0f);
                        for (const Rect& r : {R.name, R.sub, R.state}) CHECK(inside(R.box, r));
                        CHECK(allApart({R.name, R.state}) && allApart({R.sub, R.state}) && apart(R.name, R.sub));
                        if (row.tick) CHECK(R.state.w > 0 && std::abs(R.state.w - R.state.h) < 0.5f);
                        {
                            i18n::Verbatim v(row.verbatim);
                            CHECK(ui.text().measure(R.nameShown, FontFace::Body, ui.s(R.nameSize)).x <= R.name.w + 0.5f);
                        }
                        CHECK(ui.text().measure(R.subShown, FontFace::Body, ui.s(R.subSize)).x <= R.sub.w + 0.5f);
                        if (!row.tick) CHECK(ui.text().measure(row.state, FontFace::Bold, ui.s(R.stateSize)).x <= R.state.w + 0.5f);
                    }
                    CHECK(allApart(rows));

                    // Under them.
                    CHECK(ui.text().measure(t.title, FontFace::Bold, ui.s(L.titleSize)).x <= L.title.w + 0.5f);
                    CHECK(ui.text().measureWrapped(t.subtitle, FontFace::Body, ui.s(L.subtitleSize), L.subtitle.w).y <= L.subtitle.h + 0.5f);
                    CHECK(ui.text().measureWrapped(t.note, FontFace::Body, ui.s(L.noteSize), L.note.w).y <= L.note.h + 0.5f);
                    CHECK(ui.text().measureWrapped(t.footer, FontFace::Body, ui.s(L.footerSize), L.footer.w).y <= L.footer.h + 0.5f);
                    CHECK(ui.text().measure(L.stepShown, FontFace::Body, ui.s(L.stepSize)).x <= L.step.w + 0.5f);
                    CHECK(ui.text().measure(t.amount, FontFace::Bold, ui.s(L.amountSize)).x <= L.amount.w + 0.5f);
                    for (size_t i = 0; i < L.buttons.size(); ++i)
                        CHECK(ui.text().measure(t.buttons[i], FontFace::Bold, ui.s(L.buttonSize)).x <= L.buttons[i].w - ui.s(20) + 0.5f);
                }
                ui.end();
            }
        }
        i18n::setLanguage(Language::French);
        app.popScene();
        app.runFrames(1);
    }
    app.shutdown();
}

TEST_CASE("Entity updates: never in a level; at a « moment sûr » a changed native is downloaded, installed, shown before → after") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 960;  // the smallest window (SDL_SetWindowMinimumSize)
    cfg.height = 540;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    app.headlessDt = 1.0f / 30.0f;
    {
        GameServices g(app);
        g.loadAll();
        g.settings.language = "fr";  // the texts checked are French: never the language an earlier test saved
        g.applySettings();
        g.startCampaignRevisions(false);
        app.onSceneRender = [&g](bool covered) { g.ui.sceneInput = !covered; };
        std::vector<std::string> drawn;
        app.text().setListener([&drawn](std::string_view s, const Rect&, const Rect&) {
            if (drawn.size() > 20000) drawn.clear();
            drawn.emplace_back(s);
        });
        auto shows = [&](const std::string& s) { return std::find(drawn.begin(), drawn.end(), s) != drawn.end(); };

        // The golem changed as in the mock-up: 12 → 16 hit points, its first attack's recharge shorter; the records of
        // two campaign levels reset.
        const EnemyDefinition* golem = g.content.enemy("golem");
        CHECK(golem && !golem->attacks.empty());
        if (!golem || golem->attacks.empty()) return;
        const std::string golemName = golem->name, attackName = golem->attacks[0].name.empty() ? golem->attacks[0].id : golem->attacks[0].name;
        const float hpBefore = golem->hp, cdBefore = golem->attacks[0].cooldown;
        EnemyDefinition changed = *golem;
        changed.hp = hpBefore + 4;
        changed.attacks[0].cooldown = std::max(0.5f, cdBefore - 0.6f);
        const std::string bytes = changed.toJson().dump(2);
        const PlanetData* planet = nullptr;
        std::vector<std::string> levels;
        for (const PlanetData* p : g.content.campaignPlanets())
            if (!planet && p) {
                for (const LevelEntry* l : g.content.levelsForPlanet(p->id))
                    if (l && levels.size() < 2) levels.push_back(l->id);
                if (!levels.empty()) planet = p;
            }
        CHECK(planet != nullptr && !levels.empty());
        if (!planet) return;

        EnemySync::Job job;
        job.rev.enemyId = "golem";
        job.rev.revision = 1;
        job.rev.current = 1;
        job.rev.sha256 = Sha256::hex(bytes);
        job.rev.size = static_cast<int64_t>(bytes.size());
        job.rev.minGameVersion = "2.0.0";
        job.rev.path = "/api/v1/enemies/golem/revisions/1/file";
        for (const std::string& id : levels) job.rev.levels.push_back({id, true});
        job.rev.levelsListed = true;
        std::atomic<int> fetched{0};
        g.enemySync.fetch = [&](const std::string& path, size_t, std::shared_ptr<std::atomic<size_t>> received, std::function<void(const HttpResponse&)> done) {
            ++fetched;
            HttpResponse h;
            h.status = path == job.rev.path ? 200 : 404;
            if (h.status == 200) h.body = bytes;
            if (received) received->store(h.body.size());
            done(h);
        };
        std::string finished = "-";
        g.enemySync.begin({job}, EnemyRefs::ofGame(g.content), {}, [&](const std::string& e) { finished = e; }, &g.content);
        CHECK(g.enemySync.state() == EnemySync::State::Waiting && g.enemySync.wantsScreen());
        CHECK(g.enemySync.entities().size() == 1 && g.enemySync.entities()[0].before && g.enemySync.entities()[0].levelsListed);

        auto step = [&](int n = 1) {
            for (int i = 0; i < n; ++i) {
                g.updateCampaignRevisions(1.0f / 30.0f);
                openAssetUpdateIfDue(g);  // as main.cpp
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                app.runFrames(1);
            }
        };
        auto until = [&](auto f, int tries = 600) {
            for (int i = 0; i < tries && !f(); ++i) step();
            return f();
        };

        // A level (or a replay, a film, the TAS, an editor, the results over a level still running: a scene that is not a
        // menu of the list) over the menu: the modal never opens, nothing is downloaded nor installed.
        app.pushScene(std::make_unique<Menu>("main_menu"));
        app.pushScene(std::make_unique<Menu>(""));
        step(40);
        CHECK(!g.assetUpdateShown && fetched == 0 && g.enemySync.state() == EnemySync::State::Waiting);
        CHECK(!g.atSafeMoment());
        CHECK(!openAssetUpdateIfDue(g));
        app.popScene();
        app.runFrames(1);  // the level gone (the modal not asked yet)
        // A team game kept for its rejoin window: not a « moment sûr » either.
        g.keptGame = std::make_unique<Menu>("");
        CHECK(!g.atSafeMoment() && !openAssetUpdateIfDue(g));
        g.keptGame.reset();
        CHECK(g.atSafeMoment());

        // Back to the menu: the modal opens, the revision comes, is checked and installed.
        CHECK(until([&] { return g.assetUpdateShown && g.enemySync.state() == EnemySync::State::Finished; }));
        CHECK(fetched == 1 && finished.empty());
        const EnemyDefinition* now = g.content.enemyRevision("golem", 1);
        CHECK(now && now->hp == hpBefore + 4);
        drawn.clear();
        step(2);
        CHECK(shows("Nouvelles entités natives"));
        CHECK(shows("L'équipe a modifié une entité du jeu. Elle est téléchargée avant ta prochaine partie."));
        CHECK(shows(golemName));
        CHECK(shows("Ennemis · " + planet->name));
        CHECK(shows("CE QUI CHANGE") && shows("AVANT") && shows("APRÈS"));
        CHECK(shows("Points de vie") && shows(enemychanges::number(hpBefore)) && shows(enemychanges::number(hpBefore + 4)));
        CHECK(shows(attackName + " : recharge") && shows(enemychanges::seconds(cdBefore)) && shows(enemychanges::seconds(changed.attacks[0].cooldown)));
        CHECK(shows("Records des niveaux où il apparaît :") && shows("remis à zéro"));
        CHECK(shows("Terminé : 1 entité installée") && shows("Continuer"));
        CHECK(std::any_of(drawn.begin(), drawn.end(), [](const std::string& s) { return s.find("Tes défis déjà tirés gardent") == 0; }));

        // Drawn in English: nothing left in French (the audit of every text drawn).
        i18n::setLanguage(Language::English);
        i18n::startAudit();
        drawn.clear();
        step(3);
        const auto found = i18n::auditFindings();
        i18n::stopAudit();
        i18n::setLanguage(Language::French);
        for (const auto& f : found) std::cout << "       " << f.reason << " : " << f.text << " | " << f.part << "\n";
        CHECK(found.empty());
        CHECK(shows("New native entities") && shows("Continue") && shows("WHAT CHANGES"));

        // « Continuer » (Entrée): the end read, the modal closes, nothing more is due.
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);
        CHECK(until([&] { return !g.assetUpdateShown && !g.enemySync.wantsScreen(); }, 200));
        CHECK(g.enemySync.state() == EnemySync::State::Finished);
        app.popScene();
        app.runFrames(1);
    }
    app.shutdown();
}
