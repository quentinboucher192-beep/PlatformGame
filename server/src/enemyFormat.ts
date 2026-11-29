// The format of the entities made by an administrator (ADMINISTRATION › Ennemis: « Créer », « Dupliquer »,
// « Importer », docs/ENEMY_FORMAT.md), checked again by the server: never trust the client. The rules are the
// game's own (game/enemies/EnemyPackage.cpp), copied as data in enemyFormat.json (tests/test_enemy_package.cpp
// fails when the copy differs: `COSMIC_WRITE_ENEMY_FORMAT=1 cosmic_tests "Enemy package"` writes it again).
//
//   - the definition: format cosmic.enemy, an id of 3 to 40 characters among a-z, 0-9 and _, every field known
//     and of its type, every number within its range, every enum value known, every name it gives existing
//     (projectile, beam, effect, sound: the game's lists; an entity: a native or one made online), its attacks'
//     ids unique and those its phases name its own;
//   - its animation: texture, frameWidth and frameHeight (1 to 256), the pivot inside the frame, each clip
//     (row, count, fps or durations, loop, next, events; never `start`), the clips the definition plays;
//   - its sheet: a PNG, RGBA 8 bits, exactly frameWidth × (largest count) wide and frameHeight × (rows used)
//     high, at most 2048 × 2048.

import rules from "./enemyFormat.json";
import { readPng } from "./creationAssets";

type Obj = Record<string, unknown>;
interface FieldRule {
    type: string;
    min?: number;
    max?: number;
    of?: string;
    required?: boolean;
    empty?: boolean;
}

const OBJECTS = rules.objects as unknown as Record<string, Record<string, FieldRule>>;
const ENUMS = rules.enums as Record<string, string[]>;
const REFS = {
    projectile: new Set(rules.refs.projectile as string[]),
    beam: new Set(rules.refs.beam as string[]),
    effect: new Set(rules.refs.effect as string[]),
    sound: new Set(rules.refs.sound as string[]),
};
/** The natives' animations (path -> their clips): an entity may reuse one as it is. */
export const NATIVE_ANIMATIONS: ReadonlyMap<string, ReadonlySet<string>> = new Map(
    Object.entries(rules.refs.animation as Record<string, string[]>).map(([k, v]) => [k, new Set(v)]),
);
export const LIMITS = rules.limits;
export const ID_RE = /^[a-z0-9_]{3,40}$/;
export const ONLINE_ANIMATION_DIR = "animations/online/";
export const ONLINE_SPRITE_DIR = "sprites/enemies/online/";
/** "move|walk|run": one of them, unless the entity is stationary. */
const MOVE = "move|walk|run";

const isObject = (v: unknown): v is Obj => typeof v === "object" && v !== null && !Array.isArray(v);
const isNumber = (v: unknown): v is number => typeof v === "number" && Number.isFinite(v);
const isHexColor = (s: string) => /^#([0-9a-fA-F]{6}|[0-9a-fA-F]{8})$/.test(s);
const isClipName = (s: string) => /^[a-z0-9_]{1,32}$/.test(s);
const isAttackId = (s: string) => /^[A-Za-z0-9_-]{1,40}$/.test(s);
const isAssetPath = (s: string, ext: string) => s.length <= 160 && !s.includes("..") && !s.startsWith("/") && /^[A-Za-z0-9_\-./]+$/.test(s) && s.endsWith(ext);
/** French numbers, as the game writes them (the game's dictionary translates them). */
const num = (v: number) => String(Number.isInteger(v) ? v : Number(v.toPrecision(6))).replace(".", ",");
const shown = (v: unknown) => {
    const s = typeof v === "string" ? v : JSON.stringify(v);
    return s.length > 48 ? s.slice(0, 45) + "…" : s;
};
const chars = (s: string) => [...s].length;

export interface DefinitionCheck {
    problems: string[];
    def: Obj | null;
    clipsNeeded: Set<string>;
}

/**
 * Checks a definition (its text) with every rule of the game. `enemies`: the entities it may name (natives and
 * those made online; its own id is added); `animation`: what its "animation" field must be ("" : not checked here).
 */
export function checkDefinitionText(text: string, enemies: ReadonlySet<string>, animation = ""): DefinitionCheck {
    const problems: string[] = [];
    const out: DefinitionCheck = { problems, def: null, clipsNeeded: new Set() };
    if (new TextEncoder().encode(text).byteLength > LIMITS.enemyBytes) {
        problems.push("enemy.json : fichier trop grand (au plus 256 Kio)");
        return out;
    }
    let d: unknown;
    try {
        d = JSON.parse(text);
    } catch {
        problems.push("enemy.json : JSON invalide");
        return out;
    }
    if (!isObject(d)) {
        problems.push("enemy.json : un objet JSON est attendu");
        return out;
    }
    out.def = d;
    const selfId = typeof d.id === "string" ? d.id : "";
    const bad = (path: string, message: string) => {
        if (problems.length < 40) problems.push(`enemy.json : ${path ? path + " : " : ""}${message}`);
    };
    const attackRefs: [string, string][] = [];
    const range = (v: number, f: FieldRule, p: string) => {
        if (v < (f.min ?? 0) - 1e-9 || v > (f.max ?? 0) + 1e-9) bad(p, `${num(v)} hors de [${num(f.min ?? 0)} ; ${num(f.max ?? 0)}]`);
    };
    const value = (v: unknown, f: FieldRule, p: string): void => {
        switch (f.type) {
            case "number":
                if (!isNumber(v)) return bad(p, "nombre attendu");
                return range(v, f, p);
            case "int":
                if (!isNumber(v) || !Number.isInteger(v)) return bad(p, "nombre entier attendu");
                return range(v, f, p);
            case "bool":
                if (typeof v !== "boolean") bad(p, "true ou false attendu");
                return;
            case "string":
                if (typeof v !== "string") return bad(p, "texte attendu");
                if (chars(v) < (f.min ?? 0) || chars(v) > (f.max ?? 0)) bad(p, `texte de ${num(f.min ?? 0)} à ${num(f.max ?? 0)} caractères attendu`);
                return;
            case "enum": {
                if (typeof v !== "string") return bad(p, "texte attendu");
                if (v === "" && f.empty) return;
                const list = ENUMS[f.of ?? ""] ?? [];
                if (!list.includes(v)) bad(p, `valeur « ${shown(v)} » inconnue (${list.slice(0, 8).join(", ")}${list.length > 8 ? ", …" : ""})`);
                return;
            }
            case "ref": {
                if (typeof v !== "string") return bad(p, "texte attendu");
                if (v === "") {
                    if (!f.empty) bad(p, "nom vide");
                    return;
                }
                const set = REFS[(f.of ?? "effect") as keyof typeof REFS];
                if (!set.has(v)) {
                    const what = f.of === "sound" ? "son" : f.of === "projectile" ? "projectile" : f.of === "beam" ? "texture de rayon" : "effet";
                    bad(p, `${what} « ${shown(v)} » introuvable dans le jeu`);
                }
                return;
            }
            case "enemy":
                if (typeof v !== "string") return bad(p, "texte attendu");
                if (v === "") {
                    if (!f.empty) bad(p, "identifiant vide");
                    return;
                }
                if (v !== selfId && !enemies.has(v)) bad(p, `entité « ${shown(v)} » inconnue`);
                return;
            case "color":
                if (typeof v !== "string" || (!(f.empty && v === "") && !isHexColor(v))) bad(p, "couleur #rrggbb ou #rrggbbaa attendue");
                return;
            case "vec2":
                if (!Array.isArray(v) || v.length !== 2 || !isNumber(v[0]) || !isNumber(v[1])) return bad(p, "[x, y] attendu");
                range(v[0], f, `${p}[0]`);
                range(v[1], f, `${p}[1]`);
                return;
            case "object":
                return object(v, f.of ?? "", p);
            case "list": {
                if (!Array.isArray(v)) return bad(p, "liste attendue");
                if (v.length > (f.max ?? 0)) bad(p, `${v.length} éléments (au plus ${num(f.max ?? 0)})`);
                v.slice(0, 64).forEach((x, i) => {
                    const q = `${p}[${i}]`;
                    if (f.of === "attackId") {
                        if (typeof x !== "string") bad(q, "identifiant d'attaque attendu");
                        else attackRefs.push([q, x]);
                    } else object(x, f.of ?? "", q);
                });
                return;
            }
            case "map": {
                if (!isObject(v)) return bad(p, "objet attendu");
                const list = ENUMS[f.of ?? ""] ?? [];
                for (const [k, x] of Object.entries(v)) {
                    const q = `${p}.${k}`;
                    if (!list.includes(k)) bad(q, "type de dégâts inconnu");
                    else if (!isNumber(x)) bad(q, "nombre attendu");
                    else if (x < (f.min ?? 0) || x > (f.max ?? 0)) bad(q, `${num(x)} hors de [${num(f.min ?? 0)} ; ${num(f.max ?? 0)}]`);
                }
                return;
            }
            case "clip":
                if (typeof v !== "string" || !isClipName(v)) bad(p, "nom de clip attendu (a-z, 0-9, _)");
                return;
            case "path":
                if (typeof v !== "string") return bad(p, "texte attendu");
                if (v === "" && f.empty) return;
                if (!isAssetPath(v, ".json")) bad(p, "chemin d'animation attendu (…/nom.json)");
                return;
        }
    };
    const object = (o: unknown, name: string, path: string): void => {
        if (!isObject(o)) return bad(path, "objet attendu");
        const fields = OBJECTS[name] ?? {};
        for (const [k, v] of Object.entries(o)) {
            const p = path ? `${path}.${k}` : k;
            const f = fields[k];
            if (!f) bad(p, "champ inconnu");
            else value(v, f, p);
        }
        for (const [k, f] of Object.entries(fields)) if (f.required && !(k in o)) bad(path ? `${path}.${k}` : k, "champ obligatoire manquant");
    };
    if (d.format !== "cosmic.enemy") bad("format", "« cosmic.enemy » attendu");
    if ("id" in d && (typeof d.id !== "string" || !ID_RE.test(d.id))) bad("id", "3 à 40 caractères parmi a-z, 0-9 et _");
    object(d, "enemy", "");
    if (animation && typeof d.animation === "string" && d.animation !== animation) bad("animation", `« ${animation} » attendu`);
    const ids = new Set<string>();
    const attacks = Array.isArray(d.attacks) ? d.attacks : [];
    attacks.forEach((a, i) => {
        if (!isObject(a) || typeof a.id !== "string") return;
        const p = `attacks[${i}].id`;
        if (!isAttackId(a.id)) bad(p, "a-z, A-Z, 0-9, _ ou - attendus");
        if (ids.has(a.id)) bad(p, `identifiant « ${a.id} » déjà pris par une autre attaque`);
        ids.add(a.id);
    });
    for (const [p, id] of attackRefs) if (!ids.has(id)) bad(p, `attaque « ${id} » absente de « attacks »`);
    // Projectiles à comportement (docs/ENEMY_FORMAT.md § 3.2): the rules that cannot go together (the game's own).
    attacks.forEach((a, i) => {
        if (!isObject(a)) return;
        const on = (k: string) => a[k] === true || (isNumber(a[k]) && a[k] !== 0);
        if (on("pierceWalls") && (on("bounces") || on("fuse") || on("mine") || on("sticky")))
            bad(`attacks[${i}].pierceWalls`, "incompatible avec bounces, fuse, mine et sticky (il ne touche jamais le décor)");
        if (on("boomerang") && (on("fuse") || on("mine") || on("sticky"))) bad(`attacks[${i}].boomerang`, "incompatible avec fuse, mine et sticky (un boomerang ne se pose jamais)");
    });
    if (isObject(d.deathSpawn) && d.deathSpawn.id === selfId && selfId) bad("deathSpawn.id", "une entité ne peut pas se diviser en elle-même");
    // 2.107, « L'œuf »: never on a boss (it has its phases); it hatches into another entity, or into itself in rage.
    const egg = isObject(d.egg) ? d.egg : null;
    if (egg) {
        if ("boss" in d) bad("egg", "un boss ne laisse pas d'œuf (il a ses phases)");
        if (typeof egg.rageId === "string" && egg.rageId === selfId && selfId)
            bad("egg.rageId", "une entité ne peut pas éclore en elle-même : laissez rageId vide pour sa propre rage");
        if ("link" in d) bad("egg", "un œuf ou des jumeaux liés, pas les deux (chacun décide de sa première mort)");
    }
    // 2.109: the mechanics that take a boss's fight over are not for a boss (it has its phases).
    if ("boss" in d) for (const k of ["fuse", "link", "disguise", "shadow"]) if (k in d) bad(k, "pas sur un boss (il a ses phases)");
    if ("bounce" in d && (typeof d.movement === "string" ? d.movement : "patrol") !== "bounce") bad("bounce", "seulement avec « movement » : « bounce »");
    if (isObject(d.totem) && d.totem.id === selfId && selfId) bad("totem.id", "une entité ne peut pas être son propre totem");
    if (isObject(d.phase)) {
        const ps = typeof d.phase.phaseSeconds === "number" ? d.phase.phaseSeconds : 1.5;
        const cs = typeof d.phase.cycleSeconds === "number" ? d.phase.cycleSeconds : 5;
        if (ps >= cs) bad("phase.phaseSeconds", "plus court que cycleSeconds attendu");
    }
    if (d.tutorial === true || (typeof d.raid === "string" && d.raid)) bad("", "les créatures du tutoriel et des raids ne s'importent pas");
    out.clipsNeeded = new Set(["idle", "hurt", "death"]);
    if ((typeof d.movement === "string" ? d.movement : "patrol") !== "stationary") out.clipsNeeded.add(MOVE);
    for (const a of attacks) {
        if (!isObject(a)) continue;
        out.clipsNeeded.add(typeof a.telegraphAnim === "string" ? a.telegraphAnim : "telegraph");
        out.clipsNeeded.add(typeof a.attackAnim === "string" ? a.attackAnim : "attack");
    }
    // 2.109: the clips of its rage at a threshold and of its reveal.
    for (const [k, def] of [
        ["enrage", "rage"],
        ["disguise", "reveal"],
    ]) {
        const o = d[k!];
        if (isObject(o)) out.clipsNeeded.add(typeof o.anim === "string" ? o.anim : def!);
    }
    if (egg) {
        // Its egg's clip, and its rage's when it hatches into itself (another entity plays its own sheet).
        out.clipsNeeded.add(typeof egg.anim === "string" ? egg.anim : "egg");
        if (typeof egg.rageId !== "string" || egg.rageId === "") {
            const rage = isObject(egg.rage) ? egg.rage : {};
            out.clipsNeeded.add(typeof rage.anim === "string" ? rage.anim : "rage");
        }
    }
    return out;
}

/** The clips a definition plays that `clips` does not have. */
export function missingClips(needed: ReadonlySet<string>, clips: ReadonlySet<string>): string[] {
    const problems: string[] = [];
    for (const c of needed) {
        if (c === MOVE) {
            if (!clips.has("move") && !clips.has("walk") && !clips.has("run"))
                problems.push("animation.json : aucun clip de déplacement (move, walk ou run) : obligatoire sauf pour une entité « stationary »");
        } else if (!clips.has(c)) problems.push(`animation.json : clip « ${c} » manquant (l'entité le joue)`);
    }
    return problems;
}

export interface AnimationCheck {
    problems: string[];
    clips: Set<string>;
    frameW: number;
    frameH: number;
    columns: number;
    rows: number;
    texture: string;
}

/** Checks an animation (its text): `texture` is what its "texture" must be ("" : a sheet path). */
export function checkAnimationText(text: string, needed: ReadonlySet<string>, texture = ""): AnimationCheck {
    const problems: string[] = [];
    const out: AnimationCheck = { problems, clips: new Set(), frameW: 0, frameH: 0, columns: 0, rows: 0, texture: "" };
    const bad = (path: string, message: string) => {
        if (problems.length < 40) problems.push(`animation.json : ${path ? path + " : " : ""}${message}`);
    };
    if (new TextEncoder().encode(text).byteLength > LIMITS.animationBytes) {
        bad("", "fichier trop grand (au plus 64 Kio)");
        return out;
    }
    let j: unknown;
    try {
        j = JSON.parse(text);
    } catch {
        bad("", "JSON invalide");
        return out;
    }
    if (!isObject(j)) {
        bad("", "un objet JSON est attendu");
        return out;
    }
    for (const k of Object.keys(j)) if (!["texture", "frameWidth", "frameHeight", "pivot", "clips"].includes(k)) bad(k, "champ inconnu");
    if (typeof j.texture !== "string") bad("texture", "chemin de la planche attendu");
    else if (texture && j.texture !== texture) bad("texture", `« ${texture} » attendu`);
    else if (!texture && !isAssetPath(j.texture, ".png")) bad("texture", "chemin de la planche attendu (…/nom.png)");
    out.texture = typeof j.texture === "string" ? j.texture : "";
    const dim = (key: "frameWidth" | "frameHeight") => {
        const v = j[key];
        if (!isNumber(v) || !Number.isInteger(v)) {
            bad(key, v === undefined ? "champ obligatoire manquant" : "nombre entier attendu");
            return 0;
        }
        if (v < 1 || v > LIMITS.frameMax) {
            bad(key, `${v} hors de [1 ; ${LIMITS.frameMax}]`);
            return 0;
        }
        return v;
    };
    out.frameW = dim("frameWidth");
    out.frameH = dim("frameHeight");
    if ("pivot" in j) {
        const p = j.pivot;
        if (!Array.isArray(p) || p.length !== 2 || !isNumber(p[0]) || !isNumber(p[1])) bad("pivot", "[x, y] attendu");
        else if (out.frameW > 0 && out.frameH > 0 && (p[0] < 0 || p[0] > out.frameW || p[1] < 0 || p[1] > out.frameH))
            bad("pivot", `[${num(p[0])}, ${num(p[1])}] hors de l'image (0 à ${out.frameW}, 0 à ${out.frameH})`);
    }
    const clips = j.clips;
    if (!isObject(clips)) bad("clips", clips === undefined ? "champ obligatoire manquant" : "objet attendu");
    else {
        const names = Object.keys(clips);
        if (names.length === 0) bad("clips", "au moins un clip est attendu");
        if (names.length > 64) bad("clips", `${names.length} clips (au plus 64)`);
        let maxRow = -1;
        let maxCount = 0;
        for (const name of names) {
            const c: unknown = clips[name];
            const p = `clips.${name}`;
            out.clips.add(name);
            if (!isClipName(name)) bad(p, "nom de clip attendu (a-z, 0-9, _ ; 32 caractères au plus)");
            if (!isObject(c)) {
                bad(p, "objet attendu");
                continue;
            }
            let count = 0;
            for (const [k, v] of Object.entries(c) as [string, unknown][]) {
                const q = `${p}.${k}`;
                if (k === "row") {
                    if (!isNumber(v) || !Number.isInteger(v) || v < 0 || v > 255) bad(q, "ligne de 0 à 255 attendue");
                    else maxRow = Math.max(maxRow, v);
                } else if (k === "count") {
                    if (!isNumber(v) || !Number.isInteger(v) || v < 1 || v > 64) bad(q, "nombre d'images de 1 à 64 attendu");
                    else count = v;
                } else if (k === "fps") {
                    if (!isNumber(v) || v < 0.1 || v > 60) bad(q, "images par seconde de 0,1 à 60 attendues");
                } else if (k === "durations") {
                    if (!Array.isArray(v)) bad(q, "liste de durées attendue");
                    else v.forEach((x, i) => {
                        if (!isNumber(x) || x < 0.001 || x > 10) bad(`${q}[${i}]`, "durée de 0,001 à 10 secondes attendue");
                    });
                } else if (k === "loop") {
                    if (typeof v !== "boolean") bad(q, "true ou false attendu");
                } else if (k === "next") {
                    if (typeof v !== "string") bad(q, "nom de clip attendu");
                    else if (!(v in clips)) bad(q, `clip « ${v} » absent`);
                } else if (k === "events") {
                    if (!Array.isArray(v) || v.length > 16) bad(q, "liste de 16 évènements au plus attendue");
                    else
                        v.forEach((e, i) => {
                            const r = `${q}[${i}]`;
                            if (!isObject(e)) return bad(r, "objet attendu");
                            for (const ek of Object.keys(e)) if (ek !== "frame" && ek !== "name") bad(`${r}.${ek}`, "champ inconnu");
                            if (!isNumber(e.frame) || !Number.isInteger(e.frame) || e.frame < 0) bad(`${r}.frame`, "image (entier) attendue");
                            if (typeof e.name !== "string" || e.name.length < 1 || e.name.length > 40) bad(`${r}.name`, "nom de 1 à 40 caractères attendu");
                        });
                } else if (k === "start") {
                    bad(q, "non accepté : chaque clip commence à la première colonne de sa ligne");
                } else bad(q, "champ inconnu");
            }
            if (!("row" in c)) bad(`${p}.row`, "champ obligatoire manquant");
            if (!("count" in c)) bad(`${p}.count`, "champ obligatoire manquant");
            if (count > 0) {
                maxCount = Math.max(maxCount, count);
                if (Array.isArray(c.durations) && c.durations.length !== count) bad(`${p}.durations`, `${c.durations.length} durées pour ${count} images`);
                if (Array.isArray(c.events) && c.events.some((e) => isObject(e) && isNumber(e.frame) && e.frame >= count))
                    bad(`${p}.events`, "évènement après la dernière image du clip");
            }
        }
        out.columns = maxCount;
        out.rows = maxRow + 1;
        if (out.frameW > 0 && out.frameH > 0 && out.columns > 0 && out.rows > 0 && (out.columns * out.frameW > LIMITS.sheetMax || out.rows * out.frameH > LIMITS.sheetMax))
            problems.push(
                `animation.json : la planche ferait ${out.columns * out.frameW} × ${out.rows * out.frameH} pixels (au plus ${LIMITS.sheetMax} × ${LIMITS.sheetMax})`,
            );
    }
    problems.push(...missingClips(needed, out.clips));
    return out;
}

/** Checks a sheet: a PNG (every chunk whole), RGBA 8 bits, exactly the size its animation says. */
export function checkSprite(bytes: Uint8Array, anim: AnimationCheck): string[] {
    const problems: string[] = [];
    if (bytes.byteLength > LIMITS.spriteBytes) return ["sprite.png : fichier trop grand (au plus 4 Mio)"];
    const png = readPng(bytes);
    if ("problem" in png) return [`sprite.png : ${png.problem}`];
    const depth = bytes[24]!;
    const color = bytes[25]!;
    if (color !== 6 || depth !== 8) problems.push(`sprite.png : image RGBA 8 bits attendue (couleur de type ${color}, ${depth} bits)`);
    if (png.width > LIMITS.sheetMax || png.height > LIMITS.sheetMax)
        problems.push(`sprite.png : ${png.width} × ${png.height} pixels (au plus ${LIMITS.sheetMax} × ${LIMITS.sheetMax})`);
    if (anim.frameW > 0 && anim.frameH > 0 && anim.columns > 0 && anim.rows > 0) {
        const w = anim.columns * anim.frameW;
        const h = anim.rows * anim.frameH;
        if (png.width !== w || png.height !== h)
            problems.push(
                `sprite.png : ${png.width} × ${png.height} pixels : ${w} × ${h} attendus (frameWidth × plus grand count, frameHeight × lignes utilisées)`,
            );
    }
    return problems;
}

/** The paths an entity made online keeps its files under (the game's own: EnemyPackage.cpp). */
export function spritePath(id: string, sha: string): string {
    return `${ONLINE_SPRITE_DIR}${id}_${sha.slice(0, 12)}.png`;
}
export function animationPath(id: string, sha: string): string {
    return `${ONLINE_ANIMATION_DIR}${id}_${sha.slice(0, 12)}.json`;
}
