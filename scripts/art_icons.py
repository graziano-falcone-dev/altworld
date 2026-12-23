"""Icone degli oggetti (64x64) per i menu del client: armi e armature per ogni materiale, lingotti, minerali,
materie prime, cibo, pozioni e merci. Foglio icons.bmp (16 colonne) + icons.txt con 'nome indice' per riga.
Stile: volume con luce in alto a sinistra, contorno scuro, come gli sprite dei personaggi."""
import math
import os

from artlib import Canvas, Mask, RAMPS, KEY, new_sheet

S = 64
COLS = 16
OUT = (14, 10, 8)

# rampe dei materiali (scuro -> chiaro)
MAT = {
    "copper":         [(40, 16, 8), (92, 42, 20), (150, 78, 40), (198, 118, 66), (236, 170, 112)],
    "zinc":           [(28, 32, 36), (66, 74, 80), (110, 120, 126), (156, 166, 170), (204, 212, 214)],
    "lead":           [(16, 18, 24), (40, 44, 54), (70, 74, 86), (102, 106, 118), (140, 144, 154)],
    "brass":          [(44, 32, 8), (100, 76, 22), (160, 128, 48), (206, 176, 82), (240, 220, 140)],
    "steel":          RAMPS["steel"],
    "silver":         [(46, 50, 58), (100, 106, 118), (160, 166, 178), (206, 210, 220), (244, 246, 250)],
    "gold":           [(56, 34, 6), (120, 82, 14), (186, 140, 36), (228, 190, 70), (255, 236, 150)],
    "white_steel":    [(60, 66, 76), (120, 128, 140), (178, 186, 198), (220, 226, 234), (252, 252, 255)],
    "precious_steel": [(34, 30, 30), (76, 70, 64), (124, 116, 96), (176, 162, 120), (226, 206, 140)],
    "leather":        RAMPS["leather"],
    "iron":           [(20, 20, 22), (46, 44, 44), (78, 74, 70), (112, 106, 98), (150, 142, 130)],
}
MATS = ["copper", "zinc", "lead", "brass", "steel", "silver", "gold", "white_steel", "precious_steel", "leather"]
KINDS = ["sword", "shield", "gloves", "boots", "pauldrons", "chest", "pants", "helm", "bag",
         "axe", "mace", "dagger", "spear"]

WOOD = RAMPS["wood"]
LEATHER = RAMPS["leather"]
DLEATHER = RAMPS["dleather"]


def finish(c):
    c.outline(OUT)
    return c


def m():
    return Mask(S, S)


# ------------------------------------------------------------------ armi e armature
def sword(c, r):
    # lama in diagonale dal basso-sinistra all'alto-destra
    c.shade(m().poly([(16, 44), (20, 48), (54, 14), (56, 8), (50, 10)]), r, vol=0.7, base=0.35)
    c.shade(m().line([(19, 45), (52, 12)], 1), r, vol=0.2, base=0.85, noise=0.02)      # filo della lama
    c.shade(m().line([(10, 38), (26, 54)], 5), MAT["brass"] if r is not MAT["brass"] else MAT["gold"], vol=0.6, base=0.35)
    c.shade(m().line([(9, 55), (17, 47)], 5), DLEATHER, vol=0.5, base=0.3)              # impugnatura
    for k in range(3):
        c.shade(m().line([(10 + k * 3, 52 - k * 3), (13 + k * 3, 55 - k * 3)], 1), LEATHER, vol=0.2, base=0.7)
    c.shade(m().ellipse(4, 54, 11, 61), MAT["brass"], vol=0.7, base=0.35)               # pomo


def haft(c, a, b, w=4):
    c.shade(m().line([a, b], w), WOOD, vol=0.5, base=0.3)


def axe(c, r):
    haft(c, (12, 58), (46, 14))
    c.shade(m().poly([(38, 16), (46, 22), (52, 40), (60, 28), (58, 14), (48, 6), (34, 6)]), r, vol=0.7, base=0.3)
    c.shade(m().line([(53, 38), (59, 28), (57, 15), (48, 7)], 1), r, vol=0.2, base=0.85, noise=0.02)   # filo
    c.shade(m().line([(12, 58), (20, 48)], 5), DLEATHER, vol=0.5, base=0.3)


def mace(c, r):
    haft(c, (12, 58), (40, 22))
    c.shade(m().ellipse(32, 6, 56, 30), r, vol=0.8, base=0.3)
    for (x, y) in ((34, 8), (54, 8), (30, 20), (58, 20), (44, 3), (44, 33)):                          # punte
        c.shade(m().poly([(x - 3, y - 3), (x + 3, y - 3), (x + 3, y + 3), (x - 3, y + 3)]), r, vol=0.5, base=0.5)
    c.shade(m().line([(12, 58), (20, 48)], 5), DLEATHER, vol=0.5, base=0.3)


def dagger(c, r):
    c.shade(m().poly([(24, 34), (31, 41), (52, 16), (54, 10), (48, 12)]), r, vol=0.7, base=0.35)
    c.shade(m().line([(28, 37), (51, 13)], 1), r, vol=0.2, base=0.85, noise=0.02)
    c.shade(m().line([(20, 32), (33, 45)], 4), MAT["brass"] if r is not MAT["brass"] else MAT["gold"], vol=0.6, base=0.35)
    c.shade(m().line([(13, 52), (24, 41)], 6), DLEATHER, vol=0.5, base=0.3)
    c.shade(m().ellipse(8, 49, 16, 57), MAT["brass"], vol=0.7, base=0.35)


def spear(c, r):
    haft(c, (6, 60), (44, 20), 3)
    c.shade(m().poly([(40, 18), (46, 24), (56, 14), (60, 4), (50, 8)]), r, vol=0.7, base=0.35)
    c.shade(m().line([(43, 21), (58, 6)], 1), r, vol=0.2, base=0.85, noise=0.02)
    c.shade(m().line([(39, 21), (43, 25)], 4), MAT["brass"], vol=0.5, base=0.4)


def shield(c, r):
    body = m().poly([(10, 8), (54, 8), (54, 30), (46, 46), (32, 58), (18, 46), (10, 30)])
    c.shade(body, r, vol=0.6, base=0.28)
    inner = m().poly([(15, 13), (49, 13), (49, 30), (42, 42), (32, 52), (22, 42), (15, 30)])
    c.shade(inner, WOOD, vol=0.4, base=0.3)
    for x in (22, 32, 42):
        c.shade(m().line([(x, 14), (x, 48 - abs(x - 32) * 0.6)], 1), WOOD, vol=0.1, base=0.05, noise=0.02)
    c.shade(m().ellipse(25, 22, 39, 36), r, vol=0.8, base=0.3)                          # umbone
    for (x, y) in ((13, 11), (51, 11), (13, 28), (51, 28), (32, 55)):
        c.shade(m().ellipse(x - 1, y - 1, x + 1, y + 1), r, vol=0.3, base=0.8, noise=0.0)


def gloves(c, r):
    c.shade(m().poly([(18, 40), (42, 40), (44, 58), (16, 58)]), LEATHER, vol=0.5, base=0.3)   # polsino
    c.shade(m().poly([(16, 22), (44, 20), (46, 42), (16, 42)]), r, vol=0.6, base=0.3)          # dorso
    for i, x in enumerate((17, 24, 31, 38)):
        c.shade(m().line([(x + 2, 22), (x + 2, 8 + abs(i - 1.5) * 3)], 6), r, vol=0.6, base=0.3)
    c.shade(m().line([(46, 34), (54, 24)], 6), r, vol=0.6, base=0.3)                            # pollice
    c.shade(m().line([(16, 31), (45, 29)], 1), r, vol=0.1, base=0.1, noise=0.0)


def boots(c, r):
    c.shade(m().poly([(18, 6), (38, 6), (38, 40), (54, 46), (56, 56), (16, 56)]), r, vol=0.6, base=0.28)
    c.shade(m().rect(14, 54, 57, 59), DLEATHER, vol=0.3, base=0.2)                              # suola
    c.shade(m().rect(16, 6, 40, 12), r, vol=0.4, base=0.55)                                     # risvolto
    for y in (18, 26):
        c.shade(m().line([(20, y), (36, y)], 1), r, vol=0.0, base=0.1, noise=0.0)


def pauldrons(c, r):
    c.shade(m().ellipse(8, 14, 56, 54), r, vol=0.7, base=0.25)
    c.shade(m().ellipse(12, 26, 52, 58), r, vol=0.6, base=0.3)
    c.shade(m().ellipse(16, 38, 48, 60), r, vol=0.6, base=0.35)
    for (x, y) in ((16, 30), (48, 30), (32, 18)):
        c.shade(m().ellipse(x - 2, y - 2, x + 2, y + 2), MAT["brass"], vol=0.5, base=0.6)


def chest(c, r):
    c.shade(m().poly([(14, 10), (24, 6), (40, 6), (50, 10), (54, 24), (48, 58), (16, 58), (10, 24)]), r,
            vol=0.6, base=0.3)
    c.shade(m().poly([(24, 6), (40, 6), (36, 14), (28, 14)]), LEATHER, vol=0.2, base=0.15)     # scollo
    c.shade(m().line([(32, 16), (32, 54)], 2), r, vol=0.1, base=0.12, noise=0.0)
    for y in (28, 40):
        c.shade(m().line([(14, y), (50, y)], 1), r, vol=0.0, base=0.15, noise=0.0)
    c.shade(m().rect(16, 46, 48, 50), LEATHER, vol=0.3, base=0.35)                              # cintura
    c.shade(m().rect(29, 45, 35, 51), MAT["brass"], vol=0.4, base=0.6)


def pants(c, r):
    c.shade(m().poly([(16, 6), (48, 6), (52, 58), (36, 58), (32, 24), (28, 58), (12, 58)]), r, vol=0.6, base=0.3)
    c.shade(m().rect(16, 6, 48, 11), LEATHER, vol=0.3, base=0.3)
    for x, y in ((20, 38), (44, 38)):
        c.shade(m().ellipse(x - 5, y - 4, x + 5, y + 4), r, vol=0.7, base=0.45)                  # ginocchiere


def helm(c, r):
    c.shade(m().poly([(14, 30), (16, 16), (24, 8), (40, 8), (48, 16), (50, 30), (50, 54), (14, 54)]), r,
            vol=0.7, base=0.28)
    c.flat(m().rect(18, 30, 46, 34), (12, 10, 10))                                              # feritoia
    c.flat(m().rect(30, 34, 34, 50), (12, 10, 10))
    c.shade(m().line([(32, 8), (32, 28)], 3), r, vol=0.4, base=0.6)                             # cresta


def bag(c, r):
    c.shade(m().poly([(18, 18), (46, 18), (54, 34), (52, 54), (12, 54), (10, 34)]), LEATHER, vol=0.6, base=0.3)
    c.shade(m().poly([(22, 10), (42, 10), (46, 20), (18, 20)]), LEATHER, vol=0.5, base=0.4)
    c.shade(m().line([(16, 20), (48, 20)], 2), DLEATHER, vol=0.2, base=0.2)
    c.shade(m().ellipse(28, 26, 36, 34), r if r is not LEATHER else MAT["brass"], vol=0.6, base=0.5)   # fibbia


SHAPE = {"sword": sword, "shield": shield, "gloves": gloves, "boots": boots, "pauldrons": pauldrons,
         "chest": chest, "pants": pants, "helm": helm, "bag": bag,
         "axe": axe, "mace": mace, "dagger": dagger, "spear": spear}


# ------------------------------------------------------------------ materie prime e consumabili
def ingot(c, r):
    c.shade(m().poly([(8, 40), (20, 26), (56, 26), (44, 40)]), r, vol=0.3, base=0.75)          # faccia alta
    c.shade(m().poly([(8, 40), (44, 40), (44, 52), (8, 52)]), r, vol=0.4, base=0.42)
    c.shade(m().poly([(44, 40), (56, 26), (56, 38), (44, 52)]), r, vol=0.3, base=0.22)


def ore(c, r):
    rock = RAMPS["fur"]
    c.shade(m().poly([(10, 40), (16, 22), (30, 14), (46, 18), (56, 34), (50, 52), (24, 56)]), rock, vol=0.7, base=0.25)
    for i, (x, y) in enumerate(((24, 26), (38, 24), (30, 40), (44, 40), (20, 44))):
        c.shade(m().ellipse(x - 3, y - 2, x + 3, y + 3), r, vol=0.5, base=0.5 + 0.08 * (i % 2))


def leather_piece(c, r):
    c.shade(m().poly([(8, 20), (22, 10), (32, 16), (44, 8), (58, 20), (52, 36), (56, 52), (36, 48), (24, 56),
                      (8, 48), (14, 34)]), LEATHER, vol=0.5, base=0.35)


def raw_hide(c, r):
    c.shade(m().poly([(8, 20), (22, 10), (32, 16), (44, 8), (58, 20), (52, 36), (56, 52), (36, 48), (24, 56),
                      (8, 48), (14, 34)]), RAMPS["fur"], vol=0.5, base=0.35)


def strips(c, r):
    for i in range(3):
        y = 16 + i * 13
        c.shade(m().line([(8, y + 6), (24, y), (40, y + 6), (56, y)], 6), LEATHER, vol=0.4, base=0.35 + i * 0.05)


def planks(c, r):
    for i in range(3):
        y = 18 + i * 10
        c.shade(m().poly([(6, y + 6), (14, y), (58, y), (50, y + 6)]), WOOD, vol=0.3, base=0.7)
        c.shade(m().rect(6, y + 6, 50, y + 12), WOOD, vol=0.4, base=0.4)


def logs(c, r, dry=False):
    ramp = RAMPS["pale"] if dry else WOOD
    for i, (x, y) in enumerate(((10, 30), (28, 30), (19, 16))):
        c.shade(m().rect(x + 4, y, x + 30, y + 14), ramp, vol=0.5, base=0.35)
        c.shade(m().ellipse(x, y, x + 12, y + 14), RAMPS["linen"], vol=0.6, base=0.45)


def charcoal(c, r):
    coal = [(6, 6, 8), (16, 16, 18), (30, 30, 32), (48, 48, 52), (70, 70, 76)]
    for (x0, y0, x1, y1) in ((8, 30, 30, 52), (26, 24, 52, 50), (18, 12, 40, 34)):
        c.shade(m().ellipse(x0, y0, x1, y1), coal, vol=0.7, base=0.25)


def stone(c, r):
    c.shade(m().poly([(10, 44), (16, 22), (34, 12), (52, 24), (54, 46), (30, 56)]), RAMPS["fur"], vol=0.7, base=0.3)


def humus(c, r):
    c.shade(m().ellipse(8, 28, 56, 56), RAMPS["dleather"], vol=0.6, base=0.35)
    for (x, y) in ((20, 36), (34, 32), (44, 42), (26, 46)):
        c.shade(m().ellipse(x - 2, y - 2, x + 2, y + 2), RAMPS["green"], vol=0.3, base=0.6)


def bowl(c, r):
    c.shade(m().ellipse(8, 22, 56, 40), [(60, 20, 8), (110, 40, 14), (160, 70, 24), (200, 110, 40), (230, 160, 80)],
            vol=0.3, base=0.55)                                                                 # zuppa
    c.shade(m().poly([(6, 30), (58, 30), (50, 50), (14, 50)]), WOOD, vol=0.5, base=0.4)
    c.shade(m().line([(40, 26), (56, 8)], 3), WOOD, vol=0.3, base=0.6)                          # cucchiaio


def potion(c, r):
    glass = [(30, 36, 40), (60, 70, 78), (110, 124, 132), (170, 184, 190), (230, 240, 244)]
    c.shade(m().ellipse(12, 22, 52, 60), glass, vol=0.6, base=0.35)
    c.shade(m().ellipse(15, 34, 49, 58), r, vol=0.7, base=0.45)                                 # liquido
    c.shade(m().rect(26, 8, 38, 24), glass, vol=0.4, base=0.45)
    c.shade(m().rect(25, 4, 39, 10), WOOD, vol=0.4, base=0.4)                                   # tappo
    c.shade(m().ellipse(20, 28, 26, 36), glass, vol=0.0, base=0.95, noise=0.0)                  # riflesso


def bandage(c, r):
    cloth = RAMPS["linen"]
    c.shade(m().ellipse(10, 18, 42, 50), cloth, vol=0.6, base=0.5)
    c.shade(m().ellipse(20, 28, 32, 40), cloth, vol=0.3, base=0.2)
    c.shade(m().poly([(36, 36), (58, 44), (54, 52), (32, 46)]), cloth, vol=0.3, base=0.6)


def rescue_stone(c, r):
    glow = [(10, 20, 50), (30, 60, 130), (60, 120, 200), (120, 190, 240), (210, 240, 255)]
    c.shade(m().poly([(32, 6), (52, 24), (44, 56), (20, 56), (12, 24)]), glow, vol=0.8, base=0.35)
    c.shade(m().line([(32, 6), (32, 56)], 1), glow, vol=0.0, base=0.95, noise=0.0)


def fruit(c, r):
    c.shade(m().ellipse(12, 16, 52, 56), r, vol=0.7, base=0.35)
    c.shade(m().poly([(32, 18), (40, 6), (44, 10)]), RAMPS["green"], vol=0.3, base=0.5)


def coins(c, r):
    for i, (x, y) in enumerate(((10, 34), (24, 28), (36, 36), (20, 42), (30, 20))):
        c.shade(m().ellipse(x, y, x + 18, y + 12), MAT["gold"], vol=0.6, base=0.45 + 0.05 * (i % 2))


def meat(c, r, cooked=False):
    raw = [(40, 6, 8), (100, 20, 24), (160, 46, 50), (200, 90, 90), (236, 150, 140)]
    roast = [(30, 12, 4), (76, 34, 12), (124, 62, 24), (170, 100, 44), (214, 150, 80)]
    c.shade(m().ellipse(10, 16, 50, 48), roast if cooked else raw, vol=0.7, base=0.35)
    c.shade(m().line([(44, 42), (58, 56)], 5), RAMPS["bone"], vol=0.4, base=0.55)               # osso
    c.shade(m().ellipse(53, 50, 61, 58), RAMPS["bone"], vol=0.5, base=0.6)
    if not cooked:
        c.shade(m().ellipse(18, 22, 30, 32), RAMPS["pale"], vol=0.2, base=0.75)                  # grasso


def skewer(c, r):
    c.shade(m().line([(6, 58), (58, 6)], 2), WOOD, vol=0.2, base=0.6)
    for i, (x, y) in enumerate(((18, 46), (30, 34), (42, 22))):
        ramp = ORANGE if i == 1 else [(30, 12, 4), (76, 34, 12), (124, 62, 24), (170, 100, 44), (214, 150, 80)]
        c.shade(m().ellipse(x - 7, y - 7, x + 7, y + 7), ramp, vol=0.7, base=0.4)


def stew(c, r):
    pot = [(10, 10, 12), (28, 28, 30), (50, 50, 52), (76, 74, 72), (110, 106, 100)]
    c.shade(m().ellipse(8, 18, 56, 34), [(40, 18, 8), (90, 44, 16), (140, 80, 30), (180, 120, 50), (220, 170, 90)],
            vol=0.3, base=0.55)
    for (x, y) in ((22, 24), (34, 22), (42, 27)):
        c.shade(m().ellipse(x - 3, y - 3, x + 3, y + 3), ORANGE if x == 34 else GREENP, vol=0.4, base=0.5)
    c.shade(m().poly([(6, 28), (58, 28), (54, 52), (10, 52)]), pot, vol=0.6, base=0.35)
    c.shade(m().rect(4, 30, 60, 33), pot, vol=0.3, base=0.55)


def polenta(c, r):
    c.shade(m().ellipse(6, 34, 58, 56), WOOD, vol=0.5, base=0.4)                                 # tagliere
    c.shade(m().ellipse(12, 20, 52, 46), MAT["gold"], vol=0.6, base=0.45)


def pie(c, r):
    crust = [(50, 26, 8), (110, 64, 22), (170, 110, 50), (210, 156, 90), (240, 204, 150)]
    c.shade(m().ellipse(6, 26, 58, 54), crust, vol=0.6, base=0.45)
    for x in (16, 26, 36, 46):
        c.shade(m().line([(x, 30), (x - 6, 50)], 2), crust, vol=0.2, base=0.75)
    c.shade(m().ellipse(26, 32, 38, 42), RED, vol=0.4, base=0.45)


def fruit_bowl(c, r):
    for (x, y, rr) in ((22, 28, RED), (36, 26, GREENP), (30, 20, ORANGE)):
        c.shade(m().ellipse(x - 9, y - 9, x + 9, y + 9), rr, vol=0.7, base=0.4)
    c.shade(m().poly([(6, 30), (58, 30), (50, 52), (14, 52)]), WOOD, vol=0.5, base=0.4)


def cabbage_soup(c, r):
    c.shade(m().ellipse(8, 22, 56, 40), GREENP, vol=0.3, base=0.45)
    c.shade(m().poly([(6, 30), (58, 30), (50, 50), (14, 50)]), WOOD, vol=0.5, base=0.4)


def pinecones(c, r):
    for (x, y) in ((22, 34), (40, 30)):
        c.shade(m().ellipse(x - 10, y - 14, x + 10, y + 14), [(30, 14, 6), (70, 36, 14), (110, 64, 28), (150, 96, 48), (190, 140, 80)],
                vol=0.7, base=0.4)
        for k in range(3):
            c.shade(m().line([(x - 8, y - 8 + k * 7), (x + 8, y - 8 + k * 7)], 1), WOOD, vol=0.0, base=0.1, noise=0.0)


RED = [(40, 4, 4), (100, 12, 12), (170, 30, 24), (220, 70, 50), (255, 140, 110)]
GREENP = [(6, 30, 10), (20, 80, 26), (40, 140, 50), (90, 200, 90), (170, 250, 160)]
BLUEP = [(6, 16, 40), (16, 46, 110), (36, 90, 180), (90, 150, 230), (170, 210, 255)]
ORANGE = [(60, 20, 0), (140, 60, 10), (210, 110, 30), (240, 160, 60), (255, 210, 130)]

EXTRA = [
    ("leather", leather_piece, None), ("raw_hide", raw_hide, None), ("strips", strips, None),
    ("planks", planks, None), ("wood", logs, None), ("dry_wood", lambda c, r: logs(c, r, True), None),
    ("charcoal", charcoal, None), ("stone", stone, None), ("humus", humus, None),
    ("zuppa", bowl, None), ("pozione_forza", potion, RED), ("pozione_agilita", potion, GREENP),
    ("antidoto", potion, BLUEP), ("bandage", bandage, None), ("rescue_stone", rescue_stone, None),
    ("coin", coins, None),
    ("fruit_melo", fruit, RED), ("fruit_pomodoro", fruit, RED), ("fruit_cocomero", fruit, GREENP),
    ("fruit_carota", fruit, ORANGE), ("fruit_cavolo", fruit, GREENP), ("fruit_pannocchia", fruit, MAT["gold"]),
    ("fruit_pino", fruit, RAMPS["wood"]),
    ("raw_meat", meat, None), ("carne_arrosto", lambda c, r: meat(c, r, True), None), ("spiedino", skewer, None),
    ("stufato", stew, None), ("polenta", polenta, None), ("torta_mele", pie, None), ("macedonia", fruit_bowl, None),
    ("zuppa_cavolo", cabbage_soup, None), ("pigne_tostate", pinecones, None),
]


SMALL = 20


def small_sheet(sheet, n):
    """Icone piccole per le righe degli elenchi (SMALL px): riduzione con filtro, bordi netti sul colore chiave."""
    from PIL import Image
    rows = (n + COLS - 1) // COLS
    out = new_sheet(COLS * SMALL, rows * SMALL)
    for i in range(n):
        x, y = (i % COLS) * S, (i // COLS) * S
        ic = sheet.crop((x, y, x + S, y + S)).convert("RGBA")
        px = ic.load()
        for yy in range(S):
            for xx in range(S):
                if px[xx, yy][:3] == KEY:
                    px[xx, yy] = (0, 0, 0, 0)
        sm = ic.resize((SMALL, SMALL), Image.LANCZOS)
        sp = sm.load()
        op = out.load()
        for yy in range(SMALL):
            for xx in range(SMALL):
                r, g, b, a = sp[xx, yy]
                if a >= 110:
                    op[(i % COLS) * SMALL + xx, (i // COLS) * SMALL + yy] = (r, g, b) if (r, g, b) != KEY else (r, 1, b)
    return out


def build_icons(outdir):
    entries = []
    for k in KINDS:
        for mt in MATS:
            entries.append(("%s_%s" % (k, mt), SHAPE[k], MAT[mt]))
    for mt in ("copper", "zinc", "lead", "iron", "silver", "gold", "brass", "steel", "white_steel", "precious_steel"):
        entries.append(("ingot_%s" % mt, ingot, MAT[mt]))
    for mt in ("copper", "zinc", "lead", "iron", "silver", "gold"):
        entries.append(("ore_%s" % mt, ore, MAT[mt]))
    entries += EXTRA
    rows = (len(entries) + COLS - 1) // COLS
    sheet = new_sheet(COLS * S, rows * S)
    names = []
    for i, (name, fn, ramp) in enumerate(entries):
        c = Canvas(S, S, seed=100 + i)
        fn(c, ramp)
        finish(c)
        c.paste_into(sheet, (i % COLS) * S, (i // COLS) * S)
        names.append("%s %d" % (name, i))
    sheet.save(os.path.join(outdir, "icons.bmp"), format="BMP")
    small_sheet(sheet, len(entries)).save(os.path.join(outdir, "icons_small.bmp"), format="BMP")
    with open(os.path.join(outdir, "icons.txt"), "w") as f:
        f.write("%d %d\n" % (S, COLS))
        f.write("\n".join(names) + "\n")
    return sheet


if __name__ == "__main__":
    import sys
    out = sys.argv[1] if len(sys.argv) > 1 else "data/maps"
    sh = build_icons(out)
    from artlib import preview
    preview(sh, sys.argv[2] if len(sys.argv) > 2 else "build/icons_preview.png", scale=1, bg=(30, 24, 20))
