"""Atlante del carattere dell'interfaccia: ASCII 32-126 in 16x6 celle, copertura in scala di grigi (bianco su nero)
piu' font.txt con 'cella_l cella_a ascesa altezza_maiuscole' e l'avanzamento di ogni carattere.
Il client lo usa al posto del carattere 3x5 del motore (testo con antialiasing a piena risoluzione)."""
import os
from PIL import Image, ImageDraw, ImageFont

# Times New Roman o il suo equivalente libero (stesse metriche): Liberation Serif
CANDIDATES = [
    "/usr/share/fonts/truetype/msttcorefonts/Times_New_Roman.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSerif-Regular.ttf",
    "/usr/share/fonts/opentype/urw-base35/C059-Roman.otf",
    "/usr/share/fonts/truetype/liberation/LiberationSerif-Bold.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf",
]


HERE = os.path.dirname(os.path.abspath(__file__))
# carattere gotico per titoli e intestazioni (UnifrakturMaguntia, licenza SIL OFL: data/fonts/OFL.txt)
GOTHIC = [os.path.join(HERE, "..", "data", "fonts", "UnifrakturMaguntia-Book.ttf")]

BOLD = [
    "/usr/share/fonts/truetype/msttcorefonts/Times_New_Roman_Bold.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSerif-Bold.ttf",
    "/usr/share/fonts/opentype/urw-base35/C059-Bold.otf",
]


def build_font(outdir, size=17, name="font", bold=False, gothic=False):
    path = next((p for p in (GOTHIC if gothic else []) + (BOLD if bold else CANDIDATES) if os.path.exists(p)), None)
    if not path:
        print("font: nessun carattere di sistema trovato, resta quello del motore")
        return False
    F = ImageFont.truetype(path, size)
    asc, desc = F.getmetrics()
    cw = max(int(F.getlength(chr(c))) for c in range(32, 127)) + 2
    ch = asc + desc + 1
    cap = F.getbbox("H")[3] - F.getbbox("H")[1]
    atlas = Image.new("RGB", (16 * cw, 6 * ch), (0, 0, 0))
    d = ImageDraw.Draw(atlas)
    adv = []
    for c in range(32, 127):
        i = c - 32
        x, y = (i % 16) * cw, (i // 16) * ch
        d.text((x + 1, y), chr(c), font=F, fill=(255, 255, 255))
        adv.append(int(round(F.getlength(chr(c)))))
    atlas.save(os.path.join(outdir, name + ".bmp"))
    with open(os.path.join(outdir, name + ".txt"), "w") as f:
        f.write("%d %d %d %d\n" % (cw, ch, asc, cap))
        f.write(" ".join(map(str, adv)) + "\n")
    return True


def build_all(outdir):
    """Caratteri dell'interfaccia per l'HUD ingrandito 2 (font.bmp ...) e per 3-6 (font_x3.bmp ...)."""
    for k in (2, 3, 4, 5, 6):
        sfx = "" if k == 2 else "_x%d" % k
        build_font(outdir, 17 * k // 2, "font" + sfx)
        build_font(outdir, 34 * k // 2, "font_title" + sfx, bold=True, gothic=True)
        build_font(outdir, 24 * k // 2, "font_head" + sfx, bold=True, gothic=True)


if __name__ == "__main__":
    import sys
    build_all(sys.argv[1] if len(sys.argv) > 1 else "data/maps")
    sys.exit(0)
    build_font(sys.argv[1] if len(sys.argv) > 1 else "data/maps")
    build_font(sys.argv[1] if len(sys.argv) > 1 else "data/maps", 34, "font_title", bold=True, gothic=True)
    build_font(sys.argv[1] if len(sys.argv) > 1 else "data/maps", 24, "font_head", bold=True, gothic=True)
