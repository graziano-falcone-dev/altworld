"""blender_chars.py - personaggi 3D renderizzati in Blender (si esegue dentro Blender, vedi art_chars3d.py).

    blender -b --factory-startup -P scripts/blender_chars.py -- OUTDIR [strati...]

Costruisce un uomo a pezzi rigidi appesi a giunture (empty), i pezzi d'equipaggiamento in collezioni separate,
e renderizza ogni strato in 4 direzioni (su, giu', destra, sinistra) per 5 pose (fermo, passo, passo, carica,
fendente). Ogni strato si renderizza con il corpo come maschera (holdout): resta solo la parte visibile del
pezzo, che il client sovrappone al corpo. Accanto a ogni immagine esce la maschera del metallo (AOV "metal"),
che art_chars3d.py usa per portare il metallo in grigio puro (il client lo tinge nel materiale indossato).
Tutto il modello e' originale, fatto di primitive.
"""
import math
import os
import sys

import bpy
import bmesh
from mathutils import Vector

ARGV = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = ARGV[0] if ARGV else "/tmp/chars3d"
ONLY = set(ARGV[1:])
RW, RH = 128, 256                     # render al doppio del riquadro 64x128, poi ridotto
SCREEN_H = 2.4                        # metri inquadrati in altezza
FOOT_PX = 248                         # riga dei piedi nel render (124 nel riquadro)
PITCH = math.radians(28)              # la camera guarda in basso di tanto

# ---------------------------------------------------------------------------------------------- scena
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "BLENDER_EEVEE_NEXT"
scene.render.resolution_x, scene.render.resolution_y = RW, RH
scene.render.resolution_percentage = 100
scene.render.film_transparent = True
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"
scene.view_settings.view_transform = "Standard"
scene.view_settings.look = "Medium High Contrast"
try:
    scene.eevee.taa_render_samples = 12
    scene.eevee.use_shadows = True
except AttributeError:
    pass

world = bpy.data.worlds.new("w")
scene.world = world
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.09, 0.09, 0.1, 1)
world.node_tree.nodes["Background"].inputs[1].default_value = 1.0

COLL = {}


def coll(name):
    if name not in COLL:
        c = bpy.data.collections.new(name)
        scene.collection.children.link(c)
        COLL[name] = c
    return COLL[name]


def link(obj, cname):
    for c in obj.users_collection:
        c.objects.unlink(obj)
    coll(cname).objects.link(obj)


# ---------------------------------------------------------------------------------------------- materiali
MATS = {}


def mat(name, rgb, rough=0.7, metal=0.0, is_metal=False, bump=None, sheen=0.0):
    """Materiale semplice; is_metal scrive 1 nell'AOV "metal". bump: (scala, forza) di un rumore."""
    key = name
    if key in MATS:
        return MATS[key]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*rgb, 1)
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if sheen and "Sheen Weight" in bsdf.inputs:
        bsdf.inputs["Sheen Weight"].default_value = sheen
    if bump:
        tex = nt.nodes.new("ShaderNodeTexVoronoi" if bump[2:] == ("rings",) else "ShaderNodeTexNoise")
        tex.inputs["Scale"].default_value = bump[0]
        b = nt.nodes.new("ShaderNodeBump")
        b.inputs["Strength"].default_value = bump[1]
        nt.links.new(tex.outputs[0] if bump[2:] != ("rings",) else tex.outputs["Distance"], b.inputs["Height"])
        nt.links.new(b.outputs["Normal"], bsdf.inputs["Normal"])
    aov = nt.nodes.new("ShaderNodeOutputAOV")
    aov.aov_name = "metal"
    aov.inputs["Value"].default_value = 1.0 if is_metal else 0.0
    MATS[key] = m
    return m


def srgb(r, g, b):
    return tuple(((c / 255.0 + 0.055) / 1.055) ** 2.4 for c in (r, g, b))


SKIN = mat("skin", srgb(150, 104, 80), 0.6, sheen=0.3)
HAIR = mat("hair", srgb(52, 34, 22), 0.8)
EYE = mat("eye", srgb(20, 16, 14), 0.4)
LINEN = mat("linen", srgb(112, 100, 76), 0.95, bump=(90, 0.35))
WOOL = mat("wool", srgb(58, 62, 74), 0.95, bump=(120, 0.3))
DLEATHER = mat("dleather", srgb(62, 42, 28), 0.6, bump=(40, 0.2))
LEATHER = mat("leather", srgb(104, 72, 44), 0.55, bump=(35, 0.25))
BELT = mat("belt", srgb(70, 46, 28), 0.5)
BRASS = mat("brass", srgb(190, 150, 70), 0.35, 1.0)
STEEL = mat("steel", (0.6, 0.6, 0.6), 0.38, 0.8, is_metal=True)
MAIL = mat("mail", (0.5, 0.5, 0.5), 0.5, 0.75, is_metal=True, bump=(260, 0.9, "rings"))
RED = mat("tabard", srgb(120, 24, 22), 0.9, bump=(80, 0.15))
CLOAK = mat("cloak", srgb(34, 30, 34), 0.95, bump=(60, 0.2))
GREEN = mat("green", srgb(48, 70, 40), 0.95, bump=(60, 0.2))
WOOD = mat("wood", srgb(70, 46, 26), 0.8, bump=(30, 0.3))

# ---------------------------------------------------------------------------------------------- geometria
JOINT = {}


def empty(name, parent=None, loc=(0, 0, 0)):
    e = bpy.data.objects.new(name, None)
    scene.collection.objects.link(e)
    e.empty_display_size = 0.05
    if parent:
        e.parent = parent
    e.location = loc
    e.rotation_mode = "XYZ"
    JOINT[name] = e
    return e


def finish(obj, parent, m, cname, smooth=True, sub=0):
    obj.data.materials.append(m)
    if smooth:
        for p in obj.data.polygons:
            p.use_smooth = True
    if sub:
        md = obj.modifiers.new("sub", "SUBSURF")
        md.levels = md.render_levels = sub
    obj.parent = parent
    link(obj, cname)
    return obj


def new_mesh_obj(name, bm):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    obj = bpy.data.objects.new(name, me)
    scene.collection.objects.link(obj)
    return obj


def blob(name, parent, loc, scale, m, cname, segs=20):
    """Ellissoide."""
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segs, v_segments=segs // 2 + 2, radius=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * scale[0] + loc[0], v.co.y * scale[1] + loc[1], v.co.z * scale[2] + loc[2]))
    return finish(new_mesh_obj(name, bm), parent, m, cname)


def limb(name, parent, length, r0, r1, m, cname, z0=0.0, sx=1.0, sy=1.0, segs=16, off=(0, 0), caps=True):
    """Tronco di cono lungo -Z dalla giuntura, con le estremita' arrotondate."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=segs, radius1=r1, radius2=r0, depth=length)
    for v in bm.verts:
        v.co = Vector((v.co.x * sx + off[0], v.co.y * sy + off[1], v.co.z - length / 2 + z0))
    obj = finish(new_mesh_obj(name, bm), parent, m, cname)
    if not caps:
        return obj
    blob(name + "_a", parent, (off[0], off[1], z0), (r0 * sx, r0 * sy, r0), m, cname, 14)
    blob(name + "_b", parent, (off[0], off[1], z0 - length), (r1 * sx, r1 * sy, r1), m, cname, 14)
    return obj


def box(name, parent, loc, dims, m, cname, bevel=0.01):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * dims[0] + loc[0], v.co.y * dims[1] + loc[1], v.co.z * dims[2] + loc[2]))
    obj = finish(new_mesh_obj(name, bm), parent, m, cname, smooth=False)
    if bevel:
        md = obj.modifiers.new("bev", "BEVEL")
        md.width, md.segments = bevel, 2
    return obj


def slab(name, parent, outline, thick, m, cname, axis="y", bevel=0.006):
    """Lastra da un contorno 2D (u, v): asse y = contorno nel piano XZ, spessore in Y."""
    bm = bmesh.new()
    vs = []
    for u, v in outline:
        vs.append(bm.verts.new((u, 0, v) if axis == "y" else (0, u, v)))
    f = bm.faces.new(vs)
    r = bmesh.ops.extrude_face_region(bm, geom=[f])
    d = Vector((0, thick, 0)) if axis == "y" else Vector((thick, 0, 0))
    bmesh.ops.translate(bm, vec=d, verts=[e for e in r["geom"] if isinstance(e, bmesh.types.BMVert)])
    bmesh.ops.translate(bm, vec=-d / 2, verts=bm.verts)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = finish(new_mesh_obj(name, bm), parent, m, cname, smooth=False)
    if bevel:
        md = obj.modifiers.new("bev", "BEVEL")
        md.width, md.segments = bevel, 2
    return obj


# ---------------------------------------------------------------------------------------------- scheletro
# Il personaggio guarda verso -Y (la camera). La sua destra e' a -X.
root = empty("root")
pelvis = empty("pelvis", root, (0, 0, 0.95))
spine = empty("spine", pelvis, (0, 0, 0.05))
neck = empty("neck", spine, (0, 0, 0.5))
headj = empty("head", neck, (0, 0, 0.07))
for side, sx in (("R", -1), ("L", 1)):
    sh = empty("sh" + side, spine, (0.205 * sx, 0, 0.43))
    el = empty("el" + side, sh, (0, 0, -0.29))
    ha = empty("ha" + side, el, (0, 0, -0.26))
    hp = empty("hip" + side, pelvis, (0.1 * sx, 0, -0.02))
    kn = empty("kn" + side, hp, (0, 0, -0.43))
    an = empty("an" + side, kn, (0, 0, -0.43))
J = JOINT


# ---------------------------------------------------------------------------------------------- corpo base
def build_body(cname="body", npc=False):
    torso_m = GREEN if npc else LINEN
    # busto: petto e ventre, spalle
    blob("chest", J["spine"], (0, 0.0, 0.33), (0.19, 0.12, 0.17), torso_m, cname)
    blob("belly", J["spine"], (0, 0.0, 0.12), (0.165, 0.11, 0.16), torso_m, cname)
    blob("shoulders", J["spine"], (0, 0.01, 0.41), (0.23, 0.10, 0.06), torso_m, cname)
    # gonna della tunica e cintura
    limb("skirt", J["pelvis"], 0.32, 0.168, 0.225, LEATHER if npc else torso_m, cname, z0=0.08, sy=0.75, segs=24,
         caps=False)
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=False, segments=24, radius1=0.172, radius2=0.172, depth=0.05)
    for v in bm.verts:
        v.co.y *= 0.72
        v.co.z += 0.06
    finish(new_mesh_obj("belt", bm), J["pelvis"], BELT, cname)
    box("buckle", J["pelvis"], (0, -0.128, 0.06), (0.05, 0.015, 0.04), BRASS, cname, 0.004)
    # collo e testa
    limb("neckm", J["neck"], 0.08, 0.055, 0.06, SKIN, cname, z0=0.08)
    blob("skull", J["head"], (0, 0, 0.12), (0.095, 0.105, 0.12), SKIN, cname)
    blob("nose", J["head"], (0, -0.1, 0.105), (0.018, 0.025, 0.03), SKIN, cname, 10)
    for sx in (-1, 1):
        blob("eye", J["head"], (0.035 * sx, -0.088, 0.135), (0.014, 0.01, 0.009), EYE, cname, 8)
        blob("brow", J["head"], (0.035 * sx, -0.09, 0.155), (0.03, 0.012, 0.009), HAIR, cname, 8)
    if npc:   # cappuccio verde
        blob("hood", J["head"], (0, 0.015, 0.135), (0.118, 0.125, 0.14), GREEN, cname)
        blob("hoodtip", J["head"], (0, 0.07, 0.2), (0.07, 0.08, 0.08), GREEN, cname)
    else:
        blob("hairm", J["head"], (0, 0.02, 0.15), (0.1, 0.105, 0.105), HAIR, cname)
        blob("beard", J["head"], (0, -0.07, 0.055), (0.072, 0.05, 0.06), HAIR, cname)
        blob("moust", J["head"], (0, -0.098, 0.085), (0.04, 0.012, 0.012), HAIR, cname, 10)
    for side, sx in (("R", -1), ("L", 1)):
        limb("uarm" + side, J["sh" + side], 0.29, 0.066, 0.052, torso_m, cname)
        limb("farm" + side, J["el" + side], 0.24, 0.046, 0.037, torso_m, cname)
        blob("hand" + side, J["ha" + side], (0, -0.01, -0.04), (0.038, 0.045, 0.055), DLEATHER if npc else SKIN,
             cname, 12)
        limb("thigh" + side, J["hip" + side], 0.43, 0.08, 0.058, LEATHER if npc else WOOL, cname)
        limb("shin" + side, J["kn" + side], 0.4, 0.056, 0.045, LEATHER if npc else WOOL, cname)
        boot = DLEATHER
        limb("cuff" + side, J["kn" + side], 0.14, 0.05, 0.052, boot, cname, z0=-0.27)
        box("foot" + side, J["an" + side], (0, -0.04, -0.045), (0.085, 0.2, 0.075), boot, cname, 0.025)
    if npc:   # mantello verde e corpetto di cuoio
        cloak_shape("ncloak", GREEN, cname)
        blob("vest", J["spine"], (0, -0.005, 0.28), (0.198, 0.128, 0.2), LEATHER, cname)


def build_folk(cname, woman):
    """Gente del paese: locandiere (camicia, pancia, grembiule, calvo con barba) e cameriera (corpetto, gonna lunga)."""
    shirt = mat("shirt", srgb(150, 138, 112), 0.95, bump=(90, 0.3))
    apron = mat("apron", srgb(176, 168, 150), 0.95, bump=(70, 0.25))
    skirt = mat("skirt", srgb(92, 40, 38), 0.95, bump=(80, 0.25))
    trousers = mat("trousers", srgb(66, 52, 38), 0.95, bump=(100, 0.3))
    hair = mat("hair_red", srgb(104, 54, 28), 0.7) if woman else mat("hair_grey", srgb(92, 84, 76), 0.8)
    w = 0.86 if woman else 1.08
    blob("chest", J["spine"], (0, 0, 0.33), (0.185 * w, 0.12, 0.165), shirt, cname)
    blob("shoulders", J["spine"], (0, 0.01, 0.41), (0.225 * w, 0.095, 0.058), shirt, cname)
    if woman:
        blob("bodice", J["spine"], (0, -0.004, 0.2), (0.15, 0.118, 0.18), LEATHER, cname)
        blob("bust", J["spine"], (0, -0.06, 0.32), (0.135, 0.08, 0.075), shirt, cname)
        limb("skirt", J["pelvis"], 0.78, 0.145, 0.27, skirt, cname, z0=0.1, sy=0.8, segs=28, caps=False)
    else:
        blob("belly", J["spine"], (0, -0.045, 0.1), (0.2, 0.17, 0.19), shirt, cname)
        limb("skirt", J["pelvis"], 0.2, 0.18, 0.21, trousers, cname, z0=0.08, sy=0.8, segs=24, caps=False)
    y = -0.165 if woman else -0.16
    a = box("apron", J["pelvis"], (0, y, -0.22 if woman else -0.17), (0.22 if woman else 0.28, 0.05, 0.6 if woman else 0.42),
            apron, cname, 0.004)
    a.rotation_euler = (math.radians(-9 if woman else 0), 0, 0)
    if not woman:
        box("bib", J["spine"], (0, -0.19, 0.2), (0.2, 0.014, 0.3), apron, cname, 0.004).rotation_euler = (math.radians(-14), 0, 0)
    limb("neckm", J["neck"], 0.08, 0.045 if woman else 0.06, 0.055, SKIN, cname, z0=0.08)
    blob("skull", J["head"], (0, 0, 0.12), (0.09, 0.1, 0.118), SKIN, cname)
    blob("nose", J["head"], (0, -0.1, 0.105), (0.014 if woman else 0.022, 0.022, 0.026), SKIN, cname, 10)
    for sx in (-1, 1):
        blob("eye", J["head"], (0.035 * sx, -0.086, 0.135), (0.014, 0.01, 0.009), EYE, cname, 8)
        blob("brow", J["head"], (0.035 * sx, -0.088, 0.155), (0.028, 0.012, 0.007), hair, cname, 8)
    if woman:
        blob("hairm", J["head"], (0, 0.025, 0.15), (0.1, 0.105, 0.108), hair, cname)
        blob("bun", J["head"], (0, 0.12, 0.17), (0.055, 0.05, 0.055), hair, cname)
        for sx in (-1, 1):
            blob("lock", J["head"], (0.085 * sx, -0.03, 0.08), (0.02, 0.03, 0.07), hair, cname, 10)
    else:
        blob("hairm", J["head"], (0, 0.035, 0.1), (0.1, 0.085, 0.065), hair, cname)
        blob("beard", J["head"], (0, -0.065, 0.045), (0.078, 0.055, 0.065), hair, cname)
        blob("moust", J["head"], (0, -0.1, 0.083), (0.045, 0.014, 0.013), hair, cname, 10)
    for side in ("R", "L"):
        limb("uarm" + side, J["sh" + side], 0.29, 0.064 * w, 0.05 * w, shirt, cname)
        limb("farm" + side, J["el" + side], 0.24, 0.042 * w, 0.034 * w, SKIN, cname)
        blob("hand" + side, J["ha" + side], (0, -0.01, -0.04), (0.036, 0.042, 0.052), SKIN, cname, 12)
        limb("thigh" + side, J["hip" + side], 0.43, 0.08, 0.058, skirt if woman else trousers, cname)
        limb("shin" + side, J["kn" + side], 0.4, 0.05, 0.042, trousers, cname)
        box("foot" + side, J["an" + side], (0, -0.04, -0.045), (0.08, 0.19, 0.07), DLEATHER, cname, 0.025)


def cloak_shape(name, m, cname):
    bm = bmesh.new()
    rows = []
    for i in range(7):
        t = i / 6.0
        z = 0.46 - t * 0.98
        w = 0.21 + t * 0.12
        row = []
        for k in range(9):
            a = math.pi * (k / 8.0)
            row.append(bm.verts.new((-math.cos(a) * w, 0.07 + math.sin(a) * (0.11 + t * 0.06), z)))
        rows.append(row)
    for i in range(6):
        for k in range(8):
            bm.faces.new((rows[i][k], rows[i][k + 1], rows[i + 1][k + 1], rows[i + 1][k]))
    obj = finish(new_mesh_obj(name, bm), J["spine"], m, cname, sub=1)
    md = obj.modifiers.new("thick", "SOLIDIFY")
    md.thickness = 0.015
    return obj


# ---------------------------------------------------------------------------------------------- equipaggiamento
def build_items(set_name, leather=False):
    """Collezioni <pezzo>[_leather]: corazza, gambali, stivali, guanti, spallacci, elmo (+ scudo, arma)."""
    sfx = "_leather" if leather else ""
    shell = LEATHER if leather else MAIL
    plate = DLEATHER if leather else STEEL
    # corazza
    c = "chest" + sfx
    blob("c_chest", J["spine"], (0, 0.0, 0.33), (0.205, 0.135, 0.185), shell, c)
    blob("c_belly", J["spine"], (0, 0.0, 0.12), (0.18, 0.125, 0.17), shell, c)
    blob("c_should", J["spine"], (0, 0.01, 0.41), (0.24, 0.11, 0.07), shell, c)
    limb("c_skirt", J["pelvis"], 0.38 if not leather else 0.33, 0.185, 0.245, DLEATHER if leather else MAIL, c,
         z0=0.06, sy=0.78, segs=24, caps=False)
    for side in ("R", "L"):
        limb("c_uarm" + side, J["sh" + side], 0.25, 0.074, 0.06, shell, c)
    if leather:
        for k in range(3):     # cuciture orizzontali del cuoio
            bm = bmesh.new()
            bmesh.ops.create_cone(bm, cap_ends=False, segments=24, radius1=0.2, radius2=0.2, depth=0.012)
            for v in bm.verts:
                v.co.y *= 0.69
                v.co.z += 0.2 + k * 0.09
            finish(new_mesh_obj("c_seam", bm), J["spine"], DLEATHER, c)
    else:
        box("c_tabF", J["spine"], (0, -0.142, 0.1), (0.2, 0.012, 0.62), RED, c, 0.004)
        box("c_tabB", J["spine"], (0, 0.142, 0.1), (0.2, 0.012, 0.62), RED, c, 0.004)
        box("c_crossV", J["spine"], (0, -0.15, 0.2), (0.022, 0.006, 0.2), BRASS, c, 0.002)
        box("c_crossH", J["spine"], (0, -0.15, 0.25), (0.1, 0.006, 0.022), BRASS, c, 0.002)
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=False, segments=24, radius1=0.19, radius2=0.19, depth=0.05)
        for v in bm.verts:
            v.co.y *= 0.76
            v.co.z += 0.06
        finish(new_mesh_obj("c_belt", bm), J["pelvis"], BELT, c)
        cloak_shape("c_cloak", CLOAK, c)
    # gambali
    p = "pants" + sfx
    for side in ("R", "L"):
        limb("p_thigh" + side, J["hip" + side], 0.43, 0.088, 0.064, LEATHER if leather else DLEATHER, p)
        limb("p_shin" + side, J["kn" + side], 0.3, 0.062, 0.05, LEATHER if leather else DLEATHER, p)
        blob("p_knee" + side, J["kn" + side], (0, -0.04, 0.0), (0.06, 0.045, 0.065), plate, p, 14)
        if not leather:
            blob("p_kneew" + side, J["kn" + side], (0, -0.065, 0.0), (0.03, 0.02, 0.03), STEEL, p, 10)
    # stivali
    b = "boots" + sfx
    for side in ("R", "L"):
        limb("b_greave" + side, J["kn" + side], 0.3, 0.066, 0.058, plate if not leather else LEATHER, b, z0=-0.12)
        box("b_foot" + side, J["an" + side], (0, -0.045, -0.042), (0.1, 0.225, 0.088),
            plate if not leather else LEATHER, b, 0.03)
    # guanti
    g = "gloves" + sfx
    for side in ("R", "L"):
        limb("g_cuff" + side, J["el" + side], 0.14, 0.05, 0.06, plate, g, z0=-0.1)
        blob("g_hand" + side, J["ha" + side], (0, -0.01, -0.04), (0.045, 0.052, 0.062), plate, g, 12)
    # spallacci
    s = "pauldrons" + sfx
    for side, sx in (("R", -1), ("L", 1)):
        for k in range(3):
            blob("s_pl%d" % k + side, J["sh" + side], (0.012 * sx, 0, 0.03 - k * 0.045),
                 (0.095 - k * 0.006, 0.09 - k * 0.004, 0.06), plate, s, 16)
    # elmo
    if leather:
        h = "helmet_leather"
        blob("h_cap", J["head"], (0, 0.012, 0.16), (0.108, 0.115, 0.1), LEATHER, h)
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=False, segments=24, radius1=0.112, radius2=0.112, depth=0.025)
        for v in bm.verts:
            v.co.y = v.co.y * 1.03 + 0.012
            v.co.z += 0.12
        finish(new_mesh_obj("h_band", bm), J["head"], DLEATHER, h)
    else:
        h = "helmet"
        blob("h_dome", J["head"], (0, 0.01, 0.15), (0.115, 0.122, 0.12), STEEL, h)
        blob("h_spike", J["head"], (0, 0.01, 0.255), (0.025, 0.025, 0.04), STEEL, h, 10)
        box("h_nasal", J["head"], (0, -0.118, 0.12), (0.022, 0.012, 0.07), STEEL, h, 0.004)
        limb("h_aventail", J["head"], 0.1, 0.11, 0.14, MAIL, h, z0=0.1, sy=0.9, off=(0, 0.035))
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=False, segments=24, radius1=0.122, radius2=0.122, depth=0.025)
        for v in bm.verts:
            v.co.y = v.co.y * 1.04 + 0.01
            v.co.z += 0.12
        finish(new_mesh_obj("h_rim", bm), J["head"], STEEL, h)
    if leather:
        return
    # scudo: a goccia rovesciata sul braccio sinistro
    sh = "shield"
    pts = []
    for i in range(13):
        a = math.pi * i / 12
        pts.append((0.2 * math.cos(a), 0.06 + 0.05 * math.sin(a)))
    pts = [(0.2, 0.06)] + [(0.2 * (1 - t) ** 1.4, 0.06 - 0.46 * t) for t in (0.25, 0.5, 0.75, 1.0)]
    pts += [(-0.2 * (1 - t) ** 1.4, 0.06 - 0.46 * t) for t in (0.75, 0.5, 0.25)] + [(-0.2, 0.06)]
    pts += [(0.2 * math.cos(math.pi * (1 - i / 10)), 0.06 + 0.06 * math.sin(math.pi * i / 10)) for i in range(1, 10)]
    holder = empty("shield_holder", J["elL"], (0.09, -0.07, -0.13))
    holder.rotation_euler = (0, 0, math.radians(-15))
    face = slab("sh_face", holder, [(u, v + 0.18) for u, v in pts], 0.03, STEEL, sh)
    face.rotation_euler = (0, 0, math.radians(40))
    rim = slab("sh_boss", holder, [(0.04 * math.cos(a * math.pi / 6), 0.04 * math.sin(a * math.pi / 6) + 0.1)
                                   for a in range(12)], 0.05, STEEL, sh)
    rim.rotation_euler = (0, 0, math.radians(40))
    rim.location = (0.012, -0.012, 0)
    # spada nella mano destra
    w = "weapon"
    grip = empty("sword_grip", J["haR"], (0, -0.01, -0.045))
    grip.rotation_euler = (math.radians(150), math.radians(-25), 0)
    # lungo +Z del pugno: lama
    blade = [(-0.022, 0.06), (0.022, 0.06), (0.018, 0.68), (0.0, 0.76), (-0.018, 0.68)]
    slab("sw_blade", grip, blade, 0.008, STEEL, w, bevel=0.003)
    box("sw_guard", grip, (0, 0, 0.055), (0.16, 0.025, 0.02), STEEL, w, 0.005)
    limb("sw_grip", grip, 0.11, 0.014, 0.014, BELT, w, z0=0.045, segs=10)
    blob("sw_pommel", grip, (0, 0, -0.075), (0.022, 0.022, 0.022), STEEL, w, 10)
    # attrezzi delle pose di lavoro (stesso strato dell'arma): ascia e piccone, manico lungo +Z
    limb("ax_handle", grip, 0.62, 0.016, 0.014, WOOD, w, z0=0.5, segs=10, caps=False)
    slab("ax_head", grip, [(-0.02, 0.4), (0.02, 0.4), (0.13, 0.36), (0.14, 0.5), (0.02, 0.47), (-0.02, 0.47)],
         0.018, STEEL, w, bevel=0.003)
    limb("pk_handle", grip, 0.66, 0.016, 0.014, WOOD, w, z0=0.54, segs=10, caps=False)
    slab("pk_head", grip, [(-0.2, 0.46), (-0.02, 0.5), (0.02, 0.5), (0.2, 0.46), (0.02, 0.535), (-0.02, 0.535)],
         0.022, STEEL, w, bevel=0.003)

    # altre armi da mischia: uno strato per tipo (weapon_axe, ...), stesso pugno della spada
    w = "weapon_axe"
    limb("wa_handle", grip, 0.62, 0.016, 0.014, WOOD, w, z0=0.5, segs=10, caps=False)
    slab("wa_head", grip, [(-0.02, 0.36), (0.03, 0.36), (0.16, 0.26), (0.2, 0.4), (0.17, 0.54), (0.03, 0.47),
                           (-0.02, 0.47)], 0.02, STEEL, w, bevel=0.004)
    slab("wa_spike", grip, [(-0.02, 0.38), (-0.1, 0.415), (-0.02, 0.45)], 0.018, STEEL, w, bevel=0.003)
    limb("wa_wrap", grip, 0.12, 0.018, 0.018, BELT, w, z0=0.05, segs=10)
    w = "weapon_mace"
    limb("wm_handle", grip, 0.52, 0.017, 0.015, WOOD, w, z0=0.42, segs=10, caps=False)
    blob("wm_head", grip, (0, 0, 0.47), (0.07, 0.07, 0.085), STEEL, w, 14)
    for k in range(6):                     # flange
        a = k * math.pi / 3
        box("wm_fl%d" % k, grip, (0.075 * math.cos(a), 0.075 * math.sin(a), 0.47), (0.045, 0.045, 0.11), STEEL, w, 0.006)
    blob("wm_pommel", grip, (0, 0, -0.1), (0.024, 0.024, 0.024), STEEL, w, 10)
    w = "weapon_dagger"
    slab("wd_blade", grip, [(-0.02, 0.05), (0.02, 0.05), (0.015, 0.26), (0.0, 0.34), (-0.015, 0.26)], 0.008, STEEL, w,
         bevel=0.003)
    box("wd_guard", grip, (0, 0, 0.045), (0.09, 0.022, 0.016), STEEL, w, 0.004)
    limb("wd_grip", grip, 0.1, 0.014, 0.014, BELT, w, z0=0.04, segs=10)
    # lancia: pugno proprio (a riposo sta dritta, nell'affondo prosegue il braccio)
    w = "weapon_spear"
    sp = empty("spear_grip", J["haR"], (0, -0.01, -0.045))
    limb("wl_shaft", sp, 1.55, 0.016, 0.014, WOOD, w, z0=0.85, segs=10, caps=False)
    slab("wl_head", sp, [(-0.012, 0.84), (0.012, 0.84), (0.042, 0.93), (0.0, 1.12), (-0.042, 0.93)], 0.014, STEEL, w,
         bevel=0.004)
    limb("wl_collar", sp, 0.05, 0.022, 0.02, STEEL, w, z0=0.86, segs=10)


# ---------------------------------------------------------------------------------------------- pose
def R(x=0, y=0, z=0):
    return (math.radians(x), math.radians(y), math.radians(z))


def tools(f):
    """Spada nelle pose 0-4 e 11-12, ascia nel taglio (5-6), piccone nello scavo (7-8), niente nel lavoro a mano."""
    show = "sw_" if f <= 4 or f >= 11 else "ax_" if f <= 6 else "pk_" if f <= 8 else "--"
    for o in COLL["weapon"].objects:
        pfx = o.name[:3]
        if pfx in ("sw_", "ax_", "pk_"):
            o.hide_render = pfx != show


def pose(f):
    """f: 0 fermo, 1-2 passo, 3 carica, 4 fendente, 5-6 taglio, 7-8 scavo, 9-10 lavoro a mano,
    11-12 passo intermedio (la gamba dietro passa sotto il corpo: ciclo 1, 11, 2, 12)."""
    tools(f)
    for name, j in J.items():
        if name not in ("root", "sword_grip", "spear_grip", "shield_holder") and not name.startswith("mob_"):
            j.rotation_euler = (0, 0, 0)
    J["sword_grip"].rotation_euler = R(150, -25, 0)
    J["spear_grip"].rotation_euler = R(178, 0, 0) if f in (3, 4) else R(14, 0, 0)
    J["pelvis"].location = (0, 0, 0.95)
    J["shR"].rotation_euler = R(0, 6, 0)
    J["shL"].rotation_euler = R(0, -6, 0)
    J["elR"].rotation_euler = R(-12)
    J["elL"].rotation_euler = R(-12)
    if f in (1, 2):
        s = 1 if f == 1 else -1
        J["pelvis"].location = (0, 0, 0.93)
        J["hipL"].rotation_euler = R(-24 * s)
        J["hipR"].rotation_euler = R(24 * s)
        J["knL"].rotation_euler = R(10 if s > 0 else 34)
        J["knR"].rotation_euler = R(34 if s > 0 else 10)
        J["anL"].rotation_euler = R(8 if s > 0 else -10)
        J["anR"].rotation_euler = R(-10 if s > 0 else 8)
        J["shR"].rotation_euler = R(-22 * s, 6, 0)
        J["shL"].rotation_euler = R(22 * s, -6, 0)
        J["elR"].rotation_euler = R(-20)
        J["elL"].rotation_euler = R(-20)
        J["spine"].rotation_euler = R(0, 0, 4 * s)
    elif f in (11, 12):   # 11: la destra passa avanti (dopo il passo 1), 12: la sinistra (dopo il passo 2)
        sw, st_ = ("R", "L") if f == 11 else ("L", "R")
        J["pelvis"].location = (0, 0, 0.955)
        J["hip" + sw].rotation_euler = R(-6)
        J["kn" + sw].rotation_euler = R(48)
        J["an" + sw].rotation_euler = R(-14)
        J["hip" + st_].rotation_euler = R(5)
        J["kn" + st_].rotation_euler = R(4)
        J["an" + st_].rotation_euler = R(-2)
        s = 1 if f == 11 else -1
        J["shR"].rotation_euler = R(-6 * s, 6, 0)
        J["shL"].rotation_euler = R(6 * s, -6, 0)
        J["elR"].rotation_euler = R(-18)
        J["elL"].rotation_euler = R(-18)
    elif f == 3:      # carica: spada alzata sopra la spalla destra, scudo avanti
        J["spine"].rotation_euler = R(4, 0, 14)
        J["shR"].rotation_euler = R(-150, -35, 0)
        J["elR"].rotation_euler = R(-55, 0, 0)
        J["sword_grip"].rotation_euler = R(120, 0, 0)
        J["shL"].rotation_euler = R(-40, -10, 0)
        J["elL"].rotation_euler = R(-50)
        J["hipR"].rotation_euler = R(14)
        J["hipL"].rotation_euler = R(-14)
        J["knR"].rotation_euler = R(16)
        J["knL"].rotation_euler = R(8)
    elif f == 4:      # fendente: braccio avanti e in basso, busto girato
        J["pelvis"].location = (0, 0, 0.92)
        J["spine"].rotation_euler = R(-12, 0, -18)
        J["shR"].rotation_euler = R(-70, 0, 50)
        J["elR"].rotation_euler = R(-10)
        J["sword_grip"].rotation_euler = R(175, 0, 0)       # la lama prosegue il braccio: fendente di traverso
        J["shL"].rotation_euler = R(-20, -8, 0)
        J["elL"].rotation_euler = R(-40)
        J["hipR"].rotation_euler = R(-28)
        J["hipL"].rotation_euler = R(20)
        J["knR"].rotation_euler = R(30)
        J["knL"].rotation_euler = R(20)
        J["anR"].rotation_euler = R(-6)
    elif f == 5:      # taglio, carica: ascia indietro sopra la spalla destra
        J["spine"].rotation_euler = R(0, 0, 25)
        J["shR"].rotation_euler = R(-115, -50, 0)
        J["elR"].rotation_euler = R(-75)
        J["sword_grip"].rotation_euler = R(150, 0, 0)
        J["shL"].rotation_euler = R(-45, -6, 0)
        J["elL"].rotation_euler = R(-55)
        J["hipR"].rotation_euler = R(12)
        J["hipL"].rotation_euler = R(-12)
        J["knL"].rotation_euler = R(12)
    elif f == 6:      # taglio, colpo: l'ascia arriva di traverso davanti, all'altezza del petto
        J["spine"].rotation_euler = R(10, 0, -25)
        J["shR"].rotation_euler = R(-80, 0, 45)
        J["elR"].rotation_euler = R(-5)
        J["sword_grip"].rotation_euler = R(178, 0, 0)
        J["shL"].rotation_euler = R(-25, -6, 0)
        J["elL"].rotation_euler = R(-40)
        J["hipR"].rotation_euler = R(-15)
        J["hipL"].rotation_euler = R(15)
        J["knR"].rotation_euler = R(18)
        J["knL"].rotation_euler = R(18)
    elif f == 7:      # scavo, carica: piccone alzato sopra la testa
        J["spine"].rotation_euler = R(-8, 0, 0)
        J["shR"].rotation_euler = R(-168, -12, 0)
        J["elR"].rotation_euler = R(-45)
        J["sword_grip"].rotation_euler = R(140, 0, 0)
        J["shL"].rotation_euler = R(-150, 18, 0)
        J["elL"].rotation_euler = R(-50)
    elif f == 8:      # scavo, colpo: busto piegato, piccone a terra davanti
        J["pelvis"].location = (0, 0, 0.9)
        J["spine"].rotation_euler = R(32, 0, 0)
        J["shR"].rotation_euler = R(-62, 0, 12)
        J["elR"].rotation_euler = R(-10)
        J["sword_grip"].rotation_euler = R(178, 0, 0)
        J["shL"].rotation_euler = R(-55, 0, -12)
        J["elL"].rotation_euler = R(-20)
        for sd in ("R", "L"):
            J["hip" + sd].rotation_euler = R(-22)
            J["kn" + sd].rotation_euler = R(30)
    elif f in (9, 10):   # lavoro a mano: chino, le mani lavorano davanti
        b_ = f == 10
        J["pelvis"].location = (0, 0, 0.86)
        J["spine"].rotation_euler = R(38, 0, 0)
        for sd in ("R", "L"):
            J["hip" + sd].rotation_euler = R(-40)
            J["kn" + sd].rotation_euler = R(55)
            J["an" + sd].rotation_euler = R(-12)
        J["shR"].rotation_euler = R(-45 if b_ else -62, 0, 10 if b_ else 0)
        J["shL"].rotation_euler = R(-75 if b_ else -58, 0, -10 if b_ else 0)
        J["elR"].rotation_euler = R(-50 if b_ else -30)
        J["elL"].rotation_euler = R(-25 if b_ else -45)
    elif f == 13:     # affondo, carica: lancia indietro al fianco, punta avanti
        J["spine"].rotation_euler = R(0, 0, 22)
        J["shR"].rotation_euler = R(38, 12, 0)
        J["elR"].rotation_euler = R(-100)
        J["spear_grip"].rotation_euler = J["sword_grip"].rotation_euler = R(152, 0, 0)
        J["shL"].rotation_euler = R(-45, -10, 0)
        J["elL"].rotation_euler = R(-50)
        J["hipR"].rotation_euler = R(16)
        J["hipL"].rotation_euler = R(-14)
        J["knR"].rotation_euler = R(18)
        J["knL"].rotation_euler = R(10)
    elif f == 14:     # affondo, colpo: braccio teso avanti, passo lungo
        J["pelvis"].location = (0, 0, 0.9)
        J["spine"].rotation_euler = R(12, 0, -20)
        J["shR"].rotation_euler = R(-68, 0, 18)
        J["elR"].rotation_euler = R(-30)
        J["spear_grip"].rotation_euler = J["sword_grip"].rotation_euler = R(178, 0, 0)
        J["shL"].rotation_euler = R(20, -10, 0)
        J["elL"].rotation_euler = R(-35)
        J["hipL"].rotation_euler = R(-32)
        J["knL"].rotation_euler = R(32)
        J["hipR"].rotation_euler = R(26)
        J["knR"].rotation_euler = R(8)
    bpy.context.view_layer.update()


DIR_ROT = {0: 180, 1: 0, 2: 90, 3: -90}     # su (schiena), giu' (fronte), destra, sinistra

# ---------------------------------------------------------------------------------------------- camera e luci
cam_data = bpy.data.cameras.new("cam")
cam_data.type = "ORTHO"
cam_data.sensor_fit = "VERTICAL"        # ortho_scale = altezza anche nei riquadri piu' larghi che alti
cam_data.ortho_scale = SCREEN_H
cam = bpy.data.objects.new("cam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
d = Vector((0, math.cos(PITCH), -math.sin(PITCH)))      # direzione di vista
up = Vector((0, math.sin(PITCH), math.cos(PITCH)))
below = (FOOT_PX - RH / 2) / RH * SCREEN_H              # metri dal centro dell'inquadratura ai piedi
target = up * below
cam.location = target - d * 20
cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()


def set_camera(screen_h):
    """Inquadratura: screen_h metri in altezza, i piedi sempre alla stessa riga."""
    cam_data.ortho_scale = screen_h
    t = up * ((FOOT_PX - RH / 2) / RH * screen_h)
    cam.location = t - d * 20


def light(name, kind, rot, energy, color=(1, 1, 1), size=None):
    ld = bpy.data.lights.new(name, kind)
    ld.energy = energy
    ld.color = color
    if size is not None and hasattr(ld, "angle"):
        ld.angle = size
    lo = bpy.data.objects.new(name, ld)
    scene.collection.objects.link(lo)
    lo.rotation_euler = R(*rot)
    return lo


# luce principale dall'alto a sinistra davanti, riempimento freddo, controluce caldo per staccare la sagoma
light("key", "SUN", (42, 0, -38), 2.6, (1.0, 0.93, 0.84), math.radians(8))
light("fill", "SUN", (70, 0, 65), 0.35, (0.7, 0.78, 1.0), math.radians(20))
light("rim", "SUN", (-50, 0, 165), 2.4, (1.0, 0.8, 0.55), math.radians(6))

# ---------------------------------------------------------------------------------------------- AOV e uscita
vl = bpy.context.view_layer
aov = vl.aovs.add()
aov.name = "metal"
aov.type = "VALUE"
scene.use_nodes = True
scene.render.use_compositing = True
nt = scene.node_tree
for n in list(nt.nodes):
    nt.nodes.remove(n)
rl = nt.nodes.new("CompositorNodeRLayers")
comp = nt.nodes.new("CompositorNodeComposite")
nt.links.new(rl.outputs["Image"], comp.inputs["Image"])
fo = nt.nodes.new("CompositorNodeOutputFile")
fo.format.file_format = "PNG"
fo.format.color_mode = "RGBA"
fo.file_slots.clear()
fo.file_slots.new("img")
fo.file_slots.new("metal")
fo.file_slots["metal"].use_node_format = False
fo.file_slots["metal"].format.file_format = "PNG"
fo.file_slots["metal"].format.color_mode = "BW"
nt.links.new(rl.outputs["Image"], fo.inputs["img"])
nt.links.new(rl.outputs["metal"], fo.inputs["metal"])


# ---------------------------------------------------------------------------------------------- mob
# Quadrupedi (lupo, orso) da un costruttore con proporzioni diverse; il ragno a parte. Ogni mob ha la propria
# radice ("<nome>_root") nella propria collezione, guarda verso -Y come l'uomo. Pose: 0 fermo, 1-2 passo,
# 3 carica (si raccoglie o si impenna), 4 attacco (morso o zampata, fauci aperte).
FUR_W = mat("fur_wolf", srgb(84, 80, 74), 0.95, bump=(70, 0.6))
FUR_WB = mat("fur_wolf_b", srgb(128, 120, 106), 0.95, bump=(70, 0.6))
FUR_R = mat("fur_rabbit", srgb(122, 98, 72), 0.95, bump=(140, 0.5))
FUR_RB = mat("fur_rabbit_b", srgb(196, 184, 164), 0.95, bump=(140, 0.5))
DARKEYE = mat("eye_dark", srgb(14, 10, 8), 0.2)
FUR_B = mat("fur_bear", srgb(70, 46, 28), 0.95, bump=(55, 0.7))
FUR_BB = mat("fur_bear_b", srgb(46, 30, 18), 0.95, bump=(55, 0.7))
NOSE = mat("nose", srgb(16, 12, 12), 0.3)
TEETH = mat("teeth", srgb(220, 210, 180), 0.4)
MOUTH = mat("mouth", srgb(90, 20, 22), 0.5)
CHIT = mat("chitin", srgb(30, 26, 28), 0.35, bump=(40, 0.3))
CHIT_R = mat("chitin_red", srgb(120, 22, 18), 0.4)
REDEYE = bpy.data.materials.new("redeye")
REDEYE.use_nodes = True
_bs = REDEYE.node_tree.nodes["Principled BSDF"]
_bs.inputs["Base Color"].default_value = (1, 0.05, 0.02, 1)
_bs.inputs["Emission Color"].default_value = (1, 0.08, 0.02, 1)
_bs.inputs["Emission Strength"].default_value = 6.0
_aov = REDEYE.node_tree.nodes.new("ShaderNodeOutputAOV")
_aov.aov_name = "metal"
_aov.inputs["Value"].default_value = 0.0

MOB = {
    # altezza al garrese, lunghezza del tronco, spessore, zampe, testa, muso, coda; inquadratura in metri
    "mob_lupo": dict(h=0.62, L=0.62, W=0.15, H=0.17, leg=0.15, legr=0.04, head=0.1, snout=0.17, ear="point",
                     tail=0.36, fur=FUR_W, fur2=FUR_WB, screen=2.0),
    "mob_orso": dict(h=0.78, L=0.85, W=0.3, H=0.32, leg=0.2, legr=0.07, head=0.16, snout=0.12, ear="round",
                     tail=0.06, fur=FUR_B, fur2=FUR_BB, screen=2.7),
    # il coniglio: "poco piu' grande di un piede"; stessa inquadratura del lupo, quindi resta piccolo
    "mob_coniglio": dict(h=0.18, L=0.24, W=0.09, H=0.1, leg=0.06, legr=0.024, head=0.068, snout=0.03, ear="rabbit",
                         tail=0.0, fur=FUR_R, fur2=FUR_RB, screen=2.0, eye="dark", fangs=False),
}


def quad(name, P):
    c = name
    pre = name + "_"
    root_ = empty(pre + "root")
    body = empty(pre + "body", root_, (0, 0, P["h"]))
    L, W, H = P["L"], P["W"], P["H"]
    blob(pre + "chest", body, (0, -L * 0.28, 0.0), (W * 1.05, L * 0.36, H * 1.05), P["fur"], c)
    hk = 1.35 if name == "mob_coniglio" else 1.0     # il coniglio ha le cosce grosse
    blob(pre + "hips", body, (0, L * 0.3, 0.02 * hk), (W * 0.92 * hk, L * 0.32 * hk, H * 0.9 * hk), P["fur"], c)
    blob(pre + "belly", body, (0, 0, -H * 0.25), (W * 0.85, L * 0.42, H * 0.7), P["fur2"], c)
    if name == "mob_orso":
        blob(pre + "hump", body, (0, -L * 0.25, H * 0.55), (W * 0.8, L * 0.25, H * 0.5), P["fur"], c)
    neck_ = empty(pre + "neck", body, (0, -L * 0.55, H * 0.35))
    blob(pre + "neckm", neck_, (0, -0.02, 0.0), (W * 0.62, P["head"] * 1.2, P["head"] * 1.1), P["fur"], c)
    head_ = empty(pre + "head", neck_, (0, -P["head"] * 1.1, P["head"] * 0.5))
    hd = P["head"]
    blob(pre + "skull", head_, (0, 0, 0), (hd * 0.95, hd * 1.05, hd * 0.9), P["fur"], c)
    sn = P["snout"]
    limb(pre + "snout", head_, sn, hd * 0.5, hd * 0.3, P["fur2"], c, z0=0, segs=14)
    sno = bpy.data.objects[pre + "snout"]
    sno.rotation_euler = (math.radians(90), 0, 0)
    sno.location = (0, -hd * 0.6, -hd * 0.15)
    for nm in (pre + "snout_a", pre + "snout_b"):
        o = bpy.data.objects[nm]
        o.parent = sno
        o.matrix_parent_inverse.identity()
    blob(pre + "nose", head_, (0, -hd * 0.6 - sn - hd * 0.1, -hd * 0.1), (hd * 0.18, hd * 0.14, hd * 0.14), NOSE, c, 10)
    jaw_ = empty(pre + "jaw", head_, (0, -hd * 0.4, -hd * 0.4))
    box(pre + "jawm", jaw_, (0, -sn * 0.55, -hd * 0.05), (hd * 0.6, sn * 1.0, hd * 0.18), P["fur2"], c, 0.02)
    box(pre + "mouth", jaw_, (0, -sn * 0.5, hd * 0.03), (hd * 0.4, sn * 0.8, hd * 0.05), MOUTH, c, 0.0)
    for sx in (-1, 1):
        if P.get("fangs", True):
            box(pre + "fang", jaw_, (sx * hd * 0.2, -sn * 0.95, hd * 0.1), (hd * 0.06, hd * 0.06, hd * 0.16), TEETH, c, 0.0)
        if P.get("eye") == "dark":     # occhi grandi ai lati, da preda
            blob(pre + "eye", head_, (sx * hd * 0.7, -hd * 0.35, hd * 0.3), (hd * 0.14, hd * 0.16, hd * 0.16), DARKEYE, c, 8)
        else:
            blob(pre + "eye", head_, (sx * hd * 0.45, -hd * 0.75, hd * 0.3), (hd * 0.1, hd * 0.06, hd * 0.07), REDEYE, c, 8)
        if P["ear"] == "rabbit":       # orecchie lunghe e dritte, appena aperte all'indietro
            blob(pre + "ear", head_, (sx * hd * 0.4, hd * 0.45, hd * 2.0), (hd * 0.22, hd * 0.24, hd * 1.4), P["fur"], c)
            blob(pre + "earin", head_, (sx * hd * 0.4, hd * 0.3, hd * 2.0), (hd * 0.13, hd * 0.12, hd * 1.15), P["fur2"], c)
        elif P["ear"] == "point":
            bm = bmesh.new()
            bmesh.ops.create_cone(bm, cap_ends=True, segments=4, radius1=hd * 0.32, radius2=0.0, depth=hd * 0.75)
            for v in bm.verts:
                v.co = Vector((v.co.x + sx * hd * 0.55, v.co.y * 0.5 + hd * 0.15, v.co.z + hd * 0.95))
            finish(new_mesh_obj(pre + "ear", bm), head_, P["fur"], c, smooth=False)
        else:
            blob(pre + "ear", head_, (sx * hd * 0.7, hd * 0.2, hd * 0.75), (hd * 0.25, hd * 0.12, hd * 0.25), P["fur"], c)
    for side, sx in (("R", -1), ("L", 1)):
        for end, y0 in (("f", -L * 0.42), ("b", L * 0.42)):
            j = empty(pre + "leg" + end + side, body, (sx * W * 0.62, y0, -H * 0.2))
            up_len = (P["h"] - H * 0.2) * 0.5
            limb(pre + "u" + end + side, j, up_len, P["legr"] * (1.5 if end == "b" else 1.25), P["legr"], P["fur"], c)
            k = empty(pre + "knee" + end + side, j, (0, 0, -up_len))
            limb(pre + "l" + end + side, k, up_len - P["legr"], P["legr"], P["legr"] * 0.85, P["fur"], c)
            blob(pre + "paw" + end + side, k, (0, -P["legr"] * 0.6, -(up_len - P["legr"])),
                 (P["legr"] * 1.3, P["legr"] * 1.8, P["legr"] * 0.9), P["fur2"], c, 12)
    tl = empty(pre + "tail", body, (0, L * 0.6, H * 0.4))
    if P["tail"] > 0.1:
        limb(pre + "tailm", tl, P["tail"], 0.065, 0.04, P["fur"], c)
        tl.rotation_euler = R(80)
    elif name == "mob_coniglio":   # batuffolo bianco
        blob(pre + "tailm", tl, (0, 0.01, 0.0), (0.035, 0.035, 0.035), P["fur2"], c)
    else:
        blob(pre + "tailm", tl, (0, 0, 0), (0.05, 0.05, 0.05), P["fur"], c)
    return root_


def spider(name):
    c = name
    pre = name + "_"
    root_ = empty(pre + "root")
    body = empty(pre + "body", root_, (0, 0, 0.34))
    blob(pre + "abd", body, (0, 0.3, 0.1), (0.26, 0.32, 0.24), CHIT, c)
    blob(pre + "mark", body, (0, 0.3, 0.28), (0.1, 0.16, 0.08), CHIT_R, c, 12)
    blob(pre + "ceph", body, (0, -0.08, 0.0), (0.16, 0.18, 0.12), CHIT, c)
    head_ = empty(pre + "head", body, (0, -0.24, 0.02))
    for sx in (-1, 1):
        for k in range(2):
            blob(pre + "eye", head_, (sx * (0.03 + k * 0.045), -0.02, 0.06 + k * 0.02), (0.018, 0.012, 0.018),
                 REDEYE, c, 8)
        fg = empty(pre + "fang" + ("L" if sx > 0 else "R"), head_, (sx * 0.04, -0.03, -0.03))
        limb(pre + "fangm", fg, 0.1, 0.022, 0.006, CHIT_R, c, segs=8)
        fg.rotation_euler = R(-25)
    for side, sx in (("R", -1), ("L", 1)):
        for i in range(4):
            a = math.radians(-50 + i * 33)                # dall'avanti all'indietro
            j = empty(pre + "leg%d%s" % (i, side), body, (sx * 0.12, -0.1 + i * 0.05, 0.02))
            j.rotation_euler = (0, 0, sx * a if sx > 0 else math.pi + sx * a)
            # coscia orizzontale verso l'esterno (+X locale), poi tibia che scende
            th = empty(pre + "th%d%s" % (i, side), j)
            limb(pre + "thm%d%s" % (i, side), th, 0.3, 0.03, 0.024, CHIT, c, segs=10)
            th.rotation_euler = (0, math.radians(-120), 0)
            kn = empty(pre + "kn%d%s" % (i, side), th, (0, 0, -0.3))
            limb(pre + "tim%d%s" % (i, side), kn, 0.5, 0.024, 0.01, CHIT, c, segs=10)
            kn.rotation_euler = (0, math.radians(100), 0)
    return root_


def mob_pose(name, f):
    pre = name + "_"
    for k, j in J.items():
        if k.startswith(pre) and k != pre + "root":
            if k.startswith(pre + "leg") and name == "mob_ragno":
                continue
            if k.startswith(pre + "th") or k.startswith(pre + "kn") or k.startswith(pre + "fang") or k == pre + "tail":
                continue
            j.rotation_euler = (0, 0, 0)
    if name == "mob_ragno":
        body = J[pre + "body"]
        body.location = (0, 0, 0.34)
        body.rotation_euler = (0, 0, 0)
        for side in ("R", "L"):
            for i in range(4):
                th, kn = J[pre + "th%d%s" % (i, side)], J[pre + "kn%d%s" % (i, side)]
                lift = 0
                if f in (1, 2):
                    lift = 14 if (i + (side == "L") + f) % 2 else -6
                th.rotation_euler = (0, math.radians(-120 - lift), 0)
                kn.rotation_euler = (0, math.radians(100 + lift * 0.5), 0)
        for fg in ("L", "R"):
            J[pre + "fang" + fg].rotation_euler = R(-25)
        if f == 3:            # si impenna: zampe anteriori alzate, zanne aperte
            body.rotation_euler = R(-22)
            body.location = (0, 0.05, 0.42)
            for side in ("R", "L"):
                for i in (0, 1):
                    J[pre + "th%d%s" % (i, side)].rotation_euler = (0, math.radians(-160 + i * 15), 0)
                    J[pre + "kn%d%s" % (i, side)].rotation_euler = (0, math.radians(70), 0)
            J[pre + "fangL"].rotation_euler = R(-10, 0, -25)
            J[pre + "fangR"].rotation_euler = R(-10, 0, 25)
        elif f == 4:          # scatta in avanti: corpo basso, zanne chiuse sul bersaglio
            body.rotation_euler = R(14)
            body.location = (0, -0.12, 0.28)
            for side in ("R", "L"):
                for i in (0, 1):
                    J[pre + "th%d%s" % (i, side)].rotation_euler = (0, math.radians(-110), 0)
                    J[pre + "kn%d%s" % (i, side)].rotation_euler = (0, math.radians(60), 0)
            J[pre + "fangL"].rotation_euler = R(-50, 0, 20)
            J[pre + "fangR"].rotation_euler = R(-50, 0, -20)
        bpy.context.view_layer.update()
        return
    P = MOB[name]
    body = J[pre + "body"]
    body.location = (0, 0, P["h"])
    tail = J[pre + "tail"]
    tail.rotation_euler = R(80) if P["tail"] > 0.1 else (0, 0, 0)
    if f in (1, 2):           # trotto: coppie diagonali
        s_ = 1 if f == 1 else -1
        for leg, sg in (("fR", 1), ("bL", 1), ("fL", -1), ("bR", -1)):
            J[pre + "leg" + leg].rotation_euler = R(-26 * s_ * sg)
            J[pre + "knee" + leg].rotation_euler = R(18 if leg[0] == "f" else -18) if s_ * sg < 0 else (0, 0, 0)
        body.location = (0, 0, P["h"] + 0.015)
        J[pre + "neck"].rotation_euler = R(4 * s_)
    elif f == 3:
        if name == "mob_orso":    # si alza sulle zampe posteriori
            body.rotation_euler = R(-48)
            body.location = (0, 0.25, P["h"] + 0.22)
            for leg in ("fR", "fL"):
                J[pre + "leg" + leg].rotation_euler = R(-70)
                J[pre + "knee" + leg].rotation_euler = R(-50)
            for leg in ("bR", "bL"):
                J[pre + "leg" + leg].rotation_euler = R(-48)
            J[pre + "neck"].rotation_euler = R(-30)
            J[pre + "jaw"].rotation_euler = R(25)
        else:                     # il lupo si raccoglie per saltare
            body.location = (0, 0.06, P["h"] - 0.12)
            body.rotation_euler = R(6)
            for leg in ("fR", "fL"):
                J[pre + "leg" + leg].rotation_euler = R(-20)
                J[pre + "knee" + leg].rotation_euler = R(60)
            for leg in ("bR", "bL"):
                J[pre + "leg" + leg].rotation_euler = R(-40)
                J[pre + "knee" + leg].rotation_euler = R(-70)
            J[pre + "neck"].rotation_euler = R(-18)
            J[pre + "jaw"].rotation_euler = R(12)
            tail.rotation_euler = R(65)
    elif f == 4:
        if name == "mob_orso":    # zampata verso il basso, fauci spalancate
            body.rotation_euler = R(8)
            body.location = (0, -0.12, P["h"] - 0.04)
            J["mob_orso_legfR"].rotation_euler = R(-80)
            J["mob_orso_legfL"].rotation_euler = R(-35)
            J["mob_orso_kneefR"].rotation_euler = R(-20)
            J[pre + "neck"].rotation_euler = R(18)
            J[pre + "jaw"].rotation_euler = R(38)
        else:                     # balzo e morso
            body.location = (0, -0.18, P["h"] + 0.1)
            body.rotation_euler = R(-12)
            for leg in ("fR", "fL"):
                J[pre + "leg" + leg].rotation_euler = R(-65)
                J[pre + "knee" + leg].rotation_euler = R(30)
            for leg in ("bR", "bL"):
                J[pre + "leg" + leg].rotation_euler = R(40)
            J[pre + "neck"].rotation_euler = R(10)
            J[pre + "jaw"].rotation_euler = R(40)
            tail.rotation_euler = R(105)
    bpy.context.view_layer.update()


# ---------------------------------------------------------------------------------------------- oggetti del mondo
# Una posa sola, vista di fronte: roccia, macerie, ceppo, albero secco, humus, sacco, pianta in 3 stadi,
# alberello, albero vecchio (stesso ordine di props.bmp, PR_* nel client).
import random as _rnd
BARK = mat("bark", srgb(62, 48, 36), 0.9, bump=(25, 0.8))
BARK_D = mat("bark_dead", srgb(70, 66, 60), 0.9, bump=(25, 0.8))
WOOD_IN = mat("wood_in", srgb(112, 86, 56), 0.8, bump=(60, 0.3))
LEAF = mat("leaf", srgb(46, 66, 34), 0.85, bump=(30, 0.9))
LEAF_L = mat("leaf_l", srgb(70, 92, 44), 0.85, bump=(30, 0.9))
LEAF_T = mat("leaf_t", srgb(40, 60, 30), 0.85, bump=(120, 1.0))
LEAF_TL = mat("leaf_tl", srgb(60, 82, 38), 0.85, bump=(120, 1.0))
ROCK = mat("rock", srgb(96, 92, 86), 0.85, bump=(4, 0.45))
SOIL = mat("soil", srgb(52, 38, 26), 0.95, bump=(40, 0.6))
SACKM = mat("sack", srgb(96, 78, 52), 0.95, bump=(110, 0.35))
FRUIT = mat("fruit", srgb(170, 30, 24), 0.4)
ROPE = mat("rope", srgb(96, 78, 50), 0.9)


def lumpy(name, parent, loc, scale, m, cname, sub=3, amount=0.25, seed=1, noise=1.6):
    """Ellissoide bitorzoluto (icosfera spostata da un rumore): rocce, chiome, terra."""
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    r = _rnd.Random(seed)
    ox, oy, oz = r.random() * 50, r.random() * 50, r.random() * 50
    from mathutils import noise as _n
    for v in bm.verts:
        k = 1.0 + amount * _n.noise(Vector((v.co.x * noise + ox, v.co.y * noise + oy, v.co.z * noise + oz)))
        v.co = Vector((v.co.x * k * scale[0] + loc[0], v.co.y * k * scale[1] + loc[1], v.co.z * k * scale[2] + loc[2]))
    return finish(new_mesh_obj(name, bm), parent, m, cname)


def branchy(name, parent, base, direction, length, r0, m, cname, depth, rnd, leaves=None):
    """Ramo a tronco di cono con rami figli; leaves: materiale di ciuffi in punta."""
    d = Vector(direction).normalized()
    end = Vector(base) + d * length
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=8, radius1=r0, radius2=r0 * 0.62, depth=length)
    q = Vector((0, 0, 1)).rotation_difference(d)
    for v in bm.verts:
        v.co = q @ Vector((v.co.x, v.co.y, v.co.z + length / 2)) + Vector(base)
    finish(new_mesh_obj(name, bm), parent, m, cname)
    if depth <= 0:
        if leaves:
            lumpy(name + "_lv", parent, tuple(end), (0.22, 0.22, 0.18), leaves, cname, 2, 0.4, rnd.randint(0, 999))
        return
    for k in range(2 if depth > 1 else 3):
        nd = d + Vector((rnd.uniform(-0.9, 0.9), rnd.uniform(-0.5, 0.5), rnd.uniform(0.0, 0.5)))
        branchy("%s%d" % (name, k), parent, tuple(end), nd, length * rnd.uniform(0.55, 0.75), r0 * 0.6, m, cname,
                depth - 1, rnd, leaves)


def build_props():
    P_ = {}

    def root_for(name):
        e = empty(name + "_root")
        P_[name] = e
        return e

    c = "prop_rock"; rt = root_for(c)
    lumpy("rk", rt, (0, 0, 0.2), (0.42, 0.32, 0.32), ROCK, c, 3, 0.38, 3, 1.1)
    lumpy("rk2", rt, (0.3, -0.1, 0.07), (0.16, 0.13, 0.11), ROCK, c, 2, 0.3, 4)
    c = "prop_rubble"; rt = root_for(c)
    r = _rnd.Random(5)
    for i in range(6):
        lumpy("rb%d" % i, rt, (r.uniform(-0.35, 0.35), r.uniform(-0.2, 0.2), 0.06), (0.14, 0.12, 0.09), ROCK, c, 2, 0.35, i)
    c = "prop_stump"; rt = root_for(c)
    limb("st", rt, 0.26, 0.2, 0.23, BARK, c, z0=0.26, caps=False, segs=18)
    bm = bmesh.new()
    bmesh.ops.create_circle(bm, cap_ends=True, segments=18, radius=0.195)
    for v in bm.verts:
        v.co.z = 0.262
    finish(new_mesh_obj("st_top", bm), rt, WOOD_IN, c)
    for k in range(4):
        a = k * math.pi / 2 + 0.4
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=8, radius1=0.07, radius2=0.01, depth=0.3)
        q = Vector((0, 0, 1)).rotation_difference(Vector((math.cos(a), math.sin(a), -0.35)))
        for v in bm.verts:
            v.co = q @ Vector((v.co.x, v.co.y, v.co.z + 0.15)) + Vector((math.cos(a) * 0.15, math.sin(a) * 0.15, 0.08))
        finish(new_mesh_obj("st_r%d" % k, bm), rt, BARK, c)
    c = "prop_deadtree"; rt = root_for(c)
    branchy("dt", rt, (0, 0, 0), (0, 0, 1), 1.0, 0.13, BARK_D, c, 3, _rnd.Random(7))
    c = "prop_humus"; rt = root_for(c)
    lumpy("hm", rt, (0, 0, 0.02), (0.42, 0.3, 0.09), SOIL, c, 3, 0.3, 8)
    c = "prop_sack"; rt = root_for(c)
    lumpy("sk", rt, (0, 0, 0.2), (0.22, 0.2, 0.21), SACKM, c, 3, 0.12, 9, 2.5)
    limb("sk_neck", rt, 0.1, 0.06, 0.08, SACKM, c, z0=0.47, caps=False, segs=12)
    limb("sk_tie", rt, 0.025, 0.07, 0.07, ROPE, c, z0=0.43, caps=False, segs=12)
    for st in range(3):
        c = "prop_plant%d" % st; rt = root_for(c)
        lumpy("pl_soil", rt, (0, 0, 0.0), (0.3, 0.22, 0.06), SOIL, c, 2, 0.3, 10 + st)
        rr = _rnd.Random(20 + st)
        n = 4 if st == 0 else 7 if st == 1 else 9
        for i in range(n):
            a = i * 2.4
            dist = 0.05 + 0.1 * st * rr.random()
            h = 0.08 + 0.12 * st
            lumpy("pl_lf%d" % i, rt, (math.cos(a) * dist, math.sin(a) * dist * 0.7, h * rr.uniform(0.6, 1.2)),
                  (0.05 + 0.03 * st, 0.04 + 0.02 * st, 0.06 + 0.04 * st), LEAF_L if i % 2 else LEAF, c, 2, 0.4, i)
        if st == 2:
            for i in range(6):
                a = i * 1.1
                blob("pl_fr%d" % i, rt, (math.cos(a) * 0.13, math.sin(a) * 0.08 - 0.05, 0.18 + 0.08 * (i % 3)),
                     (0.035, 0.035, 0.035), FRUIT, c, 10)
    c = "prop_sapling"; rt = root_for(c)
    limb("sp", rt, 1.0, 0.04, 0.025, BARK, c, z0=1.0, caps=False, segs=8)
    for i in range(5):
        a = i * 1.3
        lumpy("sp_c%d" % i, rt, (math.cos(a) * 0.16, math.sin(a) * 0.12, 1.05 + 0.12 * (i % 2)), (0.22, 0.2, 0.2),
              LEAF if i % 2 else LEAF_L, c, 2, 0.35, 30 + i)
    # albero grande delle mappe: 3 x 4 riquadri (chioma 3x3 sopra, tronco nel riquadro in basso al centro)
    c = "tile_tree"; rt = root_for(c)
    limb("tt", rt, 2.2, 0.17, 0.3, BARK, c, z0=2.2, caps=False, segs=14)
    for k in range(5):                     # radici
        a = k * 1.25 + 0.3
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=8, radius1=0.12, radius2=0.02, depth=0.5)
        q = Vector((0, 0, 1)).rotation_difference(Vector((math.cos(a), math.sin(a), -0.45)))
        for v in bm.verts:
            v.co = q @ Vector((v.co.x, v.co.y, v.co.z + 0.25)) + Vector((math.cos(a) * 0.18, math.sin(a) * 0.18, 0.14))
        finish(new_mesh_obj("tt_r%d" % k, bm), rt, BARK, c)
    rr = _rnd.Random(77)
    for k in range(4):                     # rami principali
        a = k * 1.6 + 0.5
        branchy("tt_b%d" % k, rt, (0, 0, 1.7 + 0.15 * k), (math.cos(a), math.sin(a) * 0.6, 0.9), 0.9, 0.09, BARK, c, 1, rr)
    for i in range(16):                    # chioma a ciuffi
        a = i * 2.39
        dist = 0.25 + 0.95 * rr.random()
        h = 2.55 + rr.uniform(-0.45, 1.3) * (1.1 - dist * 0.45)
        sc_ = 0.55 + 0.25 * rr.random()
        lumpy("tt_c%d" % i, rt, (math.cos(a) * dist * 1.0, math.sin(a) * dist * 0.75, h), (sc_, sc_ * 0.9, sc_ * 0.8),
              LEAF_T if i % 3 else LEAF_TL, c, 3, 0.45, 100 + i, 1.4)
    c = "prop_oldtree"; rt = root_for(c)
    limb("ot", rt, 1.3, 0.13, 0.2, BARK, c, z0=1.3, caps=False, segs=12)
    rr = _rnd.Random(40)
    for i in range(9):
        a = i * 0.8
        dist = 0.1 + 0.3 * rr.random()
        lumpy("ot_c%d" % i, rt, (math.cos(a) * dist, math.sin(a) * dist * 0.7, 1.45 + rr.uniform(0, 0.55)),
              (0.42, 0.38, 0.34), LEAF if i % 3 else LEAF_L, c, 2, 0.4, 50 + i)
    return P_

# ---------------------------------------------------------------------------------------------- costruzione
build_body("body")
build_body("npc", npc=True)
build_folk("npc_locandiere", False)
build_folk("npc_cameriera", True)
build_items("metal")
build_items("leather", leather=True)
MOB_ROOT = {n: quad(n, P) for n, P in MOB.items()}
MOB_ROOT["mob_ragno"] = spider("mob_ragno")
SCREEN = {n: P["screen"] for n, P in MOB.items()}
SCREEN["mob_ragno"] = 2.4
PROP_ROOT = build_props()
PROPS = ["prop_rock", "prop_rubble", "prop_stump", "prop_deadtree", "prop_humus", "prop_sack", "prop_plant0",
         "prop_plant1", "prop_plant2", "prop_sapling", "prop_oldtree"]
SCREEN.update({"prop_deadtree": 3.0, "prop_sapling": 2.6, "prop_oldtree": 3.3, "tile_tree": 4.8})
RES = {"weapon_spear": (384, 256),               # lancia in affondo: riquadro da 192 px
       "tile_tree": (384, 512),                  # render 3 x 4 riquadri (poi ridotto a 192x256)
       "mob_lupo": (192, 256), "mob_orso": (192, 256), "mob_ragno": (192, 256), "mob_coniglio": (192, 256)}   # quadrupedi: riquadro 96 px

LAYERS = ["body", "chest", "pants", "boots", "gloves", "pauldrons", "helmet", "shield", "weapon",
          "chest_leather", "pants_leather", "boots_leather", "gloves_leather", "pauldrons_leather",
          "helmet_leather", "weapon_axe", "weapon_mace", "weapon_dagger", "weapon_spear", "npc", "npc_locandiere", "npc_cameriera",
          "mob_lupo", "mob_orso", "mob_ragno", "mob_coniglio"] + PROPS + ["tile_tree"]
FRAMES = {}


def show_only(layer):
    """Strato visibile; il corpo fa da maschera per i pezzi; scudo e spada solo con lo strato che li usa."""
    for name, lc in vl.layer_collection.children.items():
        lc.exclude = False
        lc.holdout = False
        if name == layer:
            continue
        if name == "body" and not layer.startswith(("body", "npc", "mob_", "prop_")):
            lc.holdout = True
            continue
        lc.exclude = True


os.makedirs(OUT, exist_ok=True)
fo.base_path = OUT
scene.frame_current = 1
TEST = os.environ.get("CH_TEST")          # prova veloce: giu' e destra, pose 0, 1, 3 e 4
RESUME = os.environ.get("CH_RESUME")      # riprende un render interrotto: salta le immagini gia' presenti
# pose che il client non mostra mai per quello strato (art_chars3d ripiega sullo strato "weapon" o sulla posa 0)
SKIP = {"weapon": {13, 14}, "weapon_spear": set(range(3, 11)), "npc": {13, 14},
        "npc_locandiere": set(range(3, 11)) | {13, 14}, "npc_cameriera": set(range(3, 11)) | {13, 14}}
for k in ("weapon_axe", "weapon_mace", "weapon_dagger"):
    SKIP[k] = set(range(5, 11)) | {13, 14}
ONLY_F = {int(x) for x in os.environ.get("CH_FRAMES", "").split(",") if x}   # solo queste pose
for layer in LAYERS:
    if ONLY and layer not in ONLY:
        continue
    show_only(layer)
    scene.render.resolution_x, scene.render.resolution_y = RES.get(layer, (RW, RH))
    set_camera(SCREEN.get(layer, SCREEN_H))
    rt = MOB_ROOT.get(layer, PROP_ROOT.get(layer, root))
    for dr in ((1,) if layer in PROP_ROOT else (1, 2) if TEST else range(4)):
        rt.rotation_euler = R(0, 0, DIR_ROT[dr])
        for f in range(FRAMES.get(layer, 1 if layer in PROP_ROOT else 5 if layer in MOB_ROOT else 15)):
            if (TEST and not ONLY_F and f not in (0, 1, 3, 4)) or (ONLY_F and f not in ONLY_F):
                continue
            if f in SKIP.get(layer, ()) or (RESUME and all(
                    os.path.exists(os.path.join(OUT, "%s_%d_%d_%s_0001.png" % (layer, dr, f, k))) for k in ("img", "metal"))):
                continue
            if layer in PROP_ROOT:
                bpy.context.view_layer.update()
            elif layer in MOB_ROOT:
                mob_pose(layer, f)
            else:
                pose(f)
            fo.file_slots[0].path = "%s_%d_%d_img_" % (layer, dr, f)
            fo.file_slots[1].path = "%s_%d_%d_metal_" % (layer, dr, f)
            bpy.ops.render.render(write_still=False)
    print("strato", layer, "fatto", flush=True)
