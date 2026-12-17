#!/usr/bin/env python3
"""panel_paint.py - paints the flat prints that render_plates.py lays on the 3D parts (python tools/panel_paint.py).

  chassis/print_filter.png, print_dco.png   the programmer's top: red bands, section names, scales, legends, name block
  chassis/print_mod.png                     the programmer's third page (0.3.0)
  chassis/print_play.png                    the synth's front panel: strips, legends, scales
  chassis/print_seq.png, print_patch.png    the front panel seen whole, with the strip of sixteen (_b: its second legend numbers)
  chassis/print_hero.png                    the small instrument in the PLAY page's picture: its panel print

Everything is drawn from code in the style of an early-80s programmer box (white print on black steel, a brick-red
band top and bottom, outlined block letters). No maker's logo, name or artwork is used. Positions: panel_geom.py.
"""
import math
import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel_geom as G  # noqa: E402

OUT = os.path.join(HERE, "chassis")
FONTS = os.path.join(HERE, "fonts")
SS = 2                                  # the prints are twice the screen's resolution

STEEL = (17, 17, 18)
INK = (236, 236, 231)
BRICK = (184, 52, 34)
DIM = (150, 150, 146)


def font(size, bold=True, black=False):
    name = "ArchivoBlack-Regular.ttf" if black else ("BarlowSemiCondensed-SemiBold.ttf" if bold else "BarlowSemiCondensed-Medium.ttf")
    return ImageFont.truetype(os.path.join(FONTS, name), int(round(size * SS)))


def P(*v):
    return [x * SS for x in v] if len(v) > 1 else v[0] * SS


def outlined(text, height, track=0.04):
    """Block letters as three bands, outline / gap / inline, like the name on an 80s front panel. Returns an L mask."""
    k = 4
    f = ImageFont.truetype(os.path.join(FONTS, "ArchivoBlack-Regular.ttf"), int(height * SS * k * 1.02))
    pad = int(height * SS * k * 0.22)
    widths = [f.getlength(ch) for ch in text]
    gap = height * SS * k * track
    w = int(sum(widths) + gap * (len(text) - 1)) + 2 * pad
    h = int(height * SS * k * 1.05) + 2 * pad
    m = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(m)
    x = pad
    for ch, wch in zip(text, widths):
        d.text((x, h // 2), ch, font=f, fill=255, anchor="lm")
        x += wch + gap
    u = max(3, int(height * SS * k * 0.050)) | 1

    # grow / shrink by blur-and-threshold (a box blur of radius n reaches n pixels; fast at any size)
    def grow(img, n):
        return img.filter(ImageFilter.BoxBlur(n / 2.0)).point(lambda v: 255 if v > 6 else 0)

    def shrink(img, n):
        return img.filter(ImageFilter.BoxBlur(n / 2.0)).point(lambda v: 255 if v > 249 else 0)

    outer = grow(m, 2 * u)
    ring = ImageChops.subtract(outer, shrink(outer, 2 * u))
    inline = ImageChops.subtract(shrink(m, u), shrink(m, 3 * u))
    both = ImageChops.lighter(ring, inline)
    both = both.crop(both.getbbox())
    return both.resize((max(1, both.width // k), max(1, both.height // k)), Image.LANCZOS)


def stamp(im, mask, x, y, col=INK, anchor="lt"):
    if anchor[0] == "m":
        x -= mask.width // 2
    elif anchor[0] == "r":
        x -= mask.width
    if anchor[1] == "m":
        y -= mask.height // 2
    im.paste(Image.new("RGB", mask.size, col), (int(x), int(y)), mask)


def glyph(d, name, cx, cy, col=INK, s=1.0):
    """A little waveform, centred on (cx, cy), in flat pixels."""
    w, h = 11 * s, 5 * s
    if name == "saw":
        pts = [(-w, h), (0, -h), (0, h), (w, -h), (w, h)]
    elif name == "pulse":
        pts = [(-w, h), (-w, -h), (-w * 0.55, -h), (-w * 0.55, h), (w * 0.2, h), (w * 0.2, -h), (w * 0.65, -h), (w * 0.65, h), (w, h)]
    elif name == "square":
        pts = [(-w, h), (-w, -h), (0, -h), (0, h), (w, h), (w, -h)]
    elif name == "env":
        pts = [(-w, h), (-w * 0.5, -h), (0, 0), (w * 0.5, 0), (w, h)]
    else:                                                            # sine
        pts = [(-w + 2 * w * i / 24.0, -h * math.sin(math.tau * i / 24.0)) for i in range(25)]
    d.line([(P(cx + x), P(cy + y)) for x, y in pts], fill=col, width=int(1.7 * SS), joint="curve")


def legend(d, text, cx, cy, size=12.5, col=INK, anchor="mm"):
    if text.startswith("~"):
        glyph(d, text[1:], cx + (0 if anchor[0] == "m" else (12 if anchor[0] == "l" else -12)), cy, col)
    else:
        d.text((P(cx), P(cy)), text, font=font(size), fill=col, anchor=anchor)


def scale(d, kx, ky, r_px, ends=("0", "10"), bipolar=False):
    """Eleven lines fanning out round a small knob, thicker toward the rim, with the end marks under them."""
    r0, r1 = r_px + 6, r_px + 6 + r_px * 0.5
    for i in range(11):
        a = math.radians(-G.SWEEP / 2 + G.SWEEP * i / 10.0)
        sx, sy = math.sin(a), -math.cos(a)
        wd = 2.6 if i in (0, 5, 10) else 1.7
        col = BRICK if (bipolar and i == 5) else INK
        d.line([(P(kx + r0 * sx), P(ky + r0 * sy)), (P(kx + r1 * sx), P(ky + r1 * sy))], fill=col, width=int(wd * SS))
    a = math.radians(G.SWEEP / 2)
    ex, ey = (r1 + 3) * math.sin(a), (r1 + 7) * -math.cos(a)
    d.text((P(kx - ex), P(ky + ey)), ends[0], font=font(11.5), fill=INK, anchor="mm")
    d.text((P(kx + ex), P(ky + ey)), ends[1], font=font(11.5), fill=INK, anchor="mm")


def selector(d, kx, ky, r_px, names):
    """The choices of a selector knob, printed round it with a dot at each position."""
    for a_deg, name in zip(G.sel_angles(len(names)), names):
        a = math.radians(a_deg)
        sx, sy = math.sin(a), -math.cos(a)
        dr = r_px + 8
        d.ellipse([P(kx + dr * sx - 1.8), P(ky + dr * sy - 1.8), P(kx + dr * sx + 1.8), P(ky + dr * sy + 1.8)], fill=INK)
        tr = r_px + 17
        anchor = "mb" if abs(a_deg) < 12 else ("rb" if a_deg < 0 else "lb")
        legend(d, name, kx + tr * sx + (0 if anchor == "mb" else (-1 if a_deg < 0 else 1)), ky + tr * sy + 2, 12.5, INK, anchor)


def label(d, text, x, y, size=17.5):
    d.text((P(x), P(y)), text, font=font(size), fill=INK, anchor="lm")


def controls_print(d, plate, sections):
    for c, (_, _, ctls) in enumerate(sections):
        for r, ctl in enumerate(ctls):
            if not ctl:
                continue
            _, kind, text, opt = ctl
            kx, ky = G.knob_xy(plate, c, r, kind == "sel", opt.get("dx", 0))
            tx = G.text_x(plate, c)
            rad = G.knob_size(plate, kind, opt)[0] * G.PPU
            if kind in ("knob", "step"):
                scale(d, kx, ky, rad, opt.get("ends", ("0", "10")), opt.get("bipolar", False))
                label(d, text, tx, ky - 15)
            elif kind == "sel":
                selector(d, kx, ky, rad, opt["legend"])
                label(d, text, tx + 6 + opt.get("dx", 0), ky - 4)
            elif kind == "slide":
                up, down = opt["legend"]
                lx = kx + 22
                d.text((P(lx), P(ky - 17)), up, font=font(13), fill=INK, anchor="lm")
                d.text((P(lx), P(ky + 17)), down, font=font(13), fill=INK, anchor="lm")
                if opt.get("glyph"):
                    glyph(d, "env", kx - 30, ky - 17, INK, 0.8)
                    d.line([(P(kx - 39), P(ky + 12)), (P(kx - 34.5), P(ky + 22)), (P(kx - 30), P(ky + 17)),
                            (P(kx - 25.5), P(ky + 17)), (P(kx - 21), P(ky + 12))], fill=INK, width=int(1.5 * SS), joint="curve")
                label(d, text, tx, ky - 15)
            elif kind == "buttons":
                rects = G.button_rects(plate, c, r, len(opt["caps"]))
                colour = sections[c][1]
                if len(rects) == 1:
                    label(d, text, tx, ky - (15 if opt.get("note") or opt.get("toggle") else 3))
                    if opt.get("note"):
                        d.text((P(tx), P(ky + 8)), opt["note"], font=font(14.5, bold=False), fill=DIM, anchor="lm")
                else:
                    d.text((P(rects[0][0]), P(rects[0][1] - G.STRIP_H - 14)), text.upper(), font=font(13), fill=INK, anchor="lm")
                for (x0, y0, x1, _), cap in zip(rects, opt["caps"]):
                    d.rectangle([P(x0), P(y0 - G.STRIP_H - 4), P(x1) - 1, P(y0 - 4)], fill=colour)
                    size = 11 if len(cap) < 5 or (x1 - x0) > 50 else 9.6
                    d.text((P((x0 + x1) / 2.0), P(y0 - 4 - G.STRIP_H / 2.0) - 1), cap, font=font(size),
                           fill=(12, 12, 13) if colour == G.BONE else (250, 250, 247), anchor="mm")


def prog_print(page, sections):
    im = Image.new("RGB", (G.PROG_W * SS, G.PROG_H * SS), STEEL)
    d = ImageDraw.Draw(im)
    d.rectangle(P(*G.BAND_TOP), fill=BRICK)
    d.rectangle(P(*G.BAND_BOT), fill=BRICK)
    band_cy = (G.BAND_TOP[1] + G.BAND_TOP[3]) / 2.0
    for c, (title, _, _) in enumerate(sections):
        x0 = G.PROG_COL_X[c]
        d.text((P(x0 + G.PROG_COL_W / 2.0), P(band_cy) - 1), title, font=font(19, black=True), fill=INK, anchor="mm")
        if c:
            d.line([(P(x0 - 1), P(60)), (P(x0 - 1), P(518))], fill=INK, width=int(1.5 * SS))
    lx0, ly0, lx1, ly1 = G.LOGO_BOX
    d.line([(P(lx0 - 8), P(60)), (P(lx0 - 8), P(518))], fill=INK, width=int(1.5 * SS))
    d.text((P((lx0 + lx1) / 2.0), P(band_cy) - 1), "PROGRAMMER", font=font(15, black=True), fill=INK, anchor="mm")
    controls_print(d, "prog", sections)
    # the name block: a red flag, our mark, the name and the page in outlined block letters
    cx = (lx0 + lx1) / 2.0
    d.polygon([(P(lx0 + 40), P(ly0 + 14)), (P(lx1 - 2), P(ly0 + 14)), (P(lx1 - 34), P(ly0 + 50)), (P(lx0 + 8), P(ly0 + 50))], fill=BRICK)
    d.text((P(lx1 - 4), P(ly0 + 66)), "Six-Voice Synthesizer", font=font(13.5), fill=INK, anchor="rm")
    gc_mark.stamp(im, P(lx0 + 14), P(ly0 + 86), P(160), INK)
    name = outlined("JUICEZ", 37)
    stamp(im, name, P(cx), P(ly0 + 206), INK, "mm")
    big = outlined(page if page != "FILTER" else "VCF", 76)
    if big.width > P(184):
        big = big.resize((P(184), int(big.height * P(184) / big.width)), Image.LANCZOS)
    stamp(im, big, P(cx), P(ly0 + 300), INK, "mm")
    d = ImageDraw.Draw(im)
    d.line([(P(lx0 + 6), P(ly0 + 366)), (P(lx1 - 2), P(ly0 + 366))], fill=INK, width=int(1.2 * SS))
    notes = ["Each section is one", "Q-Link column,", "top knob = top control.", "Touch a control", "to select its section."]
    for i, t in enumerate(notes):
        d.text((P(lx0 + 6), P(ly0 + 384 + i * 16.5)), t, font=font(13, bold=False), fill=DIM, anchor="lm")
    d.text((P(G.BAND_BOT[0] + 10), P((G.BAND_BOT[1] + G.BAND_BOT[3]) / 2.0) - 1), "GREASYCRATEZ   •   JUICEZ SIX-VOICE POLYPHONIC SYNTHESIZER   •   MADE FOR MPC",
           font=font(11), fill=(250, 226, 214), anchor="lm")
    x0, y0, x1, y1 = G.BOX
    return im.crop((P(x0), P(y0), P(x1), P(y1)))


def deck_print(page, sections):
    im = Image.new("RGB", (G.DECK_W * SS, G.DECK_H * SS), (19, 19, 20))
    d = ImageDraw.Draw(im)
    d.rectangle(P(*G.DECK_BAND), fill=BRICK)
    d.rectangle([P(G.DECK_BAND[0]), P(G.DECK_LINE_Y[0]), P(G.DECK_BAND[2]), P(G.DECK_LINE_Y[1])], fill=BRICK)
    cy = (G.DECK_BAND[1] + G.DECK_BAND[3]) / 2.0
    for c, (title, _, _) in enumerate(sections):
        x0 = G.DECK_COL_X[c]
        d.text((P(x0 + 12), P(cy) - 1), title, font=font(15, black=True), fill=INK, anchor="lm")
        if c:
            d.line([(P(x0 - 1), P(40)), (P(x0 - 1), P(394))], fill=(120, 120, 117), width=int(1.2 * SS))
    controls_print(d, "deck", sections)
    # the first free cell carries our mark (on PLAY: the one under HOLD)
    free = [(c, r) for c, (_, _, ctls) in enumerate(sections) for r, ctl in enumerate(ctls) if ctl is None]
    if free:
        c, r = free[0]
        gc_mark.stamp(im, P(G.DECK_COL_X[c] + 14), P(G.DECK_ROW_Y[r] - 30), P(150), INK)
    return im


def synth_print(page, plate, sections, bank=0):
    """The front panel seen whole: band, four columns, the strip of sixteen. bank 0 / 1: which of each row's two
    groups the legend numbers show (the skin swaps them as the strip pages)."""
    top, bottom = G.SYN_PANEL_Y
    im = Image.new("RGB", (G.SCREEN_W * SS, G.SCREEN_H * SS), (17, 17, 18))
    d = ImageDraw.Draw(im)
    d.rectangle([0, P(G.SYN_BAND[0]), im.width, P(G.SYN_BAND[1])], fill=BRICK)
    d.rectangle([0, P(G.SYN_LINE_Y[0]), im.width, P(G.SYN_LINE_Y[1])], fill=BRICK)
    cy = sum(G.SYN_BAND) / 2.0
    for c, (title, _, _) in enumerate(sections):
        x0 = G.DECK_COL_X[c]
        d.text((P(x0 + 12), P(cy) - 1), title, font=font(17, black=True), fill=INK, anchor="lm")
        if c:
            d.line([(P(x0 - 1), P(48)), (P(x0 - 1), P(376))], fill=INK, width=int(1.3 * SS))
    d.text((P(1244), P(cy) - 1), "JUICEZ", font=font(17, black=True), fill=INK, anchor="rm")
    controls_print(d, plate, sections)
    if page == "SEQ":                              # the free cell under the sequencer's Gate carries our mark (0.4.0)
        gc_mark.stamp(im, P(G.DECK_COL_X[0] + 34), P(G.SYN_ROW_Y[3] - 30), P(200), INK)
        d = ImageDraw.Draw(im)
    # legend rows
    ink_on = {G.BONE: (14, 14, 15)}
    colours = (G.GREEN, G.BLUE, G.RED, G.BONE)
    for k, col in enumerate(colours):
        _, y0, _, y1 = G.row_rect(k)
        first = (2 * k + bank) * 16
        for i in range(16):
            x = G.strip_x(i)
            d.rectangle([P(x - 1), P(y0), P(x + G.STRIP_W + 1) - 1, P(y1 - 1) - 1], fill=col)
            d.text((P(x + G.STRIP_W / 2.0), P((y0 + y1) / 2.0 - 0.5) - 1), str(first + i + 1), font=font(12.5),
                   fill=ink_on.get(col, (250, 250, 247)), anchor="mm")
    # group keys: a tag on each, a thick line from each pair to its row
    names = G.STRIP[page][2]
    rects = G.group_rects()
    for i, (x0, _, x1, _) in enumerate(rects):
        col = colours[i // 2]
        d.rectangle([P(x0), P(G.GROUP_TAG_Y[0]), P(x1) - 1, P(G.GROUP_TAG_Y[1])], fill=col)
        d.text((P((x0 + x1) / 2.0), P(sum(G.GROUP_TAG_Y) / 2.0) - 1), names[i], font=font(13), fill=ink_on.get(col, (250, 250, 247)), anchor="mm")
        if i % 2 == 0:
            xm = (x1 + rects[i + 1][0]) / 2.0
            d.rectangle([P(x1) - 1, P(G.GROUP_TAG_Y[0]), P(rects[i + 1][0]) + 1, P(G.GROUP_TAG_Y[0] + 3)], fill=col)
            _, y0, _, y1 = G.row_rect(i // 2)
            ym = (y0 + y1 - 1) / 2.0
            d.line([(P(xm), P(G.GROUP_TAG_Y[0] + 2)), (P(xm), P(ym)), (P(G.STRIP_X0 - 2), P(ym))], fill=col, width=int(5 * SS), joint="curve")
    full = Image.new("RGB", (im.width, P(bottom - top)), (17, 17, 18))
    full.paste(im.crop((0, 0, im.width, P(bottom))), (0, P(-top)))
    return full


def hero_print():
    """The little instrument's panel, 97 x 16.5 cm at 20 px a cm: band, name, bender block, the strip of buttons."""
    k = 20
    w, h = 97 * k, int(16.5 * k)
    im = Image.new("RGB", (w, h), (15, 15, 16))
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, w, int(1.5 * k)], fill=BRICK)
    d.rectangle([0, h - int(0.35 * k), w, h], fill=BRICK)
    f = ImageFont.truetype(os.path.join(FONTS, "BarlowSemiCondensed-SemiBold.ttf"), 13)
    for x, t in ((6, "L"), (9, "R"), (14, "PHONES"), (24, "PEDAL"), (33, "HOLD"), (44, "SEQ TRIG IN"), (58, "MIDI"), (66, "PROGRAMMER")):
        d.text((x * k, int(0.75 * k)), t, font=f, fill=(60, 12, 8), anchor="lm")
    name = outlined("JUICEZ", 2.3 * k / SS)
    stamp(im, name, int(3.2 * k), int(2.6 * k))
    f2 = ImageFont.truetype(os.path.join(FONTS, "BarlowSemiCondensed-SemiBold.ttf"), 15)
    for i, t in enumerate(("SIX-VOICE", "POLYPHONIC", "SYNTHESIZER")):
        d.text((int(11.2 * k), int((5.9 + i * 0.85) * k)), t, font=f2, fill=INK, anchor="lm")
    d.rectangle([int(3.0 * k), int(11.6 * k), int(17.5 * k), int(13.6 * k)], fill=(34, 104, 196))        # bender block
    d.text((int(4.0 * k), int(12.6 * k)), "PITCH BENDER", font=f2, fill=INK, anchor="lm")
    for x in (21.0, 22.2, 23.4):                                                                     # slider slots
        d.rectangle([int(x * k), int(5.2 * k), int((x + 0.35) * k), int(9.6 * k)], fill=(4, 4, 4))
    # the strip: rows of coloured legends over grey buttons, with white leader lines
    x0 = 36.0
    for row, col in enumerate((G.GREEN, G.BLUE, G.RED)):
        for i in range(16):
            xx = x0 + i * 1.55
            d.rectangle([int(xx * k), int((6.2 + row * 0.95) * k), int((xx + 1.35) * k), int((6.95 + row * 0.95) * k)], fill=col)
    for i in range(16):
        xx = x0 + i * 1.55
        d.rectangle([int(xx * k), int(9.5 * k), int((xx + 1.35) * k), int(10.2 * k)], fill=(224, 224, 220))
    for i, col in enumerate((G.GREEN, G.BLUE, G.RED)):
        xx = x0 - 6.2 + i * 1.5
        d.line([(int(xx * k), int(11.4 * k)), (int(xx * k), int((6.6 + i * 0.95) * k)), (int((x0 - 0.3) * k), int((6.6 + i * 0.95) * k))],
               fill=col, width=5)
    for xx in (27.0, 31.5, 36.0, 44.0, 49.5):
        d.line([(int(xx * k), int(2.4 * k)), (int(xx * k), int(4.9 * k))], fill=INK, width=2)
    return im


def main():
    os.makedirs(OUT, exist_ok=True)
    for page, plate, sections in G.PAGES:
        if plate == "prog":
            prog_print(page, sections).save(os.path.join(OUT, "print_%s.png" % page.lower()))
        elif plate.startswith("synth"):
            for bank in (0, 1):
                synth_print(page, plate, sections, bank).save(os.path.join(OUT, "print_%s%s.png" % (page.lower(), "_b" if bank else "")))
        else:
            deck_print(page, sections).save(os.path.join(OUT, "print_%s.png" % page.lower()))
    hero_print().save(os.path.join(OUT, "print_hero.png"))
    print("prints written to " + OUT)


if __name__ == "__main__":
    main()
