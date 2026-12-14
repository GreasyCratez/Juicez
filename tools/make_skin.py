#!/usr/bin/env python3
"""Juicez: writes ui.json and draws the three panel backgrounds (FILTER, DCO, PLAY) into assets/.

    python tools/make_skin.py [--preview docs/skin-preview]

The build (tools/build.py, run by tools/build_all.py) then turns ui.json into Plugin Skins/ with the SDK's gen_ui.py:
film-strip knobs and switches from the SDK's UI kit in Juicez orange, over these backgrounds. Q-Links work in
columns of four, and each column is one section of the panel, so the focus rectangle always wraps one section.

The look is our own: a dark panel with a coloured tab over each section, in the order of an early-80s polysynth's
front panel (oscillators, filter, amp, envelope, then the performance controls). No maker's artwork is used.
Needs Pillow. Fonts: Barlow Semi Condensed (SIL OFL, tools/fonts/).

SPDX-License-Identifier: MIT
"""
import argparse
import json
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
FONTS = os.path.join(HERE, "fonts")

# gen_ui.py's grid: four columns of four slots in the 1280 x 628 tab area
SLOT_X = [23, 343, 663, 983]
SLOT_Y = [45, 196, 346, 497]
SLOT_W, SLOT_H = 278, 107
W, H = 1280, 628

PANEL = (25, 24, 26)
CARD = (34, 33, 36)
RULE = (58, 56, 60)
INK = (24, 22, 20)
ORANGE = (255, 140, 26)
GRAPEFRUIT = (255, 92, 92)
LIME = (150, 214, 60)
LEMON = (255, 214, 64)
BERRY = (190, 110, 255)

# Each page: four sections (columns), each with four controls from top to bottom.
# (param name, widget, extra)   widget: knob / switch / menu (knob with a menu overlay) / empty
PAGES = [
    ("FILTER", [
        ("VCF", ORANGE, [("Cutoff", "knob"), ("Resonance", "knob"), ("HPF", "knob"), ("Pitch Follow", "knob")]),
        ("VCF MOD", GRAPEFRUIT, [("VCF Env", "knob"), ("VCF Env Pol", "switch"), ("VCF LFO", "knob"), ("Velocity", "knob")]),
        ("ENVELOPE", LEMON, [("Attack", "knob"), ("Decay", "knob"), ("Sustain", "knob"), ("Release", "knob")]),
        ("VCA + CHORUS", LIME, [("VCA Level", "knob"), ("VCA Mode", "switch"), ("Chorus", "switch"), ("Volume", "knob")]),
    ]),
    ("DCO", [
        ("DCO-1", ORANGE, [("Source Mix", "knob"), ("DCO1 Range", "switch"), ("DCO1 Wave", "switch"), ("Cross Mod", "switch")]),
        ("DCO-2", GRAPEFRUIT, [("DCO2 Tune", "knob"), ("DCO2 Fine", "knob"), ("DCO2 Range", "switch"), ("DCO2 Wave", "switch")]),
        ("DCO MOD", LEMON, [("DCO LFO", "knob"), ("DCO Env", "knob"), ("DCO Env Pol", "switch"), ("DCO Mod To", "switch")]),
        ("LFO", LIME, [("LFO Rate", "knob"), ("LFO Delay", "knob"), ("LFO Wave", "switch"), ("Mod Wheel", "knob")]),
    ]),
    ("PLAY", [
        ("VOICE", ORANGE, [("Voice Mode", "switch"), ("Glide", "knob"), ("Uni Detune", "knob"), ("Drift", "knob")]),
        ("KEYS", GRAPEFRUIT, [("Transpose", "knob"), ("Bend Range", "switch"), ("Hold", "switch"), (None, "empty")]),
        ("ARP", LEMON, [("Arp", "menu"), ("Arp Rate", "menu"), ("Arp Octaves", "knob"), ("Arp Gate", "knob")]),
        ("SEQUENCER", BERRY, [("Sequencer", "switch"), ("Seq Rate", "menu"), ("Seq Rest", "switch"), ("Seq Tie", "switch")]),
    ]),
]

POLARITY = {"DCO2 Tune": "bipolar", "DCO2 Fine": "bipolar", "Transpose": "bipolar"}


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), size)


def asset_name(page):
    return "juicez_%s.png" % page.lower()


def draw_page(name, sections):
    im = Image.new("RGB", (W, H), PANEL)
    d = ImageDraw.Draw(im)
    head = font("BarlowSemiCondensed-SemiBold.ttf", 22)
    for c, (title, colour, controls) in enumerate(sections):
        x0, x1 = SLOT_X[c] - 12, SLOT_X[c] + SLOT_W + 12
        d.rounded_rectangle([x0, 4, x1, H - 4], radius=14, fill=CARD)
        # the section's tab
        d.rounded_rectangle([x0, 4, x1, 38], radius=14, fill=colour)
        d.rectangle([x0, 24, x1, 38], fill=colour)
        d.text(((x0 + x1) // 2, 21), title, font=head, fill=INK, anchor="mm")
        # hairlines between the slots
        for r in range(1, 4):
            y = SLOT_Y[r] - 21
            d.line([x0 + 16, y, x1 - 16, y], fill=RULE, width=1)
        # a thin coloured line down the left edge ties the column to its tab
        d.line([x0 + 2, 44, x0 + 2, H - 18], fill=colour, width=2)
    return im


def ui_json():
    pages = []
    for name, sections in PAGES:
        controls = []
        for row in range(4):                 # reading order: row by row, the columns are the Q-Link groups
            for _, _, ctl in sections:
                param, widget = ctl[row]
                if widget == "empty":
                    controls.append({"widget": "empty"})
                elif widget == "menu":
                    controls.append({"param": param, "widget": "knob", "overlay": "menu"})
                else:
                    c = {"param": param, "widget": widget}
                    if param in POLARITY:
                        c["polarity"] = POLARITY[param]
                    controls.append(c)
        pages.append({"name": name, "background": asset_name(name), "controls": controls})
    return {
        "kit": {"theme": "amber", "accent": "ffff8c1a"},
        "qlinkGroups": "columns",
        "style": {"background": "ff19181a", "text": "fff4efe8", "muted": "ff8a8580"},
        "pages": pages,
    }


def preview(name, sections, bg, out):
    """A layout preview for the docs: the background with each slot's control named (the MPC draws the real widgets)."""
    im = bg.copy()
    d = ImageDraw.Draw(im)
    f = font("BarlowSemiCondensed-Medium.ttf", 24)
    small = font("BarlowSemiCondensed-Medium.ttf", 18)
    for c, (_, colour, controls) in enumerate(sections):
        for r, (param, widget) in enumerate(controls):
            if widget == "empty":
                continue
            x, y = SLOT_X[c], SLOT_Y[r]
            if widget in ("knob", "menu"):
                d.ellipse([x + 8, y + 8, x + 98, y + 98], outline=colour, width=6)
                d.ellipse([x + 22, y + 22, x + 84, y + 84], fill=(52, 50, 54))
                d.text((x + 112, y + 34), param, font=f, fill=(244, 239, 232), anchor="lm")
                d.text((x + 112, y + 66), "menu" if widget == "menu" else "knob", font=small, fill=(138, 133, 128), anchor="lm")
            else:
                d.text((x + 14, y + 22), param, font=f, fill=(244, 239, 232), anchor="lm")
                d.rounded_rectangle([x + 14, y + 52, x + SLOT_W - 14, y + 94], radius=10, outline=colour, width=3)
    os.makedirs(out, exist_ok=True)
    im.save(os.path.join(out, "%s.png" % name.lower()))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--preview", help="folder for layout previews (PNG)")
    a = ap.parse_args()
    assets = os.path.join(PROJ, "assets")
    os.makedirs(assets, exist_ok=True)
    names = set()
    for name, sections in PAGES:
        for _, _, ctl in sections:
            assert len(ctl) == 4, name
            names.update(p for p, w in ctl if p)
        bg = draw_page(name, sections)
        bg.save(os.path.join(assets, asset_name(name)), optimize=True)
        if a.preview:
            preview(name, sections, bg, a.preview)
    with open(os.path.join(PROJ, "ui.json"), "w") as f:
        json.dump(ui_json(), f, indent=2)
        f.write("\n")
    print("ui.json: %d pages, %d controls; backgrounds in assets/" % (len(PAGES), len(names)))


if __name__ == "__main__":
    main()
