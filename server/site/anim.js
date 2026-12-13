// The animations of the game's sheets, shared by the explorer's preview (assets.js) and the « avant / après » of a
// texture's sheet (fiche.js): an animation's JSON (frameWidth/frameHeight, clips by row, start, count, fps or
// durations) read into clips, and their frames drawn on canvases, pixels kept sharp.
//
// 2.151: a sheet at ×2 or ×4 of the original (a high-resolution texture) has the same grid at that scale: its frame is
// read k times larger and drawn at the size of the original's; smoothed when it is made smaller.

export function loadImage(src) {
    return new Promise((resolve, reject) => {
        const img = new Image();
        img.onload = () => resolve(img);
        img.onerror = () => reject(new Error("image"));
        img.src = src;
    });
}

const int = (v, d = 0) => (Number.isInteger(v) && v >= 0 ? v : d);

/** The animation's clips (its JSON: frameWidth/frameHeight, clips by row, start, count, fps or durations). */
export function clipsOf(def, a) {
    const fw = int(def?.frameWidth, a.width) || a.width;
    const fh = int(def?.frameHeight, a.height) || a.height;
    const clips = [];
    if (def && typeof def.clips === "object" && def.clips && !Array.isArray(def.clips))
        for (const [name, c] of Object.entries(def.clips).slice(0, 200)) {
            if (!c || typeof c !== "object") continue;
            const count = Math.max(1, Math.min(1000, int(c.count, 1)));
            const fps = typeof c.fps === "number" && c.fps > 0.1 ? c.fps : 10;
            const durations = Array.from({ length: count }, (_v, i) =>
                Array.isArray(c.durations) && typeof c.durations[i] === "number" && c.durations[i] > 0.001 ? c.durations[i] : 1 / fps,
            );
            clips.push({ name, row: int(c.row), start: int(c.start), durations, loop: c.loop !== false });
        }
    return { fw, fh, clips };
}

/**
 * Plays `clip` of frames fw × fh, scaled by `scale`, on each canvas of `views` ([{canvas, image, k}]) — the same frame
 * on all of them; `k` (1, 2 or 4) is the image's resolution against the original's, its frames k·fw × k·fh. Returns
 * {setClip(clip), setPlaying(bool)}; stops by itself when the canvases leave the page.
 */
export function playClips(views, fw, fh, scale, firstClip) {
    let clip = firstClip;
    let frame = 0;
    let acc = 0;
    let last = 0;
    let playing = true;
    const draw = () => {
        for (const { canvas, image, k = 1 } of views) {
            const g = canvas.getContext("2d");
            // Enlarged: sharp pixels; made smaller (a ×2 or ×4 shown at the original's size): smoothed.
            g.imageSmoothingEnabled = k > scale;
            if (k > scale) g.imageSmoothingQuality = "high";
            g.clearRect(0, 0, canvas.width, canvas.height);
            if (image) g.drawImage(image, (clip.start + frame) * fw * k, clip.row * fh * k, fw * k, fh * k, 0, 0, fw * scale, fh * scale);
        }
    };
    const tick = (now) => {
        if (!views.some((v) => v.canvas.isConnected)) return;
        if (playing) {
            acc += last ? (now - last) / 1000 : 0;
            while (acc >= clip.durations[frame]) {
                acc -= clip.durations[frame];
                if (frame + 1 < clip.durations.length) frame++;
                else if (clip.loop) frame = 0;
                else {
                    acc = 0;
                    break;
                }
            }
            draw();
        }
        last = now;
        requestAnimationFrame(tick);
    };
    draw();
    requestAnimationFrame(tick);
    return {
        setClip(c) {
            clip = c;
            frame = 0;
            acc = 0;
            draw();
        },
        setPlaying(on) {
            playing = on;
        },
    };
}
