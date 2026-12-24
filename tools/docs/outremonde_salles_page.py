#!/usr/bin/env python3
"""Builds the page that presents the catalogue of room kinds of L'Outremonde, from outremonde_salles.json.

    python3 outremonde_salles_page.py [catalogue.json [page.html [delivered rooms]]]

Without arguments: the repository's docs/media/outremonde_salles.json, written to the .html beside it.
"""
import json
import sys
from pathlib import Path

# Rooms of the world of 2.191.0 to 2.199.0, before the catalogue built any (2.200.0: 242, 135 of them by a type).
DELIVERED = 65

MEDIA = Path(__file__).resolve().parents[2] / "docs" / "media"
args = sys.argv[1:]
src = args[0] if args else MEDIA / "outremonde_salles.json"
dst = args[1] if len(args) > 1 else MEDIA / "outremonde_salles.html"
delivered = int(args[2]) if len(args) > 2 else DELIVERED
data = json.load(open(src, encoding="utf-8"))

# The page reads these keys: say at once what is missing rather than draw half a page.
for key in ("familles", "types", "regles", "regions", "compte", "ordre", "decisions"):
    assert key in data, "catalogue.json : il manque « %s »" % key
ids = [t["id"] for t in data["types"]]
assert len(ids) == len(set(ids)), "catalogue.json : deux types portent le même id"
families = {f["nom"] for f in data["familles"]}
for t in data["types"]:
    assert t["famille"] in families, "type %s : famille inconnue « %s »" % (t["id"], t["famille"])
    for key in ("nom", "fait", "reussite", "variantes", "regions", "recompense", "duree_min", "frequence", "pret"):
        assert key in t, "type %s : il manque « %s »" % (t["id"], key)

assert len({len(t["variantes"]) for t in data["types"]}) == 1, "les types n'ont pas tous le même nombre de variantes"

blob = json.dumps(data, ensure_ascii=False, separators=(",", ":")).replace("</", "<\\/")

PAGE = r"""<title>Les salles de l'Outremonde</title>
<meta name="claude:search" content="Catalogue des types de salles du monde caché de COSMIC PLATFORMER, L'Outremonde : chaque type est une chose à faire (parcours, combat, énigme, secret, repos, défi), avec ses variantes, sa récompense et les régions où il apparaît. On filtre par famille, par région et par ce qui est faisable aujourd'hui, puis on lit les règles contre la répétition, le compte des salles et l'ordre de construction. Page sombre et dorée, façon carnet de conception de jeu.">
<meta name="claude:viewport-fit-sides" content="cover">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link href="https://fonts.googleapis.com/css2?family=Chakra+Petch:wght@600;700&family=Nunito+Sans:wght@400;600;800&display=swap" rel="stylesheet">
<style>
/* Same notebook as the world's mockup: one dark look, gold for what matters, a family colour as a thin mark only. */
:root{color-scheme:dark;--bg:#0c0a1d;--bg2:#120f28;--panel:#1a1636;--line:#2e2858;--ink:#eeeaff;--dim:#a8a0cf;--gold:#f2c36b;--cyan:#39f0d8;--red:#ff5d73;--green:#6fd58a;
  --display:"Chakra Petch",system-ui,sans-serif;--text:"Nunito Sans",system-ui,sans-serif}
*{box-sizing:border-box;min-width:0}
body{background:var(--bg);color:var(--ink);font:16px/1.55 var(--text);overflow-x:clip;margin:0}
h1,h2,h3{font-family:var(--display);line-height:1.1;margin:0;text-wrap:balance}
h1{font-size:clamp(34px,6vw,54px);color:var(--gold)}
h2{font-size:clamp(25px,3.4vw,36px);margin-bottom:.35em}
h3{font-size:19px}
p{margin:.4em 0 .9em;max-width:70ch}
ul,ol{margin:.3em 0 .6em;padding-left:1.15em}
li{margin:.2em 0}
.band{padding-block:clamp(26px,4vw,54px);padding-left:max(5vw,16px,env(safe-area-inset-left,0px));padding-right:max(5vw,16px,env(safe-area-inset-right,0px))}
.in{max-width:1240px;margin:0 auto}
.alt{background:var(--bg2)}
.lead{font-size:18px;color:var(--dim)}
blockquote{margin:14px 0;padding:10px 16px;border-left:3px solid var(--gold);background:var(--panel);border-radius:0 12px 12px 0;max-width:70ch}
nav.top{position:sticky;top:env(safe-area-inset-top,0px);z-index:5;background:rgba(12,10,29,.94);backdrop-filter:blur(6px);border-bottom:1px solid var(--line);padding-left:max(5vw,16px,env(safe-area-inset-left,0px));padding-right:max(5vw,16px,env(safe-area-inset-right,0px))}
body::before{content:"";position:fixed;inset:0 0 auto 0;height:env(safe-area-inset-top,0px);background:var(--bg);z-index:6}
html{scroll-padding-top:72px}
.scroll{overflow-x:auto;display:flex;gap:6px;padding:8px 0;scrollbar-width:thin}
.scroll a{flex:none;color:var(--ink);text-decoration:none;padding:8px 12px;border:1px solid var(--line);border-radius:999px;font-weight:600;font-size:14px}
.scroll a:hover,.scroll a:focus-visible{border-color:var(--gold);color:var(--gold)}
button,select{font:inherit;font-weight:700;color:var(--ink);background:var(--panel);border:1px solid var(--line);border-radius:10px;min-height:44px;padding:8px 14px;cursor:pointer}
button:hover,select:hover{border-color:var(--gold)}
button:focus-visible,a:focus-visible,select:focus-visible{outline:3px solid var(--cyan);outline-offset:2px}
button[aria-pressed=true]{background:var(--gold);color:#1a1300;border-color:var(--gold)}
.figs{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:10px;margin-top:18px}
.fig{background:var(--panel);border-radius:12px;padding:12px 14px}
.fig b{display:block;font-family:var(--display);font-size:30px;color:var(--gold);line-height:1.1;font-variant-numeric:tabular-nums}
.fig span{color:var(--dim);font-size:14px}
.two{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,330px),1fr));gap:14px;align-items:start}
.card{background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:14px 16px}
.card.fam{border-top:4px solid var(--c)}
.tools{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin:14px 0 6px}
.tools label{color:var(--dim);font-size:14px;display:inline-flex;align-items:center;gap:8px}
.count{color:var(--dim);font-size:14px;margin:4px 0 12px}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,300px),1fr));gap:12px}
.type{display:flex;flex-direction:column;gap:8px}
.type .fam{display:inline-flex;align-items:center;gap:7px;font-size:13px;color:var(--dim);font-weight:600}
.type .fam svg{width:18px;height:18px;flex:none;color:var(--c)}
.type p{margin:0;max-width:none}
.type .ok{color:var(--dim);font-size:14px}
.type .ok b{color:var(--ink);font-weight:600}
.type ul,.type ol{margin:0;font-size:14.5px;color:var(--ink)}
.type .meta{display:flex;flex-wrap:wrap;gap:6px;margin-top:auto;padding-top:4px}
.pill{display:inline-block;font-size:13px;padding:2px 9px;border-radius:999px;background:rgba(255,255,255,.07);color:var(--ink)}
.pill.ready{background:rgba(111,213,138,.16);color:var(--green);font-weight:700}
.pill.build{background:rgba(242,195,107,.14);color:var(--gold);font-weight:700}
.build-note{font-size:13.5px;color:var(--dim)}
.sub{font-size:13px;color:var(--dim);font-weight:600;text-transform:uppercase;letter-spacing:.06em;margin:2px 0 0}
.rules{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,340px),1fr));gap:10px;padding:0;list-style:none;margin:0}
.rules li{background:var(--panel);border-radius:12px;padding:12px 14px;margin:0;border-left:3px solid var(--cyan)}
.reg h3{margin-bottom:4px}
.reg .mec{color:var(--dim);font-size:14px;margin-bottom:8px}
.reg .row{display:flex;flex-wrap:wrap;gap:5px;align-items:baseline;margin-top:6px}
.reg .row>span:first-child{font-size:13px;color:var(--dim);font-weight:600;min-width:74px}
.pill.only{background:rgba(57,240,216,.14);color:var(--cyan);font-weight:700}
.tablewrap{overflow-x:auto}
table{border-collapse:collapse;width:100%;font-size:15px}
th,td{text-align:left;padding:8px 10px;border-bottom:1px solid var(--line);vertical-align:top}
th{color:var(--dim);font-weight:600;font-size:14px}
td.n{font-variant-numeric:tabular-nums;white-space:nowrap}
.dec{display:grid;gap:10px}
.dec .card b{display:block;margin-bottom:4px}
.dec .card span{color:var(--dim)}
.dec .card em{font-style:normal;color:var(--gold);font-weight:700}
footer{color:var(--dim);font-size:14px}
@media (prefers-reduced-motion:reduce){*{scroll-behavior:auto!important;transition:none!important}}
</style>

<nav class="top" aria-label="Sections"><div class="in scroll">
<a href="#aujourdhui">Aujourd'hui</a><a href="#catalogue">Le catalogue</a><a href="#regles">Contre la répétition</a><a href="#regions">Par région</a><a href="#compte">Le compte</a><a href="#ordre">Ordre de construction</a><a href="#decisions">Décisions</a>
</div></nav>

<header class="band"><div class="in">
<h1>Les salles de l'Outremonde</h1>
<p class="lead">Un type de salle est une <b>chose à faire</b>, pas un décor. Le décor et les créatures viennent de la région ; le type dit ce qu'on y fait.</p>
<blockquote>« il faut faire des variations de choses à faire dans les salles sinon ça va être une répétition de 2000 fois les mêmes choses »</blockquote>
<div class="figs" id="figs"></div>
<p id="verdict" style="margin-top:16px"></p>
</div></header>

<section class="band alt" id="aujourdhui"><div class="in">
<h2>Jusqu'à la 2.199.0 : cinq modèles, qui se ressemblent</h2>
<p>Le monde des versions 2.191.0 à 2.199.0 (__LIVREES__ salles, le Seuil et les Racines suspendues) tirait ses salles ordinaires de cinq modèles. Dans les cinq, on faisait la même chose : grimper de branche en branche, ramasser des éclats, croiser une ou deux créatures. C'est le défaut que ce catalogue corrige : depuis la 2.200.0, 135 des 242 salles sont bâties par 20 de ses types.</p>
<div class="two">
<div class="card"><p class="sub">Les cinq modèles de salle ordinaire</p>
<ul><li><b>Sous-bois</b> : des branches en étages, des éclats dessus.</li><li><b>Racines</b> : des masses de racines qui pendent, des éclats dessous.</li><li><b>Épines</b> : des buttes et des bandes d'épines entre elles.</li><li><b>Champignons</b> : des chapeaux qui font rebondir vers le haut.</li><li><b>Lianes</b> : deux branches mobiles qui traversent la salle.</li></ul></div>
<div class="card"><p class="sub">Les quatre salles spéciales</p>
<ul><li><b>Le Seuil</b> : le point de départ, avec l'Épicerie.</li><li><b>Salle cachée</b> : une chambre creusée derrière un mur.</li><li><b>Sanctuaire</b> : une tablette de pouvoir (Dash, Triple saut).</li><li><b>Antre</b> : le combat contre la gardienne.</li></ul></div>
</div>
</div></section>

<section class="band" id="catalogue"><div class="in">
<h2>Le catalogue</h2>
<p id="catlead"></p>
<div class="two" id="fams"></div>
<div class="tools" role="group" aria-label="Filtres du catalogue">
<span id="fambtns" style="display:contents"></span>
<button type="button" id="readybtn" aria-pressed="false">Faisables aujourd'hui</button>
<label for="regsel">Région <select id="regsel"><option value="">Toutes</option></select></label>
</div>
<p class="count" id="count" aria-live="polite"></p>
<div class="grid" id="types"></div>
</div></section>

<section class="band alt" id="regles"><div class="in">
<h2>Les règles contre la répétition</h2>
<p>Le générateur du monde les vérifie à chaque construction : un monde qui en enfreint une n'est pas livré.</p>
<ul class="rules" id="rules"></ul>
</div></section>

<section class="band" id="regions"><div class="in">
<h2>Région par région</h2>
<p>Chaque région décline les mêmes types avec ses propres mécaniques, et garde quelques types qu'on ne voit presque nulle part ailleurs.</p>
<div class="grid" id="regs"></div>
</div></section>

<section class="band alt" id="compte"><div class="in">
<h2>Le compte honnête</h2>
<div class="figs" id="cfigs"></div>
<p id="cexp" style="margin-top:16px"></p>
</div></section>

<section class="band" id="ordre"><div class="in">
<h2>Ordre de construction</h2>
<div class="two">
<div class="card"><p class="sub">Tout de suite, au moins pour les premières variantes</p><div id="now" style="margin-top:8px"></div></div>
<div class="card"><p class="sub">Avec les étapes suivantes (formes, base, compagnons)</p><div id="later" style="margin-top:8px"></div></div>
</div>
<h3 style="margin:22px 0 8px">Ce qu'il faut ajouter au moteur, du plus rentable au moins rentable</h3>
<div class="tablewrap"><table><thead><tr><th>Ajout</th><th>Taille</th><th>Types débloqués</th></tr></thead><tbody id="adds"></tbody></table></div>
</div></section>

<section class="band alt" id="decisions"><div class="in">
<h2>Décisions</h2>
<p id="declead"></p>
<div class="dec" id="decs"></div>
<footer><p style="margin-top:22px">Document de conception : rien de ce catalogue n'est encore dans le jeu, sauf les cinq modèles et les quatre salles spéciales du haut de la page.</p></footer>
</div></section>

<script type="application/json" id="data">__DATA__</script>
<script>
const D = JSON.parse(document.getElementById('data').textContent);
const $ = id => document.getElementById(id);
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };
const byId = Object.fromEntries(D.types.map(t => [t.id, t]));
const famColor = Object.fromEntries(D.familles.map(f => [f.nom, f.couleur]));
const name = id => byId[id] ? byId[id].nom : id;

// One pictogram per family, found by a word of its name; a plain room otherwise.
const ICONS = [
  [/parcours|mouvement/i, '<path d="M3 19l6-7 4 3 7-9"/><path d="M15 6h5v5"/>'],
  [/combat|cr[eé]ature/i, '<path d="M5 4l12 12M19 4L7 16"/><path d="M4 17l3 3M20 17l-3 3M14 18l4-4M10 18l-4-4"/>'],
  [/[eé]nigme|cl[eé]/i, '<circle cx="8" cy="8" r="4"/><path d="M11 11l9 9M16 16l2-2M19 19l2-2"/>'],
  [/secret|cach/i, '<path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/>'],
  [/repos|explor|refuge/i, '<circle cx="12" cy="12" r="9"/><path d="M15.5 8.5l-2 5-5 2 2-5z"/>'],
  [/d[eé]fi|[eé]preuve/i, '<circle cx="12" cy="15" r="5"/><path d="M8 3l4 7 4-7"/>'],
  [/unique|rep[eè]re|sp[eé]cial/i, '<path d="M12 3l2.7 5.6 6.1.8-4.5 4.3 1.1 6.1L12 16.9 6.6 19.8l1.1-6.1L3.2 9.4l6.1-.8z"/>'],
];
const icon = fam => {
  const hit = ICONS.find(([re]) => re.test(fam));
  const body = hit ? hit[1] : '<rect x="4" y="5" width="16" height="15" rx="1"/><path d="M10 20v-5h4v5"/>';
  return '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' + body + '</svg>';
};

// Figures of the header.
const ready = D.types.filter(t => t.pret).length;
[[D.types.length, 'types de salles'], [D.familles.length, 'familles'], [ready, "faisables aujourd'hui, au moins pour leurs premières variantes"], [D.regles.length, 'règles contre la répétition']]
  .forEach(([n, label]) => { const f = el('div', 'fig'); f.append(el('b', '', String(n)), el('span', '', label)); $('figs').append(f); });
{ const v = $('verdict'), fr0 = n => Number(n).toLocaleString('fr-FR'), l = el('a', '', 'Voir le compte'); l.href = '#compte'; l.style.color = 'var(--gold)';
  v.append(el('b', '', 'Ce qui est décidé : '), document.createTextNode('environ ' + fr0(D.compte.salles_conseillees) + ' salles, au lieu des ' + fr0(D.compte.salles_maquette) + ' de la maquette, en visant ' + fr0(D.compte.heures) + ' heures pour qui veut tout voir. Ces heures sont une estimation, pas une mesure. '), l, document.createTextNode('.')); }
const lone = D.types.filter(t => t.regions.length === 1).length;
$('catlead').textContent = D.types.length + ' types, rangés en ' + D.familles.length + ' familles. Chaque type a ' + D.types[0].variantes.length + ' variantes, qui changent vraiment ce qu\'on fait. ' + (D.types.length - lone) + ' types se déclinent dans plusieurs régions' + (lone ? ', ' + lone + ' n\'appartiennent qu\'à une seule.' : '.');

// Families.
D.familles.forEach(f => {
  const c = el('div', 'card fam'); c.style.setProperty('--c', f.couleur);
  const n = D.types.filter(t => t.famille === f.nom).length;
  c.append(el('h3', '', f.nom + ' · ' + n), el('p', '', f.accroche || ''));
  c.lastChild.style.margin = '6px 0 0'; c.lastChild.style.color = 'var(--dim)';
  $('fams').append(c);
});

// Filters.
let fam = '', onlyReady = false, region = '';
const all = el('button', '', 'Toutes'); all.type = 'button'; all.dataset.fam = '';
$('fambtns').append(all);
D.familles.forEach(f => { const b = el('button', '', f.nom); b.type = 'button'; b.dataset.fam = f.nom; $('fambtns').append(b); });
[...new Set(D.types.flatMap(t => t.regions || []))].sort((a, b) => a.localeCompare(b, 'fr')).forEach(r => { const o = el('option', '', r); o.value = r; $('regsel').append(o); });

function draw() {
  $('fambtns').querySelectorAll('button').forEach(b => b.setAttribute('aria-pressed', String(b.dataset.fam === fam)));
  $('readybtn').setAttribute('aria-pressed', String(onlyReady));
  const list = D.types.filter(t => (!fam || t.famille === fam) && (!onlyReady || t.pret) && (!region || (t.regions || []).includes(region)));
  $('count').textContent = list.length + (list.length > 1 ? ' types affichés' : ' type affiché') + ' sur ' + D.types.length;
  const box = $('types'); box.textContent = '';
  list.forEach(t => {
    const c = el('article', 'card fam type'); c.style.setProperty('--c', famColor[t.famille] || 'var(--line)');
    const f = el('span', 'fam'); f.innerHTML = icon(t.famille); f.append(document.createTextNode(t.famille));
    const ok = el('p', 'ok'); ok.append(el('b', '', 'Réussie quand : '), document.createTextNode(t.reussite));
    const vars = el('ol'); (t.variantes || []).forEach(v => vars.append(el('li', '', v)));
    const meta = el('div', 'meta');
    meta.append(el('span', 'pill ' + (t.pret ? 'ready' : 'build'), t.pret ? "Faisable aujourd'hui" : 'À construire'));
    meta.append(el('span', 'pill', '≈ ' + t.duree_min + ' min'), el('span', 'pill', t.frequence));
    c.append(f, el('h3', '', t.nom), el('p', '', t.fait), ok, el('p', 'sub', 'Variantes'), vars);
    if (t.recompense) { const r = el('p', 'ok'); r.append(el('b', '', 'Récompense : '), document.createTextNode(t.recompense)); c.append(r); }
    // A ready type says so too when its note gives a size: some of its variants still wait for an addition.
    if (t.a_construire && (!t.pret || /(^|[^a-zà-ÿ])(petit|moyen|gros)([^a-zà-ÿ]|$)/i.test(t.a_construire)))
      c.append(el('p', 'build-note', (t.pret ? 'À ajouter pour certaines variantes : ' : 'Il manque : ') + t.a_construire));
    c.append(meta);
    box.append(c);
  });
}
$('fambtns').addEventListener('click', e => { const b = e.target.closest('button'); if (b) { fam = b.dataset.fam; draw(); } });
$('readybtn').addEventListener('click', () => { onlyReady = !onlyReady; draw(); });
$('regsel').addEventListener('change', e => { region = e.target.value; draw(); });
draw();

// Rules.
D.regles.forEach(r => $('rules').append(el('li', '', r)));

// Regions.
D.regions.forEach(r => {
  const c = el('div', 'card reg');
  c.append(el('h3', '', r.nom), el('div', 'mec', (r.mecaniques || []).join(' · ')));
  [['Courants', r.types_courants, 'pill'], ['Rares', r.types_rares, 'pill'], ['Presque à elle', r.exclusifs, 'pill only']].forEach(([label, list, cls]) => {
    if (!list || !list.length) return;
    const row = el('div', 'row'); row.append(el('span', '', label));
    list.forEach(id => row.append(el('span', cls, name(id))));
    c.append(row);
  });
  $('regs').append(c);
});

// The count.
const fr = n => Number(n).toLocaleString('fr-FR');
[[fr(D.compte.salles_maquette), 'salles prévues par la maquette'], [fr(D.compte.salles_conseillees), 'salles conseillées'], [fr(D.compte.heures), 'heures de jeu visées (estimation, non mesurée)']]
  .forEach(([n, label]) => { const f = el('div', 'fig'); f.append(el('b', '', n), el('span', '', label)); $('cfigs').append(f); });
$('cexp').textContent = D.compte.explication || '';

// Build order.
const pills = (box, list) => (list || []).forEach(id => { box.append(el('span', 'pill', name(id)), document.createTextNode(' ')); });
pills($('now'), D.ordre.maintenant); pills($('later'), D.ordre.plus_tard);
(D.ordre.ajouts_moteur || []).forEach(a => {
  const tr = el('tr'); const td = el('td');
  (a.debloque || []).forEach(id => { td.append(el('span', 'pill', name(id)), document.createTextNode(' ')); });
  tr.append(el('td', '', a.quoi), el('td', 'n', a.taille), td); $('adds').append(tr);
});

// Decisions.
const decided = D.decisions.filter(d => d.defaut.startsWith('Décidé : ')).length;
$('declead').textContent = (decided > 1 ? decided + ' sont décidées' : decided + ' est décidée') + '. Les ' + (D.decisions.length - decided) + ' autres restent ouvertes : sans réponse de ta part, c\'est ce qui est retenu par défaut qui est construit.';
D.decisions.forEach(d => {
  const c = el('div', 'card'); const s = el('span'); const text = d.defaut.replace(/^(Décidé|Retenu) : /, '');
  s.append(el('em', '', d.defaut.startsWith('Décidé : ') ? 'Décidé : ' : 'Retenu par défaut : '), document.createTextNode(text));
  c.append(el('b', '', d.question), s); $('decs').append(c);
});
</script>
"""

open(dst, "w", encoding="utf-8").write(PAGE.replace("__LIVREES__", str(delivered)).replace("__DATA__", blob))
print("écrit :", dst, len(PAGE) + len(blob), "octets ;", len(data["types"]), "types,", sum(1 for t in data["types"] if t["pret"]), "prêts")
