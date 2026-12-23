#!/usr/bin/env python3
"""genart.py - genera la grafica definitiva di altworld (riquadri 64x64, personaggi 64x128).

uso: scripts/genart.py [dir] [--maps] [--preview file.png]
  dir        cartella di destinazione (predefinita data/maps)
  --maps     riscrive anche il mondo di gioco (art_world.py): map_X_Y.map (aspetto), map_X_Y.ev (regole per
             mapsql -> DB), world.cfg e data/scripts/mondo.bas (porte delle case)
  --preview  salva una scena di prova composta (mappa, personaggi, oggetti) ingrandita 2x

Richiede Python 3 e Pillow. Scrive BMP 24 bit con colore chiave magenta, leggibili da gfx_load_bmp.
Personaggi in stile Diablo 1 (toni cupi, retinatura, ombreggiatura di volume), paesaggi a griglia alla
RPG Maker con la stessa tavolozza.
"""
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import art_chars as ch      # noqa: E402
import art_tiles as tl      # noqa: E402
import art_props as pr      # noqa: E402
import art_font as af       # noqa: E402
import art_icons as ai      # noqa: E402

import art_world as aw      # noqa: E402

def save_bmp(img, path):
    img.save(path, format="BMP")


def build_all(outdir, maps):
    os.makedirs(outdir, exist_ok=True)
    save_bmp(tl.build_tileset(), os.path.join(outdir, "tiles.bmp"))
    save_bmp(ch.sheet(lambda d, f: ch.draw_humanoid(ch.BASE, d, f)), os.path.join(outdir, "body.bmp"))
    for item in ch.ITEMS:                         # strati del paperdoll: chest.bmp, pants.bmp, ...
        save_bmp(ch.sheet(lambda d, f, it=item: ch.draw_layer(it, d, f)), os.path.join(outdir, item + ".bmp"))
    save_bmp(ch.sheet(ch.draw_helmet), os.path.join(outdir, "helmet.bmp"))
    for item in ch.ITEMS_LEATHER:                 # varianti di cuoio: chest_leather.bmp, ...
        save_bmp(ch.sheet(lambda d, f, it=item: ch.draw_layer(it, d, f, items=ch.ITEMS_LEATHER)),
                 os.path.join(outdir, item + "_leather.bmp"))
    save_bmp(ch.sheet(ch.draw_leather_cap), os.path.join(outdir, "helmet_leather.bmp"))
    save_bmp(ch.sheet(lambda d, f: ch.draw_humanoid(ch.MERC, d, f, seed=21), frames=3), os.path.join(outdir, "npc.bmp"))
    save_bmp(ch.sheet(ch.draw_wolf, frames=3), os.path.join(outdir, "mob_lupo.bmp"))
    save_bmp(ch.sheet(ch.draw_bear, frames=3), os.path.join(outdir, "mob_orso.bmp"))
    save_bmp(ch.sheet(ch.draw_spider, frames=3), os.path.join(outdir, "mob_ragno.bmp"))
    save_bmp(pr.build_props(), os.path.join(outdir, "props.bmp"))
    # personaggi e oggetti 3D renderizzati con Blender (build/chars3d, `make chars3d`): sostituiscono i fogli disegnati
    import art_chars3d
    done = art_chars3d.build(outdir)
    if done:
        print("personaggi 3D:", " ".join(done))
    af.build_all(outdir)
    ai.build_icons(outdir)
    if maps:
        scriptdir = os.path.join(os.path.dirname(os.path.abspath(outdir)), "scripts")
        aw.build_world(outdir, scriptdir)


def preview_scene(outdir, path):
    """Scene come le vede il client (senza HUD): il villaggio con personaggi e risorse, e gli interni."""
    from PIL import Image
    KEY = (255, 0, 255)
    T = tl.T
    tiles = Image.open(os.path.join(outdir, "tiles.bmp")).convert("RGB")
    cols = tiles.width // T
    W, H = aw.WORLD_W * aw.MAP_W, aw.WORLD_H * aw.MAP_H
    L = [[[0] * W for _ in range(H)] for _ in range(aw.LAYERS)]
    res = []
    for my in range(aw.WORLD_H):
        for mx in range(aw.WORLD_W):
            p = os.path.join(outdir, "map_%d_%d.map" % (mx, my))
            if not os.path.exists(p):
                continue
            cur, row = -1, 0
            for line in open(p):
                if line.startswith("layer"):
                    cur, row = int(line.split()[1]), 0
                elif cur >= 0 and line[:1].isdigit():
                    for i, v in enumerate(line.split()):
                        L[cur][my * aw.MAP_H + row][mx * aw.MAP_W + i] = int(v)
                    row += 1
            for line in open(p[:-4] + ".ev"):
                w = line.split()
                if w and w[0] == "resource":
                    cell = 0 if w[3] == "roccia" else 10 if int(w[4]) >= 100 else 3 if 50 <= int(w[4]) < 60 else 9
                    res.append((cell, int(w[1]), int(w[2])))
    sheets = {n: Image.open(os.path.join(outdir, n + ".bmp")).convert("RGB")
              for n in ("body", "helmet", "npc", "mob_lupo", "mob_orso", "mob_ragno", "props") + tuple(ch.ITEMS)}

    def view(x0, y0, vw, vh, actors):
        scr = Image.new("RGB", (vw * T, vh * T), (0, 0, 0))

        def blit(src, sx, sy, w, h, dx, dy):
            for y in range(h):
                for x in range(w):
                    c = src.getpixel((sx + x, sy + y))
                    if c != KEY and 0 <= dx + x < scr.width and 0 <= dy + y < scr.height:
                        scr.putpixel((dx + x, dy + y), c)

        def layer(l):
            for gy in range(y0, min(H, y0 + vh)):
                for gx in range(x0, min(W, x0 + vw)):
                    t = L[l][gy][gx]
                    if t:
                        i = t - 1
                        blit(tiles, (i % cols) * T, (i // cols) * T, T, T, (gx - x0) * T, (gy - y0) * T)
        for l in range(4):
            layer(l)
        for (cell, gx, gy) in res:
            if x0 <= gx < x0 + vw and y0 <= gy < y0 + vh:
                blit(sheets["props"], cell * T, 0, T, 2 * T, (gx - x0) * T, (gy - y0) * T - T)
        for (n, gx, gy, d, f) in sorted(actors, key=lambda a: a[2]):
            blit(sheets[n], f * T, d * 2 * T, T, 2 * T, (gx - x0) * T, (gy - y0) * T - T)
        layer(4)
        return scr

    full = ("body", "pants", "boots", "chest", "pauldrons", "gloves", "helmet", "shield", "weapon")
    ox, oy = aw.MAP_W, aw.MAP_H
    a1 = [(n, ox + 10, oy + 12, 1, 1) for n in full] + [("npc", ox + 6, oy + 11, 2, 2),
          ("body", ox + 13, oy + 12, 3, 0), ("weapon", ox + 13, oy + 12, 3, 0), ("mob_lupo", ox + 21, oy + 14, 3, 1)]
    top = view(ox, oy + 1, 22, 16, a1)
    iy = 3 * aw.MAP_H
    a2 = [("body", 7, iy + 10, 0, 0), ("chest", 7, iy + 10, 0, 0), ("npc", 4, iy + 9, 2, 1),
          ("body", 10, iy + 21, 0, 1)]
    inside = view(0, iy + 3, 24, 21, a2)
    mobs = view(0, 0, 22, 8, [("mob_ragno", 10, 5, 1, 1), ("mob_orso", 14, 6, 3, 0), ("mob_lupo", 6, 6, 2, 1)])
    out = Image.new("RGB", (max(top.width, inside.width), top.height + inside.height + mobs.height + 16), (20, 20, 22))
    out.paste(top, (0, 0)); out.paste(inside, (0, top.height + 8)); out.paste(mobs, (0, top.height + inside.height + 16))
    out.save(path)


def main(argv):
    outdir, maps, prev = "data/maps", False, None
    i = 1
    while i < len(argv):
        a = argv[i]
        if a == "--maps": maps = True
        elif a == "--preview" and i + 1 < len(argv): prev = argv[i + 1]; i += 1
        elif a.startswith("-"):
            print(__doc__); return 1
        else: outdir = a
        i += 1
    build_all(outdir, maps)
    if prev:
        preview_scene(outdir, prev)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
