"""art_chars3d.py - fogli dei personaggi dai render 3D di Blender (scripts/blender_chars.py).

    python3 scripts/art_chars3d.py OUTDIR [--render] [strati...]

--render lancia Blender (serve 'blender' nel PATH) e mette i render in build/chars3d; poi i render vengono
ridotti a riquadri 64x128, con il colore chiave magenta per il trasparente, e montati in fogli 4 direzioni x
N pose (gli stessi nomi dei fogli disegnati a programma: body.bmp, chest.bmp, ..., npc.bmp). Il metallo
(maschera AOV) diventa grigio puro con i livelli della rampa "msteel", cosi' il client lo tinge nel materiale;
i pixel non metallici che per caso sono grigi vengono spostati di un'unita' per non essere tinti.
"""
import os
import subprocess
import sys

from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
RENDER = os.path.join(ROOT, "build", "chars3d")
FW, FH = 64, 128
LAYERS = ["body", "chest", "pants", "boots", "gloves", "pauldrons", "helmet", "shield", "weapon",
          "chest_leather", "pants_leather", "boots_leather", "gloves_leather", "pauldrons_leather",
          "helmet_leather", "weapon_axe", "weapon_mace", "weapon_dagger", "weapon_spear", "npc",
          "npc_locandiere", "npc_cameriera", "mob_lupo", "mob_orso", "mob_ragno", "mob_coniglio"]
KEY = (255, 0, 255)
# grigi del metallo: luminanza del render (0..255) -> livelli 20..200 (rampa msteel del client: 20..178)
M_LO, M_HI = 20, 205


def run_blender(only):
    os.makedirs(RENDER, exist_ok=True)
    cmd = ["blender", "-b", "--factory-startup", "-P", os.path.join(HERE, "blender_chars.py"), "--", RENDER] + only
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)


def find(layer, d, f, kind):
    """Il nodo File Output aggiunge il numero del fotogramma al nome."""
    base = "%s_%d_%d_%s_" % (layer, d, f, kind)
    for n in os.listdir(RENDER):
        if n.startswith(base) and n.endswith(".png"):
            return os.path.join(RENDER, n)
    if layer.startswith("weapon_"):               # pose di lavoro: ascia e piccone sono gia' nello strato "weapon"
        return find("weapon", d, f, kind)
    if layer.startswith("npc_") and 3 <= f <= 10:  # gente del paese: solo fermi e in cammino (0-2, 11-12)
        return find(layer, d, 0, kind)
    return None


def frame(layer, d, f, shadow):
    src = Image.open(find(layer, d, f, "img")).convert("RGBA")
    FW = src.size[0] * FH // src.size[1]          # i mob larghi hanno riquadri da 96 px
    mp = find(layer, d, f, "metal")
    metal = Image.open(mp).convert("L") if mp else None
    # riduzione con alfa premoltiplicato: i bordi non si sporcano di nero
    r, g, b, a = src.split()
    pm = Image.merge("RGB", [Image.composite(c, Image.new("L", src.size, 0), a) for c in (r, g, b)])
    pm = pm.resize((FW, FH), Image.LANCZOS).filter(ImageFilter.UnsharpMask(radius=0.8, percent=60, threshold=1))
    al = a.resize((FW, FH), Image.LANCZOS)
    mt = metal.resize((FW, FH), Image.BILINEAR) if metal else None
    out = Image.new("RGB", (FW, FH), KEY)
    P, A, O = pm.load(), al.load(), out.load()
    M = mt.load() if mt else None
    if shadow:   # ombra a terra retinata sotto i piedi, come nei fogli disegnati
        cx, cy, rx, ry = (FW // 2, 123, 8, 3) if layer == "mob_coniglio" else (FW // 2, 123, 17, 4)
        for y in range(cy - ry, cy + ry + 1):
            for x in range(cx - rx, cx + rx + 1):
                if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1 and (x + y) % 2 == 0:
                    O[x, y] = (8, 6, 6)
    for y in range(FH):
        for x in range(FW):
            al_ = A[x, y]
            if al_ < 110:
                continue
            k = 255.0 / al_
            cr, cg, cb = (min(255, int(c * k)) for c in P[x, y])
            if M and M[x, y] >= 128:
                lum = 0.3 * cr + 0.59 * cg + 0.11 * cb
                v = int(M_LO + (M_HI - M_LO) * min(1.0, lum / 230.0))
                O[x, y] = (v, v, v)
            else:
                if cr == cg == cb:
                    cb = cb + 1 if cb < 255 else cb - 1
                if (cr, cg, cb) == KEY:
                    cg = 1
                O[x, y] = (cr, cg, cb)
    # bordo morbido: i pixel trasparenti accanto alla sagoma prendono il vicino molto scurito
    edge = []
    for y in range(1, FH - 1):
        for x in range(1, FW - 1):
            if O[x, y] != KEY:
                continue
            nb = [O[x + dx, y + dy] for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)) if O[x + dx, y + dy] != KEY]
            if len(nb) >= 2 and A[x, y] >= 40:
                c = tuple(sum(p[i] for p in nb) // len(nb) for i in range(3))
                edge.append((x, y, (int(c[0] * .32) + 6, int(c[1] * .3) + 5, int(c[2] * .28) + 4)))
    for x, y, c in edge:
        O[x, y] = c if not (c[0] == c[1] == c[2]) else (c[0], c[1], c[2] + 1)
    return out


def nframes(layer):
    """Pose consecutive presenti in tutte e 4 le direzioni (5 = passo e attacco, 11 = anche il lavoro)."""
    n = 0
    while all(find(layer, d, n, "img") for d in range(4)):
        n += 1
    return n


def frame_w(layer):
    w, h = Image.open(find(layer, 1, 0, "img")).size
    return w * FH // h


def sheet(layer):
    n = nframes(layer)
    FW = frame_w(layer)
    img = Image.new("RGB", (FW * n, FH * 4), KEY)
    shadow = layer == "body" or layer.startswith("npc") or layer.startswith("mob_")
    for d in range(4):
        for f in range(n):
            fr = frame(layer, d, f, shadow)
            img.paste(fr, (f * FW + (FW - fr.size[0]) // 2, d * FH))
    return img


PROPS = ["prop_rock", "prop_rubble", "prop_stump", "prop_deadtree", "prop_humus", "prop_sack", "prop_plant0",
         "prop_plant1", "prop_plant2", "prop_sapling", "prop_oldtree"]          # ordine di props.bmp (PR_*)
PROP_SHADOW = {"prop_rock", "prop_stump", "prop_deadtree", "prop_sack", "prop_sapling", "prop_oldtree"}


def build_props(outdir):
    """props.bmp (11 oggetti 64x128 in fila) dai render, se ci sono tutti."""
    if not os.path.isdir(RENDER) or not all(find(p, 1, 0, "img") for p in PROPS):
        return False
    img = Image.new("RGB", (FW * len(PROPS), FH), KEY)
    for i, p in enumerate(PROPS):
        img.paste(frame(p, 1, 0, p in PROP_SHADOW), (i * FW, 0))
    img.save(os.path.join(outdir, "props.bmp"))
    return True


# riquadri dell'albero grande nel tileset: (colonna, riga) nell'inquadratura 3x4 -> numero del riquadro
TREE_TILES = {(1, 3): 2, (1, 1): 3, (0, 0): 9, (1, 0): 10, (2, 0): 11, (0, 1): 12, (2, 1): 13, (0, 2): 14, (1, 2): 15,
              (2, 2): 16}
TILE_COLS = 8


def build_tree_tiles(outdir):
    """Sostituisce tronco e chioma dell'albero grande in tiles.bmp con il render 3D (tile_tree)."""
    src_p = find("tile_tree", 1, 0, "img") if os.path.isdir(RENDER) else None
    path = os.path.join(outdir, "tiles.bmp")
    if not src_p or not os.path.exists(path):
        return False
    T = 64
    src = Image.open(src_p).convert("RGBA")
    r, g, b, a = src.split()
    pm = Image.merge("RGB", [Image.composite(c, Image.new("L", src.size, 0), a) for c in (r, g, b)])
    pm = pm.resize((3 * T, 4 * T), Image.LANCZOS).filter(ImageFilter.UnsharpMask(radius=0.8, percent=50, threshold=1))
    al = a.resize((3 * T, 4 * T), Image.LANCZOS)
    tiles = Image.open(path).convert("RGB")
    P, A = pm.load(), al.load()
    for (cx, cy), idx in TREE_TILES.items():
        tx, ty = ((idx - 1) % TILE_COLS) * T, ((idx - 1) // TILE_COLS) * T
        for y in range(T):
            for x in range(T):
                sx, sy = cx * T + x, cy * T + y
                al_ = A[sx, sy]
                if al_ < 110:
                    tiles.putpixel((tx + x, ty + y), KEY)
                    continue
                k = 255.0 / al_
                c = tuple(min(255, int(v * k)) for v in P[sx, sy])
                if c == KEY:
                    c = (255, 1, 255)
                tiles.putpixel((tx + x, ty + y), c)
    tiles.save(path)
    return True


def build(outdir, only=None):
    done = []
    if (not only or "tiles" in only) and build_tree_tiles(outdir):
        done.append("albero")
    if (not only or "props" in only) and build_props(outdir):
        done.append("props")
    for layer in LAYERS:
        if only and layer not in only:
            continue
        if not os.path.isdir(RENDER) or nframes(layer) < 3:
            if os.path.exists(os.path.join(outdir, layer + ".meta")):
                os.remove(os.path.join(outdir, layer + ".meta"))   # resta il foglio disegnato da 64 px
            continue
        sheet(layer).save(os.path.join(outdir, layer + ".bmp"))
        meta = os.path.join(outdir, layer + ".meta")
        fw = frame_w(layer)
        if fw != FW:     # riquadro piu' largo: metadati per il motore, centrato sul riquadro del personaggio
            with open(meta, "w") as mf:
                mf.write("frame_w %d\nframe_h %d\nanchor_x %d\n" % (fw, FH, (fw - FW) // 2))
        elif os.path.exists(meta):
            os.remove(meta)
        done.append(layer)
    return done


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    out = args[0] if args else os.path.join(ROOT, "data", "maps")
    only = args[1:]
    if "--render" in sys.argv:
        run_blender(only)
    print("fogli 3D:", " ".join(build(out, only)))
