// Éditeur du site de gestion (docs/online/SITE.md « Éditeur »): a campaign level or an entity opened on the site, changed
// by hand (canvas, properties, JSON form) or with Claude (the key stays on this Worker: aiDraw.streamMessages), then
// queued for publication with the REQUIRED choice about the records.
//
// Claude works by small operations, one JSON per line in an ```ops block; the page applies each as it arrives, after
// this server checked it (POST /site/editor/check: known types, their properties and bounds); an invalid one is shown
// as such and never applied. Everything stays a draft until the administrator accepts it.
//
// Publication: the ranked fingerprint of a level (its enemies, powers, the player's configuration, as the game prints
// them), its manifest and the campaign steps (seals, power stations, rating) are the game's own computations. So a
// publication of the site is a REQUEST (table site_publications): the game of the administrator who made it (same
// account, logged in) takes it (GET /admin/site-publications, then claim), prepares it exactly as its editors do and
// publishes it through the usual routes (campaignRevisions.publish, enemyRevisions.publish), which check everything
// again; it reports the result. Every game then takes the new revision: at once with an account (`contentStamp` of
// GET /social/unread; without one: GET /events, every 2 minutes), at its next start when it was offline.
//
// Never trust the client: the site's session (requireSite) or the game's admin session (requireAdminRole) identify
// the administrator, never an id of the request; every file is checked here (size, JSON, the game's format, known
// types and properties) before it is queued.

import { requireAdminRole } from "./adminRoles";
import { cleanMessages, effortOf, streamMessages, turnRequest } from "./aiDraw";
import { MAX_LEVEL_FILE_BYTES, RECORDS, checkLevelFile, finite, isObject } from "./campaignRevisions";
import bossCatalog from "./bossCatalog.json";
import { sha256Hex } from "./crypto";
import format from "./enemyFormat.json";
import { MAX_DEFINITION_BYTES, NATIVES, checkDefinition } from "./enemyRevisions";
import { ApiError, Errors, json, nowIso, readJsonObject, type Ctx } from "./http";
import objectTypes from "./objectTypes.json";
import { RULES, rateLimit } from "./ratelimit";
import type { SiteAuth } from "./site";
import { LEVEL_ID_RE, SEMVER_RE, Validator, compareVersions } from "./validate";

export const KINDS = ["level", "enemy"] as const;
/** The game's definitions of its bosses and guardians (scripts/enemies-catalog.mjs), by id. */
export const BOSSES: ReadonlyMap<string, { id: string; name: string }> = new Map((bossCatalog.bosses as { id: string; name: string }[]).map((b) => [b.id, b]));
type Kind = (typeof KINDS)[number];

interface PropInfo {
    key: string;
    since: string;
    label: string;
    type: string;
    default: unknown;
    min?: number;
    max?: number;
    options?: string[];
}
interface TypeInfo {
    id: string;
    since: string;
    name: string;
    unique: boolean;
    props: PropInfo[];
}
export const TYPES: ReadonlyMap<string, TypeInfo> = new Map((objectTypes.types as TypeInfo[]).map((t) => [t.id, t]));

const ENEMY_ID_RE = /^[a-z0-9_]{1,64}$/;
const OBJECT_ID_RE = /^[A-Za-z0-9_.:-]{1,96}$/;
const DOC_KEY_RE = /^[A-Za-z][A-Za-z0-9_]{0,40}$/;
/** The fields of a level object the game reads (docs/LEVEL_FORMAT.md « Objets »). */
const OBJECT_FIELDS = new Set(["id", "type", "layer", "rect", "props", "flipX", "rotation"]);
/** The keys of a level an operation may replace; its identity (id, planet, format, objects, metadata) stays. */
const LEVEL_DOC_KEYS = new Set([
    "name", "description", "author", "difficulty", "music", "bossMusic", "ambience", "bounds", "ambientLight", "backgroundColor",
    "background", "timer", "medals", "startPowers", "cameraZoom", "layers", "events", "intro", "outro", "killY", "maxPowers",
]);
const ENEMY_FIXED_KEYS = new Set(["id", "format"]);
const MAX_COORD = 200_000;
const MAX_VALUE_BYTES = 256 * 1024;
const PUBLICATIONS_SHOWN = 30;
/** A publication taken by a game and not reported this long after: another start of the game may take it again. */
const CLAIM_MINUTES = 10;

// ------------------------------------------------------------------ the checks of an operation

/**
 * What is wrong with `value` for the property `key` of the type `t` ("" when nothing). null removes it. `whole`: a
 * level file as the game writes it, whose pipeline adds properties of its own (seals, stations…) and whose lists may
 * hold values the editor's palette does not offer: those are left to the game, only the kinds of values are checked.
 */
export function propProblem(t: TypeInfo, key: string, value: unknown, whole = false): string {
    const p = t.props.find((x) => x.key === key);
    if (!p) return whole ? "" : `${t.id} : propriété inconnue « ${key} »`;
    if (value === null) return "";
    const range = () => (p.max !== undefined && p.min !== undefined && p.max > p.min && ((value as number) < p.min || (value as number) > p.max) ? `${key} : de ${p.min} à ${p.max}` : "");
    switch (p.type) {
        case "bool":
            return typeof value === "boolean" ? "" : `${key} : vrai ou faux attendu`;
        case "int":
            return Number.isInteger(value) ? range() : `${key} : nombre entier attendu`;
        case "float":
            return finite(value) ? range() : `${key} : nombre attendu`;
        case "enum":
            return typeof value === "string" && (whole || (p.options ?? []).includes(value)) ? "" : `${key} : une de ${(p.options ?? []).join(", ")}`;
        case "color":
            return (typeof value === "string" && value.length <= 32) || (Array.isArray(value) && value.length >= 3 && value.length <= 4 && value.every((c) => Number.isInteger(c) && c >= 0 && c <= 255))
                ? ""
                : `${key} : couleur attendue`;
        default:
            return typeof value === "string" && value.length <= 4000 ? "" : `${key} : texte attendu (4 000 caractères au plus)`;
    }
}

function rectProblem(r: unknown, bounds?: [number, number]): string {
    if (!Array.isArray(r) || r.length !== 4 || !r.every(finite)) return "rect : 4 nombres attendus";
    const [x, y, w, hgt] = r as number[];
    if (w! <= 0 || hgt! <= 0 || w! > MAX_COORD || hgt! > MAX_COORD) return "rect : largeur et hauteur positives attendues";
    if (Math.abs(x!) > MAX_COORD || Math.abs(y!) > MAX_COORD) return "rect : position hors limites";
    // A little room around the level (decor, a zone that starts above it), never far outside.
    if (bounds && (x! + w! < -2000 || y! + hgt! < -2000 || x! > bounds[0] + 2000 || y! > bounds[1] + 2000)) return "rect : hors du niveau";
    return "";
}

/** The problems of the fields `f` of an object of type `t` (an added object, or a change of one). */
function fieldProblems(t: TypeInfo, f: Record<string, unknown>, bounds: [number, number] | undefined, adding: boolean, whole = false): string[] {
    const out: string[] = [];
    for (const k of Object.keys(f)) if (!OBJECT_FIELDS.has(k)) out.push(`champ d'objet inconnu « ${k} »`);
    if (!adding && ("id" in f || "type" in f)) out.push("l'identifiant et le type d'un objet ne changent pas (supprimer puis ajouter)");
    if (f.rect !== undefined || adding) {
        const p = rectProblem(f.rect, bounds);
        if (p) out.push(p);
    }
    if (f.layer !== undefined && (typeof f.layer !== "string" || !/^[A-Za-z0-9_]{1,40}$/.test(f.layer))) out.push("layer : identifiant de calque attendu");
    if (f.flipX !== undefined && typeof f.flipX !== "boolean") out.push("flipX : vrai ou faux attendu");
    if (f.rotation !== undefined && (!finite(f.rotation) || Math.abs(f.rotation) > 360)) out.push("rotation : de -360 à 360");
    if (f.props !== undefined) {
        if (!isObject(f.props)) out.push("props : objet attendu");
        else for (const [k, v] of Object.entries(f.props)) {
            const p = propProblem(t, k, v, whole);
            if (p) out.push(p);
        }
    }
    return out;
}

/**
 * The problems of one operation (empty: it may be applied). Level: add {o}, set {id, f}, del {id}, doc {k, v};
 * `type` is the type of the object a set touches (the page's document says it), `bounds` the level's size.
 * Entity: doc {k, v} only.
 */
export function opProblems(kind: Kind, op: unknown, ctx: { type?: unknown; bounds?: unknown } = {}): string[] {
    if (!isObject(op)) return ["opération : objet attendu"];
    const size = JSON.stringify(op).length;
    if (size > MAX_VALUE_BYTES) return ["opération trop grande"];
    const bounds = Array.isArray(ctx.bounds) && ctx.bounds.length === 2 && ctx.bounds.every(finite) ? (ctx.bounds as [number, number]) : undefined;
    if (op.t === "doc") {
        if (typeof op.k !== "string" || !DOC_KEY_RE.test(op.k)) return ["doc : clé invalide"];
        if (op.v === undefined) return ["doc : valeur attendue"];
        if (kind === "enemy") return ENEMY_FIXED_KEYS.has(op.k) ? [`${op.k} : ne change pas`] : [];
        if (!LEVEL_DOC_KEYS.has(op.k)) return [`${op.k} : clé du niveau non modifiable ici`];
        if (op.k === "bounds" && (!Array.isArray(op.v) || op.v.length !== 4 || !op.v.every(finite))) return ["bounds : 4 nombres attendus"];
        return [];
    }
    if (kind === "enemy") return ["entité : seules les opérations doc sont possibles"];
    if (op.t === "del") return typeof op.id === "string" && OBJECT_ID_RE.test(op.id) ? [] : ["del : identifiant d'objet attendu"];
    if (op.t === "add") {
        const o = op.o;
        if (!isObject(o)) return ["add : objet attendu"];
        const t = typeof o.type === "string" ? TYPES.get(o.type) : undefined;
        if (!t) return [`type d'objet inconnu « ${String(o.type).slice(0, 40)} »`];
        if (t.unique) return [`${t.name} : un seul par niveau (déplace celui qui existe)`];
        const out = fieldProblems(t, o, bounds, true).filter((p) => !p.startsWith("l'identifiant"));
        if (o.id !== undefined && (typeof o.id !== "string" || !OBJECT_ID_RE.test(o.id))) out.push("id : identifiant invalide");
        return out;
    }
    if (op.t === "set") {
        if (typeof op.id !== "string" || !OBJECT_ID_RE.test(op.id)) return ["set : identifiant d'objet attendu"];
        if (!isObject(op.f) || !Object.keys(op.f).length) return ["set : champs attendus"];
        const t = typeof ctx.type === "string" ? TYPES.get(ctx.type) : undefined;
        if (!t) return ["set : objet introuvable dans le niveau"];
        return fieldProblems(t, op.f, bounds, false);
    }
    return ["opération inconnue (add, set, del ou doc)"];
}

/**
 * A whole level file of the site: the server's rules of a campaign revision, then every object's type and fields.
 * Returns the first game version that knows every type and property it uses (their `since`).
 */
export function checkSiteLevel(text: string, expect: { id: string; planet: string }): string {
    let level: Record<string, unknown> | null = null;
    try {
        const j = JSON.parse(text) as unknown;
        level = isObject(j) ? j : null;
    } catch {
        // checkLevelFile says it.
    }
    const meta = level && isObject(level.metadata) ? level.metadata : null;
    const revision = meta && Number.isInteger(meta.revision) ? (meta.revision as number) : 1;
    checkLevelFile(text, { ...expect, version: revision });
    const problems: string[] = [];
    const bounds = (level!.bounds as number[]).slice(2) as [number, number];
    let need = "0.0.0";
    const needs = (v: string | undefined) => {
        if (v && compareVersions(v, need) > 0) need = v;
    };
    for (const [i, o] of (level!.objects as Record<string, unknown>[]).entries()) {
        if (problems.length > 20) break;
        const t = TYPES.get(o.type as string);
        if (!t) problems.push(`objects[${i}] : type d'objet inconnu « ${String(o.type)} »`);
        else {
            for (const p of fieldProblems(t, o, bounds, true, true)) problems.push(`${String(o.id)} : ${p}`);
            needs(t.since);
            if (isObject(o.props)) for (const k of Object.keys(o.props)) needs(t.props.find((p) => p.key === k)?.since);
        }
    }
    if (problems.length) throw new ApiError(422, "LEVEL_INVALID", "Le fichier du niveau n'est pas valide.", problems);
    return need;
}

// ------------------------------------------------------------------ catalog and files

/** GET /site/editor/catalog — the object types, the campaign levels and the entities, Claude's state. */
export async function catalog(ctx: Ctx, _auth: SiteAuth): Promise<Response> {
    const [levels, enemies, created] = await Promise.all([
        ctx.env.DB.prepare(
            `SELECT l.id, l.name, l.planet_id, l.planet_name, l.current_version, l.content_hash,
                    EXISTS (SELECT 1 FROM campaign_level_files f WHERE f.level_id = l.id AND f.content_hash = l.content_hash) AS has_file
             FROM levels l ORDER BY l.planet_id, l.level_order, l.id`,
        ).all<{ id: string; name: string; planet_id: string; planet_name: string; current_version: number; content_hash: string; has_file: number }>(),
        ctx.env.DB.prepare("SELECT enemy_id, MAX(revision) AS revision FROM enemy_revisions GROUP BY enemy_id").all<{ enemy_id: string; revision: number }>(),
        ctx.env.DB.prepare("SELECT enemy_id, name FROM enemy_creations WHERE enemy_id NOT IN (SELECT enemy_id FROM enemy_deletions) ORDER BY enemy_id").all<{
            enemy_id: string;
            name: string;
        }>(),
    ]);
    const rev = new Map(enemies.results.map((r) => [r.enemy_id, r.revision]));
    return json(ctx, {
        types: objectTypes.types,
        attack_types: format.labels.attackType, // 2.224: the boss editor's previews (the name of each kind of attack)
        projectile_sheets: bossCatalog.projectileSheets, // 2.224: where a projectile's clip is drawn, in the game's order
        levels: levels.results.map((l) => ({
            id: l.id,
            name: l.name,
            planet_id: l.planet_id,
            planet_name: l.planet_name,
            version: l.current_version,
            has_file: l.has_file === 1,
        })),
        enemies: [
            ...[...NATIVES].map(([id, name]) => ({ id, name, revision: rev.get(id) ?? 0, created: false, boss: BOSSES.has(id) })),
            ...created.results.map((c) => ({ id: c.enemy_id, name: c.name, revision: rev.get(c.enemy_id) ?? 0, created: true })),
        ],
        ai: { configured: !!ctx.env.ANTHROPIC_API_KEY },
    });
}

/** GET /site/editor/level?id=… — the file of its current revision, when the server holds it (published by an administrator). */
export async function levelFile(ctx: Ctx, _auth: SiteAuth): Promise<Response> {
    const id = ctx.url.searchParams.get("id") ?? "";
    if (!LEVEL_ID_RE.test(id)) throw Errors.notFound("LEVEL_NOT_FOUND", "Niveau inconnu du serveur.");
    const l = await ctx.env.DB.prepare("SELECT id, planet_id, current_version, content_hash FROM levels WHERE id = ?1").bind(id).first<{
        id: string;
        planet_id: string;
        current_version: number;
        content_hash: string;
    }>();
    if (!l) throw Errors.notFound("LEVEL_NOT_FOUND", "Niveau inconnu du serveur.");
    const f = await ctx.env.DB.prepare("SELECT file_key FROM campaign_level_files WHERE level_id = ?1 AND content_hash = ?2").bind(id, l.content_hash).first<{ file_key: string }>();
    const obj = f ? await ctx.env.STORAGE.get(f.file_key) : null;
    if (!obj)
        throw new ApiError(404, "LEVEL_FILE_NOT_ON_SERVER", "Sa révision en ligne est celle du jeu : ouvre son fichier depuis le dossier du jeu (data/levels).", {
            version: l.current_version,
        });
    return json(ctx, { id: l.id, planet_id: l.planet_id, version: l.current_version, text: await obj.text() });
}

/** GET /site/editor/enemy?id=… — the definition of its current revision online, when it has one. */
export async function enemyFile(ctx: Ctx, _auth: SiteAuth): Promise<Response> {
    const id = ctx.url.searchParams.get("id") ?? "";
    if (!ENEMY_ID_RE.test(id)) throw Errors.notFound("ENEMY_NOT_FOUND", "Entité inconnue.");
    const r = await ctx.env.DB.prepare("SELECT revision, file_key FROM enemy_revisions WHERE enemy_id = ?1 ORDER BY revision DESC LIMIT 1").bind(id).first<{
        revision: number;
        file_key: string;
    }>();
    const obj = r ? await ctx.env.STORAGE.get(r.file_key) : null;
    if (!obj) {
        if (!NATIVES.has(id)) throw Errors.notFound("ENEMY_NOT_FOUND", "Entité inconnue.");
        // 2.216: a boss or a guardian with no revision online opens on the game's own definition (Config of the site).
        const native = BOSSES.get(id);
        if (native && !r) return json(ctx, { id, revision: 0, text: JSON.stringify(native, null, 1) });
        throw new ApiError(404, "ENEMY_FILE_NOT_ON_SERVER", "Sa définition en ligne est celle du jeu : ouvre son fichier depuis le dossier du jeu (data/enemies).", {
            revision: 0,
        });
    }
    return json(ctx, { id, revision: r!.revision, text: await obj.text() });
}

/** POST /site/editor/check {kind, op, type?, bounds?} — one operation of Claude (or of the page) checked: {problems}. */
export async function check(ctx: Ctx, _auth: SiteAuth): Promise<Response> {
    const body = await readJsonObject(ctx, MAX_VALUE_BYTES + 4096);
    const v = new Validator(body, ["kind", "op", "type", "bounds"]);
    const kind = v.oneOf("kind", KINDS);
    v.done();
    return json(ctx, { problems: opProblems(kind!, body.op, { type: body.type, bounds: body.bounds }) });
}

// ------------------------------------------------------------------ Claude

const SYSTEM = `You help the administrators of "Cosmic Platformer", a 2D side-scrolling platformer, edit a campaign level or an entity (enemy definition) on its management site. They write to you, usually in French, and watch your changes appear live on their screen, one by one.

YOU CHANGE THE DOCUMENT ONLY THROUGH SMALL OPERATIONS. First one or two short sentences in French saying what you will do. Then a single \`\`\`ops code block holding ONE JSON object PER LINE (no array, no comments, no trailing commas), in the order they must be applied. The site checks each one (known types, known properties, bounds) and applies it at once: keep each operation small and meaningful.

Operations on a LEVEL (objects have id, type, layer, rect [x, y, width, height] in pixels, y downwards, props, optional flipX, rotation):
{"t":"add","o":{"id":"new_id","type":"<type>","layer":"<layer>","rect":[x,y,w,h],"props":{...}}}   add an object (a new unique id; only properties of its type)
{"t":"set","id":"<object id>","f":{"rect":[x,y,w,h]}}                                            move / resize
{"t":"set","id":"<object id>","f":{"props":{"<key>":value}}}                                      change properties (only the keys given; null removes one)
{"t":"del","id":"<object id>"}                                                                     delete an object
{"t":"doc","k":"<top-level key>","v":<value>}                                                      replace a level setting (name, timer, medals, music, events, layers, bounds...)
Never change an object's id or type (delete it and add another). Keep the level playable: one player_start, an exit, reachable platforms (the player jumps about 3 tiles of 32 px high and 5 wide).

Operations on an ENTITY: only {"t":"doc","k":"<top-level key>","v":<new value of that key>} (never id or format); give the whole new value of the key.

The object types, their properties (type, range, options) and the current document are given in the first message. Use only those types and properties. When the administrator only asks a question, answer briefly in French without an ops block.`;

const isText = (v: unknown, max: number): v is string => typeof v === "string" && v.length > 0 && v.length <= max;

/** POST /site/editor/ai/turn {kind, id, effort?, messages} — Claude's answer streamed, as the Atelier's. */
export async function aiTurn(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    const { key, body } = await turnRequest(ctx, auth);
    if (!(KINDS as readonly unknown[]).includes(body.kind)) throw Errors.validation([{ field: "kind", message: "level ou enemy" }]);
    if (!isText(body.id, 64) || !(body.kind === "level" ? LEVEL_ID_RE : ENEMY_ID_RE).test(body.id)) throw Errors.validation([{ field: "id", message: "identifiant attendu" }]);
    const messages = cleanMessages(body.messages);
    return streamMessages(ctx, auth, { key, system: SYSTEM, messages, effort: effortOf(body.effort), label: `editor:${body.kind}:${body.id}` });
}

// ------------------------------------------------------------------ publications (site side)

interface PublicationRow {
    id: number;
    kind: Kind;
    target_id: string;
    base_version: number;
    records: "keep" | "reset";
    file_key: string;
    file_sha256: string;
    file_size: number;
    min_game_version: string | null;
    status: "pending" | "working" | "done" | "failed" | "cancelled";
    result_version: number | null;
    error: string | null;
    requested_by: string;
    requested_by_username: string;
    created_at: string;
    claimed_at: string | null;
    finished_at: string | null;
}

function publicationJson(p: PublicationRow, me: string) {
    return {
        id: p.id,
        kind: p.kind,
        target_id: p.target_id,
        base_version: p.base_version,
        records: p.records,
        status: p.status,
        result_version: p.result_version,
        error: p.error,
        by: p.requested_by_username,
        mine: p.requested_by === me,
        created_at: p.created_at,
        finished_at: p.finished_at,
        min_game_version: p.min_game_version,
        file: { sha256: p.file_sha256, size: p.file_size },
    };
}

/**
 * POST /site/editor/publications {kind, target_id, base_version, records, file} — a level or an entity queued for the
 * administrator's game, after every check. `records` (keep | reset) is required: never a default.
 */
export async function requestPublication(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    await rateLimit(ctx, RULES.siteWrite, "player:" + auth.player.id);
    const body = await readJsonObject(ctx, MAX_LEVEL_FILE_BYTES * 2 + 4096);
    const v = new Validator(body, ["kind", "target_id", "base_version", "records", "file"]);
    const kind = v.oneOf("kind", KINDS);
    const target = v.str("target_id", { min: 1, max: 64 });
    const base = v.int("base_version", { min: 0, max: 1_000_000 });
    const records = v.oneOf("records", RECORDS);
    const text = v.str("file", { min: 2, max: kind === "enemy" ? MAX_DEFINITION_BYTES : MAX_LEVEL_FILE_BYTES, multiline: true });
    v.done();
    let minVersion: string | null = null;
    if (kind === "level") {
        if (!LEVEL_ID_RE.test(target!)) throw Errors.notFound("LEVEL_NOT_FOUND", "Niveau inconnu du serveur.");
        const l = await ctx.env.DB.prepare("SELECT planet_id, current_version FROM levels WHERE id = ?1").bind(target).first<{ planet_id: string; current_version: number }>();
        if (!l) throw Errors.notFound("LEVEL_NOT_FOUND", "Niveau inconnu du serveur.");
        if (l.current_version !== base) throw Errors.conflict("BASE_CHANGED", "La révision en ligne a changé entre-temps : rouvre le niveau.", { current_version: l.current_version });
        minVersion = checkSiteLevel(text!, { id: target!, planet: l.planet_id });
    } else {
        if (!ENEMY_ID_RE.test(target!)) throw Errors.notFound("ENEMY_NOT_FOUND", "Entité inconnue.");
        const known = NATIVES.has(target!) || (await ctx.env.DB.prepare("SELECT 1 FROM enemy_creations WHERE enemy_id = ?1 AND enemy_id NOT IN (SELECT enemy_id FROM enemy_deletions)").bind(target).first());
        if (!known) throw Errors.notFound("ENEMY_NOT_FOUND", "Entité inconnue.");
        const cur = await ctx.env.DB.prepare("SELECT MAX(revision) AS r FROM enemy_revisions WHERE enemy_id = ?1").bind(target).first<{ r: number | null }>();
        if ((cur?.r ?? 0) !== base) throw Errors.conflict("BASE_CHANGED", "La définition en ligne a changé entre-temps : rouvre l'entité.", { current_revision: cur?.r ?? 0 });
        checkDefinition(text!, target!);
    }
    const bytes = new TextEncoder().encode(text!);
    const sha = await sha256Hex(bytes);
    const key = `site-publications/${kind}/${target}/${Date.now()}-${sha}.json`;
    await ctx.env.STORAGE.put(key, bytes, { httpMetadata: { contentType: "application/json; charset=utf-8" } });
    const now = nowIso();
    const db = ctx.env.DB;
    // A newer request of the same administrator for the same target replaces the one still waiting.
    const [, row] = await db.batch([
        db.prepare("UPDATE site_publications SET status = 'cancelled', finished_at = ?4 WHERE requested_by = ?1 AND kind = ?2 AND target_id = ?3 AND status = 'pending'").bind(
            auth.player.id,
            kind,
            target,
            now,
        ),
        db.prepare(
            `INSERT INTO site_publications (kind, target_id, base_version, records, file_key, file_sha256, file_size, min_game_version, requested_by,
               requested_by_username, created_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11) RETURNING *`,
        ).bind(kind, target, base, records, key, sha, bytes.byteLength, minVersion, auth.player.id, auth.player.username, now),
    ]);
    const p = row!.results[0] as PublicationRow;
    return json(ctx, { publication: publicationJson(p, auth.player.id) }, { status: 201 });
}

/** GET /site/editor/publications — the latest requests of every administrator (theirs marked `mine`). */
export async function listPublications(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    const rows = await ctx.env.DB.prepare("SELECT * FROM site_publications ORDER BY id DESC LIMIT ?1").bind(PUBLICATIONS_SHOWN).all<PublicationRow>();
    return json(ctx, { publications: rows.results.map((p) => publicationJson(p, auth.player.id)) });
}

/** POST /site/editor/publications/{id}/cancel — one's own request, while no game has taken it. */
export async function cancelPublication(ctx: Ctx, auth: SiteAuth): Promise<Response> {
    const id = Number(ctx.params.id ?? "");
    const r = await ctx.env.DB.prepare("UPDATE site_publications SET status = 'cancelled', finished_at = ?3 WHERE id = ?1 AND requested_by = ?2 AND status = 'pending'")
        .bind(Number.isSafeInteger(id) ? id : -1, auth.player.id, nowIso())
        .run();
    if (!r.meta.changes) throw Errors.conflict("PUBLICATION_NOT_PENDING", "Cette demande n'est plus en attente (ou n'est pas la tienne).");
    return json(ctx, { cancelled: true });
}

// ------------------------------------------------------------------ publications (the administrator's game)

const stale = () => new Date(Date.now() - CLAIM_MINUTES * 60_000).toISOString();

async function ownOr404(ctx: Ctx, me: string): Promise<PublicationRow> {
    const id = Number(ctx.params.id ?? "");
    const p = Number.isSafeInteger(id)
        ? await ctx.env.DB.prepare("SELECT * FROM site_publications WHERE id = ?1 AND requested_by = ?2").bind(id, me).first<PublicationRow>()
        : null;
    if (!p) throw Errors.notFound("PUBLICATION_NOT_FOUND", "Demande de publication introuvable.");
    return p;
}

/** The number of this administrator's requests waiting for their game (GET /social/unread). */
export async function pendingCount(db: D1Database, me: string): Promise<number> {
    return (
        (await db
            .prepare("SELECT COUNT(*) AS n FROM site_publications WHERE requested_by = ?1 AND (status = 'pending' OR (status = 'working' AND claimed_at < ?2))")
            .bind(me, stale())
            .first<number>("n")) ?? 0
    );
}

/** GET /admin/site-publications — this administrator's requests for their game (oldest first). */
export async function gameList(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const rows = await ctx.env.DB.prepare(
        "SELECT * FROM site_publications WHERE requested_by = ?1 AND (status = 'pending' OR (status = 'working' AND claimed_at < ?2)) ORDER BY id LIMIT 20",
    )
        .bind(auth.player.id, stale())
        .all<PublicationRow>();
    return json(ctx, { publications: rows.results.map((p) => publicationJson(p, auth.player.id)) });
}

/**
 * POST /admin/site-publications/{id}/claim {game_version} — this game prepares it (a second game of the account leaves
 * it): {publication, file} (the file as the site sent it). A game older than the file's types is refused: it would not
 * know them (GAME_UPDATE_REQUIRED), and the request stays waiting for an up-to-date game.
 */
export async function gameClaim(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const p = await ownOr404(ctx, auth.player.id);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["game_version"]);
    const gameVersion = v.str("game_version", { max: 16, pattern: SEMVER_RE });
    v.done();
    if (p.min_game_version && compareVersions(gameVersion!, p.min_game_version) < 0)
        throw new ApiError(426, "GAME_UPDATE_REQUIRED", `Mise à jour du jeu nécessaire : ce fichier demande la version ${p.min_game_version}.`, {
            min_game_version: p.min_game_version,
        });
    const obj = await ctx.env.STORAGE.get(p.file_key);
    if (!obj) throw Errors.notFound("PUBLICATION_NOT_FOUND", "Demande de publication introuvable.");
    const file = await obj.text();
    const r = await ctx.env.DB.prepare(
        "UPDATE site_publications SET status = 'working', claimed_at = ?2 WHERE id = ?1 AND (status = 'pending' OR (status = 'working' AND claimed_at < ?3))",
    )
        .bind(p.id, nowIso(), stale())
        .run();
    if (!r.meta.changes) throw Errors.conflict("PUBLICATION_NOT_PENDING", "Cette demande n'est plus en attente.");
    return json(ctx, { publication: publicationJson({ ...p, status: "working" }, auth.player.id), file });
}

/**
 * POST /admin/site-publications/{id}/result {ok, version?, error?} — what the game did. A success is believed only when
 * the revision exists and was published by this administrator since the claim (the publication routes wrote it).
 */
export async function gameResult(ctx: Ctx): Promise<Response> {
    const auth = await requireAdminRole(ctx);
    const p = await ownOr404(ctx, auth.player.id);
    const body = await readJsonObject(ctx);
    const v = new Validator(body, ["ok", "version", "error"]);
    const ok = v.bool("ok");
    const version = v.int("version", { min: 1, max: 1_000_000, optional: !body.ok });
    const error = v.str("error", { max: 2000, optional: true, multiline: true });
    v.done();
    if (p.status !== "working") throw Errors.conflict("PUBLICATION_NOT_WORKING", "Cette demande n'est pas en cours de publication.");
    const db = ctx.env.DB;
    if (ok) {
        const since = p.claimed_at ?? p.created_at;
        const done =
            p.kind === "level"
                ? await db
                      .prepare("SELECT 1 FROM campaign_level_changes WHERE level_id = ?1 AND version = ?2 AND by_player = ?3 AND action = 'publish' AND created_at >= ?4")
                      .bind(p.target_id, version, auth.player.id, since)
                      .first()
                : await db
                      .prepare("SELECT 1 FROM enemy_revisions WHERE enemy_id = ?1 AND revision = ?2 AND published_by = ?3 AND published_at >= ?4")
                      .bind(p.target_id, version, auth.player.id, since)
                      .first();
        if (!done) throw Errors.conflict("PUBLICATION_NOT_FOUND_ONLINE", "Cette révision n'a pas été publiée par ce compte.");
    }
    await db
        .prepare("UPDATE site_publications SET status = ?2, result_version = ?3, error = ?4, finished_at = ?5 WHERE id = ?1 AND status = 'working'")
        .bind(p.id, ok ? "done" : "failed", ok ? version : null, ok ? null : (error ?? "échec sans raison donnée"), nowIso())
        .run();
    return json(ctx, { status: ok ? "done" : "failed" });
}

// ------------------------------------------------------------------ the stamp of the content online

/**
 * Changes with every publication or return of a campaign revision, of an entity (revision, creation, deletion) and of
 * the times of the medals: a game that sees it change reads the manifests again at once (GET /social/unread).
 */
export async function contentStamp(db: D1Database): Promise<string> {
    const r = await db
        .prepare(
            `SELECT (SELECT COALESCE(MAX(id), 0) FROM campaign_level_changes) AS c, (SELECT COUNT(*) FROM enemy_revisions) AS e,
                    (SELECT COUNT(*) FROM enemy_creations) AS k, (SELECT COUNT(*) FROM enemy_deletions) AS d,
                    (SELECT COALESCE(MAX(updated_at), '') FROM campaign_medals) AS m,
                    (SELECT COUNT(*) || ':' || COALESCE(MAX(updated_at), '') FROM outremonde_prices) AS p,
                    (SELECT COUNT(*) || ':' || COALESCE(MAX(updated_at), '') FROM outremonde_forces) AS f,
                    (SELECT COUNT(*) || ':' || COALESCE(MAX(updated_at), '') FROM outremonde_creatures) AS b,
                    (SELECT COUNT(*) || ':' || COALESCE(MAX(updated_at), '') FROM outremonde_formes) AS g`,
        )
        .first<{ c: number; e: number; k: number; d: number; m: string; p: string; f: string; b: string; g: string }>();
    // 2.216: the shop prices (outremondePrices.ts) too: a game takes them at once. 2.220: the force by distance too.
    // 2.222: each creature by distance (outremondeCreatures.ts) too. 2.235: the settings of the forms too.
    return r ? `${r.c}.${r.e}.${r.k}.${r.d}.${r.m}.${r.p}.${r.f}.${r.b}.${r.g}` : "";
}
