#!/usr/bin/env python3
"""Juicez skin: the programmer box on the synth (FILTER, DCO, MOD) and the synth's own front panel (PLAY, SEQ, PATCH).

    python tools/make_skin.py build/params.json skins --preview docs/skin-preview

The pages are 3D plates baked once with Blender (tools/render_plates.py -> tools/chassis/, checked in). This script
needs only Pillow: it draws the moving parts on top of the plates and writes skins/ (TUI.json, Q-Links.json, PNGs).

  knobs      the plate holds the knob; a film strip holds only its pointer line, turned in the plate's perspective
  selectors  the same, one frame per position (the choices are printed round the knob)
  slides     each slide switch was rendered up and down as a patch of screen pixels
  buttons    the plate holds the cap; the "on" picture is its lamp, lit
  values     live text beside each control
  strip      SEQ and PATCH: sixteen lamp buttons and eight group keys on one parameter (the step, the patch); the legend
             row of the group shown is lit. The slot over it holds live text from display-only parameters

Q-Links: every section of a page is one column of four, top to bottom (Q-Links 13/9/5/1, 14/10/6/2, ...).
Positions come from tools/panel_geom.py and tools/chassis/anchors_<page>.json.
"""
import json
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(SDK, "tools"))

import gc_mark  # noqa: E402
import panel_geom as G  # noqa: E402
import panel_paint  # noqa: E402
from gen_ui import (Obj, obj, dump_json, entry, component_definition, action,  # noqa: E402
                    knob_filmstrip_data, button_data, knob_overlay_data, overlay_component)

W, H = 1280, 628
CHASSIS = os.path.join(HERE, "chassis")
FONTS = os.path.join(HERE, "fonts")
FONT_NAME = "Titillium Web"
SS = 4                               # pointers are drawn at four times the size and scaled down
KNOB_FRAMES = 101
BG = (17, 17, 18)
INK = (236, 236, 231)
VALUE = (255, 138, 104)              # live values: the red of the bands, lit
ACCENT = (255, 96, 64)
BIPOLAR = {"Brilliance", "DCO2 Tune", "DCO2 Fine", "Transpose", "Assign1 Amt", "Assign2 Amt"}

# Display names in parameter order. The build stops if build/params.json disagrees.
EXPECTED = ["Volume", "DCO1 Range", "DCO1 Wave", "DCO2 Range", "DCO2 Wave", "Cross Mod", "DCO2 Tune", "DCO2 Fine",
            "DCO LFO", "DCO Env", "DCO Env Pol", "DCO Mod To", "Source Mix", "HPF", "Cutoff", "Resonance", "VCF Env",
            "VCF Env Pol", "VCF LFO", "Pitch Follow", "VCA Mode", "VCA Level", "Attack", "Decay", "Sustain", "Release",
            "LFO Wave", "LFO Delay", "LFO Rate", "Chorus", "Bend Range", "Mod Wheel", "Hold", "Transpose", "Voice Mode",
            "Glide", "Uni Detune", "Drift", "Velocity", "Arp", "Arp Rate", "Arp Octaves", "Arp Gate", "Sequencer",
            "Seq Rate", "Seq Rest", "Seq Tie",
            # 0.3.0
            "DCO1 LFO", "DCO1 ENV", "DCO2 LFO", "DCO2 ENV", "DCO1 PW", "DCO2 PW", "PWM Depth", "PWM Source", "ENV2 Attack",
            "ENV2 Decay", "ENV2 Sustain", "ENV2 Release", "VCA Env", "LFO Sync", "Vel Dest", "Key Assign", "Assign1 Src",
            "Assign1 Dst", "Assign1 Amt", "Assign2 Src", "Assign2 Dst", "Assign2 Amt", "Chord", "Gen Type", "Generate",
            "Patch", "Patch Prev", "Patch Next", "Seq Step", "Seq Edit", "Step Up", "Step Down", "Step Oct Up",
            "Step Oct Down", "Step Rest", "Step Tie", "Step Insert", "Step Delete", "Seq Gate"] \
    + ["Seq Line %d" % (i + 1) for i in range(8)] + ["Seq Info", "Patch Info"] \
    + ["Seq Line %d" % (i + 1) for i in range(8, 16)] + ["Seq Head"] \
    + ["Brilliance", "Circuit Mod", "Condition"]                          # 0.4.0
# choice parameters whose text the plugin writes itself (no replacement strings: those would hide it)
LIVE_TEXT = {"Sequencer", "Chord"}


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), size)


def argb(rgb, a=255):
    return "%02x%02x%02x%02x" % (a, rgb[0], rgb[1], rgb[2])


def slug(name):
    return name.lower().replace(" ", "_")


def load_params(path):
    data = json.load(open(path, encoding="utf-8"))
    order = [p["name"] for p in data["params"]]
    if order != EXPECTED:
        sys.exit("make_skin: parameter names disagree with the plugin\n missing %s\n extra %s"
                 % ([n for n in EXPECTED if n not in order], [n for n in order if n not in EXPECTED]))
    return {p["name"]: p for p in data["params"]}


def anchors(page):
    return json.load(open(os.path.join(CHASSIS, "anchors_%s.json" % page.lower()), encoding="utf-8"))


def plate(name):
    return Image.open(os.path.join(CHASSIS, name)).convert("RGB")


# ---- the PLAY page's background: the instrument's picture over the front-panel plate --------------------------------
def play_background():
    im = Image.new("RGB", (W, H), BG)
    hero = plate("hero.png")
    im.paste(hero, (0, 0))
    im.paste(plate("plate_play.png"), (0, G.HERO_H))
    rgba = im.convert("RGBA")
    # the name, left of the instrument: a red flag, outlined block letters, two lines of print, our mark
    d = ImageDraw.Draw(rgba)
    d.polygon([(64, 30), (236, 30), (214, 56), (42, 56)], fill=panel_paint.BRICK + (255,))
    name = panel_paint.outlined("JUICEZ", 31)                       # outlined() works at twice the size
    rgba.paste(Image.new("RGB", name.size, INK), (40, 68), name)
    d.text((42, 150), "SIX-VOICE POLYPHONIC SYNTHESIZER", font=font("BarlowSemiCondensed-SemiBold.ttf", 17), fill=INK, anchor="lm")
    d.text((42, 172), "TWO DCOs A VOICE   /   128-STEP SEQUENCER   /   ARPEGGIO", font=font("BarlowSemiCondensed-Medium.ttf", 13),
           fill=(168, 168, 164), anchor="lm")
    d.text((42, 192), "CRATE-DUG FILTH  •  MADE FOR MPC", font=font("BarlowSemiCondensed-Medium.ttf", 13),
           fill=(168, 168, 164), anchor="lm")
    # a soft shadow where the picture meets the plate
    sh = Image.new("RGBA", (W, 16), (0, 0, 0, 0))
    ds = ImageDraw.Draw(sh)
    for y in range(16):
        ds.line((0, y, W, y), fill=(0, 0, 0, int(110 * (y / 15.0) ** 2)))
    rgba.alpha_composite(sh, (0, G.HERO_H - 16))
    return rgba.convert("RGB")


# ---- SEQ and PATCH: the strip of sixteen and the live text in the slot ----------------------------------------------
PAGE_DIM = 0.34                                     # how bright the legend rows of the groups not shown are


def box_of(points, pad=0):
    xs, ys = [p[0] for p in points], [p[1] for p in points]
    x0, y0 = int(math.floor(min(xs))) - pad, int(math.floor(min(ys))) - pad
    return x0, y0, int(math.ceil(max(xs))) + pad, int(math.ceil(max(ys))) + pad


def strip_rows(rows, bright):
    """The four legend rows as a picture: row `bright` as rendered, the others dimmed. bright None: all dimmed.
    The second group of each row has its own numbers, so it comes from the second render."""
    x0, y0, x1, y1 = box_of([p for q in rows for p in q])
    im = plate("plate_seq_b.png" if bright is not None and bright % 2 else "plate_seq.png").crop((x0, y0, x1, y1))
    mask = Image.new("L", ((x1 - x0) * SS, (y1 - y0) * SS), 0)
    d = ImageDraw.Draw(mask)
    for k, q in enumerate(rows):
        if bright is None or k != bright // 2:
            d.polygon([((p[0] - x0) * SS, (p[1] - y0) * SS) for p in q], fill=255)
    mask = mask.resize(im.size, Image.LANCZOS)
    return (x0, y0), Image.composite(im.point(lambda v: int(v * PAGE_DIM)), im, mask)


def synth_background(page):
    """The plate with every legend row dimmed: the group shown is drawn over it, lit."""
    bg = plate("plate_%s.png" % page.lower())
    at, im = strip_rows(anchors(page)["strip"]["rows"], None)
    bg.paste(im, at)
    return bg


def head_strip(cells, x0, w):
    """The running lamp: a bar in the slot under the step playing now. Frame 0 = none, 1-16 = its place."""
    h = 8
    im = Image.new("RGBA", (w, h * 17), (0, 0, 0, 0))
    for i, q in enumerate(cells):
        a, b = q[3][0] - x0 + 6, q[2][0] - x0 - 6
        one = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
        ImageDraw.Draw(one).rounded_rectangle([a * SS, 2 * SS, b * SS, 6 * SS], radius=2 * SS, fill=(255, 84, 44, 150))
        one = one.filter(ImageFilter.GaussianBlur(1.2 * SS))
        ImageDraw.Draw(one).rounded_rectangle([a * SS, 2.8 * SS, b * SS, 5.2 * SS], radius=SS, fill=(255, 190, 150, 255))
        im.paste(one.resize((w, h), Image.LANCZOS), (0, h * (i + 1)))
    return im


def live_label(key, param, rect, size, just, table, defs, children, widgets):
    x, y, w, h = rect
    defs[key] = component_definition([], [entry("value", "Label", value_label(size, just), "0 0 %d %d" % (w, h), "No", "Show", "Always")],
                                     "00000000", ignore_mouse=True)
    children.append(entry(param + " text", key, obj(("version", 1), ("handleName", "Data")), "%d %d %d %d" % rect,
                          "No", "Hide", "Always", remap=[("Data", "Parameter %d" % table[param]["index"])]))
    widgets.append(dict(param=param, vbox=rect, vsize=size, vjust=just))


def strip_of_sixteen(page, table, assets):
    """(component definitions, page children, preview widgets). Sixteen buttons pick the value inside the group shown,
    eight group keys jump sixteen at a time. Each group is one component, shown only while the parameter is in it."""
    S = anchors(page)["strip"]
    param, values, _ = G.STRIP[page]
    index = table[param]["index"]
    p = page.lower()
    defs, children, widgets = {}, [], []
    data = obj(("version", 1), ("handleName", "Data"))
    tap = [action("Mouse Down", "Q-Link", "Data", "")]
    bind = [("Data", "Parameter %d" % index)]

    rx0, ry0, rx1, ry1 = box_of([q for r in S["rows"] for q in r])
    steps = [lamp_images(b["rect"], b["lamp"]) for b in S["steps"]]
    x0, y0 = min([rx0] + [b[0][0] for b in steps]), ry0
    x1, y1 = max([rx1] + [b[0][0] + b[0][2] for b in steps]), max(b[0][1] + b[0][3] for b in steps)
    for g in range(8):
        rows_img = "strip_rows_%d.png" % g          # SEQ and PATCH share these pictures
        _, assets[rows_img] = strip_rows(S["rows"], g)
        kids = [entry("rows", "Image", obj(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", rows_img)),
                      "%d %d %d %d" % (rx0 - x0, ry0 - y0, rx1 - rx0, ry1 - ry0), "No", "Show", "Always")]
        for i, ((bx, by, bw, bh), on, off) in enumerate(steps):
            assets["strip_%d_on.png" % i], assets["strip_%d_off.png" % i] = on, off
            kids.append(entry("step %d" % i, "Button", button_data("strip_%d_on.png" % i, "strip_%d_off.png" % i, g * 16 + i, values),
                              "%d %d %d %d" % (bx - x0, by - y0, bw, bh), "No", "Show", "Always"))
        key = "strip_%s_%d" % (p, g)
        defs[key] = component_definition(tap, kids, "00000000")
        children.append(entry(key, key, data, "%d %d %d %d" % (x0, y0, x1 - x0, y1 - y0), "No", "Hide", "Always", remap=bind,
                              invalidating=["RangedEnabling/%d/%d/%d/Parameter %d" % (g * 16, g * 16 + 15, values, index)]))
    # the group keys: a touch jumps to the group's first place, the lamp shows the group
    groups = [lamp_images(b["rect"], b["lamp"]) for b in S["groups"]]
    gx0, gy0, gx1, gy1 = min(b[0][0] for b in groups), min(b[0][1] for b in groups), \
        max(b[0][0] + b[0][2] for b in groups), max(b[0][1] + b[0][3] for b in groups)
    kids = []
    for g, ((bx, by, bw, bh), on, off) in enumerate(groups):
        assets["group_%d_on.png" % g], assets["group_%d_off.png" % g] = on, off
        at = "%d %d %d %d" % (bx - gx0, by - gy0, bw, bh)
        kids.append(entry("lamp %d" % g, "Image", obj(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", "group_%d_on.png" % g)),
                          at, "No", "Show", "Always",
                          invalidating=["RangedEnabling/%d/%d/%d/Parameter %d" % (g * 16, g * 16 + 15, values, index)]))
        kids.append(entry("group %d" % g, "Button", button_data("group_%d_off.png" % g, "group_%d_off.png" % g, g * 16, values),
                          at, "No", "Show", "Always"))
    defs["strip_%s_groups" % p] = component_definition(tap, kids, "00000000")
    children.append(entry("strip groups", "strip_%s_groups" % p, data, "%d %d %d %d" % (gx0, gy0, gx1 - gx0, gy1 - gy0),
                          "No", "Hide", "Always", remap=bind))
    widgets.append(dict(param=param, strip16=True, values=values, rows=(rx0, ry0), steps=[b[0][:2] for b in steps],
                        groups=[b[0][:2] for b in groups]))

    # the slot's text
    sizes = {t[0]: (t[3], t[4]) for t in G.SLOT_TEXT[page]}
    for name, q in S["text"].items():
        a = box_of(q)
        live_label("slot_%s_%s" % (p, slug(name)), name, (a[0], a[1], a[2] - a[0], a[3] - a[1]), sizes[name][0], sizes[name][1],
                   table, defs, children, widgets)
    if page == "SEQ":
        for name, q in zip(G.SEQ_CELLS, S["cells"]):
            a = box_of(q)
            live_label("slot_seq_%s" % slug(name), name, (a[0], a[1], a[2] - a[0], a[3] - a[1] - 4), 21.0, "centre", table, defs, children, widgets)
        c0, c1 = int(S["cells"][0][3][0]), int(math.ceil(S["cells"][15][2][0]))
        base = int(S["cells"][0][2][1]) - 9
        assets["seq_head.png"] = head_strip(S["cells"], c0, c1 - c0)
        defs["seq_head"] = component_definition([], [entry("head", "Image", obj(("version", 2), ("imageType", "FilmStrip"), ("colour", "0"),
                                                ("image", "seq_head.png"), ("numFrames", 17), ("handleName", "Data")),
                                                "0 0 %d 8" % (c1 - c0), "No", "Show", "Always")], "00000000", ignore_mouse=True)
        children.append(entry("seq head", "seq_head", data, "%d %d %d 8" % (c0, base, c1 - c0), "No", "Hide", "Always",
                              remap=[("Data", "Parameter %d" % table["Seq Head"]["index"])]))
        widgets.append(dict(param="Seq Head", head=(c0, base, c1 - c0)))
    return defs, children, widgets


# ---- live parts -----------------------------------------------------------------------------------------------------
def knob_box(a):
    """Screen square that holds a knob's pointer: (x, y, size)."""
    c, ex = a["c"], a["ex"]
    r = abs(ex[0] - c[0])
    s = int(math.ceil(r * 2.0 + 18)) // 2 * 2
    return int(round(c[0] - s / 2.0)), int(round(c[1] - s / 2.0 + 3)), s


def pointer_strip(a, angles):
    """The pointer of one rendered knob, one frame per angle (degrees, 0 = up): a dark line across the aluminium cap
    and a white mark on the black shoulder, pointing at the printed scale."""
    c = a["c"]
    ex = (a["ex"][0] - c[0], a["ex"][1] - c[1])
    ey = (a["ey"][0] - c[0], a["ey"][1] - c[1])
    ez = (a["ez"][0] - c[0], a["ez"][1] - c[1])
    ox, oy, s = knob_box(a)
    strip = Image.new("RGBA", (s, s * len(angles)), (0, 0, 0, 0))

    def px(rho, ang, down=0.0):
        x = c[0] + ex[0] * rho * math.sin(ang) + ey[0] * rho * math.cos(ang) + ez[0] * down
        y = c[1] + ex[1] * rho * math.sin(ang) + ey[1] * rho * math.cos(ang) + ez[1] * down
        return ((x - ox) * SS, (y - oy) * SS)

    def stroke(d, pts, col, wd):
        d.line(pts, fill=col, width=int(wd), joint="curve")
        for q in (pts[0], pts[-1]):
            d.ellipse([q[0] - wd / 2, q[1] - wd / 2, q[0] + wd / 2, q[1] + wd / 2], fill=col)

    for i, deg in enumerate(angles):
        ang = math.radians(deg)
        im = Image.new("RGBA", (s * SS, s * SS), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        stroke(d, [px(0.84, ang, 0.07), px(0.99, ang, 0.11)], (244, 244, 240, 255), 3.0 * SS)
        stroke(d, [px(0.10, ang), px(0.70, ang)], (14, 14, 16, 255), 3.0 * SS)
        strip.paste(im.resize((s, s), Image.LANCZOS), (0, i * s))
    return strip


def knob_angles(kind, opt):
    if kind == "sel":
        return G.sel_angles(len(opt["legend"]))
    n = opt.get("steps", KNOB_FRAMES) if kind == "step" else KNOB_FRAMES
    return [-G.SWEEP / 2 + G.SWEEP * i / (n - 1) for i in range(n)]


def lamp_images(rect, lamp):
    """A button's two pictures, the size of its cap: nothing (the plate shows through) and the lamp lit."""
    x0, y0 = int(math.floor(rect[0][0])), int(math.floor(rect[0][1]))
    x1, y1 = int(math.ceil(rect[1][0])), int(math.ceil(rect[1][1]))
    w, h = x1 - x0, y1 - y0
    off = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    big = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    lx, ly = (lamp[0] - x0) * SS, (lamp[1] - y0) * SS
    d.rounded_rectangle([lx - 9 * SS, ly - 6.5 * SS, lx + 9 * SS, ly + 6.5 * SS], radius=6 * SS, fill=(255, 60, 30, 70))
    big = big.filter(ImageFilter.GaussianBlur(2.2 * SS))
    d = ImageDraw.Draw(big)
    d.rounded_rectangle([lx - 4.6 * SS, ly - 2.6 * SS, lx + 4.6 * SS, ly + 2.6 * SS], radius=1.2 * SS, fill=(255, 70, 40, 255))
    d.rounded_rectangle([lx - 3.0 * SS, ly - 1.4 * SS, lx + 3.0 * SS, ly + 0.6 * SS], radius=1.0 * SS, fill=(255, 190, 160, 255))
    return (x0, y0, w, h), big.resize((w, h), Image.LANCZOS), off


def cell_box(corners):
    xs, ys = [p[0] for p in corners], [p[1] for p in corners]
    x0, y0 = int(math.floor(min(xs))), int(math.floor(min(ys)))
    return x0, y0, int(math.ceil(max(xs))) - x0, int(math.ceil(max(ys))) - y0


def value_label(height, justify="left"):
    return Obj([("version", 1), ("textStyle", obj(("version", 1),
        ("font", obj(("version", 1), ("name", FONT_NAME), ("style", "SemiBold"), ("height", float(height)))),
        ("colour", argb(VALUE)), ("justification", "%s verticallyCentred" % {"centre": "horizontallyCentred"}.get(justify, justify)),
        ("case", "Original"))), ("type", "Value"), ("handleName", "Data")])


def focus_child(w, h):
    return entry("focus", "Focus", obj(("version", 1), ("backgroundColour", "14ffffff"), ("outlineColour", argb(ACCENT)),
                                       ("backgroundInset", 2.0), ("outlineThickness", 1.0)),
                 "0 0 %d %d" % (w, h), "No", "Show", "WhenFocussed")


def build_page(page, kind, sections, table, assets, yoff):
    """Returns (component definitions, page children, Q-Link frames, widgets for the preview)."""
    A = anchors(page)
    pfx = "" if page in ("FILTER", "DCO", "PLAY") else page.lower() + "_"   # SEQ shows two PLAY controls again
    defs, children, widgets = {}, [], []
    col_boxes = []
    for c, (_, _, ctls) in enumerate(sections):
        boxes = []
        for r, ctl in enumerate(ctls):
            if not ctl:
                continue
            param, ck, _, opt = ctl
            cx, cy, cw, ch = cell_box(A["cells"][param])
            cy += yoff
            boxes.append((cx, cy, cw, ch))
            tx, ty = A["text"][param][0], A["text"][param][1] + yoff
            kids = [focus_child(cw, ch)]
            wd = dict(param=param, kind=ck, cell=(cx, cy, cw, ch), opt=opt)
            acts = [action("Mouse Down", "Q-Link", "Data", "")]
            if ck in ("knob", "step", "sel"):
                a = A["knobs"][param]
                kx, ky, s = knob_box(a)
                ky += yoff
                angles = knob_angles(ck, opt)
                img = "ptr_%s%s.png" % (pfx, slug(param))
                assets[img] = pointer_strip(a, angles)
                kids.append(entry("knob", "Knob", knob_filmstrip_data(img, len(angles)),
                                  "%d %d %d %d" % (kx - cx, ky - cy, s, s), "No", "Show", "Always"))
                overlay = "bipolar overlay" if param in BIPOLAR else "knob overlay"
                acts += [action("Double Click", "Show Overlay", "Data", overlay), action("Enter Pressed", "Show Overlay", "Data", overlay)]
                vy = ty + (9 if ck == "sel" else -2)
                vx = tx + (6 + opt.get("dx", 0) if ck == "sel" else 0)
                size = 24.0 if kind == "prog" else 21.0
                vbox = (int(round(vx)), int(round(vy)), cx + cw - int(round(vx)) - 4, 24)
                kids.append(entry("value", "Label", value_label(size), "%d %d %d %d" % (vbox[0] - cx, vbox[1] - cy, vbox[2], vbox[3]),
                                  "No", "Show", "Always"))
                wd.update(strip=img, frames=len(angles), knob=(kx, ky, s), vbox=vbox, vsize=size, vjust="left")
            elif ck == "slide":
                px, py, pw, ph = A["slides"][param]["patch"]
                py += yoff
                sw = pfx + slug(param)
                for state in (0, 1):
                    assets["sw_%s_%s.png" % (sw, "on" if state else "off")] = plate("sw_%s_%d.png" % (slug(param), state))
                kids.append(entry("switch", "Button", button_data("sw_%s_on.png" % sw, "sw_%s_off.png" % sw, 1, 1),
                                  "%d %d %d %d" % (px - cx, py - cy, pw, ph), "No", "Show", "Always"))
                vbox = (int(round(tx)), int(round(ty - 2)), cx + cw - int(round(tx)) - 4, 24)
                kids.append(entry("value", "Label", value_label(24.0), "%d %d %d %d" % (vbox[0] - cx, vbox[1] - cy, vbox[2], vbox[3]),
                                  "No", "Show", "Always"))
                wd.update(patch=(px, py, pw, ph), sw=sw, vbox=vbox, vsize=24.0, vjust="left")
            elif ck == "buttons":
                n = len(opt["caps"])
                wd["buttons"] = []
                for i, b in enumerate(A["buttons"][param]):
                    (bx, by, bw, bh), on, off = lamp_images(b["rect"], b["lamp"])
                    by += yoff
                    name = "btn_%s%s_%d" % (pfx, slug(param), i)
                    # an action button never lights: each press flips the parameter and the plugin acts on the change
                    assets[name + "_on.png"], assets[name + "_off.png"] = (off if opt.get("momentary") else on), off
                    toggle = opt.get("toggle") or opt.get("momentary")
                    kids.append(entry("button %d" % i, "Button",
                                      button_data(name + "_on.png", name + "_off.png", 1 if toggle else i, 1 if toggle else n),
                                      "%d %d %d %d" % (bx - cx, by - cy, bw, bh), "No", "Show", "Always"))
                    wd["buttons"].append((bx, by, name))
                if n > 1:                             # beside the row's printed name
                    lx = A["buttons"][param][0]["rect"][0][0] + font("BarlowSemiCondensed-SemiBold.ttf", 26).getlength(ctl[2].upper()) / 2.0 + 9
                    vbox, vsize = (int(round(lx)), int(round(ty - 29)), 130, 20), 19.0
                else:                                 # a lone button reads like a knob: name and value beside it
                    vbox, vsize = (int(round(tx)), int(round(ty - 2)), cx + cw - int(round(tx)) - 4, 24), 21.0
                if not opt.get("momentary"):
                    kids.append(entry("value", "Label", value_label(vsize), "%d %d %d %d" % (vbox[0] - cx, vbox[1] - cy, vbox[2], vbox[3]),
                                      "No", "Show", "Always"))
                    wd.update(vbox=vbox, vsize=vsize, vjust="left")
            key = "control_%s%s" % (pfx, slug(param))
            defs[key] = component_definition(acts, kids, "00000000")
            children.append(entry(param, key, obj(("version", 1), ("handleName", "Data")), "%d %d %d %d" % (cx, cy, cw, ch),
                                  "Yes", "Hide", "Always", remap=[("Data", "Parameter %d" % table[param]["index"])]))
            widgets.append(wd)
        col_boxes.append(boxes)
    rects = []
    for boxes in col_boxes:                       # one tall frame per section, the same gap on every side
        x0 = min(b[0] for b in boxes) - 3
        y0 = min(b[1] for b in boxes) - 3
        x1 = max(b[0] + b[2] for b in boxes) + 3
        y1 = max(b[1] + b[3] for b in boxes) + 3
        rects.append("%d %d %d %d" % (x0, y0, x1 - x0, y1 - y0))
    return defs, children, rects, widgets


def check_frames(page, widgets, rects):
    parsed = []
    for rect in rects:
        x, y, w, h = [int(v) for v in rect.split()]
        if x < 2 or y < 2 or x + w > W - 2 or y + h > H - 2:
            sys.exit("%s: Q-Link frame %s leaves the screen" % (page, rect))
        parsed.append((x, y, x + w, y + h))
    for i, a in enumerate(parsed):
        for b in parsed[i + 1:]:
            if a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]:
                sys.exit("%s: Q-Link frames %s and %s overlap" % (page, a, b))
    for wd in widgets:
        x, y, w, h = wd["cell"]
        if sum(1 for r in parsed if x >= r[0] and y >= r[1] and x + w <= r[2] and y + h <= r[3]) != 1:
            sys.exit("%s: %s is not inside exactly one Q-Link frame" % (page, wd["param"]))


def qmap(sections, table):
    """Section c, control r from the top -> Q-Link 13 + c - 4 r: each section is one column of the four knobs."""
    m = {}
    for c, (_, _, ctls) in enumerate(sections):
        for r, ctl in enumerate(ctls):
            if ctl:
                m[13 + c - 4 * r] = table[ctl[0]]["index"]
    return Obj(("Q-Link %d" % q, m.get(q, -1)) for q in range(1, 17))


def paint(bg, widgets, assets, table):
    """The page with every control at its default: what the MPC shows after loading."""
    page = bg.convert("RGBA")
    d = ImageDraw.Draw(page)
    for wd in widgets:
        info = table[wd["param"]]
        norm = float(info.get("default", 0))
        if "strip" in wd:
            kx, ky, s = wd["knob"]
            fr = int(round(norm * (wd["frames"] - 1)))
            page.alpha_composite(assets[wd["strip"]].crop((0, fr * s, s, fr * s + s)), (kx, ky))
        elif "patch" in wd:
            px, py, _, _ = wd["patch"]
            page.paste(assets["sw_%s_%s.png" % (wd["sw"], "on" if norm >= 0.5 else "off")], (px, py))
        elif "buttons" in wd:
            n = len(wd["buttons"])
            which = int(round(norm * max(1, n - 1)))
            for i, (bx, by, name) in enumerate(wd["buttons"]):
                lit = False if wd["opt"].get("momentary") else ((norm >= 0.5) if wd["opt"].get("toggle") else (i == which))
                page.alpha_composite(assets[name + ("_on.png" if lit else "_off.png")], (bx, by))
        elif "strip16" in wd:
            at = int(round(norm * (wd["values"] - 1)))
            g = at // 16
            if g < 8:
                page.paste(assets["strip_rows_%d.png" % g], wd["rows"])
                page.alpha_composite(assets["strip_%d_on.png" % (at % 16)], wd["steps"][at % 16])
                page.alpha_composite(assets["group_%d_on.png" % g], wd["groups"][g])
        elif "head" in wd:
            x, y, w = wd["head"]
            fr = int(round(norm * 16))
            page.alpha_composite(assets["seq_head.png"].crop((0, fr * 8, w, fr * 8 + 8)), (x, y))
        if "vbox" not in wd:
            continue
        vx, vy, vw, vh = wd["vbox"]
        f = font("BarlowSemiCondensed-SemiBold.ttf", int(round(wd["vsize"] * 0.8)))   # the MPC's text height counts the line, not the letters
        if wd["vjust"] == "right":
            d.text((vx + vw, vy + vh / 2.0), info.get("display", ""), font=f, fill=VALUE, anchor="rm")
        elif wd["vjust"] == "centre":
            d.text((vx + vw / 2.0, vy + vh / 2.0), info.get("display", ""), font=f, fill=VALUE, anchor="mm")
        else:
            d.text((vx, vy + vh / 2.0), info.get("display", ""), font=f, fill=VALUE, anchor="lm")
    return page.convert("RGB")


def main():
    if len(sys.argv) < 3:
        sys.exit("usage: make_skin.py params.json skins_dir [--preview dir]")
    table = load_params(sys.argv[1])
    out = sys.argv[2]
    preview = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else None
    os.makedirs(out, exist_ok=True)

    assets, local, tabs, maps, drawn, seen = {}, {}, [], [], [], set()
    for fn, (page, kind, sections) in enumerate(G.PAGES):
        if kind == "prog":
            bg, yoff = plate("plate_%s.png" % page.lower()), 0
        elif kind == "deck":
            bg, yoff = play_background(), G.HERO_H
        else:
            bg, yoff = synth_background(page), 0
        defs, children, rects, widgets = build_page(page, kind, sections, table, assets, yoff)
        check_frames(page, widgets, rects)
        ddefs, dchildren, dwidgets = strip_of_sixteen(page, table, assets) if page in G.STRIP else ({}, [], [])
        defs.update(ddefs)
        children += dchildren
        seen.update(wd["param"] for wd in dwidgets)
        widgets = widgets + dwidgets
        seen.update(wd["param"] for wd in widgets)
        bg_name = "bg_%s.png" % page.lower()
        bg.save(os.path.join(out, bg_name))
        local.update(defs)
        tabs.append(obj(("version", 1), ("tabName", page), ("fnKeyIndex", fn), ("fnKeySubIndex", 0),
                        ("componentDefinition", component_definition([], children, argb(BG), bg_image=bg_name)),
                        ("qlinkBoundsData", rects)))
        maps.append(obj(("Tab", fn + 1), ("SubTab", 1), ("Bank Direction", "Column"), ("Q-Links", qmap(sections, table))))
        drawn.append((page, bg, widgets, rects))
    missing = [n for n in EXPECTED if n not in seen]
    if missing:
        sys.exit("make_skin: these parameters are on no page: %s" % missing)

    local["knob overlay"] = overlay_component("KnobOverlay", knob_overlay_data(False), argb(BG))
    local["bipolar overlay"] = overlay_component("KnobOverlay", knob_overlay_data(True), argb(BG))
    for name, im in assets.items():
        im.save(os.path.join(out, name), optimize=True)

    replacements = [obj(("key", "Parameter %d" % p["index"]), ("value", list(p["choices"])))
                    for p in table.values() if p["kind"] in ("bool", "choice") and p.get("choices") and p["name"] not in LIVE_TEXT]
    tui = obj(("version", 1),
              ("componentDefinitions", obj(("version", 2), ("importFiles", []),
                                           ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in local.items()]))),
              ("replacementStrings", replacements),
              ("info", obj(("version", 1), ("type", "CompleteDescription"))),
              ("tabs", tabs))
    with open(os.path.join(out, "TUI.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(dump_json(obj(("pageData", tui))))
        f.write("\n")
    qlinks = obj(("version", 4), ("info", obj(("version", 1), ("type", "CompleteDescription"))),
                 ("Screen Mode Q-Links", obj(("version", 4), ("map", maps))),
                 ("Program Mode Q-Links", qmap(G.PAGES[0][2], table)))
    with open(os.path.join(out, "Q-Links.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(dump_json(qlinks))
        f.write("\n")

    if preview:
        os.makedirs(preview, exist_ok=True)
        shots = os.path.join(PROJ, "docs", "screenshots")
        os.makedirs(shots, exist_ok=True)
        for page, bg, widgets, rects in drawn:
            clean = paint(bg, widgets, assets, table)
            clean.save(os.path.join(preview, "Juicez - %s (clean).png" % page))
            framed = clean.copy()
            d = ImageDraw.Draw(framed)
            for rect in rects:
                x, y, w, h = map(int, rect.split())
                d.rectangle((x, y, x + w, y + h), outline=ACCENT, width=2)
            framed.save(os.path.join(preview, "Juicez - %s.png" % page))
            if page == "FILTER":
                clean.save(os.path.join(shots, "juicez.png"))
    size = sum(os.path.getsize(os.path.join(out, f)) for f in os.listdir(out))
    print("skin written to %s (%d files, %.1f MB)" % (out, len(os.listdir(out)), size / 1e6))


if __name__ == "__main__":
    main()
