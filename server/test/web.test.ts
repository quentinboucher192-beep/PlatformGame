// Site communautaire (2.175, web.ts, forum.ts): the site's session for every player (password, or the game's link),
// the cookie limited to the site's routes and checked against CSRF, the « À jouer » queue the game downloads, the
// level's sheet edited by its author, the forum (its posts through the comment engine).

import { env } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";
import { api, registerPlayer, seedAll, type TestPlayer } from "./helpers";
import { publish } from "./publish";

const V = "/api/v1";
const SITE = { origin: "http://cosmic.test", "x-cosmic-site": "1" };

beforeEach(async () => {
    await seedAll();
    await env.DB.batch(["web_sessions", "web_login_links", "web_queue", "forum_posts", "forum_topics"].map((t) => env.DB.prepare(`DELETE FROM ${t}`)));
});

async function passwordLogin(p: TestPlayer): Promise<string> {
    const res = await api("POST", `${V}/web/login`, { body: { username: p.username, password: p.password }, headers: SITE });
    expect(res.status, JSON.stringify(res.body)).toBe(200);
    expect(res.body.data.player.username).toBe(p.username);
    const cookie = res.headers.get("set-cookie")!;
    expect(cookie).toContain("HttpOnly");
    expect(cookie).toContain("SameSite=Strict");
    expect(cookie).toContain("Path=/api/v1");
    return cookie.split(";")[0]!;
}

const web = (method: string, path: string, cookie: string, body?: unknown, headers: Record<string, string> = method === "GET" ? {} : SITE) =>
    api(method, `${V}${path}`, { body, headers: { ...headers, cookie } });

describe("web sessions", () => {
    it("logs in with the game's password, no computer bound, and refuses a wrong one", async () => {
        const p = await registerPlayer("webpass");
        const before = await env.DB.prepare("SELECT device_id FROM players WHERE id = ?1").bind(p.id).first<{ device_id: string }>();
        const cookie = await passwordLogin(p);
        const after = await env.DB.prepare("SELECT device_id FROM players WHERE id = ?1").bind(p.id).first<{ device_id: string }>();
        expect(after!.device_id).toBe(before!.device_id);
        const me = await web("GET", "/web/me", cookie);
        expect(me.body.data.player.id).toBe(p.id);
        expect(me.body.data.game_online).toBe(true); // its game session was just used (registration)
        const bad = await api("POST", `${V}/web/login`, { body: { username: p.username, password: "wrong one!" }, headers: SITE });
        expect(bad.status).toBe(401);
        // Without the site's header and origin: refused.
        const csrf = await api("POST", `${V}/web/login`, { body: { username: p.username, password: p.password } });
        expect(csrf.status).toBe(403);
        await web("POST", "/web/logout", cookie);
        expect((await web("GET", "/web/me", cookie)).status).toBe(401);
    });

    it("opens the site from the game's link, once", async () => {
        const p = await registerPlayer("weblink");
        const link = await api("POST", `${V}/web/link`, { token: p.token, body: {} });
        expect(link.status).toBe(200);
        const url = new URL(link.body.data.url);
        expect(url.pathname).toBe("/site/communaute.html");
        const token = url.hash.slice("#web=".length);
        const ok = await api("POST", `${V}/web/session`, { body: { token }, headers: SITE });
        expect(ok.status).toBe(200);
        expect(ok.body.data.player.username).toBe("weblink");
        const again = await api("POST", `${V}/web/session`, { body: { token }, headers: SITE });
        expect(again.status).toBe(401);
        expect(again.body.error.code).toBe("LINK_USED");
        // The site's session cannot make links itself.
        const cookie = ok.headers.get("set-cookie")!.split(";")[0]!;
        expect((await web("POST", "/web/link", cookie, {})).status).toBe(401);
    });

    it("opens only the site's routes, each change with the CSRF header", async () => {
        const p = await registerPlayer("webroutes");
        const cookie = await passwordLogin(p);
        // The account's data and the administration need the game's session.
        expect((await web("GET", "/players/me/export", cookie)).status).toBe(401);
        expect((await web("DELETE", "/players/me", cookie)).status).toBe(401);
        await env.DB.prepare("UPDATE players SET role = 'admin' WHERE id = ?1").bind(p.id).run();
        expect((await web("GET", "/admin/moderation/comments", cookie)).status).toBe(401);
        // A site route without the header: refused.
        expect((await web("PATCH", "/players/me", cookie, { profile_visibility: "private" }, {})).status).toBe(403);
        const ok = await web("PATCH", "/players/me", cookie, { profile_visibility: "private" });
        expect(ok.status, JSON.stringify(ok.body)).toBe(200);
    });
});

describe("the « À jouer » queue and the level's sheet", () => {
    it("sends a level to the game, which downloads it and marks it delivered", async () => {
        const author = await registerPlayer("webauthor");
        const fan = await registerPlayer("webfan");
        const { id } = await publish(author);
        const cookie = await passwordLogin(fan);
        expect((await web("POST", "/web/queue", cookie, { level_id: id })).status).toBe(201);
        const unread = await api("GET", `${V}/social/unread`, { token: fan.token });
        expect(unread.body.data.siteQueue).toBe(1);
        const pending = await api("GET", `${V}/web/queue?pending=1`, { token: fan.token });
        expect(pending.body.data.queue.map((q: any) => q.level_id)).toEqual([id]);
        expect((await api("POST", `${V}/web/queue/${id}/delivered`, { token: fan.token })).status).toBe(200);
        expect((await api("GET", `${V}/social/unread`, { token: fan.token })).body.data.siteQueue).toBe(0);
        const all = await web("GET", "/web/queue", cookie);
        expect(all.body.data.queue[0].delivered_at).not.toBeNull();
        // Sent again: waiting again (a new version to download).
        await web("POST", "/web/queue", cookie, { level_id: id });
        expect((await api("GET", `${V}/social/unread`, { token: fan.token })).body.data.siteQueue).toBe(1);
        expect((await web("DELETE", `/web/queue/${id}`, cookie)).body.data.removed).toBe(true);
    });

    it("lets the author alone edit the sheet", async () => {
        const author = await registerPlayer("websheet");
        const other = await registerPlayer("webother");
        const { id } = await publish(author);
        const mine = await passwordLogin(author);
        const res = await web("PATCH", `/community/levels/${id}`, mine, { title: "Le Nouveau Titre", description: "Plus clair.", difficulty: 2 });
        expect(res.status, JSON.stringify(res.body)).toBe(200);
        const level = await api("GET", `${V}/community/levels/${id}`);
        // A visitor without an account reads the levels, the creators and the forum (only the changes need a session).
        for (const path of ["/community/levels?sort=popular", `/community/levels/${id}/comments`, "/creators", "/forum", "/forum/categories/entraide"])
            expect((await api("GET", `${V}${path}`)).status, path).toBe(200);
        expect(level.body.data.level.title).toBe("Le Nouveau Titre");
        expect(level.body.data.level.difficulty).toBe(2);
        expect((await web("PATCH", `/community/levels/${id}`, await passwordLogin(other), { title: "Volé" })).status).toBe(403);
        expect((await web("PATCH", `/community/levels/${id}`, mine, { title: "x" })).status).toBe(400);
    });
});

describe("forum", () => {
    it("opens topics, answers them through the comment engine, closes them", async () => {
        const a = await registerPlayer("forumA");
        const b = await registerPlayer("forumB");
        const ca = await passwordLogin(a);
        const cb = await passwordLogin(b);
        expect((await web("POST", "/forum/categories/annonces/topics", ca, { title: "Une annonce", body: "Texte" })).status).toBe(403);
        expect((await web("POST", "/forum/categories/inconnue/topics", ca, { title: "Titre", body: "Texte" })).status).toBe(404);
        const created = await web("POST", "/forum/categories/entraide/topics", ca, { title: "Bloqué au Noyau", body: "Comment passer la lave ?" });
        expect(created.status, JSON.stringify(created.body)).toBe(201);
        const topic = created.body.data.id;
        const reply = await web("POST", `/forum/topics/${topic}/posts`, cb, { body: "Avec le double saut !" });
        expect(reply.status, JSON.stringify(reply.body)).toBe(201);
        // The reaction and the report of any comment work on a post.
        expect((await web("PUT", `/community/comments/${reply.body.data.comment.id}/reaction`, ca, { kind: "like" })).status).toBe(200);
        const posts = await api("GET", `${V}/forum/topics/${topic}/posts`);
        expect(posts.body.data.comments.map((c: any) => c.body)).toEqual(["Comment passer la lave ?", "Avec le double saut !"]);
        const index = await api("GET", `${V}/forum`);
        const cat = index.body.data.categories.find((c: any) => c.id === "entraide");
        expect(cat.topics).toBe(1);
        expect(cat.posts).toBe(2);
        expect(cat.last.title).toBe("Bloqué au Noyau");
        expect((await web("DELETE", `/forum/topics/${topic}`, cb)).status).toBe(403);
        expect((await web("DELETE", `/forum/topics/${topic}`, ca)).status).toBe(200);
        expect((await api("GET", `${V}/forum/categories/entraide`)).body.data.topics).toEqual([]);
        expect((await web("POST", `/forum/topics/${topic}/posts`, cb, { body: "Encore ?" })).status).toBe(404);
    });
});
