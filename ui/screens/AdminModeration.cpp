#include "ui/widgets/CosmicFrame.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "ui/screens/AdminModeration.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <map>
#include <utility>

#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/online/OnlineSession.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

constexpr int kPage = 20;  // records a page (the server's default, 50 at most)
const char* const kStatuses[] = {"PENDING", "VERIFIED", "REJECTED"};
// The reasons of the reports in the server's order (COMMENT_REPORT_REASONS).
const char* const kReasons[] = {"spam", "harassment", "inappropriate", "spoiler", "other"};

const Color kCard{18, 26, 50, 235};
const Color kCardHidden{40, 20, 36, 240};

/// « 12/12 · 21:58 » (local time), with the year when it is not this one.
std::string stamp(const std::string& iso) {
    auto t = parseIsoUtc(iso);
    if (!t) return "—";
    std::time_t tt = std::chrono::system_clock::to_time_t(*t), now = std::time(nullptr);
    std::tm m{}, n{};
#ifdef _WIN32
    localtime_s(&m, &tt);
    localtime_s(&n, &now);
#else
    localtime_r(&tt, &m);
    localtime_r(&now, &n);
#endif
    char b[48];
    if (m.tm_year == n.tm_year) std::snprintf(b, sizeof b, "%02d/%02d · %02d:%02d", m.tm_mday, m.tm_mon + 1, m.tm_hour, m.tm_min);
    else std::snprintf(b, sizeof b, "%02d/%02d/%04d · %02d:%02d", m.tm_mday, m.tm_mon + 1, m.tm_year + 1900, m.tm_hour, m.tm_min);
    return b;
}

std::string joined(const Json& list, const char* sep) {
    std::string out;
    if (!list.is_array()) return out;
    for (const Json& x : list)
        if (x.is_string()) out += (out.empty() ? "" : sep) + x.get<std::string>();
    return out;
}

std::vector<std::string> strings(const Json& list) {
    std::vector<std::string> out;
    if (list.is_array())
        for (const Json& x : list)
            if (x.is_string()) out.push_back(x.get<std::string>());
    return out;
}

/// What an answer of the server says when it refused (or could not be reached); `read`: a list or the counts asked.
std::string errorText(const ApiResult& r, bool read = false) {
    if (r.networkFailure())
        return read ? "Serveur injoignable : la liste n'a pas pu être lue. Vérifiez la connexion, puis réessayez."
                    : "Serveur injoignable : rien n'a changé. Vérifiez la connexion, puis réessayez.";
    return r.message.empty() ? std::string("Le serveur a refusé la demande.") : r.message;
}

/// A label `t` drawn as fitted (`verbatim`: a player's words).
void drawText(UIContext& ui, const moderationui::Text& t, Vec2 o, Color c, FontFace face, Align a = Align::Left) {
    if (t.shown.empty() || t.box.w <= 0.0f) return;
    i18n::Verbatim v(t.verbatim);
    const Rect b = t.box.translated(o);
    ui.label(t.shown, {a == Align::Right ? b.right() : b.x, b.center().y}, t.size, c, a, face, VAlign::Middle);
}

void drawLines(UIContext& ui, const std::vector<std::string>& lines, Vec2 pos, float size, float lineH, Color c, bool verbatim) {
    // The lines were made from the text as shown (translated, or verbatim): drawn as they are.
    i18n::Verbatim v(true);
    (void)verbatim;
    float y = pos.y;
    for (const std::string& l : lines) {
        if (!l.empty()) ui.label(l, {pos.x, y + lineH * 0.5f}, size, c, Align::Left, FontFace::Body, VAlign::Middle);
        y += lineH;
    }
}

/// The level of a comment's place or of a record: the server's name, else this game's, else its id.
std::string levelName(GameServices& g, const std::string& serverName, const std::string& id) {
    if (!serverName.empty()) return serverName;
    if (const LevelEntry* e = g.content.level(id)) return e->name;
    return id.empty() ? std::string("?") : id;
}

}  // namespace

// ============================================================== layout (pure)

namespace moderationui {

Text fitText(UIContext& ui, const std::string& t, FontFace face, float size, float room, float x, float cy, bool verbatim, float minScale) {
    Text out;
    out.verbatim = verbatim;
    if (t.empty() || room <= ui.s(10)) return out;
    i18n::Verbatim v(verbatim);
    out.size = ui.fitFont(t, face, size, room, minScale);
    out.shown = ui.elide(t, face, out.size, room);
    const float w = std::min(ui.text().measure(out.shown, face, ui.s(out.size)).x, room);
    const float h = ui.s(out.size) * 1.3f;
    out.box = {x, cy - h * 0.5f, w, h};
    return out;
}

std::vector<std::string> wrapWords(UIContext& ui, const std::string& t, FontFace face, float size, float width) {
    std::vector<std::string> out;
    if (t.empty() || width <= ui.s(10)) return out;
    i18n::Verbatim v(true);
    const float px = ui.s(size);
    auto w = [&](const std::string& s) { return ui.text().measure(s, face, px).x; };
    // A word wider than the room: cut at the last character that fits (never inside a UTF-8 sequence).
    auto cut = [&](std::string word, std::string& line) {
        while (!word.empty() && w(word) > width) {
            size_t fit = 0;
            for (size_t i = 1; i <= word.size(); ++i) {
                if (i < word.size() && (static_cast<unsigned char>(word[i]) & 0xC0) == 0x80) continue;
                if (w(word.substr(0, i)) > width) break;
                fit = i;
            }
            if (fit == 0) {  // not even one character: taken whole
                fit = 1;
                while (fit < word.size() && (static_cast<unsigned char>(word[fit]) & 0xC0) == 0x80) ++fit;
            }
            out.push_back(word.substr(0, fit));
            word.erase(0, fit);
        }
        line = word;
    };
    size_t start = 0;
    while (start <= t.size()) {
        size_t end = t.find('\n', start);
        if (end == std::string::npos) end = t.size();
        const std::string para = t.substr(start, end - start);
        std::string line;
        size_t i = 0;
        bool any = false;
        while (i < para.size()) {
            while (i < para.size() && para[i] == ' ') ++i;
            if (i >= para.size()) break;
            size_t j = para.find(' ', i);
            if (j == std::string::npos) j = para.size();
            const std::string word = para.substr(i, j - i);
            i = j;
            any = true;
            const std::string next = line.empty() ? word : line + " " + word;
            if (w(next) <= width) {
                line = next;
                continue;
            }
            if (!line.empty()) out.push_back(line);
            line.clear();
            cut(word, line);
        }
        out.push_back(any ? line : std::string());  // an empty paragraph stays a blank line
        if (end == t.size()) break;
        start = end + 1;
    }
    return out;
}

float buttonWidth(UIContext& ui, const std::string& label, float size, float maxW) {
    return std::min(ui.text().measure(label, FontFace::Bold, ui.s(size)).x + ui.s(32), maxW);
}

std::string reasonLabel(const std::string& code) {
    if (code == "spam") return "spam";
    if (code == "harassment") return "harcèlement";
    if (code == "inappropriate") return "contenu inapproprié";
    if (code == "spoiler") return "divulgation de la solution";
    return "autre";
}

std::string reportsLine(int count, const std::vector<std::string>& reasons) {
    if (count <= 0) return "Aucun signalement";
    std::map<std::string, int> by;
    for (const std::string& r : reasons) ++by[reasonLabel(r)];
    std::string list;
    // In the server's order of the reasons (« autre » last), each once with its count.
    for (const char* code : kReasons) {
        const std::string word = reasonLabel(code);
        const auto it = by.find(word);
        if (it == by.end()) continue;
        list += (list.empty() ? "" : ", ") + word + (it->second > 1 ? " ×" + std::to_string(it->second) : std::string());
        by.erase(it);
    }
    const std::string head = std::to_string(count) + (count > 1 ? " signalements" : " signalement");
    return list.empty() ? head : head + " : " + list;
}

std::string rejectionText(const std::string& reason, bool* verbatim) {
    if (verbatim) *verbatim = false;
    if (reason.empty() || reason == "MODERATION") return "décision d'un administrateur";
    if (reason == "REPLAY_INVALID") return "replay non conforme";
    if (reason == "IMPOSSIBLE_TIME") return "temps impossible pour ce niveau";
    if (reason == "TIME_OVER_LIMIT") return "temps au-delà de la limite du niveau";
    if (verbatim) *verbatim = true;  // the administrator's own words
    return reason;
}

HeadLayout headLayout(UIContext& ui, const Rect& in, const std::vector<std::string>& views, const std::string& refresh,
                      const std::vector<std::string>& filters, const std::string& info, bool paging, const std::string& prev,
                      const std::string& next, const std::string& page) {
    HeadLayout L;
    const float fh = ui.s(46), gap = ui.s(8);
    // « Actualiser » at the right of the first row; the views from the left, smaller until they fit before it.
    L.refreshSize = 15.0f;
    const float rw = buttonWidth(ui, refresh, L.refreshSize, in.w * 0.3f);
    L.refresh = {in.right() - rw, in.y, rw, fh};
    const float room = L.refresh.x - ui.s(16) - in.x;
    auto rowW = [&](float size) {
        float w = 0.0f;
        for (const std::string& v : views) w += ui.text().measure(v, FontFace::Bold, ui.s(size)).x + ui.s(36) + gap;
        return w - gap;
    };
    L.viewSize = 16.0f;
    while (L.viewSize > 12.0f && rowW(L.viewSize) > room) L.viewSize -= 1.0f;
    const float share = views.empty() ? 0.0f : (room - gap * static_cast<float>(views.size() - 1)) / static_cast<float>(views.size());
    float x = in.x;
    for (const std::string& v : views) {
        float w = ui.text().measure(v, FontFace::Bold, ui.s(L.viewSize)).x + ui.s(36);
        if (rowW(L.viewSize) > room) w = std::max(0.0f, share);  // still too wide at 12: equal shares (labels fitted by the button)
        L.views.push_back({x, in.y, w, fh});
        x += w + gap;
    }
    float y = in.y + fh + ui.s(12);
    // The filters (records) from the left, the counts at the right of them, or on their own row when too narrow.
    const float rh = ui.s(40);
    float infoX = in.x;
    if (!filters.empty()) {
        L.filterSize = 15.0f;
        float fx = in.x;
        for (const std::string& f : filters) {
            const float w = buttonWidth(ui, f, L.filterSize, in.w / static_cast<float>(filters.size()) - gap);
            L.filters.push_back({fx, y, w, rh});
            fx += w + gap;
        }
        infoX = fx - gap + ui.s(16);
        if (in.right() - infoX < ui.s(160)) {
            y += rh + ui.s(8);
            infoX = in.x;
        }
    }
    if (!info.empty()) {
        const float iw = in.right() - infoX;
        L.info = fitText(ui, info, FontFace::Body, 16, iw, infoX, y + rh * 0.5f, false, 0.8f);
        if (!filters.empty() && infoX > in.x) L.info.box.x = in.right() - L.info.box.w;  // beside the filters: at the right
    }
    y += rh + ui.s(12);
    float bottom = in.bottom();
    if (paging) {
        const float bh = ui.s(44), by = in.bottom() - bh;
        const float nw = buttonWidth(ui, next, 15, in.w * 0.3f), pw = buttonWidth(ui, prev, 15, in.w * 0.3f);
        L.next = {in.right() - nw, by, nw, bh};
        L.prev = {L.next.x - gap - pw, by, pw, bh};
        L.page = fitText(ui, page, FontFace::Body, 15, L.prev.x - ui.s(16) - in.x, in.x, by + bh * 0.5f);
        bottom = by - ui.s(10);
    }
    L.list = {in.x, y, in.w, std::max(0.0f, bottom - y)};
    return L;
}

CommentLayout commentLayout(UIContext& ui, float x, float y, float w, const CommentTexts& t, bool expanded) {
    CommentLayout L;
    const float pad = ui.s(14), ix = x + pad, iw = w - 2 * pad;
    float yy = y + pad;
    // 1. The author at the left, the date at the right.
    {
        const float cy = yy + ui.s(13);
        L.date = fitText(ui, t.date, FontFace::Body, 14, iw * 0.4f, ix, cy);
        L.date.box.x = ix + iw - L.date.box.w;
        const float room = (L.date.box.w > 0.0f ? L.date.box.x - ui.s(16) : ix + iw) - ix;
        L.author = fitText(ui, t.author, FontFace::Bold, 17, room, ix, cy, true);
        yy += ui.s(26) + ui.s(4);
    }
    // 2. Where: « Réponse · Niveau officiel · Les Plaines de Givre · Runner », one segment after the other.
    {
        const float cy = yy + ui.s(11);
        struct Seg {
            std::string text;
            bool verbatim;
        };
        std::vector<Seg> segs;
        if (t.reply) segs.push_back({"Réponse", false});
        if (!t.kind.empty()) segs.push_back({t.kind, false});
        if (!t.level.empty()) segs.push_back({t.level, t.levelVerbatim});
        if (!t.players.empty()) segs.push_back({t.players, true});
        float sx = ix;
        const float sepW = ui.text().measure("·", FontFace::Body, ui.s(15)).x;
        for (size_t i = 0; i < segs.size(); ++i) {
            if (i > 0) {
                if (ix + iw - sx < sepW + ui.s(52)) break;  // no room for a word after it
                Text sep;
                sep.shown = "·";
                sep.size = 15.0f;
                sep.verbatim = true;
                sep.box = {sx, cy - ui.s(15) * 0.65f, sepW, ui.s(15) * 1.3f};
                L.where.push_back(sep);
                sx = sep.box.right() + ui.s(8);
            }
            const float room = ix + iw - sx;
            if (room < ui.s(40)) break;
            Text s = fitText(ui, segs[i].text, FontFace::Body, 15, room, sx, cy, segs[i].verbatim);
            if (s.shown.empty()) break;
            L.where.push_back(s);
            sx = s.box.right() + ui.s(8);
        }
        yy += ui.s(22) + ui.s(4);
    }
    // 3. « Masqué » (hidden from the players by the reports) and the reports with their reasons.
    {
        const float ph = ui.s(24), cy = yy + ph * 0.5f;
        float rx = ix;
        if (t.hidden && !t.hiddenLabel.empty()) {
            const float pw = std::min(ui.text().measure(t.hiddenLabel, FontFace::Bold, ui.s(13)).x + ui.s(20), iw * 0.4f);
            L.hiddenPill = {ix, cy - ph * 0.5f, pw, ph};
            L.hiddenText = fitText(ui, t.hiddenLabel, FontFace::Bold, 13, pw - ui.s(14), ix + ui.s(7), cy);
            L.hiddenText.box.x = L.hiddenPill.center().x - L.hiddenText.box.w * 0.5f;
            rx = L.hiddenPill.right() + ui.s(10);
        }
        L.reports = fitText(ui, t.reports, FontFace::Body, 15, ix + iw - rx, rx, cy);
        yy += ph + ui.s(8);
    }
    // 4. The text, its own line breaks kept; long ones folded.
    L.bodySize = 15.0f;
    L.bodyLineH = ui.s(21);
    L.body = wrapWords(ui, t.body, FontFace::Body, L.bodySize, iw);
    L.foldable = static_cast<int>(L.body.size()) > kFoldLines;
    if (L.foldable && !expanded) {
        L.body.resize(kFoldLines);
        i18n::Verbatim v(true);
        L.body.back() = ui.elide(L.body.back() + " …", FontFace::Body, L.bodySize, iw);
    }
    L.bodyY = yy;
    yy += static_cast<float>(L.body.size()) * L.bodyLineH + ui.s(10);
    // 5. The actions: « Afficher tout » at the left, « Garder » / « Rétablir » and « Supprimer… » at the right.
    L.buttonSize = 15.0f;
    const float bh = ui.s(38), gap = ui.s(10);
    const float rw = buttonWidth(ui, t.removeLabel, L.buttonSize, iw * 0.45f);
    const float kw = buttonWidth(ui, t.keepLabel, L.buttonSize, iw * 0.45f);
    if (L.foldable) {
        L.toggleLabel = expanded ? t.foldLabel : t.expandLabel;
        const float tw = buttonWidth(ui, L.toggleLabel, L.buttonSize, iw * 0.45f);
        L.toggle = {ix, yy, tw, bh};
        if (L.toggle.right() + gap > ix + iw - rw - gap - kw) yy += bh + ui.s(8);  // no room beside the actions: its own row
    }
    L.remove = {ix + iw - rw, yy, rw, bh};
    L.keep = {L.remove.x - gap - kw, yy, kw, bh};
    yy += bh;
    L.h = yy + pad - y;
    L.card = {x, y, w, L.h};
    return L;
}

RecordLayout recordLayout(UIContext& ui, float x, float y, float w, const RecordTexts& t) {
    RecordLayout L;
    const float pad = ui.s(14), ix = x + pad, iw = w - 2 * pad;
    float yy = y + pad;
    // 1. The columns: player, level, category, time; the date at the right.
    {
        const float cy = yy + ui.s(14), g = ui.s(12);
        const float c1 = ix + iw * 0.24f, c2 = ix + iw * 0.55f, c3 = ix + iw * 0.70f, c4 = ix + iw * 0.83f;
        L.player = fitText(ui, t.player, FontFace::Bold, 17, c1 - ix - g, ix, cy, true);
        L.level = fitText(ui, t.level, FontFace::Body, 15, c2 - c1 - g, c1, cy, t.levelVerbatim);
        L.category = fitText(ui, t.category, FontFace::Bold, 14, c3 - c2 - g, c2, cy);
        L.time = fitText(ui, t.time, FontFace::Bold, 17, c4 - c3 - g, c3, cy);
        L.date = fitText(ui, t.date, FontFace::Body, 14, ix + iw - c4, c4, cy);
        L.date.box.x = ix + iw - L.date.box.w;
        yy += ui.s(28) + ui.s(6);
    }
    // 2. Why it waits (or the decision), 3. the replay's analysis: wrapped, a few lines at most.
    L.lineSize = 14.0f;
    L.lineH = ui.s(20);
    L.state = raidui::wrap(ui, t.state, FontFace::Body, L.lineSize, iw, 2, t.stateVerbatim);
    L.stateY = yy;
    yy += static_cast<float>(L.state.size()) * L.lineH;
    L.analysis = raidui::wrap(ui, t.analysis, FontFace::Body, L.lineSize, iw, 3);
    L.analysisY = yy;
    yy += static_cast<float>(L.analysis.size()) * L.lineH;
    // 4. « Regarder le replay » at the left; « Rejeter… » and « Valider » at the right.
    L.buttonSize = 15.0f;
    const float bh = ui.s(38), gap = ui.s(10);
    const bool decide = !t.rejectLabel.empty() && !t.verifyLabel.empty();
    if (!t.watchLabel.empty() || decide) {
        yy += ui.s(8);
        float right = ix + iw;
        if (decide) {
            const float vw = buttonWidth(ui, t.verifyLabel, L.buttonSize, iw * 0.3f);
            const float jw = buttonWidth(ui, t.rejectLabel, L.buttonSize, iw * 0.3f);
            L.verify = {ix + iw - vw, yy, vw, bh};
            L.reject = {L.verify.x - gap - jw, yy, jw, bh};
            right = L.reject.x - gap;
        }
        if (!t.watchLabel.empty()) {
            const float ww = buttonWidth(ui, t.watchLabel, L.buttonSize, iw * 0.4f);
            L.watch = {ix, yy, ww, bh};
            if (L.watch.right() > right) {  // no room beside the decisions: its own row above them
                L.verify.y += bh + ui.s(8);
                L.reject.y += bh + ui.s(8);
                yy += bh + ui.s(8);
            }
        }
        yy += bh;
    }
    L.h = yy + pad - y;
    L.card = {x, y, w, L.h};
    return L;
}

DialogLayout dialogLayout(UIContext& ui, const DialogTexts& t) {
    DialogLayout L;
    const float w = std::min(ui.screenW() - ui.s(40), ui.s(680)), tw = w - ui.s(60);
    L.introSize = 16.0f;
    L.introLineH = ui.s(22);
    L.intro = raidui::wrap(ui, t.intro, FontFace::Body, L.introSize, tw, 6);
    L.excerptSize = 15.0f;
    L.excerptLineH = ui.s(20);
    if (!t.excerpt.empty()) {
        L.excerpt = wrapWords(ui, t.excerpt, FontFace::Body, L.excerptSize, tw - ui.s(24));
        if (L.excerpt.size() > 4) {
            L.excerpt.resize(4);
            i18n::Verbatim v(true);
            L.excerpt.back() = ui.elide(L.excerpt.back() + " …", FontFace::Body, L.excerptSize, tw - ui.s(24));
        }
    }
    const float introH = static_cast<float>(L.intro.size()) * L.introLineH;
    const float excerptH = L.excerpt.empty() ? 0.0f : static_cast<float>(L.excerpt.size()) * L.excerptLineH + ui.s(16);
    const bool field = !t.caption.empty();
    const float h = ui.s(28) + ui.s(36) + ui.s(12) + introH + ui.s(14) + (excerptH > 0.0f ? excerptH + ui.s(14) : 0.0f) + (field ? ui.s(76) : 0.0f) +
                    ui.s(28) + ui.s(14) + ui.s(48) + ui.s(24);
    L.box = {(ui.screenW() - w) * 0.5f, std::max(ui.s(10), (ui.screenH() - h) * 0.5f), w, h};
    const float x = L.box.x + ui.s(30);
    float y = L.box.y + ui.s(28);
    L.title = fitText(ui, t.title, FontFace::Title, 26, tw, x, y + ui.s(18), false, 0.75f);
    y += ui.s(36) + ui.s(12);
    L.introY = y;
    y += introH + ui.s(14);
    if (excerptH > 0.0f) {
        L.excerptBox = {x, y, tw, excerptH};
        y += excerptH + ui.s(14);
    }
    if (field) {
        L.caption = fitText(ui, t.caption, FontFace::Body, 15, tw, x, y + ui.s(10));
        L.field = {x, y + ui.s(24), tw, ui.s(44)};
        y += ui.s(76);
    }
    L.error = {x, y, tw, ui.s(28)};
    L.buttonSize = 17.0f;
    const float by = L.box.bottom() - ui.s(24) - ui.s(48);
    const float okW = buttonWidth(ui, t.ok, L.buttonSize, tw * 0.45f) + ui.s(12);
    const float cW = buttonWidth(ui, t.cancel, L.buttonSize, tw * 0.45f) + ui.s(12);
    L.ok = {L.box.right() - ui.s(30) - okW, by, okW, ui.s(48)};
    L.cancel = {L.ok.x - ui.s(12) - cW, by, cW, ui.s(48)};
    return L;
}

TooltipLayout tooltipLayout(UIContext& ui, const Rect& anchor, const std::string& text) {
    TooltipLayout t;
    const float pad = ui.s(10);
    const float maxW = std::min(ui.s(420), ui.screenW() - ui.s(16));
    const float textW = std::min(maxW - 2 * pad, ui.text().measure(text, FontFace::Body, ui.s(t.size)).x + 1.0f);  // +1: one line stays one
    const float textH = ui.text().measureWrapped(text, FontFace::Body, ui.s(t.size), textW).y;
    const float w = textW + 2 * pad, h = textH + 2 * pad;
    const float x = std::clamp(anchor.center().x - w * 0.5f, ui.s(8), std::max(ui.s(8), ui.screenW() - ui.s(8) - w));
    float y = anchor.bottom() + ui.s(8);
    if (y + h > ui.screenH() - ui.s(8)) y = anchor.y - ui.s(8) - h;  // no room under it: over it
    t.box = {x, y, w, h};
    t.text = {x + pad, y + pad, textW, textH};
    return t;
}

}  // namespace moderationui

using namespace moderationui;

// ============================================================== the section

AdminModeration::AdminModeration(GameServices& g, std::function<void(const std::string&, bool)> say, std::function<bool(const ApiResult&)> lostRole)
    : g_(g), say_(std::move(say)), lostRole_(std::move(lostRole)) {}

void AdminModeration::open(const std::string& view) {
    view_ = view == "records" ? View::Records : View::Comments;
}

void AdminModeration::enter(bool force) {
    loadSummary();
    if (view_ == View::Comments) {
        if (!commentsLoaded_ || force) loadComments();
    } else if (!recordsLoaded_ || force) {
        loadRecords(recordsLoaded_ ? offset_ : 0);
    }
}

void AdminModeration::loadSummary() {
    const int gen = ++summaryGen_;
    g_.online.get("/api/v1/admin/moderation/summary", OnlineService::guard(life_, [this, gen](const ApiResult& r) {
                      if (gen != summaryGen_) return;
                      if (lostRole_(r)) return;
                      if (r.ok) {
                          summaryError_.clear();
                          applySummary(r.data);
                      } else if (pending() < 0) {
                          summaryError_ = errorText(r, true);  // never read: no badge, the card says why
                      }  // otherwise the counts stay as they were
                  }),
                  false);
}

void AdminModeration::applySummary(const Json& s) {
    if (!s.is_object()) return;
    reported_ = jget<int>(s, "comments_reported", reported_);
    hiddenCount_ = jget<int>(s, "comments_hidden", hiddenCount_);
    recordsPending_ = jget<int>(s, "records_pending", recordsPending_);
    if (reported_ >= 0) commentsTotal_ = reported_;
    if (status_ == 0 && recordsPending_ >= 0 && recordsLoaded_) recordsTotal_ = recordsPending_;
}

void AdminModeration::loadComments() {
    const int gen = ++commentsGen_;
    commentsBusy_ = true;
    g_.online.get("/api/v1/admin/moderation/comments", OnlineService::guard(life_, [this, gen](const ApiResult& r) {
                      if (gen != commentsGen_) return;
                      commentsBusy_ = false;
                      if (lostRole_(r)) return;
                      if (!r.ok) {
                          if (commentsLoaded_) say_(errorText(r, true), true);  // the list read before stays
                          else commentsError_ = errorText(r, true);
                          return;
                      }
                      commentsError_.clear();
                      comments_ = jfield(r.data, "comments", Json::array());
                      if (!comments_.is_array()) comments_ = Json::array();
                      commentsTotal_ = jget<int>(r.data, "total", static_cast<int>(comments_.size()));
                      reported_ = commentsTotal_;
                      commentsLoaded_ = true;
                      commentCache_.clear();
                      std::set<std::string> still;
                      for (const Json& c : comments_)
                          if (expanded_.count(jstr(c, "id"))) still.insert(jstr(c, "id"));
                      expanded_.swap(still);
                  }),
                  false);
}

void AdminModeration::loadRecords(int offset) {
    const int gen = ++recordsGen_;
    recordsBusy_ = true;
    const int status = status_;
    const std::string path = std::string("/api/v1/admin/moderation/records?status=") + kStatuses[status] + "&limit=" + std::to_string(kPage) +
                             "&offset=" + std::to_string(std::max(0, offset));
    g_.online.get(path, OnlineService::guard(life_, [this, gen, status](const ApiResult& r) {
                      if (gen != recordsGen_) return;
                      recordsBusy_ = false;
                      if (lostRole_(r)) return;
                      if (!r.ok) {
                          if (recordsLoaded_) say_(errorText(r, true), true);
                          else recordsError_ = errorText(r, true);
                          return;
                      }
                      recordsError_.clear();
                      records_ = jfield(r.data, "records", Json::array());
                      if (!records_.is_array()) records_ = Json::array();
                      recordsTotal_ = jget<int>(r.data, "total", static_cast<int>(records_.size()));
                      more_ = jget<bool>(r.data, "has_more", false);
                      offset_ = jget<int>(r.data, "offset", 0);
                      if (status == 0) recordsPending_ = recordsTotal_;
                      recordsLoaded_ = true;
                      recordCache_.clear();
                  }),
                  false);
}

void AdminModeration::dropComment(const std::string& id) {
    if (comments_.is_array())
        for (size_t i = 0; i < comments_.size(); ++i)
            if (jstr(comments_[i], "id") == id) {
                comments_.erase(comments_.begin() + static_cast<long>(i));
                break;
            }
    commentCache_.erase(id);
    expanded_.erase(id);
}

void AdminModeration::dropRecord(const std::string& id) {
    bool found = false;
    if (records_.is_array())
        for (size_t i = 0; i < records_.size(); ++i)
            if (jstr(records_[i], "id") == id) {
                records_.erase(records_.begin() + static_cast<long>(i));
                found = true;
                break;
            }
    recordCache_.erase(id);
    if (found && status_ == 0 && recordsPending_ < 0) recordsTotal_ = std::max(0, recordsTotal_ - 1);
    // The page emptied while others remain: the page that now holds them.
    if (records_.empty() && recordsTotal_ > 0) loadRecords(offset_ >= recordsTotal_ ? std::max(0, offset_ - kPage) : offset_);
}

void AdminModeration::moderateComment(const Json& c, const std::string& action) {
    const std::string id = jstr(c, "id");
    const bool wasHidden = jget<bool>(c, "hidden", false);
    acting_ = id;
    dialogError_.clear();
    if (dialog_ != Dialog::None) dialogBusy_ = true;
    g_.online.send("POST", "/api/v1/admin/moderation/comments/" + id, Json{{"action", action}},
                   OnlineService::guard(life_, [this, id, action, wasHidden](const ApiResult& r) {
                       acting_.clear();
                       dialogBusy_ = false;
                       if (lostRole_(r)) return;
                       if (!r.ok) {
                           if (r.status == 404 && r.code == "COMMENT_NOT_FOUND") {  // removed in the meantime
                               dialog_ = Dialog::None;
                               dropComment(id);
                               loadSummary();
                               say_("Ce commentaire n'existe plus : retiré de la liste.", true);
                           } else if (dialog_ != Dialog::None) {
                               dialogError_ = errorText(r);
                           } else {
                               say_(errorText(r), true);
                           }
                           return;
                       }
                       dialog_ = Dialog::None;
                       applySummary(jfield(r.data, "summary", Json()));
                       dropComment(id);
                       if (!jget<bool>(r.data, "changed", true)) say_("Déjà traité par un autre administrateur : retiré de la liste.", false);
                       else if (action == "remove") say_("Commentaire supprimé (inscrit au Journal).", false);
                       else if (wasHidden) say_("Commentaire rétabli : visible à nouveau, signalements effacés (inscrit au Journal).", false);
                       else say_("Commentaire gardé : signalements effacés (inscrit au Journal).", false);
                   }));
}

void AdminModeration::reviewRecord(const Json& rec, const std::string& decision, const std::string& reason) {
    const std::string id = jstr(rec, "id");
    acting_ = id;
    dialogError_.clear();
    if (dialog_ != Dialog::None) dialogBusy_ = true;
    Json body = {{"decision", decision}};
    if (!reason.empty()) body["reason"] = reason;
    g_.online.send("POST", "/api/v1/admin/moderation/records/" + id + "/review", body, OnlineService::guard(life_, [this, id, decision](const ApiResult& r) {
                       acting_.clear();
                       dialogBusy_ = false;
                       if (lostRole_(r)) return;
                       if (!r.ok) {
                           if (r.code == "NOT_PENDING" || r.code == "RECORD_NOT_FOUND") {  // decided by someone else in the meantime
                               dialog_ = Dialog::None;
                               dropRecord(id);
                               loadSummary();
                               say_("Ce record n'est plus en attente : retiré de la liste.", true);
                           } else if (dialog_ != Dialog::None) {
                               dialogError_ = errorText(r);
                           } else {
                               say_(errorText(r), true);
                           }
                           return;
                       }
                       dialog_ = Dialog::None;
                       applySummary(jfield(r.data, "summary", Json()));
                       dropRecord(id);
                       if (decision == "REJECTED") {
                           say_("Record rejeté (inscrit au Journal).", false);
                           return;
                       }
                       const int rank = jget<int>(jfield(r.data, "ranking", Json()), "rank", 0);
                       say_(rank > 0 ? "Record validé : n°" + std::to_string(rank) + " du classement (inscrit au Journal)." : std::string("Record validé (inscrit au Journal)."),
                            false);
                   }));
}

// ------------------------------------------------------------------ texts

CommentTexts AdminModeration::commentTexts(const Json& c) const {
    CommentTexts t;
    t.author = jstr(jfield(c, "author", Json()), "username", "?");
    t.date = stamp(jstr(c, "created_at"));
    if (!jstr(c, "edited_at").empty()) t.date += " · modifié";
    const Json where = jfield(c, "where", Json());
    const std::string kind = jstr(where, "kind");
    const std::string title = jstr(where, "level_title"), levelId = jstr(where, "level_id");
    if (kind == "community") {
        t.kind = "Niveau communautaire";
        t.level = title.empty() ? std::string("supprimé depuis") : title;
        t.levelVerbatim = !title.empty();  // a player's name for their level
    } else {
        t.kind = kind == "level"  ? "Niveau officiel"
                 : kind == "run"  ? "Course du classement"
                 : kind == "race" ? "Course à la vérification"
                 : kind == "coop" ? "Course en équipe"
                                  : "Fil inconnu";
        if (!levelId.empty() || !title.empty()) t.level = levelName(g_, title, levelId);
        t.players = joined(jfield(where, "players", Json::array()), " · ");
    }
    t.reply = jget<bool>(c, "reply", false);
    t.hidden = jget<bool>(c, "hidden", false);
    t.reports = reportsLine(jget<int>(c, "report_count", 0), strings(jfield(c, "reasons", Json::array())));
    t.body = jstr(c, "body");
    t.keepLabel = t.hidden ? "\x1F" "modération|Rétablir" : "Garder";
    t.removeLabel = "Supprimer…";
    t.expandLabel = "Afficher tout";
    t.foldLabel = "Réduire";
    t.hiddenLabel = "Masqué";
    return t;
}

RecordTexts AdminModeration::recordTexts(const Json& r) const {
    RecordTexts t;
    t.player = jstr(jfield(r, "player", Json()), "username", "?");
    t.level = levelName(g_, jstr(r, "level_name"), jstr(r, "level_id"));
    RunCategory cat;
    t.category = categoryFromId(jstr(r, "category"), cat) ? categoryLabel(cat) : jstr(r, "category");
    t.time = formatRunTime(jget<int64_t>(r, "time_ms", 0));
    t.date = stamp(jstr(r, "created_at"));
    const std::string status = jstr(r, "verification_status");
    const std::string notes = jstr(r, "notes");
    if (status == "VERIFIED") {
        t.state = "Validé le " + stamp(jstr(r, "verified_at"));
    } else if (status == "REJECTED") {
        // Translated here, the administrator's reason as written: the lines are drawn as they are.
        bool mine = false;
        const std::string why = rejectionText(jstr(r, "rejection_reason"), &mine);
        t.state = i18n::tr("Rejeté") + (i18n::language() == Language::French ? " : " : ": ") + (mine ? why : i18n::tr(why));
        t.stateVerbatim = true;
    } else {
        t.state = notes.empty() ? std::string("En attente de vérification.") : notes;
    }
    const Json replay = jfield(r, "replay", Json());
    const Json analysis = jfield(r, "analysis", Json());
    if (!replay.is_object()) {
        t.analysis = "Aucun replay reçu : rien à regarder.";
    } else if (!analysis.is_object()) {
        t.analysis = "Replay reçu, pas encore analysé par le serveur.";
    } else {
        const std::vector<std::string> reasons = strings(jfield(analysis, "reasons", Json::array()));
        if (jget<bool>(analysis, "ok", false) && reasons.empty()) {
            t.analysis = "Analyse du replay : conforme.";
        } else {
            std::string list;
            for (const std::string& x : reasons) list += (list.empty() ? "" : " · ") + x;
            t.analysis = "Analyse du replay : " + (list.empty() ? std::string("non conforme") : list);
            t.analysisBad = true;
        }
    }
    if (replay.is_object()) t.watchLabel = "Regarder le replay";
    if (status == "PENDING") {
        t.rejectLabel = "Rejeter…";
        t.verifyLabel = "\x1F" "record|Valider";
    }
    return t;
}

const CommentLayout& AdminModeration::commentRow(const Json& c, float w) {
    const std::string id = jstr(c, "id");
    const bool ex = expanded_.count(id) > 0;
    char key[96];
    std::snprintf(key, sizeof key, "%.1f|%.4f|%s|%d", w, g_.ui.scale(), i18n::code(i18n::language()), ex ? 1 : 0);
    CachedComment& e = commentCache_[id];
    if (e.key != key) {
        e.key = key;
        e.layout = commentLayout(g_.ui, 0.0f, 0.0f, w, commentTexts(c), ex);
    }
    return e.layout;
}

const RecordLayout& AdminModeration::recordRow(const Json& r, float w) {
    char key[96];
    std::snprintf(key, sizeof key, "%.1f|%.4f|%s", w, g_.ui.scale(), i18n::code(i18n::language()));
    CachedRecord& e = recordCache_[jstr(r, "id")];
    if (e.key != key) {
        e.key = key;
        e.layout = recordLayout(g_.ui, 0.0f, 0.0f, w, recordTexts(r));
    }
    return e.layout;
}

// ------------------------------------------------------------------ drawing

void AdminModeration::tip(const std::string& key, const Rect& r, const std::string& text) {
    UIContext& ui = g_.ui;
    if (ui.mouseOver(r) || (!ui.usingPointer() && ui.focused(key))) {
        tooltip_ = text;
        tooltipAt_ = r;
    }
}

void AdminModeration::draw(const Rect& in) {
    UIContext& ui = g_.ui;
    tooltip_.clear();
    ui.pushId("moderation");
    const bool records = view_ == View::Records;
    const std::vector<std::string> views = {
        reported_ >= 0 ? "Commentaires signalés (" + std::to_string(reported_) + ")" : std::string("Commentaires signalés"),
        recordsPending_ >= 0 ? "Records à vérifier (" + std::to_string(recordsPending_) + ")" : std::string("Records à vérifier"),
    };
    std::vector<std::string> filters;
    if (records) filters = {"En attente", "Validés", "Rejetés"};
    std::string info;
    if (!records && commentsLoaded_) {
        const int n = commentsTotal_, h = std::max(0, hiddenCount_);
        info = std::to_string(n) + (n > 1 ? " commentaires signalés" : " commentaire signalé");
        if (h > 0) info += " · " + std::to_string(h) + (h > 1 ? " masqués aux joueurs" : " masqué aux joueurs");
        if (n > static_cast<int>(comments_.size()) && !comments_.empty()) info += " · les " + std::to_string(comments_.size()) + " premiers";
    } else if (records && recordsLoaded_) {
        const int n = recordsTotal_;
        info = status_ == 0   ? std::to_string(n) + (n > 1 ? " records en attente de vérification" : " record en attente de vérification")
               : status_ == 1 ? std::to_string(n) + (n > 1 ? " records validés" : " record validé")
                              : std::to_string(n) + (n > 1 ? " records rejetés" : " record rejeté");
    }
    const bool paging = records && recordsLoaded_ && (offset_ > 0 || more_);
    std::string page;
    if (paging && !records_.empty())
        page = std::to_string(offset_ + 1) + " à " + std::to_string(offset_ + static_cast<int>(records_.size())) + " sur " + std::to_string(recordsTotal_);
    const HeadLayout L = headLayout(ui, in, views, "Actualiser", filters, info, paging, "Précédents", "Suivants", page);

    for (size_t i = 0; i < views.size(); ++i) {
        UIContext::ButtonStyle st;
        st.small = true;
        st.selected = static_cast<int>(i) == (records ? 1 : 0);
        st.fontSize = L.viewSize;
        if (cframe::button(ui, "view" + std::to_string(i), L.views[i], views[i], st) && static_cast<int>(i) != (records ? 1 : 0)) {
            view_ = i == 0 ? View::Comments : View::Records;
            if (view_ == View::Comments && !commentsLoaded_ && !commentsBusy_) loadComments();
            if (view_ == View::Records && !recordsLoaded_ && !recordsBusy_) loadRecords(0);
        }
    }
    {
        UIContext::ButtonStyle st;
        st.small = true;
        st.fontSize = L.refreshSize;
        st.enabled = !(records ? recordsBusy_ : commentsBusy_);
        if (cframe::button(ui, "refresh", L.refresh, "Actualiser", st)) {
            loadSummary();
            if (records) loadRecords(offset_);
            else loadComments();
        }
    }
    for (size_t i = 0; i < L.filters.size(); ++i) {
        UIContext::ButtonStyle st;
        st.small = true;
        st.selected = static_cast<int>(i) == status_;
        st.fontSize = L.filterSize;
        if (cframe::button(ui, "status" + std::to_string(i), L.filters[i], filters[i], st) && static_cast<int>(i) != status_) {
            status_ = static_cast<int>(i);
            records_ = Json::array();
            recordsLoaded_ = false;
            recordsError_.clear();
            more_ = false;
            offset_ = 0;
            loadRecords(0);
        }
    }
    drawText(ui, L.info, {}, ui.theme().textDim, FontFace::Body);

    if (records) {
        if (!drawState(L.list, recordsLoaded_, recordsBusy_, recordsError_,
                       status_ == 0   ? "Aucun record en attente de vérification."
                       : status_ == 1 ? "Aucun record validé."
                                      : "Aucun record rejeté.",
                       true))
            drawRecords(L.list);
    } else if (!drawState(L.list, commentsLoaded_, commentsBusy_, commentsError_, "Aucun commentaire signalé.", false)) {
        drawComments(L.list);
    }

    if (paging) {
        drawText(ui, L.page, {}, ui.theme().textDim, FontFace::Body);
        UIContext::ButtonStyle st;
        st.small = true;
        st.fontSize = 15;
        st.enabled = !recordsBusy_ && offset_ > 0;
        if (cframe::button(ui, "prev", L.prev, "Précédents", st)) loadRecords(std::max(0, offset_ - kPage));
        st.enabled = !recordsBusy_ && more_;
        // The records decided on this page left the queue: the next ones start after those still shown.
        if (cframe::button(ui, "next", L.next, "Suivants", st)) loadRecords(offset_ + static_cast<int>(records_.size()));
    }
    ui.popId();
}

bool AdminModeration::drawState(const Rect& list, bool loaded, bool busy, const std::string& error, const std::string& empty, bool records) {
    UIContext& ui = g_.ui;
    std::string text;
    bool retry = false;
    if (!loaded) {
        if (!error.empty() && !busy) {
            text = error;
            retry = true;
        } else {
            text = "Chargement…";
        }
    } else if (records ? records_.empty() : comments_.empty()) {
        text = busy ? std::string("Chargement…") : empty;
    } else {
        return false;
    }
    const float tw = std::min(list.w - ui.s(40), ui.s(760));
    const std::vector<std::string> lines = raidui::wrap(ui, text, FontFace::Body, 18, tw, 3);
    const float lh = ui.s(26);
    float y = list.y + ui.s(30);
    {
        i18n::Verbatim v(true);  // wrapped from the text as shown
        for (const std::string& l : lines) {
            ui.label(l, {list.center().x, y + lh * 0.5f}, 18, retry ? ui.theme().danger : ui.theme().textDim, Align::Center, FontFace::Body, VAlign::Middle);
            y += lh;
        }
    }
    if (retry) {
        UIContext::ButtonStyle st;
        st.small = true;
        st.fontSize = 15;
        const float bw = buttonWidth(ui, "Réessayer", 15, list.w);
        if (cframe::button(ui, "retry", {list.center().x - bw * 0.5f, y + ui.s(14), bw, ui.s(44)}, "Réessayer", st)) {
            loadSummary();
            if (records) loadRecords(offset_);
            else loadComments();
        }
    }
    return true;
}

void AdminModeration::drawComments(const Rect& list) {
    UIContext& ui = g_.ui;
    const float gap = ui.s(8), w = list.w - ui.s(16);
    float content = 0.0f;
    for (const Json& c : comments_) content += commentRow(c, w).h + gap;
    ui.beginScroll("comments", list, content);
    float y = list.y - ui.scrollOffset();
    for (const Json& c : comments_) {
        const CommentLayout& L = commentRow(c, w);
        drawComment(c, L, {list.x, y});
        y += L.h + gap;
    }
    ui.endScroll();
    if (later_) std::exchange(later_, nullptr)();
}

void AdminModeration::drawComment(const Json& c, const CommentLayout& L, Vec2 o) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const std::string id = jstr(c, "id");
    const bool hidden = jget<bool>(c, "hidden", false);
    const Rect card = L.card.translated(o);
    art.panel(card, ui.s(8), hidden ? kCardHidden : kCard);
    if (hidden) art.rim(card, ui.s(8), ui.theme().danger.withAlphaF(0.55f), ui.s(1.2f));
    drawText(ui, L.author, o, ui.theme().text, FontFace::Bold);
    drawText(ui, L.date, o, ui.theme().textDim, FontFace::Body);
    for (size_t i = 0; i < L.where.size(); ++i) drawText(ui, L.where[i], o, L.where[i].shown == "·" ? ui.theme().textDim : ui.theme().accent, FontFace::Body);
    if (L.hiddenPill.w > 0.0f) {
        const Rect p = L.hiddenPill.translated(o);
        art.panel(p, p.h * 0.5f, ui.theme().danger.withAlphaF(0.18f));
        art.rim(p, p.h * 0.5f, ui.theme().danger, ui.s(1));
        drawText(ui, L.hiddenText, o, ui.theme().danger, FontFace::Bold);
    }
    drawText(ui, L.reports, o, ui.theme().warm, FontFace::Body);
    drawLines(ui, L.body, {card.x + ui.s(14), L.bodyY + o.y}, L.bodySize, L.bodyLineH, ui.theme().text, true);

    UIContext::ButtonStyle st;
    st.small = true;
    st.fontSize = L.buttonSize;
    const bool idle = acting_.empty() && dialog_ == Dialog::None;
    if (L.foldable && L.toggle.w > 0.0f) {
        if (cframe::button(ui, "fold" + id, L.toggle.translated(o), L.toggleLabel, st)) {
            if (expanded_.count(id)) expanded_.erase(id);
            else expanded_.insert(id);
        }
    }
    UIContext::ButtonStyle keep = st;
    keep.enabled = idle;
    const std::string keepLabel = hidden ? "\x1F" "modération|Rétablir" : "Garder";
    if (cframe::button(ui, "keep" + id, L.keep.translated(o), keepLabel, keep)) later_ = [this, c] { moderateComment(c, "restore"); };
    tip("keep" + id, L.keep.translated(o),
        hidden ? "Le commentaire redevient visible pour tous ; ses signalements sont effacés. Inscrit au Journal."
               : "Le commentaire reste visible ; ses signalements sont effacés. Inscrit au Journal.");
    UIContext::ButtonStyle del = st;
    del.danger = true;
    del.enabled = idle;
    if (cframe::button(ui, "remove" + id, L.remove.translated(o), "Supprimer…", del)) {
        target_ = c;
        dialogError_.clear();
        dialog_ = Dialog::RemoveComment;
        focusDialog_ = true;
    }
    tip("remove" + id, L.remove.translated(o), "Le commentaire disparaît pour tout le monde, après une confirmation. Inscrit au Journal.");
}

void AdminModeration::drawRecords(const Rect& list) {
    UIContext& ui = g_.ui;
    const float gap = ui.s(8), w = list.w - ui.s(16);
    float content = 0.0f;
    for (const Json& r : records_) content += recordRow(r, w).h + gap;
    ui.beginScroll("records" + std::to_string(status_), list, content);
    float y = list.y - ui.scrollOffset();
    for (const Json& r : records_) {
        const RecordLayout& L = recordRow(r, w);
        drawRecord(r, L, {list.x, y});
        y += L.h + gap;
    }
    ui.endScroll();
    if (later_) std::exchange(later_, nullptr)();
}

void AdminModeration::drawRecord(const Json& r, const RecordLayout& L, Vec2 o) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const std::string id = jstr(r, "id");
    const Rect card = L.card.translated(o);
    art.panel(card, ui.s(8), kCard);
    drawText(ui, L.player, o, ui.theme().text, FontFace::Bold);
    drawText(ui, L.level, o, ui.theme().accent, FontFace::Body);
    drawText(ui, L.category, o, ui.theme().warm, FontFace::Bold);
    drawText(ui, L.time, o, ui.theme().text, FontFace::Bold);
    drawText(ui, L.date, o, ui.theme().textDim, FontFace::Body);
    const std::string status = jstr(r, "verification_status");
    const Color stateColor = status == "REJECTED" ? ui.theme().danger : status == "VERIFIED" ? ui.theme().success : ui.theme().textDim;
    drawLines(ui, L.state, {card.x + ui.s(14), L.stateY + o.y}, L.lineSize, L.lineH, stateColor, false);
    const Json analysis = jfield(r, "analysis", Json());
    const bool bad = analysis.is_object() && (!jget<bool>(analysis, "ok", false) || !jfield(analysis, "reasons", Json::array()).empty());
    drawLines(ui, L.analysis, {card.x + ui.s(14), L.analysisY + o.y}, L.lineSize, L.lineH, bad ? ui.theme().warm : ui.theme().textDim, false);

    UIContext::ButtonStyle st;
    st.small = true;
    st.fontSize = L.buttonSize;
    if (L.watch.w > 0.0f) {
        if (cframe::button(ui, "watch" + id, L.watch.translated(o), "Regarder le replay", st)) g_.app.pushScene(makeReplayViewer(g_, id));
        tip("watch" + id, L.watch.translated(o), "Le replay envoyé avec ce record, même s'il n'est pas encore vérifié (marqué comme tel).");
    }
    const bool idle = acting_.empty() && dialog_ == Dialog::None;
    if (L.reject.w > 0.0f) {
        UIContext::ButtonStyle no = st;
        no.danger = true;
        no.enabled = idle;
        if (cframe::button(ui, "reject" + id, L.reject.translated(o), "Rejeter…", no)) {
            target_ = r;
            reason_.clear();
            dialogError_.clear();
            dialog_ = Dialog::RejectRecord;
            focusDialog_ = true;
        }
        tip("reject" + id, L.reject.translated(o), "Le record ne compte pas au classement, avec un motif si vous le voulez. Inscrit au Journal.");
    }
    if (L.verify.w > 0.0f) {
        UIContext::ButtonStyle ok = st;
        ok.primary = true;
        ok.enabled = idle;
        if (cframe::button(ui, "verify" + id, L.verify.translated(o), "\x1F" "record|Valider", ok)) later_ = [this, r] { reviewRecord(r, "VERIFIED", ""); };
        tip("verify" + id, L.verify.translated(o), "Le record compte au classement : meilleurs temps, rangs et confiance du compte mis à jour. Inscrit au Journal.");
    }
}

void AdminModeration::drawModal() {
    if (dialog_ == Dialog::None) return;
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    ui.dim(Color{2, 4, 12, 175});
    const bool remove = dialog_ == Dialog::RemoveComment;
    DialogTexts t;
    if (remove) {
        const CommentTexts c = commentTexts(target_);
        t.title = "Supprimer ce commentaire ?";
        t.intro = "Le commentaire de " + c.author +
                  " disparaît pour tout le monde (avec des réponses, il reste affiché comme « supprimé »). Le Journal garde la trace et un extrait.";
        t.excerpt = c.body;
        t.ok = "Supprimer";
    } else {
        const RecordTexts r = recordTexts(target_);
        t.title = "Rejeter ce record ?";
        t.intro = "Le record de " + r.player + " sur « " + r.level + " » (" + r.category + ", " + r.time +
                  ") ne comptera pas au classement. Le Journal garde la trace et le motif.";
        t.caption = "Motif (facultatif, 200 caractères au plus)";
        t.placeholder = "Raccourci impossible, replay incohérent…";
        t.ok = "Rejeter";
    }
    t.cancel = "Annuler";
    const DialogLayout L = dialogLayout(ui, t);
    cframe::panel(ui, L.box, true, 18);
    art.rim(L.box, ui.s(18), ui.theme().danger, ui.s(1.5f));
    ui.pushId("admin/moderation/modal");
    if (focusDialog_) {
        ui.setFocus(remove ? "cancel" : "reason");
        focusDialog_ = false;
    }
    drawText(ui, L.title, {}, ui.theme().text, FontFace::Title);
    drawLines(ui, L.intro, {L.box.x + ui.s(30), L.introY}, L.introSize, L.introLineH, ui.theme().textDim, false);
    if (L.excerptBox.w > 0.0f) {
        art.panel(L.excerptBox, ui.s(8), Color{10, 16, 36, 235});
        art.rim(L.excerptBox, ui.s(8), ui.theme().border, ui.s(1));
        drawLines(ui, L.excerpt, {L.excerptBox.x + ui.s(12), L.excerptBox.y + ui.s(8)}, L.excerptSize, L.excerptLineH, ui.theme().text, true);
    }
    if (!remove) {
        drawText(ui, L.caption, {}, ui.theme().textDim, FontFace::Body);
        ui.textField("reason", L.field, reason_, t.placeholder, 200);
    }
    if (!dialogError_.empty()) {
        const Text e = fitText(ui, dialogError_, FontFace::Body, 15, L.error.w, L.error.x, L.error.center().y, false, 0.75f);
        drawText(ui, e, {}, ui.theme().danger, FontFace::Body);
    }
    UIContext::ButtonStyle ok;
    ok.danger = true;
    ok.fontSize = L.buttonSize;
    ok.enabled = !dialogBusy_;
    UIContext::ButtonStyle no;
    no.fontSize = L.buttonSize;
    const bool go = cframe::button(ui, "ok", L.ok, t.ok, ok);
    const bool cancel = cframe::button(ui, "cancel", L.cancel, t.cancel, no) || (ui.backPressed() && !ui.editingText());
    ui.popId();
    if (cancel && !dialogBusy_) {
        dialog_ = Dialog::None;
        return;
    }
    if (!go || !ok.enabled) return;
    if (remove) {
        moderateComment(target_, "remove");
        return;
    }
    // The reason as typed, trimmed (the server checks it again: 200 characters, no control character).
    std::string why = reason_;
    const size_t a = why.find_first_not_of(" \t"), b = why.find_last_not_of(" \t");
    why = a == std::string::npos ? std::string() : why.substr(a, b - a + 1);
    reviewRecord(target_, "REJECTED", why);
}

void AdminModeration::drawTooltip() {
    if (tooltip_.empty() || dialog_ != Dialog::None) return;
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const TooltipLayout t = tooltipLayout(ui, tooltipAt_, tooltip_);
    art.panel(t.box, ui.s(8), Color{8, 12, 28, 250});
    art.rim(t.box, ui.s(8), ui.theme().warm, ui.s(1.5f));
    ui.labelWrapped(tooltip_, {t.text.x, t.text.y}, t.text.w, t.size, ui.theme().text);
}

// ------------------------------------------------------------------ Journal

std::string AdminModeration::journalText(const Json& e, bool* removal) {
    const std::string action = jstr(e, "action");
    const bool restored = action == "admin_comment_restored", removed = action == "admin_comment_removed";
    const bool verified = action == "admin_record_verified", rejected = action == "admin_record_rejected";
    if (!restored && !removed && !verified && !rejected) return "";
    if (removal) *removal = removed || rejected;
    const Json target = jfield(e, "target", Json());
    const bool gone = !target.is_object();  // the player's account deleted since
    const std::string who = gone ? std::string() : jstr(target, "username", "?");
    const Json m = jfield(e, "moderation", Json());
    // Each part translated on its own; the player's words (an excerpt, an administrator's reason) added as written.
    const bool french = i18n::language() == Language::French;
    auto quoted = [&](const std::string& s) { return french ? "« " + s + " »" : "\"" + s + "\""; };
    std::string out;
    if (restored || removed) {
        const Json c = jfield(m, "comment", Json());
        const std::string kind = jstr(c, "kind"), players = joined(jfield(c, "players", Json::array()), " · ");
        const std::string title = jstr(c, "level_title", jstr(c, "level_id", "?"));
        std::string place;
        if (kind == "community") place = jstr(c, "level_title").empty() ? std::string("un niveau communautaire supprimé") : "le niveau communautaire « " + title + " »";
        else if (kind == "level") place = "le niveau officiel « " + title + " »";
        else if (kind == "run") place = "une course de " + players + " sur « " + title + " »";
        else if (kind == "race") place = "une course à la vérification de " + players + " sur « " + title + " »";
        else if (kind == "coop") place = "une course en équipe de " + players + " sur « " + title + " »";
        else place = "un fil inconnu";
        std::string sentence;
        if (restored) sentence = gone ? "a rétabli le commentaire d'un compte supprimé sur " + place : "a rétabli le commentaire de " + who + " sur " + place;
        else sentence = gone ? "a supprimé le commentaire d'un compte supprimé sur " + place : "a supprimé le commentaire de " + who + " sur " + place;
        out = i18n::tr(sentence);
        if (const int count = jget<int>(c, "report_count", 0); count > 0)
            out += " · " + i18n::tr(moderationui::reportsLine(count, strings(jfield(c, "reasons", Json::array()))));
        if (const std::string ex = jstr(c, "excerpt"); !ex.empty()) out += " · " + quoted(ex);
    } else {
        const Json r = jfield(m, "record", Json());
        RunCategory cat;
        const std::string category = categoryFromId(jstr(r, "category"), cat) ? std::string(categoryLabel(cat)) : jstr(r, "category", "?");
        const std::string run = "« " + jstr(r, "level_name", jstr(r, "level_id", "?")) + " » (" + category + ", " + formatRunTime(jget<int64_t>(r, "time_ms", 0)) + ")";
        std::string sentence;
        if (verified) sentence = gone ? "a validé le record d'un compte supprimé sur " + run : "a validé le record de " + who + " sur " + run;
        else sentence = gone ? "a rejeté le record d'un compte supprimé sur " + run : "a rejeté le record de " + who + " sur " + run;
        out = i18n::tr(sentence);
        if (const std::string why = jstr(e, "reason"); !why.empty()) out += " · " + i18n::tr("Motif") + (french ? " : " : ": ") + quoted(why);
    }
    return i18n::keep(out);
}

}  // namespace cosmic
