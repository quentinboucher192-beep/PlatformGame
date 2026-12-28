#include "engine/rendering/Text.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "engine/core/I18n.h"
#include "engine/core/Log.h"
#include "engine/core/Perf.h"
#include "engine/rendering/GlyphCheck.h"

namespace cosmic {

namespace {
/// The steady clock of the text caches, in seconds.
double steadySeconds() { return static_cast<double>(SDL_GetTicksNS()) / 1e9; }

/// 2.145 (docs/PERFORMANCE.md « Le menu principal »): a face opened from its file read once into memory (kept for the
/// session: a few hundred Ko for the three faces). Opened from the file, every new size read it again and every new
/// glyph was read from the disk through its stream (a menu's first draw, a text in a new size). Not readable: opened
/// from the file as before.
TTF_Font* openFont(const std::string& file, int px) {
    static std::mutex m;
    static std::unordered_map<std::string, std::pair<void*, size_t>> loaded;  // never freed: the fonts may use it
    std::pair<void*, size_t> data{nullptr, 0};
    {
        std::lock_guard<std::mutex> l(m);
        auto it = loaded.find(file);
        if (it == loaded.end()) {
            size_t n = 0;
            void* bytes = SDL_LoadFile(file.c_str(), &n);
            it = loaded.emplace(file, std::make_pair(bytes, n)).first;
        }
        data = it->second;
    }
    if (data.first && data.second > 0)
        if (SDL_IOStream* io = SDL_IOFromConstMem(data.first, data.second))
            if (TTF_Font* f = TTF_OpenFontIO(io, true, static_cast<float>(px))) return f;
    return TTF_OpenFont(file.c_str(), static_cast<float>(px));
}
}  // namespace

bool TextRenderer::init(Renderer& renderer, const std::string& titleFont, const std::string& bodyFont,
                        const std::string& boldFont) {
    renderer_ = &renderer;
    if (!TTF_WasInit() && !TTF_Init()) {
        Log::error("TTF_Init failed: {}", SDL_GetError());
        return false;
    }
    files_[static_cast<int>(FontFace::Title)] = titleFont;
    files_[static_cast<int>(FontFace::Body)] = bodyFont;
    files_[static_cast<int>(FontFace::Bold)] = boldFont;
    now_ = sweptAt_ = steadySeconds();
    ready_ = font(FontFace::Body, 24) != nullptr;
    if (!ready_) Log::error("UI font could not be loaded ({})", bodyFont);
    return ready_;
}

void TextRenderer::shutdown() {
    cache_.clear();
    sizes_.clear();
    bytes_ = 0;
    for (auto& [k, f] : fonts_)
        if (f) TTF_CloseFont(f);
    fonts_.clear();
    ready_ = false;
}

TTF_Font* TextRenderer::font(FontFace face, int px) {
    px = std::clamp(px, 6, 400);
    auto key = std::make_pair(static_cast<int>(face), px);
    auto it = fonts_.find(key);
    if (it != fonts_.end()) return it->second;
    const std::string& file = files_[static_cast<int>(face)];
    PERF_SCOPE("Ouverture d'une police");  // 2.143.1: a face at a new size
    TTF_Font* f = openFont(file, px);
    if (!f && face != FontFace::Body) f = openFont(files_[static_cast<int>(FontFace::Body)], px);
    if (!f) Log::error("TTF_OpenFont({}) failed: {}", file, SDL_GetError());
    // 2.63.4: small sizes (a 1280×720 window scales the UI to 2/3): the normal hinting rounds the
    // advances to whole pixels, a space (≈ 2.4 px at 10 px) then looks like the gap between two
    // letters (« Aucunedemandeenattente »). Light hinting with subpixel positions keeps the spaces.
    if (f && px < 13) TTF_SetFontHinting(f, TTF_HINTING_LIGHT_SUBPIXEL);
    fonts_[key] = f;
    return f;
}

const std::string& TextRenderer::keyOf(std::string_view text, FontFace face, int px, int wrap) {
    // 2.145: written into one buffer kept from call to call (no allocation once it is large enough): every text drawn
    // or measured at every frame looks itself up with it.
    std::string& key = key_;
    key.clear();
    char num[16];
    for (const int v : {static_cast<int>(face), px, wrap}) {
        const auto r = std::to_chars(num, num + sizeof num, v);
        key.append(num, r.ptr).push_back('|');
    }
    key.append(text);
    return key;
}

const TextRenderer::Cached* TextRenderer::get(std::string_view text, FontFace face, int px, int wrap) {
    if (text.empty()) return nullptr;
    const std::string& key = keyOf(text, face, px, wrap);
    auto it = cache_.find(key);
    if (it != cache_.end() && it->second.texture->stale()) {  // 2.229: made before the graphics card was reset: again
        bytes_ -= std::min(bytes_, it->second.bytes);
        cache_.erase(it);
        it = cache_.end();
    }
    if (it != cache_.end()) {
        it->second.lastUsed = now_;
        it->second.frame = frame_;
        it->second.keep = std::max(it->second.keep, keepFor_);
        return &it->second;
    }
    TTF_Font* f = font(face, px);
    if (!f) return nullptr;
    SDL_Color white{255, 255, 255, 255};
    PERF_SCOPE("Rendu d'un texte");  // 2.143.1: a text drawn for the first time (its texture made)
    SDL_Surface* s = wrap > 0 ? TTF_RenderText_Blended_Wrapped(f, text.data(), text.size(), white, wrap)
                              : TTF_RenderText_Blended(f, text.data(), text.size(), white);
    if (!s) return nullptr;
    Cached c;
    c.texture = renderer_->textureFromSurface(s, "<text>", false);
    c.lastUsed = now_;
    c.frame = frame_;
    c.keep = keepFor_;
    SDL_DestroySurface(s);
    if (!c.texture) return nullptr;
    c.bytes = static_cast<size_t>(c.texture->width()) * static_cast<size_t>(c.texture->height()) * 4u;
    bytes_ += c.bytes;
    ++made_;
    auto [ins, ok] = cache_.emplace(key, std::move(c));
    return &ins->second;
}

void TextRenderer::endFrame() { endFrameAt(steadySeconds()); }

void TextRenderer::trimTextures(size_t target) {
    std::vector<std::pair<double, decltype(cache_)::iterator>> old;
    old.reserve(cache_.size());
    for (auto it = cache_.begin(); it != cache_.end(); ++it)
        if (it->second.frame != frame_) old.emplace_back(it->second.lastUsed, it);
    std::sort(old.begin(), old.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& o : old) {
        if (bytes_ <= target) break;
        bytes_ -= std::min(bytes_, o.second->second.bytes);
        cache_.erase(o.second);
    }
}

void TextRenderer::trimSizes(size_t target) {
    std::vector<std::pair<double, decltype(sizes_)::iterator>> old;
    old.reserve(sizes_.size());
    for (auto it = sizes_.begin(); it != sizes_.end(); ++it) old.emplace_back(it->second.lastUsed, it);
    std::sort(old.begin(), old.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& o : old) {
        if (sizes_.size() <= target) break;
        sizes_.erase(o.second);
    }
}

void TextRenderer::endFrameAt(double nowSeconds) {
    i18n::endFrame();
    // Over the memory bound: the least recently drawn first (this frame's kept: they were just drawn).
    if (bytes_ > policy_.maxBytes) trimTextures(policy_.maxBytes / 4 * 3);
    if (sizes_.size() > policy_.maxSizes) trimSizes(policy_.maxSizes / 4 * 3);
    ++frame_;
    now_ = nowSeconds;
    // About once a second: what was not drawn (or measured) for keepSeconds goes.
    if (nowSeconds - sweptAt_ < 1.0 && nowSeconds >= sweptAt_) return;
    sweptAt_ = nowSeconds;
    const double old = nowSeconds - policy_.keepSeconds;
    for (auto it = cache_.begin(); it != cache_.end();) {
        if (it->second.lastUsed < old && it->second.lastUsed + it->second.keep < nowSeconds) {
            bytes_ -= std::min(bytes_, it->second.bytes);
            it = cache_.erase(it);
        } else {
            ++it;
        }
    }
    for (auto it = sizes_.begin(); it != sizes_.end();) {
        if (it->second.lastUsed < old && it->second.lastUsed + it->second.keep < nowSeconds) it = sizes_.erase(it);
        else ++it;
    }
}

namespace {

std::vector<glyphs::Missing> g_missing;
std::unordered_map<uint32_t, bool> g_titleHas;  // the title font's characters, looked up once each

/// `face`, or the bold body face when `title` (the titles' font, given for that face only) lacks a character of `text`.
FontFace faceFor(std::string_view text, FontFace face, TTF_Font* title) {
    if (face != FontFace::Title || !title || text.empty()) return face;  // the body faces cover every text (tests/test_font_glyphs.cpp)
    for (size_t i = 0; i < text.size();) {
        const auto c = static_cast<unsigned char>(text[i]);
        const int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
        uint32_t cp = n == 1 ? c : n == 2 ? (c & 0x1Fu) : n == 3 ? (c & 0x0Fu) : (c & 0x07u);
        for (int k = 1; k < n && i + static_cast<size_t>(k) < text.size(); ++k) cp = (cp << 6) | (static_cast<unsigned char>(text[i + static_cast<size_t>(k)]) & 0x3Fu);
        i += static_cast<size_t>(n);
        if (cp < 0x80 && cp != '^') continue;  // Orbitron has every printable ASCII character but « ^ »
        auto it = g_titleHas.find(cp);
        const bool has = it != g_titleHas.end() ? it->second : (g_titleHas[cp] = TTF_FontHasGlyph(title, cp));
        if (has) continue;
        bool known = false;
        for (const glyphs::Missing& m : g_missing) known = known || (m.codepoint == cp && m.text == text);
        if (!known && g_missing.size() < 256) g_missing.push_back({static_cast<int>(face), cp, std::string(text.substr(0, 120))});
        return FontFace::Bold;
    }
    return face;
}

}  // namespace

namespace glyphs {
const std::vector<Missing>& missing() { return g_missing; }
void clear() { g_missing.clear(); }
}  // namespace glyphs

// Every text is measured and drawn in the language in use (i18n::display: French → the
// language chosen), so that a measure always matches what is drawn.

Vec2 TextRenderer::measure(std::string_view text, FontFace face, float size) {
    text = i18n::display(text);
    face = faceFor(text, face, face == FontFace::Title ? font(FontFace::Title, 24) : nullptr);
    if (text.empty()) return {0.0f, size};
    return lineSize(text, face, static_cast<int>(std::lround(size)), size);
}

Vec2 TextRenderer::lineSize(std::string_view shown, FontFace face, int px, float size) {
    // 2.145 (docs/PERFORMANCE.md « Le HUD d'un raid »): kept with the wrapped sizes (the key's width 0: one line). A text
    // fitted to its room (fitFont, elide, the lines of a panel) is measured several times at every frame; SDL_ttf walked
    // its glyphs each time.
    const std::string& key = keyOf(shown, face, px, 0);
    if (auto it = sizes_.find(key); it != sizes_.end()) {
        it->second.lastUsed = now_;
        it->second.keep = std::max(it->second.keep, keepFor_);
        return it->second.size;
    }
    TTF_Font* f = font(face, px);
    if (!f) return {0.0f, size};
    int w = 0, h = 0;
    TTF_GetStringSize(f, shown.data(), shown.size(), &w, &h);
    const Vec2 out{static_cast<float>(w), static_cast<float>(h)};
    sizes_.emplace(key, Measured{out, now_, keepFor_});
    return out;
}

Vec2 TextRenderer::measureWrapped(std::string_view text, FontFace face, float size, float maxWidth) {
    text = i18n::display(text);
    if (text.empty()) return {0.0f, 0.0f};
    face = faceFor(text, face, face == FontFace::Title ? font(FontFace::Title, 24) : nullptr);
    const int px = static_cast<int>(std::lround(size)), wrap = std::max(1, static_cast<int>(maxWidth));
    std::string key = keyOf(text, face, px, wrap);
    if (auto it = sizes_.find(key); it != sizes_.end()) {
        it->second.lastUsed = now_;
        it->second.keep = std::max(it->second.keep, keepFor_);
        return it->second.size;
    }
    // Its texture already made (drawn): its size. Else SDL_ttf's measure, the same line breaking as
    // TTF_RenderText_Blended_Wrapped (GetWrappedLines, the same arguments): the texture drawWrapped would make has
    // exactly this width and height (tests/test_screen_loading.cpp). A text it cannot lay out (no visible width) is 0 × 0,
    // as it draws nothing.
    Vec2 out{0.0f, 0.0f};
    if (auto c = cache_.find(key); c != cache_.end()) {
        out = {static_cast<float>(c->second.texture->width()), static_cast<float>(c->second.texture->height())};
    } else if (TTF_Font* f = font(face, px)) {
        int w = 0, h = 0;
        if (TTF_GetStringSizeWrapped(f, text.data(), text.size(), wrap, &w, &h) && w > 0 && h > 0)
            out = {static_cast<float>(w), static_cast<float>(h)};
    }
    sizes_.emplace(std::move(key), Measured{out, now_, keepFor_});
    return out;
}

Vec2 TextRenderer::place(Vec2 pos, Vec2 size, const TextStyle& style) const {
    Vec2 p = pos;
    if (style.align == Align::Center) p.x -= size.x * 0.5f;
    if (style.align == Align::Right) p.x -= size.x;
    if (style.valign == VAlign::Middle) p.y -= size.y * 0.5f;
    if (style.valign == VAlign::Bottom) p.y -= size.y;
    return {std::round(p.x), std::round(p.y)};
}

void TextRenderer::tell(std::string_view shown, const Rect& box) {
    if (!listener_ || !renderer_ || SDL_GetRenderTarget(renderer_->sdl())) return;  // into a texture: not the screen yet
    const Rect* clip = renderer_->currentClip();
    listener_(shown, box, clip ? *clip : Rect{});
}

Vec2 TextRenderer::draw(std::string_view text, Vec2 pos, const TextStyle& style) {
    ++drawCount_;
    text = i18n::display(text);
    const FontFace face = faceFor(text, style.face, style.face == FontFace::Title ? font(FontFace::Title, 24) : nullptr);
    const int px = static_cast<int>(std::lround(style.size));
    // 2.145: a text not rasterised yet and drawn wholly transparent (a menu's plate before it slides in) is only measured
    // (the size of its texture to be): made when it shows, its cost spread over the frames of the appearance.
    if (!text.empty() && !listener_ && renderer_ && (renderer_->opacity() <= 0.0f || (style.color.a == 0 && style.glow <= 0.0f)) &&
        cache_.find(keyOf(text, face, px, 0)) == cache_.end())
        return lineSize(text, face, px, style.size);
    const Cached* c = get(text, face, px, 0);
    if (!c) return {0.0f, style.size};
    Vec2 size{static_cast<float>(c->texture->width()), static_cast<float>(c->texture->height())};
    Vec2 p = place(pos, size, style);
    if (style.glow > 0.0f) {
        Rect g{p.x - style.glow, p.y - style.glow * 0.5f, size.x + style.glow * 2, size.y + style.glow};
        renderer_->drawTexture(*renderer_->glowTexture(), nullptr, g, style.glowColor, BlendMode::Additive);
    }
    if (style.shadow) {
        Color sc = style.shadowColor;
        sc.a = static_cast<uint8_t>(sc.a * (style.color.a / 255.0f));
        renderer_->drawTexture(*c->texture, nullptr,
                               {p.x + style.shadowOffset, p.y + style.shadowOffset, size.x, size.y}, sc);
    }
    renderer_->drawTexture(*c->texture, nullptr, {p.x, p.y, size.x, size.y}, style.color);
    if (listener_) tell(text, {p.x, p.y, size.x, size.y});
    return size;
}

Vec2 TextRenderer::drawWrapped(std::string_view text, Vec2 pos, float maxWidth, const TextStyle& style) {
    ++drawCount_;
    text = i18n::display(text);
    const Cached* c =
        get(text, faceFor(text, style.face, style.face == FontFace::Title ? font(FontFace::Title, 24) : nullptr), static_cast<int>(std::lround(style.size)), std::max(1, static_cast<int>(maxWidth)));
    if (!c) return {0.0f, 0.0f};
    Vec2 size{static_cast<float>(c->texture->width()), static_cast<float>(c->texture->height())};
    Vec2 p = place(pos, size, style);
    if (style.shadow)
        renderer_->drawTexture(*c->texture, nullptr,
                               {p.x + style.shadowOffset, p.y + style.shadowOffset, size.x, size.y},
                               style.shadowColor);
    renderer_->drawTexture(*c->texture, nullptr, {p.x, p.y, size.x, size.y}, style.color);
    if (listener_) tell(text, {p.x, p.y, size.x, size.y});
    return size;
}

}  // namespace cosmic
