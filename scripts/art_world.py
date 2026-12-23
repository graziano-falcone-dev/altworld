"""art_world.py - il mondo di gioco: mappe esterne 3x3 a tema e una mappa di interni.

Da un unico disegno escono, per ogni mappa, l'aspetto (map_X_Y.map, livelli 0-5) e le regole (map_X_Y.ev:
blocchi, oggetti, trigger, risorse, mob, zone consacrate, orti), piu' world.cfg (dimensioni del mondo e punto di
comparsa, letto da client e scripts/play.sh) e data/scripts/mondo.bas (le porte: entrare e uscire dalle case).

Disposizione (coordinate delle mappe):
  (0,0) bosco oscuro (ragni)    (1,0) colline rocciose, stagni   (2,0) cimitero (lupi forti)
  (0,1) foresta (lupi, orso)    (1,1) VILLAGGIO                   (2,1) prato dei lupi
  (0,2) palude (ragni)          (1,2) campi e orti               (2,2) valle degli orsi
  (0,3) interni: locanda, casa, cappella (raggiungibili solo dalle porte)
"""
import os
import random

MAP_W = MAP_H = 26
LAYERS = 6

GRASS, TRUNK, MEADOW, DIRT, COBBLE, FLOWERS, STONES = 1, 2, 4, 5, 6, 7, 8
CANOPY = {(-1, -1): 9, (0, -1): 10, (1, -1): 11, (-1, 0): 12, (0, 0): 3, (1, 0): 13, (-1, 1): 14, (0, 1): 15,
          (1, 1): 16}
WATER, TUFT, TOMB, BONES, MUSH, DEADBUSH = 17, 18, 19, 20, 21, 22
FR_N, FR_S, FR_W, FR_E = 23, 24, 25, 26
FRINGES = False                     # frange d'erba sulle strade: ora il client fonde i bordi dei terreni
MFLOWERS, MSTONES, GRASS_V, MEADOW_V = 27, 28, (29, 30), (31, 32)
STONEWALL, TIMBER, DOOR, WINDOW, ROOF_TOP, ROOF_BOT = 33, 34, 35, 36, 37, 40
SH_N, SH_S, SH_W, SH_E, SH_NW, SH_NE, SH_SW, SH_SE = range(43, 51)
WORKBENCH, FIRE, ALEMBIC, STALL_TOP, STALL_BOT, CHEST, TILLED = range(51, 58)
(WFLOOR, INWALL, WALLTOP, DOORWAY, HEARTH, COUNTER, BARRELS, TABLE, BED, SHELF, ALTAR, SFLOOR, CANDLES, RUG,
 PEW, STONEDOOR, STAINED) = range(58, 75)
SLATE_TOP, SLATE_BOT = 75, 78
FURNACE = 81
STAIRS_UP, STAIRS_DOWN = 82, 83

WORLD_W, WORLD_H = 3, 4             # l'ultima fila di mappe contiene solo gli interni
OUT_H = 3                           # file di mappe all'aperto


class World:
    def __init__(self):
        self.W, self.H = WORLD_W * MAP_W, WORLD_H * MAP_H
        self.L = [[[0] * self.W for _ in range(self.H)] for _ in range(LAYERS)]
        self.ev = []                     # (gx, gy, riga del file eventi)
        self.used = set()
        self.blocked = set()
        self.doors = []                  # (nome, fuori_x, fuori_y, dentro_x, dentro_y, messaggio)
        self.links = []                  # (trigger, dest_x, dest_y, messaggio): scale fra i piani
        self.rng = random.Random(42)

    # ---------------------------------------------------------------- primitive
    def add_ev(self, gx, gy, line):
        self.ev.append((gx, gy, line))

    def block(self, x, y):
        if (x, y) not in self.blocked:
            self.blocked.add((x, y))
            self.add_ev(x, y, "block %d %d 255" % (x, y))
        self.used.add((x, y))

    def obj(self, name, x, y, tile=0, layer=3):
        if tile:
            self.L[layer][y][x] = tile
        self.add_ev(x, y, "object %s 3 1 %d %d" % (name, x, y))
        self.used.add((x, y))

    def free(self, x, y, w=1, h=1):
        return all(0 <= x + i < self.W and 0 <= y + j < OUT_H * MAP_H and (x + i, y + j) not in self.used
                   for i in range(w) for j in range(h))

    def ground(self, x0, y0, w, h, tile):
        for y in range(y0, y0 + h):
            for x in range(x0, x0 + w):
                self.L[0][y][x] = tile

    def path(self, cells, tile=DIRT):
        cells = set(cells)
        for (x, y) in cells:
            self.L[0][y][x] = tile
            self.used.add((x, y))
        if tile != DIRT or not FRINGES:
            return
        for (x, y) in cells:
            fr = []
            if y > 0 and (x, y - 1) not in cells: fr.append(FR_N)
            if y < self.H - 1 and (x, y + 1) not in cells: fr.append(FR_S)
            if x > 0 and (x - 1, y) not in cells: fr.append(FR_W)
            if x < self.W - 1 and (x + 1, y) not in cells: fr.append(FR_E)
            for i, t in enumerate(fr[:2]):
                self.L[1 + i][y][x] = t

    def pond(self, x0, y0, w, h):
        for y in range(y0, y0 + h):
            for x in range(x0, x0 + w):
                self.L[0][y][x] = WATER
                n, s_, w_, e = y == y0, y == y0 + h - 1, x == x0, x == x0 + w - 1
                t = (SH_NW if n and w_ else SH_NE if n and e else SH_SW if s_ and w_ else SH_SE if s_ and e
                     else SH_N if n else SH_S if s_ else SH_W if w_ else SH_E if e else 0)
                self.L[1][y][x] = t
                self.block(x, y)

    def tree(self, x, y):
        """Albero grande decorativo: tronco bloccante, chioma 3x3 sopra gli sprite."""
        self.L[3][y][x] = TRUNK
        self.block(x, y)
        for (dx, dy), t in CANOPY.items():
            self.L[4][y - 2 + dy][x + dx] = t
            self.used.add((x + dx, y - 2 + dy))

    def resource(self, x, y, kind, age, respawn=600):
        self.add_ev(x, y, "resource %d %d %s %d %d" % (x, y, kind, age, respawn))
        self.used.add((x, y))

    def spawn(self, x, y, kind, count, level, respawn):
        self.add_ev(x, y, "spawn %d %d %s %d %d %d" % (x, y, kind, count, level, respawn))

    def safezone(self, x1, y1, x2, y2, name):
        self.add_ev(x1, y1, "safezone %d %d %d %d %s" % (x1, y1, x2, y2, name))

    # ---------------------------------------------------------------- edifici
    def house(self, x0, y0, w, name, stone=False):
        """Casa vista di fronte: tetto 2 file (liv. 4), piano alto e piano terra (liv. 3). Il personaggio e' alto
        due riquadri: con due file di muro la casa ha le proporzioni giuste. Il tetto parte una fila sopra y0, cosi'
        la porta resta a (centro, y0 + 2). La porta e' un trigger: chi ci entra va all'interno (mondo.bas)."""
        top, bot = (SLATE_TOP, SLATE_BOT) if stone else (ROOF_TOP, ROOF_BOT)
        door_x = x0 + w // 2
        for i in range(w):
            part = 0 if i == 0 else 2 if i == w - 1 else 1
            x = x0 + i
            self.L[4][y0 - 1][x] = top + part
            self.L[4][y0][x] = bot + part
            self.block(x, y0 - 1); self.block(x, y0); self.block(x, y0 + 1)
            # piano alto: finestre sfalsate rispetto al piano terra
            if stone:
                self.L[3][y0 + 1][x] = STAINED if (i % 2 == 1 and x != door_x) else STONEWALL
            else:
                self.L[3][y0 + 1][x] = WINDOW if i % 2 == 1 else TIMBER
            if x == door_x:
                self.L[3][y0 + 2][x] = STONEDOOR if stone else DOOR
                self.add_ev(x, y0 + 2, "trigger %d %d step entra_%s" % (x, y0 + 2, name))
                self.used.add((x, y0 + 2))
            else:
                self.L[3][y0 + 2][x] = (STAINED if i % 2 == 0 else STONEWALL) if stone else \
                    (WINDOW if i % 2 == 0 else TIMBER)
                self.block(x, y0 + 2)
        return door_x, y0 + 2

    def room(self, name, x0, y0, w, h, door, msg, stone=False, furniture=()):
        """Stanza interna: pavimento w x h, parete di fondo, muri visti dall'alto, soglia d'uscita in basso al
        centro. door = (x, y) della porta all'esterno; None = stanza senza uscita (piano di sopra: si entra
        dalle scale)."""
        floor = SFLOOR if stone else WFLOOR
        for y in range(y0, y0 + h):
            for x in range(x0, x0 + w):
                self.L[0][y][x] = floor
        for x in range(x0 - 1, x0 + w + 1):
            self.L[0][y0 - 2][x] = WALLTOP
            self.block(x, y0 - 2)
            if x0 <= x < x0 + w:
                self.L[0][y0 - 1][x] = (STAINED if (x - x0) % 3 == 1 else STONEWALL) if stone else \
                    (SHELF if (x - x0) % 4 == 2 else INWALL)
            else:
                self.L[0][y0 - 1][x] = WALLTOP
            self.block(x, y0 - 1)
        for y in range(y0, y0 + h + 1):
            for x in (x0 - 1, x0 + w):
                self.L[0][y][x] = WALLTOP
                self.block(x, y)
        exit_x = x0 + w // 2
        for x in range(x0, x0 + w):
            if x == exit_x and door:
                self.L[0][y0 + h][x] = DOORWAY
                self.add_ev(x, y0 + h, "trigger %d %d step esci_%s" % (x, y0 + h, name))
            else:
                self.L[0][y0 + h][x] = WALLTOP
                self.block(x, y0 + h)
        for (fx, fy, tile, layer, blocking, oname) in furniture:
            x, y = x0 + fx, y0 + fy
            if layer == 0:
                self.L[0][y][x] = tile
                if oname:                       # oggetto del server sopra un riquadro di parete (es. camino = cucina)
                    self.obj(oname, x, y)
            elif oname:
                self.obj(oname, x, y, tile, layer)
            else:
                self.L[layer][y][x] = tile
                if blocking:
                    self.block(x, y)
        if door:
            self.doors.append((name, door[0], door[1] + 1, exit_x, y0 + h - 1, msg))

    def stairs(self, name, lo, hi, msg_up, msg_down):
        """Scala fra due piani: lo/hi = (x, y) dei riquadri della scala (sale, scende). Chi ci passa sopra arriva
        sul riquadro a destra della scala dell'altro piano (che quindi deve essere libero)."""
        self.L[0][lo[1]][lo[0]] = STAIRS_UP
        self.L[0][hi[1]][hi[0]] = STAIRS_DOWN
        self.add_ev(lo[0], lo[1], "trigger %d %d step sali_%s" % (lo[0], lo[1], name))
        self.add_ev(hi[0], hi[1], "trigger %d %d step scendi_%s" % (hi[0], hi[1], name))
        self.used.update((lo, hi))
        self.links.append(("sali_" + name, hi[0] + 1, hi[1], msg_up))
        self.links.append(("scendi_" + name, lo[0] + 1, lo[1], msg_down))

    # ---------------------------------------------------------------- riempimento
    def scatter_trees(self, mx, my, n, big=0, oak=0, age=(10, 60), dead=False):
        x0, y0 = mx * MAP_W, my * MAP_H
        r = self.rng
        for _ in range(big):                       # alberi grandi decorativi (chioma sopra gli sprite)
            for _ in range(30):
                x, y = x0 + r.randrange(2, MAP_W - 2), y0 + r.randrange(3, MAP_H - 1)
                if self.free(x - 1, y - 2, 3, 3):
                    self.tree(x, y)
                    break
        for k in range(n + oak):
            for _ in range(30):
                x, y = x0 + r.randrange(1, MAP_W - 1), y0 + r.randrange(1, MAP_H - 1)
                if self.free(x, y):
                    if k < n:
                        a = r.randint(52, 58) if dead else r.randint(*age)
                        self.resource(x, y, "albero", a)
                    else:
                        self.resource(x, y, "quercia", r.randint(120, 400), 1800)
                    break

    def scatter_rocks(self, mx, my, n):
        x0, y0 = mx * MAP_W, my * MAP_H
        for _ in range(n):
            for _ in range(30):
                x, y = x0 + self.rng.randrange(1, MAP_W - 1), y0 + self.rng.randrange(1, MAP_H - 1)
                if self.free(x, y):
                    self.resource(x, y, "roccia", 0, 900)
                    break

    def decorate(self, mx, my, meadow=False, flowers=0.06, stones=0.04, tufts=0.05, mush=0.015, bones=0.0,
                 deadbush=0.0):
        r = self.rng
        x0, y0 = mx * MAP_W, my * MAP_H
        for y in range(y0, y0 + MAP_H):
            for x in range(x0, x0 + MAP_W):
                if (x, y) in self.used or self.L[0][y][x] not in (GRASS, MEADOW):
                    continue
                v = r.random()
                if v < flowers: self.L[0][y][x] = MFLOWERS if meadow else FLOWERS
                elif v < flowers + stones: self.L[0][y][x] = MSTONES if meadow else STONES
                elif v < flowers + stones + 0.3: self.L[0][y][x] = r.choice(MEADOW_V if meadow else GRASS_V)
                if self.L[1][y][x] or self.L[2][y][x]:
                    continue
                v = r.random()
                if v < tufts: self.L[2][y][x] = TUFT
                elif v < tufts + mush: self.L[2][y][x] = MUSH
                elif v < tufts + mush + bones: self.L[2][y][x] = BONES
                elif v < tufts + mush + bones + deadbush: self.L[2][y][x] = DEADBUSH

    # ---------------------------------------------------------------- salvataggio
    def save(self, outdir, scriptdir, spawn):
        for my in range(WORLD_H):
            for mx in range(WORLD_W):
                layers = [[row[mx * MAP_W:(mx + 1) * MAP_W] for row in self.L[l][my * MAP_H:(my + 1) * MAP_H]]
                          for l in range(LAYERS)]
                path = os.path.join(outdir, "map_%d_%d" % (mx, my))
                if not any(v for l in layers for row in l for v in row):
                    for ext in (".map", ".ev"):             # mappa vuota: niente file (vuoto nero nel client)
                        if os.path.exists(path + ext):
                            os.remove(path + ext)
                    continue
                with open(path + ".map", "w") as f:
                    f.write("ALTMAP 1\ntile 64\ntileset tiles.bmp\n")
                    for l in range(LAYERS):
                        f.write("layer %d\n" % l)
                        for row in layers[l]:
                            f.write(" ".join(str(v) for v in row) + "\n")
                x0, y0 = mx * MAP_W, my * MAP_H
                with open(path + ".ev", "w") as f:
                    f.write("# generato da scripts/genart.py --maps (art_world.py): regole di questa mappa\n")
                    for (gx, gy, line) in self.ev:
                        if x0 <= gx < x0 + MAP_W and y0 <= gy < y0 + MAP_H:
                            f.write(line + "\n")
        with open(os.path.join(outdir, "world.cfg"), "w") as f:
            f.write("# generato da scripts/genart.py: dimensioni del mondo in mappe e punto di comparsa\n")
            f.write("world_w=%d\nworld_h=%d\nspawn_x=%d\nspawn_y=%d\n" % (WORLD_W, WORLD_H, spawn[0], spawn[1]))
            f.write("indoor_my=%d\n" % OUT_H)   # dalla riga di mappe OUT_H in giu': interni (luce e meteo del client)
        with open(os.path.join(scriptdir, "mondo.bas"), "w") as f:
            f.write("REM generato da scripts/genart.py: porte delle case (entrare e uscire)\n")
            for (name, ox, oy, ix, iy, msg) in self.doors:
                f.write('SUB ON_STEP_entra_%s()\n    r%% = TELEPORT(ACTOR(), %d, %d)\n    GAMELOG("%s")\nEND SUB\n'
                        % (name, ix, iy, msg))
                f.write("SUB ON_STEP_esci_%s()\n    r%% = TELEPORT(ACTOR(), %d, %d)\nEND SUB\n" % (name, ox, oy))
            for (trig, dx, dy, msg) in self.links:
                f.write('SUB ON_STEP_%s()\n    r%% = TELEPORT(ACTOR(), %d, %d)\n    GAMELOG("%s")\nEND SUB\n'
                        % (trig, dx, dy, msg))


# ------------------------------------------------------------------------------------------- le mappe
def village(w):
    ox, oy = MAP_W, MAP_H
    P = lambda x, y: (ox + x, oy + y)
    w.path([P(x, y) for x in range(8, 17) for y in range(10, 13)], tile=COBBLE)       # piazza
    door_t = w.house(ox + 2, oy + 7, 5, "locanda")
    door_c = w.house(ox + 20, oy + 7, 4, "casa")
    door_p = w.house(ox + 8, oy + 2, 5, "cappella", stone=True)
    w.path([P(4, y) for y in (10, 11, 12)])
    w.path([(door_c[0], y) for y in range(oy + 10, oy + 13)])
    w.path([(door_p[0], y) for y in range(oy + 5, oy + 10)])
    w.L[4][oy + 8][ox + 12] = STALL_TOP
    w.block(*P(12, 8))
    w.obj("mercante", *P(12, 9), STALL_BOT)
    w.obj("cassa", *P(8, 9), CHEST)
    w.obj("banco", *P(14, 9), WORKBENCH)
    w.obj("alambicco", *P(16, 9), ALEMBIC)
    w.obj("forno", *P(7, 9), FURNACE)                     # fucina: lingotti e carbone
    w.obj("fuoco", *P(12, 11), FIRE)
    w.safezone(ox + 1, oy + 1, ox + 25, oy + 12, "villaggio")
    for y in range(17, 21):                                                          # orto pubblico
        for x in range(2, 7):
            w.L[0][oy + y][ox + x] = TILLED
            w.add_ev(ox + x, oy + y, "garden %d %d 0" % (ox + x, oy + y))
            w.used.add(P(x, y))
    w.tree(*P(24, 4))
    for (x, y) in ((8, 18), (10, 21), (12, 17), (9, 24), (14, 22), (1, 23)):
        w.resource(*P(x, y), "albero", w.rng.randint(15, 40))
    w.resource(*P(12, 24), "quercia", 150, 1800)
    for (x, y) in ((21, 18), (23, 21), (20, 23), (24, 24), (22, 16)):
        w.resource(*P(x, y), "roccia", 0, 900)
    # interni (mappa 0,3)
    iy = 3 * MAP_H
    # locanda: il locandiere sta dietro al bancone, la cameriera gira fra i tavoli ("tavolo": il server ne ricava
    # il giro), la scala nell'angolo porta alle camere ("png_*": NPG del paese creati dal server)
    w.room("locanda", 2, iy + 6, 10, 6, door_t, "la locanda: parla col locandiere al bancone", furniture=(
        (1, -1, HEARTH, 0, 1, "cucina"),
        (6, 1, COUNTER, 3, 1, None), (7, 1, COUNTER, 3, 1, "taverna"), (8, 1, COUNTER, 3, 1, None),
        (9, 1, COUNTER, 3, 1, None), (9, 0, BARRELS, 3, 1, None), (0, 5, BARRELS, 3, 1, None),
        (2, 2, TABLE, 3, 1, "tavolo"), (2, 4, TABLE, 3, 1, "tavolo"), (6, 4, TABLE, 3, 1, "tavolo"),
        (4, 3, RUG, 0, 0, None)))
    w.add_ev(9, iy + 6, "object png_locandiere 1 0 9 %d" % (iy + 6))
    w.add_ev(6, iy + 9, "object png_cameriera 1 0 6 %d" % (iy + 9))
    # piano di sopra: camere con i letti (si riposa dopo aver preso una stanza dal locandiere)
    w.room("camere", 17, iy + 17, 7, 5, None, "", furniture=(
        (2, 0, BED, 3, 1, "letto"), (4, 0, BED, 3, 1, "letto"), (6, 0, BED, 3, 1, "letto"),
        (6, 3, BED, 3, 1, "letto"), (2, 3, TABLE, 3, 1, None), (0, 4, CANDLES, 3, 1, None),
        (4, 2, RUG, 0, 0, None)))
    w.stairs("locanda", (2, iy + 6), (17, iy + 17), "sali alle camere della locanda", "torni nella sala della locanda")
    w.safezone(16, iy + 16, 24, iy + 22, "camere")
    w.room("casa", 16, iy + 6, 7, 5, door_c, "una casa del villaggio", furniture=(
        (5, -1, HEARTH, 0, 1, "cucina"), (0, 0, BED, 3, 1, None), (0, 1, BED, 3, 1, None),
        (4, 2, TABLE, 3, 1, None), (6, 4, BARRELS, 3, 1, None), (2, 2, RUG, 0, 0, None)))
    w.room("cappella", 6, iy + 17, 9, 6, door_p, "la cappella: luogo consacrato", stone=True, furniture=(
        (4, 0, ALTAR, 3, 1, None), (2, 0, CANDLES, 3, 1, None), (6, 0, CANDLES, 3, 1, None),
        (1, 2, PEW, 3, 1, None), (2, 2, PEW, 3, 1, None), (6, 2, PEW, 3, 1, None), (7, 2, PEW, 3, 1, None),
        (1, 4, PEW, 3, 1, None), (2, 4, PEW, 3, 1, None), (6, 4, PEW, 3, 1, None), (7, 4, PEW, 3, 1, None),
        (4, 1, RUG, 0, 0, None), (4, 2, RUG, 0, 0, None), (4, 3, RUG, 0, 0, None), (4, 4, RUG, 0, 0, None)))
    w.safezone(5, iy + 16, 15, iy + 23, "cappella")
    w.safezone(1, iy + 5, 12, iy + 12, "locanda")
    return P(10, 12)


def build_world(outdir, scriptdir):
    w = World()
    # terreno: prato a est, erba altrove
    for my in range(OUT_H):
        for mx in range(WORLD_W):
            w.ground(mx * MAP_W, my * MAP_H, MAP_W, MAP_H, MEADOW if mx == 2 else GRASS)
    # strade: est-ovest attraverso il villaggio, nord-sud lungo la colonna centrale
    W3 = WORLD_W * MAP_W
    w.path([(x, y) for x in range(W3) for y in (MAP_H + 13, MAP_H + 14)] +
           [(x, y) for x in (MAP_W + 17, MAP_W + 18) for y in range(OUT_H * MAP_H) if not MAP_H + 1 <= y <= MAP_H + 12])
    spawn = village(w)
    # confine invisibile sull'ultima fila all'aperto: oltre ci sono solo gli interni
    for x in range(W3):
        w.block(x, OUT_H * MAP_H - 1)

    r = w.rng
    # (0,0) bosco oscuro
    w.scatter_trees(0, 0, 8, big=12)
    w.spawn(10, 10, "ragno", 2, 2, 240); w.spawn(18, 18, "ragno", 2, 1, 180)
    w.decorate(0, 0, flowers=0.0, mush=0.06, bones=0.02, tufts=0.03)
    # (1,0) colline rocciose con stagni
    w.pond(MAP_W + 4, 4, 5, 3); w.pond(MAP_W + 19, 8, 3, 3)
    w.scatter_rocks(1, 0, 18)
    w.scatter_trees(1, 0, 4)
    w.spawn(MAP_W + 12, 6, "ragno", 1, 1, 180)
    w.decorate(1, 0, flowers=0.02, stones=0.15)
    # (2,0) cimitero
    for x in range(2 * MAP_W + 6, 2 * MAP_W + 21, 3):
        for y in range(5, 18, 3):
            w.L[3][y][x] = TOMB
            w.block(x, y)
    w.scatter_trees(2, 0, 7, dead=True)
    w.spawn(2 * MAP_W + 13, 20, "lupo", 2, 2, 240)
    w.decorate(2, 0, meadow=True, flowers=0.0, bones=0.05, deadbush=0.04, mush=0.0)
    # (0,1) foresta
    w.scatter_trees(0, 1, 16, big=8, oak=4)
    w.spawn(8, MAP_H + 6, "lupo", 2, 1, 120); w.spawn(10, MAP_H + 20, "orso", 1, 2, 300)
    w.spawn(20, MAP_H + 12, "coniglio", 2, 1, 90)
    w.decorate(0, 1, mush=0.03)
    # (1,1) villaggio
    w.decorate(1, 1)
    # (2,1) prato dei lupi
    w.scatter_trees(2, 1, 12)
    w.scatter_rocks(2, 1, 5)
    w.spawn(2 * MAP_W + 14, MAP_H + 7, "lupo", 2, 1, 120)
    w.spawn(2 * MAP_W + 8, MAP_H + 20, "lupo", 1, 1, 120)
    w.spawn(2 * MAP_W + 21, MAP_H + 19, "lupo", 2, 2, 240)
    w.spawn(2 * MAP_W + 4, MAP_H + 4, "coniglio", 2, 1, 90)
    w.decorate(2, 1, meadow=True, bones=0.01)
    # (0,2) palude
    for (x, y, pw, ph) in ((3, 3, 4, 3), (12, 8, 5, 4), (4, 15, 3, 3), (16, 18, 4, 3)):
        w.pond(x, 2 * MAP_H + y, pw, ph)
    w.scatter_trees(0, 2, 6, dead=True)
    w.spawn(10, 2 * MAP_H + 16, "ragno", 2, 1, 180)
    w.decorate(0, 2, flowers=0.0, mush=0.06, deadbush=0.05, stones=0.02)
    # (1,2) campi e orti
    for (gx, gy) in ((3, 3), (3, 12), (21, 4), (21, 15)):
        for y in range(gy, gy + 5):
            for x in range(gx, gx + 4):
                X, Y = MAP_W + x, 2 * MAP_H + y
                if (X, Y) in w.used:
                    continue
                w.L[0][Y][X] = TILLED
                w.add_ev(X, Y, "garden %d %d 0" % (X, Y))
                w.used.add((X, Y))
    w.scatter_trees(1, 2, 5)
    w.spawn(MAP_W + 13, 2 * MAP_H + 10, "coniglio", 3, 1, 90)     # prede: scappano, vanno rincorse correndo
    w.decorate(1, 2, flowers=0.1)
    # (2,2) valle degli orsi
    w.scatter_trees(2, 2, 6, big=4, oak=5)
    w.scatter_rocks(2, 2, 8)
    w.spawn(2 * MAP_W + 12, 2 * MAP_H + 12, "orso", 2, 3, 400)
    w.decorate(2, 2, meadow=True)
    w.save(outdir, scriptdir, spawn)
    return w
