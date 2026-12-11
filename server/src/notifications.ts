// Notification centre (Cosmic Online 2.9): new levels of followed creators, new versions of
// favorite levels, replies and reactions to comments, comments on one's levels and (2.19)
// on one's runs of the leaderboards, new followers (and, with the collaborative projects,
// invitations, roles and versions).
// Repeated events merge while unread (group_key) so that a busy comment never floods the
// list; players turn categories off in their settings. The player is always the session.

import { requireAuth } from "./auth";
import { Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { Validator, paging } from "./validate";

export const NOTIFICATION_KINDS = [
    "new_level", //         a followed creator published a new level
    "level_update", //      a new version of a favorite level
    "comment_reply", //     a reply to one of my comments
    "comment_reaction", //  reactions to one of my comments
    "level_comment", //     comments on one of my levels
    "new_follower", //      someone follows me
    "project_invite", //    collaborative projects (phase 2)
    "project_role",
    "project_version",
    "project_mention",
    "project_reply", //     an answer to my message in a project's chat
    "project_removed", //   an administrator removed me from a project
    "race_verified", //     someone finished first an EXTRÊME level I raced on (or created)
    "run_comment", //       comments on one of my runs of the leaderboards (2.19)
    "challenge_featured", // one of my community levels is a challenge: of the day (2.32), of the week or of the month (2.33)
    "record_beaten", //     my world record (first place of a campaign leaderboard) was beaten (2.30.2)
    "challenge_reward", //  rewards won at a challenge, once its period is over (2.43)
    "security", //          2.47: the account and its computer (login refused elsewhere, bound, unbound by an admin); 2.50: migrations
    "coop_invite", //       2.62: a friend invites me to play an EXTRÊME level in a team
    "clan", //              2.66: my clan (invitation, application to answer, accepted, excluded, chief, dissolved)
    "raid", //              clan raids (raids.ts): events scheduled or announced, reminders, registrations, invitations
    "gift", //              gifts of an administrator (gifts.ts), merged while unread (count: the gifts)
] as const;
export type NotificationKind = (typeof NOTIFICATION_KINDS)[number];

/** Filter groups of the notification screen. */
const GROUPS: Record<string, NotificationKind[]> = {
    creators: ["new_level", "level_update", "new_follower", "race_verified", "challenge_featured"],
    comments: ["comment_reply", "comment_reaction", "level_comment", "run_comment"],
    projects: ["project_invite", "project_role", "project_version", "project_mention", "project_reply", "project_removed"],
    // The panel « Notifications de raid » of CLANS › RAIDS.
    raids: ["raid"],
};
const MAX_PER_PLAYER = 500;

export interface NotifyOptions {
    actor?: string | null;
    levelId?: string | null;
    commentId?: string | null;
    data?: Record<string, unknown>;
    /** Merge with an unread notification of the same key (count + 1) instead of adding one. */
    groupKey?: string | null;
}

/** SQL fragment: the recipient (column `rcol`) did not turn this kind off (bound at ?k). */
const accepts = (rcol: string, k: string) => `instr(',' || (SELECT notifications_off FROM players WHERE id = ${rcol}) || ',', ',' || ${k} || ',') = 0`;

/** One notification for one player (skipped for oneself, blocks, or a category turned off). */
export async function notify(ctx: Ctx, recipient: string, kind: NotificationKind, o: NotifyOptions = {}): Promise<void> {
    if (o.actor && o.actor === recipient) return;
    const now = nowIso();
    const data = JSON.stringify(o.data ?? {});
    const db = ctx.env.DB;
    const ok = await db
        .prepare(
            `SELECT 1 AS x FROM players p WHERE p.id = ?1 AND ${accepts("p.id", "?2")}
               AND NOT EXISTS (SELECT 1 FROM player_blocks b WHERE (b.player_id = ?1 AND b.blocked_id = ?3) OR (b.player_id = ?3 AND b.blocked_id = ?1))`,
        )
        .bind(recipient, kind, o.actor ?? "")
        .first();
    if (!ok) return;
    if (o.groupKey) {
        const merged = await db
            .prepare(
                `UPDATE notifications SET count = count + 1, actor_id = ?3, data = ?4, created_at = ?5
                 WHERE player_id = ?1 AND group_key = ?2 AND read_at IS NULL`,
            )
            .bind(recipient, o.groupKey, o.actor ?? null, data, now)
            .run();
        if (merged.meta.changes > 0) return;
    }
    await db
        .prepare(
            `INSERT INTO notifications (id, player_id, kind, actor_id, level_id, comment_id, data, group_key, count, created_at)
             VALUES (lower(hex(randomblob(16))), ?1, ?2, ?3, ?4, ?5, ?6, ?7, 1, ?8)`,
        )
        .bind(recipient, kind, o.actor ?? null, o.levelId ?? null, o.commentId ?? null, data, o.groupKey ?? null, now)
        .run();
}

/**
 * The same notification for many players at once, chosen by `recipientsSql` (a SELECT of
 * player ids, binding ?1 = actor and ?2 = level). One statement whatever the audience.
 */
export async function notifyMany(
    ctx: Ctx,
    recipientsSql: string,
    kind: NotificationKind,
    o: NotifyOptions & { actor: string; levelId: string },
): Promise<number> {
    const res = await ctx.env.DB.prepare(
        `INSERT INTO notifications (id, player_id, kind, actor_id, level_id, data, count, created_at)
         SELECT lower(hex(randomblob(16))), r.pid, ?3, ?1, ?2, ?4, 1, ?5 FROM (${recipientsSql}) r
         WHERE r.pid <> ?1 AND ${accepts("r.pid", "?3")}
           AND NOT EXISTS (SELECT 1 FROM player_blocks b WHERE (b.player_id = r.pid AND b.blocked_id = ?1) OR (b.player_id = ?1 AND b.blocked_id = r.pid))`,
    )
        .bind(o.actor, o.levelId, kind, JSON.stringify(o.data ?? {}), nowIso())
        .run();
    return res.meta.changes;
}

interface NotificationRow {
    id: string;
    kind: NotificationKind;
    actor_id: string | null;
    level_id: string | null;
    comment_id: string | null;
    data: string;
    count: number;
    created_at: string;
    read_at: string | null;
    actor_name: string | null;
    actor_avatar: string | null;
}

/** The French sentence of a notification (the client shows it as is). */
function sentence(n: NotificationRow, d: Record<string, string>): string {
    const who = n.actor_name ?? "Un joueur";
    const more = n.count > 1 ? ` (+${n.count - 1})` : "";
    switch (n.kind) {
        case "new_level":
            return `${who} vient de publier un nouveau niveau : ${d.title ?? ""}`;
        case "level_update":
            return `Nouvelle version d'un de vos favoris : ${d.title ?? ""} (v${d.version ?? "?"})`;
        case "comment_reply":
            return n.count > 1 ? `${n.count} réponses à votre commentaire sur ${d.title ?? ""}` : `${who} a répondu à votre commentaire sur ${d.title ?? ""}`;
        case "comment_reaction":
            return n.count > 1 ? `${n.count} réactions à votre commentaire sur ${d.title ?? ""}` : `${who} a réagi à votre commentaire sur ${d.title ?? ""}`;
        case "level_comment":
            return n.count > 1 ? `${n.count} nouveaux commentaires sur ${d.title ?? ""}` : `${who} a commenté ${d.title ?? ""}`;
        case "new_follower":
            return `${who} vous suit${more}`;
        case "project_invite":
            return `${who} vous invite dans le projet ${d.project ?? ""}`;
        case "project_role":
            return `Votre rôle dans ${d.project ?? ""} est maintenant : ${d.role ?? ""}`;
        case "project_version":
            return `Nouvelle version de ${d.project ?? ""} : ${d.version ?? ""}`;
        case "project_mention":
            return `${who} vous a mentionné dans ${d.project ?? ""}`;
        case "project_reply":
            return n.count > 1 ? `${n.count} réponses à vos messages dans ${d.project ?? ""}` : `${who} a répondu à votre message dans ${d.project ?? ""}`;
        case "race_verified":
            return `${who} a vérifié ${d.title ?? ""} : premier à finir ce niveau EXTRÊME`;
        case "project_removed":
            return `Vous avez été retiré du projet ${d.project ?? ""}`;
        case "run_comment":
            return n.count > 1
                ? `${n.count} nouveaux commentaires sur votre course : ${d.level_name ?? d.title ?? ""}`
                : `${who} a commenté votre course : ${d.level_name ?? d.title ?? ""}`;
        case "challenge_featured":
            // 2.33: the kind of the challenge (older notifications: the day).
            return `Votre niveau « ${d.title ?? ""} » est le défi ${d.challenge_kind === "weekly" ? "de la semaine" : d.challenge_kind === "monthly" ? "du mois" : "du jour"} !`;
        case "record_beaten":
            return `${who} a battu votre record mondial sur ${d.title ?? ""} (${d.category_label ?? ""}) : ${d.time ?? ""} contre ${d.previous ?? ""}`;
        case "challenge_reward":
            return rewardSentence(d as unknown as Record<string, unknown>);
        case "security":
            return securitySentence(d, n.count);
        case "coop_invite":
            return `${who} vous invite à jouer en équipe : ${d.title ?? ""}`;
        case "clan":
            return clanSentence(d, who);
        case "raid":
            return raidSentence(d as unknown as Record<string, unknown>, who, n.count);
        case "gift":
            return n.count > 1 ? `Vous avez reçu ${n.count} cadeaux` : `${who} vous a envoyé un cadeau`;
    }
}

/** « raid court », « raid standard », « raid légendaire ». */
function raidFormatName(format: unknown): string {
    return format === "court" ? "raid court" : format === "legendaire" ? "raid légendaire" : "raid standard";
}

/** « 24 h », « 1 h », « 10 min ». */
function raidDelay(minutes: number): string {
    if (!(minutes > 0)) return "quelques instants";
    return minutes >= 60 ? `${Math.round(minutes / 60)} h` : `${Math.round(minutes)} min`;
}

/** Clan raids (raids.ts writes `event`, `raid_name`, `format`, and `tag`, `from_tag`, `minutes` when they apply). Never a time: each game shows it in its own zone. */
function raidSentence(d: Record<string, unknown>, who: string, count: number): string {
    const s = (k: string) => (typeof d[k] === "string" ? (d[k] as string) : "");
    const raid = `${s("raid_name") || "Asterion"} (${raidFormatName(d.format)})`;
    const tag = s("tag") ? `[${s("tag")}]` : "votre clan";
    switch (s("event")) {
        case "world":
            return `Événement mondial annoncé : ${raid}`;
        case "open":
            return `Inscriptions ouvertes : ${raid}, événement mondial`;
        case "scheduled":
            return `${who} a programmé un raid du clan : ${raid}`;
        case "clan_registered":
            return `${who} a inscrit ${tag} à ${raid} : inscrivez-vous`;
        case "joined":
            return `${tag} participe au raid commun ${raid} : inscrivez-vous`;
        case "reminder":
            return `Rappel : ${raid} commence dans ${raidDelay(Number(d.minutes))}`;
        case "start":
            return `C'est l'heure : ${raid} commence, rejoignez votre groupe`;
        case "member_in":
            return count > 1 ? `${count} membres se sont inscrits à ${raid}` : `${who} s'est inscrit à ${raid}`;
        case "member_out":
            return count > 1 ? `${count} membres se sont désinscrits de ${raid}` : `${who} s'est désinscrit de ${raid}`;
        case "invite":
            return `[${s("from_tag")}] invite ${tag} à un raid commun : ${raid}`;
        case "invite_accepted":
            return `${tag} a accepté votre raid commun : ${raid}`;
        case "invite_declined":
            return `${tag} a refusé votre raid commun : ${raid}`;
        case "leader":
            return `Vous êtes le chef de raid de ${tag} pour ${raid}`;
        // 2.80 (raidTests.ts): an administrator invites me to a test of a raid (answered in the game). 0305: the raid
        // named (`raid`: Asterion or L'Horloger), the test's kind by `mode` (an older notification: its `title`).
        case "test_invite": {
            const kind = d.mode === "zone" ? "une zone" : d.mode === "raid" ? "raid complet simulé" : s("title") || "administration";
            return d.raid === "horloger"
                ? `${who} vous invite à un test de L'Horloger (${kind}) : répondez dans les 3 minutes`
                : `${who} vous invite à un test d'Asterion (${kind}) : répondez dans les 3 minutes`;
        }
        case "call":
            return `${who} vous invite à vous inscrire : ${raid}`;
        // §52 (docs/RAIDS.md): the event deleted before its start (raids.ts deleteEvent); each game adds its date, at its own time
        // (« — ven. 18 déc. 21:00 », from `starts_at`).
        case "cancelled":
            return `Événement annulé : ${raid}`;
        case "moved":
            return `Horaire modifié : ${raid}`;
        case "withdrawn":
            return `${tag} s'est retiré de ${raid} : votre inscription est annulée`;
        // 2.72 (raidHeart.ts): the Cœur d'Asterion opens (the seven gigaboss fell), then falls (validated).
        case "heart_open":
            return `Le Cœur d'Asterion s'ouvre : les sept gigaboss sont tombés, rejoignez le combat final de ${raid}`;
        case "heart_fallen":
            return `Asterion est tombé ! Le Cœur a cédé sous les coups de tous les clans (${raid}) : vos récompenses vous attendent`;
        // 2.81 (raidHeart.ts), §43: « Le Balancier », watched together by the clans present at the fall.
        case "heart_film":
            return `Asterion est tombé — regarder le film avec votre clan : « Le Balancier » (${raid})`;
        // Raid 2 « L'Horloger » (raidHorlogerGrants.ts): l'Innommé pushed back (its shared fall validated), told once.
        case "innomme_pushed":
            return `L'Innommé est repoussé ! Tous les groupes l'ont renvoyé derrière la montre (${raid}) : vos récompenses vous attendent`;
        // 2.69 (raidWorld.ts): the official result of a world event, a suspension, a catch-up session.
        case "results": {
            const outcome = d.outcome === "vaincu" ? "Asterion est tombé" : "Asterion a survécu";
            const rank = Number(d.rank) > 0 ? ` · ${tag} ${Number(d.rank) === 1 ? "1er" : `${Number(d.rank)}e`} sur ${Number(d.clans) || 0} clans` : "";
            return `Résultats officiels de ${raid} : ${outcome} (progression mondiale ${Number(d.progress) || 0} %)${rank}`;
        }
        case "suspended":
            return `Événement suspendu par les administrateurs : ${raid} (rien ne compte jusqu'à la reprise)`;
        case "resumed":
            return Number(d.minutes) > 0 ? `Événement repris : ${raid}, fin repoussée de ${Number(d.minutes)} min` : `Événement repris : ${raid}`;
        case "catchup":
            return `Session de rattrapage ouverte : ${raid} pendant ${Number(d.days) || 7} jour(s), récompenses argentées`;
        default:
            return `Du nouveau sur un raid : ${raid}`;
    }
}

/** 2.66: my clan (clans.ts writes `event`, `name` and `tag`). */
function clanSentence(d: Record<string, string>, who: string): string {
    const clan = `[${d.tag ?? ""}] ${d.name ?? ""}`;
    switch (d.event) {
        case "invite":
            return `${who} vous invite dans le clan ${clan}`;
        case "apply":
            return `${who} demande à rejoindre votre clan ${clan}`;
        case "accepted":
            return `Bienvenue dans le clan ${clan} : votre candidature est acceptée`;
        case "kicked":
            return `Vous avez été exclu du clan ${clan}`;
        case "leader":
            return `Vous êtes maintenant le chef du clan ${clan}`;
        case "dissolved":
            return (d as Record<string, unknown>).by_admin === true ? `Le clan ${clan} a été dissous par la modération` : `Le clan ${clan} a été dissous par son chef`;
        default:
            return `Du nouveau dans votre clan ${clan}`;
    }
}

/** 2.47: the account and its computer. */
function securitySentence(d: Record<string, string>, count: number): string {
    const where = d.country ? ` (${d.country})` : "";
    switch (d.reason) {
        case "login_refused":
            return count > 1
                ? `Connexions refusées depuis un autre ordinateur${where} : ${count} tentatives avec votre mot de passe.`
                : `Connexion refusée depuis un autre ordinateur${where} : quelqu'un a saisi votre mot de passe.`;
        case "device_bound":
            return `Votre compte est maintenant lié à cet ordinateur (« ${d.device_name ?? "Mon ordinateur"} ») : il ne s'utilise plus ailleurs.`;
        case "device_rebound":
            return `Votre compte est maintenant lié à un nouvel ordinateur (« ${d.device_name ?? "Mon ordinateur"} »).`;
        case "admin_unbound":
            return "Un admin a délié votre compte de son ordinateur : la prochaine connexion, depuis n'importe quel ordinateur, le liera de nouveau.";
        case "admin_bound":
            return "Un admin a lié votre compte à un nouvel ordinateur.";
        // 2.50: « Migrer vers un nouveau compte » (accountMigration.ts).
        case "migration_in": {
            const from = d.from_username ?? "votre ancien compte";
            return d.action === "progress_restore"
                ? `Les données de ${from} ont été migrées sur votre compte : restaurez la progression de son ordinateur.`
                : `Les données de ${from} ont été migrées sur votre compte.`;
        }
        case "migration_out":
            return (d as Record<string, unknown>).closed === true
                ? `Les données de ce compte ont été migrées sur le compte ${d.to_username ?? ""} : ce compte est fermé.`
                : `Les données de ce compte ont été migrées sur le compte ${d.to_username ?? ""}.`;
        case "migration_refused":
            return count > 1
                ? `${count} demandes de migration de ce compte refusées (code faux ou expiré) : quelqu'un connaît votre mot de passe.`
                : "Demande de migration de ce compte refusée (code faux ou expiré) : quelqu'un connaît votre mot de passe.";
        default:
            return "Alerte de sécurité sur votre compte.";
    }
}

/** « Défi du jour du 20/11 : vous avez gagné « Pionnier du givre » et « Aurore » » (2.43). */
function rewardSentence(d: Record<string, unknown>): string {
    const period = typeof d.period === "string" ? d.period : "";
    const date = typeof d.date === "string" ? d.date : "";
    const of =
        d.challenge_kind === "weekly"
            ? `de la semaine ${Number(period.slice(6)) || ""}`.trim()
            : d.challenge_kind === "monthly"
              ? `du mois ${period.slice(5, 7)}/${period.slice(0, 4)}`
              : `du jour du ${date.slice(8, 10)}/${date.slice(5, 7)}`;
    const names = (Array.isArray(d.rewards) ? d.rewards : []).filter((n): n is string => typeof n === "string").map((n) => `« ${n} »`);
    const list = names.length > 1 ? `${names.slice(0, -1).join(", ")} et ${names[names.length - 1]}` : (names[0] ?? "une récompense");
    return `Défi ${of} : vous avez gagné ${list}`;
}

function view(n: NotificationRow, gone: Set<string>) {
    let d: Record<string, string> = {};
    try {
        d = JSON.parse(n.data) as Record<string, string>;
    } catch {
        d = {};
    }
    // §52 (docs/RAIDS.md): the raid event it links to was deleted (raids.ts deleteEvent): the game no longer offers to open it.
    if (n.kind === "raid" && typeof d.event_id === "string" && gone.has(d.event_id)) (d as Record<string, unknown>).event_gone = true;
    return {
        id: n.id,
        kind: n.kind,
        text: sentence(n, d),
        count: n.count,
        actor: n.actor_id ? { id: n.actor_id, username: n.actor_name, avatar: n.actor_avatar } : null,
        level_id: n.level_id,
        comment_id: n.comment_id,
        data: d,
        created_at: n.created_at,
        read: n.read_at !== null,
    };
}

/** §52 (docs/RAIDS.md): the raid events the page's « raid » notifications link to that no longer exist (deleted), in one statement. */
async function goneRaidEvents(db: D1Database, rows: NotificationRow[]): Promise<Set<string>> {
    const ids = new Set<string>();
    for (const r of rows) {
        if (r.kind !== "raid") continue;
        try {
            const id = (JSON.parse(r.data) as Record<string, unknown>).event_id;
            if (typeof id === "string" && id) ids.add(id);
        } catch {
            /* unreadable data: nothing to link */
        }
    }
    if (!ids.size) return new Set();
    const r = await db
        .prepare("SELECT k.value AS id FROM json_each(?1) k WHERE NOT EXISTS (SELECT 1 FROM raid_events e WHERE e.id = k.value)")
        .bind(JSON.stringify([...ids]))
        .all<{ id: string }>();
    return new Set(r.results.map((x) => x.id));
}

// ------------------------------------------------------------------- routes

/** GET /notifications?filter=all|unread|creators|comments|projects&limit=&offset= */
export async function listNotifications(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const filter = ctx.url.searchParams.get("filter") ?? "all";
    if (!["all", "unread", ...Object.keys(GROUPS)].includes(filter))
        throw Errors.validation([{ field: "filter", message: "all, unread, creators, comments, projects ou raids" }]);
    const { limit, offset } = paging(ctx.url, 30, 100);
    const where = ["n.player_id = ?1"];
    if (filter === "unread") where.push("n.read_at IS NULL");
    else if (filter !== "all") where.push(`n.kind IN (${GROUPS[filter]!.map((k) => `'${k}'`).join(", ")})`);
    const db = ctx.env.DB;
    const total = await db.prepare(`SELECT COUNT(*) AS n FROM notifications n WHERE ${where.join(" AND ")}`).bind(auth.player.id).first<{ n: number }>();
    const rows = await db
        .prepare(
            `SELECT n.*, a.username AS actor_name, a.avatar AS actor_avatar FROM notifications n LEFT JOIN players a ON a.id = n.actor_id
             WHERE ${where.join(" AND ")} ORDER BY n.created_at DESC LIMIT ?2 OFFSET ?3`,
        )
        .bind(auth.player.id, limit, offset)
        .all<NotificationRow>();
    const unread = await db.prepare("SELECT COUNT(*) AS n FROM notifications WHERE player_id = ?1 AND read_at IS NULL").bind(auth.player.id).first<{ n: number }>();
    const gone = await goneRaidEvents(db, rows.results);
    const n = total?.n ?? 0;
    return json(ctx, { notifications: rows.results.map((x) => view(x, gone)), unread: unread?.n ?? 0 }, {
        meta: { limit, offset, total: n, next_offset: offset + limit < n ? offset + limit : null },
    });
}

/** GET /notifications/unread: the counter of the menus. */
export async function unreadNotifications(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const r = await ctx.env.DB.prepare("SELECT COUNT(*) AS n FROM notifications WHERE player_id = ?1 AND read_at IS NULL").bind(auth.player.id).first<{ n: number }>();
    return json(ctx, { unread: r?.n ?? 0 });
}

/** POST /notifications/{id}/read */
export async function readNotification(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const r = await ctx.env.DB.prepare("UPDATE notifications SET read_at = COALESCE(read_at, ?3) WHERE id = ?1 AND player_id = ?2")
        .bind(ctx.params.notificationId ?? "", auth.player.id, nowIso())
        .run();
    if (r.meta.changes === 0) throw Errors.notFound("NOTIFICATION_NOT_FOUND", "Notification introuvable.");
    return json(ctx, { read: true });
}

/** POST /notifications/read-all[?filter=creators|comments|projects|raids]: every unread one, or those of a group. */
export async function readAllNotifications(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const filter = ctx.url.searchParams.get("filter");
    if (filter !== null && !(filter in GROUPS)) throw Errors.validation([{ field: "filter", message: "creators, comments, projects ou raids" }]);
    const only = filter ? ` AND kind IN (${GROUPS[filter]!.map((k) => `'${k}'`).join(", ")})` : "";
    const r = await ctx.env.DB.prepare(`UPDATE notifications SET read_at = ?2 WHERE player_id = ?1 AND read_at IS NULL${only}`).bind(auth.player.id, nowIso()).run();
    const unread = await ctx.env.DB.prepare("SELECT COUNT(*) AS n FROM notifications WHERE player_id = ?1 AND read_at IS NULL").bind(auth.player.id).first<{ n: number }>();
    return json(ctx, { read: r.meta.changes, unread: unread?.n ?? 0 });
}

/** DELETE /notifications/{id} */
export async function deleteNotification(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const r = await ctx.env.DB.prepare("DELETE FROM notifications WHERE id = ?1 AND player_id = ?2").bind(ctx.params.notificationId ?? "", auth.player.id).run();
    if (r.meta.changes === 0) throw Errors.notFound("NOTIFICATION_NOT_FOUND", "Notification introuvable.");
    return json(ctx, { deleted: true });
}

/** GET /notifications/settings: the categories, on or off. */
export async function getNotificationSettings(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const off = new Set((auth.player as unknown as { notifications_off?: string }).notifications_off?.split(",").filter(Boolean) ?? []);
    return json(ctx, { settings: Object.fromEntries(NOTIFICATION_KINDS.map((k) => [k, !off.has(k)])) });
}

/** PUT /notifications/settings {kind: bool, ...} */
export async function putNotificationSettings(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, [...NOTIFICATION_KINDS]);
    const off = new Set((auth.player as unknown as { notifications_off?: string }).notifications_off?.split(",").filter(Boolean) ?? []);
    for (const k of NOTIFICATION_KINDS) {
        const on = v.bool(k, { optional: true });
        if (on === true) off.delete(k);
        else if (on === false) off.add(k);
    }
    v.done();
    // 2.47: the security alerts are never turned off.
    const list = [...off].filter((k) => k !== "security" && (NOTIFICATION_KINDS as readonly string[]).includes(k)).sort();
    await ctx.env.DB.prepare("UPDATE players SET notifications_off = ?2 WHERE id = ?1").bind(auth.player.id, list.join(",")).run();
    return json(ctx, { settings: Object.fromEntries(NOTIFICATION_KINDS.map((k) => [k, !list.includes(k)])) });
}

/** Daily maintenance: read notifications older than 60 days, and the overflow of very busy players. */
export async function pruneNotifications(ctx: Ctx): Promise<void> {
    const cutoff = new Date(Date.now() - 60 * 86400 * 1000).toISOString();
    await ctx.env.DB.prepare("DELETE FROM notifications WHERE read_at IS NOT NULL AND created_at < ?1").bind(cutoff).run();
    await ctx.env.DB.prepare(
        `DELETE FROM notifications WHERE id IN (
           SELECT id FROM (SELECT id, ROW_NUMBER() OVER (PARTITION BY player_id ORDER BY created_at DESC) AS rn FROM notifications) WHERE rn > ?1)`,
    )
        .bind(MAX_PER_PLAYER)
        .run();
}
