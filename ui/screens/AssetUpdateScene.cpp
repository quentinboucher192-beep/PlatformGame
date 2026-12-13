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

}  // namespace

Layout layout(UIContext& ui, const Texts& t, int firstRow) {
    Layout L;
    const float W = ui.screenW(), H = ui.screenH();
    const float pw = std::min(W - ui.s(48), ui.s(900));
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

    // Footer: the buttons at the right, the note at their left (two lines at most).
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

    // The progress: the step and the amount on one line, the bar under them.
    const float stepLineH = ui.s(16) * 1.4f, barH = ui.s(14);
    const float progressH = stepLineH + ui.s(8) + barH;

    // The body takes what is left (300 at most, 170 at least).
    const float fixed = pad + headerH + gap + gap + progressH + gap + footerH + pad;
    const float bodyH = std::clamp(H - ui.s(32) - fixed, ui.s(170), ui.s(300));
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

    // Body: the card (before / after) at the left, the list and its note at the right.
    const float listW = std::clamp(inner * 0.34f, ui.s(220), ui.s(300));
    const float cardW = inner - listW - gap;
    L.card = {x, y, cardW, bodyH};
    L.list = {x + cardW + gap, y, listW, bodyH};
    {
        const float cpad = ui.s(14), cx = L.card.x + cpad, cw = cardW - 2 * cpad;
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
    {
        // The note under the list (three lines at most), the rows above it.
        const float noteMax = ui.s(13) * 1.35f * 3.0f;
        L.noteSize = fitWrapped(ui, t.note, 13, listW, noteMax, 10);
        const float noteH = std::min(noteMax, wrappedH(ui, t.note, L.noteSize, listW));
        L.note = {L.list.x, L.list.bottom() - noteH, listW, noteH};
        L.rowH = ui.s(52);
        const float rowsH = L.note.y - ui.s(10) - L.list.y;
        L.visibleRows = std::max(1, static_cast<int>(std::floor(rowsH / L.rowH)));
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
            const float thumb = ui.s(40);
            R.thumb = {R.box.x + ui.s(6), R.box.y + (R.box.h - thumb) * 0.5f, thumb, thumb};
            const float stateW = r.state.empty() ? 0.0f : ui.text().measure(r.state, FontFace::Bold, ui.s(R.stateSize)).x;
            R.state = {R.box.right() - ui.s(10) - stateW, R.box.y, stateW, R.box.h};
            const float nx = R.thumb.right() + ui.s(10);
            const float nw = std::max(ui.s(20), R.state.x - ui.s(8) - nx);
            {
                i18n::Verbatim fileName;  // a file's name, as it is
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
                if (TexturePtr t = r.textureFromSurface(done->surface.get(), "<aperçu de texture>", done->pixelArt)) pics_[done->key] = t;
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
            auto f = frames->frames.find(assetPath);
            if (f == frames->frames.end()) {
                d.surface = whole;
                return d;
            }
            SDL_Rect crop{static_cast<int>(f->second.x), static_cast<int>(f->second.y), static_cast<int>(f->second.w), static_cast<int>(f->second.h)};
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

class AssetUpdateScene : public Scene {
public:
    explicit AssetUpdateScene(GameServices& g) : g_(g), pictures_(Paths::assetsDir()) {}
    bool isOverlay() const override { return true; }
    bool holdsNotifications() const override { return true; }
    const char* safeMomentName() const override { return "asset_update"; }

    void onEnter() override {
        g_.assetUpdateShown = true;
        g_.app.input().stopTextInput(g_.app.window());
        g_.assetOverrides.begin();
        g_.ui.setFocus("assetupd/row0");
    }
    void onExit() override { g_.assetUpdateShown = false; }

    void update(float) override {
        AssetOverrideSync& s = g_.assetOverrides;
        if (!closing_ && (s.phase() == Phase::Idle || s.phase() == Phase::Ready)) {
            closing_ = true;
            g_.app.popScene();
        }
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        pictures_.pump(g_.app.renderer());
        AssetOverrideSync& s = g_.assetOverrides;
        const auto& items = s.items();
        if (items.empty()) {
            ui.end();
            return;
        }
        selected_ = std::clamp(selected_, 0, static_cast<int>(items.size()) - 1);
        const Phase phase = s.phase();
        if (phase != lastPhase_) {
            // The button of the new step takes the focus (Entrée / A choose it).
            if (phase == Phase::Done) ui.setFocus("assetupd/continue");
            else if (phase == Phase::Failed) ui.setFocus("assetupd/retry");
            lastPhase_ = phase;
        }
        assetupdate::Texts t = texts(s);
        const assetupdate::Layout L = assetupdate::layout(ui, t, firstRow_);
        firstRow_ = L.firstRow;

        Renderer& r = ui.r();
        r.fillRect({0, 0, ui.screenW(), ui.screenH()}, Color{6, 8, 20, 215});
        cframe::panel(ui, L.panel, true, 14);
        drawIcon(ui, L.icon);
        ui.label(t.title, {L.title.x, L.title.center().y}, L.titleSize, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        if (L.subtitle.h > 0) ui.labelWrapped(t.subtitle, {L.subtitle.x, L.subtitle.y}, L.subtitle.w, L.subtitleSize, ui.theme().textDim);

        // The card: the file chosen, before and after.
        const Item& it = items[static_cast<size_t>(selected_)];
        r.fillRoundedRect(L.card, ui.s(10), Color{10, 16, 34, 220});
        r.drawRoundedRect(L.card, ui.s(10), ui.theme().border, ui.s(1));
        ui.label(L.counterShown, {L.counter.x, L.counter.center().y}, L.counterSize, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
        ui.label(t.before, {L.beforeLabel.x, L.beforeLabel.center().y}, L.labelSize, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
        ui.label(t.after, {L.afterLabel.x, L.afterLabel.center().y}, L.labelSize, ui.theme().accent, Align::Left, FontFace::Bold, VAlign::Middle);
        pictures_.first(it.after);
        pictures_.first(it.before);
        drawPicture(ui, L.beforeBox, pictures_.get(it.before, it.change.path), "", false);
        std::string waiting;
        if (it.after.empty()) waiting = it.step == Item::Step::Downloading ? stateText(s, static_cast<size_t>(selected_)) : std::string("En attente");
        drawPicture(ui, L.afterBox, pictures_.get(it.after, it.change.path), waiting, true);
        drawArrow(ui, L.arrow);
        ui.label(L.captionShown, {L.caption.x, L.caption.center().y}, L.captionSize, t.captionDanger ? ui.theme().danger : ui.theme().textDim,
                 Align::Left, FontFace::Body, VAlign::Middle);

        // The list.
        ui.pushId("assetupd");
        for (const assetupdate::RowLayout& R : L.rows) {
            const Item& row = items[static_cast<size_t>(R.index)];
            const assetupdate::Row& tr = t.rows[static_cast<size_t>(R.index)];
            const std::string id = "row" + std::to_string(R.index);
            bool hovered = false;
            if (ui.hotspot(id, R.box, &hovered)) selected_ = R.index;
            const bool focused = ui.focused(id);
            if (focused && R.index != selected_) selected_ = R.index;
            const bool sel = R.index == selected_;
            r.fillRoundedRect(R.box, ui.s(8), sel ? Color{57, 240, 216, 34} : (hovered ? Color{255, 255, 255, 14} : Color{255, 255, 255, 6}));
            if (sel || focused) r.drawRoundedRect(R.box, ui.s(8), ui.theme().accent.withAlpha(focused ? 230 : 140), ui.s(focused ? 2.0f : 1.0f));
            const fs::path& thumbFile = row.after.empty() ? row.before : row.after;
            drawPicture(ui, R.thumb, pictures_.get(thumbFile, row.change.path), "", false, true);
            {
                i18n::Verbatim fileName;
                ui.label(R.nameShown, {R.name.x, R.name.center().y}, R.nameSize, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
            }
            ui.label(R.subShown, {R.sub.x, R.sub.center().y}, R.subSize, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
            const Color tones[] = {ui.theme().textDim, ui.theme().accent, ui.theme().success, ui.theme().danger};
            ui.label(tr.state, {R.state.right(), R.state.center().y}, R.stateSize, tones[std::clamp(tr.tone, 0, 3)], Align::Right, FontFace::Bold,
                     VAlign::Middle);
        }
        // Up / down through the whole list (it scrolls); past its ends the focus goes on to the buttons.
        const int focusedRow = focusedRowIndex(ui, L);
        if (focusedRow >= 0 && ui.acceptsInput()) {
            InputManager& in = ui.input();
            if (in.menuPressed(Action::MenuDown) && focusedRow + 1 < static_cast<int>(items.size())) {
                selected_ = focusedRow + 1;
                ui.consumeNavigation(false, true);
                ui.setFocus("row" + std::to_string(selected_));
            } else if (in.menuPressed(Action::MenuUp) && focusedRow > 0) {
                selected_ = focusedRow - 1;
                ui.consumeNavigation(false, true);
                ui.setFocus("row" + std::to_string(selected_));
            }
        }
        // The wheel over the list moves through it too (a list longer than its room).
        if (ui.acceptsInput() && ui.mouseOver(L.list)) {
            const float wheel = ui.input().wheel();
            if (wheel != 0.0f) {
                const int n = static_cast<int>(items.size());
                selected_ = std::clamp(selected_ + (wheel < 0.0f ? 1 : -1), 0, n - 1);
                firstRow_ = std::clamp(firstRow_ + (wheel < 0.0f ? 1 : -1), 0, std::max(0, n - L.visibleRows));
            }
        }
        if (L.note.h > 0) ui.labelWrapped(t.note, {L.note.x, L.note.y}, L.note.w, L.noteSize, ui.theme().textDim);

        // Progress.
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

        // Footer.
        if (L.footer.h > 0) ui.labelWrapped(t.footer, {L.footer.x, L.footer.y}, L.footer.w, L.footerSize, ui.theme().textDim);
        UIContext::ButtonStyle st;
        st.fontSize = L.buttonSize;
        if (phase == Phase::Failed && L.buttons.size() == 2) {
            st.primary = true;
            if (cframe::button(ui, "retry", L.buttons[0], t.buttons[0], st)) {
                g_.uiSound("ui_confirm");
                s.retry();
            }
            st.primary = false;
            if (cframe::button(ui, "old", L.buttons[1], t.buttons[1], st)) {
                g_.uiSound("ui_back");
                s.keepOld();
            }
            if (ui.backPressed()) s.keepOld();  // Échap / B: the old version kept (nothing lost)
        } else if (L.buttons.size() == 1) {
            st.primary = true;
            st.enabled = phase == Phase::Done;
            if (cframe::button(ui, "continue", L.buttons[0], t.buttons[0], st) && phase == Phase::Done) {
                g_.uiSound("ui_confirm");
                s.finish();
            }
            if (phase == Phase::Done && ui.backPressed()) s.finish();
        }
        ui.popId();
        ui.end();
    }

private:
    int focusedRowIndex(UIContext& ui, const assetupdate::Layout& L) const {
        for (const assetupdate::RowLayout& R : L.rows)
            if (ui.focused("row" + std::to_string(R.index))) return R.index;
        return -1;
    }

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

    assetupdate::Texts texts(const AssetOverrideSync& s) const {
        assetupdate::Texts t;
        const auto& items = s.items();
        const int n = static_cast<int>(items.size());
        const bool trials = s.trialsOnly();
        const bool someTrial = std::any_of(items.begin(), items.end(), [](const Item& i) { return assetovr::isTrialChange(i.change.kind); });
        t.title = trials ? "Essai de textures" : "Nouvelles textures";
        if (trials)
            t.subtitle = n == 1 ? std::string("Un essai de texture, visible seulement par toi. Le jeu reprend dès qu'il est copié sur ton PC.")
                                : std::format("{} changements d'essai, visibles seulement par toi. Le jeu reprend dès qu'ils sont copiés sur ton PC.", n);
        else
            t.subtitle = n == 1 ? std::string("L'équipe a modifié une texture. Le jeu reprend dès qu'elle est copiée sur ton PC.")
                                : std::format("L'équipe a modifié {} textures. Le jeu reprend dès qu'elles sont copiées sur ton PC.", n);
        if (someTrial && !trials) t.subtitle += " Les essais sont visibles seulement par toi.";

        const Item& it = items[static_cast<size_t>(selected_)];
        t.selected = selected_;
        // Its pieces translated one by one, the file's name as it is.
        t.counter = i18n::keep(i18n::tr(std::format("{} sur {}", selected_ + 1, n)) + " · " + fileNameOf(it.change.path) + " · " +
                               i18n::tr(assetovr::kindLabel(it.change.kind)));
        if (!it.error.empty()) {
            t.caption = it.error;
            t.captionDanger = true;
        } else {
            const assetovr::Entry* e = it.change.entry ? &*it.change.entry : it.change.previous ? &*it.change.previous : nullptr;
            t.caption = it.change.path + (e ? std::format(" · {} × {}", e->width, e->height) : std::string());
            if (it.change.entry && it.change.entry->revision > 0) t.caption += std::format(" · r{}", it.change.entry->revision);
            t.caption = i18n::keep(t.caption);  // a path and numbers: as they are
        }

        for (size_t k = 0; k < items.size(); ++k) {
            const Item& i = items[k];
            assetupdate::Row row;
            row.name = fileNameOf(i.change.path);
            row.sub = assetovr::kindLabel(i.change.kind);
            row.state = stateText(s, k);
            row.tone = stateTone(i);
            t.rows.push_back(std::move(row));
        }

        const Phase phase = s.phase();
        const uint64_t total = s.bytesTotal(), done = s.bytesDone();
        t.fraction = s.fraction();
        const int pct = static_cast<int>(std::lround(t.fraction * 100.0f));
        t.amount = total > 0 ? formatBytes(done) + " / " + formatBytes(total) + std::format(" · {} %", pct) : std::format("{} %", pct);
        int applied = 0, refused = 0;
        for (const Item& i : items) {
            if (i.step == Item::Step::Applied) ++applied;
            if (i.step == Item::Step::Refused) ++refused;
        }
        switch (phase) {
            case Phase::Downloading: {
                const Item* cur = nullptr;
                for (const Item& i : items)
                    if (i.step == Item::Step::Downloading) cur = &i;
                t.step = cur ? withName("Téléchargement de {0}…", fileNameOf(cur->change.path))
                             : std::format("Téléchargement… {} / {}", s.filesDone(), s.filesTotal());
                break;
            }
            case Phase::Copying: t.step = "Vérification et copie sur ton PC…"; break;
            case Phase::Reloading: t.step = "Mise à jour de l'affichage…"; break;
            case Phase::Done:
                if (refused == 0)
                    t.step = applied == 1 ? std::string("Terminé : 1 texture mise à jour") : std::format("Terminé : {} textures mises à jour", applied);
                else
                    t.step = std::format("Terminé : {} sur {} textures mises à jour", applied, n);
                break;
            case Phase::Failed:
                t.step = s.error();
                t.stepDanger = true;
                break;
            default: t.step = "Préparation…"; break;
        }
        switch (phase) {
            case Phase::Done:
                t.footer = refused > 0 ? "Les nouvelles textures sont déjà utilisées. Celles qui ont été refusées gardent leur ancienne version."
                                       : "Les nouvelles textures sont déjà utilisées.";
                t.buttons = {"Continuer"};
                break;
            case Phase::Failed:
                t.footer = "Sans Internet, le jeu garde l'ancienne version et réessaiera plus tard, à un moment sûr.";
                t.buttons = {"Réessayer", "Jouer avec l'ancienne version"};
                break;
            default:
                t.footer = "Ne ferme pas le jeu : la copie se termine dans un instant.";
                t.buttons = {"Continuer"};
                break;
        }
        return t;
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

    static void drawArrow(UIContext& ui, const Rect& a) {
        const Vec2 c = a.center();
        const float w = a.w * 0.6f, h = a.h * 0.5f;
        ui.r().fillRect({c.x - w * 0.5f, c.y - ui.s(2), w * 0.6f, ui.s(4)}, ui.theme().accent);
        ui.r().fillTriangle({c.x + w * 0.1f, c.y - h * 0.5f}, {c.x + w * 0.5f, c.y}, {c.x + w * 0.1f, c.y + h * 0.5f}, ui.theme().accent);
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
    int selected_ = 0;
    int firstRow_ = -1;
    Phase lastPhase_ = Phase::Idle;
    bool closing_ = false;
};

}  // namespace

std::unique_ptr<Scene> makeAssetUpdate(GameServices& g) { return std::make_unique<AssetUpdateScene>(g); }

}  // namespace cosmic
