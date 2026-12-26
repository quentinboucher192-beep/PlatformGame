/// <reference types="vite/client" />
// The chooser of Admin › Config › Boss et gardiens (site/bosses.js) is never late on the game: every boss of the
// catalogue has its place in a category and its picture in site/bosses-art.js (tools/site/boss_art.py writes both).
import { describe, expect, it } from "vitest";
import catalog from "../src/bossCatalog.json";

const art = Object.values(import.meta.glob("../site/bosses-art.js", { eager: true }))[0] as any;

describe("site: bosses by category", () => {
    it("places every boss once, with its picture", () => {
        const placed = art.GROUPS.flatMap((g: any) => g.subs.flatMap((s: any) => s.ids));
        const ids = (catalog as any).bosses.map((b: any) => b.id).sort();
        expect([...placed].sort()).toEqual(ids);
        for (const id of ids) expect(art.ART[id]?.length, id).toBe(4);
        expect(art.ATLAS.startsWith("data:image/png;base64,")).toBe(true);
    });
});
