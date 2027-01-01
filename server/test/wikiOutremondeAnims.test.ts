/// <reference types="vite/client" />
// The animated sprites of the wiki of L'Outremonde (docs/online/WIKI_OUTREMONDE.md, « Sprites animés »): every creature
// moves, every attack of a guardian plays its clip, every mount ridden, form of Nova, power (but the magnet, which has
// no clip) and moving mechanic of a room has its sprite — cut from the game's sheets by tools/site/outremonde_art.py —
// and every frame lies inside its picture. Their weight stays under a bound: they are packed in the Worker.
import { describe, expect, it } from "vitest";
import { api } from "./helpers";

const files = import.meta.glob("../site/outremonde-anims*.js", { eager: true }) as Record<string, any>;
const sizes = import.meta.glob("../site/outremonde-anims*.js", { query: "?raw", import: "default", eager: true }) as Record<string, string>;
const anims = files["../site/outremonde-anims.js"];
const parts: Record<string, any> = { "": anims, creatures: files["../site/outremonde-anims-creatures.js"], gardiens: files["../site/outremonde-anims-gardiens.js"] };
const enemies = Object.values(import.meta.glob("../../data/enemies/*.json", { query: "?raw", import: "default", eager: true }) as Record<string, string>).map((s) => JSON.parse(s)).filter((e) => e.outremonde);

/** Width and height of a PNG data URI (its IHDR). */
function pngSize(uri: string): [number, number] {
    const b = atob(uri.slice(uri.indexOf(",") + 1, uri.indexOf(",") + 1 + 44));
    const u32 = (i: number) => ((b.charCodeAt(i) << 24) | (b.charCodeAt(i + 1) << 16) | (b.charCodeAt(i + 2) << 8) | b.charCodeAt(i + 3)) >>> 0;
    return [u32(16), u32(20)];
}

describe("sprites animés du wiki de l'Outremonde", () => {
    it("gives a clip to every creature, guardian attack, mount, form, power and moving mechanic", async () => {
        const index = (await api("GET", "/api/v1/web/wiki/outremonde")).body.data;
        const clip = (key: string | undefined) => (key ? anims.CLIPS[key] : undefined);
        for (const c of index.creatures) {
            const s = anims.SPRITES["creature/" + c.id];
            expect(clip(s?.move), c.id).toBeTruthy();
            // A guardian's attacks are what its page explains: each plays its own clip.
            if (c.guardian) for (const a of c.attacks) expect(clip(s.atk?.[a.id]), `${c.id} ${a.id}`).toBeTruthy();
            for (const key of Object.values(s.atk ?? {})) expect(clip(key as string)).toBeTruthy();
            const e = enemies.find((x) => x.id === c.id);
            if (e?.mount) expect(clip(s.ride), `${c.id} monture`).toBeTruthy();
        }
        for (const f of index.forms) expect(anims.SPRITES["forme/" + f.id]?.length, f.id).toBeGreaterThan(0);
        for (const p of index.powers) if (p.id !== "magnet") expect(anims.SPRITES["pouvoir/" + p.id]?.length, p.id).toBeGreaterThan(0);
        for (const m of ["geyser", "crusher", "crumble_platform", "bounce_pad", "updraft"]) expect(clip(anims.SPRITES["meca/" + m]), m).toBeTruthy();
    });

    it("draws every frame from its sheet, inside its picture and inside its clip's box", () => {
        const guardians = new Set(enemies.filter((e) => e.boss).map((e) => e.id));
        for (const [key, [sheet, w, h, frames]] of Object.entries(anims.CLIPS) as [string, [string, number, number, [number, number, number, number, number, number, number][]]][]) {
            const id = sheet.split("/")[1];
            const part = sheet.startsWith("creature/") ? (guardians.has(id) ? "gardiens" : "creatures") : "";
            const uri = parts[part].SHEETS[sheet];
            expect(uri, `${key}: ${sheet} dans outremonde-anims${part ? "-" + part : ""}.js`).toMatch(/^data:image\/png;base64,/);
            const [W, H] = pngSize(uri);
            expect(frames.length).toBeGreaterThan(0);
            for (const [x, y, fw, fh, ms, left, top] of frames) {
                expect(ms).toBeGreaterThan(0);
                if (x < 0) continue;
                expect(x + fw <= W && y + fh <= H, `${key}: image hors de sa planche`).toBe(true);
                expect(left >= 0 && top >= 0 && left + fw <= w && top + fh <= h, `${key}: image hors de son cadre`).toBe(true);
            }
        }
    });

    it("weighs what the documentation says, at most", () => {
        // docs/online/WIKI_OUTREMONDE.md, « Poids »: about 2.1 MB in all since the 2.249 (the thirteen regions with ten bosses
        // each, 1er janvier). More means fewer frames per clip (FRAMES of tools/site/outremonde_art.py) or the sheets served
        // another way; the Worker carries each file in pieces of 512 KiB (scripts/site-i18n.mjs).
        const total = Object.values(sizes).reduce((s, t) => s + t.length, 0);
        expect(total).toBeLessThan(2_300_000);
    });
});
