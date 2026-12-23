"""artlib.py - primitive di pixel art per gli asset di altworld (solo PIL, niente numpy).

Le parti si disegnano come maschere (poligoni, ellissi), poi vengono ombreggiate con una rampa di colori:
volume dato dalla distanza dal bordo della maschera, luce da in alto a sinistra, retinatura ordinata e
rumore per l'aspetto "sporco" dei fogli di Diablo. Il colore chiave e' il magenta.
"""
import random
from PIL import Image, ImageDraw

KEY = (255, 0, 255)
OUTLINE = (16, 11, 9)
SOFT_OUTLINE = True        # bordi morbidi (colore vicino scurito) invece del tratto scuro uniforme

BAYER4 = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]

# Rampe dal piu' scuro al piu' chiaro: toni spenti e caldi, come la tavolozza di Diablo.
RAMPS = {
    "skin":    [(58, 34, 26), (106, 68, 50), (150, 106, 78), (188, 144, 110), (218, 178, 142)],
    "hair":    [(10, 8, 8), (22, 18, 15), (36, 28, 22), (52, 40, 30), (70, 54, 40)],
    "leather": [(22, 15, 11), (44, 30, 20), (68, 47, 30), (94, 66, 42), (120, 88, 58)],
    "wool":    [(16, 16, 18), (30, 29, 32), (46, 44, 46), (64, 60, 60), (82, 76, 72)],
    "dleather": [(14, 10, 8), (28, 20, 15), (44, 31, 22), (62, 44, 30), (80, 58, 40)],
    "mail":    [(20, 20, 22), (44, 45, 48), (72, 73, 76), (106, 106, 106), (146, 144, 138)],
    "steel":   [(22, 23, 26), (50, 52, 56), (84, 86, 90), (126, 128, 128), (180, 178, 168)],
    "red":     [(26, 8, 8), (52, 14, 12), (82, 22, 18), (112, 34, 26), (138, 54, 38)],
    "cloak":   [(12, 12, 14), (24, 24, 28), (38, 37, 42), (54, 52, 56), (70, 66, 68)],
    "green":   [(14, 18, 10), (28, 36, 20), (44, 54, 30), (62, 72, 40), (82, 90, 52)],
    "linen":   [(40, 34, 26), (74, 64, 48), (108, 94, 70), (140, 124, 94), (168, 152, 118)],
    "gold":    [(40, 26, 8), (84, 58, 18), (130, 96, 34), (176, 140, 60), (214, 186, 104)],
    "wood":    [(20, 13, 9), (40, 27, 18), (62, 42, 27), (84, 59, 38), (106, 77, 50)],
    "fur":     [(22, 20, 18), (48, 44, 40), (78, 72, 64), (110, 102, 90), (146, 136, 120)],
    "pale":    [(60, 56, 50), (96, 90, 80), (132, 124, 108), (164, 156, 136), (190, 182, 160)],
    "bone":    [(48, 42, 32), (92, 84, 66), (136, 126, 102), (176, 166, 138), (208, 200, 172)],
}


def hash01(x, y, seed):
    """Rumore bianco deterministico per pixel, in 0..1."""
    h = (x * 374761393 + y * 668265263 + seed * 2147483647) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def ramp_pick(ramp, v, x, y, dither=True):
    """v in 0..1 -> colore della rampa, con retinatura ordinata 4x4 tra due gradini."""
    n = len(ramp)
    f = max(0.0, min(0.999, v)) * (n - 1)
    i = int(f)
    frac = f - i
    if dither and i + 1 < n and frac * 16 > BAYER4[y & 3][x & 3] + 0.5:
        i += 1
    elif not dither and frac > 0.5 and i + 1 < n:
        i += 1
    return ramp[i]


class Mask:
    """Insieme di pixel (bitmap 'L' di PIL) con utilita' di disegno."""

    def __init__(self, w, h):
        self.w, self.h = w, h
        self.img = Image.new("L", (w, h), 0)
        self.d = ImageDraw.Draw(self.img)

    def poly(self, pts):
        self.d.polygon([(round(x), round(y)) for x, y in pts], fill=255)
        return self

    def ellipse(self, x0, y0, x1, y1):
        self.d.ellipse([round(x0), round(y0), round(x1), round(y1)], fill=255)
        return self

    def rect(self, x0, y0, x1, y1):
        self.d.rectangle([round(x0), round(y0), round(x1), round(y1)], fill=255)
        return self

    def line(self, pts, width):
        self.d.line([(round(x), round(y)) for x, y in pts], fill=255, width=width, joint="curve")
        for x, y in pts:
            r = width / 2
            if width < 3:
                continue
            self.d.ellipse([x - r + 0.5, y - r + 0.5, x + r - 0.5, y + r - 0.5], fill=255)
        return self

    def has(self, x, y):
        return 0 <= x < self.w and 0 <= y < self.h and self.img.getpixel((x, y)) > 127

    def pixels(self):
        px = self.img.load()
        return [(x, y) for y in range(self.h) for x in range(self.w) if px[x, y] > 127]


def distance_map(mask, pts):
    """Distanza (passi a 8 vicini) dal bordo della maschera per ogni pixel interno."""
    inside = set(pts)
    dist = {}
    frontier = []
    for (x, y) in pts:
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            if (x + dx, y + dy) not in inside:
                dist[(x, y)] = 1
                frontier.append((x, y))
                break
    d = 1
    while frontier:
        d += 1
        nxt = []
        for (x, y) in frontier:
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    q = (x + dx, y + dy)
                    if q in inside and q not in dist:
                        dist[q] = d
                        nxt.append(q)
        frontier = nxt
    return dist


class Canvas:
    """Immagine RGB con colore chiave e z-buffer per parte."""

    def __init__(self, w, h, seed=1):
        self.w, self.h = w, h
        self.px = [[None] * w for _ in range(h)]
        self.seed = seed
        self.rng = random.Random(seed)

    def put(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y][x] = c

    def get(self, x, y):
        if 0 <= x < self.w and 0 <= y < self.h:
            return self.px[y][x]
        return None

    def shade(self, mask, ramp, light=(-0.6, -0.8), vol=0.55, base=0.18, noise=0.10, radius=None,
              texture=None, rim=True):
        """Riempie la maschera ombreggiandola come un volume."""
        pts = mask.pixels()
        if not pts:
            return
        dist = distance_map(mask, pts)
        xs = [p[0] for p in pts]
        ys = [p[1] for p in pts]
        cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
        hw, hh = max(1, (max(xs) - min(xs)) / 2), max(1, (max(ys) - min(ys)) / 2)
        R = radius or max(1.5, min(hw, hh) * 0.9)
        lx, ly = light
        for (x, y) in pts:
            dn = min(1.0, (dist[(x, y)] - 0.5) / R)
            curv = 1 - (1 - dn) ** 2
            dirl = -(lx * (x - cx) / hw + ly * (y - cy) / hh) * 0.5   # -1..1 verso la luce
            # bordo verso la luce: piu' chiaro; bordo in ombra: piu' scuro
            v = base + vol * curv * 0.6 + 0.35 * dirl * (0.5 + 0.5 * (1 - dn))
            if rim and dist[(x, y)] == 1 and dirl < -0.1:
                v -= 0.15
            v += (hash01(x, y, self.seed) - 0.5) * noise   # per pixel: stessi valori a ogni disegno
            if texture:
                v += texture(x, y)
            self.put(x, y, ramp_pick(ramp, v, x, y))

    def flat(self, mask, color):
        for (x, y) in mask.pixels():
            self.put(x, y, color)

    def outline(self, color=OUTLINE, only_outer=True):
        """Bordo attorno alla sagoma (i pixel vuoti accanto a pixel pieni; l'ombra a terra no). Con SOFT_OUTLINE
        il bordo non e' un tratto nero da fumetto ma il colore vicino molto scurito (sagome dipinte, stile gotico)."""
        SHADOW = (10, 12, 8)
        add = []
        for y in range(self.h):
            for x in range(self.w):
                if self.px[y][x] is not None:
                    continue
                near = []
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    n = self.get(x + dx, y + dy)
                    if n is not None and n != color and n != SHADOW:
                        near.append(n)
                if near:
                    add.append((x, y, near))
        for x, y, near in add:
            if SOFT_OUTLINE and color == OUTLINE:
                k = len(near)
                r, g, b = (sum(n[i] for n in near) / k for i in range(3))
                self.px[y][x] = (int(r * 0.32 + 6), int(g * 0.30 + 5), int(b * 0.28 + 4))
            else:
                self.px[y][x] = color

    def darken_edges(self, amount=0.55):
        """Scurisce i pixel della sagoma che confinano con il vuoto (contorno 'morbido' alla Diablo)."""
        ch = []
        for y in range(self.h):
            for x in range(self.w):
                c = self.px[y][x]
                if c is None:
                    continue
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    if self.get(x + dx, y + dy) is None:
                        ch.append((x, y, tuple(int(v * amount) for v in c)))
                        break
        for x, y, c in ch:
            self.px[y][x] = c

    def paste_into(self, img, ox, oy, mirror=False):
        for y in range(self.h):
            for x in range(self.w):
                c = self.px[y][self.w - 1 - x if mirror else x]
                if c is not None:
                    if c == KEY:
                        c = (254, 0, 254)
                    img.putpixel((ox + x, oy + y), c)


def new_sheet(w, h):
    return Image.new("RGB", (w, h), KEY)


def preview(img, path, scale=4, bg=(60, 70, 60)):
    """Anteprima ingrandita con il magenta sostituito da uno sfondo neutro."""
    im = img.copy()
    px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            if px[x, y] == KEY:
                px[x, y] = bg
    im.resize((im.width * scale, im.height * scale), Image.NEAREST).save(path)
