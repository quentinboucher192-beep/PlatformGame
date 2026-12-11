// Invitations told within seconds, even during a run (migration 0305; docs/RAIDS.md « Tester avec des joueurs
// invités », docs/COOP.md « Salons en ligne »).
//
// Every invitation that waits for an answer stamps its player's `players.invited_at`: a test of a raid
// (raidTests.ts, whatever the player muted: the invitation is not a notification), a coop room
// (coop.ts), a clan's raid in common or a call to register (raids.ts). The game asks
// GET /invitations/pulse every 4 s while it is active (15 s idle, never without a session): the answer
// comes from the session's own row, read anyway to check the token, so a pulse costs ONE read of D1 and
// no write (no rate_limits row: its limits are counted in the isolate's memory). When `invited_at`
// changed, the game fetches its invitations at once (GET /social/unread, /coop/invitations, the
// notifications) and shows them, during a run too.

import { requireAuth } from "./auth";
import { json, log, nowIso, type Ctx } from "./http";
import { RULES, memoryLimit } from "./ratelimit";

/** How often the game asks while active (it waits 15 s while idle; the server only bounds it). */
export const PULSE_SECONDS = 4;

/**
 * The players in `ids` were just invited: their next pulse says so. One statement whatever the
 * number; never fails the invitation itself (before migration 0305: nothing is stamped).
 */
export async function stampInvited(ctx: Ctx, ids: string[], at = nowIso()): Promise<void> {
    const list = [...new Set(ids.filter((x) => typeof x === "string" && x.length > 0))];
    if (!list.length) return;
    try {
        await ctx.env.DB.prepare("UPDATE players SET invited_at = ?1 WHERE id IN (SELECT value FROM json_each(?2))")
            .bind(at, JSON.stringify(list))
            .run();
    } catch (e) {
        log("error", "invited_stamp_failed", { error: e instanceof Error ? e.message : String(e) });
    }
}

/**
 * GET /invitations/pulse: `invited_at` of my account (null: never invited) and the server's time. The
 * global limit of the reads (one D1 write per request) does not apply here: index.ts leaves this route
 * out of it, and it is bounded in memory per IP and per player instead.
 */
export async function pulse(ctx: Ctx): Promise<Response> {
    memoryLimit(ctx, RULES.pulseIp, "ip:" + ctx.ip);
    const auth = await requireAuth(ctx);
    memoryLimit(ctx, RULES.pulsePlayer, "player:" + auth.player.id);
    return json(ctx, { invited_at: auth.player.invited_at ?? null, server_time: nowIso(), poll_seconds: PULSE_SECONDS });
}
