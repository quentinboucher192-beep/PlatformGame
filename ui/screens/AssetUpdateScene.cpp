#include "ui/screens/AssetUpdateScene.h"

#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <format>
#include <future>
#include <map>
#include <mutex>
#include <set>
#include <unordered_map>

#include "engine/animation/Animation.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Tasks.h"
#include "engine/core/WorkerResult.h"
#include "engine/input/InputManager.h"
#include "game/GameServices.h"
#include "game/content/AssetCatalog.h"
#include "game/online/EnemyChanges.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace assetupdate {

namespace {

/// The largest size (unscaled) at which `t` wrapped at `width` stays within `maxH` pixels, never below `minSize`.
float fitWrapped(UIContext& ui, const std::string& t, float size, float width, float maxH, float minSize) {
    if (t.empty()) return size;
    while (size > minSize && ui.text().measureWrapped(t, FontFace::Body, ui.s(size), width).y > maxH) size -= 0.5f;
    return size;
}

float wrappedH(UIContext& ui, const std::string& t, float size, float width) {
    return t.empty() ? 0.0f : ui.text().measureWrapped(t, FontFace::Body, ui.s(size), width).y;
}

/// The textures' card: the counter, « Avant » / « Après » over their pictures, the caption.
void texturesCard(UIContext& ui, const Texts& t, Layout& L) {
    const float cpad = ui.s(14), cx = L.card.x + cpad, cw = L.card.w - 2 * cpad;
    float cy = L.card.y + cpad;
    L.counterSize = ui.fitFont(t.counter, FontFace::Body, 15, cw, 0.75f);
    L.counterShown = ui.elide(t.counter, FontFace::Body, L.counterSize, cw);
    const float counterH = ui.s(15) * 1.4f;
    L.counter = {cx, cy, cw, counterH};
    cy += counterH + ui.s(8);
    const float labelH = ui.s(L.labelSize) * 1.4f;
    L.captionSize = 13;
    const float captionH = ui.s(L.captionSize) * 1.4f;
    const float arrowW = ui.s(36);
    const float boxW = (cw - arrowW) * 0.5f;
    const float boxH = std::max(ui.s(40), L.card.bottom() - cpad - captionH - ui.s(8) - (cy + labelH + ui.s(4)));
    L.beforeLabel = {cx, cy, boxW, labelH};
    L.afterLabel = {cx + boxW + arrowW, cy, boxW, labelH};
    cy += labelH + ui.s(4);
    L.beforeBox = {cx, cy, boxW, boxH};
    L.afterBox = {cx + boxW + arrowW, cy, boxW, boxH};
    L.arrow = {cx + boxW, cy + boxH * 0.5f - ui.s(12), arrowW, ui.s(24)};
    cy += boxH + ui.s(8);
    L.caption = {cx, cy, cw, captionH};
    L.captionShown = ui.elide(t.caption, FontFace::Body, L.captionSize, cw);
}

/// The height an entity's card needs to show everything (its values at their full size).
float entityCardNeed(UIContext& ui, const EntityCard& e, float cardW) {
    const float cpad = ui.s(16), cw = cardW - 2 * cpad;
    float h = 2 * cpad + ui.s(19) * 1.3f + (e.category.empty() ? 0.0f : ui.s(13) * 1.4f) + ui.s(10) + ui.s(12) * 1.6f + ui.s(4);
    if (!e.message.empty()) h += std::min(ui.s(14) * 1.35f * 3.0f, wrappedH(ui, e.message, 14, cw)) + ui.s(8);
    h += ui.s(15) * 1.6f * static_cast<float>(e.stats.size());
    if (!e.other.empty()) h += std::min(ui.s(13) * 1.35f * 2.0f, wrappedH(ui, e.other, 13, cw)) + ui.s(8);
    if (!e.recordsHead.empty()) {
        const float lh = ui.s(13) * 1.4f;
        const bool oneLine = ui.text().measure(e.recordsHead, FontFace::Body, ui.s(13)).x + ui.s(6) +
                                 ui.text().measure(e.recordsValue, FontFace::Bold, ui.s(13)).x <=
                             cw;
        h += ui.s(10) + (oneLine ? lh : 2.0f * lh) + ui.s(2) + std::min(ui.s(13) * 1.35f * 2.0f, wrappedH(ui, e.recordsTail, 13, cw));
    }
    return h + ui.s(8);
}

/// The entities' card: the name and category, « CE QUI CHANGE » (heading, message, values), the other changes and
/// the records line at its bottom. The values that do not fit: the unchanged ones left out first, then the last
/// changes (counted on the « more » line).
void entityCard(UIContext& ui, const Texts& t, Layout& L) {
    const EntityCard& e = t.entity;
    const float cpad = ui.s(16), cx = L.card.x + cpad, cw = L.card.w - 2 * cpad;
    const float bottom = L.card.bottom() - cpad;
    float cy = L.card.y + cpad;
    {
        i18n::Verbatim name(e.verbatim);  // an entity made online: its name as written
        L.entNameSize = ui.fitFont(e.name, FontFace::Bold, 19, cw, 0.7f);
        L.entNameShown = ui.elide(e.name, FontFace::Bold, L.entNameSize, cw);
    }
    const float nameH = ui.s(19) * 1.3f;
    L.entName = {cx, cy, cw, nameH};
    cy += nameH;
    if (!e.category.empty()) {
        const float catH = ui.s(L.entCategorySize) * 1.4f;
        L.entCategoryShown = ui.elide(e.category, FontFace::Body, L.entCategorySize, cw);
        L.entCategory = {cx, cy, cw, catH};
        cy += catH;
    }
    cy += ui.s(10);

    // From the bottom: the records line, then the other changes.
    float low = bottom;
    if (!e.recordsHead.empty()) {
        const float lh = ui.s(L.recordsSize) * 1.4f;
        const float headW = ui.text().measure(e.recordsHead, FontFace::Body, ui.s(L.recordsSize)).x;
        const float valueW = ui.text().measure(e.recordsValue, FontFace::Bold, ui.s(L.recordsSize)).x;
        const bool oneLine = headW + ui.s(6) + valueW <= cw;
        const float tailMax = ui.s(13) * 1.35f * 2.0f;
        L.recordsTailSize = fitWrapped(ui, e.recordsTail, 13, cw, tailMax, 10);
        const float tailH = std::min(tailMax, wrappedH(ui, e.recordsTail, L.recordsTailSize, cw));
        const float blockH = (oneLine ? lh : 2.0f * lh) + (tailH > 0.0f ? ui.s(2) + tailH : 0.0f);
        float ry = bottom - blockH;
        L.recordsHeadShown = ui.elide(e.recordsHead, FontFace::Body, L.recordsSize, cw);
        L.recordsValueShown = ui.elide(e.recordsValue, FontFace::Bold, L.recordsSize, oneLine ? valueW + 1.0f : cw);
        const float hw = std::min(headW, cw);
        L.recordsHead = {cx, ry, hw, lh};
        if (oneLine) {
            L.recordsValue = {cx + hw + ui.s(6), ry, valueW, lh};
        } else {
            ry += lh;
            L.recordsValue = {cx, ry, std::min(valueW, cw), lh};
        }
        ry += lh;
        if (tailH > 0.0f) L.recordsTail = {cx, ry + ui.s(2), cw, tailH};
        low = bottom - blockH - ui.s(10);
    }
    if (!e.other.empty()) {
        const float otherMax = ui.s(13) * 1.35f * 2.0f;
        L.otherSize = fitWrapped(ui, e.other, 13, cw, otherMax, 10);
        const float oh = std::min(otherMax, wrappedH(ui, e.other, L.otherSize, cw));
        L.other = {cx, low - oh, cw, oh};
        low = L.other.y - ui.s(8);
    }

    // The heading and the two value columns (as wide as their widest value).
    const bool values = !e.stats.empty();
    L.statSize = 15;
    float valW = 0.0f;
    if (values) {
        for (const Stat& s : e.stats)
            for (const std::string* v : {&s.before, &s.after}) L.statSize = std::min(L.statSize, ui.fitFont(*v, FontFace::Bold, 15, cw * 0.22f, 0.6f));
        valW = std::max(ui.text().measure(e.before, FontFace::Bold, ui.s(L.headingSize)).x, ui.text().measure(e.after, FontFace::Bold, ui.s(L.headingSize)).x);
        for (const Stat& s : e.stats) {
            valW = std::max(valW, ui.text().measure(s.before, FontFace::Body, ui.s(L.statSize)).x);
            valW = std::max(valW, ui.text().measure(s.after, FontFace::Bold, ui.s(L.statSize)).x);
        }
        valW += ui.s(8);
    }
    const float arrowW = ui.s(26);
    const float labelW = values ? cw - 2.0f * valW - arrowW - ui.s(12) : cw;
    const float headH = ui.s(12) * 1.6f;
    L.heading = {cx, cy, labelW, headH};
    L.headingSize = ui.fitFont(e.heading, FontFace::Bold, 12, labelW, 0.7f);
    if (values) {
        L.colAfter = {cx + cw - valW, cy, valW, headH};
        L.colBefore = {L.colAfter.x - arrowW - valW, cy, valW, headH};
    }
    cy += headH + ui.s(4);
    if (!e.message.empty()) {
        const float mMax = ui.s(14) * 1.35f * 3.0f;
        L.messageSize = fitWrapped(ui, e.message, 14, cw, mMax, 10);
        const float mh = std::min(mMax, wrappedH(ui, e.message, L.messageSize, cw));
        L.message = {cx, cy, cw, mh};
        cy += mh + ui.s(8);
    }
    if (!values) return;
    const float rowH = ui.s(L.statSize) * 1.6f;
    const int n = static_cast<int>(e.stats.size());
    const int room = std::max(0, static_cast<int>(std::floor((low - cy) / rowH)));
    std::vector<int> shown;
    if (n <= room) {
        for (int i = 0; i < n; ++i) shown.push_back(i);
    } else if (room > 0) {
        std::vector<int> changed;
        for (int i = 0; i < n; ++i)
            if (e.stats[static_cast<size_t>(i)].changed) changed.push_back(i);
        const int fit = room - 1;  // one line for what is not shown
        if (e.comparable && static_cast<int>(changed.size()) < n) {
            L.unchangedHidden = true;
            if (static_cast<int>(changed.size()) <= fit) {
                shown = changed;
                L.statsHidden = n - static_cast<int>(changed.size());
                L.moreText = L.statsHidden == 1 ? std::string("1 valeur inchangée non affichée") : std::format("{} valeurs inchangées non affichées", L.statsHidden);
            } else {
                shown.assign(changed.begin(), changed.begin() + fit);
                L.statsHidden = n - fit;
                const int left = static_cast<int>(changed.size()) - fit;
                L.moreText = left == 1 ? std::string("… et 1 autre changement") : std::format("… et {} autres changements", left);
            }
        } else {
            for (int i = 0; i < fit; ++i) shown.push_back(i);
            L.statsHidden = n - fit;
            if (e.comparable)  // every value changes: the last changes counted
                L.moreText = L.statsHidden == 1 ? std::string("… et 1 autre changement") : std::format("… et {} autres changements", L.statsHidden);
            else
                L.moreText = L.statsHidden == 1 ? std::string("… et 1 autre valeur") : std::format("… et {} autres valeurs", L.statsHidden);
        }
    } else {
        L.statsHidden = n;
    }
    float y = cy;
    for (int i : shown) {
        StatLayout S;
        S.index = i;
        S.label = {cx, y, labelW, rowH};
        S.before = {L.colBefore.x, y, valW, rowH};
        S.arrow = {L.colBefore.right(), y, arrowW, rowH};
        S.after = {L.colAfter.x, y, valW, rowH};
        S.labelShown = ui.elide(e.stats[static_cast<size_t>(i)].label, FontFace::Body, L.statSize, labelW);
        L.stats.push_back(std::move(S));
        y += rowH;
    }
    if (!L.moreText.empty()) {
        L.more = {cx, y, cw, rowH};
        L.moreShown = ui.elide(L.moreText, FontFace::Body, L.statSize, cw);
    }
}

}  // namespace

Layout layout(UIContext& ui, const Texts& t, int firstRow) {
    Layout L;
    const float W = ui.screenW(), H = ui.screenH();
    const float pw = std::min(W - ui.s(48), ui.s(1120));
    const float pad = ui.s(24), inner = pw - 2 * pad, gap = ui.s(16);

    // Header: the icon, the title, the subtitle (two lines at most).
    const float iconSide = ui.s(44);
    const float textW = inner - iconSide - ui.s(14);
    L.titleSize = ui.fitFont(t.title, FontFace::Bold, 24, textW, 0.6f);
    const float titleH = ui.s(L.titleSize) * 1.25f;
    const float subMax = ui.s(15) * 1.35f * 2.0f;
    L.subtitleSize = fitWrapped(ui, t.subtitle, 15, textW, subMax, 11);
    const float subH = std::min(subMax, wrappedH(ui, t.subtitle, L.subtitleSize, textW));
    const float headerH = std::max(iconSide, titleH + ui.s(4) + subH);
    const float tabsH = t.tabs.empty() ? 0.0f : ui.s(44);

    // Footer: the buttons at the right, the footer's text at their left (two lines at most).
    const float buttonH = ui.s(46), buttonGap = ui.s(12);
    L.buttonSize = 17;
    float buttonsW = 0.0f;
    std::vector<float> widths;
    if (!t.buttons.empty()) {
        const float room = inner * 0.62f - buttonGap * static_cast<float>(t.buttons.size() - 1);
        for (const std::string& b : t.buttons)
            L.buttonSize = std::min(L.buttonSize, ui.fitFont(b, FontFace::Bold, 17, room / static_cast<float>(t.buttons.size()) - ui.s(40), 0.6f));
        for (const std::string& b : t.buttons) {
            const float w = std::max(ui.s(t.buttons.size() == 1 ? 200 : 150), ui.text().measure(b, FontFace::Bold, ui.s(L.buttonSize)).x + ui.s(48));
            widths.push_back(w);
            buttonsW += w;
        }
        buttonsW += buttonGap * static_cast<float>(t.buttons.size() - 1);
    }
    const float footerW = inner - buttonsW - (buttonsW > 0 ? ui.s(20) : 0.0f);
    L.footerSize = fitWrapped(ui, t.footer, 14, footerW, buttonH, 10);
    const float footerTextH = std::min(buttonH, wrappedH(ui, t.footer, L.footerSize, footerW));
    const float footerH = std::max(buttonH, footerTextH);

    // The note under the body, the whole width (two lines at most).
    const float noteMax = ui.s(13) * 1.35f * 2.0f;
    L.noteSize = fitWrapped(ui, t.note, 13, inner, noteMax, 10);
    const float noteH = std::min(noteMax, wrappedH(ui, t.note, L.noteSize, inner));

    // The progress: the step and the amount on one line, the bar under them.
    const float stepLineH = ui.s(16) * 1.4f, barH = ui.s(14);
    const float progressH = stepLineH + ui.s(8) + barH;

    // The body takes what is left (420 at most, 220 at least); an entity's card no taller than what it holds.
    const float listW = std::clamp(inner * 0.34f, ui.s(250), ui.s(360));
    const float cardW = inner - listW - gap;
    float bodyMax = ui.s(420);
    if (t.body == Body::Entities) {
        const float listNeed = ui.s(52) * static_cast<float>(t.rows.size()) - ui.s(4);
        bodyMax = std::clamp(std::max(entityCardNeed(ui, t.entity, cardW), listNeed), ui.s(220), ui.s(420));
    }
    const float fixed = pad + headerH + gap + (tabsH > 0.0f ? tabsH + ui.s(12) : 0.0f) + gap + (noteH > 0.0f ? noteH + ui.s(10) : 0.0f) + progressH + gap +
                        footerH + pad;
    const float bodyH = std::clamp(H - ui.s(32) - fixed, ui.s(220), bodyMax);
    const float ph = fixed + bodyH;
    L.panel = {std::round((W - pw) * 0.5f), std::round((H - ph) * 0.5f), pw, ph};
    const float x = L.panel.x + pad;
    float y = L.panel.y + pad;

    L.icon = {x, y, iconSide, iconSide};
    const float tx = x + iconSide + ui.s(14);
    const float headTop = y + (headerH - (titleH + ui.s(4) + subH)) * 0.5f;
    L.title = {tx, headTop, textW, titleH};
    L.subtitle = {tx, headTop + titleH + ui.s(4), textW, subH};
    y += headerH + gap;
    if (tabsH > 0.0f) {
        L.tabs = {x, y, std::min(inner, ui.s(520)), tabsH};
        y += tabsH + ui.s(12);
    }

    // Body: the card at the left, the list at the right.
    L.card = {x, y, cardW, bodyH};
    L.list = {x + cardW + gap, y, listW, bodyH};
    if (t.body == Body::Entities) entityCard(ui, t, L);
    else texturesCard(ui, t, L);
    {
        L.rowH = ui.s(52);
        L.visibleRows = std::max(1, static_cast<int>(std::floor((L.list.h + ui.s(4)) / L.rowH)));
        const int n = static_cast<int>(t.rows.size());
        const int sel = std::clamp(t.selected, 0, std::max(0, n - 1));
        int first = firstRow < 0 ? sel - L.visibleRows / 2 : firstRow;
        if (sel < first) first = sel;
        if (sel >= first + L.visibleRows) first = sel - L.visibleRows + 1;
        L.firstRow = std::clamp(first, 0, std::max(0, n - L.visibleRows));
        for (int i = L.firstRow; i < n && i < L.firstRow + L.visibleRows; ++i) {
            const Row& r = t.rows[static_cast<size_t>(i)];
            RowLayout R;
            R.index = i;
            R.box = {L.list.x, L.list.y + L.rowH * static_cast<float>(i - L.firstRow), listW, L.rowH - ui.s(4)};
            float nx = R.box.x + ui.s(12);
            if (r.thumbnail) {
                const float thumb = ui.s(40);
                R.thumb = {R.box.x + ui.s(6), R.box.y + (R.box.h - thumb) * 0.5f, thumb, thumb};
                nx = R.thumb.right() + ui.s(10);
            }
            if (r.tick) {
                const float side = ui.s(20);
                R.state = {R.box.right() - ui.s(12) - side, R.box.center().y - side * 0.5f, side, side};
            } else {
                const float stateW = r.state.empty() ? 0.0f : ui.text().measure(r.state, FontFace::Bold, ui.s(R.stateSize)).x;
                R.state = {R.box.right() - ui.s(10) - stateW, R.box.y, stateW, R.box.h};
            }
            const float nw = std::max(ui.s(20), R.state.x - ui.s(8) - nx);
            {
                i18n::Verbatim asWritten(r.verbatim);  // a file's name, an entity made online's
                R.nameShown = ui.elide(r.name, FontFace::Body, R.nameSize, nw);
            }
            R.subShown = ui.elide(r.sub, FontFace::Body, R.subSize, nw);
            const float nameH = ui.s(R.nameSize) * 1.3f, subLineH = ui.s(R.subSize) * 1.3f;
            const float top = R.box.y + (R.box.h - nameH - subLineH) * 0.5f;
            R.name = {nx, top, nw, nameH};
            R.sub = {nx, top + nameH, nw, subLineH};
            L.rows.push_back(std::move(R));
        }
    }
    y += bodyH + gap;
    if (noteH > 0.0f) {
        L.note = {x, y, inner, noteH};
        y += noteH + ui.s(10);
    }

    // Progress.
    L.amountSize = 15;
    const float amountW = t.amount.empty() ? 0.0f : ui.text().measure(t.amount, FontFace::Bold, ui.s(L.amountSize)).x;
    L.amount = {x + inner - amountW, y, amountW, stepLineH};
    const float stepW = inner - amountW - (amountW > 0 ? ui.s(16) : 0.0f);
    L.stepSize = ui.fitFont(t.step, FontFace::Body, 16, stepW, 0.75f);
    L.stepShown = ui.elide(t.step, FontFace::Body, L.stepSize, stepW);
    L.step = {x, y, stepW, stepLineH};
    y += stepLineH + ui.s(8);
    L.bar = {x, y, inner, barH};
    y += barH + gap;

    // Footer.
    L.footer = {x, y + (footerH - footerTextH) * 0.5f, footerW, footerTextH};
    float bx = x + inner - buttonsW;
    for (float w : widths) {
        L.buttons.push_back({bx, y + (footerH - buttonH) * 0.5f, w, buttonH});
        bx += w + buttonGap;
    }
    return L;
}

}  // namespace assetupdate

namespace {

using Item = AssetOverrideSync::Item;
using Phase = AssetOverrideSync::Phase;

/// The first frame of the sheets (the animations of assets/animations: their « idle » clip, else their first clip), by
/// texture path; read once, on the worker.
struct FrameIndex {
    std::once_flag once;
    std::map<std::string, Rect> frames;
    void build(const fs::path& assetsDir) {
        std::call_once(once, [&] {
            std::error_code ec;
            std::vector<fs::path> files;
            for (fs::directory_iterator it(assetsDir / "animations", ec), end; !ec && it != end; it.increment(ec))
                if (it->path().extension() == ".json") files.push_back(it->path());
            std::sort(files.begin(), files.end());
            for (const fs::path& f : files) {
                const auto j = FileUtil::loadJsonIfExists(f);
                if (!j || !j->is_object()) continue;
                const std::string tex = jstr(*j, "texture");
                if (tex.empty() || frames.count(tex)) continue;
                const auto set = AnimationSet::fromJson(*j, Paths::toUtf8(f));
                if (!set) continue;
                const AnimationClip* first = set->clip("idle");
                if (!first)
                    for (const auto& [name, c] : set->clips)
                        if (!first || std::make_pair(c.row, c.start) < std::make_pair(first->row, first->start)) first = &c;
                frames[tex] = first && first->frameCount() > 0 ? set->frameRect(*first, 0)
                                                               : Rect{0, 0, static_cast<float>(set->frameWidth), static_cast<float>(set->frameHeight)};
            }
        });
    }
};

/// The pictures of the modal (before, after, thumbnails): decoded one at a time on a worker (an animation's sheet cut to
/// its first frame), made textures on the main thread.
class Pictures {
public:
    explicit Pictures(fs::path assetsDir) : assetsDir_(std::move(assetsDir)), frames_(std::make_shared<FrameIndex>()) {}
    ~Pictures() {
        if (job_.valid()) job_.wait();
    }

    /// The picture of `file` (an image of the asset `assetPath`): nullptr while it is decoded or when it cannot be.
    const Texture* get(const fs::path& file, const std::string& assetPath) {
        if (file.empty()) return nullptr;
        const std::string key = Paths::toUtf8(file);
        auto it = pics_.find(key);
        if (it != pics_.end()) return it->second.get();
        if (failed_.count(key) == 0 && std::find_if(queue_.begin(), queue_.end(), [&](const auto& q) { return q.first == key; }) == queue_.end() &&
            key != running_)
            queue_.push_back({key, assetPath});
        return nullptr;
    }
    /// The picture asked first is decoded first (the selected file's): put to the front.
    void first(const fs::path& file) {
        const std::string key = Paths::toUtf8(file);
        auto it = std::find_if(queue_.begin(), queue_.end(), [&](const auto& q) { return q.first == key; });
        if (it == queue_.end() || it == queue_.begin()) return;
        auto q = *it;
        queue_.erase(it);
        queue_.push_front(q);
    }

    void pump(Renderer& r) {
        if (job_.valid()) {
            auto done = takeIfReady(job_, "Aperçu d'une texture");
            if (!done && job_.valid()) return;  // still decoding
            if (done && done->surface) {
                // 2.151: a ×2 / ×4 file's picture at the original's logical size (the same room as before), smoothed.
                if (TexturePtr t = r.textureFromSurface(done->surface.get(), "<aperçu de texture>", done->pixelArt, done->scale)) pics_[done->key] = t;
                else failed_.insert(done->key);
            } else if (done) {
                failed_.insert(done->key);
            } else {
                failed_.insert(running_);
            }
            running_.clear();
        }
        if (pics_.size() > 48) pics_.clear();  // a long list scrolled through: only what is on screen is asked again
        if (queue_.empty()) return;
        auto [key, assetPath] = queue_.front();
        queue_.pop_front();
        running_ = key;
        const bool pixelArt = assetPath.rfind("backgrounds/", 0) != 0 && assetPath.rfind("stories/", 0) != 0;
        job_ = COSMIC_ASYNC([key, assetPath, pixelArt, frames = frames_, assets = assetsDir_]() {
            Decoded d;
            d.key = key;
            d.pixelArt = pixelArt;
            frames->build(assets);
            SDL_Surface* src = IMG_Load(key.c_str());
            if (!src) return d;
            std::shared_ptr<SDL_Surface> whole(src, SDL_DestroySurface);
            // 2.151: its scale over the installed original (a ×2 / ×4 replacement): the frame cut at that scale.
            int k = 1, ow = 0, oh = 0;
            if (ResourceManager::pngSize(assets / Paths::fromUtf8(assetPath), ow, oh)) k = std::max(1, hires::scaleOf(src->w, src->h, ow, oh));
            d.scale = k;
            auto f = frames->frames.find(assetPath);
            if (f == frames->frames.end()) {
                d.surface = whole;
                return d;
            }
            SDL_Rect crop{static_cast<int>(f->second.x) * k, static_cast<int>(f->second.y) * k, static_cast<int>(f->second.w) * k,
                          static_cast<int>(f->second.h) * k};
            crop.x = std::clamp(crop.x, 0, std::max(0, src->w - 1));
            crop.y = std::clamp(crop.y, 0, std::max(0, src->h - 1));
            crop.w = std::max(1, std::min(crop.w, src->w - crop.x));
            crop.h = std::max(1, std::min(crop.h, src->h - crop.y));
            SDL_Surface* piece = SDL_CreateSurface(crop.w, crop.h, SDL_PIXELFORMAT_RGBA32);
            if (!piece) return d;
            SDL_SetSurfaceBlendMode(src, SDL_BLENDMODE_NONE);
            if (!SDL_BlitSurface(src, &crop, piece, nullptr)) {
                SDL_DestroySurface(piece);
                return d;
            }
            d.surface.reset(piece, SDL_DestroySurface);
            return d;
        });
    }

private:
    struct Decoded {
        std::string key;
        std::shared_ptr<SDL_Surface> surface;
        bool pixelArt = true;
        int scale = 1;  // 2.151: of the file over the original
    };
    fs::path assetsDir_;
    std::shared_ptr<FrameIndex> frames_;
    std::unordered_map<std::string, TexturePtr> pics_;
    std::set<std::string> failed_;
    std::deque<std::pair<std::string, std::string>> queue_;
    std::string running_;
    std::future<Decoded> job_;
};

std::string fileNameOf(const std::string& path) {
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

/// A model translated alone, a file's name put in its slot as it is (never translated): drawn as it is (i18n::keep).
std::string withName(const char* model, const std::string& name) {
    std::string s = i18n::tr(model);
    if (const size_t at = s.find("{0}"); at != std::string::npos) s.replace(at, 3, name);
    return i18n::keep(s);
}


using Body = assetupdate::Body;
using Entity = EnemySync::Entity;
using Step = EnemySync::Step;

/// An entity's name: a native's (translated when drawn), an entity made online's (as written).
std::string entityName(const ContentDatabase& content, const Entity& e) {
    if (e.created) return e.name.empty() ? e.id : e.name;
    if (const EnemyDefinition* d = content.enemy(e.id); d && !d->name.empty()) return d->name;
    return e.id;
}

/// A wrapped text in its measured room (clipped to it: never over what follows).
void wrapped(UIContext& ui, const std::string& t, const Rect& box, float size, Color c) {
    if (t.empty() || box.h <= 0.0f) return;
    ui.r().pushClip(box);
    ui.labelWrapped(t, {box.x, box.y}, box.w, size, c);
    ui.r().popClip();
}

void drawArrow(UIContext& ui, const Rect& a, Color c) {
    const Vec2 m = a.center();
    const float w = a.w * 0.6f, h = a.h * 0.5f;
    const float bar = std::max(1.0f, ui.s(4) * std::min(1.0f, a.h / ui.s(24)));
    ui.r().fillRect({m.x - w * 0.5f, m.y - bar * 0.5f, w * 0.6f, bar}, c);
    ui.r().fillTriangle({m.x + w * 0.1f, m.y - h * 0.5f}, {m.x + w * 0.5f, m.y}, {m.x + w * 0.1f, m.y + h * 0.5f}, c);
}

/// Installed: a check mark in a round plate (the font has no « ✓ »).
void drawTick(UIContext& ui, const Rect& b, Color c) {
    Renderer& r = ui.r();
    r.fillRoundedRect(b, b.h * 0.5f, c.withAlpha(45));
    const float u = b.w / 20.0f;
    const Vec2 o = b.center();
    const float th = std::max(1.5f, 2.4f * u);
    r.drawLine({o.x - 5.0f * u, o.y + 0.5f * u}, {o.x - 1.5f * u, o.y + 4.0f * u}, c, th);
    r.drawLine({o.x - 1.5f * u, o.y + 4.0f * u}, {o.x + 5.5f * u, o.y - 4.5f * u}, c, th);
}

class AssetUpdateScene : public Scene {
public:
    explicit AssetUpdateScene(GameServices& g) : g_(g), pictures_(Paths::assetsDir()) {}
    bool isOverlay() const override { return true; }
    bool holdsNotifications() const override { return true; }
    const char* safeMomentName() const override { return "asset_update"; }
    int announcementMoment() const override { return 0; }

    void onEnter() override {
        g_.assetUpdateShown = true;
        g_.app.input().stopTextInput(g_.app.window());
        start();
        body_ = status().ent ? Body::Entities : Body::Textures;
        g_.ui.setFocus("assetupd/row0");
    }
    void onExit() override { g_.assetUpdateShown = false; }

    void update(float) override {
        start();
        const Status st = status();
        if (!closing_ && !st.tex && !st.ent) {
            closing_ = true;
            g_.app.popScene();
        }
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        pictures_.pump(g_.app.renderer());
        const Status st = status();
        if (!st.ent) body_ = Body::Textures;
        else if (!st.tex) body_ = Body::Entities;
        if ((body_ == Body::Textures && !st.tex) || (body_ == Body::Entities && !st.ent)) {
            ui.end();
            return;
        }
        const int key = st.failed() ? 1 : st.done() ? 2 : 0;
        if (key != lastKey_) {
            // The button of the new step takes the focus (Entrée / A choose it).
            if (key == 1) ui.setFocus("assetupd/retry");
            else if (key == 2) ui.setFocus("assetupd/continue");
            lastKey_ = key;
        }
        assetupdate::Texts t = texts(st);
        if (t.rows.empty()) {
            ui.end();
            return;
        }
        int& firstRow = body_ == Body::Entities ? firstEnt_ : firstTex_;
        int& selected = body_ == Body::Entities ? selEnt_ : selTex_;
        const assetupdate::Layout L = assetupdate::layout(ui, t, firstRow);
        firstRow = L.firstRow;

        Renderer& r = ui.r();
        r.fillRect({0, 0, ui.screenW(), ui.screenH()}, Color{6, 8, 20, 215});
        cframe::panel(ui, L.panel, true, 14);
        drawIcon(ui, L.icon);
        ui.label(t.title, {L.title.x, L.title.center().y}, L.titleSize, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        wrapped(ui, t.subtitle, L.subtitle, L.subtitleSize, ui.theme().textDim);

        ui.pushId("assetupd");
        if (L.tabs.w > 0 && !t.tabs.empty()) {
            int active = t.tab;
            cframe::tabs(ui, "tabs", L.tabs, t.tabs, active, t.tabBadges);
            const Body chosen = active == 0 ? Body::Entities : Body::Textures;
            if (chosen != body_) {
                body_ = chosen;
                ui.setFocus("row" + std::to_string(body_ == Body::Entities ? selEnt_ : selTex_));
            }
        }

        // The card: the entity or the file chosen.
        r.fillRoundedRect(L.card, ui.s(10), Color{10, 16, 34, 220});
        r.drawRoundedRect(L.card, ui.s(10), ui.theme().border, ui.s(1));
        if (t.body == Body::Entities) drawEntityCard(ui, t, L);
        else drawTexturesCard(ui, t, L);

        // The list.
        const int n = static_cast<int>(t.rows.size());
        for (const assetupdate::RowLayout& R : L.rows) {
            const assetupdate::Row& row = t.rows[static_cast<size_t>(R.index)];
            const std::string id = "row" + std::to_string(R.index);
            bool hovered = false;
            if (ui.hotspot(id, R.box, &hovered)) selected = R.index;
            const bool focused = ui.focused(id);
            if (focused && R.index != selected) selected = R.index;
            const bool sel = R.index == selected;
            r.fillRoundedRect(R.box, ui.s(8), sel ? Color{57, 240, 216, 34} : (hovered ? Color{255, 255, 255, 14} : Color{255, 255, 255, 6}));
            if (sel || focused) r.drawRoundedRect(R.box, ui.s(8), ui.theme().accent.withAlpha(focused ? 230 : 140), ui.s(focused ? 2.0f : 1.0f));
            if (R.thumb.w > 0 && t.body == Body::Textures) {
                const Item& it = g_.assetOverrides.items()[static_cast<size_t>(R.index)];
                const fs::path& thumbFile = it.after.empty() ? it.before : it.after;
                drawPicture(ui, R.thumb, pictures_.get(thumbFile, it.change.path), "", false, true);
            }
            {
                i18n::Verbatim asWritten(row.verbatim);
                ui.label(R.nameShown, {R.name.x, R.name.center().y}, R.nameSize, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
            }
            ui.label(R.subShown, {R.sub.x, R.sub.center().y}, R.subSize, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
            const Color tones[] = {ui.theme().textDim, ui.theme().accent, ui.theme().success, ui.theme().danger};
            const Color tone = tones[std::clamp(row.tone, 0, 3)];
            if (row.tick) drawTick(ui, R.state, tone);
            else ui.label(row.state, {R.state.right(), R.state.center().y}, R.stateSize, tone, Align::Right, FontFace::Bold, VAlign::Middle);
        }
        // Up / down through the whole list (it scrolls); past its ends the focus goes on to the buttons.
        const int focusedRow = focusedRowIndex(ui, L);
        if (focusedRow >= 0 && ui.acceptsInput()) {
            InputManager& in = ui.input();
            if (in.menuPressed(Action::MenuDown) && focusedRow + 1 < n) {
                selected = focusedRow + 1;
                ui.consumeNavigation(false, true);
                ui.setFocus("row" + std::to_string(selected));
            } else if (in.menuPressed(Action::MenuUp) && focusedRow > 0) {
                selected = focusedRow - 1;
                ui.consumeNavigation(false, true);
                ui.setFocus("row" + std::to_string(selected));
            }
        }
        // The wheel over the list moves through it too (a list longer than its room).
        if (ui.acceptsInput() && ui.mouseOver(L.list)) {
            const float wheel = ui.input().wheel();
            if (wheel != 0.0f) {
                selected = std::clamp(selected + (wheel < 0.0f ? 1 : -1), 0, n - 1);
                firstRow = std::clamp(firstRow + (wheel < 0.0f ? 1 : -1), 0, std::max(0, n - L.visibleRows));
            }
        }
        wrapped(ui, t.note, L.note, L.noteSize, ui.theme().textDim);

        // Progress: one bar for everything.
        ui.label(L.stepShown, {L.step.x, L.step.center().y}, L.stepSize, t.stepDanger ? ui.theme().danger : ui.theme().text, Align::Left,
                 FontFace::Body, VAlign::Middle);
        if (L.amount.w > 0)
            ui.label(t.amount, {L.amount.right(), L.amount.center().y}, L.amountSize, ui.theme().accent, Align::Right, FontFace::Bold, VAlign::Middle);
        r.fillRoundedRect(L.bar, L.bar.h * 0.5f, Color{18, 26, 50, 255});
        const float f = std::clamp(t.fraction, 0.0f, 1.0f);
        if (f > 0.0f) {
            Rect fill = L.bar;
            fill.w = std::max(L.bar.h, L.bar.w * f);
            r.fillRoundedRect(fill, L.bar.h * 0.5f, (t.stepDanger ? ui.theme().danger : ui.theme().accent).withAlpha(220));
        }
        r.drawRoundedRect(L.bar, L.bar.h * 0.5f, ui.theme().accent.withAlpha(150), ui.s(1.5f));

        // Footer: « Continuer », or « Réessayer » and « Jouer avec l'ancienne version ».
        wrapped(ui, t.footer, L.footer, L.footerSize, ui.theme().textDim);
        UIContext::ButtonStyle bs;
        bs.fontSize = L.buttonSize;
        if (st.failed() && L.buttons.size() == 2) {
            bs.primary = true;
            if (cframe::button(ui, "retry", L.buttons[0], t.buttons[0], bs)) {
                g_.uiSound("ui_confirm");
                retry(st);
            }
            bs.primary = false;
            if (cframe::button(ui, "old", L.buttons[1], t.buttons[1], bs)) {
                g_.uiSound("ui_back");
                keepOld(st);
            }
            if (ui.backPressed()) keepOld(st);  // Échap / B: the old version kept (nothing lost)
        } else if (L.buttons.size() == 1) {
            bs.primary = true;
            bs.enabled = st.done();
            if (cframe::button(ui, "continue", L.buttons[0], t.buttons[0], bs) && st.done()) {
                g_.uiSound("ui_confirm");
                finish(st);
            }
            if (st.done() && ui.backPressed()) finish(st);
        }
        ui.popId();
        ui.end();
    }

private:
    /// Where each update stands (`tex` / `ent`: shown).
    struct Status {
        bool tex = false, texWorking = false, texDone = false, texFailed = false;
        bool ent = false, entWorking = false, entDone = false, entFailed = false, entStalled = false;
        bool failed() const { return (tex && texFailed) || (ent && entFailed); }
        bool done() const { return (tex || ent) && (!tex || texDone) && (!ent || entDone); }
    };
    Status status() const {
        Status s;
        const Phase p = g_.assetOverrides.phase();
        s.tex = p != Phase::Idle && p != Phase::Ready;
        s.texDone = p == Phase::Done;
        s.texFailed = p == Phase::Failed;
        s.texWorking = s.tex && !s.texDone && !s.texFailed;
        const EnemySync& e = g_.enemySync;
        s.ent = e.wantsScreen() && !e.entities().empty();
        s.entStalled = e.stalled();
        s.entFailed = e.state() == EnemySync::State::Failed || s.entStalled;
        s.entDone = e.state() == EnemySync::State::Finished;
        s.entWorking = s.ent && !s.entFailed && !s.entDone;
        return s;
    }

    /// What waits starts: the textures' download, the entities' (GameServices runs it while no level is played).
    void start() {
        if (g_.assetOverrides.phase() == Phase::Ready) g_.assetOverrides.begin();
        if (g_.enemySync.state() == EnemySync::State::Waiting) g_.enemySync.open();
    }
    void retry(const Status& st) {
        if (st.tex && st.texFailed) g_.assetOverrides.retry();
        if (st.ent && st.entFailed) g_.enemySync.retry();
    }
    /// « Jouer avec l'ancienne version »: what failed or stalled stopped (what was installed stays), what is done read.
    void keepOld(const Status& st) {
        if (st.tex) {
            if (st.texFailed) g_.assetOverrides.keepOld();
            else if (st.texDone) g_.assetOverrides.finish();
        }
        if (st.ent) {
            if (st.entFailed) g_.enemySync.playOffline();
            else if (st.entDone) g_.enemySync.acknowledge();
        }
    }
    void finish(const Status& st) {
        if (st.tex && st.texDone) g_.assetOverrides.finish();
        if (st.ent && st.entDone) g_.enemySync.acknowledge();
    }

    int focusedRowIndex(UIContext& ui, const assetupdate::Layout& L) const {
        for (const assetupdate::RowLayout& R : L.rows)
            if (ui.focused("row" + std::to_string(R.index))) return R.index;
        return -1;
    }

    // ------------------------------------------------------------------ the textures

    static std::string stateText(const AssetOverrideSync& s, size_t index) {
        const Item& it = s.items()[index];
        switch (it.step) {
            case Item::Step::Waiting: return "En attente";
            case Item::Step::Downloading: {
                const uint64_t total = it.change.entry ? it.change.entry->bytes : 0;
                const uint64_t got = std::min<uint64_t>(total, s.itemBytesDone(index));
                return std::format("{} %", total > 0 ? static_cast<int>(got * 100 / total) : 0);
            }
            case Item::Step::Downloaded: return "Reçu";
            case Item::Step::Applied: return it.change.needsFile() ? "Copié" : "Rétabli";
            case Item::Step::Refused: return "Refusé";
            case Item::Step::Failed: return "Échec";
        }
        return "";
    }
    static int stateTone(const Item& it) {
        switch (it.step) {
            case Item::Step::Downloading: return 1;
            case Item::Step::Applied: return 2;
            case Item::Step::Refused:
            case Item::Step::Failed: return 3;
            default: return 0;
        }
    }

    void texturesBody(assetupdate::Texts& t) {
        const AssetOverrideSync& s = g_.assetOverrides;
        const auto& items = s.items();
        const int n = static_cast<int>(items.size());
        selTex_ = std::clamp(selTex_, 0, std::max(0, n - 1));
        t.note = "Affichage seulement : tes records et tes replays ne changent pas.";
        if (items.empty()) return;
        const Item& it = items[static_cast<size_t>(selTex_)];
        t.selected = selTex_;
        // Its pieces translated one by one, the file's name as it is.
        t.counter = i18n::keep(i18n::tr(std::format("{} sur {}", selTex_ + 1, n)) + " · " + fileNameOf(it.change.path) + " · " +
                               i18n::tr(assetovr::kindLabel(it.change.kind)));
        if (!it.error.empty()) {
            t.caption = it.error;
            t.captionDanger = true;
        } else {
            const assetovr::Entry* e = it.change.entry ? &*it.change.entry : it.change.previous ? &*it.change.previous : nullptr;
            t.caption = it.change.path + (e ? std::format(" · {} × {}", e->width, e->height) : std::string());
            if (e && e->scale > 1) t.caption += std::format(" · ×{}", e->scale);  // 2.151: a high-resolution file
            if (it.change.entry && it.change.entry->revision > 0) t.caption += std::format(" · r{}", it.change.entry->revision);
            t.caption = i18n::keep(t.caption);  // a path and numbers: as they are
        }
        for (size_t k = 0; k < items.size(); ++k) {
            assetupdate::Row row;
            row.name = fileNameOf(items[k].change.path);
            row.sub = assetovr::kindLabel(items[k].change.kind);
            row.state = stateText(s, k);
            row.tone = stateTone(items[k]);
            t.rows.push_back(std::move(row));
        }
    }

    void drawTexturesCard(UIContext& ui, const assetupdate::Texts& t, const assetupdate::Layout& L) {
        const auto& items = g_.assetOverrides.items();
        if (selTex_ < 0 || selTex_ >= static_cast<int>(items.size())) return;
        const Item& it = items[static_cast<size_t>(selTex_)];
        ui.label(L.counterShown, {L.counter.x, L.counter.center().y}, L.counterSize, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
        ui.label(t.before, {L.beforeLabel.x, L.beforeLabel.center().y}, L.labelSize, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
        ui.label(t.after, {L.afterLabel.x, L.afterLabel.center().y}, L.labelSize, ui.theme().accent, Align::Left, FontFace::Bold, VAlign::Middle);
        pictures_.first(it.after);
        pictures_.first(it.before);
        drawPicture(ui, L.beforeBox, pictures_.get(it.before, it.change.path), "", false);
        std::string waiting;
        if (it.after.empty()) waiting = it.step == Item::Step::Downloading ? stateText(g_.assetOverrides, static_cast<size_t>(selTex_)) : std::string("En attente");
        drawPicture(ui, L.afterBox, pictures_.get(it.after, it.change.path), waiting, true);
        drawArrow(ui, L.arrow, ui.theme().accent);
        ui.label(L.captionShown, {L.caption.x, L.caption.center().y}, L.captionSize, t.captionDanger ? ui.theme().danger : ui.theme().textDim,
                 Align::Left, FontFace::Body, VAlign::Middle);
    }

    // ------------------------------------------------------------------ the entities

    /// The new definition of an entity once installed (its current revision), nullptr before.
    const EnemyDefinition* afterOf(const Entity& e) const { return e.current > 0 ? g_.content.enemyRevision(e.id, e.current) : nullptr; }

    /// What the modal keeps of an entity: its planets (read once), its comparison (made again when the new definition comes).
    struct Known {
        bool planetsRead = false;
        std::vector<std::string> planets;
        const EnemyDefinition* after = nullptr;
        enemychanges::Comparison cmp;
    };
    Known& known(const Entity& e) {
        Known& k = known_[e.id];
        if (!k.planetsRead) {
            k.planets = enemychanges::planetsOf(g_.content, e.levels);
            k.planetsRead = true;
        }
        const EnemyDefinition* after = afterOf(e);
        if (after && after != k.after) {
            k.cmp = enemychanges::compare(e.before.get(), *after);
            k.after = after;
        }
        if (!after) k.after = nullptr;
        return k;
    }

    std::string categoryOf(const Entity& e) {
        const Known& k = known(e);
        const EnemyDefinition* def = k.after ? k.after : e.before.get();
        if (!def && !e.created) def = g_.content.enemy(e.id);
        if (e.created) return def ? enemychanges::category(def->isBoss, {"entité créée en ligne"}) : std::string("Entité créée en ligne");
        return enemychanges::category(def && def->isBoss, k.planets);
    }

    void entityRow(const Entity& e, assetupdate::Row& row) const {
        const EnemySync& s = g_.enemySync;
        switch (s.entityStep(e)) {
            case Step::Waiting: row.state = "En attente"; break;
            case Step::Downloading: {
                const int64_t total = s.entityBytes(e), got = std::clamp<int64_t>(s.entityBytesDone(e), 0, std::max<int64_t>(0, total));
                row.state = std::format("{} %", total > 0 ? static_cast<int>(got * 100 / total) : 0);
                row.tone = 1;
                break;
            }
            case Step::Checking:
                row.state = "Vérification…";
                row.tone = 1;
                break;
            case Step::Installed:
                row.tick = true;
                row.tone = 2;
                break;
            case Step::Refused:
                row.state = "Refusé";
                row.tone = 3;
                break;
            case Step::Failed:
                row.state = "Échec";
                row.tone = 3;
                break;
        }
    }

    assetupdate::EntityCard entityCard(const Entity& e) {
        assetupdate::EntityCard c;
        c.name = entityName(g_.content, e);
        c.verbatim = e.created;
        c.category = categoryOf(e);
        if (!e.changesCurrent) {
            c.message = "Anciennes versions seulement, gardées pour les défis et les versions des niveaux qui les jouent encore : rien ne change "
                        "pour tes prochaines parties.";
            return c;
        }
        const enemychanges::Records rec = enemychanges::records(e.levels, e.levelsListed);
        if (rec.known) {
            c.recordsHead = rec.head;
            c.recordsValue = rec.value;
            c.recordsTail = rec.tail;
            c.recordsReset = rec.reset > 0;
        }
        const EnemySync& s = g_.enemySync;
        const Step step = s.entityStep(e);
        if (step == Step::Refused || step == Step::Failed) {
            const std::string why = s.entityError(e);
            if (step == Step::Refused) c.message = why.empty() ? std::string("Refusée par les vérifications du jeu.") : "Refusée par les vérifications du jeu : " + why;
            else c.message = why.empty() ? std::string("Pas téléchargée.") : "Pas téléchargée : " + why;
            c.messageDanger = true;
            return c;
        }
        const Known& k = known(e);
        if (!k.after) {
            c.message = "Les nouvelles valeurs s'affichent dès qu'elle est installée.";
            return c;
        }
        for (const enemychanges::Line& l : k.cmp.lines) c.stats.push_back({l.label, l.before, l.after, l.changed});
        c.comparable = k.cmp.hasBefore;
        if (!k.cmp.hasBefore) c.message = "Nouvelle entité : elle n'existait pas dans ton jeu, rien à comparer.";
        else if (k.cmp.changedCount() == 0)
            c.other = k.cmp.otherChanges ? "Ces valeurs ne changent pas : la nouvelle version change d'autres réglages (comportement, apparence…), non détaillés ici."
                                         : "Aucune différence avec la version que tu avais.";
        else if (k.cmp.otherChanges) c.other = "D'autres réglages changent aussi (comportement, apparence…), non détaillés ici.";
        return c;
    }

    void entitiesBody(assetupdate::Texts& t) {
        const auto& list = g_.enemySync.entities();
        const int n = static_cast<int>(list.size());
        selEnt_ = std::clamp(selEnt_, 0, std::max(0, n - 1));
        t.selected = selEnt_;
        bool changes = false, created = false;
        for (const Entity& e : list) {
            assetupdate::Row row;
            row.name = entityName(g_.content, e);
            row.verbatim = e.created;
            row.thumbnail = false;
            row.sub = categoryOf(e);
            entityRow(e, row);
            t.rows.push_back(std::move(row));
            changes = changes || e.changesCurrent;
            created = created || (e.changesCurrent && e.created);
        }
        if (n > 0) t.entity = entityCard(list[static_cast<size_t>(selEnt_)]);
        // What stays exact (docs/online/ENEMY_REVISIONS.md § 6): the challenges drawn keep the versions of their levels (an
        // entity made online may change one of a community level's); a replay or a ghost of another version of a level is
        // never played again with the new one (refused alone, its recorded path in a comparison), marked « autre version ».
        if (!changes) t.note.clear();
        else if (created)
            t.note = "Tes anciens replays et fantômes des niveaux concernés ne sont jamais rejoués avec la nouvelle version : ils sont marqués « autre version ».";
        else
            t.note = "Tes défis déjà tirés gardent l'ancienne version : ils restent exacts. Tes anciens replays et fantômes des niveaux concernés ne sont "
                     "jamais rejoués avec la nouvelle : ils sont marqués « autre version ».";
    }

    void drawEntityCard(UIContext& ui, const assetupdate::Texts& t, const assetupdate::Layout& L) {
        Renderer& r = ui.r();
        const assetupdate::EntityCard& e = t.entity;
        const Color text = ui.theme().text, dim = ui.theme().textDim, accent = ui.theme().accent;
        {
            i18n::Verbatim name(e.verbatim);
            ui.label(L.entNameShown, {L.entName.x, L.entName.center().y}, L.entNameSize, text, Align::Left, FontFace::Bold, VAlign::Middle);
        }
        if (L.entCategory.h > 0)
            ui.label(L.entCategoryShown, {L.entCategory.x, L.entCategory.center().y}, L.entCategorySize, accent.withAlpha(210), Align::Left, FontFace::Body,
                     VAlign::Middle);
        ui.label(ui.elide(e.heading, FontFace::Bold, L.headingSize, L.heading.w), {L.heading.x, L.heading.center().y}, L.headingSize, dim, Align::Left,
                 FontFace::Bold, VAlign::Middle);
        if (L.colBefore.w > 0) {
            ui.label(e.before, {L.colBefore.right(), L.colBefore.center().y}, L.headingSize, dim, Align::Right, FontFace::Bold, VAlign::Middle);
            ui.label(e.after, {L.colAfter.right(), L.colAfter.center().y}, L.headingSize, accent, Align::Right, FontFace::Bold, VAlign::Middle);
        }
        wrapped(ui, e.message, L.message, L.messageSize, e.messageDanger ? ui.theme().danger : dim);
        for (const assetupdate::StatLayout& S : L.stats) {
            const assetupdate::Stat& st = e.stats[static_cast<size_t>(S.index)];
            const float cy = S.label.center().y;
            if (st.changed)
                r.fillRoundedRect({S.label.x - ui.s(6), S.label.y + ui.s(1), S.after.right() - S.label.x + ui.s(10), S.label.h - ui.s(2)}, ui.s(6),
                                  Color{57, 240, 216, 24});
            // A changed value lit, an unchanged one dim (a new entity: every value as it comes, nothing to compare).
            const Color main = st.changed || !e.comparable ? text : dim;
            ui.label(S.labelShown, {S.label.x, cy}, L.statSize, main, Align::Left, FontFace::Body, VAlign::Middle);
            ui.label(st.before, {S.before.right(), cy}, L.statSize, dim, Align::Right, FontFace::Body, VAlign::Middle);
            drawArrow(ui, {S.arrow.x, cy - ui.s(7), S.arrow.w, ui.s(14)}, st.changed ? accent : dim.withAlpha(150));
            ui.label(st.after, {S.after.right(), cy}, L.statSize, st.changed ? accent : main, Align::Right, FontFace::Bold, VAlign::Middle);
        }
        if (L.more.h > 0) ui.label(L.moreShown, {L.more.x, L.more.center().y}, L.statSize, dim, Align::Left, FontFace::Body, VAlign::Middle);
        wrapped(ui, e.other, L.other, L.otherSize, dim);
        if (L.recordsHead.h > 0) {
            const float lineY = L.recordsHead.y - ui.s(5);
            r.fillRect({L.card.x + ui.s(16), lineY, L.card.w - ui.s(32), std::max(1.0f, ui.s(1))}, ui.theme().border);
            ui.label(L.recordsHeadShown, {L.recordsHead.x, L.recordsHead.center().y}, L.recordsSize, text, Align::Left, FontFace::Body, VAlign::Middle);
            ui.label(L.recordsValueShown, {L.recordsValue.x, L.recordsValue.center().y}, L.recordsSize, e.recordsReset ? ui.theme().warm : ui.theme().success,
                     Align::Left, FontFace::Bold, VAlign::Middle);
            wrapped(ui, e.recordsTail, L.recordsTail, L.recordsTailSize, dim);
        }
    }

    // ------------------------------------------------------------------ the header, the progress, the footer

    assetupdate::Texts texts(const Status& st) {
        assetupdate::Texts t;
        const AssetOverrideSync& s = g_.assetOverrides;
        const EnemySync& e = g_.enemySync;
        const int nTex = st.tex ? static_cast<int>(s.items().size()) : 0;
        const int nEnt = st.ent ? static_cast<int>(e.entities().size()) : 0;
        header(t, st, nTex, nEnt);
        if (st.tex && st.ent) {
            t.tabs = {"Entités", "Textures"};
            t.tabBadges = {-nEnt, -nTex};
            t.tab = body_ == Body::Entities ? 0 : 1;
        }
        t.body = body_;
        if (body_ == Body::Entities) entitiesBody(t);
        else texturesBody(t);
        progress(t, st, nTex, nEnt);
        return t;
    }

    void header(assetupdate::Texts& t, const Status& st, int nTex, int nEnt) const {
        if (st.tex && st.ent) {
            t.title = "Nouvelles entités et textures";
            if (nEnt == 1 && nTex == 1) t.subtitle = "Une entité et une texture ont changé. Tout est téléchargé avant ta prochaine partie.";
            else if (nEnt == 1) t.subtitle = std::format("Une entité et {} textures ont changé. Tout est téléchargé avant ta prochaine partie.", nTex);
            else if (nTex == 1) t.subtitle = std::format("{} entités et une texture ont changé. Tout est téléchargé avant ta prochaine partie.", nEnt);
            else t.subtitle = std::format("{} entités et {} textures ont changé. Tout est téléchargé avant ta prochaine partie.", nEnt, nTex);
            return;
        }
        if (st.ent) {
            int created = 0;
            for (const Entity& x : g_.enemySync.entities()) created += x.created ? 1 : 0;
            const int natives = nEnt - created;
            if (created == 0) {
                t.title = "Nouvelles entités natives";
                t.subtitle = nEnt == 1 ? std::string("L'équipe a modifié une entité du jeu. Elle est téléchargée avant ta prochaine partie.")
                                       : std::format("L'équipe a modifié {} entités du jeu. Elles sont téléchargées avant ta prochaine partie.", nEnt);
            } else if (natives == 0) {
                t.title = "Nouvelles entités";
                t.subtitle = nEnt == 1 ? std::string("Une entité créée en ligne a changé. Elle est téléchargée avant ta prochaine partie.")
                                       : std::format("{} entités créées en ligne ont changé. Elles sont téléchargées avant ta prochaine partie.", nEnt);
            } else {
                t.title = "Nouvelles entités";
                t.subtitle = std::format("{} entités ont changé ({} du jeu, {} créées en ligne). Elles sont téléchargées avant ta prochaine partie.", nEnt,
                                         natives, created);
            }
            return;
        }
        const auto& items = g_.assetOverrides.items();
        const bool trials = g_.assetOverrides.trialsOnly();
        const bool someTrial = std::any_of(items.begin(), items.end(), [](const Item& i) { return assetovr::isTrialChange(i.change.kind); });
        t.title = trials ? "Essai de textures" : "Nouvelles textures";
        if (trials)
            t.subtitle = nTex == 1 ? std::string("Un essai de texture, visible seulement par toi. Le jeu reprend dès qu'il est copié sur ton PC.")
                                   : std::format("{} changements d'essai, visibles seulement par toi. Le jeu reprend dès qu'ils sont copiés sur ton PC.", nTex);
        else if (someTrial)
            t.subtitle = nTex == 1 ? std::string("L'équipe a modifié une texture. Le jeu reprend dès qu'elle est copiée sur ton PC. Les essais sont visibles seulement par toi.")
                                   : std::format("L'équipe a modifié {} textures. Le jeu reprend dès qu'elles sont copiées sur ton PC. Les essais sont visibles "
                                                 "seulement par toi.",
                                                 nTex);
        else
            t.subtitle = nTex == 1 ? std::string("L'équipe a modifié une texture. Le jeu reprend dès qu'elle est copiée sur ton PC.")
                                   : std::format("L'équipe a modifié {} textures. Le jeu reprend dès qu'elles sont copiées sur ton PC.", nTex);
    }

    void progress(assetupdate::Texts& t, const Status& st, int nTex, int nEnt) const {
        const AssetOverrideSync& s = g_.assetOverrides;
        const EnemySync& e = g_.enemySync;
        // The bytes of both on one bar.
        int64_t total = 0, done = 0;
        float sum = 0.0f;
        int kinds = 0;
        if (st.tex) {
            total += static_cast<int64_t>(s.bytesTotal());
            done += static_cast<int64_t>(s.bytesDone());
            sum += s.fraction();
            ++kinds;
        }
        if (st.ent) {
            total += e.bytesTotal();
            done += e.bytesDone();
            sum += e.fraction();
            ++kinds;
        }
        done = std::clamp<int64_t>(done, 0, std::max<int64_t>(0, total));
        t.fraction = st.done() ? 1.0f : total > 0 ? static_cast<float>(static_cast<double>(done) / static_cast<double>(total)) : kinds > 0 ? sum / kinds : 0.0f;
        t.fraction = std::clamp(t.fraction, 0.0f, 1.0f);
        const int pct = static_cast<int>(std::lround(t.fraction * 100.0f));
        // Each piece translated alone (« 1,2 Mo » → « 1.2 MB »), the whole kept as it is.
        const std::string percent = i18n::tr(std::format("{} %", pct));
        t.amount = total > 0 ? i18n::keep(i18n::tr(formatBytes(static_cast<uint64_t>(done))) + " / " + i18n::tr(formatBytes(static_cast<uint64_t>(total))) +
                                          " · " + percent)
                             : i18n::keep(percent);

        int installed = 0, refusedEnt = 0, failedEnt = 0;
        const Entity* downloading = nullptr;
        bool checking = false;
        if (st.ent)
            for (const Entity& x : e.entities()) {
                const Step step = e.entityStep(x);
                installed += step == Step::Installed ? 1 : 0;
                refusedEnt += step == Step::Refused ? 1 : 0;
                failedEnt += step == Step::Failed ? 1 : 0;
                if (step == Step::Downloading && !downloading) downloading = &x;
                checking = checking || step == Step::Checking;
            }
        int applied = 0, refusedTex = 0;
        if (st.tex)
            for (const Item& i : s.items()) {
                applied += i.step == Item::Step::Applied ? 1 : 0;
                refusedTex += i.step == Item::Step::Refused ? 1 : 0;
            }

        // The step: what went wrong first, then what is under way, then the end.
        const bool entFailedState = st.ent && e.state() == EnemySync::State::Failed;
        if (st.ent && st.entStalled) {
            t.step = std::format("Le serveur ne répond plus depuis {} s.", static_cast<int>(e.stalledFor()));
            t.stepDanger = true;
        } else if (entFailedState) {
            t.step = failedEnt <= 1 ? std::string("Une entité n'a pas pu être téléchargée.") : std::format("{} entités n'ont pas pu être téléchargées.", failedEnt);
            t.stepDanger = true;
        } else if (st.tex && st.texFailed) {
            t.step = s.error();
            t.stepDanger = true;
        } else if (st.ent && st.entWorking) {
            if (downloading) {
                const std::string name = entityName(g_.content, *downloading);
                t.step = withName("Téléchargement : {0}…", downloading->created ? name : i18n::tr(name));
            } else {
                t.step = checking ? "Vérification et installation des entités…" : "Préparation…";
            }
        } else if (st.tex && st.texWorking) {
            switch (s.phase()) {
                case Phase::Downloading: {
                    const Item* cur = nullptr;
                    for (const Item& i : s.items())
                        if (i.step == Item::Step::Downloading) cur = &i;
                    t.step = cur ? withName("Téléchargement de {0}…", fileNameOf(cur->change.path))
                                 : std::format("Téléchargement… {} / {}", s.filesDone(), s.filesTotal());
                    break;
                }
                case Phase::Copying: t.step = "Vérification et copie sur ton PC…"; break;
                case Phase::Reloading: t.step = "Mise à jour de l'affichage…"; break;
                default: t.step = "Préparation…"; break;
            }
        } else {
            std::vector<std::string> pieces;
            if (st.ent)
                pieces.push_back(installed == nEnt ? (nEnt == 1 ? std::string("1 entité installée") : std::format("{} entités installées", nEnt))
                                                   : std::format("{} sur {} entités installées", installed, nEnt));
            if (st.tex)
                pieces.push_back(refusedTex == 0 ? (applied == 1 ? std::string("1 texture mise à jour") : std::format("{} textures mises à jour", applied))
                                                 : std::format("{} sur {} textures mises à jour", applied, nTex));
            std::string joined;
            for (const std::string& p : pieces) joined += (joined.empty() ? "" : " · ") + p;
            t.step = std::format("Terminé : {}", joined);  // each piece translated (« · » between them)
        }

        // The footer and the buttons.
        if (st.failed()) {
            const bool onlyStalled = st.entStalled && !entFailedState && !(st.tex && st.texFailed);
            t.footer = onlyStalled ? "Tu peux attendre, réessayer ou jouer avec l'ancienne version : le jeu réessaiera plus tard, à un moment sûr."
                                   : "Sans Internet, le jeu garde l'ancienne version et réessaiera plus tard, à un moment sûr.";
            t.buttons = {"Réessayer", "Jouer avec l'ancienne version"};
        } else if (st.done()) {
            const bool refused = refusedEnt + refusedTex > 0;
            if (st.ent && st.tex)
                t.footer = refused ? "Les nouvelles entités et textures sont installées. Celles qui ont été refusées gardent leur ancienne version."
                                   : "Les nouvelles entités et textures sont installées.";
            else if (st.ent)
                t.footer = refused ? "Les nouvelles entités sont installées. Celles qui ont été refusées gardent leur ancienne version."
                                   : "Les nouvelles entités sont installées.";
            else
                t.footer = refused ? "Les nouvelles textures sont déjà utilisées. Celles qui ont été refusées gardent leur ancienne version."
                                   : "Les nouvelles textures sont déjà utilisées.";
            t.buttons = {"Continuer"};
        } else {
            t.footer = st.ent ? "Ne ferme pas le jeu : l'installation se termine dans un instant." : "Ne ferme pas le jeu : la copie se termine dans un instant.";
            t.buttons = {"Continuer"};
        }
    }

    /// A picture fitted in `box` over a checkerboard (pixel art enlarged by whole steps); `waiting` written in its place
    /// while there is none.
    static void drawPicture(UIContext& ui, const Rect& box, const Texture* tex, const std::string& waiting, bool lit, bool small = false) {
        Renderer& r = ui.r();
        const float cell = ui.s(small ? 6.0f : 12.0f);
        r.pushClip(box);
        for (float yy = box.y, ry = 0; yy < box.bottom(); yy += cell, ++ry)
            for (float xx = box.x, rx = 0; xx < box.right(); xx += cell, ++rx)
                r.fillRect({xx, yy, std::min(cell, box.right() - xx), std::min(cell, box.bottom() - yy)},
                           (static_cast<int>(rx + ry) % 2 == 0) ? Color{20, 28, 54, 255} : Color{29, 39, 71, 255});
        if (tex && tex->width() > 0 && tex->height() > 0) {
            const float m = ui.s(small ? 2.0f : 8.0f);
            const float k = std::min((box.w - 2 * m) / static_cast<float>(tex->width()), (box.h - 2 * m) / static_cast<float>(tex->height()));
            const float scale = k >= 1.0f ? std::floor(k) : k;
            const float w = static_cast<float>(tex->width()) * scale, h = static_cast<float>(tex->height()) * scale;
            r.drawTexture(*tex, nullptr, {std::round(box.center().x - w * 0.5f), std::round(box.center().y - h * 0.5f), w, h});
        } else if (!waiting.empty() && !small) {
            const float size = ui.fitFont(waiting, FontFace::Body, 14, box.w - ui.s(16), 0.7f);
            ui.label(ui.elide(waiting, FontFace::Body, size, box.w - ui.s(16)), box.center(), size, ui.theme().textDim, Align::Center, FontFace::Body,
                     VAlign::Middle);
        }
        r.popClip();
        r.drawRoundedRect(box, ui.s(small ? 4.0f : 6.0f), lit ? ui.theme().accent.withAlpha(200) : ui.theme().border, ui.s(lit ? 2.0f : 1.0f));
    }

    /// The header's mark: a picture (a hill and a sun) in a rounded frame.
    static void drawIcon(UIContext& ui, const Rect& b) {
        Renderer& r = ui.r();
        r.fillRoundedRect(b, ui.s(10), Color{57, 240, 216, 30});
        r.drawRoundedRect(b, ui.s(10), ui.theme().accent.withAlpha(200), ui.s(1.5f));
        const Rect in{b.x + b.w * 0.22f, b.y + b.h * 0.26f, b.w * 0.56f, b.h * 0.48f};
        r.drawRoundedRect(in, ui.s(3), ui.theme().accent, ui.s(1.5f));
        r.fillTriangle({in.x + in.w * 0.08f, in.bottom() - ui.s(3)}, {in.x + in.w * 0.42f, in.y + in.h * 0.38f}, {in.x + in.w * 0.76f, in.bottom() - ui.s(3)},
                       ui.theme().accent);
        r.fillRect({in.x + in.w * 0.68f, in.y + in.h * 0.18f, in.w * 0.16f, in.w * 0.16f}, ui.theme().warm);
    }

    GameServices& g_;
    Pictures pictures_;
    Body body_ = Body::Textures;
    int selTex_ = 0, selEnt_ = 0;
    int firstTex_ = -1, firstEnt_ = -1;
    int lastKey_ = 0;
    bool closing_ = false;
    std::map<std::string, Known> known_;
};

}  // namespace

std::unique_ptr<Scene> makeAssetUpdate(GameServices& g) { return std::make_unique<AssetUpdateScene>(g); }

bool openAssetUpdateIfDue(GameServices& g) {
    if (!g.assetOverrides.wantsScreen() && !g.enemySync.wantsScreen()) return false;
    if (g.assetUpdateShown || g.ui.editingText() || !g.app.topScene() || !g.atSafeMoment()) return false;
    g.assetUpdateShown = true;
    g.app.pushScene(makeAssetUpdate(g));
    return true;
}

}  // namespace cosmic
