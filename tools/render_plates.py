"""Optional art bake (Blender 5.x), after python tools/panel_paint.py:

    blender -b -P tools/render_plates.py -- --page FILTER|DCO|MOD|PLAY|SEQ|PATCH|HERO [--draft | --anchors | --bank-b]

The normal MPC build uses this script's checked-in results in tools/chassis/:
  plate_<page>.png     the colour plate of a page (the programmer box on the synth; the synth's front panel)
  anchors_<page>.json  where every live control landed on the screen
  sw_<param>_<0|1>.png each slide switch up and down, as a patch of whole screen pixels
  plate_seq_b.png      SEQ again with the strip's other legend numbers (--bank-b; PATCH shares both strips)
  hero.png             the picture of the whole instrument on the PLAY page
All geometry, materials and lighting are original. Positions come from panel_geom.py (100 flat pixels = 1 unit).
Same route as Junkz 0.2.0 and Howlz (handbook references/pedal-3d-process.md).
"""
import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import panel_geom as G  # noqa: E402

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
DRAFT = "--draft" in ARGS
PAGE = ARGS[ARGS.index("--page") + 1]
OUT = TOOLS / "chassis"
OUT.mkdir(exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 24 if DRAFT else 200
scene.cycles.use_denoising = True
prefs = bpy.context.preferences.addons["cycles"].preferences
for backend in ("OPTIX", "CUDA", "HIP", "METAL"):
    try:
        prefs.compute_device_type = backend
        prefs.refresh_devices()
        if any(dev.type == backend for dev in prefs.devices):
            for dev in prefs.devices:
                dev.use = dev.type == backend
            scene.cycles.device = "GPU"
            break
    except (TypeError, RuntimeError):
        continue
scene.render.resolution_percentage = 100
scene.render.image_settings.color_mode = "RGB"
scene.world = bpy.data.worlds.new("Dim studio")
scene.world.use_nodes = True
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.17, 0.17, 0.18, 1)
scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.30
scene.view_settings.view_transform = "Standard"
scene.view_settings.look = "None"


def srgb(c):
    return tuple(((v / 255.0) / 12.92) if v / 255.0 <= 0.04045 else (((v / 255.0) + 0.055) / 1.055) ** 2.4 for v in c)


def material(name, color, metal=0.0, rough=0.4, coat=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*color, 1)
    p.inputs["Metallic"].default_value = metal
    p.inputs["Roughness"].default_value = rough
    if coat:
        p.inputs["Coat Weight"].default_value = coat
        p.inputs["Coat Roughness"].default_value = 0.08
    return m


def print_material(name, image, w, l, side, rough=0.58):
    """Painted steel with a print on its top: the picture is projected straight down, the walls stay plain paint."""
    m = material(name, side, 0.0, rough)
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Location"].default_value = (0.5, 0.5, 0)
    mp.inputs["Scale"].default_value = (1.0 / w, 1.0 / l, 1)
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(str(OUT / image))
    tex.extension = "EXTEND"
    tex.interpolation = "Cubic"
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    top = nt.nodes.new("ShaderNodeMapRange")
    top.inputs["From Min"].default_value = 0.55
    top.inputs["From Max"].default_value = 0.90
    mixc = nt.nodes.new("ShaderNodeMix")
    mixc.data_type = "RGBA"
    mixc.inputs["A"].default_value = (*side, 1)
    bsdf.inputs["Specular IOR Level"].default_value = 0.28      # little sheen: the black stays black, the red stays red
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], tex.inputs["Vector"])
    nt.links.new(geo.outputs["Normal"], sep.inputs["Vector"])
    nt.links.new(sep.outputs["Z"], top.inputs["Value"])
    nt.links.new(top.outputs["Result"], mixc.inputs["Factor"])
    nt.links.new(tex.outputs["Color"], mixc.inputs["B"])
    nt.links.new(mixc.outputs["Result"], bsdf.inputs["Base Color"])
    # a fine orange-peel in the paint, so the black reads as a painted box and not as glass
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 260.0
    noise.inputs["Detail"].default_value = 2.0
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.06
    bump.inputs["Distance"].default_value = 0.01
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return m


STEEL = srgb((17, 17, 18))
BRICK = srgb((184, 52, 34))
black = material("Knob black", (0.010, 0.010, 0.011), 0.0, 0.30, 0.30)
silver = material("Spun aluminium cap", (0.60, 0.60, 0.59), 1.0, 0.34)
nickel = material("Satin nickel", (0.66, 0.66, 0.65), 1.0, 0.30)
rubber = material("Black plastic", (0.010, 0.010, 0.010), 0.0, 0.5)
slot = material("Slot", (0.002, 0.002, 0.002), 0.0, 0.8)
floor_m = material("Studio floor", (0.016, 0.016, 0.018), 0.0, 0.55)
paint = material("Black paint", STEEL, 0.0, 0.46)
red = material("Red line", BRICK, 0.0, 0.5)
ivory = material("Key white", srgb((236, 233, 224)), 0.0, 0.22, 0.6)
ebony = material("Key black", (0.008, 0.008, 0.009), 0.0, 0.26, 0.5)
cap_grey = material("Button cap", srgb((176, 176, 172)), 0.0, 0.42)
smoke = material("Smoked window", (0.0035, 0.0018, 0.0016), 0.0, 0.22)
smoke.node_tree.nodes["Principled BSDF"].inputs["Specular IOR Level"].default_value = 0.12
lens = material("Lamp lens", srgb((96, 10, 8)), 0.0, 0.12, 0.9)
blue = material("Bender blue", srgb((34, 104, 196)), 0.0, 0.5)


def finish(obj, name, mat, bevel=0.0, segments=4):
    obj.name = name
    obj.data.materials.append(mat)
    if bevel:
        mod = obj.modifiers.new("Rolled edge", "BEVEL")
        mod.width = bevel
        mod.segments = segments
        normal = obj.modifiers.new("Machined normals", "WEIGHTED_NORMAL")
        normal.keep_sharp = True
    return obj


def box(name, loc, dims, mat, bevel=0.035, segments=4):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc)
    o = bpy.context.object
    o.dimensions = dims
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish(o, name, mat, bevel, segments)


def cyl(name, loc, r, h, mat, rot=(0, 0, 0), bevel=0.012, n=64):
    bpy.ops.mesh.primitive_cylinder_add(vertices=n, radius=r, depth=h, location=loc, rotation=rot)
    o = bpy.context.object
    for f in o.data.polygons:
        f.use_smooth = len(f.vertices) == 4
    return finish(o, name, mat, bevel)


def lathe(name, x, y, z0, profile, mat, knurl=0, depth=0.0, seg=160):
    """A turned part from (z, r, knurl weight) rings; knurl > 0 cuts that many fine ribs where the weight is 1."""
    bm = bmesh.new()
    loops = []
    for zf, rf, kw in profile:
        loop = []
        for i in range(seg):
            a = i * math.tau / seg
            rib = 1.0 - depth * kw * (0.5 - 0.5 * math.cos(knurl * a)) if knurl else 1.0
            r = rf * rib
            loop.append(bm.verts.new((r * math.cos(a), r * math.sin(a), zf)))
        loops.append(loop)
    for la, lb in zip(loops, loops[1:]):
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new((la[i], la[j], lb[j], lb[i]))
    cap = bm.verts.new((0, 0, profile[-1][0]))
    for i in range(seg):
        bm.faces.new((loops[-1][i], loops[-1][(i + 1) % seg], cap))
    bm.faces.new(list(reversed(loops[0])))
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for f in me.polygons:
        f.use_smooth = True
    o = bpy.data.objects.new(name, me)
    o.location = (x, y, z0)
    scene.collection.objects.link(o)
    me.materials.append(mat)
    return o


def knob(x, y, z, R, h):
    """The programmer's knob: a straight black body with fine ribs and a spun aluminium cap let into its top."""
    body = [(0.0, 0.97 * R, 1.0), (0.03 * h, R, 1.0), (0.82 * h, 0.97 * R, 1.0), (0.90 * h, 0.94 * R, 0.3),
            (0.95 * h, 0.89 * R, 0.0), (0.95 * h, 0.80 * R, 0.0)]
    lathe("Knob body", x, y, z, body, black, knurl=36, depth=0.035)
    cap = [(0.0, 0.80 * R, 0), (0.05 * h, 0.80 * R, 0), (0.085 * h, 0.76 * R, 0), (0.10 * h, 0.60 * R, 0), (0.105 * h, 0.30 * R, 0),
           (0.107 * h, 0.0001, 0)]
    lathe("Knob cap", x, y, z + 0.93 * h, cap, silver)
    return z + 0.93 * h + 0.105 * h


def area(name, loc, power, color, size, height, aim=(0, 0, 0.5)):
    bpy.ops.object.light_add(type="AREA", location=loc)
    ob = bpy.context.object
    ob.name = name
    ob.rotation_euler = (Vector(aim) - ob.location).to_track_quat("-Z", "Y").to_euler()
    ob.data.energy = power
    ob.data.color = color
    ob.data.shape = "RECTANGLE"
    ob.data.size = size
    ob.data.size_y = height


def studio(k, key=1.0):
    """The family's light rig, scaled by k: key softbox top left, front fill, cool right edge, warm back strip."""
    p = k * k * key
    area("Key softbox", (-6.5 * k, 2.5 * k, 10 * k), 1300 * p, (1.0, 0.97, 0.93), 7 * k, 5 * k)
    area("Front fill", (1.5 * k, -9 * k, 6 * k), 420 * p, (1.0, 0.98, 0.96), 8 * k, 3 * k)
    area("Right edge", (8 * k, 1 * k, 5 * k), 480 * p, (0.82, 0.90, 1.0), 4 * k, 6 * k)
    area("Back strip", (0, 9 * k, 6 * k), 420 * p, (1.0, 0.92, 0.82), 9 * k, 1.2 * k)


cam = None
SW = SH = 0


def camera(w, h, target, tilt_deg, dist, width_units, shift_x=0.0, shift_y=0.0, yaw_deg=0.0):
    """In front of and above the target, tilted from straight down; the lens is chosen so width_units fill the frame."""
    global cam, SW, SH
    SW, SH = w, h
    scene.render.resolution_x, scene.render.resolution_y = w, h
    t, yw = math.radians(tilt_deg), math.radians(yaw_deg)
    target = Vector(target)
    off = Vector((math.sin(yw) * -math.sin(t), -math.cos(yw) * math.sin(t), math.cos(t))) * dist
    bpy.ops.object.camera_add(location=target + off)
    cam = bpy.context.object
    cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
    cam.data.type = "PERSP"
    cam.data.lens = dist * 36.0 / width_units
    cam.data.shift_x, cam.data.shift_y = shift_x, shift_y
    cam.data.clip_end = 5000
    scene.camera = cam
    bpy.context.view_layer.update()


def pixel(pos):
    v = world_to_camera_view(scene, cam, Vector(pos))
    return [round(SW * v.x, 2), round(SH * (1 - v.y), 2)]


def render(path, border=None):
    scene.render.use_border = bool(border)
    scene.render.use_crop_to_border = bool(border)
    if border:
        x0, y0, pw, ph = border
        scene.render.border_min_x = (x0 + 0.01) / SW
        scene.render.border_max_x = (x0 + pw + 0.01) / SW
        scene.render.border_min_y = (SH - y0 - ph + 0.01) / SH
        scene.render.border_max_y = (SH - y0 + 0.01) / SH
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def slug(name):
    return name.lower().replace(" ", "_")


def panel_button(kind, rect, top):
    """A grey lamp button in its well; returns where its lamp and its cap are."""
    bx0, by0, bx1, by1 = rect
    wx, wy = G.world(kind, (bx0 + bx1) / 2.0, (by0 + by1) / 2.0)
    bw_, bh_ = (bx1 - bx0) / G.PPU, (by1 - by0) / G.PPU
    box("Button well", (wx, wy, top + 0.004), (bw_ + 0.03, bh_ + 0.03, 0.008), slot, 0)
    box("Button", (wx, wy, top + 0.055), (bw_, bh_, 0.10), cap_grey, 0.018, 3)
    lx, ly = wx - bw_ / 2 + 0.085, wy + bh_ / 2 - 0.07
    box("Lamp", (lx, ly, top + 0.106), (0.085, 0.045, 0.012), lens, 0.004, 2)
    return dict(lamp=(lx, ly, top + 0.113), rect=[(wx - bw_ / 2, wy + bh_ / 2, top + 0.105), (wx + bw_ / 2, wy - bh_ / 2, top + 0.105)])


def strip_of_sixteen(page, kind, top):
    """The line of lamp buttons over the keys, its group keys, and the smoked slot that holds the live text."""
    def flat(x0, y0, x1, y1, z=0.0):
        return [G.world(kind, x, y) + (top + z,) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
    x0, y0, x1, y1 = G.SLOT
    cx, cy = G.world(kind, (x0 + x1) / 2.0, (y0 + y1) / 2.0)
    sw, sl, rim = (x1 - x0) / G.PPU, (y1 - y0) / G.PPU, 0.045
    box("Slot glass", (cx, cy, top + 0.004), (sw, sl, 0.008), smoke, 0)
    for s in (-1, 1):
        box("Slot rim", (cx, cy + s * (sl + rim) / 2, top + 0.02), (sw + 2 * rim, rim, 0.04), rubber, 0.012, 3)
        box("Slot rim", (cx + s * (sw + rim) / 2, cy, top + 0.02), (rim, sl, 0.04), rubber, 0.012, 3)
    if page == "SEQ":
        box("Slot rim", (G.world(kind, G.SLOT_SPLIT, 0)[0], cy, top + 0.012), (0.03, sl, 0.024), rubber, 0.006, 2)
    return dict(steps=[panel_button(kind, q, top) for q in G.strip_rects()], groups=[panel_button(kind, q, top) for q in G.group_rects()],
                rows=[flat(*G.row_rect(k)) for k in range(4)],
                cells=[flat(G.strip_x(i) - 2, y0, G.strip_x(i) + G.STRIP_W + 2, y1) for i in range(16)],
                text={p: flat(a, y0, b, y1) for p, a, b, _, _ in G.SLOT_TEXT[page]})


def plate(page, kind, sections, bank=0):
    w, h = G.plate_size(kind)
    anchors = {"knobs": {}, "cells": {}, "text": {}, "slides": {}, "buttons": {}, "columns": []}
    if kind == "prog":
        x0, y0, x1, y1 = G.BOX
        bw, bl = (x1 - x0) / G.PPU, (y1 - y0) / G.PPU
        cx, cy = G.world(kind, (x0 + x1) / 2.0, (y0 + y1) / 2.0)
        top = G.BOX_H
        # the synth under the box: its black panel, the red line and the keys in front
        box("Synth panel", (0, 0, -0.5), (60, 60, 1.0), paint, 0)
        ry0, ry1 = G.RED_LINE_Y
        box("Red line", (0, G.world(kind, 0, (ry0 + ry1) / 2.0)[1], 0.002), (60, (ry1 - ry0) / G.PPU, 0.004), red, 0)
        ky = G.world(kind, 0, G.KEYS_Y)[1]
        box("Key bed", (0, ky - 5, -0.2), (60, 10, 0.5), slot, 0)
        pitch = 0.95
        for i in range(-9, 10):
            box("White key", (i * pitch, ky - 3, -0.06), (pitch - 0.035, 6, 0.36), ivory, 0.03, 3)
            if (i + 70) % 7 in (0, 1, 3, 4, 5):
                box("Black key", ((i + 0.5) * pitch, ky - 1.9, 0.22), (0.52, 3.7, 0.44), ebony, 0.05, 4)
        mat = print_material("Programmer top", "print_%s.png" % page.lower(), bw, bl, STEEL)
        box("Programmer box", (cx, cy, top / 2), (bw, bl, top), mat, 0.045, 6)
        for sx in (-1, 1):
            for sy in (-1, 1):                                     # four black screws in the corners of the top
                px, py = cx + sx * (bw / 2 - 0.16), cy + sy * (bl / 2 - 0.115)
                cyl("Screw", (px, py, top + 0.006), 0.045, 0.02, rubber, bevel=0.008, n=32)
    elif kind.startswith("synth"):
        top = 0.50
        y0, y1 = G.SYN_PANEL_Y
        bl = (y1 - y0) / G.PPU
        name = "print_%s%s.png" % (page.lower(), "_b" if bank else "")
        mat = print_material("Synth front panel", name, w / G.PPU, bl, STEEL)
        box("Synth front panel", (0, G.world(kind, 0, (y0 + y1) / 2.0)[1], top / 2), (18, bl, top), mat, 0.045, 6)
        ky = G.world(kind, 0, G.SYN_KEYS_Y)[1]
        box("Key bed", (0, ky - 5, -0.2), (60, 10, 0.5), slot, 0)
        pitch = 0.95
        for i in range(-9, 10):
            box("White key", (i * pitch, ky - 3, 0.10), (pitch - 0.035, 6, 0.36), ivory, 0.03, 3)
            if (i + 70) % 7 in (0, 1, 3, 4, 5):
                box("Black key", ((i + 0.5) * pitch, ky - 1.9, 0.38), (0.52, 3.7, 0.44), ebony, 0.05, 4)
    else:
        top = 0.30
        box("Studio floor", (0, 0, -0.05), (300, 300, 0.1), floor_m, 0)
        mat = print_material("Front panel", "print_%s.png" % page.lower(), w / G.PPU, h / G.PPU, STEEL)
        box("Front panel", (0, 0, top / 2), (w / G.PPU, h / G.PPU, top), mat, 0.03, 4)

    slides = {}
    for c, (_, _, ctls) in enumerate(sections):
        for r, ctl in enumerate(ctls):
            if not ctl:
                continue
            param, ck, _, opt = ctl
            kx, ky_ = G.knob_xy(kind, c, r, ck == "sel", opt.get("dx", 0))
            x, y = G.world(kind, kx, ky_)
            if ck in ("knob", "step", "sel"):
                R, hh = G.knob_size(kind, ck, opt)
                ztop = knob(x, y, top, R, hh)
                anchors["knobs"][param] = dict(c=(x, y, ztop), ex=(x + R, y, ztop), ey=(x, y + R, ztop), ez=(x, y, ztop - R),
                                               base=(x, y, top), r=R, h=hh)
            elif ck == "slide":
                box("Slide bezel", (x, y, top + 0.012), (G.SLIDE_W + 0.10, G.SLIDE_L + 0.10, 0.024), rubber, 0.008, 2)
                box("Slide slot", (x, y, top + 0.0245), (G.SLIDE_W - 0.04, G.SLIDE_L - 0.04, 0.004), slot, 0)
                slides[param] = (x, y, opt)
            elif ck == "buttons":
                rects = G.button_rects(kind, c, r, len(opt["caps"]))
                bl_ = [panel_button(kind, rect, top) for rect in rects]
                anchors["buttons"][param] = bl_
            x0c, y0c, x1c, y1c = G.cell(kind, c, r)
            anchors["cells"][param] = [G.world(kind, xx, yy) + (top,) for xx in (x0c, x1c) for yy in (y0c, y1c)]
            anchors["text"][param] = G.world(kind, G.text_x(kind, c), ky_) + (top,)
        a = G.cell(kind, c, 0)
        b = G.cell(kind, c, len(ctls) - 1)
        anchors["columns"].append([G.world(kind, a[0], a[1]) + (top,), G.world(kind, b[2], b[3]) + (top,)])

    strip = strip_of_sixteen(page, kind, top) if page in G.STRIP else None

    if kind == "prog":
        studio(2.6, 0.80)
        area("Overhead reflector", (0, 12, 40), 700, (1.0, 1.0, 1.0), 40, 24, aim=(0, 0, 0))
        camera(w, h, (0, 0.10, top), 13, 46, w / G.PPU)
    else:
        studio(2.6, 0.80)
        area("Overhead reflector", (0, 12, 40), 700, (1.0, 1.0, 1.0), 40, 24, aim=(0, 0, 0))
        camera(w, h, (0, 0.0, top), 13, 46, w / G.PPU)

    out = {"knobs": {k: {n: (pixel(p) if isinstance(p, tuple) else p) for n, p in d.items()} for k, d in anchors["knobs"].items()},
           "cells": {k: [pixel(p) for p in v] for k, v in anchors["cells"].items()},
           "text": {k: pixel(p) for k, p in anchors["text"].items()},
           "columns": [[pixel(p) for p in v] for v in anchors["columns"]],
           "buttons": {k: [dict(lamp=pixel(b["lamp"]), rect=[pixel(p) for p in b["rect"]]) for b in v]
                       for k, v in anchors["buttons"].items()},
           "slides": {}}
    if strip:
        px_button = lambda b: dict(lamp=pixel(b["lamp"]), rect=[pixel(p) for p in b["rect"]])  # noqa: E731
        out["strip"] = dict(steps=[px_button(b) for b in strip["steps"]], groups=[px_button(b) for b in strip["groups"]],
                            rows=[[pixel(p) for p in q] for q in strip["rows"]], cells=[[pixel(p) for p in q] for q in strip["cells"]],
                            text={k: [pixel(p) for p in q] for k, q in strip["text"].items()})
    for param, (x, y, opt) in slides.items():
        pts = [pixel((x + sx * (G.SLIDE_W / 2 + 0.07), y + sy * (G.SLIDE_L / 2 + 0.07), z))
               for sx in (-1, 1) for sy in (-1, 1) for z in (top, top + 0.20)]
        px0, py0 = int(math.floor(min(p[0] for p in pts))) - 3, int(math.floor(min(p[1] for p in pts))) - 3
        px1, py1 = int(math.ceil(max(p[0] for p in pts))) + 3, int(math.ceil(max(p[1] for p in pts))) + 4
        out["slides"][param] = dict(patch=[px0, py0, px1 - px0, py1 - py0], up=opt["up"])
    if not bank:
        (OUT / ("anchors_%s.json" % page.lower())).write_text(json.dumps(out, indent=1) + "\n")

    def cap(x, y, pos):
        """The slide's ribbed cap: pos +1 = up (away from the player), -1 = down."""
        cy_ = y + pos * G.SLIDE_TRAVEL
        objs = [box("Slide cap", (x, cy_, top + 0.085), (G.SLIDE_W - 0.07, 0.24, 0.13), nickel, 0.02, 3)]
        for k in (-1, 0, 1):
            objs.append(box("Slide rib", (x, cy_ + k * 0.06, top + 0.155), (G.SLIDE_W - 0.09, 0.022, 0.016), nickel, 0.005, 2))
        return objs

    if "--anchors" in ARGS:                        # only rewrite anchors_<page>.json (after a change in panel_geom.py's cells)
        return
    if DRAFT:
        for param, (x, y, opt) in slides.items():
            cap(x, y, 1)
        render(OUT / ("draft_%s.png" % page.lower()))
        return
    render(OUT / ("plate_%s%s.png" % (page.lower(), "_b" if bank else "")))
    for param, (x, y, opt) in slides.items():
        for state in (0, 1):                       # the parameter's value; opt["up"] says which value is the up position
            objs = cap(x, y, 1 if state == opt["up"] else -1)
            render(OUT / ("sw_%s_%d.png" % (slug(param), state)), out["slides"][param]["patch"])
            for o in objs:
                bpy.data.objects.remove(o, do_unlink=True)


def hero():
    """The whole instrument, small: black body, red lines, 61 keys, and the programmer box on its right shoulder.
    Units here are centimetres."""
    box("Studio floor", (0, 0, -0.5), (3000, 3000, 1.0), floor_m, 0)
    BW, BD, BH = 97.0, 31.0, 8.5
    KD = 14.5                                               # the keys take the front of the body
    PD = BD - KD
    box("Body", (0, 0, BH / 2 - 1.2), (BW, BD, BH - 2.4), paint, 0.5, 6)
    mat = print_material("Panel", "print_hero.png", BW, PD, STEEL)
    box("Panel", (0, BD / 2 - PD / 2, BH - 1.5), (BW, PD, 3.0), mat, 0.25, 4)
    for sx in (-1, 1):
        box("End cheek", (sx * (BW / 2 - 1.6), -BD / 2 + KD / 2, BH / 2 - 0.4), (3.2, KD, BH - 0.8), paint, 0.4, 5)
    box("Key bed", (0, -BD / 2 + KD / 2, 2.0), (BW - 6.4, KD, 4.0), slot, 0)
    n = 36
    pitch = (BW - 6.6) / n
    kx0 = -(BW - 6.6) / 2
    ky = -BD / 2 + KD / 2
    for i in range(n):
        box("White key", (kx0 + (i + 0.5) * pitch, ky - 0.2, 5.4), (pitch - 0.12, KD - 0.5, 1.9), ivory, 0.12, 3)
        if i % 7 in (0, 1, 3, 4, 5) and i < n - 1:
            box("Black key", (kx0 + (i + 1) * pitch, ky + 2.3, 6.9), (1.35, KD - 5.3, 1.6), ebony, 0.18, 4)
    box("Bender", (-BW / 2 + 9.5, BD / 2 - PD + 3.2, BH + 0.25), (3.2, 1.6, 0.9), rubber, 0.2, 3)
    for i in range(16):                                      # the strip of buttons
        box("Button", (-BW / 2 + 36.7 + i * 1.55, BD / 2 - 9.85, BH + 0.12), (1.3, 0.75, 0.3), cap_grey, 0.06, 2)
    for i, x in enumerate((27.6, 29.3, 31.8, 33.5)):
        box("Button", (-BW / 2 + x, BD / 2 - 6.0, BH + 0.12), (1.4, 1.0, 0.3), cap_grey, 0.06, 2)
    cyl("Volume", (-BW / 2 + 26.0, BD / 2 - 11.5, BH + 0.5), 0.8, 1.0, black, bevel=0.1, n=40)
    # the programmer on the right shoulder
    px, py, pw, pd_, ph = BW / 2 - 15.5, BD / 2 - 9.2, 27.0, 17.6, 4.2
    z = BH
    box("Programmer", (px, py, z + ph / 2), (pw, pd_, ph), paint, 0.35, 5)
    for sy, hh in ((1, 1.0), (-1, 0.6)):
        box("Red band", (px, py + sy * (pd_ / 2 - 0.8 - hh / 2), z + ph + 0.005), (pw - 1.2, hh, 0.02), red, 0)
    for row, cnt, big in ((0, 8, True), (1, 8, False), (2, 7, False), (3, 9, False)):
        for i in range(cnt):
            if row < 3 and i >= 6 and row != 0:
                continue
            kx = px - pw / 2 + 2.4 + i * 2.55 + (0 if row < 3 else -0.1)
            kyy = py + pd_ / 2 - 3.9 - row * 3.45
            if row == 0 and i >= 6:
                continue
            r = 0.78 if (big and i < 3) else 0.62
            cyl("Knob", (kx, kyy, z + ph + 0.55), r, 1.1, black, bevel=0.08, n=40)
            cyl("Knob cap", (kx, kyy, z + ph + 1.13), r * 0.78, 0.08, silver, bevel=0.03, n=40)
    wall = bpy.data.materials.new("Name plate")                 # the name block on the programmer: plain white marks
    box("Name bar", (px + pw / 2 - 5.2, py + 1.2, z + ph + 0.005), (7.2, 1.3, 0.02), material("White ink", srgb((230, 230, 226)), 0, 0.6), 0)
    box("Name bar 2", (px + pw / 2 - 5.2, py - 1.0, z + ph + 0.005), (7.2, 2.0, 0.02), material("White ink 2", srgb((230, 230, 226)), 0, 0.6), 0)
    box("Flag", (px + pw / 2 - 4.6, py + 3.6, z + ph + 0.005), (6.0, 1.3, 0.02), red, 0)
    del wall
    studio(22, 0.55)
    area("Overhead reflector", (0, 100, 330), 240000, (1.0, 1.0, 1.0), 300, 200, aim=(0, 0, 0))
    camera(1280, G.HERO_H, (2, -1.5, 5), 60, 520, 190, yaw_deg=13)

    def bounds():
        bpy.context.view_layer.update()
        cs = [pixel((sx * BW / 2, sy * BD / 2, zz)) for sx in (-1, 1) for sy in (-1, 1) for zz in (0, BH + 6)]
        return [min(c[0] for c in cs), min(c[1] for c in cs), max(c[0] for c in cs), max(c[1] for c in cs)]

    for _ in range(4):                       # fit the instrument into the band, right of the name
        b = bounds()
        cam.data.lens /= max((b[2] - b[0]) / 760.0, (b[3] - b[1]) / 200.0)
        b = bounds()
        cam.data.shift_x += ((b[0] + b[2]) / 2 - 830.0) / SW
        cam.data.shift_y -= ((b[1] + b[3]) / 2 - 106.0) / SW
    box_ = bounds()
    (OUT / "anchors_hero.json").write_text(json.dumps({"box": box_}, indent=1) + "\n")
    render(OUT / ("draft_hero.png" if DRAFT else "hero.png"))


if PAGE == "HERO":
    hero()
else:
    for name, kind, sections in G.PAGES:
        if name == PAGE:
            plate(name, kind, sections, 1 if "--bank-b" in ARGS else 0)
