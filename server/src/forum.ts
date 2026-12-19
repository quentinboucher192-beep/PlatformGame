// Forum of the site communautaire (2.175, docs/online/SITE.md « Forum »): topics in fixed categories; their posts go
// through the game's comment engine (workshop.ts, FORUM_STORE): same length, links, anti-spam, replies, reactions,
// reports (hidden after 3, then the moderation of the game's ADMINISTRATION) and deletion rules as every comment.
// « Annonces » takes new topics from administrators only. A topic's author (or an administrator) may close it.

import { optionalAuth, requireAuth } from "./auth";
import { sha256Hex } from "./crypto";
import { Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import { playerSummary, type PlayerRow } from "./model";
import { RULES, rateLimit } from "./ratelimit";
import { Validator, paging } from "./validate";
import { cleanCommentText, forumThread, listThread, postToThread } from "./workshop";

export const FORUM_CATEGORIES = ["annonces", "niveaux", "speedrun", "editeur", "entraide", "idees", "coop", "hors-sujet"] as const;
const ADMIN_ONLY = new Set(["annonces"]);
const ID_RE = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
const MAX_POST = 2000;

const isAdmin = (p: PlayerRow) => p.role === "admin" && p.account_status === "active";

function category(ctx: Ctx): string {
    const c = ctx.params.category ?? "";
    if (!(FORUM_CATEGORIES as readonly string[]).includes(c)) throw Errors.notFound("FORUM_CATEGORY_NOT_FOUND", "Catégorie inconnue.");
    return c;
}

/** Topics a viewer sees: open, without authors blocked either way. */
const VISIBLE_TOPIC = `t.status = 'open' AND t.author_id NOT IN (SELECT blocked_id FROM player_blocks WHERE player_id = ?1)
  AND t.author_id NOT IN (SELECT player_id FROM player_blocks WHERE blocked_id = ?1)`;

const TOPIC_SQL = `SELECT t.*, p.username, p.avatar, p.avatar_custom_key, p.country_code, p.location_visibility,
    (SELECT COUNT(*) FROM forum_posts f WHERE f.thread = 'topic:' || t.id AND f.deleted_at IS NULL AND f.hidden = 0) AS posts
  FROM forum_topics t JOIN players p ON p.id = t.author_id`;

type TopicRow = PlayerRow & { id: string; category: string; author_id: string; title: string; created_at: string; last_post_at: string; status: string; posts: number };

function topicJson(t: TopicRow, me: string, admin: boolean) {
    return {
        id: t.id,
        category: t.category,
        title: t.title,
        author: playerSummary({ ...t, id: t.author_id }),
        created_at: t.created_at,
        last_post_at: t.last_post_at,
        posts: t.posts,
        open: t.status === "open",
        can_close: t.status === "open" && (t.author_id === me || admin),
    };
}

/** GET /forum: each category with its counts and its last active topic. */
export async function index(ctx: Ctx): Promise<Response> {
    const viewer = await optionalAuth(ctx);
    const me = viewer?.player.id ?? "";
    const db = ctx.env.DB;
    const counts = await db
        .prepare(
            `SELECT t.category, COUNT(*) AS topics,
               (SELECT COUNT(*) FROM forum_posts f JOIN forum_topics u ON f.thread = 'topic:' || u.id
                 WHERE u.category = t.category AND u.status = 'open' AND f.deleted_at IS NULL AND f.hidden = 0) AS posts
             FROM forum_topics t WHERE ${VISIBLE_TOPIC} GROUP BY t.category`,
        )
        .bind(me)
        .all<{ category: string; topics: number; posts: number }>();
    const last = await db
        .prepare(
            `${TOPIC_SQL} WHERE ${VISIBLE_TOPIC} AND t.last_post_at = (SELECT MAX(u.last_post_at) FROM forum_topics u WHERE u.category = t.category AND u.status = 'open')`,
        )
        .bind(me)
        .all<TopicRow>();
    const by = new Map(counts.results.map((c) => [c.category, c]));
    const lastBy = new Map(last.results.map((t) => [t.category, t]));
    return json(ctx, {
        categories: FORUM_CATEGORIES.map((id) => {
            const l = lastBy.get(id);
            return {
                id,
                admin_only: ADMIN_ONLY.has(id),
                topics: by.get(id)?.topics ?? 0,
                posts: by.get(id)?.posts ?? 0,
                last: l ? { id: l.id, title: l.title, username: l.username, at: l.last_post_at } : null,
            };
        }),
    });
}

/** GET /forum/categories/{category}?limit=&offset=: its topics, the last active first. */
export async function topics(ctx: Ctx): Promise<Response> {
    const viewer = await optionalAuth(ctx);
    const me = viewer?.player.id ?? "";
    const cat = category(ctx);
    const { limit, offset } = paging(ctx.url, 25, 50);
    const total = await ctx.env.DB.prepare(`SELECT COUNT(*) AS n FROM forum_topics t WHERE t.category = ?2 AND ${VISIBLE_TOPIC}`).bind(me, cat).first<{ n: number }>();
    const rows = await ctx.env.DB.prepare(`${TOPIC_SQL} WHERE t.category = ?2 AND ${VISIBLE_TOPIC} ORDER BY t.last_post_at DESC LIMIT ?3 OFFSET ?4`)
        .bind(me, cat, limit, offset)
        .all<TopicRow>();
    const n = total?.n ?? 0;
    const admin = viewer ? isAdmin(viewer.player) : false;
    return json(ctx, { category: cat, topics: rows.results.map((t) => topicJson(t, me, admin)) }, {
        meta: { limit, offset, total: n, next_offset: offset + limit < n ? offset + limit : null },
    });
}

/** POST /forum/categories/{category}/topics {title, body}: a new topic and its first post. */
export async function createTopic(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const me = auth.player.id;
    const cat = category(ctx);
    if (ADMIN_ONLY.has(cat) && !isAdmin(auth.player)) throw Errors.forbidden("FORUM_ADMIN_ONLY", "Seule l'équipe ouvre des sujets dans cette catégorie.");
    await rateLimit(ctx, RULES.forumTopic, "player:" + me);
    const v = new Validator(await readJsonObject(ctx, 16 * 1024), ["title", "body"]);
    const title = v.str("title", { min: 4, max: 90, trim: true });
    const body = cleanCommentText(v, "body", { max: MAX_POST, optional: false });
    v.done();
    const id = crypto.randomUUID();
    const now = nowIso();
    const hash = await sha256Hex(new TextEncoder().encode(body.toLowerCase().replace(/\s+/g, " ")));
    await ctx.env.DB.batch([
        ctx.env.DB.prepare("INSERT INTO forum_topics (id, category, author_id, title, created_at, last_post_at) VALUES (?1, ?2, ?3, ?4, ?5, ?5)").bind(
            id,
            cat,
            me,
            title!,
            now,
        ),
        ctx.env.DB.prepare("INSERT INTO forum_posts (id, thread, author_id, body, body_hash, created_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6)").bind(
            crypto.randomUUID(),
            "topic:" + id,
            me,
            body,
            hash,
            now,
        ),
    ]);
    return json(ctx, { id }, { status: 201 });
}

async function loadTopic(ctx: Ctx, me: string): Promise<TopicRow> {
    const id = ctx.params.topicId ?? "";
    const t = ID_RE.test(id) ? await ctx.env.DB.prepare(`${TOPIC_SQL} WHERE t.id = ?1`).bind(id).first<TopicRow>() : null;
    if (!t || (t.status !== "open" && t.author_id !== me)) throw Errors.notFound("TOPIC_NOT_FOUND", "Sujet introuvable.");
    return t;
}

/** GET /forum/topics/{id}: the topic (its posts: GET /forum/topics/{id}/posts). */
export async function getTopic(ctx: Ctx): Promise<Response> {
    const viewer = await optionalAuth(ctx);
    const me = viewer?.player.id ?? "";
    return json(ctx, { topic: topicJson(await loadTopic(ctx, me), me, viewer ? isAdmin(viewer.player) : false) });
}

/** GET /forum/topics/{id}/posts?sort=oldest|recent|popular: its posts (then the /community/comments routes). */
export async function listPosts(ctx: Ctx): Promise<Response> {
    const viewer = await optionalAuth(ctx);
    const me = viewer?.player.id ?? "";
    const t = await loadTopic(ctx, me);
    if (!ctx.url.searchParams.has("sort")) ctx.url.searchParams.set("sort", "oldest");
    return listThread(ctx, await forumThread(ctx, "topic:" + t.id), me);
}

/** POST /forum/topics/{id}/posts {body, parent_id?}: a reply. */
export async function addPost(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    await rateLimit(ctx, RULES.communityComment, "player:" + auth.player.id);
    const t = await loadTopic(ctx, auth.player.id);
    return postToThread(ctx, await forumThread(ctx, "topic:" + t.id), auth.player.id);
}

/** DELETE /forum/topics/{id}: closed by its author or an administrator (out of the lists, its posts kept). */
export async function closeTopic(ctx: Ctx): Promise<Response> {
    const auth = await requireAuth(ctx);
    const t = await loadTopic(ctx, auth.player.id);
    if (t.author_id !== auth.player.id && !isAdmin(auth.player)) throw Errors.forbidden("NOT_TOPIC_AUTHOR", "Seul l'auteur du sujet peut le fermer.");
    await ctx.env.DB.prepare("UPDATE forum_topics SET status = 'removed' WHERE id = ?1").bind(t.id).run();
    return json(ctx, { closed: true });
}
