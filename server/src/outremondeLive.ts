// The player's own progress in L'Outremonde, shown live on the wiki's map (docs/online/WIKI_OUTREMONDE.md, « Ma
// progression »): sent by the game while it plays signed in, read back by the site for the same player only. Display
// only, never shown to anyone else, never a record. The server trusts none of it: it keeps only the rooms of its own
// catalogue (src/wikiOutremonde.generated.json, the world of its delivery), so a room of another version of the world
// is left out, and reads the list again against that catalogue on every reading.
import outremonde from "./wikiOutremonde.generated.json";
import { requireAuth } from "./auth";
import { json, nowIso, readJsonObject, type Ctx } from "./http";
import { rateLimit, RULES } from "./ratelimit";
import { Validator } from "./validate";

const ROOMS: ReadonlySet<string> = new Set(Object.values(outremonde.regions).flatMap((r) => r.rooms.map((x) => x.id)));
const ROOM_RE = /^[a-z0-9_-]{1,64}$/;
const MAX_ROOMS = 5000; // the whole world at 500 hours (about 4 200 rooms), with room to spare
const MAX_BYTES = 160 * 1024;

export interface OutremondeLive {
    room: string; // where Nova is ("" : outside L'Outremonde, or a room this world does not know)
    at: [number, number] | null; // where in that room, from its top left corner (0 to 1 each way)
    visited: string[];
    done: string[];
}

/** The rooms of `list` this server knows, each once, in their order; `null` if it is no list of room ids. */
function rooms(list: unknown): string[] | null {
    if (!Array.isArray(list) || list.length > MAX_ROOMS) return null;
    if (!list.every((id) => typeof id === "string" && ROOM_RE.test(id))) return null;
    return [...new Set(list as string[])].filter((id) => ROOMS.has(id));
}

/** What is kept of what the game sent, or of a row read back: the rooms known here, a room done is a room visited. */
export function cleanLive(o: { room?: unknown; at?: unknown; visited?: unknown; done?: unknown }): OutremondeLive {
    const visited = rooms(o.visited) ?? [];
    const seen = new Set(visited);
    const done = (rooms(o.done) ?? []).filter((id) => seen.has(id));
    const room = typeof o.room === "string" && ROOMS.has(o.room) ? o.room : "";
    const at = room && Array.isArray(o.at) && o.at.length === 2 && o.at.every((n) => typeof n === "number" && n >= 0 && n <= 1) ? (o.at as [number, number]) : null;
    return { room, at, visited, done };
}

/** PUT /players/me/outremonde {room, at, visited, done}: the game's progress in L'Outremonde, replaced. */
export async function putOutremonde(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    await rateLimit(ctx, RULES.outremondeLive, "player:" + me);
    const body = await readJsonObject(ctx, MAX_BYTES);
    const v = new Validator(body, ["room", "at", "visited", "done"]);
    v.str("room", { max: 64, optional: true });
    for (const f of ["visited", "done"]) if (body[f] !== undefined && rooms(body[f]) === null) v.fail(f, "liste d'identifiants de salles attendue");
    if (body.at !== undefined && body.at !== null && !(Array.isArray(body.at) && body.at.length === 2 && body.at.every((n) => typeof n === "number" && n >= 0 && n <= 1)))
        v.fail("at", "deux nombres entre 0 et 1 attendus");
    v.done();
    const live = cleanLive(body);
    const now = nowIso();
    await ctx.env.DB.prepare(
        `INSERT INTO player_outremonde (player_id, data, updated_at) VALUES (?1, ?2, ?3)
         ON CONFLICT (player_id) DO UPDATE SET data = excluded.data, updated_at = excluded.updated_at`,
    )
        .bind(me, JSON.stringify(live), now)
        .run();
    return json(ctx, { ...live, updated_at: now });
}

/** GET /players/me/outremonde: what the game last sent, for this player only (null: nothing yet). */
export async function getOutremonde(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const row = await ctx.env.DB.prepare("SELECT data, updated_at FROM player_outremonde WHERE player_id = ?1")
        .bind(auth.player.id)
        .first<{ data: string; updated_at: string }>();
    if (!row) return json(ctx, { progress: null });
    let o: Record<string, unknown> | null = null;
    try {
        o = JSON.parse(row.data);
    } catch {
        // a damaged row reads as nothing sent: the game's next sending writes it again
    }
    if (!o || typeof o !== "object") return json(ctx, { progress: null });
    return json(ctx, { progress: { ...cleanLive(o), updated_at: row.updated_at } });
}
