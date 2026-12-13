// État du serveur: what GET /site/status reads now (the deployed server, D1, the asset pack and its files in
// R2, the latest installer, and the figures of the game's Tableau de bord: players, moderation, backups).

import { ApiError, api, errorText } from "./api.js";
import { fill, h } from "./dom.js";
import { N_, bytes, num, t, when } from "./i18n.js";

const BACKUP_KIND = { auto: N_("automatique"), manual: N_("manuelle"), pre_import: N_("avant un import") };
const ENVIRONMENTS = { production: N_("Production"), staging: N_("Préproduction"), development: N_("Développement") };

function card(title, ...body) {
    return h("section", { class: "card stat" }, h("h2", {}, title), ...body);
}

function pairs(list) {
    return h(
        "dl",
        { class: "facts" },
        list.filter(Boolean).map(([k, v, cls]) => [h("dt", {}, k), h("dd", cls ? { class: cls } : {}, v)]),
    );
}

function figures(list, cls = "") {
    return h(
        "div",
        { class: "figures " + cls },
        list.map(([n, label]) => h("div", { class: "figure" }, h("span", { class: "figure-n" }, num(n)), h("span", { class: "figure-l" }, label))),
    );
}

function render(main, d, readAt, reload) {
    const s = d.server;
    const pack = d.asset_pack;
    const p = d.players;
    const m = d.moderation;
    const b = d.backups;
    const wv = s.worker_version;
    fill(
        main,
        h(
            "section",
            { class: "status" },
            h(
                "div",
                { class: "status-head" },
                h("h1", {}, t("État du serveur")),
                h("span", { class: "dim" }, t("Lu à {0}", when(readAt))),
                h("button", { type: "button", class: "button", onclick: reload }, t("Actualiser")),
            ),
            h(
                "div",
                { class: "cards" },
                card(
                    t("Serveur"),
                    pairs([
                        [t("Environnement"), s.environment in ENVIRONMENTS ? t(ENVIRONMENTS[s.environment]) : s.environment],
                        [t("Version de l'API"), s.api_version],
                        [t("Version du Worker"), wv ? [wv.tag || wv.id.slice(0, 8), wv.uploaded_at ? " · " + when(wv.uploaded_at) : ""].join("") : t("non communiquée par Cloudflare")],
                        [t("Heure du serveur"), when(s.time)],
                        [t("Base de données (D1)"), t("joignable · requête en {0} ms", d.database.query_ms), "ok"],
                    ]),
                ),
                card(
                    t("Paquet d'assets"),
                    pack
                        ? pairs([
                              [t("Version du jeu"), pack.game_version],
                              [t("Publié le"), when(pack.published_at)],
                              [t("Assets"), num(pack.asset_count)],
                              [t("Taille"), bytes(pack.bytes)],
                              [t("Paquets publiés"), num(pack.published_count)],
                              [
                                  t("Fichiers dans R2"),
                                  pack.storage.pack_present && pack.storage.manifest_present && pack.storage.pack_size_matches
                                      ? t("présents")
                                      : !pack.storage.pack_present || !pack.storage.manifest_present
                                        ? t("manquants : le paquet ne peut pas être lu")
                                        : t("taille différente de celle publiée"),
                                  pack.storage.pack_present && pack.storage.manifest_present && pack.storage.pack_size_matches ? "ok" : "bad",
                              ],
                          ])
                        : h("p", { class: "dim" }, t("Aucun paquet d'assets n'est encore publié.")),
                ),
                card(
                    t("Dernière version publiée"),
                    d.latest_release
                        ? pairs([
                              [t("Version"), d.latest_release.version],
                              [t("Publiée le"), when(d.latest_release.published_at)],
                              [t("Installateur"), `${d.latest_release.file_name} · ${bytes(d.latest_release.size)}`],
                          ])
                        : h("p", { class: "dim" }, t("Aucun installateur publié.")),
                ),
                card(
                    t("Joueurs"),
                    figures([
                        [p.players_total, p.players_total > 1 ? t("comptes") : t("compte")],
                        [p.online, t("en ligne")],
                        [p.admins_total, p.admins_total > 1 ? t("admins") : t("admin")],
                    ]),
                    h("p", { class: "dim small" }, t("En ligne : présences masquées comprises.")),
                ),
                card(
                    t("Modération"),
                    figures(
                        [
                            [m.comments_reported, m.comments_reported > 1 ? t("commentaires signalés") : t("commentaire signalé")],
                            [m.records_pending, m.records_pending > 1 ? t("records à vérifier") : t("record à vérifier")],
                        ],
                        m.comments_reported + m.records_pending > 0 ? "alert" : "",
                    ),
                    m.comments_reported + m.records_pending === 0
                        ? h("p", { class: "dim small" }, t("Rien n'attend de décision."))
                        : m.comments_hidden > 0
                          ? pairs([[t("Masqués en attente"), num(m.comments_hidden)]])
                          : null,
                    h("p", { class: "dim small" }, t("Les décisions se prennent dans le jeu : ADMINISTRATION › Modération.")),
                ),
                card(
                    t("Sauvegardes"),
                    b.maintenance ? h("p", { class: "warn" }, t("Maintenance en cours : les joueurs ne peuvent rien modifier.")) : null,
                    pairs([
                        [
                            t("Dernière copie prête"),
                            b.latest_ready ? `${when(b.latest_ready.created_at)} · ${t(BACKUP_KIND[b.latest_ready.kind] ?? b.latest_ready.kind)}` : t("Aucune copie prête pour l'instant."),
                            b.latest_ready ? null : "bad",
                        ],
                        [t("Copies sur le serveur"), num(b.count)],
                        b.running ? [t("En cours"), t("Une copie est en cours.")] : null,
                        b.imports_waiting > 0 ? [t("Imports en attente"), num(b.imports_waiting), "bad"] : null,
                    ]),
                ),
            ),
        ),
    );
}

export async function renderStatus(main, ctx) {
    fill(main, h("p", { class: "dim" }, t("Chargement…")));
    const reload = async () => {
        const d = await api("GET", "/status");
        render(main, d, new Date().toISOString(), () =>
            reload().catch((e) => {
                if (e instanceof ApiError && e.sessionLost) ctx.sessionLost(e);
                else fill(main, h("p", { class: "error", role: "alert" }, errorText(e)));
            }),
        );
    };
    await reload();
}
