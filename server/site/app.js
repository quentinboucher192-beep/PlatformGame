// Site de gestion of COSMIC PLATFORMER (docs/online/SITE.md): the login with the link made in the game, the
// header (environment, account, language, Déconnexion), the sections (Assets, Journal, État du serveur, and since
// 2.151 Clés API et outil) by the address's hash (#/assets, #/journal, #/status, #/keys).

import { ApiError, api, errorText } from "./api.js";
import { h, fill } from "./dom.js";
import { initI18n, switchLanguage, t, translatePage, language, N_ } from "./i18n.js";
import { renderAssets } from "./assets.js";
import { renderJournal } from "./journal.js";
import { renderKeys } from "./keys.js";
import { renderStatus } from "./status.js";

const main = document.getElementById("main");
const SECTIONS = { assets: renderAssets, journal: renderJournal, status: renderStatus, keys: renderKeys };
const ENVIRONMENTS = { production: N_("Production"), staging: N_("Préproduction"), development: N_("Développement") };
let me = null;
let current = null;

/** The page when there is no session: how to get one (and what went wrong, if anything). */
function showLogin(problem) {
    me = null;
    document.getElementById("nav").hidden = true;
    document.getElementById("account").hidden = true;
    document.getElementById("logout").hidden = true;
    document.getElementById("env").hidden = true;
    fill(
        main,
        h(
            "section",
            { class: "login card" },
            h("h1", {}, t("Connexion au site de gestion")),
            problem ? h("p", { class: "error", role: "alert" }, problem) : null,
            h("p", {}, t("Ouvre le jeu : ADMINISTRATION › Assets › Ouvrir le site de gestion")),
            h("p", { class: "dim" }, t("Le jeu ouvre ce site avec un lien personnel, valable 5 minutes et une seule fois. Il faut un compte administrateur.")),
        ),
    );
    main.focus();
}

/** Called by a section when the server says the session is gone. */
export function sessionLost(e) {
    showLogin(errorText(e));
}

function header() {
    const env = document.getElementById("env");
    const name = me.environment in ENVIRONMENTS ? t(ENVIRONMENTS[me.environment]) : me.environment;
    env.textContent = name;
    env.className = "pill env env-" + (me.environment in ENVIRONMENTS ? me.environment : "other");
    env.hidden = false;
    const account = document.getElementById("account");
    fill(account, h("span", { class: "account-name", translate: "no" }, me.player.username), h("span", { class: "dim" }, "· " + t("Admin")));
    account.hidden = false;
    document.getElementById("logout").hidden = false;
    document.getElementById("nav").hidden = false;
}

function sectionOf(hash) {
    const m = /^#\/(assets|journal|status|keys)(?:\?|$)/.exec(hash);
    return m ? m[1] : "assets";
}

async function route() {
    if (!me) return;
    const section = sectionOf(location.hash);
    for (const a of document.querySelectorAll("#nav a")) {
        if (a.dataset.section === section) a.setAttribute("aria-current", "page");
        else a.removeAttribute("aria-current");
    }
    // The same section with another state (a folder, an asset) is the section's own business.
    if (current === section && section === "assets") return;
    current = section;
    try {
        await SECTIONS[section](main, { me, sessionLost });
    } catch (e) {
        if (e instanceof ApiError && e.sessionLost) sessionLost(e);
        else fill(main, h("p", { class: "error", role: "alert" }, errorText(e)));
    }
}

async function logout() {
    try {
        await api("POST", "/logout");
    } catch {
        // The cookie is cleared by the answer; if the server cannot be reached, the session ends in 8 hours.
    }
    current = null;
    showLogin(t("Déconnecté."));
}

async function start() {
    await initI18n();
    translatePage();
    document.title = t("COSMIC PLATFORMER · Gestion");
    const langButton = document.getElementById("lang");
    langButton.textContent = language() === "fr" ? "EN" : "FR";
    langButton.lang = language() === "fr" ? "en" : "fr";
    langButton.setAttribute("aria-label", language() === "fr" ? "English" : "Français");
    langButton.addEventListener("click", switchLanguage);
    document.getElementById("logout").addEventListener("click", logout);

    // The link of the game: #login=<token>, removed from the address at once (never in the history).
    const m = /^#login=([A-Za-z0-9_-]{20,100})$/.exec(location.hash);
    try {
        if (m) {
            history.replaceState(null, "", location.pathname + location.search + "#/assets");
            fill(main, h("p", { class: "dim" }, t("Connexion…")));
            me = await api("POST", "/session", { token: m[1] });
        } else {
            me = await api("GET", "/me");
        }
    } catch (e) {
        showLogin(m || !(e instanceof ApiError && e.sessionLost) ? errorText(e) : null);
        return;
    }
    header();
    window.addEventListener("hashchange", route);
    await route();
}

start();
