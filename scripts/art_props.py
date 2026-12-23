"""art_props.py - oggetti del mondo disegnati dal client sopra il terreno (riquadri 64x128, base in fondo).

Celle del foglio props.bmp (in fila):
  0 roccia   1 roccia esaurita (pietrisco)   2 ceppo   3 albero secco   4 humus   5 sacco a terra
  6 pianta che cresce   7 pianta matura   8 pianta a riposo   9 alberello   10 albero secolare
"""
import math
import random
from artlib import Canvas, Mask, RAMPS, OUTLINE, ramp_pick, new_sheet
from art_tiles import STONE, DIRT, LEAF, BARK, GRASS, leaf_cluster

W, H = 64, 128
B = 122                                     # base degli oggetti (piedi del riquadro inferiore)


def cv(seed):
    return Canvas(W, H, seed=seed)


def shadow(c, cx, w):
    """Ombra ellittica a terra sotto l'oggetto (pixel scuri semitrasparenti simulati con retinatura)."""
    for y in range(B - 4, B + 4):
        for x in range(int(cx - w), int(cx + w) + 1):
            if ((x - cx) / w) ** 2 + ((y - B) / 4) ** 2 <= 1 and c.get(x, y) is None and (x + y) % 2 == 0:
                c.put(x, y, (12, 14, 8))


def rock(seed):
    c = cv(seed)
    m = Mask(W, H).poly([(10, B), (8, B - 14), (16, B - 30), (30, B - 36), (44, B - 32), (54, B - 18), (56, B)])
    c.shade(m, STONE, vol=0.7, base=0.15, noise=0.16,
            texture=lambda x, y: -0.25 if (x * 3 + y * 2) % 23 == 0 else 0)
    for x, y in ((24, B - 22), (25, B - 21), (26, B - 20), (38, B - 14), (39, B - 13), (40, B - 13)):
        c.put(x, y, STONE[0])                     # venature
    for x in range(14, 50):                       # muschio alla base
        if c.rng.random() < 0.6:
            y = B - c.rng.randint(0, 3)
            if c.get(x, y) is not None:
                c.put(x, y, ramp_pick(GRASS, 0.4 + c.rng.random() * 0.3, x, y))
    c.outline()
    return c


def rubble(seed):
    c = cv(seed)
    rng = random.Random(seed)
    for (x, y, r) in ((20, B - 4, 5), (34, B - 3, 6), (44, B - 6, 4), (28, B - 9, 4), (14, B - 2, 3)):
        c.shade(Mask(W, H).ellipse(x - r, y - r * 0.8, x + r, y + r * 0.8), STONE, vol=0.6, base=0.15)
    c.outline()
    return c


def stump(seed):
    c = cv(seed)
    m = Mask(W, H).poly([(20, B - 16), (44, B - 16), (46, B - 4), (52, B), (12, B), (18, B - 4)])
    c.shade(m, BARK, vol=0.5, base=0.15, noise=0.15)
    top = Mask(W, H).ellipse(20, B - 20, 44, B - 12)
    c.shade(top, RAMPS["linen"], vol=0.3, base=0.2)
    for r in (3, 6, 9):                           # anelli
        for a in range(0, 360, 6):
            x = round(32 + math.cos(math.radians(a)) * r)
            y = round(B - 16 + math.sin(math.radians(a)) * r * 0.33)
            if top.has(x, y):
                c.put(x, y, RAMPS["linen"][1])
    c.outline()
    return c


def branch(c, rng, x, y, a, l, w, ramp, leaves=None):
    if l < 4:
        if leaves:
            leaf_cluster(c, x, y, rng.uniform(3, 5), rng, ramp=leaves)
        return
    x2, y2 = x + math.cos(a) * l, y + math.sin(a) * l
    c.shade(Mask(W, H).line([(x, y), (x2, y2)], max(1, round(w))), ramp, vol=0.3, base=0.25, noise=0.1)
    n = 2 if l > 8 else 3
    for _ in range(n):
        branch(c, rng, x2, y2, a + rng.uniform(-0.6, 0.6), l * rng.uniform(0.6, 0.78), w * 0.65, ramp, leaves)


def dead_tree(seed):
    c = cv(seed)
    rng = random.Random(seed)
    shadow(c, 32, 16)
    grey = [(18, 16, 14), (38, 34, 30), (60, 54, 46), (84, 76, 64), (106, 96, 80)]
    trunk = Mask(W, H).poly([(28, B), (36, B), (37, 70), (34, 52), (30, 52), (27, 70)])
    trunk.poly([(22, B), (42, B), (36, B - 8), (28, B - 8)])
    c.shade(trunk, grey, vol=0.6, base=0.15, noise=0.15)
    for a, l in ((-1.9, 18), (-1.3, 20), (-2.4, 14), (-0.8, 14)):
        branch(c, rng, 32, 58 + rng.randint(0, 14), a, l, 3, grey)
    c.outline()
    return c


def humus(seed):
    c = cv(seed)
    m = Mask(W, H).ellipse(10, B - 12, 54, B + 3)
    c.shade(m, [(14, 10, 8), (26, 18, 12), (40, 28, 18), (54, 40, 26), (66, 50, 34)], vol=0.5, base=0.15,
            noise=0.3)
    rng = random.Random(seed)
    for _ in range(10):                           # foglie marce e rametti
        x, y = rng.randint(14, 50), rng.randint(B - 10, B)
        if m.has(x, y):
            c.put(x, y, BARK[3] if rng.random() < 0.5 else (70, 60, 20))
    c.outline()
    return c


def sack(seed):
    c = cv(seed)
    sk = RAMPS["linen"]
    m = Mask(W, H).ellipse(18, B - 22, 46, B + 1)
    m.poly([(26, B - 20), (38, B - 20), (35, B - 28), (29, B - 28)])
    c.shade(m, sk, vol=0.6, base=0.15, noise=0.12)
    for x in range(27, 38):                       # legaccio
        c.put(x, B - 22, RAMPS["leather"][1])
    c.shade(Mask(W, H).ellipse(27, B - 32, 37, B - 26), sk, vol=0.5, base=0.25)
    for x, y in ((30, B - 10), (31, B - 11), (36, B - 6), (24, B - 8)):
        c.put(x, y, sk[1])
    c.outline()
    return c


def plant(seed, stage):
    c = cv(seed)
    rng = random.Random(seed)
    soil = Mask(W, H).ellipse(16, B - 8, 48, B + 2)
    c.shade(soil, DIRT[:5], vol=0.4, base=0.15, noise=0.25)
    if stage == 2:                                 # a riposo: steli secchi
        dry = [(34, 26, 12), (62, 50, 24), (92, 76, 38), (120, 102, 56), (146, 128, 74)]
        for i in range(7):
            x = 22 + i * 3 + rng.randint(-1, 1)
            h = rng.randint(6, 14)
            c.shade(Mask(W, H).line([(x, B - 3), (x + rng.randint(-3, 3), B - 3 - h)], 1), dry, vol=0.2, base=0.4)
    else:
        h = 14 if stage == 0 else 26
        for i in range(5 if stage == 0 else 9):
            a = -math.pi / 2 + rng.uniform(-0.9, 0.9)
            l = h * rng.uniform(0.6, 1.0)
            x2, y2 = 32 + math.cos(a) * l, B - 4 + math.sin(a) * l
            c.shade(Mask(W, H).line([(32, B - 4), (x2, y2)], 2), LEAF, vol=0.3, base=0.4)
            leaf_cluster(c, x2, y2, 2.5 if stage == 0 else 3.5, rng, ramp=LEAF)
        if stage == 1:                            # frutti maturi
            for _ in range(6):
                x, y = 32 + rng.randint(-10, 10), B - 6 - rng.randint(6, 22)
                fr = Mask(W, H).ellipse(x - 2, y - 2, x + 2, y + 2)
                c.shade(fr, RAMPS["red"], vol=0.7, base=0.35)
                c.put(x - 1, y - 1, (220, 120, 90))
    c.outline()
    return c


def tree(seed, size):
    """Albero intero in un riquadro 64x128: tronco e chioma tonda (size: 0 alberello, 1 secolare)."""
    c = cv(seed)
    rng = random.Random(seed)
    shadow(c, 32, 18 + size * 8)
    tw = 4 + size * 4
    tr = Mask(W, H).poly([(32 - tw, B), (32 + tw, B), (32 + tw - 2, 60), (32 - tw + 2, 60)])
    if size:
        tr.poly([(18, B), (46, B), (40, B - 10), (24, B - 10)])
    c.shade(tr, BARK, vol=0.6, base=0.15, noise=0.15)
    r = 18 + size * 11
    cy = 64 - size * 10
    leaf_cluster(c, 32, cy + 3, r, rng, dark=0.35)
    for _ in range(14 + size * 14):
        a = rng.random() * math.tau
        d = math.sqrt(rng.random()) * (r - 7)
        x, y = 32 + math.cos(a) * d, cy + math.sin(a) * d
        leaf_cluster(c, x, y, rng.uniform(5, 8 + size * 2), rng, dark=(y - cy) / r * 0.2)
    c.outline()
    return c


def build_props():
    cells = [rock(1), rubble(2), stump(3), dead_tree(4), humus(5), sack(6), plant(7, 0), plant(8, 1),
             plant(9, 2), tree(10, 0), tree(11, 1)]
    img = new_sheet(W * len(cells), H)
    for i, c in enumerate(cells):
        c.paste_into(img, i * W, 0)
    return img
