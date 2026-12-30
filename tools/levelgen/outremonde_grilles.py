"""Grand monde, 800 salles par région (docs/OUTREMONDE_GRAND_MONDE.md § 7) : la grille d'une bande neuve, tirée d'une graine.

Une bande, ce sont des rangs de la grille du monde (23 colonnes, les lettres de GRID) qu'une région reçoit en plus des
siens : sous sa grille (les Lacs, les régions fermées : elle grandit sur place) ou plus bas dans le monde (une « suite »,
pour une région coincée entre deux régions livrées, reliée par une couture lointaine). Ce module ne bâtit rien : il dit
quelles cases sont des salles, lesquelles vont ensemble (une lettre minuscule pour une salle de deux à quatre cases, en
rectangle), et pour les régions qui lisent un PLAN par case (la Forge, la Cité), la lettre de chaque salle.

La bande est tirée par morceaux de `rangs_fichier` rangs : un fichier du monde par morceau, et une salle ne passe jamais
d'un morceau à l'autre (outremonde.py coupe les fichiers entre deux morceaux). Toute case de la bande touche, de proche en
proche, le rang `dessus` (le dernier rang au-dessus d'elle : par là, la bande s'accroche au monde) ; une case qu'on
n'atteint pas redevient de la roche. Rien d'autre du monde ne compte : la même graine donne la même bande.
"""
import random

LARGEUR = 23
# The letters of the groups: any lowercase one (outremonde.named). Two groups side by side never share one.
MINUSCULES = "abcdefghijklmnopqrstuvwxyz"
# A group's shape (columns, rows), by weight: two cells side by side most often, as in the Racines.
FORMES = [((2, 1), 6), ((1, 2), 4), ((2, 2), 3), ((3, 1), 2), ((1, 3), 1), ((4, 1), 1)]


def _forme(rng):
    total = sum(p for _, p in FORMES)
    t = rng.uniform(0, total)
    for f, p in FORMES:
        t -= p
        if t <= 0:
            return f
    return FORMES[0][0]


def _morceau(rng, rangs, bords, plein, groupes, haut):
    """One piece: a list of rows (lists of characters). `haut`: the row over it (a group never takes a letter of a cell
    touching it there: outremonde.named would join them)."""
    g = [["." for _ in range(LARGEUR)] for _ in range(rangs)]
    for y in range(rangs):
        for x in range(bords, LARGEUR - bords):
            if rng.random() < plein:
                g[y][x] = "R"
    # Groups: rectangles of R turned into one letter, never two with the same letter side by side.
    cases = [(x, y) for y in range(rangs) for x in range(LARGEUR) if g[y][x] == "R"]
    rng.shuffle(cases)
    for x, y in cases:
        if g[y][x] != "R" or rng.random() >= groupes:
            continue
        w, h = _forme(rng)
        if x + w > LARGEUR or y + h > rangs or any(g[y + j][x + i] != "R" for j in range(h) for i in range(w)):
            continue
        autour = {g[j][i] for i in range(x - 1, x + w + 1) for j in range(y - 1, y + h + 1)
                  if 0 <= i < LARGEUR and 0 <= j < rangs and not (x <= i < x + w and y <= j < y + h)}
        if y == 0 and haut:
            autour |= {haut[i] for i in range(x, x + w)}
        lettre = rng.choice([c for c in MINUSCULES if c not in autour])
        for j in range(h):
            for i in range(w):
                g[y + j][x + i] = lettre
    return g


def salles(rows):
    """The rooms of rows of the grid: a list of lists of cells (x, y), in reading order of their first cell."""
    vu, out = set(), []
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c == "." or (x, y) in vu:
                continue
            cells, todo = [], [(x, y)]
            while todo:
                i, j = todo.pop()
                if (i, j) in vu:
                    continue
                vu.add((i, j))
                cells.append((i, j))
                if c.islower():
                    todo += [(a, b) for a, b in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1))
                             if 0 <= b < len(rows) and 0 <= a < len(rows[b]) and rows[b][a] == c]
            out.append(sorted(cells))
    return out


def compter(rows):
    return len(salles(rows))


def _seule_entree(g, dessus):
    """A piece that starts a file of its own: its rooms are reached from the file above by one couture only, so they keep
    together inside the piece. Keeps the largest group of cells side by side that touches the row above; the others become
    rock. Returns how many are kept."""
    rangs, vu, parts = len(g), set(), []
    for y0 in range(rangs):
        for x0 in range(LARGEUR):
            if g[y0][x0] == "." or (x0, y0) in vu:
                continue
            part, todo = set(), [(x0, y0)]
            while todo:
                x, y = todo.pop()
                if (x, y) in part:
                    continue
                part.add((x, y))
                todo += [(i, j) for i, j in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1))
                         if 0 <= i < LARGEUR and 0 <= j < rangs and g[j][i] != "." and (i, j) not in part]
            vu |= part
            if any(y == 0 and (dessus is None or dessus[x] != ".") for x, y in part):
                parts.append(part)
    garde = max(parts, key=len) if parts else set()
    for y in range(rangs):
        for x in range(LARGEUR):
            if (x, y) not in garde:
                g[y][x] = "."
    return len(garde)


def _atteint(g, dessus):
    """Keeps the cells reached from the row above (`dessus`: its row, a string; None: from the first row of g) through
    cells side by side; the others become rock (a group is reached whole). Returns how many are kept."""
    rangs = len(g)
    vu = set()
    todo = [(x, 0) for x in range(LARGEUR) if g[0][x] != "." and (dessus is None or dessus[x] != ".")]
    while todo:
        x, y = todo.pop()
        if (x, y) in vu:
            continue
        vu.add((x, y))
        for i, j in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if 0 <= i < LARGEUR and 0 <= j < rangs and g[j][i] != "." and (i, j) not in vu:
                todo.append((i, j))
    for y in range(rangs):
        for x in range(LARGEUR):
            if (x, y) not in vu:
                g[y][x] = "."
    return len(vu)


def bande(graine, voulues, dessus, rangs_fichier=24, bords=2, plein=0.86, groupes=0.3, plan=None, meme_fichier=True):
    """The rows of a new band of about `voulues` rooms, hung under the row `dessus` (a string of the grid; None for a
    band whose first row is reached by a couture). The first piece is in the file above (`meme_fichier`), each other one
    in its own file. Returns (rows, cuts, plan): the rows (strings), the rows (from the
    band's first) where a new file starts (between two pieces), and with `plan` (letters to draw from: the region's
    crossings) the rows of its PLAN (one letter per room, on all its cells; "." elsewhere)."""
    rng = random.Random("outremonde grilles %s" % graine)
    rows, coupes, compte = [], [], 0
    haut = dessus
    while compte < voulues:
        reste = voulues - compte
        for essai in range(20):  # a piece reached from above by at least a row of cells
            g = _morceau(rng, rangs_fichier, bords, plein, groupes, haut)
            if (_seule_entree if rows or not meme_fichier else _atteint)(g, haut) >= LARGEUR:
                break
        n = compter(["".join(r) for r in g])
        if n > reste:  # the last piece: cut once the count is reached (whole rows, no group cut)
            for k in range(1, len(g) + 1):
                if k < len(g) and any(g[k - 1][x].islower() and g[k][x] == g[k - 1][x] for x in range(LARGEUR)):
                    continue
                part = [r[:] for r in g[:k]]
                (_seule_entree if rows or not meme_fichier else _atteint)(part, haut)  # cut short: still held together
                m = compter(["".join(r) for r in part])
                if m >= reste:
                    g, n = part, m
                    break
        if rows:
            coupes.append(len(rows))
        rows += ["".join(r) for r in g]
        compte += n
        haut = rows[-1]
    out_plan = None
    if plan:
        prng = random.Random("outremonde grilles plan %s" % graine)
        grille = [list("." * LARGEUR) for _ in rows]
        for cells in salles(rows):
            c = prng.choice(plan)
            for x, y in cells:
                grille[y][x] = c
        out_plan = ["".join(r) for r in grille]
    return rows, coupes, out_plan
