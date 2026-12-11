#pragma once
// Titan 20 / Horloger 4 (docs/RAIDS.md §50), display only: the transition from the lair's vestiaire into the arena of a raid's
// gigaboss, in its arena's motif (Skullmaw's two rows of fangs, Dreadfang's frost, Pyroclast's lava, Heartbreaker's beating
// heart, Voidworm's ring of flesh, Graviton's airlock, Titanus's portcullis, the Cœur's iris; the Jardinier's vines, the
// Colosse's hourglass, the Forgeron's grate, the Pèlerin's veil, the Bibliothécaire's page, the Sentinelle's needle, the
// Innommé's watch lid). 0.4 s closing over the vestiaire's last image, then 0.7 s opening on the arena, which keeps going under
// it: nothing waits for it, nothing is decided by it.
//
// Drawn only with the sheets of tools/assetgen/characters/arena_art.py (animations/arena_entry_<gigaboss>.json: its clips
// « close » and « open », full-screen images) and the vestiaire's own image: never a plain shape.

#include <string>
#include <utility>

#include "engine/rendering/Renderer.h"

namespace cosmic {

class ResourceManager;

class ArenaTransition {
public:
    static constexpr float kClose = 0.4f;  // game/raid/EntryFilms.h kEntryClose
    static constexpr float kOpen = 0.7f;   // kEntryOpen

    /// Starts it now in the motif of `style` (game/gameplay/ArenaStyles.h; a style without a motif: nothing).
    void start(int style);
    void stop() { style_ = -1; }
    void update(float dt) {
        if (style_ >= 0) t_ += dt;
        if (style_ >= 0 && t_ >= kClose + kOpen) style_ = -1;
    }
    bool active() const { return style_ >= 0; }
    /// Its first part: the vestiaire's last image is shown, not the world (when it was kept).
    bool frozen() const { return active() && t_ < kClose && captured_; }
    float time() const { return t_; }
    int style() const { return style_; }

    /// The world of the vestiaire drawn into a target while `on` (each frame there: its last image kept for the closing).
    /// Between the two, the world is drawn as usual; endCapture puts it on the screen.
    void beginCapture(Renderer& r, bool on);
    void endCapture(Renderer& r);
    /// The vestiaire's last image over the whole screen (while frozen()).
    void drawFrozen(Renderer& r) const;
    /// The motif over the world (under the HUD), covering the screen.
    void draw(Renderer& r, ResourceManager& res) const;

    /// The sheet of a style's motif (animations/arena_entry_<gigaboss>.json), "" without one.
    static std::string sheetOf(int style);
    /// Which image of its clip is shown `t` seconds after its start: the clip (« close », « open ») and the image (tests).
    static std::pair<const char*, int> frameAt(float t, int closeCount, int openCount);

private:
    int style_ = -1;
    float t_ = 0.0f;
    TexturePtr frame_;
    bool captured_ = false;
    bool capturing_ = false;
    SDL_Texture* below_ = nullptr;
};

}  // namespace cosmic
