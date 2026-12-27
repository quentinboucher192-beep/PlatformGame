// 2.223: the preview of an attack, played from the game's own sheets (the pack's files): its picture (its projectile's
// first frame, else its attacker's attack), and a loop of its wind-up, blow, recovery and cooldown with its numbers.
// Used by Config › Créatures selon la distance (config.js) and Boss et gardiens (bosses.js, 2.224).

import { clipsOf, loadImage } from "./anim.js";
import { fileUrl } from "./api.js";
import { fill, h } from "./dom.js";
import { language, t, tn } from "./i18n.js";

const num = (v, d) => (typeof v === "number" && Number.isFinite(v) ? v : d);
const SHOOTS = new Set(["projectile", "spread", "arc", "rain", "cloud_shot"]);
const LUNGES = new Set(["lunge", "charge", "dive"]);

const sheets = new Map(); // path of an animation → Promise<{fw, fh, clips, pivot, img} | null>
/** An animation of the game and its sheet, from the asset pack (null: missing). */
export function sheet(path) {
    if (!sheets.has(path))
        sheets.set(
            path,
            (async () => {
                const r = await fetch(fileUrl(path), { credentials: "same-origin" });
                if (!r.ok) return null;
                const def = await r.json();
                const img = await loadImage(fileUrl(def.texture));
                const { fw, fh, clips } = clipsOf(def, { width: img.naturalWidth, height: img.naturalHeight });
                const pivot = Array.isArray(def.pivot) ? def.pivot : [fw / 2, fh];
                return { fw, fh, clips: new Map(clips.map((c) => [c.name, c])), pivot, img };
            })().catch(() => null),
        );
    return sheets.get(path);
}

/** The frame of `clip` at `time` seconds (held on its last one when it does not loop). */
function frameAt(clip, time) {
    const total = clip.durations.reduce((s, d) => s + d, 0);
    let t = clip.loop ? time % total : Math.min(time, total - 1e-6);
    for (let i = 0; i < clip.durations.length; i++) if ((t -= clip.durations[i]) < 0) return i;
    return clip.durations.length - 1;
}

function drawFrame(g, s, clip, i, x, y, w, hgt) {
    g.drawImage(s.img, (clip.start + i) * s.fw, clip.row * s.fh, s.fw, s.fh, x, y, w, hgt);
}

/** The clip an attack plays on `s`: its own name, or (lent by another creature, as the game does) telegraph / attack. */
// 2.224: the sheets that draw a projectile, in the game's order (the first that has the clip), for an attack that does
// not name its sheet (a boss's: its definition as the game reads it). Given by the page (GET /site/editor/catalog).
let projectileSheets = [];
export function useProjectileSheets(list) {
    projectileSheets = Array.isArray(list) ? list : [];
}

/** The sheet of `a`'s projectile (the game's « drone_bolt » when it names none), or null. */
async function projectileOf(a) {
    const clip = typeof a.projectile === "string" ? a.projectile : "drone_bolt";
    for (const path of a.projectileSheet ? [a.projectileSheet] : projectileSheets) {
        const s = await sheet(path);
        if (s?.clips.has(clip)) return s;
    }
    return null;
}

function attackClip(s, name, fallback) {
    return s?.clips.get(name) ?? s?.clips.get(fallback) ?? s?.clips.get("idle") ?? null;
}

/** The attack's picture: its projectile's first frame, else its attacker's attack frame, fitted into px × px. */
export function attackIcon(a, from, px = 28) {
    const canvas = h("canvas", { class: "attack-icon", width: String(px), height: String(px), "aria-hidden": "true" });
    (async () => {
        const proj = SHOOTS.has(a.type) || typeof a.projectile === "string" ? await projectileOf(a) : null;
        const s = proj ?? (await sheet(from.animation));
        const clip = s === proj ? proj.clips.get(a.projectile ?? "drone_bolt") : attackClip(s, a.attackAnim ?? "attack", "attack");
        if (!s || !clip) return;
        const g = canvas.getContext("2d");
        g.imageSmoothingEnabled = false;
        const k = Math.min(px / s.fw, px / s.fh);
        drawFrame(g, s, clip, s === proj ? 0 : Math.floor(clip.durations.length / 2), (px - s.fw * k) / 2, (px - s.fh * k) / 2, s.fw * k, s.fh * k);
    })();
    return canvas;
}

/**
 * Plays attack `a` by `who` on `canvas`, in a loop: its wind-up, its blow, its recovery and its cooldown; its shots
 * leave with their speed, spread and gravity, the area it reaches marked (its range, its minimum one).
 * shortcut: homing, rebounds and the special rules of a kind (vortex, mirror…) are not drawn; the panel says so.
 */
async function playAttack(canvas, who, a) {
    const [s, proj] = await Promise.all([sheet(who.animation), SHOOTS.has(a.type) || typeof a.projectile === "string" ? projectileOf(a) : null]);
    const g = canvas.getContext("2d");
    const W = canvas.width, H = canvas.height, ground = H - 14, x0 = 44;
    const T = num(a.telegraph, 0.5), A = num(a.active, 0.2), R = num(a.recover, 0.5), C = num(a.cooldown, 1.5);
    const range = num(a.range, 28), minRange = num(a.minRange, 0), type = a.type ?? "melee";
    const fw = s?.fw ?? who.size[0], fh = s?.fh ?? who.size[1];
    const sc = Math.max(0.5, Math.min(2, (W - x0 - 30) / Math.max(range, 60), (H - 30) / fh));
    const tele = attackClip(s, a.telegraphAnim ?? "telegraph", "telegraph");
    const blow = attackClip(s, a.attackAnim ?? "attack", "attack");
    const idle = s?.clips.get("idle") ?? null;
    const shotClip = proj?.clips.get(a.projectile ?? "drone_bolt") ?? null;
    const shoots = SHOOTS.has(type) || typeof a.projectile === "string";
    const color = getComputedStyle(canvas).color || "#ccc";
    let start = 0, last = 0, cycle = -1, shots = [];
    const fire = () => {
        const n = Math.max(1, Math.min(12, num(a.count, 1))), speed = num(a.projectileSpeed, 160), grav = num(a.gravity, 0), spread = num(a.spread, 0);
        let up = 0;
        if (type === "arc" && grav > 0) up = Math.asin(Math.min(1, (range * grav) / (speed * speed))) / 2 || Math.PI / 4;
        for (let i = 0; i < n; i++) {
            const ang = up + ((i - (n - 1) / 2) * spread * Math.PI) / 180;
            if (type === "rain") shots.push({ x: x0 + (range - ((i - (n - 1) / 2) * 18)) * sc, y: 6, vx: 0, vy: speed * sc, g: 0, born: 0 });
            else shots.push({ x: x0 + fw * sc * 0.4, y: ground - fh * sc * 0.55, vx: Math.cos(ang) * speed * sc, vy: -Math.sin(ang) * speed * sc, g: grav * sc, born: 0 });
        }
    };
    const tick = (now) => {
        if (!canvas.isConnected) return;
        start ||= now;
        const dt = last ? Math.min(0.05, (now - last) / 1000) : 0;
        last = now;
        const el = (now - start) / 1000, loop = T + A + R + C, t = el % loop;
        if (Math.floor(el / loop) !== cycle && t >= T) {
            cycle = Math.floor(el / loop);
            if (shoots) fire();
        }
        g.clearRect(0, 0, W, H);
        g.globalAlpha = 1;
        g.strokeStyle = color;
        g.fillStyle = color;
        g.fillRect(0, ground, W, 1);
        // Its reach: from its minimum range (if any) to its range, dashed.
        g.setLineDash([4, 4]);
        g.beginPath();
        g.moveTo(x0 + range * sc, ground - fh * sc - 8);
        g.lineTo(x0 + range * sc, ground);
        if (minRange > 0) {
            g.moveTo(x0 + minRange * sc, ground - 10);
            g.lineTo(x0 + minRange * sc, ground);
        }
        g.stroke();
        g.setLineDash([]);
        const active = t >= T && t < T + A;
        if (active && !shoots) {
            g.globalAlpha = 0.3;
            g.fillStyle = "#e5484d";
            g.fillRect(x0 + minRange * sc, ground - fh * sc, (range - minRange) * sc, fh * sc);
            g.globalAlpha = 1;
        }
        let dx = 0;
        if (LUNGES.has(type) && t >= T && t < T + A + R) dx = Math.min(range, num(a.lungeSpeed, 260) * Math.min(t - T, A)) * sc;
        const [clip, time] = t < T ? [tele, t] : t < T + A + R ? [blow, t - T] : [idle, t - T - A - R];
        if (s && clip) {
            g.imageSmoothingEnabled = false;
            drawFrame(g, s, clip, frameAt(clip, time), x0 + dx - s.pivot[0] * sc, ground - s.pivot[1] * sc, fw * sc, fh * sc);
        } else g.fillRect(x0 + dx - (who.size[0] * sc) / 2, ground - who.size[1] * sc, who.size[0] * sc, who.size[1] * sc);
        shots = shots.filter((p) => p.x > -20 && p.x < W + 20 && p.y < ground + 4 && (p.born += dt) < 6);
        for (const p of shots) {
            p.vy += p.g * dt;
            p.x += p.vx * dt;
            p.y += p.vy * dt;
            if (shotClip) {
                const w = proj.fw * sc, hh = proj.fh * sc;
                g.imageSmoothingEnabled = false;
                drawFrame(g, proj, shotClip, frameAt(shotClip, p.born), p.x - w / 2, p.y - hh / 2, w, hh);
            } else {
                g.beginPath();
                g.arc(p.x, p.y, Math.max(2, num(a.projectileRadius, 4) * sc), 0, Math.PI * 2);
                g.fill();
            }
        }
        requestAnimationFrame(tick);
    };
    requestAnimationFrame(tick);
}

/** The preview of `a` (from creature `from`) thrown by `who`: played, then its numbers. */
export function showPreview(panel, who, a, from, types) {
    const nf = new Intl.NumberFormat(language() === "en" ? "en" : "fr", { maximumFractionDigits: 2 });
    const s = (v) => t("{0} s", nf.format(v));
    const type = a.type ?? "melee";
    const shoots = SHOOTS.has(type) || typeof a.projectile === "string";
    const rows = [
        [t("Genre"), tn(types?.[type] ?? type)],
        [t("Dégâts de base"), nf.format(num(a.damage, 1))],
        [t("Portée"), num(a.minRange, 0) > 0 ? t("{0} à {1} px", nf.format(a.minRange), nf.format(num(a.range, 28))) : t("{0} px", nf.format(num(a.range, 28)))],
        [t("Préparation"), s(num(a.telegraph, 0.5))],
        [t("Coup"), s(num(a.active, 0.2))],
        [t("Repos"), s(num(a.recover, 0.5))],
        [t("Recharge"), s(num(a.cooldown, 1.5))],
        shoots ? [t("Tirs"), num(a.spread, 0) > 0 ? t("{0}, écartés de {1}°", nf.format(num(a.count, 1)), nf.format(a.spread)) : nf.format(num(a.count, 1))] : null,
        shoots ? [t("Vitesse du tir"), t("{0} px/s", nf.format(num(a.projectileSpeed, 160)))] : null,
        shoots && num(a.gravity, 0) > 0 ? [t("Gravité"), t("{0} px/s²", nf.format(a.gravity))] : null,
        LUNGES.has(type) ? [t("Vitesse du bond"), t("{0} px/s", nf.format(num(a.lungeSpeed, 260)))] : null,
        [t("Recul"), t("{0} px/s", nf.format(num(a.knockback, 170)))],
        a.des > 0 ? [t("Débloquée"), t("dès {0} salles", a.des * 20)] : null,
    ].filter(Boolean);
    const canvas = h("canvas", { class: "attack-preview", width: "480", height: "150", role: "img", "aria-label": t("Aperçu animé de « {0} »", tn(a.name)) });
    fill(
        panel,
        h("h3", {}, attackIcon(a, from), " ", t("Aperçu : {0}", tn(a.name))),
        from.id !== who.id ? h("p", { class: "dim small" }, t("Attaque de {0}, lancée par {1} avec ses propres animations.", tn(from.name), tn(who.name))) : null,
        canvas,
        h("dl", { class: "attack-stats" }, rows.map(([k, v]) => [h("dt", {}, k), h("dd", {}, v)])),
        h("p", { class: "dim small" }, t("Schéma : les tirs partent droit devant avec leur vitesse, leur écart et leur gravité ; la zone rouge est celle que touche un coup. Les tirs à tête chercheuse et les règles propres à certaines attaques ne sont pas dessinés. Les dégâts sont ceux de la définition, avant le % de coups d'un palier de l'Outremonde.")),
    );
    panel.hidden = false;
    playAttack(canvas, who, a);
    panel.scrollIntoView({ block: "nearest" });
}
