"""art_chars.py - personaggi in stile Diablo 1 (fogli 4 direzioni x 3 frame, riquadro 64x128).

Ordine delle righe: su (schiena), giu' (fronte), destra, sinistra. Frame 0 fermo, 1 e 2 passo.
La sinistra e' la destra con la geometria specchiata, ma la luce resta da in alto a sinistra.
"""
from artlib import Canvas, Mask, RAMPS, OUTLINE, ramp_pick

FW, FH = 64, 128
UP, DOWN, RIGHT, LEFT = 0, 1, 2, 3
G = 124                                  # suola: il personaggio poggia in fondo al riquadro

# Corpo base del giocatore: tunica di lino, brache di lana, scarpe basse, mani nude. Ogni pezzo
# d'equipaggiamento cambia alcune voci; lo strato del paperdoll e' la differenza tra corpo base e corpo vestito.
BASE = dict(cloak=None, torso="linen", tabard=None, pants="wool", boots="dleather", boots_h=6, gloves=None,
            hair="hair", skin="skin", beard=True, pauldron=None, hood=None, skirt="linen", kneeguard=None,
            shield=False, weapon=False)
# Metallo dei pezzi in grigio puro (r = g = b, nessun'altra rampa lo usa): il client lo tinge nel materiale
# indossato (rame, ottone, oro...); il cuoio ha fogli propri (<pezzo>_leather.bmp).
RAMPS["msteel"] = [(v, v, v) for v in (22, 50, 85, 125, 178)]
RAMPS["mmail"] = [(v, v, v) for v in (20, 44, 72, 106, 146)]
ITEMS = {
    "chest":     dict(torso="mmail", tabard="red", cloak="cloak", skirt="leather"),
    "pants":     dict(pants="dleather", kneeguard="msteel"),
    "boots":     dict(boots="msteel", boots_h=13),
    "gloves":    dict(gloves="msteel"),
    "pauldrons": dict(pauldron="msteel"),
    "shield":    dict(shield=True),
    "weapon":    dict(weapon=True),
}
ITEMS_LEATHER = {
    "chest":     dict(torso="leather", tabard=None, cloak=None, skirt="dleather"),
    "pants":     dict(pants="leather", kneeguard="dleather"),
    "boots":     dict(boots="leather", boots_h=13),
    "gloves":    dict(gloves="dleather"),
    "pauldrons": dict(pauldron="dleather"),
}
WARRIOR = dict(BASE)
for _it in ("chest", "pants", "boots", "gloves", "pauldrons"):
    WARRIOR.update(ITEMS[_it])
MERC = dict(BASE, cloak="green", torso="linen", pants="leather", boots="dleather", boots_h=13, gloves="dleather",
            beard=False, hood="green", vest="leather", skirt="leather")


class Pose:
    def __init__(self, d, f):
        self.d, self.f = d, f
        self.flip = d == LEFT
        self.side = d in (LEFT, RIGHT)
        self.atk = f - 2 if f >= 3 else 0                   # frame 3: carica, 4: fendente
        self.bob = 0 if f == 0 or self.atk else 1
        self.s = 0 if f == 0 or self.atk == 1 else (1 if f in (1, 4) else -1)   # +1: gamba sinistra (o vicina) avanti

    def X(self, x):
        return FW - 1 - x if self.flip else x

    def P(self, pts):
        return [(self.X(x), y + self.bob) for x, y in pts]

    def mask(self):
        return Mask(FW, FH)


def limb(pose, pts, width):
    return pose.mask().line(pose.P(pts), width)


def ell(pose, x0, y0, x1, y1):
    a, b = pose.X(x0), pose.X(x1)
    return pose.mask().ellipse(min(a, b), y0 + pose.bob, max(a, b), y1 + pose.bob)


def poly(pose, pts):
    return pose.mask().poly(pose.P(pts))


def dark(ramp, k=1):
    r = RAMPS[ramp]
    return [r[0]] * k + r[:len(r) - k]


def mail_tex(x, y):
    return 0.10 if (x + (y // 2)) % 2 == 0 and y % 2 == 0 else -0.06


def cloth_tex(x, y):
    return 0.06 if (x * 7 + y * 3) % 11 == 0 else 0.0


# ---------------------------------------------------------------------------------------------------- arti
def legs(c, p, st):
    """Gambe e stivali. Ritorna nulla: disegna direttamente."""
    pants, boots = RAMPS[st["pants"]], RAMPS[st["boots"]]
    if not p.side:
        for k, hx in ((-1, 27.5), (1, 36.5)):            # k=-1 gamba a sinistra dello schermo
            fwd = p.s * (-k if p.d == DOWN else k)        # +1 se questo piede e' avanti verso chi guarda
            foot_y = G - 4 + (2 if fwd > 0 else -3 if fwd < 0 else 0)
            knee_y = 104 + (1 if fwd > 0 else -2 if fwd < 0 else 0)
            ax = hx + k * 0.5
            bh = st["boots_h"]
            c.shade(limb(p, [(hx, 86), (hx + k * 0.5, knee_y), (ax, foot_y - min(8, bh - 1))], 8), pants,
                    vol=0.5, base=0.15)
            if st["kneeguard"] and p.d == DOWN:
                c.shade(ell(p, hx + k * 0.5 - 4, knee_y - 4, hx + k * 0.5 + 4, knee_y + 3), RAMPS[st["kneeguard"]],
                        vol=0.8, base=0.2)
            bm = limb(p, [(ax, foot_y - bh), (ax, foot_y - 2)], 9)
            if p.d == DOWN:
                bm.ellipse(p.X(ax) - 4.5, foot_y - 4 + p.bob, p.X(ax) + 4.5, foot_y + 2 + p.bob)
            c.shade(bm, boots, vol=0.5, base=0.15)
            if bh > 8:                                    # risvolto dello stivale alto
                cuff = limb(p, [(ax - 4, foot_y - bh - 1), (ax + 4, foot_y - bh - 1)], 3)
                c.shade(cuff, dark(st["boots"]) if p.d == UP else boots, vol=0.2, base=0.45, noise=0.05)
    else:
        # vista di lato: gamba lontana (piu' scura) e vicina; passo come apertura delle gambe
        for near in (0, 1):
            sgn = (1 if near else -1) * p.s
            fx = 32 + 7 * sgn
            kx = 32 + 4 * sgn
            foot_y = G - 4 - (1 if sgn < 0 else 0)
            ramp_p = pants if near else dark(st["pants"])
            ramp_b = boots if near else dark(st["boots"])
            bh = st["boots_h"]
            c.shade(limb(p, [(32, 86), (kx, 104), (fx - 1 * sgn, foot_y - min(8, bh - 1))], 8), ramp_p,
                    vol=0.5, base=0.15)
            if st["kneeguard"]:
                c.shade(ell(p, kx - 2, 100, kx + 5, 107), RAMPS[st["kneeguard"]] if near else dark(st["kneeguard"]),
                        vol=0.8, base=0.2)
            bm = limb(p, [(fx - sgn * bh / 12, foot_y - bh), (fx, foot_y - 2)], 8)
            bm.ellipse(min(p.X(fx - 2), p.X(fx + 6)), foot_y - 3 + p.bob, max(p.X(fx - 2), p.X(fx + 6)),
                       foot_y + 2 + p.bob)
            c.shade(bm, ramp_b, vol=0.5, base=0.15)


# Braccio della spada nei frame d'attacco: spalla, gomito, mano e vettore mano -> punta della lama.
ATTACK = {
    (DOWN, 1): ((19, 51, 13, 45, 15, 36), (8, -26)),   (DOWN, 2): ((19, 51, 18, 63, 22, 73), (-15, 21)),
    (UP, 1):   ((45, 51, 51, 45, 49, 36), (-8, -26)),  (UP, 2):   ((45, 51, 47, 63, 43, 73), (15, 21)),
    ("side", 1): ((33, 51, 27, 47, 22, 41), (-14, -22)), ("side", 2): ((33, 51, 40, 58, 47, 60), (24, 8)),
}


def weapon_arm(p, which, far):
    if not p.side:
        return which == (-1 if p.d == DOWN else 1)
    return far == (p.d == LEFT)


def attack_pose(p):
    return ATTACK[("side" if p.side else p.d, p.atk)]


def arm_geom(p, which, far=False):
    """Spalla, gomito e mano (coordinate non specchiate) del braccio indicato."""
    if p.atk and weapon_arm(p, which, far):
        return attack_pose(p)[0]
    if not p.side:
        sx = 32 + which * 13
        swing = p.s * which * (1 if p.d == DOWN else -1)      # braccio opposto alla gamba
        return sx, 51, sx + which * 1.5, 66 - swing * 1, sx + which * 0.5 - swing * 0.5, 84 + swing * 2
    sgn = (-1 if far else 1) * p.s
    sx = 33
    return sx, 51, sx + 2 * sgn, 66, sx + 7 * sgn, 83 - abs(sgn) * 1


def arm(c, p, st, which, far=False):
    """which=-1 braccio a sinistra dello schermo, +1 a destra (vista frontale/dorsale); di lato: vicino."""
    sleeve = RAMPS[st["torso"]] if not far else dark(st["torso"])
    hand = st["gloves"] or st["skin"]
    glove = RAMPS[hand] if not far else dark(hand)
    fore = glove if st["gloves"] else sleeve
    tex = mail_tex if st["torso"] in ("mail", "mmail") else cloth_tex
    sx, sy, ex, ey, hx, hy = arm_geom(p, which, far)
    c.shade(limb(p, [(sx, sy), (ex, ey)], 8), sleeve, texture=tex, vol=0.5)
    c.shade(limb(p, [(ex, ey), (hx, hy - 3)], 7), fore, vol=0.5, texture=None if st["gloves"] else tex)
    c.shade(ell(p, hx - 3.5, hy - 3, hx + 3.5, hy + 3), glove, vol=0.6, base=0.25)


def cloak_back(c, p, st):
    """Mantello dietro il corpo (sporge ai lati nella vista frontale, dietro la schiena di lato)."""
    if not st["cloak"]:
        return
    r = RAMPS[st["cloak"]]
    if p.d == DOWN:
        c.shade(poly(p, [(20, 47), (44, 47), (49, 70), (51, 104), (13, 104), (15, 70)]), dark(st["cloak"]),
                vol=0.3, base=0.1, texture=fold_tex)
    elif p.side:
        sway = -p.s if p.f else 0
        c.shade(poly(p, [(30, 46), (35, 48), (31, 80), (28, 104), (17 + sway, 104), (19, 80), (24, 52)]), r,
                vol=0.4, base=0.12, texture=fold_tex)


def fold_tex(x, y):
    return 0.12 if x % 6 in (0, 1) else -0.04 if x % 6 == 3 else 0


def cloak_front(c, p, st):
    """Nella vista dorsale il mantello copre schiena e gambe fino al ginocchio."""
    if not st["cloak"] or p.d != UP:
        return
    sway = p.s
    c.shade(poly(p, [(21, 46), (43, 46), (47, 66), (50 + sway, 106), (14 + sway, 106), (17, 66)]),
            RAMPS[st["cloak"]], vol=0.45, base=0.12, texture=fold_tex)
    # orlo strappato
    for x in range(15, 50):
        if (x * 5) % 7 < 2:
            c.put(p.X(x + sway), 106 + p.bob, None)


def torso(c, p, st):
    tr = RAMPS[st["torso"]]
    tex = mail_tex if st["torso"] in ("mail", "mmail") else cloth_tex
    if not p.side:
        c.shade(poly(p, [(21, 47), (43, 47), (45, 53), (42, 66), (41, 80), (23, 80), (22, 66), (19, 53)]), tr,
                texture=tex, vol=0.6)
        # falda del giaco sui fianchi
        c.shade(poly(p, [(23, 79), (41, 79), (43, 93), (21, 93)]), RAMPS[st["skirt"]], vol=0.35, base=0.2,
                texture=cloth_tex)
    else:
        c.shade(poly(p, [(27, 47), (38, 47), (41, 56), (40, 68), (38, 80), (26, 80), (25, 62)]), tr,
                texture=tex, vol=0.6)
        c.shade(poly(p, [(26, 79), (39, 79), (41, 92), (24, 92)]), RAMPS[st["skirt"]], vol=0.35, base=0.2,
                texture=cloth_tex)
    if st.get("vest"):
        v = RAMPS[st["vest"]]
        if p.d == DOWN:
            c.shade(poly(p, [(21, 48), (28, 48), (31, 80), (23, 80), (21, 60)]), v, vol=0.4)
            c.shade(poly(p, [(36, 48), (43, 48), (43, 60), (41, 80), (33, 80)]), v, vol=0.4)
        elif p.d == UP:
            c.shade(poly(p, [(21, 47), (43, 47), (44, 60), (41, 80), (23, 80), (20, 60)]), v, vol=0.5)
        else:
            c.shade(poly(p, [(26, 48), (34, 48), (36, 80), (26, 80), (25, 62)]), v, vol=0.4)
    if st["tabard"] and p.d != UP:
        t = RAMPS[st["tabard"]]
        if p.d == DOWN:
            m = poly(p, [(26, 51), (38, 51), (39, 80), (38, 98), (26, 98), (25, 80)])
            c.shade(m, t, vol=0.4, base=0.2, texture=cloth_tex)
            # bordo scuro e croce sbiadita
            for y in range(51, 99):
                for x in (26, 38):
                    if c.get(p.X(x), y + p.bob) is not None:
                        c.put(p.X(x), y + p.bob, t[0])
            for y in range(58, 72):
                c.put(p.X(32), y + p.bob, RAMPS["linen"][2])
            for x in range(29, 36):
                c.put(p.X(x), 62 + p.bob, RAMPS["linen"][2])
        else:
            c.shade(poly(p, [(34, 51), (39, 51), (40, 80), (39, 98), (34, 98)]), t, vol=0.4, base=0.2)
    # cintura con fibbia
    bx0, bx1 = (23, 41) if not p.side else (26, 39)
    c.shade(poly(p, [(bx0, 78), (bx1, 78), (bx1, 82), (bx0, 82)]), RAMPS["dleather"], vol=0.2, base=0.3)
    if p.d == DOWN:
        for x in range(30, 35):
            for y in range(78, 83):
                if x in (30, 34) or y in (78, 82):
                    c.put(p.X(x), y + p.bob, ramp_pick(RAMPS["gold"], 0.75 - 0.1 * (y - 78), x, y))
    elif p.side:
        for y in range(78, 83):
            c.put(p.X(38), y + p.bob, RAMPS["gold"][3])
    # spallacci
    if st["pauldron"]:
        pr = RAMPS[st["pauldron"]]
        if not p.side:
            c.shade(ell(p, 15, 45, 27, 56), pr, vol=0.7, base=0.2)
            c.shade(ell(p, 37, 45, 49, 56), pr, vol=0.7, base=0.2)
        else:
            c.shade(ell(p, 26, 45, 39, 56), pr, vol=0.7, base=0.2)


def head(c, p, st):
    sk, hr = RAMPS[st["skin"]], RAMPS[st["hair"]]
    # collo
    c.shade(poly(p, [(29, 42), (35, 42), (35, 49), (29, 49)]), dark(st["skin"]), vol=0.3)
    if p.side:
        c.shade(ell(p, 26, 29, 39, 45), sk, vol=0.7, base=0.2)
        # naso e mento
        c.put(p.X(40), 37 + p.bob, sk[2]); c.put(p.X(40), 38 + p.bob, sk[1])
        c.put(p.X(37), 36 + p.bob, OUTLINE)                       # occhio
        c.put(p.X(37), 35 + p.bob, sk[1])
        hm = ell(p, 25, 27, 38, 35)
        hm.poly(p.P([(25, 31), (32, 31), (31, 43), (26, 41)]))
        c.shade(hm, hr, vol=0.6, base=0.15, noise=0.2)
        if st["beard"]:
            c.shade(poly(p, [(31, 41), (37, 42), (38, 46), (33, 47)]), hr, vol=0.4, base=0.2, noise=0.2)
    else:
        c.shade(ell(p, 26, 29, 38, 45), sk, vol=0.7, base=0.2)
        if p.d == DOWN:
            # capelli sopra e ai lati, occhi incavati, barba
            hm = ell(p, 25, 27, 39, 35)
            hm.rect(25, 31 + p.bob, 26, 38 + p.bob)
            hm.rect(38, 31 + p.bob, 39, 38 + p.bob)
            c.shade(hm, hr, vol=0.6, base=0.15, noise=0.2)
            for x in (29, 30, 34, 35):
                c.put(x, 37 + p.bob, sk[0])
            c.put(30, 37 + p.bob, OUTLINE); c.put(34, 37 + p.bob, OUTLINE)
            c.put(32, 39 + p.bob, sk[1]); c.put(32, 40 + p.bob, sk[1])
            if st["beard"]:
                c.shade(poly(p, [(27, 40), (29, 42), (35, 42), (37, 40), (36, 45), (32, 48), (28, 45)]), hr,
                        vol=0.4, base=0.3, noise=0.2)
                c.put(31, 43 + p.bob, sk[0]); c.put(32, 43 + p.bob, sk[0]); c.put(33, 43 + p.bob, sk[0])
            else:
                c.put(31, 42 + p.bob, sk[1]); c.put(32, 42 + p.bob, sk[1]); c.put(33, 42 + p.bob, sk[1])
        else:
            hm = ell(p, 25, 27, 39, 45)
            c.shade(hm, hr, vol=0.6, base=0.15, noise=0.2)
    if st["hood"]:
        hood(c, p, st)


def hood(c, p, st):
    r = RAMPS[st["hood"]]
    if p.d == DOWN:
        m = ell(p, 23, 25, 41, 47)
        c.shade(m, r, vol=0.6, base=0.15, texture=cloth_tex)
        # apertura del volto: ridisegna il viso dentro il cappuccio, in ombra
        face = ell(p, 27, 31, 37, 46)
        c.shade(face, dark(st["skin"], 1), vol=0.5, base=0.25)
        for y in range(31, 35):
            for x in range(27, 38):
                if face.has(x, y + p.bob):
                    c.put(x, y + p.bob, r[0])
        c.put(30, 37 + p.bob, OUTLINE); c.put(34, 37 + p.bob, OUTLINE)
        c.put(29, 37 + p.bob, RAMPS["skin"][0]); c.put(35, 37 + p.bob, RAMPS["skin"][0])
        c.put(32, 40 + p.bob, RAMPS["skin"][1])
        for x in (31, 32, 33):
            c.put(x, 43 + p.bob, RAMPS["skin"][1])
    elif p.d == UP:
        m = ell(p, 23, 25, 41, 47)
        m.poly(p.P([(24, 40), (40, 40), (36, 56), (28, 56)]))
        c.shade(m, r, vol=0.6, base=0.15, texture=fold_tex)
    else:
        m = ell(p, 23, 25, 39, 46)
        m.poly(p.P([(23, 36), (30, 40), (29, 54), (22, 50)]))
        c.shade(m, r, vol=0.6, base=0.15, texture=cloth_tex)
        face = ell(p, 32, 31, 39, 45)
        c.shade(face, dark(st["skin"], 1), vol=0.5, base=0.25)
        c.put(p.X(40), 37 + p.bob, RAMPS["skin"][1])
        c.put(p.X(37), 36 + p.bob, OUTLINE)
        for y in range(31, 34):
            for x in range(32, 40):
                if face.has(p.X(x), y + p.bob):
                    c.put(p.X(x), y + p.bob, r[0])


# ---------------------------------------------------------------------------------------------- figure intere
def ground_shadow(c, cx, cy, rx, ry):
    """Ombra a terra retinata a scacchi: meta' dei pixel scuri, il terreno resta visibile."""
    for y in range(int(cy - ry), int(cy + ry) + 1):
        for x in range(int(cx - rx), int(cx + rx) + 1):
            if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1 and (x + y) % 2 == 0:
                c.put(x, y, (10, 12, 8))


def sword(c, p, hx, hy, far=False):
    """Spada lunga nella mano (hx, hy): di fronte e di spalle punta in basso, di lato in avanti."""
    st = RAMPS["msteel"] if not far else dark("msteel")
    if p.atk:                                                # attacco: lama lungo il vettore della posa
        import math
        vx, vy = attack_pose(p)[1]
        n = math.hypot(vx, vy)
        ux, uy = vx / n, vy / n
        tip = (hx + vx, hy + vy)
        c.shade(limb(p, [(hx + ux * 4, hy + uy * 4), tip], 3), st, vol=0.3, base=0.45, noise=0.05)
        for i in range(6, int(n) - 1):                       # filo di luce
            c.put(p.X(round(hx + ux * i - uy)), round(hy + uy * i + ux) + p.bob, st[4])
        gx, gy = hx + ux * 3, hy + uy * 3
        c.shade(limb(p, [(gx - uy * 5, gy + ux * 5), (gx + uy * 5, gy - ux * 5)], 2), RAMPS["msteel"], vol=0.2, base=0.3)
        c.shade(limb(p, [(hx - ux * 5, hy - uy * 5), (hx + ux, hy + uy)], 2), RAMPS["dleather"], vol=0.2, base=0.4)
        c.put(p.X(round(hx - ux * 6)), round(hy - uy * 6) + p.bob, RAMPS["gold"][3])
        return
    if not p.side:
        out = -1 if p.d == DOWN else 1                       # la punta si allarga verso l'esterno
        tip = (hx + 3 * out, hy + 31)
        c.shade(limb(p, [(hx, hy + 4), tip], 3), st, vol=0.3, base=0.45, noise=0.05)
        for y in range(int(hy) + 6, int(tip[1]) - 2):       # filo di luce sulla lama
            x = hx + 3 * out * (y - hy - 4) / 27
            c.put(p.X(round(x)), y + p.bob, st[4])
        c.shade(limb(p, [(hx - 5, hy + 3), (hx + 5, hy + 3)], 2), RAMPS["msteel"], vol=0.2, base=0.3)
        c.shade(limb(p, [(hx, hy - 4), (hx, hy + 2)], 2), RAMPS["dleather"], vol=0.2, base=0.4)
        c.put(p.X(round(hx)), round(hy) - 5 + p.bob, RAMPS["gold"][3])
    else:
        tip = (hx + 22, hy + 17)
        c.shade(limb(p, [(hx + 3, hy + 2), tip], 3), st, vol=0.3, base=0.45, noise=0.05)
        for i in range(4, 20):
            c.put(p.X(round(hx + 3 + i * 19 / 19.0)), round(hy + 1 + i * 15 / 19.0) + p.bob, st[4])
        c.shade(limb(p, [(hx + 1, hy - 4), (hx + 5, hy + 6)], 2), RAMPS["msteel"], vol=0.2, base=0.3)
        c.shade(limb(p, [(hx - 3, hy - 2), (hx + 2, hy + 1)], 2), RAMPS["dleather"], vol=0.2, base=0.4)
        c.put(p.X(round(hx - 4)), round(hy - 3) + p.bob, RAMPS["gold"][3])


def shield(c, p, hx, hy, far=False):
    """Scudo tondo di legno con bordo e umbone di ferro; di lato si vede di scorcio."""
    wood = RAMPS["wood"] if not far else dark("wood")
    iron = RAMPS["msteel"] if not far else dark("msteel")
    if not p.side:
        cx, cy, rx, ry = hx + (1 if p.d == DOWN else -1), hy - 8, 11, 11
    else:
        cx, cy, rx, ry = hx + 3, hy - 8, 4.5, 12
    outer = ell(p, cx - rx, cy - ry, cx + rx, cy + ry)
    c.shade(outer, iron, vol=0.6, base=0.2)
    inner = ell(p, cx - rx + 2, cy - ry + 2, cx + rx - 2, cy + ry - 2)
    c.shade(inner, wood, vol=0.5, base=0.25,
            texture=lambda x, y: -0.2 if x % 5 == 0 else 0.05 if x % 5 == 2 else 0)   # assi
    if not p.side and p.d == DOWN:
        c.shade(ell(p, cx - 3, cy - 3, cx + 3, cy + 3), iron, vol=0.9, base=0.3)    # umbone
        for a in range(0, 360, 45):                                               # borchie
            import math
            x = cx + math.cos(math.radians(a)) * (rx - 1)
            y = cy + math.sin(math.radians(a)) * (ry - 1)
            c.put(p.X(round(x)), round(y) + p.bob, iron[4])
    elif p.side:
        c.shade(ell(p, cx - 1, cy - 3, cx + 2.5, cy + 3), iron, vol=0.9, base=0.3)


def draw_humanoid(st, d, f, seed=7):
    c = Canvas(FW, FH, seed=seed + d * 10 + f)
    p = Pose(d, f)
    # la spada sta nella mano destra, lo scudo nella sinistra: di fronte la destra e' a sinistra dello schermo
    if p.d == DOWN:
        w_arm, s_arm = -1, 1
    elif p.d == UP:
        w_arm, s_arm = 1, -1
    else:
        w_near = p.d == RIGHT                    # verso destra il fianco destro guarda chi osserva
    ground_shadow(c, 32, G - 1, 15, 4)
    if p.d == UP:                                # di spalle spada e scudo stanno davanti al corpo, quasi nascosti
        if st["weapon"] and not p.atk:
            sword(c, p, *arm_geom(p, w_arm)[4:])
        if st["shield"]:
            shield(c, p, *arm_geom(p, s_arm)[4:])
    cloak_back(c, p, st)
    if p.side:
        arm(c, p, st, 0, far=True)
        g = arm_geom(p, 0, far=True)[4:]
        if st["weapon"] and not w_near:
            sword(c, p, *g, far=True)
        if st["shield"] and w_near:
            shield(c, p, *g, far=True)
    legs(c, p, st)
    if p.d == DOWN:
        arm(c, p, st, -1)
        arm(c, p, st, 1)
    torso(c, p, st)
    cloak_front(c, p, st)
    if p.d == UP:
        arm(c, p, st, -1)
        arm(c, p, st, 1)
        if st["weapon"] and p.atk:               # in attacco la lama esce dalla sagoma
            sword(c, p, *arm_geom(p, w_arm)[4:])
    head(c, p, st)
    if p.side:
        arm(c, p, st, 0)
        g = arm_geom(p, 0)[4:]
        if st["weapon"] and w_near:
            sword(c, p, *g)
        if st["shield"] and not w_near:
            shield(c, p, *g)
    if p.d == DOWN:
        if st["weapon"]:
            sword(c, p, *arm_geom(p, w_arm)[4:])
        if st["shield"]:
            shield(c, p, *arm_geom(p, s_arm)[4:])
    c.outline()
    return c


def draw_layer(item, d, f, seed=7, items=None):
    """Strato del paperdoll: i pixel che cambiano indossando il pezzo sul corpo base."""
    base = draw_humanoid(BASE, d, f, seed)
    dressed = draw_humanoid(dict(BASE, **(items or ITEMS)[item]), d, f, seed)
    out = Canvas(FW, FH, seed)
    for y in range(FH):
        for x in range(FW):
            a, b = base.px[y][x], dressed.px[y][x]
            if b is not None and a != b:
                out.px[y][x] = b
    return out


def draw_leather_cap(d, f, seed=5):
    """Cuffia di cuoio con paraorecchie e fascia cucita: il viso resta scoperto."""
    c = Canvas(FW, FH, seed=seed + d * 10 + f)
    p = Pose(d, f)
    lr = RAMPS["leather"]
    low = 41 if d == UP else 36                      # di spalle copre la nuca
    m = poly(p, [(23, low), (23, 31), (25, 27), (29, 24), (35, 24), (39, 27), (41, 31), (41, low)])
    if not p.side:
        m.rect(23, 35 + p.bob, 26, 43 + p.bob)
        m.rect(38, 35 + p.bob, 41, 43 + p.bob)
    else:
        m.poly(p.P([(26, 35), (32, 35), (31, 44), (27, 44)]))
    c.shade(m, lr, vol=0.7, base=0.2, noise=0.1)
    band = 34 if d != UP else 38
    for x in range(23, 42):                          # fascia e cuciture
        if m.has(p.X(x), band + p.bob):
            c.put(p.X(x), band + p.bob, RAMPS["dleather"][1])
            if x % 3 == 0:
                c.put(p.X(x), band - 1 + p.bob, lr[4])
    for y in range(25, band):
        if m.has(p.X(32), y + p.bob) and y % 2 == 0:
            c.put(p.X(32), y + p.bob, RAMPS["dleather"][2])
    c.outline()
    return c


def draw_helmet(d, f, seed=3):
    """Elmo chiuso di metallo con fessura e cresta, solo i suoi pixel (strato del paperdoll)."""
    c = Canvas(FW, FH, seed=seed + d * 10 + f)
    p = Pose(d, f)
    st = RAMPS["msteel"]
    if not p.side:
        m = ell(p, 24, 25, 40, 46)
        m.rect(24, 34 + p.bob, 40, 45 + p.bob)
        c.shade(m, st, vol=0.8, base=0.15, noise=0.08)
        # cresta centrale e bordo inferiore
        for y in range(26, 46):
            c.put(32, y + p.bob, st[4] if y < 33 else st[3])
            c.put(33, y + p.bob, st[1])
        for x in range(24, 41):
            c.put(x, 45 + p.bob, st[1])
        if p.d == DOWN:
            for x in range(26, 39):
                if x not in (32, 33):
                    c.put(x, 36 + p.bob, OUTLINE)
                    c.put(x, 37 + p.bob, st[0])
            for y in range(40, 45, 2):              # fori di respiro
                c.put(29, y + p.bob, OUTLINE); c.put(35, y + p.bob, OUTLINE)
        for x in (25, 39):
            c.put(x, 41 + p.bob, RAMPS["gold"][3])
    else:
        m = ell(p, 24, 25, 40, 46)
        m.poly(p.P([(24, 34), (41, 34), (41, 46), (24, 46)]))
        c.shade(m, st, vol=0.8, base=0.15, noise=0.08)
        for x in range(34, 41):
            c.put(p.X(x), 36 + p.bob, OUTLINE)
            c.put(p.X(x), 37 + p.bob, st[0])
        for y in range(26, 34):
            c.put(p.X(31), y + p.bob, st[4])
        for x in range(24, 41):
            c.put(p.X(x), 45 + p.bob, st[1])
        c.put(p.X(28), 40 + p.bob, RAMPS["gold"][3])
    c.outline()
    return c


def sheet(draw, frames=5):
    from artlib import new_sheet
    img = new_sheet(FW * frames, FH * 4)
    for d in range(4):
        for f in range(frames):
            draw(d, f).paste_into(img, f * FW, d * FH)
    return img


# ---------------------------------------------------------------------------------------------------- lupo
def fur_tex(x, y):
    return 0.10 if (x * 3 + y * 5) % 7 == 0 else -0.07 if (x + y * 2) % 9 == 0 else 0


def wolf_leg(c, p, top, foot, ramp, w=5):
    c.shade(limb(p, [top, ((top[0] + foot[0]) / 2, (top[1] + foot[1]) / 2 + 1), foot], w), ramp,
            vol=0.4, base=0.18, texture=fur_tex)
    fx, fy = foot
    c.shade(ell(p, fx - 3, fy - 1, fx + 3, fy + 2), ramp, vol=0.3, base=0.2)


def red_eye(c, x, y):
    c.put(x, y, (200, 40, 24))
    c.put(x + 1, y, (120, 16, 12))


def draw_wolf(d, f, seed=11):
    c = Canvas(FW, FH, seed=seed + d * 10 + f)
    p = Pose(d, f)
    p.bob = 0 if f == 0 else -1 if f == 1 else 0       # il lupo trotta: piccolo sobbalzo
    fur, dfur = RAMPS["fur"], dark("fur")
    gy = G - 1
    ground_shadow(c, 32, G - 1, 24 if p.side else 14, 4)
    if p.side:
        s = p.s
        # zampe lontane
        wolf_leg(c, p, (42, 104), (44 - 5 * s, gy), dfur)
        wolf_leg(c, p, (19, 104), (19 + 5 * s, gy), dfur)
        # coda
        c.shade(limb(p, [(15, 96), (8, 100), (5, 108 + s)], 6), fur, vol=0.4, base=0.2, texture=fur_tex)
        # corpo: torace profondo davanti, ventre stretto
        body = poly(p, [(14, 93), (24, 89), (40, 87), (48, 90), (50, 100), (45, 109), (36, 107), (24, 107), (15, 104)])
        c.shade(body, fur, vol=0.55, base=0.18, texture=fur_tex)
        # collare di pelo e testa
        c.shade(poly(p, [(40, 86), (49, 82), (53, 92), (50, 103), (43, 100)]), fur, vol=0.5, base=0.25,
                texture=fur_tex)
        hd = ell(p, 45, 78, 57, 91)
        hd.poly(p.P([(52, 84), (61, 87), (61, 90), (53, 92)]))
        c.shade(hd, fur, vol=0.6, base=0.22, texture=fur_tex)
        for ear in ((48, 80, 50, 72, 53, 80), (51, 80, 54, 73, 56, 81)):
            c.shade(poly(p, [(ear[0], ear[1]), (ear[2], ear[3]), (ear[4], ear[5])]), fur, vol=0.3, base=0.25)
        c.shade(poly(p, [(26, 104), (40, 104), (36, 108), (24, 107)]), RAMPS["pale"], vol=0.3, base=0.1)  # ventre
        c.shade(poly(p, [(54, 88), (61, 88), (60, 91), (53, 92)]), RAMPS["pale"], vol=0.3, base=0.1)
        c.put(p.X(61), 87 + p.bob, OUTLINE)                       # naso
        red_eye(c, min(p.X(54), p.X(55)), 84 + p.bob)
        for x in range(55, 61):                                   # bocca
            c.put(p.X(x), 90 + p.bob, fur[0])
        # zampe vicine
        wolf_leg(c, p, (42, 103), (44 + 5 * s, gy), fur)
        wolf_leg(c, p, (20, 103), (20 - 5 * s, gy), fur)
    elif p.d == DOWN:
        s = p.s
        c.shade(poly(p, [(20, 92), (44, 92), (46, 106), (18, 106)]), dfur, vol=0.4, base=0.15, texture=fur_tex)
        wolf_leg(c, p, (24, 102), (24, gy - (2 if s > 0 else 0)), dfur)
        wolf_leg(c, p, (40, 102), (40, gy - (2 if s < 0 else 0)), dfur)
        c.shade(poly(p, [(22, 92), (42, 92), (40, 112), (32, 116), (24, 112)]), fur, vol=0.55, base=0.22,
                texture=fur_tex)
        wolf_leg(c, p, (27, 106), (27, gy + (1 if s > 0 else -2 if s else 0)), fur)
        wolf_leg(c, p, (37, 106), (37, gy + (1 if s < 0 else -2 if s else 0)), fur)
        c.shade(ell(p, 23, 79, 41, 97), fur, vol=0.6, base=0.22, texture=fur_tex)
        c.shade(ell(p, 27, 90, 37, 102), RAMPS["pale"], vol=0.5, base=0.15)        # muso
        c.shade(ell(p, 26, 100, 38, 112), RAMPS["pale"], vol=0.4, base=0.1, texture=fur_tex)  # petto
        for ear in ((23, 84, 24, 72, 30, 80), (34, 80, 40, 72, 41, 84)):
            c.shade(poly(p, [(ear[0], ear[1]), (ear[2], ear[3]), (ear[4], ear[5])]), fur, vol=0.3, base=0.25)
        red_eye(c, 27, 88 + p.bob)
        red_eye(c, 35, 88 + p.bob)
        for x in (31, 32, 33):
            c.put(x, 98 + p.bob, OUTLINE)
        c.put(32, 99 + p.bob, OUTLINE)
    else:  # UP: groppa e coda
        s = p.s
        c.shade(ell(p, 24, 76, 40, 92), dfur, vol=0.5, base=0.15, texture=fur_tex)
        for ear in ((24, 82, 25, 71, 30, 79), (34, 79, 39, 71, 40, 82)):
            c.shade(poly(p, [(ear[0], ear[1]), (ear[2], ear[3]), (ear[4], ear[5])]), dfur, vol=0.3, base=0.2)
        wolf_leg(c, p, (25, 100), (25, gy - (2 if s > 0 else 0)), dfur)
        wolf_leg(c, p, (39, 100), (39, gy - (2 if s < 0 else 0)), dfur)
        c.shade(ell(p, 19, 86, 45, 114), fur, vol=0.6, base=0.2, texture=fur_tex)
        wolf_leg(c, p, (23, 108), (23, gy + (1 if s < 0 else -2 if s else 0)), fur)
        wolf_leg(c, p, (41, 108), (41, gy + (1 if s > 0 else -2 if s else 0)), fur)
        c.shade(limb(p, [(32, 100), (32 + s, 110), (32 + 2 * s, 119)], 7), dfur, vol=0.6, base=0.25, texture=fur_tex)
        c.outline()
    c.outline()
    return c


# ---------------------------------------------------------------------------------------------------- orso
BROWN = [(20, 13, 9), (42, 28, 18), (68, 46, 30), (96, 68, 44), (124, 92, 62)]


def draw_bear(d, f, seed=13):
    """Orso bruno: massiccio, testa bassa, zampe corte e larghe (stesso schema del lupo)."""
    c = Canvas(FW, FH, seed=seed + d * 10 + f)
    p = Pose(d, f)
    p.bob = 0 if f == 0 else -1 if f == 1 else 0
    br, dbr = BROWN, [BROWN[0]] + BROWN[:-1]
    gy = G - 1
    ground_shadow(c, 32, G - 1, 28 if p.side else 20, 5)
    s = p.s
    def leg(top, foot, ramp):
        c.shade(limb(p, [top, foot], 9), ramp, vol=0.4, base=0.18, texture=fur_tex)
        c.shade(ell(p, foot[0] - 5, foot[1] - 2, foot[0] + 5, foot[1] + 2), ramp, vol=0.3, base=0.15)
    if p.side:
        leg((44, 100), (46 - 4 * s, gy), dbr)
        leg((16, 100), (16 + 4 * s, gy), dbr)
        c.shade(poly(p, [(6, 92), (16, 80), (34, 76), (50, 80), (56, 92), (54, 108), (10, 110)]), br, vol=0.6,
                base=0.2, texture=fur_tex)
        hd = ell(p, 46, 82, 62, 100)
        hd.poly(p.P([(56, 90), (63, 92), (63, 97), (56, 99)]))
        c.shade(hd, br, vol=0.6, base=0.25, texture=fur_tex)
        c.shade(ell(p, 47, 78, 53, 85), br, vol=0.4, base=0.25)
        c.shade(poly(p, [(57, 92), (63, 93), (63, 97), (57, 98)]), RAMPS["pale"], vol=0.3, base=0.0)
        c.put(p.X(63), 93 + p.bob, OUTLINE)
        c.put(p.X(56), 88 + p.bob, OUTLINE)
        leg((44, 102), (46 + 4 * s, gy), br)
        leg((16, 102), (16 - 4 * s, gy), br)
    elif p.d == DOWN:
        c.shade(ell(p, 12, 78, 52, 114), dbr, vol=0.5, base=0.15, texture=fur_tex)
        for k, x in ((-1, 20), (1, 44)):
            leg((x, 102), (x, gy - (2 if s * k > 0 else 0)), br)
        c.shade(ell(p, 20, 74, 44, 100), br, vol=0.6, base=0.25, texture=fur_tex)
        for ex in (20, 38):
            c.shade(ell(p, ex, 70, ex + 7, 78), br, vol=0.4, base=0.25)
        c.shade(ell(p, 26, 86, 38, 99), RAMPS["pale"], vol=0.5, base=0.0)
        c.put(26, 83 + p.bob, OUTLINE); c.put(37, 83 + p.bob, OUTLINE)
        for x in (31, 32, 33):
            c.put(x, 90 + p.bob, OUTLINE)
    else:
        for k, x in ((-1, 20), (1, 44)):
            leg((x, 104), (x, gy - (2 if s * k < 0 else 0)), dbr)
        c.shade(ell(p, 10, 76, 54, 118), br, vol=0.6, base=0.2, texture=fur_tex)
        for ex in (20, 38):
            c.shade(ell(p, ex, 68, ex + 7, 76), dbr, vol=0.4, base=0.2)
    c.outline()
    return c


# ---------------------------------------------------------------------------------------------------- ragno
CHITIN = [(10, 9, 10), (24, 20, 22), (40, 32, 34), (60, 48, 46), (82, 66, 60)]


def draw_spider(d, f, seed=17):
    """Ragno gigante: corpo a due sfere e otto zampe che si alternano a coppie."""
    c = Canvas(FW, FH, seed=seed + d * 10 + f)
    p = Pose(d, f)
    p.bob = 0
    ground_shadow(c, 32, G - 3, 26, 6)
    s = p.s
    cx, cy = 32, 106
    side = p.side
    for k in range(4):
        for sgn in (-1, 1):
            phase = s * (1 if (k + (sgn > 0)) % 2 else -1)
            if side:
                bx = cx - 4 + k * 3
                off = 0 if sgn > 0 else 3
                knee = (cx - 19 + k * 12 + 2 * phase + off, cy - 20 + abs(k - 1.5) * 3)
                foot = (cx - 28 + k * 18 + 3 * phase + off, G - 2 - (2 if sgn < 0 else 0))
                ramp = CHITIN if sgn > 0 else [CHITIN[0]] + CHITIN[:-1]
            else:
                by = cy - 4 + k * 3
                knee = (cx + sgn * (14 + k * 2), by - 14 + 2 * phase)
                foot = (cx + sgn * (22 + k * 2), by + 10 + k * 2 + 2 * phase)
                bx = cx
                ramp = CHITIN
            start = (bx, cy) if side else (cx + sgn * 4, cy - 2 + k * 2)
            c.shade(limb(p, [start, knee, foot], 3), ramp, vol=0.3, base=0.35)
    if side:
        c.shade(ell(p, 12, 92, 34, 114), CHITIN, vol=0.7, base=0.25)          # addome
        c.shade(ell(p, 32, 98, 46, 112), CHITIN, vol=0.6, base=0.3)           # testa
        for (x, y) in ((16, 100), (20, 104), (24, 99), (18, 108)):
            c.put(p.X(x), y, (120, 20, 16))                                   # macchie rosse
        red_eye(c, min(p.X(42), p.X(43)), 102)
        red_eye(c, min(p.X(40), p.X(41)), 104)
    else:
        if p.d == UP:
            c.shade(ell(p, 20, 88, 44, 116), CHITIN, vol=0.7, base=0.25)
            c.shade(poly(p, [(30, 94), (34, 94), (36, 108), (28, 108)]), RAMPS["red"], vol=0.3, base=0.3)
        else:
            c.shade(ell(p, 21, 86, 43, 104), CHITIN, vol=0.7, base=0.2)
            c.shade(ell(p, 24, 98, 40, 114), CHITIN, vol=0.6, base=0.3)
            for (x, y) in ((28, 104), (35, 104), (30, 101), (33, 101)):
                red_eye(c, x, y)
            c.shade(limb(p, [(29, 110), (28, 115)], 2), RAMPS["bone"], vol=0.2, base=0.4)   # cheliceri
            c.shade(limb(p, [(35, 110), (36, 115)], 2), RAMPS["bone"], vol=0.2, base=0.4)
    c.outline()
    return c
