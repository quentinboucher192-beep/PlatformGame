"""The floating bar of a boss that fights without being the level's boss (2.129): the guardians of an
ambush, in the campaign and in the raids. The game draws it over the boss, smaller than the HUD's big
bar but in its style: the deep plate and the crimson gauge of the boss bars, their gold phase marks.
Drawn large then reduced (smooth edges), deterministic (no randomness).

* assets/ui/boss_tag.png (512 x 512), its cells (x, y, w, h), read by game/gameplay/Hud.cpp:
  - back            (0,   0, 480, 72): the plate and the dark trough of the gauge (drawn first);
  - front           (0,  72, 480, 72): the wrought rim (crimson metal, gold filigree, a gem crest at each
                                       end), the gauge's window left open (drawn over the gauge);
  - fill            (0, 144, 392, 20): the gauge, a textured gradient (crimson to rose, slanted grooves);
  - fill_rage       (0, 164, 392, 20): the same, white-hot orange (the boss enraged);
  - loss            (0, 184, 392, 20): the health just lost, pale rose (it fades);
  - notch         (400, 144,  12, 32): a phase mark, gold;
  - icon_shield   (416, 144,  32, 32), icon_carapace (448, 144, 32, 32), icon_rage (480, 144, 32, 32);
  - glow            (0, 216, 480, 72): a soft halo of the frame (a blow: it swells and glows);
  - front_rage      (0, 288, 480, 72), front_shield (0, 360, 480, 72), front_carapace (0, 432, 480, 72):
                                       the rim as the boss's state turns it (fire, a ward of light, stone).
  The gauge's window in the frame: x 44 to 436, y 26 to 46 (Hud::kTagGauge*).

    python3 tools/assetgen/boss_tag.py
"""
import math
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "assets", "ui", "boss_tag.png")
S = 4  # supersampling
W, H = 480, 72
GX0, GY0, GX1, GY1 = 44, 26, 436, 46  # the gauge's window
GW, GH = GX1 - GX0, GY1 - GY0

# The boss bars' colours (game/gameplay/Hud.cpp drawBoss): plate, gauge, loss, rim, phase marks.
PLATE_DEEP = (6, 8, 18)
PLATE_HIGH = (30, 20, 44)
TROUGH = (12, 6, 16)
CRIMSON_DEEP = (120, 10, 40)
CRIMSON = (163, 18, 58)
ROSE = (255, 120, 140)
ROSE_HOT = (255, 196, 206)
RIM_DEEP = (96, 14, 36)
RIM = (214, 52, 88)
RIM_HIGH = (255, 140, 160)
GOLD_DEEP = (150, 96, 32)
GOLD = (255, 217, 138)
GOLD_HOT = (255, 246, 214)
GEM_DEEP = (110, 0, 30)
GEM = (255, 77, 109)


def lerp(a, b, t):
    t = max(0.0, min(1.0, t))
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(len(a)))


def sc(pts, dx=0.0, dy=0.0):
    return [((x + dx) * S, (y + dy) * S) for x, y in pts]


def canvas(w=W, h=H):
    return Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))


def reduce(img):
    return img.resize((img.width // S, img.height // S), Image.LANCZOS)


def plate_shape(m=0.0):
    """The plate: a long bar with bevelled ends (an elongated hexagon), `m` pixels larger all round."""
    return [(30 - m, 36), (40 - m, 18 - m), (440 + m, 18 - m), (450 + m, 36), (440 + m, 54 + m), (40 - m, 54 + m)]


def crest(cx, flip):
    """An end's crest: a diamond gem in a gold setting with two horns pointing outward (`flip`: the right one)."""
    s = -1.0 if flip else 1.0
    gem = [(cx, 22), (cx - 10 * s, 36), (cx, 50), (cx + 10 * s, 36)]
    setting = [(cx, 16), (cx - 15 * s, 36), (cx, 56), (cx + 15 * s, 36)]
    horn_up = [(cx - 6 * s, 24), (cx - 26 * s, 6), (cx - 13 * s, 26)]
    horn_down = [(cx - 6 * s, 48), (cx - 26 * s, 66), (cx - 13 * s, 46)]
    return gem, setting, horn_up, horn_down


def vertical_gradient(w, h, stops):
    """A w x h image (already supersampled) going through `stops` [(t, colour)] from top to bottom."""
    img = Image.new("RGBA", (w, h))
    px = img.load()
    for y in range(h):
        t = y / max(1, h - 1)
        for k in range(len(stops) - 1):
            if stops[k][0] <= t <= stops[k + 1][0]:
                u = (t - stops[k][0]) / max(1e-6, stops[k + 1][0] - stops[k][0])
                col = lerp(stops[k][1], stops[k + 1][1], u)
                break
        for x in range(w):
            px[x, y] = col + (255,)
    return img


def draw_back():
    img = canvas()
    d = ImageDraw.Draw(img)
    # Soft shadow under the plate.
    sh = canvas()
    ImageDraw.Draw(sh).polygon(sc(plate_shape(3), 0, 2), fill=(0, 0, 0, 170))
    sh = sh.filter(ImageFilter.GaussianBlur(3 * S))
    img = Image.alpha_composite(img, sh)
    # The plate: deep, lighter toward its top edge.
    mask = canvas()
    ImageDraw.Draw(mask).polygon(sc(plate_shape()), fill=(255, 255, 255, 255))
    grad = vertical_gradient(W * S, H * S, [(0.0, PLATE_HIGH), (0.45, PLATE_DEEP), (1.0, (3, 4, 10))])
    plate = Image.new("RGBA", grad.size, (0, 0, 0, 0))
    plate.paste(grad, (0, 0), mask.split()[3])
    img = Image.alpha_composite(img, plate)
    d = ImageDraw.Draw(img)
    # The trough: a recessed groove (darker), its upper lip in shadow, its lower lip lit.
    d.rectangle(sc([(GX0 - 2, GY0 - 2), (GX1 + 2, GY1 + 2)]), fill=(2, 2, 6, 255))
    d.rectangle(sc([(GX0, GY0), (GX1, GY1)]), fill=TROUGH + (255,))
    for k in range(0, GW, 14):  # faint slanted grooves in the empty gauge
        x = GX0 + k
        d.polygon(sc([(x, GY1), (x + 6, GY0), (x + 9, GY0), (x + 3, GY1)]), fill=(26, 12, 30, 255))
    d.line(sc([(GX0, GY1 + 1), (GX1, GY1 + 1)]), fill=(60, 30, 60, 255), width=S)
    return reduce(img)


def draw_frame(rim_deep, rim, rim_high, gold_deep, gold, gold_hot, gem_deep, gem, glow=None, plates=False, grain=None):
    img = canvas()
    if glow is not None:
        g = canvas()
        gd = ImageDraw.Draw(g)
        gd.polygon(sc(plate_shape(6)), fill=glow + (200,))
        for cx, flip in ((22, False), (458, True)):
            _gem, setting, hu, hd = crest(cx, flip)
            gd.polygon(sc(setting), fill=glow + (220,))
        g = g.filter(ImageFilter.GaussianBlur(5 * S))
        img = Image.alpha_composite(img, g)
    d = ImageDraw.Draw(img)
    # The rim: a band around the plate (outer outline, crimson metal, a bright inner edge), the window cut out.
    d.polygon(sc(plate_shape(2.5)), fill=(14, 2, 8, 255))
    d.polygon(sc(plate_shape(1.5)), fill=rim_deep + (255,))
    d.polygon(sc(plate_shape(0.5)), fill=rim + (255,))
    d.polygon(sc(plate_shape(-1.0)), fill=rim_deep + (255,))
    d.polygon(sc(plate_shape(-2.5)), fill=(0, 0, 0, 0))
    # The plate between the rim and the window: transparent (the back shows), but the window's frame is metal.
    d.rectangle(sc([(GX0 - 4, GY0 - 4), (GX1 + 4, GY1 + 4)]), fill=rim_deep + (255,))
    d.rectangle(sc([(GX0 - 3, GY0 - 3), (GX1 + 3, GY1 + 3)]), fill=rim + (255,))
    d.line(sc([(GX0 - 3, GY0 - 3), (GX1 + 3, GY0 - 3)]), fill=rim_high + (255,), width=S)
    d.rectangle(sc([(GX0 - 1, GY0 - 1), (GX1 + 1, GY1 + 1)]), fill=(10, 2, 6, 255))
    d.rectangle(sc([(GX0, GY0), (GX1, GY1)]), fill=(0, 0, 0, 0))
    # A highlight along the top of the rim.
    d.line(sc([(40, 17.5), (440, 17.5)]), fill=rim_high + (255,), width=S)
    # Gold filigree: a thin line along the plate's top and bottom, with small diamonds and studs.
    for y in (21.0, 51.0):
        d.line(sc([(52, y), (428, y)]), fill=gold_deep + (255,), width=S)
    for k in range(9):
        x = 60 + k * 45
        for y in (21.0, 51.0):
            d.polygon(sc([(x, y - 2.5), (x + 2.5, y), (x, y + 2.5), (x - 2.5, y)]), fill=gold + (255,))
            d.point(sc([(x, y - 0.5)]), fill=gold_hot + (255,))
    # A small crown of filigree in the middle of the top edge.
    crown = [(228, 18), (234, 9), (240, 14), (246, 9), (252, 18)]
    d.polygon(sc(crown), fill=gold_deep + (255,))
    d.polygon(sc([(231, 18), (234, 11.5), (240, 16), (246, 11.5), (249, 18)]), fill=gold + (255,))
    d.ellipse(sc([(238.2, 6.2), (241.8, 9.8)]), fill=gem + (255,), outline=gold_hot + (255,))
    # The crests at both ends.
    for cx, flip in ((22, False), (458, True)):
        gem_pts, setting, hu, hd = crest(cx, flip)
        for horn in (hu, hd):
            d.polygon(sc(horn, 0, 0), fill=(14, 2, 8, 255))
            inner = [(horn[0][0], horn[0][1]), (horn[1][0] * 0.92 + horn[0][0] * 0.08, horn[1][1] * 0.92 + horn[0][1] * 0.08),
                     (horn[2][0], horn[2][1])]
            d.polygon(sc(inner), fill=gold + (255,))
        d.polygon(sc(setting), fill=(14, 2, 8, 255))
        inner_setting = [(cx, 18), (setting[1][0] * 0.87 + cx * 0.13, 36), (cx, 54), (setting[3][0] * 0.87 + cx * 0.13, 36)]
        d.polygon(sc(inner_setting), fill=gold_deep + (255,))
        inner2 = [(cx, 19.5), (setting[1][0] * 0.8 + cx * 0.2, 36), (cx, 52.5), (setting[3][0] * 0.8 + cx * 0.2, 36)]
        d.polygon(sc(inner2), fill=gold + (255,))
        d.polygon(sc(gem_pts), fill=gem_deep + (255,))
        # The gem: two facets, a hot glint.
        top_face = [gem_pts[0], gem_pts[1], (cx, 36), gem_pts[3]]
        d.polygon(sc(top_face), fill=gem + (255,))
        d.polygon(sc([(cx, 25), (cx - 3, 31), (cx + 1, 30)]), fill=(255, 220, 228, 255))
    if plates:
        # Stone plates riveted over the rim (a carapace): slabs along the top and bottom edges.
        for k in range(7):
            x0 = 58 + k * 56
            for y0, y1 in ((14.5, 22.5), (49.5, 57.5)):
                slab = [(x0, y0 + 1), (x0 + 3, y0), (x0 + 40, y0), (x0 + 43, y0 + 1), (x0 + 43, y1 - 1), (x0 + 40, y1), (x0 + 3, y1),
                        (x0, y1 - 1)]
                d.polygon(sc(slab), fill=(20, 16, 14, 255))
                inner = [(x + (1 if x < x0 + 20 else -1), y + (1 if y < (y0 + y1) / 2 else -1)) for x, y in slab]
                d.polygon(sc(inner), fill=grain[1] + (255,))
                d.line(sc([(x0 + 3, y0 + 1.5), (x0 + 40, y0 + 1.5)]), fill=grain[2] + (255,), width=S)
                d.line(sc([(x0 + 14, y0 + 2), (x0 + 19, y1 - 2)]), fill=grain[0] + (255,), width=S)  # a crack
                d.ellipse(sc([(x0 + 4, (y0 + y1) / 2 - 1.2), (x0 + 6.4, (y0 + y1) / 2 + 1.2)]), fill=gold_deep + (255,))
                d.ellipse(sc([(x0 + 36.6, (y0 + y1) / 2 - 1.2), (x0 + 39, (y0 + y1) / 2 + 1.2)]), fill=gold_deep + (255,))
    return reduce(img)


def draw_gauge(stops, groove, glint, embers=False):
    w, h = GW * S, GH * S
    img = vertical_gradient(w, h, stops)
    # Horizontal shading: deeper on the left, brighter toward the right (the big bar's gradient, along the bar).
    shade = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shade)
    for x in range(0, w, S):
        t = x / w
        sd.line([(x, 0), (x, h)], fill=(0, 0, 0, int(80 * (1.0 - t))), width=S)
    img = Image.alpha_composite(img, shade)
    d = ImageDraw.Draw(img)
    # Slanted grooves of energy.
    for k in range(-2, GW // 12 + 2):
        x = k * 12
        d.polygon(sc([(x, GH), (x + 8, 0), (x + 11, 0), (x + 3, GH)]), fill=groove)
    # The glossy upper third, a bright line at the very top.
    gloss = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    gd = ImageDraw.Draw(gloss)
    gd.rectangle([(0, 0), (w, h * 0.38)], fill=(255, 255, 255, 46))
    img = Image.alpha_composite(img, gloss)
    d = ImageDraw.Draw(img)
    d.line([(0, S), (w, S)], fill=glint, width=S)
    if embers:
        # Embers: a fixed scatter of hot points (a regular, deterministic pattern).
        for k in range(40):
            x = (k * 97) % GW
            y = 4 + (k * 53) % (GH - 8)
            r = 0.8 + (k % 3) * 0.4
            d.ellipse(sc([(x - r, y - r), (x + r, y + r)]), fill=(255, 250, 220, 220))
    return reduce(img)


def draw_notch():
    img = canvas(12, 32)
    d = ImageDraw.Draw(img)
    d.rectangle(sc([(3.6, 4), (8.4, 28)]), fill=(20, 8, 4, 255))
    d.rectangle(sc([(4.5, 4), (7.5, 28)]), fill=GOLD + (255,))
    for y in (4.0, 28.0):
        d.polygon(sc([(6, y - 4), (10, y), (6, y + 4), (2, y)]), fill=(20, 8, 4, 255))
        d.polygon(sc([(6, y - 2.6), (8.6, y), (6, y + 2.6), (3.4, y)]), fill=GOLD + (255,))
        d.point(sc([(6, y - 1)]), fill=GOLD_HOT + (255,))
    return reduce(img)


def draw_icon(kind):
    img = canvas(32, 32)
    d = ImageDraw.Draw(img)
    glow = canvas(32, 32)
    gd = ImageDraw.Draw(glow)
    if kind == "shield":
        body = [(16, 3), (27, 7), (26, 18), (16, 29), (6, 18), (5, 7)]
        gd.polygon(sc(body), fill=(90, 220, 255, 200))
        glow = glow.filter(ImageFilter.GaussianBlur(2.5 * S))
        img = Image.alpha_composite(img, glow)
        d = ImageDraw.Draw(img)
        d.polygon(sc(body), fill=(6, 22, 40, 255))
        d.polygon(sc([(16, 5.5), (25, 8.6), (24.2, 17.4), (16, 26.2), (7.8, 17.4), (7, 8.6)]), fill=(57, 200, 240, 255))
        d.polygon(sc([(16, 5.5), (25, 8.6), (24.2, 17.4), (16, 26.2)]), fill=(143, 240, 255, 255))
        d.line(sc([(16, 9), (16, 22)]), fill=(230, 255, 251, 255), width=S)
    elif kind == "carapace":
        hexa = [(16, 3), (27, 9.5), (27, 22.5), (16, 29), (5, 22.5), (5, 9.5)]
        gd.polygon(sc(hexa), fill=(255, 180, 90, 160))
        glow = glow.filter(ImageFilter.GaussianBlur(2.5 * S))
        img = Image.alpha_composite(img, glow)
        d = ImageDraw.Draw(img)
        d.polygon(sc(hexa), fill=(24, 16, 10, 255))
        d.polygon(sc([(16, 5.5), (25, 11), (25, 21), (16, 26.5), (7, 21), (7, 11)]), fill=(122, 96, 72, 255))
        d.polygon(sc([(16, 5.5), (25, 11), (16, 16), (7, 11)]), fill=(186, 150, 104, 255))
        d.line(sc([(16, 16), (16, 26.5)]), fill=(60, 44, 30, 255), width=S)
        d.line(sc([(16, 16), (7, 11)]), fill=(232, 200, 150, 255), width=S)
        d.line(sc([(11, 19), (14, 23)]), fill=(60, 44, 30, 255), width=S)
    else:  # rage: a flame between two horns
        flame = [(16, 2), (22, 10), (24, 17), (21, 25), (16, 29), (11, 25), (8, 17), (10, 10)]
        gd.polygon(sc(flame), fill=(255, 90, 40, 220))
        glow = glow.filter(ImageFilter.GaussianBlur(2.5 * S))
        img = Image.alpha_composite(img, glow)
        d = ImageDraw.Draw(img)
        for horn in ([(9, 12), (2, 3), (11, 9)], [(23, 12), (30, 3), (21, 9)]):
            d.polygon(sc(horn), fill=(40, 4, 8, 255))
        d.polygon(sc(flame), fill=(60, 6, 10, 255))
        d.polygon(sc([(16, 5), (20.5, 11), (22, 17), (19.5, 24), (16, 27), (12.5, 24), (10, 17), (11.5, 11)]), fill=(255, 60, 40, 255))
        d.polygon(sc([(16, 11), (19, 17), (18, 23), (16, 25), (14, 23), (13, 17)]), fill=(255, 170, 60, 255))
        d.polygon(sc([(16, 16), (17.5, 20), (16, 23.5), (14.5, 20)]), fill=(255, 244, 200, 255))
    return reduce(img)


def draw_glow():
    img = canvas()
    d = ImageDraw.Draw(img)
    d.polygon(sc(plate_shape(4)), fill=(255, 255, 255, 200))
    for cx, flip in ((22, False), (458, True)):
        _gem, setting, hu, hd = crest(cx, flip)
        d.polygon(sc(setting), fill=(255, 255, 255, 220))
        for horn in (hu, hd):
            d.polygon(sc(horn), fill=(255, 255, 255, 160))
    img = img.filter(ImageFilter.GaussianBlur(4 * S))
    return reduce(img)


def main():
    atlas = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
    atlas.alpha_composite(draw_back(), (0, 0))
    atlas.alpha_composite(draw_frame(RIM_DEEP, RIM, RIM_HIGH, GOLD_DEEP, GOLD, GOLD_HOT, GEM_DEEP, GEM), (0, 72))
    atlas.alpha_composite(draw_gauge([(0.0, ROSE_HOT), (0.35, ROSE), (0.7, CRIMSON), (1.0, CRIMSON_DEEP)], (255, 255, 255, 24), (255, 236, 240, 200)),
                          (0, 144))
    atlas.alpha_composite(draw_gauge([(0.0, (255, 246, 200)), (0.35, (255, 170, 60)), (0.7, (240, 70, 30)), (1.0, (130, 16, 8))],
                                     (255, 240, 200, 40), (255, 250, 230, 220), embers=True), (0, 164))
    atlas.alpha_composite(draw_gauge([(0.0, (255, 250, 252)), (0.5, (255, 214, 222)), (1.0, (230, 150, 170))], (255, 255, 255, 30),
                                     (255, 255, 255, 220)), (0, 184))
    atlas.alpha_composite(draw_notch(), (400, 144))
    atlas.alpha_composite(draw_icon("shield"), (416, 144))
    atlas.alpha_composite(draw_icon("carapace"), (448, 144))
    atlas.alpha_composite(draw_icon("rage"), (480, 144))
    atlas.alpha_composite(draw_glow(), (0, 216))
    # The rim as the boss's state turns it.
    atlas.alpha_composite(draw_frame((120, 24, 8), (255, 96, 40), (255, 210, 140), (170, 70, 20), (255, 200, 90), (255, 250, 220), (140, 20, 0),
                                     (255, 120, 40), glow=(255, 90, 30)), (0, 288))
    atlas.alpha_composite(draw_frame((16, 70, 110), (60, 190, 240), (190, 250, 255), (40, 120, 150), (150, 240, 255), (235, 255, 255), (10, 60, 90),
                                     (90, 220, 255), glow=(80, 210, 255)), (0, 360))
    atlas.alpha_composite(draw_frame(RIM_DEEP, RIM, RIM_HIGH, GOLD_DEEP, GOLD, GOLD_HOT, GEM_DEEP, GEM, plates=True,
                                     grain=((54, 42, 32), (120, 98, 76), (176, 150, 118))), (0, 432))
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    atlas.save(OUT, optimize=True)
    print("wrote", os.path.relpath(OUT, ROOT))


if __name__ == "__main__":
    main()
