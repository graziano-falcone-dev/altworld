"""art_tiles.py - tileset dei paesaggi (riquadri 64x64): impianto a griglia alla RPG Maker, colori e
materia cupa alla Diablo. Le trame del terreno sono periodiche sul riquadro, quindi si ripetono senza cuciture.

Indici (1 = primo riquadro, colonne da 8):
   1 erba            2 tronco (liv. 3)   3 chioma centro (liv. 4)   4 prato
   5 terra battuta   6 ciottolato        7 erba con fiori           8 erba con sassi
   9-16 chioma: NO, N, NE, O, E, SO, S, SE (liv. 4, bordi trasparenti)
  17 acqua          18 ciuffo d'erba (sovrapposto)   19 lapide   20 ossa   21 funghi   22 cespuglio secco
  23-26 frangia d'erba sulla terra: da nord, da sud, da ovest, da est (sovrapposte, liv. 1)
  27 prato con fiori   28 prato con sassi   29-30 erba (varianti dei fili)   31-32 prato (varianti)
  33 muro di pietra  34 muro a graticcio  35 porta  36 finestra illuminata   (liv. 3)
  37-39 tetto di paglia, fila del colmo (sx, centro, dx)   40-42 fila della gronda (liv. 4, sopra gli sprite)
  43-46 riva sull'acqua: terra a nord, sud, ovest, est   47-50 angoli di terra: NO, NE, SO, SE (liv. 1)
  51 banco da lavoro con incudine  52 fuoco da campo  53 tavolo con alambicco  54 bancarella: tenda e mercante
  (liv. 4)  55 bancarella: banco (liv. 3)  56 cassa  57 terra arata (orto)
  interni: 58 pavimento di legno  59 parete interna  60 bordo del muro (visto dall'alto)  61 soglia d'uscita
  62 camino  63 bancone  64 botti  65 tavolo con sgabelli  66 letto  67 parete con scaffale  68 altare
  69 pavimento di pietra  70 candelabro  71 tappeto  72 panca
  cappella: 73 porta di pietra  74 vetrata su pietra  75-80 tetto d'ardesia 3x2 (colmo, gronda)
  81 forno fusorio (fucina, liv. 3)   82 scala che sale (contro la parete)   83 scala che scende (botola)
"""
import math
import random
from artlib import Canvas, Mask, RAMPS, OUTLINE, ramp_pick, new_sheet

T = 64
COLS = 8

GRASS = [(16, 22, 11), (26, 36, 16), (38, 50, 22), (52, 64, 28), (68, 80, 36), (88, 98, 50)]
MEADOW = [(30, 34, 14), (46, 52, 20), (64, 70, 28), (84, 88, 38), (106, 106, 50), (130, 126, 66)]
DIRT = [(30, 21, 14), (46, 33, 21), (64, 47, 30), (82, 62, 40), (100, 78, 52), (120, 96, 66)]
STONE = [(24, 22, 20), (44, 41, 38), (66, 62, 56), (90, 85, 76), (114, 108, 96), (140, 132, 116)]
WATER = [(8, 16, 18), (12, 26, 30), (18, 38, 42), (28, 52, 56), (44, 70, 72), (80, 104, 100)]
LEAF = [(10, 16, 8), (18, 28, 12), (28, 42, 16), (40, 56, 22), (56, 72, 30), (74, 90, 40)]
BARK = RAMPS["wood"]


# ------------------------------------------------------------------------------------- rumore periodico
class Noise:
    """Rumore a valori su griglia toroidale: periodico su T pixel."""

    def __init__(self, seed, cells):
        r = random.Random(seed)
        self.n = cells
        self.v = [[r.random() for _ in range(cells)] for _ in range(cells)]

    def at(self, x, y):
        s = T / self.n
        fx, fy = (x % T) / s, (y % T) / s
        x0, y0 = int(fx), int(fy)
        tx, ty = fx - x0, fy - y0
        tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
        n = self.n
        a = self.v[y0 % n][x0 % n]; b = self.v[y0 % n][(x0 + 1) % n]
        c = self.v[(y0 + 1) % n][x0 % n]; d = self.v[(y0 + 1) % n][(x0 + 1) % n]
        return (a * (1 - tx) + b * tx) * (1 - ty) + (c * (1 - tx) + d * tx) * ty


def fbm(seed):
    layers = [Noise(seed, 4), Noise(seed + 1, 8), Noise(seed + 2, 16), Noise(seed + 3, 32)]
    w = [0.45, 0.3, 0.17, 0.08]
    return lambda x, y: sum(l.at(x, y) * k for l, k in zip(layers, w))


def tile_canvas(seed):
    return Canvas(T, T, seed=seed)


# ------------------------------------------------------------------------------------------- terreni
def grass_field(seed, ramp=GRASS, blades=170, bright=0.0, marks_seed=None):
    """Ritorna una funzione (x, y) -> colore: erba con macchie e fili, periodica."""
    nz = fbm(seed)
    rng = random.Random((marks_seed if marks_seed is not None else seed) * 7)
    marks = {}
    for _ in range(blades):                        # fili d'erba: tratto chiaro con base scura
        x, y = rng.randrange(T), rng.randrange(T)
        h = rng.choice((2, 3, 3, 4))
        lean = rng.choice((-1, 0, 0, 1))
        for i in range(h):
            marks[((x + (lean if i == h - 1 else 0)) % T, (y - i) % T)] = 0.22 - i * 0.03
        marks[(x % T, (y + 1) % T)] = -0.2
    def col(x, y):
        v = 0.38 + (nz(x, y) - 0.5) * 0.5 + bright + marks.get((x % T, y % T), 0)
        return ramp_pick(ramp, v, x, y)
    return col


def dirt_field(seed):
    nz = fbm(seed)
    rng = random.Random(seed * 3)
    peb = {}
    for _ in range(26):                            # sassolini
        x, y = rng.randrange(T), rng.randrange(T)
        peb[(x, y)] = 0.35; peb[((x + 1) % T, y)] = 0.25; peb[(x, (y + 1) % T)] = -0.3
        peb[((x + 1) % T, (y + 1) % T)] = -0.3
    for _ in range(10):                            # crepe e tracce di ruote
        x, y = rng.randrange(T), rng.randrange(T)
        for i in range(rng.randrange(3, 8)):
            peb[((x + i) % T, (y + (i // 3)) % T)] = -0.25
    def col(x, y):
        v = 0.2 + nz(x, y) * 0.6 + peb.get((x % T, y % T), 0)
        return ramp_pick(DIRT, v, x, y)
    return col


def fill(c, field):
    for y in range(T):
        for x in range(T):
            c.put(x, y, field(x, y))


def cobble(seed):
    """Ciottolato: celle di Voronoi periodiche, pietre bombate, fughe di terra scura."""
    rng = random.Random(seed)
    pts = []
    for gy in range(5):
        for gx in range(5):
            pts.append(((gx + 0.5 + (rng.random() - 0.5) * 0.7) * T / 5,
                        (gy + 0.5 + (rng.random() - 0.5) * 0.7) * T / 5, rng.random()))
    dirt = dirt_field(seed + 5)
    c = tile_canvas(seed)
    for y in range(T):
        for x in range(T):
            best, second, bp = 1e9, 1e9, None
            for (px, py, tone) in pts:
                for ox in (-T, 0, T):
                    for oy in (-T, 0, T):
                        dd = math.hypot(x - px - ox, y - py - oy)
                        if dd < best:
                            second, best, bp = best, dd, (px + ox, py + oy, tone)
                        elif dd < second:
                            second = dd
            edge = second - best
            if edge < 1.6:
                c.put(x, y, dirt(x, y) if edge > 0.7 else DIRT[0])
                continue
            px, py, tone = bp
            # bombatura: luce da in alto a sinistra rispetto al centro della pietra
            lx = -(x - px) / 7.0 - (y - py) / 7.0
            v = 0.25 + tone * 0.25 + lx * 0.18 + min(edge, 6) / 6 * 0.25 + (c.rng.random() - 0.5) * 0.12
            if edge < 2.6:
                v -= 0.18
            c.put(x, y, ramp_pick(STONE, v, x, y))
    return c


def water(seed):
    nz = fbm(seed)
    c = tile_canvas(seed)
    rng = random.Random(seed)
    rip = set()
    for _ in range(9):
        x, y, l = rng.randrange(T), rng.randrange(T), rng.randrange(3, 7)
        for i in range(l):
            rip.add(((x + i) % T, y))
    for y in range(T):
        for x in range(T):
            v = 0.15 + nz(x, y) * 0.55
            if (x, y) in rip:
                v += 0.4
            if (x, (y - 1) % T) in rip:
                v -= 0.15
            c.put(x, y, ramp_pick(WATER, v, x, y))
    return c


# ---------------------------------------------------------------------------------------- vegetazione
def leaf_cluster(c, cx, cy, r, rng, ramp=LEAF, dark=0.0):
    """Ciuffo di foglie: sfera retinata con frastagli sul bordo."""
    for y in range(int(cy - r - 2), int(cy + r + 3)):
        for x in range(int(cx - r - 2), int(cx + r + 3)):
            dx, dy = x - cx, y - cy
            d = math.hypot(dx, dy)
            jag = r + (math.sin(math.atan2(dy, dx) * 7 + cx) * 1.2) + rng.random() * 1.2 - 0.6
            if d > jag:
                continue
            z = math.sqrt(max(0.0, 1 - (d / (r + 1)) ** 2))
            lt = (-dx - dy) / (r * 1.6)
            v = 0.15 + z * 0.35 + lt * 0.35 - dark + (rng.random() - 0.5) * 0.25
            if rng.random() < 0.08:
                v += 0.3                              # foglia colpita dalla luce
            c.put(x, y, ramp_pick(ramp, v, x, y))


def crown(seed, size=3 * T):
    """Chioma tonda grande size x size, da tagliare in 3x3 riquadri."""
    c = Canvas(size, size, seed=seed)
    rng = random.Random(seed)
    R = size / 2 - 6
    cx = cy = size / 2
    # strato scuro di fondo, poi ciuffi sempre piu' piccoli e chiari verso l'alto a sinistra
    leaf_cluster(c, cx, cy + 4, R - 4, rng, dark=0.35)
    for layer, (n, rr, dk) in enumerate(((26, 22, 0.2), (40, 15, 0.08), (40, 10, 0.0))):
        for _ in range(n):
            a = rng.random() * math.tau
            dist = math.sqrt(rng.random()) * (R - rr)
            x, y = cx + math.cos(a) * dist, cy + math.sin(a) * dist * 0.95
            if layer == 2 and (x - cx) + (y - cy) > R * 0.4:
                continue
            leaf_cluster(c, x, y, rr * (0.7 + rng.random() * 0.5), rng, dark=dk + (y - cy) / R * 0.15)
    c.outline(OUTLINE)
    return c


def trunk(seed):
    c = tile_canvas(seed)
    m = Mask(T, T)
    m.poly([(25, 0), (39, 0), (40, 40), (46, 52), (54, 60), (44, 58), (38, 54), (34, 60), (29, 54), (22, 59),
            (12, 61), (20, 52), (24, 40)])
    c.shade(m, BARK, vol=0.6, base=0.15, noise=0.15,
            texture=lambda x, y: 0.12 if (x * 5 + y) % 9 == 0 else -0.12 if (x * 3 + y * 7) % 13 == 0 else 0)
    # solchi verticali della corteccia
    for x in (28, 31, 35):
        for y in range(0, 44):
            if (y + x) % 5 != 0 and c.get(x, y) is not None:
                c.put(x, y, BARK[1])
    c.outline()
    return c


def tuft(seed):
    c = tile_canvas(seed)
    rng = random.Random(seed)
    for _ in range(18):
        bx = 32 + rng.randint(-14, 14)
        by = 52 + rng.randint(-6, 6)
        h = rng.randint(8, 18)
        lean = rng.uniform(-0.5, 0.5)
        for i in range(h):
            x = round(bx + lean * i)
            c.put(x, by - i, ramp_pick(GRASS, 0.3 + i / h * 0.6, x, by - i))
    c.outline()
    return c


def tombstone(seed):
    c = tile_canvas(seed)
    m = Mask(T, T)
    m.ellipse(20, 14, 44, 34).rect(20, 24, 44, 54)
    c.shade(m, STONE[:5], vol=0.6, base=0.15, noise=0.18)
    for x, y in ((31, 22), (32, 22), (31, 23), (32, 23)):
        pass
    for y in range(22, 38):                       # croce incisa
        c.put(32, y, STONE[0]); c.put(33, y, STONE[3])
    for x in range(27, 38):
        c.put(x, 27, STONE[0]); c.put(x, 28, STONE[3])
    for x, y in ((22, 40), (23, 41), (40, 30), (41, 31), (39, 46)):   # crepe e muschio
        c.put(x, y, STONE[0])
    for x in range(20, 45):
        for y in range(48, 55):
            if c.get(x, y) is not None and c.rng.random() < 0.45:
                c.put(x, y, ramp_pick(GRASS, 0.5 + c.rng.random() * 0.3, x, y))
    mound = Mask(T, T).ellipse(14, 50, 50, 62)
    c2 = Canvas(T, T, seed)
    c2.shade(mound, DIRT[:5], vol=0.4, base=0.15)
    for y in range(T):
        for x in range(T):
            if c.get(x, y) is None and c2.get(x, y) is not None:
                c.put(x, y, c2.get(x, y))
    c.outline()
    return c


def bones(seed):
    c = tile_canvas(seed)
    b = RAMPS["bone"]
    sk = Mask(T, T).ellipse(24, 30, 38, 42).rect(27, 40, 35, 45)
    c.shade(sk, b, vol=0.7, base=0.2, noise=0.1)
    for (x, y) in ((28, 35), (29, 35), (28, 36), (29, 36), (33, 35), (34, 35), (33, 36), (34, 36)):
        c.put(x, y, OUTLINE)
    c.put(31, 39, b[0]); c.put(31, 40, b[0])
    for x in (29, 31, 33):
        c.put(x, 44, b[0])
    c.shade(Mask(T, T).line([(38, 48), (52, 42)], 3), b, vol=0.4, base=0.3)
    c.shade(Mask(T, T).line([(14, 50), (30, 54)], 3), b, vol=0.4, base=0.3)
    for (x, y) in ((38, 47), (52, 41), (14, 49), (30, 53)):
        c.shade(Mask(T, T).ellipse(x - 2, y - 1, x + 2, y + 2), b, vol=0.4, base=0.4)
    c.outline()
    return c


def mushrooms(seed):
    c = tile_canvas(seed)
    rng = random.Random(seed)
    cap = [(40, 14, 10), (80, 26, 18), (120, 44, 30), (156, 70, 46), (184, 104, 72)]
    for (x, y, s) in ((26, 44, 7), (36, 50, 5), (20, 52, 4), (42, 40, 4)):
        c.shade(Mask(T, T).rect(x - 1, y - s, x + 1, y + s // 2), RAMPS["bone"], vol=0.3, base=0.3)
        c.shade(Mask(T, T).ellipse(x - s, y - s - 3, x + s, y - s + 3), cap, vol=0.6, base=0.2)
        c.put(x - s // 2, y - s - 1, RAMPS["bone"][4])
    c.outline()
    return c


def dead_bush(seed):
    c = tile_canvas(seed)
    rng = random.Random(seed)
    def branch(x, y, a, l, w):
        if l < 3:
            return
        x2, y2 = x + math.cos(a) * l, y + math.sin(a) * l
        c.shade(Mask(T, T).line([(x, y), (x2, y2)], max(1, w)), BARK, vol=0.2, base=0.3)
        for _ in range(2):
            branch(x2, y2, a + rng.uniform(-0.7, 0.7), l * 0.65, w - 1)
    for a in (-1.2, -1.6, -2.0, -2.5, -0.7):
        branch(32, 56, a, 15, 3)
    c.outline()
    return c


def fringe(seed, side):
    """Bordo d'erba frastagliato che invade la terra dal lato indicato (N, S, W, E)."""
    g = grass_field(1)
    c = tile_canvas(seed)
    rng = random.Random(seed)
    depth = [6 + int(3 * math.sin(i * 0.7) + rng.random() * 4) for i in range(T)]
    for i in range(T):
        for k in range(depth[i]):
            if side == "N": x, y = i, k
            elif side == "S": x, y = i, T - 1 - k
            elif side == "W": x, y = k, i
            else: x, y = T - 1 - k, i
            c.put(x, y, g(x, y))
        # ciuffi che sporgono e ombra sulla terra
        if rng.random() < 0.35:
            for k in range(depth[i], depth[i] + rng.randint(1, 4)):
                if side == "N": x, y = i, k
                elif side == "S": x, y = i, T - 1 - k
                elif side == "W": x, y = k, i
                else: x, y = T - 1 - k, i
                c.put(x, y, GRASS[3])
    sh = []
    for y in range(T):
        for x in range(T):
            if c.get(x, y) is None:
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    if c.get(x + dx, y + dy) is not None:
                        sh.append((x, y)); break
    for x, y in sh:
        c.put(x, y, DIRT[0])
    return c


# ------------------------------------------------------------------------------------------- composizione
def overlay_on(field, c):
    out = tile_canvas(0)
    for y in range(T):
        for x in range(T):
            out.put(x, y, c.get(x, y) or field(x, y))
    return out


def scatter(field, seed, kind):
    """Erba con fiori o sassi sparsi (riquadri di terreno pieni)."""
    c = tile_canvas(seed)
    fill(c, field)
    rng = random.Random(seed)
    if kind == "flowers":
        petals = [(150, 40, 34), (176, 150, 70), (130, 110, 150), (190, 182, 160)]
        for _ in range(14):
            x, y = rng.randrange(2, T - 2), rng.randrange(2, T - 2)
            col = rng.choice(petals)
            for dx, dy in ((0, 0), (1, 0), (-1, 0), (0, -1), (0, 1)):
                c.put(x + dx, y + dy, col if (dx or dy) else (220, 200, 90))
            c.put(x, y + 2, GRASS[0])
    else:
        for _ in range(7):
            x, y, r = rng.randrange(4, T - 4), rng.randrange(4, T - 4), rng.uniform(1.5, 3.5)
            m = Mask(T, T).ellipse(x - r, y - r * 0.8, x + r, y + r * 0.8)
            c.shade(m, STONE, vol=0.6, base=0.2)
            c.put(x, round(y + r * 0.8) + 1, GRASS[0])
    return c


# ------------------------------------------------------------------------------------------- edifici
PLASTER = [(54, 48, 38), (80, 72, 56), (104, 94, 74), (126, 114, 90), (146, 134, 106)]
STRAW = [(30, 22, 10), (54, 40, 18), (80, 62, 28), (108, 86, 42), (134, 110, 58)]
GLOW = [(60, 24, 6), (120, 56, 12), (180, 100, 24), (226, 156, 52), (250, 206, 110)]


def beam(c, x0, y0, x1, y1, w=5):
    c.shade(Mask(T, T).line([(x0, y0), (x1, y1)], w), BARK, vol=0.4, base=0.2, noise=0.18)


def eave_shadow(c):
    """Ombra della gronda sulla parte alta del muro."""
    for y in range(8):
        for x in range(T):
            col = c.get(x, y)
            if col and (y < 4 or (x + y) % 2 == 0):
                c.put(x, y, tuple(v // 3 for v in col))


def timber_wall(seed, with_brace=True):
    c = tile_canvas(seed)
    nz = fbm(seed)
    for y in range(T):
        for x in range(T):
            c.put(x, y, ramp_pick(PLASTER, 0.25 + nz(x, y) * 0.6 + (hash_n(x, y, seed) - 0.5) * 0.15, x, y))
    beam(c, 2, 0, 2, 63); beam(c, 61, 0, 61, 63)
    beam(c, 0, 4, 63, 4); beam(c, 0, 59, 63, 59, 6)
    if with_brace:
        beam(c, 4, 57, 59, 8, 4)
    return c


def hash_n(x, y, seed):
    from artlib import hash01
    return hash01(x, y, seed)


def stone_wall(seed):
    c = tile_canvas(seed)
    rng = random.Random(seed)
    y = 0
    row = 0
    while y < T:
        h = rng.choice((10, 12, 14))
        x = -rng.randint(0, 12) if row % 2 else 0
        while x < T:
            w = rng.randint(14, 24)
            tone = rng.random()
            m = Mask(T, T).rect(max(0, x + 1), y + 1, min(T - 1, x + w - 1), min(T - 1, y + h - 1))
            c.shade(m, STONE, vol=0.5, base=0.1 + tone * 0.2, noise=0.18)
            x += w
        y += h
        row += 1
    for yy in range(T):
        for xx in range(T):
            if c.get(xx, yy) is None:
                c.put(xx, yy, DIRT[0])
    return c


def door(seed):
    c = timber_wall(seed, with_brace=False)
    m = Mask(T, T).rect(16, 18, 47, 58).ellipse(16, 8, 47, 30)
    c.shade(m, BARK, vol=0.3, base=0.25, noise=0.15,
            texture=lambda x, y: -0.3 if x % 8 == 0 else 0.06 if x % 8 == 3 else 0)
    for x0 in range(15, 49):                      # stipite scuro
        for y0 in range(6, 59):
            if not m.has(x0, y0) and any(m.has(x0 + dx, y0 + dy) for dx in (-1, 1) for dy in (-1, 1)):
                c.put(x0, y0, OUTLINE)
    for hy in (24, 48):                           # cardini
        for x in range(18, 30):
            c.put(x, hy, STONE[1]); c.put(x, hy + 1, STONE[3])
    c.put(42, 38, RAMPS["gold"][3]); c.put(42, 39, RAMPS["gold"][1])
    return c


def window(seed):
    c = timber_wall(seed, with_brace=False)
    fr = Mask(T, T).rect(18, 18, 45, 44)
    c.shade(fr, BARK, vol=0.3, base=0.15)
    gl = Mask(T, T).rect(21, 21, 42, 41)
    for (x, y) in gl.pixels():
        d = math.hypot(x - 31.5, y - 31) / 14
        c.put(x, y, ramp_pick(GLOW, 0.95 - d * 0.7 + (hash_n(x, y, seed) - 0.5) * 0.1, x, y))
    for x in range(21, 43):
        c.put(x, 31, BARK[1])
    for y in range(21, 42):
        c.put(31, y, BARK[1]); c.put(32, y, BARK[1])
    for x in range(16, 48):                       # davanzale
        c.put(x, 45, BARK[3]); c.put(x, 46, BARK[1])
    return c


def roof(seed):
    """Tetto di paglia 3x2 riquadri: colmo in alto, gronda in basso con bordo sfrangiato."""
    W, H = 3 * T, 2 * T
    c = Canvas(W, H, seed=seed)
    rng = random.Random(seed)
    m = Mask(W, H).poly([(6, 10), (W - 7, 10), (W - 1, H - 6), (0, H - 6)])
    pts = m.pixels()
    for (x, y) in pts:
        band = (y - 10) % 12
        v = 0.2 + (y / H) * 0.35 + (0.15 if band < 2 else 0) - (0.2 if band == 11 else 0)
        v += (hash_n(x, y // 3, seed) - 0.5) * 0.35       # fili di paglia verticali
        c.put(x, y, ramp_pick(STRAW, v, x, y))
    for x in range(0, W):                         # frangia della gronda
        for k in range(rng.randint(0, 5)):
            y = H - 6 + k
            if y < H:
                c.put(x, y, STRAW[1 if k > 2 else 2])
    for x in range(6, W - 6):                     # colmo
        for y in range(6, 14):
            c.put(x, y, ramp_pick(STRAW, 0.55 + (hash_n(x, y, seed + 1) - 0.5) * 0.4 - (y - 6) * 0.04, x, y))
    c.outline()
    return c


def shore(seed, side):
    """Riva su un riquadro d'acqua: terra erbosa dal lato indicato; negli angoli (NO, NE, SO, SE) l'acqua e' un
    quarto di cerchio attorno all'angolo opposto, quindi la riva gira tonda. Profondita' della terra ~18 px."""
    g = grass_field(1)
    d = dirt_field(5)
    c = tile_canvas(seed)
    for y in range(T):
        for x in range(T):
            if len(side) == 1:
                along, into = (x, y) if side == "N" else (x, T - 1 - y) if side == "S" else (y, x) if side == "W" \
                    else (y, T - 1 - x)
                # 'into' = distanza dal bordo di terra; la linea d'acqua ondeggia ma torna uguale ai bordi
                shore_line = 18 + 2 * math.sin(along * math.tau / T * 2) + 1 * math.sin(along * math.tau / T * 3 + 1)
                k = shore_line - into
            else:
                cx = T if "W" in side else -1
                cy = T if "N" in side else -1
                r = math.hypot(x - cx, y - cy)
                ang = math.atan2(y - cy, x - cx)
                k = r - (T - 18 + 2 * math.sin(ang * 6))
            if k > 4:
                c.put(x, y, g(x, y))
            elif k > 1:
                c.put(x, y, d(x, y))
            elif k > 0:
                c.put(x, y, DIRT[0])
            elif k > -2:
                c.put(x, y, WATER[0])                  # ombra della sponda
            elif k > -4 and (x + y) % 2 == 0:
                c.put(x, y, WATER[4])                  # schiuma
    return c


# ----------------------------------------------------------------------------- arredi del villaggio
def workbench(seed):
    c = tile_canvas(seed)
    top = Mask(T, T).poly([(6, 30), (58, 30), (60, 40), (4, 40)])
    c.shade(top, BARK, vol=0.4, base=0.3, noise=0.15, texture=lambda x, y: -0.2 if y == 35 else 0)
    for lx in (8, 52):
        c.shade(Mask(T, T).rect(lx, 40, lx + 4, 58), BARK, vol=0.3, base=0.15)
    anvil = Mask(T, T).poly([(16, 18), (40, 18), (46, 14), (44, 22), (36, 24), (34, 30), (22, 30), (20, 24)])
    c.shade(anvil, STONE[:5], vol=0.7, base=0.05, noise=0.08)
    hammer = Mask(T, T).line([(46, 28), (54, 20)], 2)
    c.shade(hammer, BARK, vol=0.2, base=0.4)
    c.shade(Mask(T, T).rect(51, 16, 57, 21), STONE[:5], vol=0.5, base=0.2)
    for x in range(22, 36, 4):                    # tenaglie e trucioli
        c.put(x, 37, STONE[3])
    c.outline()
    return c


def campfire(seed, frame=0):
    c = tile_canvas(seed)
    rng = random.Random(seed + frame)
    for i in range(8):                            # cerchio di pietre
        a = i / 8 * math.tau
        x, y = 32 + math.cos(a) * 15, 46 + math.sin(a) * 8
        c.shade(Mask(T, T).ellipse(x - 4, y - 3, x + 4, y + 3), STONE, vol=0.6, base=0.15)
    for a, b in (((22, 50), (42, 40)), ((22, 40), (42, 50))):
        c.shade(Mask(T, T).line([a, b], 4), BARK, vol=0.3, base=0.2)
    flame = Mask(T, T).poly([(24, 46), (28, 30), (31, 36), (33, 16), (36, 34), (39, 26), (41, 46)])
    for (x, y) in flame.pixels():
        d = abs(x - 32.5) / 9 + (46 - y) / 40
        c.put(x, y, ramp_pick(GLOW, 1.05 - d * 0.8 + (rng.random() - 0.5) * 0.25, x, y))
    for _ in range(6):                            # scintille
        c.put(rng.randint(24, 42), rng.randint(6, 22), GLOW[4])
    c.outline()
    return c


def alembic(seed):
    c = tile_canvas(seed)
    c.shade(Mask(T, T).rect(8, 34, 56, 42), BARK, vol=0.4, base=0.3)
    for lx in (10, 50):
        c.shade(Mask(T, T).rect(lx, 42, lx + 4, 58), BARK, vol=0.3, base=0.15)
    glass = [(20, 40, 44), (40, 70, 76), (70, 110, 110), (110, 150, 140), (170, 200, 190)]
    potion = [(30, 8, 30), (70, 20, 60), (110, 40, 90), (150, 70, 120), (190, 120, 160)]
    c.shade(Mask(T, T).ellipse(14, 16, 32, 34), glass, vol=0.8, base=0.15)
    c.shade(Mask(T, T).ellipse(16, 24, 30, 33), potion, vol=0.6, base=0.25)
    c.shade(Mask(T, T).line([(23, 16), (26, 6), (44, 14), (46, 22)], 2), glass, vol=0.3, base=0.5)
    c.shade(Mask(T, T).ellipse(40, 20, 52, 34), glass, vol=0.8, base=0.15)
    for (x, y) in ((18, 20), (42, 23)):
        c.put(x, y, glass[4])
    c.put(36, 30, GLOW[3]); c.put(36, 31, GLOW[2])                 # fiammella del fornello
    c.outline()
    return c


def stall(seed):
    """Bancarella 1x2 riquadri: tenda a strisce e mercante (sopra), banco con merci (sotto)."""
    W, H = T, 2 * T
    c = Canvas(W, H, seed=seed)
    for px in (4, 56):                            # pali
        c.shade(Mask(W, H).rect(px, 4, px + 4, 108), BARK, vol=0.3, base=0.2)
    # mercante dietro il banco (cappuccio rosso scuro, viso, barba, spalle)
    c.shade(Mask(W, H).ellipse(16, 52, 48, 100), RAMPS["red"], vol=0.6, base=0.2)
    c.shade(Mask(W, H).ellipse(25, 34, 39, 54), RAMPS["skin"], vol=0.7, base=0.25)
    hood = Mask(W, H).ellipse(22, 28, 42, 44)
    c.shade(hood, RAMPS["red"], vol=0.6, base=0.2)
    for x in (29, 35):
        c.put(x, 45, OUTLINE)
    c.shade(Mask(W, H).poly([(27, 48), (37, 48), (35, 57), (29, 57)]), RAMPS["hair"], vol=0.3, base=0.35)
    # tenda a strisce
    aw = Mask(W, H).poly([(0, 4), (63, 4), (63, 20), (0, 20)])
    for (x, y) in aw.pixels():
        ramp = RAMPS["red"] if (x // 8) % 2 else RAMPS["linen"]
        c.put(x, y, ramp_pick(ramp, 0.75 - (y - 4) / 30 + (hash_n(x, y, seed) - 0.5) * 0.15, x, y))
    for x in range(0, 64):                        # orlo smerlato
        if (x % 8) < 6:
            c.put(x, 21, (RAMPS["red"] if (x // 8) % 2 else RAMPS["linen"])[1])
    # banco con merci
    c.shade(Mask(W, H).rect(2, 80, 61, 110), BARK, vol=0.4, base=0.25,
            texture=lambda x, y: -0.25 if x % 10 == 0 else 0)
    c.shade(Mask(W, H).rect(0, 76, 63, 81), BARK, vol=0.3, base=0.45)
    for (x, r, ramp) in ((12, 5, RAMPS["red"]), (24, 4, RAMPS["gold"]), (40, 5, glass_r()), (52, 4, RAMPS["linen"])):
        c.shade(Mask(W, H).ellipse(x - r, 74 - 2 * r, x + r, 77), ramp, vol=0.7, base=0.2)
    c.outline()
    return c


def glass_r():
    return [(20, 40, 44), (40, 70, 76), (70, 110, 110), (110, 150, 140), (170, 200, 190)]


def chest(seed):
    c = tile_canvas(seed)
    body = Mask(T, T).rect(12, 30, 52, 54)
    c.shade(body, BARK, vol=0.4, base=0.3, texture=lambda x, y: -0.25 if y % 8 == 0 else 0)
    lid = Mask(T, T).ellipse(12, 18, 52, 40).rect(12, 29, 52, 31)
    c.shade(lid, BARK, vol=0.6, base=0.35)
    for x in (16, 47):                            # cerchiature di ferro
        c.shade(Mask(T, T).rect(x, 20, x + 2, 54), STONE[:5], vol=0.4, base=0.3)
    c.shade(Mask(T, T).rect(29, 30, 35, 38), RAMPS["gold"], vol=0.6, base=0.3)
    c.put(32, 35, OUTLINE)
    c.outline()
    return c


def tilled(seed):
    c = tile_canvas(seed)
    d = dirt_field(seed)
    for y in range(T):
        for x in range(T):
            ridge = (y % 16)
            v_off = 0.25 if ridge < 3 else -0.3 if ridge in (8, 9) else 0
            col = d(x, y)
            c.put(x, y, tuple(max(0, min(255, int(ch * (1 + v_off)))) for ch in col))
    return c


# ------------------------------------------------------------------------------------------- interni
FLOORW = [(26, 17, 10), (44, 30, 18), (64, 44, 27), (86, 60, 37), (106, 76, 48)]
SLATE = [(16, 18, 22), (30, 33, 38), (46, 50, 56), (64, 68, 74), (84, 88, 92)]


def wood_floor(seed):
    c = tile_canvas(seed)
    for y in range(T):
        for x in range(T):
            plank = y // 8
            seam = y % 8 == 7 or (x + plank * 23) % 40 == 0
            v = 0.45 + (hash_n(plank, (x + plank * 23) // 40, seed) - 0.5) * 0.3 + (hash_n(x // 3, y, seed) - 0.5) * 0.12
            if seam:
                v = 0.05
            c.put(x, y, ramp_pick(FLOORW, v, x, y))
    return c


def stone_floor(seed):
    c = tile_canvas(seed)
    for y in range(T):
        for x in range(T):
            sx, sy = x // 16, y // 16
            seam = x % 16 == 0 or y % 16 == 0
            v = 0.4 + (hash_n(sx, sy, seed) - 0.5) * 0.3 + (hash_n(x, y, seed) - 0.5) * 0.15
            c.put(x, y, STONE[0] if seam else ramp_pick(STONE, v, x, y))
    return c


def inner_wall(seed, shelf=False):
    """Parete di fondo vista di fronte: intonaco e travi, zoccolo scuro in basso."""
    c = timber_wall(seed, with_brace=False)
    for y in range(52, T):
        for x in range(T):
            c.put(x, y, ramp_pick(BARK, 0.35 + (hash_n(x, y, seed) - 0.5) * 0.2 - (y - 52) * 0.02, x, y))
    if shelf:
        c.shade(Mask(T, T).rect(6, 30, 58, 33), BARK, vol=0.3, base=0.45)
        rng = random.Random(seed)
        for bx in range(10, 56, 7):
            col = rng.choice((RAMPS["green"], RAMPS["red"], glass_r(), RAMPS["gold"]))
            h = rng.randint(7, 11)
            c.shade(Mask(T, T).rect(bx, 30 - h, bx + 4, 29), col, vol=0.6, base=0.25)
            c.put(bx + 1, 30 - h + 1, col[4])
    return c


def wall_top(seed):
    """Cima del muro vista dall'alto (lati e fondo delle stanze): travi scure."""
    c = tile_canvas(seed)
    for y in range(T):
        for x in range(T):
            v = 0.25 + (hash_n(x // 2, y // 8, seed) - 0.5) * 0.25
            if y % 16 == 0:
                v = 0.05
            c.put(x, y, ramp_pick(BARK, v, x, y))
    return c


def doorway(seed):
    """Soglia d'uscita nel muro in basso: assi chiare e luce che entra da fuori."""
    c = wood_floor(seed)
    for y in range(T):
        for x in range(T):
            if x < 10 or x > 53:
                c.put(x, y, ramp_pick(BARK, 0.25 + (hash_n(x, y, seed) - 0.5) * 0.2, x, y))
            elif y > 30:
                k = (y - 30) / 34
                col = c.get(x, y)
                c.put(x, y, tuple(min(255, int(v + (GLOW[3][i] - v) * k * 0.6)) for i, v in enumerate(col)))
    return c


def fireplace(seed):
    c = inner_wall(seed + 1)
    st = Mask(T, T).rect(8, 8, 56, 63)
    c.shade(st, STONE, vol=0.5, base=0.2, noise=0.2, texture=lambda x, y: -0.3 if y % 9 == 0 or (x + (y // 9) * 5) % 12 == 0 else 0)
    c.shade(Mask(T, T).rect(4, 4, 60, 10), BARK, vol=0.4, base=0.35)          # mensola
    hole = Mask(T, T).ellipse(16, 26, 48, 58).rect(16, 42, 48, 63)
    for (x, y) in hole.pixels():
        c.put(x, y, (12, 8, 6))
    fl = campfire(seed + 7)
    for y in range(T):
        for x in range(T):
            col = fl.get(x, y)
            if col and hole.has(x, min(63, y + 6)) and y + 8 < T:
                c.put(x, y + 8, col)
    return c


def furnace(seed):
    """Forno fusorio a cupola di mattoni con bocca accesa, comignolo e crogiolo."""
    c = tile_canvas(seed)
    rng = random.Random(seed)
    brick = [(30, 14, 10), (58, 26, 18), (88, 40, 26), (118, 58, 36), (146, 80, 52), (170, 108, 74)]
    c.shade(Mask(T, T).rect(14, 2, 26, 22), STONE, vol=0.5, base=0.15, noise=0.15)        # comignolo
    for y in range(0, 4):
        for x in range(16, 25):
            if rng.random() < 0.4: c.put(x, y, STONE[1])
    dome = Mask(T, T).ellipse(4, 12, 60, 70).rect(4, 40, 60, 60)
    c.shade(dome, brick, vol=0.75, base=0.1, noise=0.12,
            texture=lambda x, y: -0.35 if y % 7 == 0 or (x + (y // 7) * 6) % 13 == 0 else 0)
    c.shade(Mask(T, T).rect(2, 56, 62, 62), STONE, vol=0.4, base=0.2, noise=0.15)       # zoccolo
    mouth = Mask(T, T).ellipse(20, 30, 44, 54).rect(20, 42, 44, 56)
    for (x, y) in mouth.pixels():
        d = abs(x - 32) / 13 + abs(y - 48) / 16
        c.put(x, y, ramp_pick(GLOW, 1.1 - d * 0.7 + (rng.random() - 0.5) * 0.2, x, y))
    c.shade(Mask(T, T).ellipse(24, 46, 40, 56), STONE[:4], vol=0.6, base=0.0)             # crogiolo
    for (x, y) in ((28, 46), (31, 45), (35, 46)):
        c.put(x, y, GLOW[4]); c.put(x, y + 1, GLOW[3])
    arch = Mask(T, T).ellipse(17, 27, 47, 57)
    for (x, y) in arch.pixels():
        if not mouth.has(x, y) and y < 56:
            c.put(x, y, ramp_pick(STONE, 0.55 - (y - 27) * 0.01, x, y))
    for _ in range(5):                                                                    # scintille
        c.put(rng.randint(16, 26), rng.randint(0, 6), GLOW[4])
    c.outline()
    return c


def stairs_up(seed):
    """Scala di legno che sale nella parete di fondo: gradini che si stringono e si scuriscono verso l'alto,
    fiancate e corrimano, buio del piano di sopra in cima."""
    c = wood_floor(seed)
    for y in range(0, 14):                                                              # vano scuro in cima
        for x in range(8, 56):
            c.put(x, y, (10 + y // 3, 7 + y // 4, 5))
    steps = 6
    for k in range(steps):
        y0 = 12 + k * 9
        inset = (steps - k) * 1
        lit = 0.25 + k * 0.07
        c.shade(Mask(T, T).rect(10 + inset, y0, 53 - inset, y0 + 5), BARK, vol=0.3, base=lit,
                texture=lambda x, y: -0.12 if x % 11 == 0 else 0)                         # pedata
        for x in range(10 + inset, 54 - inset):
            c.put(x, y0 + 6, ramp_pick(BARK, lit - 0.2, x, y0))                            # alzata in ombra
            c.put(x, y0 + 7, ramp_pick(BARK, lit - 0.25, x, y0))
    for x0 in (4, 54):                                                                   # fiancate e corrimano
        c.shade(Mask(T, T).rect(x0, 6, x0 + 5, 63), BARK, vol=0.5, base=0.2)
        c.shade(Mask(T, T).rect(x0 + 1, 2, x0 + 4, 8), BARK, vol=0.4, base=0.45)
    c.outline()
    return c


def stairs_down(seed):
    """Botola con scala che scende: apertura scura nel pavimento, gradini che si perdono nel buio."""
    c = wood_floor(seed)
    c.shade(Mask(T, T).rect(6, 4, 57, 60), BARK, vol=0.3, base=0.12)                    # cornice
    for y in range(8, 57):
        for x in range(10, 54):
            c.put(x, y, (6, 4, 3))
    for k in range(5):
        y0 = 10 + k * 9
        lit = 0.55 - k * 0.1
        c.shade(Mask(T, T).rect(12 + k, y0, 51 - k, y0 + 4), BARK, vol=0.3, base=lit,
                texture=lambda x, y: -0.1 if x % 9 == 0 else 0)
    for x0 in (6, 52):                                                                   # pomelli del corrimano
        c.shade(Mask(T, T).ellipse(x0, 0, x0 + 6, 8), BARK, vol=0.6, base=0.45)
    return c


def counter(seed):
    c = tile_canvas(seed)
    c.shade(Mask(T, T).rect(0, 20, 63, 60), BARK, vol=0.4, base=0.25, texture=lambda x, y: -0.25 if x % 12 == 0 else 0)
    c.shade(Mask(T, T).rect(0, 14, 63, 22), BARK, vol=0.3, base=0.5)
    for (x, ramp) in ((14, RAMPS["linen"]), (40, RAMPS["gold"])):                    # boccali
        c.shade(Mask(T, T).rect(x, 4, x + 7, 15), ramp, vol=0.6, base=0.3)
        c.put(x + 8, 8, ramp[1]); c.put(x + 9, 9, ramp[1]); c.put(x + 8, 11, ramp[1])
    return c


def barrels(seed):
    c = tile_canvas(seed)
    for (x0, y0) in ((6, 22), (32, 18)):
        m = Mask(T, T).ellipse(x0, y0, x0 + 26, y0 + 40)
        c.shade(m, BARK, vol=0.7, base=0.2, texture=lambda x, y: -0.15 if x % 5 == 0 else 0)
        for yy in (y0 + 9, y0 + 30):
            for x in range(x0 + 2, x0 + 25):
                if m.has(x, yy):
                    c.put(x, yy, STONE[1]); c.put(x, yy + 1, STONE[3])
        c.shade(Mask(T, T).ellipse(x0 + 3, y0 + 1, x0 + 23, y0 + 9), BARK, vol=0.3, base=0.5)
    c.outline()
    return c


def table(seed):
    c = tile_canvas(seed)
    for (x, y) in ((8, 40), (48, 40), (28, 54)):                                     # sgabelli
        c.shade(Mask(T, T).ellipse(x - 6, y - 4, x + 6, y + 4), BARK, vol=0.5, base=0.3)
    c.shade(Mask(T, T).ellipse(12, 16, 52, 44), BARK, vol=0.5, base=0.35,
            texture=lambda x, y: -0.15 if y % 7 == 0 else 0)
    c.shade(Mask(T, T).rect(24, 22, 30, 30), RAMPS["linen"], vol=0.5, base=0.3)      # boccale
    c.shade(Mask(T, T).ellipse(34, 26, 44, 32), RAMPS["bone"], vol=0.5, base=0.2)     # piatto
    c.outline()
    return c


def bed(seed):
    c = tile_canvas(seed)
    c.shade(Mask(T, T).rect(10, 2, 54, 62), BARK, vol=0.4, base=0.25)
    c.shade(Mask(T, T).rect(13, 6, 51, 58), RAMPS["linen"], vol=0.5, base=0.3)
    c.shade(Mask(T, T).ellipse(18, 8, 46, 20), RAMPS["linen"], vol=0.6, base=0.5)     # cuscino
    c.shade(Mask(T, T).rect(13, 26, 51, 58), RAMPS["red"], vol=0.5, base=0.25,
            texture=lambda x, y: 0.1 if (x // 6 + y // 6) % 2 else -0.05)              # coperta
    c.outline()
    return c


def altar(seed):
    c = tile_canvas(seed)
    c.shade(Mask(T, T).rect(8, 24, 56, 60), STONE, vol=0.5, base=0.25)
    c.shade(Mask(T, T).rect(4, 18, 60, 26), RAMPS["linen"], vol=0.4, base=0.45)
    c.shade(Mask(T, T).rect(28, 30, 36, 54), RAMPS["red"], vol=0.4, base=0.3)
    for x in (14, 50):                                                                 # candele
        c.shade(Mask(T, T).rect(x - 2, 6, x + 2, 18), RAMPS["bone"], vol=0.5, base=0.4)
        c.put(x, 4, GLOW[4]); c.put(x, 5, GLOW[3]); c.put(x - 1, 5, GLOW[2])
    c.shade(Mask(T, T).rect(31, 2, 33, 16), RAMPS["gold"], vol=0.3, base=0.5)           # croce
    c.shade(Mask(T, T).rect(26, 6, 38, 8), RAMPS["gold"], vol=0.3, base=0.5)
    c.outline()
    return c


def candelabra(seed):
    c = tile_canvas(seed)
    c.shade(Mask(T, T).rect(30, 20, 33, 58), RAMPS["gold"], vol=0.4, base=0.3)
    c.shade(Mask(T, T).ellipse(22, 54, 42, 62), RAMPS["gold"], vol=0.5, base=0.25)
    c.shade(Mask(T, T).line([(20, 20), (32, 28), (44, 20)], 2), RAMPS["gold"], vol=0.3, base=0.4)
    for x in (20, 32, 44):
        c.shade(Mask(T, T).rect(x - 1, 12, x + 1, 19), RAMPS["bone"], vol=0.3, base=0.5)
        c.put(x, 10, GLOW[4]); c.put(x, 11, GLOW[3])
    c.outline()
    return c


def rug(seed):
    c = wood_floor(58)
    m = Mask(T, T).rect(4, 4, 59, 59)
    for (x, y) in m.pixels():
        border = x < 9 or x > 54 or y < 9 or y > 54
        pat = ((x - 32) ** 2 + (y - 32) ** 2) // 60 % 3
        ramp = RAMPS["gold"] if border else RAMPS["red"]
        c.put(x, y, ramp_pick(ramp, (0.25 if border else 0.3 + pat * 0.12) + (hash_n(x, y, seed) - 0.5) * 0.15, x, y))
    return c


def pew(seed):
    c = tile_canvas(seed)
    c.shade(Mask(T, T).rect(2, 26, 61, 40), BARK, vol=0.4, base=0.3)
    c.shade(Mask(T, T).rect(2, 12, 61, 20), BARK, vol=0.4, base=0.25)
    for x in (4, 58):
        c.shade(Mask(T, T).rect(x, 12, x + 3, 50), BARK, vol=0.3, base=0.2)
    c.outline()
    return c


def stone_door(seed):
    c = stone_wall(seed)
    m = Mask(T, T).rect(18, 22, 45, 63).ellipse(18, 10, 45, 34)
    c.shade(m, BARK, vol=0.3, base=0.2, texture=lambda x, y: -0.3 if x % 7 == 0 else 0)
    for (x, y) in m.pixels():
        if not m.has(x - 2, y) or not m.has(x + 2, y) or not m.has(x, y - 2):
            c.put(x, y, STONE[3])
    c.put(40, 42, RAMPS["gold"][3])
    return c


def stained_window(seed):
    c = stone_wall(seed)
    m = Mask(T, T).rect(22, 24, 41, 54).ellipse(22, 12, 41, 34)
    cols = [(150, 30, 30), (40, 60, 150), (190, 150, 40), (40, 120, 60)]
    for (x, y) in m.pixels():
        if not m.has(x - 2, y) or not m.has(x + 2, y) or not m.has(x, y - 2) or not m.has(x, y + 2):
            c.put(x, y, STONE[1])
        elif x % 6 == 0 or y % 7 == 0:
            c.put(x, y, OUTLINE)
        else:
            col = cols[((x // 6) + (y // 7)) % 4]
            k = 0.8 + hash_n(x, y, seed) * 0.4
            c.put(x, y, tuple(min(255, int(v * k)) for v in col))
    return c


def slate_roof(seed):
    W, H = 3 * T, 2 * T
    c = Canvas(W, H, seed=seed)
    m = Mask(W, H).poly([(6, 8), (W - 7, 8), (W - 1, H - 4), (0, H - 4)])
    for (x, y) in m.pixels():
        row = (y - 8) // 7
        off = (row % 2) * 6
        seam = (y - 8) % 7 == 6 or (x + off) % 12 == 0
        v = 0.25 + (y / H) * 0.3 + (hash_n((x + off) // 12, row, seed) - 0.5) * 0.3
        c.put(x, y, SLATE[0] if seam else ramp_pick(SLATE, v, x, y))
    for x in range(6, W - 6):
        for y in range(4, 10):
            c.put(x, y, ramp_pick(STONE, 0.5 - (y - 4) * 0.05, x, y))
    c.outline()
    return c


def build_tileset():
    img = new_sheet(COLS * T, 11 * T)
    tiles = {}
    g = grass_field(1)
    tiles[1] = tile_canvas(1); fill(tiles[1], g)
    tiles[2] = trunk(2)
    cr = crown(3)
    parts = {(1, 1): 3, (0, 0): 9, (1, 0): 10, (2, 0): 11, (0, 1): 12, (2, 1): 13, (0, 2): 14, (1, 2): 15, (2, 2): 16}
    for (px, py), idx in parts.items():
        t = tile_canvas(idx)
        for y in range(T):
            for x in range(T):
                t.put(x, y, cr.get(px * T + x, py * T + y))
        tiles[idx] = t
    tiles[4] = tile_canvas(4); fill(tiles[4], grass_field(4, MEADOW, blades=120))
    tiles[5] = tile_canvas(5); fill(tiles[5], dirt_field(5))
    tiles[6] = cobble(6)
    tiles[7] = scatter(g, 7, "flowers")
    tiles[8] = scatter(g, 8, "stones")
    m = grass_field(4, MEADOW, blades=120)
    tiles[27] = scatter(m, 27, "flowers")
    tiles[28] = scatter(m, 28, "stones")
    for i, sd in ((29, 91), (30, 92)):
        tiles[i] = tile_canvas(i); fill(tiles[i], grass_field(1, marks_seed=sd))
    for i, sd in ((31, 93), (32, 94)):
        tiles[i] = tile_canvas(i); fill(tiles[i], grass_field(4, MEADOW, blades=120, marks_seed=sd))
    tiles[17] = water(17)
    tiles[33] = stone_wall(33)
    tiles[34] = timber_wall(34)
    tiles[35] = door(35)
    tiles[36] = window(36)
    for i in (34, 35, 36):
        eave_shadow(tiles[i])
    rf = roof(37)
    for k in range(6):
        t = tile_canvas(37 + k)
        ox, oy = (k % 3) * T, (k // 3) * T
        for y in range(T):
            for x in range(T):
                t.put(x, y, rf.get(ox + x, oy + y))
        tiles[37 + k] = t
    for i, sd in enumerate(("N", "S", "W", "E", "NW", "NE", "SW", "SE")):
        tiles[43 + i] = shore(43 + i, sd)
    tiles[51] = workbench(51)
    tiles[52] = campfire(52)
    tiles[53] = alembic(53)
    st = stall(54)
    for k, idx in ((0, 54), (1, 55)):
        t = tile_canvas(idx)
        for y in range(T):
            for x in range(T):
                t.put(x, y, st.get(x, k * T + y))
        tiles[idx] = t
    tiles[56] = chest(56)
    tiles[57] = tilled(57)
    tiles[58] = wood_floor(58)
    tiles[59] = inner_wall(59)
    tiles[60] = wall_top(60)
    tiles[61] = doorway(61)
    tiles[62] = fireplace(62)
    tiles[63] = counter(63)
    tiles[64] = barrels(64)
    tiles[65] = table(65)
    tiles[66] = bed(66)
    tiles[67] = inner_wall(67, shelf=True)
    tiles[68] = altar(68)
    tiles[69] = stone_floor(69)
    tiles[70] = candelabra(70)
    tiles[71] = rug(71)
    tiles[72] = pew(72)
    tiles[73] = stone_door(73)
    tiles[74] = stained_window(74)
    sr = slate_roof(75)
    for k in range(6):
        t = tile_canvas(75 + k)
        ox, oy = (k % 3) * T, (k // 3) * T
        for y in range(T):
            for x in range(T):
                t.put(x, y, sr.get(ox + x, oy + y))
        tiles[75 + k] = t
    tiles[81] = furnace(81)
    tiles[82] = stairs_up(82)
    tiles[83] = stairs_down(83)
    tiles[18] = tuft(18)
    tiles[19] = tombstone(19)
    tiles[20] = bones(20)
    tiles[21] = mushrooms(21)
    tiles[22] = dead_bush(22)
    for i, sd in enumerate("NSWE"):
        tiles[23 + i] = fringe(23 + i, sd)
    for idx, t in tiles.items():
        i = idx - 1
        t.paste_into(img, (i % COLS) * T, (i // COLS) * T)
    return img
