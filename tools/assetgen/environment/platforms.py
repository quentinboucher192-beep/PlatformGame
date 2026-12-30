"""One-way platforms atlas (ASSET_SPEC section 7): textures/tiles/platforms.png 48x272 (16 pixels a style).

Rows: 0 ruin_bridge, 1 tech_ledge, 2 root_branch (Sylvanox), 3 basalt_ledge, 4 chain_grate
(Pyralis), 5 ice_ledge, 6 snow_bridge (Glacior), 7 sanctum_ledge (Aethra, 2.19), then L'Outremonde's, each drawn by its region's own script: 8 conduit_pipe
(outremonde_conduits.py), 9 sand_shelf (outremonde_sables.py), 10 forge_grate (outremonde_forge.py), 11 cloud_puff (outremonde_nuages.py), 12 calcite_ledge (outremonde_lacs.py), 13 braid_ledge (outremonde_coeur.py), 14 wreck_spar (outremonde_ciel.py),
15 crystal_ledge (outremonde_cristal.py), 16 gear_catwalk (outremonde_cite.py), 17 garden_trellis (outremonde_jardins.py), 18 moon_shard (outremonde_archipel.py), 19 silk_beam (outremonde_galeries.py). A new style goes
LAST: the rows are numbers the game and the x4 sheet know. Columns: left cap, middle (tileable), right cap.
The walkable top is on the first 2 pixel rows of each cell.

Each style is painted into a long strip (cap + 3 periodic middles + cap) so the outline pass
sees real neighbours; cells are then cut from it. The middle texture is 16-periodic, so the
middle cell tiles with itself and with both caps.
"""
from helpers import P, col, new, outline, put, save_png, save_json
import outremonde_archipel
import outremonde_ciel
import outremonde_coeur
import outremonde_cite
import outremonde_conduits
import outremonde_forge
import outremonde_lacs
import outremonde_jardins
import outremonde_nuages
import outremonde_cristal
import outremonde_galeries
import outremonde_sables

TS = 16
SW = TS * 5           # strip width: L | M | M | M | R
O = P.OUTLINE
ST = ["#1d2b3a", "#2a3e4f", "#3b5466", "#577286", "#7d97a8"]
MT = ["#0e131d", "#1a2230", "#2c3846", "#45556a", "#66798f", "#9fb3c8"]
BK = ["#120c18", "#221827", "#362538", "#4d3549", "#6d4d62", "#906f82"]
MOSS = ["#0f3b3a", "#135c50", "#1f8a6a", "#35b583"]
CY = ["#1fb8b0", "#39f0d8", "#8ffff0", "#e6fffb"]
AM = ["#c8741f", "#ffb347", "#ffd98a"]


def end_dist(x):
    """Distance from the strip's outer ends (cap side)."""
    return min(x, SW - 1 - x)


# ---------------------------------------------------------------------------
def ruin_bridge():
    s = new(SW, TS)
    for x in range(SW):
        m = x % TS
        e = end_dist(x)
        left_end = x < TS
        # slab: rows 0-6, rounded/chipped ends
        top = 0
        bot = 6 if e > 1 else 5
        if e == 0:
            continue
        for y in range(top, bot + 1):
            if y == 0:
                c = ST[4]
                if m in (3, 4, 11):
                    c = MOSS[3]
                if m == 4:
                    c = CY[1]
            elif y == 1:
                c = ST[3] if m not in (3, 4, 10, 11, 12) else MOSS[2]
            elif y == 6:
                c = ST[0]
            elif y >= 4:
                c = ST[1]
            else:
                c = ST[2]
            if m == 7 and 1 <= y <= 5:
                c = ST[0]
            elif m == 8 and 2 <= y <= 5:
                c = ST[3]
            if y == 2 and m in (3, 10, 11):
                c = MOSS[1]
            if e == 1:
                c = ST[3] if (left_end and y < 4) else (ST[1] if y < 5 else ST[0])
            s[y, x] = col(c)
        # moss drip from the moss patches
        if m in (10, 11) and e > 2:
            s[3, x] = col(MOSS[1])
        if m == 11 and e > 2:
            s[4, x] = col(MOSS[0])
        # under-truss rows 8-11 (iron), not under the very ends
        if e >= 3:
            s[7, x] = col(MT[1])
            s[8, x] = col(MT[4])
            s[11, x] = col(MT[2])
            k = m % 8
            if k == 0:
                s[9, x] = col(MT[3])
                s[10, x] = col(MT[2])
            elif k in (1, 7):
                s[9, x] = col(MT[3])
            elif k in (2, 3, 5, 6):
                s[10, x] = col(MT[2])
            if m == 4:
                s[8, x] = col(MT[5])   # rivet glint
        elif e == 2:
            # bracket end plates of the truss
            for y in range(7, 12):
                s[y, x] = col(MT[3] if y < 10 else MT[2])
    # hanging vines (periodic, in the middle only and partially on caps)
    # (x in period, length, glowing pod at the end)
    vines = [(2, 7, False), (12, 5, True)]
    leaf_l = {1: MOSS[3], 4: MOSS[2]}
    leaf_r = {2: MOSS[2], 5: MOSS[3]}
    for x in range(SW):
        m = x % TS
        if end_dist(x) < 3:
            continue
        for vx, ln, pod in vines:
            if m != vx:
                continue
            for i in range(ln):
                y = 7 + i
                xx = x + (1 if 3 <= i <= 4 else 0)
                s[y, xx] = col(MOSS[1] if i % 2 else MOSS[2])
                if i in leaf_l:
                    s[y, xx - 1] = col(leaf_l[i])
                if i in leaf_r and i < ln - 1:
                    s[y, xx + 1] = col(leaf_r[i])
            if pod:
                y = 7 + ln
                s[y, x] = col(CY[1])
                s[y, x + 1] = col(CY[0])
                s[y + 1, x] = col(CY[0])
                s[y - 1, x + 1] = col(CY[2])
    outline(s, O)
    return s




def tech_ledge():
    s = new(SW, TS)
    for x in range(SW):
        m = x % TS
        e = end_dist(x)
        if e == 0:
            continue
        rows = {0: MT[5], 1: MT[4], 2: MT[1], 3: None, 4: MT[3], 5: MT[2]}
        bottom = 5 if e > 2 else (4 if e == 2 else 3)
        for y in range(0, bottom + 1):
            c = rows[y]
            if y == 3:
                c = MT[0]
                if 2 <= m <= 5 or 10 <= m <= 13:
                    c = AM[2] if m in (3, 4, 11, 12) else AM[1]
            if e == 1:
                c = MT[4] if y < 2 else (AM[1] if y == 3 else MT[2])
            s[y, x] = col(c)
        if m == 8 and e >= 3:
            s[2, x] = col(MT[3])
        # hanging sensor pods under the middle
        if e >= 4 and m in (7, 8):
            s[6, x] = col(MT[2])
            s[7, x] = col(MT[3] if m == 7 else MT[2])
            s[8, x] = col(AM[1] if m == 7 else AM[0])
    outline(s, O)
    # amber cap beacons (lit side, no outline needed)
    for x in (1, SW - 2):
        put(s, x, 3, AM[2])
    return s


def root_branch():
    s = new(SW, TS)
    for x in range(SW):
        m = x % TS
        e = end_dist(x)
        if e == 0:
            continue
        # tapering thickness at the caps (top stays flat: walkable)
        th = 8 if e >= 10 else max(3, 3 + (e * 5) // 10)
        for y in range(th):
            frac = y / max(1, th - 1)
            if y == 0:
                c = MOSS[3] if (m <= 5 or 9 <= m <= 12) else BK[5]
                if m == 2 or m == 11:
                    c = CY[1]
            elif y == 1:
                c = MOSS[2] if (m <= 4 or 10 <= m <= 12) else BK[5]
            elif frac < 0.45:
                c = BK[4]
            elif frac < 0.75:
                c = BK[3]
            else:
                c = BK[2]
            # grain dashes
            if y == 3 and m in (6, 7, 8, 14):
                c = BK[3]
            if y == 5 and th >= 8 and m in (0, 1, 9, 10, 11):
                c = BK[2]
            # cyan vein
            if th >= 8 and y == 4 and 4 <= m <= 9:
                c = CY[1] if m in (6, 7) else CY[0]
            if y == 2 and m in (1, 2, 11):
                c = MOSS[1]
            s[y, x] = col(c)
    # leaves and a glowing bud hanging under the middle
    for x in range(SW):
        m = x % TS
        if end_dist(x) < 6:
            continue
        if m == 3:
            for i, c in enumerate([MOSS[2], MOSS[1], MOSS[2], MOSS[1]]):
                s[8 + i, x] = col(c)
            s[9, x - 1] = col(MOSS[3])
            s[10, x + 1] = col(MOSS[2])
        if m == 12:
            s[8, x] = col(BK[3])
            s[9, x] = col(BK[3])
            s[10, x] = col(CY[0])
            s[11, x] = col(CY[1])
            s[11, x + 1] = col(CY[2])
            s[12, x] = col(CY[0])
    outline(s, O)
    return s


# ---------------------------------------------------------------------------
# Pyralis / Glacior styles (rows 3-6)
# ---------------------------------------------------------------------------
BS = ["#0e0809", "#1a1012", "#271a1b", "#372526", "#4b3432", "#674842"]      # basalt
ASH = ["#3a2c2c", "#5a4846", "#7e6a64", "#a8938a", "#cbb8ac"]
LAVA = ["#b3201a", "#ff4d1e", "#ff8a3d", "#ffc56b", "#fff1c2"]
FI = ["#0c0a0c", "#181417", "#262024", "#383034", "#51464a", "#726468", "#9a8a8c"]  # forge iron
RUST = ["#6e3b2a", "#a0583a", "#d08a5a"]
OP = "#0d0607"
IC = ["#0c1d3c", "#163463", "#1f4f8f", "#2f6fb3", "#4d96e0", "#8fd2ff", "#c8ecff", "#eefaff"]
SN = ["#7d93b5", "#9fb4d2", "#c9d8ea", "#dfe9f5", "#ffffff"]
WD = ["#1a1418", "#2e2228", "#46343a", "#5e4a4c", "#7a6464"]                  # frozen wood
ROPE = ["#4a3e34", "#7a6a52", "#a8956e"]
OG = "#0a1428"


def basalt_ledge():
    s = new(SW, TS)
    # bottom profile (periodic in the middle, tapering at the caps)
    bot_m = [7, 8, 9, 8, 7, 7, 6, 7, 8, 10, 11, 9, 8, 7, 7, 6]
    for x in range(SW):
        m = x % TS
        e = end_dist(x)
        if e == 0:
            continue
        bot = bot_m[m] if e >= 4 else min(bot_m[m], 3 + e)
        for y in range(0, bot + 1):
            if y == 0:
                c = ASH[4] if m in (2, 9, 13) else ASH[3]
            elif y == 1:
                c = ASH[2] if m % 3 else ASH[3]
            elif y == 2:
                c = ASH[1] if m % 2 else ASH[0]
            else:
                # rock with a lit band and shading towards the bottom
                c = BS[4] if y == 3 else (BS[3] if y < bot - 1 else BS[2])
                if m in (4, 11) and y >= 3:
                    c = BS[1]                      # vertical joints
                if m in (5, 12) and y == 4:
                    c = BS[5]
            if e == 1:
                c = ASH[3] if y == 0 else (ASH[1] if y < 3 else BS[2])
            s[y, x] = col(c)
        # glowing lava seam along the joint + a drip under the slab
        if e >= 4 and m == 11:
            s[5, x] = col(LAVA[1])
            s[6, x] = col(LAVA[0])
            s[4, x] = col("#5a1410")
        if e >= 4 and m == 4:
            s[6, x] = col("#5a1410")
        if e >= 4 and m == 10:
            s[bot_m[m] - 1, x] = col(LAVA[0])
            s[bot_m[m], x] = col(LAVA[1])
    outline(s, OP)
    # molten drop falling from the drip tip (lit side, no outline)
    for x in range(SW):
        if end_dist(x) >= 4 and x % TS == 10:
            put(s, x, bot_m[10] + 2, LAVA[2])
            put(s, x, bot_m[10] + 3, LAVA[3])
    return s


def chain_grate():
    s = new(SW, TS)
    for x in range(SW):
        m = x % TS
        e = end_dist(x)
        if e == 0:
            continue
        # top rail rows 0-1, grate rows 2-5, bottom rail row 6
        for y in range(0, 7):
            if y == 0:
                c = FI[6] if m % 8 not in (0,) else RUST[2]
            elif y == 1:
                c = FI[4]
            elif y == 6:
                c = FI[2]
            else:
                k = (m + y) % 4
                k2 = (m - y) % 4
                if k == 0 or k2 == 0:
                    c = FI[3] if y < 4 else FI[2]      # cross-hatched bars
                else:
                    c = None                           # see-through hole
            if e <= 2:
                c = FI[4] if y < 2 else FI[3] if y < 5 else FI[2]
            if c is not None:
                s[y, x] = col(c)
        # hot rivets on the top rail
        if m in (4, 12) and e >= 3:
            s[1, x] = col(LAVA[2])
    # glowing embers caught in the grate holes
    for x in range(SW):
        m = x % TS
        if end_dist(x) >= 3 and m in (6, 14):
            s[4, x] = col(LAVA[0])
            if m == 6:
                s[3, x] = col(LAVA[1])
    # chains hanging from under the caps and the middle
    def chain(x, y0, n):
        for i in range(n):
            y = y0 + i
            if i % 3 == 0:
                put(s, x, y, FI[5])
                put(s, x + 1, y, FI[3])
            elif i % 3 == 1:
                put(s, x, y, FI[4])
            else:
                put(s, x + 1, y, FI[4])
    chain(3, 7, 7)
    chain(SW - 5, 7, 7)
    for x in range(SW):
        if end_dist(x) >= 6 and x % TS == 8:
            # sagging chain loop between the cells (periodic)
            for (dx, dy) in [(0, 7), (1, 8), (2, 9), (3, 9), (4, 9), (5, 8), (6, 7)]:
                put(s, x + dx, dy, FI[4] if dx % 2 else FI[5])
    outline(s, OP)
    return s


def ice_ledge():
    s = new(SW, TS)
    icicles = {1: 3, 3: 5, 6: 2, 8: 6, 11: 3, 13: 4}       # x in period -> length below row 6
    for x in range(SW):
        m = x % TS
        e = end_dist(x)
        if e == 0:
            continue
        bot = 6 if e >= 3 else 4 + e // 2
        for y in range(0, bot + 1):
            if y == 0:
                c = SN[4] if m % 5 in (1, 2) else IC[7]
            elif y == 1:
                c = SN[2] if m % 3 else IC[6]
            elif y == bot:
                c = IC[2]
            else:
                c = IC[4] if y == 2 else IC[3]
                if (m + 2 * y) % 11 == 0:
                    c = IC[6]                              # glint streak
                elif (m - y) % 13 == 0:
                    c = IC[5]
            if e == 1:
                c = IC[7] if y < 2 else IC[4]
            s[y, x] = col(c)
        if e >= 3 and m in icicles:
            n = icicles[m]
            for i in range(n):
                y = bot + 1 + i
                c = IC[5] if i < n - 1 else IC[7]
                put(s, x, y, c)
                if i == 0:
                    put(s, x + 1, y, IC[3])
    outline(s, OG)
    return s


def snow_bridge():
    s = new(SW, TS)
    for x in range(SW):
        m = x % TS
        e = end_dist(x)
        if e == 0:
            continue
        for y in range(0, 7):
            if y == 0:
                c = SN[4]
            elif y == 1:
                c = SN[3] if m % 4 else SN[4]
            elif y == 2:
                c = SN[1] if m % 5 in (0, 3) else WD[4]   # snow lumps over the planks
            elif y == 6:
                c = WD[1]
            else:
                c = WD[3] if y == 3 else WD[2]
                if m in (0, 7, 8) and y >= 3:
                    c = WD[1] if m != 8 else WD[3]          # plank gaps
                if (m, y) in ((3, 4), (12, 5)):
                    c = WD[1]                               # knots
            if e <= 2:
                c = SN[4] if y < 2 else (WD[3] if y < 5 else WD[2])
            s[y, x] = col(c)
        # rope lashing under the planks (sags between posts)
        if e >= 3:
            sag = 7 + (1 if 4 <= m <= 11 else 0)
            put(s, x, sag, ROPE[1] if m % 2 else ROPE[0])
        # small icicles / snow drips
        if e >= 3 and m in (5, 13):
            put(s, x, 7, SN[1])
            put(s, x, 8, IC[5])
    # posts at both ends with snow caps
    for px in (2, SW - 4):
        for y in range(3, 15):
            put(s, px, y, WD[4] if px < SW // 2 else WD[3])
            put(s, px + 1, y, WD[2])
        put(s, px, 9, ROPE[2])
        put(s, px + 1, 9, ROPE[1])
        put(s, px, 10, ROPE[1])
    outline(s, OG)
    return s


# ---------------------------------------------------------------------------
# Aethra style (row 7, 2.19)
# ---------------------------------------------------------------------------
SA = ["#161028", "#262040", "#38305a", "#4e4678", "#6e6698", "#958ec0"]   # sanctum marble
GD = ["#6a4220", "#a8702a", "#e0a848", "#ffd27a"]
VGR = ["#3e2068", "#62369a", "#8e58c8", "#c08cf0"]
OA = "#0c0718"


def sanctum_ledge():
    """A floating marble slab of the sanctuaries: violet grass on top, a gold band, a lantern
    flower hanging under it every 16 px."""
    s = new(SW, TS)
    for x in range(SW):
        m = x % TS
        e = end_dist(x)
        if e == 0:
            continue
        bot = 7 if e >= 3 else 5 + e // 2
        for y in range(0, bot + 1):
            if y == 0:
                c = VGR[3] if m % 4 == 1 else VGR[2]
            elif y == 1:
                c = VGR[1] if m % 3 else VGR[2]
            elif y == 3:
                c = GD[2] if m % 8 not in (0, 7) else GD[1]        # gold band with joints
            elif y == bot:
                c = SA[1]
            else:
                c = SA[4] if y == 2 else SA[3]
                if m in (0, 15) and y >= 4:
                    c = SA[2]                                       # slab joints
            if e == 1:
                c = VGR[2] if y < 2 else (GD[1] if y == 3 else SA[3])
            s[y, x] = col(c)
        if e >= 3 and m == 8:                                       # hanging lantern flower
            put(s, x, bot + 1, VGR[1])
            put(s, x, bot + 2, GD[1])
            put(s, x, bot + 3, GD[3])
            put(s, x - 1, bot + 3, GD[2])
            put(s, x + 1, bot + 3, GD[2])
            put(s, x, bot + 4, GD[2])
    outline(s, OA)
    return s


STYLES = [("ruin_bridge", ruin_bridge), ("tech_ledge", tech_ledge), ("root_branch", root_branch),
          ("basalt_ledge", basalt_ledge), ("chain_grate", chain_grate), ("ice_ledge", ice_ledge),
          ("snow_bridge", snow_bridge), ("sanctum_ledge", sanctum_ledge),
          # L'Outremonde: the three cells as their region's script draws them (its --check compares this row to them).
          ("conduit_pipe", outremonde_conduits.platform_rows),
          ("sand_shelf", lambda: outremonde_sables.platform_rows()["sand_shelf"]),
          ("forge_grate", outremonde_forge.platform_rows),
          ("cloud_puff", outremonde_nuages.platform_rows),
          ("calcite_ledge", outremonde_lacs.platform_rows),
          ("braid_ledge", outremonde_coeur.platform_rows),
          ("wreck_spar", outremonde_ciel.platform_rows),
          ("crystal_ledge", outremonde_cristal.platform_rows),
          ("gear_catwalk", outremonde_cite.platform_rows),
          ("garden_trellis", outremonde_jardins.platform_rows),
          ("moon_shard", outremonde_archipel.platform_rows),
          ("silk_beam", outremonde_galeries.platform_rows)]


def generate():
    atlas = new(48, 16 * len(STYLES))
    for row, (name, fn) in enumerate(STYLES):
        strip = fn()
        # A strip of five cells (cap, three middles, cap), or the three cells already cut (L'Outremonde's).
        cells = [strip[:, 0:16], strip[:, 32:48], strip[:, SW - 16:SW]] if strip.shape[1] == SW else \
                [strip[:, 0:16], strip[:, 16:32], strip[:, 32:48]]
        for c, cell in enumerate(cells):
            atlas[row * 16:(row + 1) * 16, c * 16:(c + 1) * 16] = cell
    out = [save_png(atlas, "textures/tiles/platforms.png")]
    out.append(save_json({"texture": "textures/tiles/platforms.png", "tileSize": 16,
                          "styles": {name: i for i, (name, _) in enumerate(STYLES)}},
                         "textures/tiles/platforms.json"))
    return out
