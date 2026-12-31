// 2.122 (docs/TAS.md « Conseiller l'IA »): « Mots compris », the dictionary of the advice's words, opened from the
// advice's bubble of ADMINISTRATION › TAS (« Mots compris »), or to learn a word not understood (« Apprendre ce mot »).
// Every notion the parser knows, by category, with its words in French and in English and an example in each (the
// words of a language, shown as written: never translated); the powers the level gives; the words learned on this
// computer (« Retirer »); the words most often sent not understood (« À ajouter ? », « Apprendre »). A click on a notion
// writes its word in the advice (browsing), or teaches it the word (learning): stored in <user dir>/tas/
// advice_words.json, bounded and validated on load (TasAdviceWords), used by the parser from then on.
// Laid out measured (a first pass without drawing gives the list's height), scrolled (wheel, its bar, the focus);
// keys: Échap / B / « Fermer » close it; the notions are the focus stops (arrows, stick, Entrée / A); what is under the
// window does not react while it is open (AdminTas::draw, AdminTas::capturesKeys).

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "engine/core/FileUtil.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/AdminTas.h"
#include "ui/screens/AdminTasParts.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

const Color kVeil{4, 7, 16, 205};
const Color kWindow{14, 21, 42, 252};
const Color kLine{39, 50, 92, 255};
const Color kRow{20, 29, 56, 235};
const Color kRowAlt{17, 25, 49, 235};
const Color kCyan{89, 215, 255, 255};
const Color kOrange{255, 217, 154, 255};

/// A line of the window's list: a category's heading, a notion (or a power of the level), a word learned, a word sent
/// not understood, a note.
struct WordsRow {
    enum class Kind { Heading, Notion, Learned, Orange, Note } kind = Kind::Notion;
    std::string name;            // (translated, unless verbatim: a word as typed)
    bool verbatim = false;
    std::string fr, en, example;  // the words and the example (as written)
    std::string notion;           // what a learning gives it (empty: not learnable)
    std::string add;              // the word a click writes in the advice (browsing)
    std::string word;             // a word learned or not understood
    int count = 0;
};

}  // namespace

void AdminTas::openWords(const std::string& learn) {
    adviceWords();
    wordsOpen_ = true;
    wordsFresh_ = true;
    wordsFocus_ = 2;
    wordsLearn_ = learn;
    wordsWhy_.clear();
    g_.ui.stopEditing();
}

void AdminTas::closeWords() {
    wordsOpen_ = false;
    wordsLearn_.clear();
    wordsWhy_.clear();
}

const TasAdviceWords& AdminTas::adviceWords() {
    if (!wordsLoaded_) {
        wordsLoaded_ = true;
        // (a file of this computer, small: read once, never trusted beyond its bounds)
        std::error_code ec;
        const fs::path file = tasAdviceWordsFile();
        if (fs::exists(file, ec) && fs::file_size(file, ec) <= 256 * 1024 && !ec)
            if (auto t = FileUtil::readText(file)) words_ = TasAdviceWords::parse(*t);
    }
    return words_;
}

void AdminTas::saveWords() {
    const fs::path file = tasAdviceWordsFile();
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    if (!FileUtil::writeTextAtomic(file, words_.toJson().dump(1))) say_("Écriture des mots appris impossible.", true);
}

bool AdminTas::learnWord(const std::string& word, const std::string& notion, std::string* why) {
    adviceWords();
    if (!words_.learn(word, notion, why)) return false;
    saveWords();
    advice_.parsedFor = "\x01";  // (the bubble's words read again with it)
    return true;
}

void AdminTas::forgetWord(const std::string& word) {
    adviceWords();
    words_.forget(word);
    saveWords();
    advice_.parsedFor = "\x01";
}

void AdminTas::replaceAdviceWord(const std::string& typed, const std::string& with) {
    std::string& t = advice_.text;
    auto wordByte = [](unsigned char c) { return c >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); };
    for (size_t pos = t.find(typed); pos != std::string::npos && !typed.empty(); pos = t.find(typed, pos + 1)) {
        const bool startOk = pos == 0 || !wordByte(static_cast<unsigned char>(t[pos - 1]));
        const bool endOk = pos + typed.size() >= t.size() || !wordByte(static_cast<unsigned char>(t[pos + typed.size()]));
        if (startOk && endOk) {
            t.replace(pos, typed.size(), with);
            break;
        }
    }
    if (t.size() > TasAdvice::kMaxText) {
        size_t n = TasAdvice::kMaxText;  // (never half a character)
        while (n > 0 && (static_cast<unsigned char>(t[n]) & 0xC0) == 0x80) --n;
        t.resize(n);
    }
}

void AdminTas::drawWords() {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    // The frame that opened it: the click that did it is not the window's.
    const bool fresh = wordsFresh_;
    wordsFresh_ = false;
    const bool inputWas = ui.inputEnabled;
    if (fresh) ui.inputEnabled = false;
    // What is under the veil is not placed: only the window's texts and buttons count (the fit tests).
    layout_.texts.clear();
    layout_.buttons.clear();
    layout_.wordsNotions = layout_.wordsLearned = layout_.wordsOrange = layout_.wordsCategories = 0;
    const TasAdviceWords& words = adviceWords();
    const std::vector<TasAdvicePower> powers = advicePowers();
    const bool english = i18n::language() == Language::English;
    auto quoted = [&](const std::string& w) { return english ? "\"" + w + "\"" : "« " + w + " »"; };
    const bool learning = !wordsLearn_.empty();
    ui.pushId("words");

    const Rect screen{0.0f, 0.0f, ui.screenW(), ui.screenH()};
    art.flat(screen, 0.0f, kVeil);
    const float W = std::min(ui.screenW() - ui.s(96), ui.s(1180)), H = std::min(ui.screenH() - ui.s(80), ui.s(800));
    const Rect box{(ui.screenW() - W) * 0.5f, (ui.screenH() - H) * 0.5f, W, H};
    layout_.words = box;
    art.panel(box, ui.s(12), kWindow);
    art.rim(box, ui.s(12), th.accent.withAlpha(150), std::max(1.0f, ui.s(1.5f)));

    // Header: the title (learning: the word) and « Fermer ».
    const float hh = ui.s(40), headY = box.y + ui.s(12), pad = ui.s(22);
    const std::string closeLabel = "Fermer";
    const float closeW = ui.text().measure(closeLabel, FontFace::Bold, ui.s(15)).x + ui.s(34);
    const Rect closeR{box.right() - pad - closeW, headY, closeW, hh};
    layout_.wordsClose = closeR;
    const Rect titleR{box.x + pad, headY, std::max(0.0f, closeR.x - box.x - pad * 2), hh};
    if (learning) text(i18n::tr("Apprendre ce mot") + (english ? " " : " ") + quoted(wordsLearn_) + (english ? ": " : " : ") + i18n::tr("choisis ce qu'il veut dire"), titleR, 20,
                       th.text, FontFace::Bold, Align::Left, true);
    else text("Mots compris par l'IA du TAS", titleR, 22, th.text, FontFace::Bold);
    const bool closeClicked = button("close", closeR, closeLabel, true);
    float y = headY + hh + ui.s(10);
    // What it understands besides the words, or what a learning does (measured: three lines at most).
    {
        const std::string intro = learning
                                      ? "Le mot sera compris comme la notion choisie, sur cet ordinateur seulement (64 mots au plus ; « Mots appris », plus bas, les "
                                        "retire). Les notions grises ne s'apprennent pas."
                                      : "L'IA du TAS n'est pas un modèle de langage : elle reconnaît ces mots, en français et en anglais, leurs formes (sautez, sauté, "
                                        "jumped, sliding…), sans les accents, et corrige une lettre fausse, manquante, en trop ou inversée (glisade → glissade ; deux "
                                        "dès 8 lettres, jamais sous 4 lettres ni entre deux sens). Un clic sur une notion l'écrit dans ton conseil.";
        y += paragraph(intro, box.x + pad, y, box.w - pad * 2, 13.0f, th.textDim, 3) + ui.s(4);
        if (!wordsWhy_.empty()) y += paragraph(wordsWhy_, box.x + pad, y, box.w - pad * 2, 13.0f, th.danger, 2) + ui.s(4);
    }
    art.line({box.x + ui.s(1), y + ui.s(4)}, {box.right() - ui.s(1), y + ui.s(4)}, 1.0f, kLine);
    y += ui.s(10);
    const Rect list{box.x + pad, y, box.w - pad * 2, box.bottom() - ui.s(16) - y};
    layout_.wordsList = list;

    // The rows: each category and its notions (the powers of the level one by one), the words learned, the words to add.
    std::vector<WordsRow> rows;
    using K = WordsRow::Kind;
    const auto& cats = tasAdviceCategories();
    const auto& notions = tasAdviceNotions();
    for (size_t c = 0; c < cats.size(); ++c) {
        rows.push_back({K::Heading, cats[c]});
        for (const TasAdviceNotion& n : notions) {
            if (n.category != static_cast<int>(c)) continue;
            const std::string example = i18n::tr("Exemple :") + " " + quoted(n.exampleFr) + " · \"" + n.exampleEn + "\"";
            if (n.id == "power") {
                bool any = false;
                for (const TasAdvicePower& p : powers) {
                    if (!p.inLevel || p.names.empty()) continue;
                    any = true;
                    WordsRow r{K::Notion, p.names.front()};
                    r.fr = p.names.front();
                    r.en = p.names.size() > 1 ? p.names[1] : p.names.front();
                    r.example = example;
                    r.notion = "power:" + p.id;
                    r.add = english ? r.en : r.fr;
                    rows.push_back(r);
                }
                if (!any) rows.push_back({K::Note, "Ce niveau ne donne aucun pouvoir."});
                continue;
            }
            WordsRow r{K::Notion, n.label};
            r.fr = n.fr;
            r.en = n.en;
            r.example = example;
            r.notion = n.learnable ? n.id : std::string();
            const std::string& list0 = english && !n.en.empty() ? n.en : n.fr;
            r.add = n.id == "third" ? std::string() : list0.substr(0, list0.find(", "));
            rows.push_back(r);
        }
    }
    rows.push_back({K::Heading, "Mots appris"});
    for (const TasLearnedWord& w : words.learned) {
        WordsRow r{K::Learned, w.word, true};
        r.word = w.word;
        r.notion = w.notion;
        rows.push_back(r);
    }
    if (words.learned.empty()) rows.push_back({K::Note, "Aucun mot appris : « Apprendre ce mot », sous un mot en orange dans la bulle du conseil."});
    rows.push_back({K::Heading, "À ajouter ?"});
    for (const auto& [w, n] : words.orange) {
        WordsRow r{K::Orange, w, true};
        r.word = w;
        r.count = n;
        rows.push_back(r);
    }
    if (words.orange.empty()) rows.push_back({K::Note, "Aucun mot sans sens dans les conseils envoyés jusqu'ici."});

    // The layout, measured: the name at the left, the words and the example at the right (wrapped), a button at the end of
    // a word's row. A first pass gives the height, the second draws in the scroll region.
    const float nameW = std::clamp(list.w * 0.27f, ui.s(170), ui.s(330));
    const float lane = ui.s(14);  // (the scroll bar's)
    const float textX = list.x + nameW + ui.s(16), textW = std::max(ui.s(60), list.right() - lane - ui.s(10) - textX);
    const float fs = 13.0f, lh = ui.s(fs + 5.0f);
    const std::string removeLabel = "Retirer", learnLabel = "Apprendre";
    const float removeW = ui.text().measure(removeLabel, FontFace::Bold, ui.s(14)).x + ui.s(26), learnW = ui.text().measure(learnLabel, FontFace::Bold, ui.s(14)).x + ui.s(26);
    auto lines = [&](const std::string& t, float w, FontFace face, bool verbatim, int max) { return raidui::wrap(ui, t, face, fs, w, max, verbatim); };
    auto pass = [&](bool draw, float y0) {
        float yy = y0;
        for (size_t i = 0; i < rows.size(); ++i) {
            const WordsRow& r = rows[i];
            if (r.kind == K::Heading) {
                yy += i == 0 ? 0.0f : ui.s(8);
                if (draw) {
                    text(r.name, {list.x, yy, list.w - lane, ui.s(26)}, 16, kCyan, FontFace::Bold);
                    art.line({list.x, yy + ui.s(27)}, {list.right() - lane, yy + ui.s(27)}, 1.0f, kLine);
                    ++layout_.wordsCategories;
                }
                yy += ui.s(32);
                continue;
            }
            if (r.kind == K::Note) {
                const auto ls = lines(r.name, list.w - lane, FontFace::Body, false, 2);
                if (draw)
                    for (size_t k = 0; k < ls.size(); ++k) text(ls[k], {list.x, yy + lh * static_cast<float>(k), list.w - lane, lh}, fs, th.textDim, FontFace::Body, Align::Left, true);
                yy += lh * static_cast<float>(std::max<size_t>(1, ls.size())) + ui.s(6);
                continue;
            }
            const float buttonW = r.kind == K::Learned ? removeW : r.kind == K::Orange ? learnW : 0.0f;
            const float rightW = buttonW > 0.0f ? std::max(ui.s(40), textW - buttonW - ui.s(10)) : textW;
            // The name (bold; a word as typed shown as it is), and at the right its words or what it means.
            const auto nameLines = lines(r.name, nameW - ui.s(12), FontFace::Bold, r.verbatim, 3);
            std::vector<std::pair<std::string, Color>> right;
            if (r.kind == K::Notion) {
                for (const std::string& l : lines(i18n::tr("FR :") + " " + r.fr, rightW, FontFace::Body, true, 4)) right.push_back({l, th.text});
                for (const std::string& l : lines(i18n::tr("EN :") + " " + r.en, rightW, FontFace::Body, true, 4)) right.push_back({l, th.text});
                for (const std::string& l : lines(r.example, rightW, FontFace::Body, true, 3)) right.push_back({l, th.textDim});
            } else if (r.kind == K::Learned) {
                for (const std::string& l : lines("→ " + i18n::tr(tasAdviceNotionLabel(r.notion, powers)), rightW, FontFace::Body, true, 2)) right.push_back({l, th.text});
            } else {
                char b[96];
                if (r.count == 1) std::snprintf(b, sizeof b, "%s", "Pas compris dans 1 conseil envoyé");
                else std::snprintf(b, sizeof b, "Pas compris dans %d conseils envoyés", r.count);
                for (const std::string& l : lines(b, rightW, FontFace::Body, false, 2)) right.push_back({l, kOrange});
            }
            const float h = std::max({static_cast<float>(nameLines.size()) * ui.s(fs + 7.0f), static_cast<float>(right.size()) * lh, buttonW > 0.0f ? ui.s(30) : 0.0f}) + ui.s(12);
            if (draw) {
                const Rect rr{list.x, yy, list.w - lane, h};
                const std::string id = "row" + std::to_string(i);
                const bool active = r.kind == K::Notion && (learning ? !r.notion.empty() : !r.add.empty());
                bool hover = false, hit = false;
                if (active) hit = ui.hotspot(id, rr, &hover);
                const bool focusNow = active && ui.acceptsInput() && ui.focused(id) && !ui.usingPointer();
                art.panel(rr, ui.s(7), i % 2 ? kRow : kRowAlt);
                art.rim(rr, ui.s(7), focusNow ? th.text : hover ? th.accent : kLine, focusNow ? 2.0f : 1.0f);
                const Color nameC = r.kind == K::Orange ? kOrange : learning && r.kind == K::Notion && r.notion.empty() ? th.textDim : th.text;
                for (size_t k = 0; k < nameLines.size(); ++k)
                    text(nameLines[k], {rr.x + ui.s(10), rr.y + ui.s(6) + ui.s(fs + 7.0f) * static_cast<float>(k), nameW - ui.s(12), ui.s(fs + 7.0f)}, fs + 1.0f, nameC,
                         FontFace::Bold, Align::Left, true);
                for (size_t k = 0; k < right.size(); ++k)
                    text(right[k].first, {textX, rr.y + ui.s(6) + lh * static_cast<float>(k), rightW, lh}, fs, right[k].second, FontFace::Body, Align::Left, true);
                if (r.kind == K::Notion) ++layout_.wordsNotions;
                if (r.kind == K::Learned) {
                    ++layout_.wordsLearned;
                    if (button("forget" + std::to_string(i), {rr.right() - ui.s(8) - removeW, rr.y + (h - ui.s(30)) * 0.5f, removeW, ui.s(30)}, removeLabel, true)) {
                        forgetWord(r.word);
                        say_("Mot retiré : « " + r.word + " » n'est plus compris.", false);
                    }
                }
                if (r.kind == K::Orange) {
                    ++layout_.wordsOrange;
                    if (button("learn" + std::to_string(i), {rr.right() - ui.s(8) - learnW, rr.y + (h - ui.s(30)) * 0.5f, learnW, ui.s(30)}, learnLabel, true)) {
                        wordsLearn_ = r.word;
                        wordsWhy_.clear();
                        ui.setScroll("words_list", 0.0f);
                    }
                }
                if (hit && active) {
                    if (learning) {
                        std::string why;
                        if (learnWord(wordsLearn_, r.notion, &why)) {
                            say_("Mot appris : « " + wordsLearn_ + " » → " + tasAdviceNotionLabel(r.notion, powers), false);
                            closeWords();
                        } else {
                            wordsWhy_ = why;
                        }
                    } else {
                        // Browsing: its word written in the advice (after what is there).
                        std::string& t = advice_.text;
                        if (t.size() + r.add.size() + 2 <= TasAdvice::kMaxText) t += (t.empty() || t.back() == ' ' ? "" : " ") + r.add;
                    }
                }
            }
            yy += h + ui.s(6);
        }
        return yy - y0;
    };
    const float contentH = pass(false, 0.0f);
    if (fresh) ui.setScroll("words_list", 0.0f);
    ui.beginScroll("words_list", list, contentH);
    const Rect clipBefore = textClip_;
    textClip_ = list;
    // The focus given once opened (the first notion), so that the arrows and the stick go through the list at once.
    if (wordsFocus_ > 0 && ui.acceptsInput()) {
        --wordsFocus_;
        for (size_t i = 0; i < rows.size(); ++i)
            if (rows[i].kind == K::Notion && (learning ? !rows[i].notion.empty() : !rows[i].add.empty())) {
                ui.setFocus("row" + std::to_string(i));
                break;
            }
    }
    pass(true, list.y - ui.scrollOffset());
    textClip_ = clipBefore;
    ui.endScroll();
    ui.popId();

    ui.inputEnabled = inputWas;
    if (wordsOpen_ && (closeClicked || (ui.acceptsInput() && ui.backPressed()))) closeWords();
}

}  // namespace cosmic
