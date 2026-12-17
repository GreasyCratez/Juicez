"""panel_geom.py - where everything sits on Juicez's six pages. No imports: the print painter (panel_paint.py),
the Blender bake (render_plates.py) and the skin (make_skin.py) all read this one file, so they cannot drift apart.

Positions are "flat pixels": the page as if you looked straight down at it, 1280 wide. The Blender camera is tilted a
little, so the baked plate differs by a few pixels; the bake writes the true screen positions to chassis/anchors.json.
World units for Blender: 100 flat pixels = 1 unit, x right, y away from the player, z up.

FILTER and DCO are the programmer: a black steel box with a red band top and bottom, sitting on the synth behind the
keys. MOD (0.3.0) is a third programmer page with what the real programmer could reach that the first two did not
show (per-DCO LFO / ENV switches) and the later programmers' extras (pulse width, PWM, a second envelope, key assign).
PLAY is the synth's own front panel (the plate under a picture of the whole instrument). SEQ and PATCH are that front
panel seen whole, like the original's: the red band, four columns of controls, and above the keys the strip of sixteen
lamp buttons under its coloured legend rows.

Control kinds:
  knob     small knob, turns through 300 degrees
  step     the same knob with one film-strip frame per step (integer parameters)
  sel      large selector knob, one position per choice, the choices printed round it
  slide    two-position slide switch (up / down)
  buttons  a row of panel buttons with a lamp each, one per choice (or a single on / off button);
           "momentary": an action button (each press changes the parameter, the plugin acts on the change), no lamp
"""

PPU = 100.0
SCREEN_W, SCREEN_H = 1280, 628

# ---- the programmer pages -------------------------------------------------------------------------------------------
PROG_W, PROG_H = 1280, 628
BOX = (16, 6, 1264, 558)            # the box's top face, flat pixels (x0, y0, x1, y1)
BOX_H = 0.50                        # its height, world units
BAND_TOP = (26, 16, 1254, 46)       # red band with the section names
BAND_BOT = (26, 530, 1254, 546)
PROG_COL_X = [30, 285, 540, 795]    # left edge of each section
PROG_COL_W = 255
PROG_ROW_Y = [113, 231, 349, 467]   # centre line of each row
PROG_ROW_H = 118
PROG_KNOB_DX = 66                   # knob centre, from the section's left edge
PROG_TEXT_DX = 132                  # the label and the value start here
LOGO_BOX = (1062, 56, 1250, 522)    # the name block on the right
RED_LINE_Y = (576, 582)             # the red line on the synth, in front of the box
KEYS_Y = 596                        # the back edge of the keys

# ---- the PLAY page --------------------------------------------------------------------------------------------------
HERO_H = 214                        # the picture of the instrument, top of the page
DECK_W, DECK_H = 1280, 414          # the front-panel plate under it
DECK_BAND = (22, 10, 1258, 30)
DECK_LINE_Y = (402, 406)
DECK_COL_X = [30, 335, 640, 945]
DECK_COL_W = 305
DECK_ROW_Y = [80, 168, 256, 344]
DECK_ROW_H = 88
DECK_KNOB_DX = 52
DECK_TEXT_DX = 104
BTN_H = 30                          # a panel button
BTN_GAP = 5
BTN_MAX_W = 62
BTN_ROW_W = 283                     # room for a row of buttons
STRIP_H = 13                        # the coloured strip over each button

# ---- the SEQ and PATCH pages: the whole front panel of the synth, down to its keys -------------------------------------
SYN_PANEL_Y = (-40, 565)            # the panel runs out of the picture at the top and the sides
SYN_BAND = (8, 34)
SYN_LINE_Y = (549, 556)             # the red line at the panel's front edge
SYN_KEYS_Y = 574
SYN_ROW_Y = [84, 168, 252, 336]     # four controls a column (SEQ)
SYN3_ROW_Y = [97, 207, 317]         # three controls a column (PATCH)

KNOB_R = 0.25                       # small knob radius, world units
KNOB_H = 0.40
DECK_KNOB_R = 0.21                  # the PLAY page's rows are lower, so its knobs are a little smaller
DECK_KNOB_H = 0.34
SEL_DY = 7                          # a selector sits this much under the row's centre line: its choices are printed over it
SEL_R = 0.33                        # selector knob
SEL_H = 0.48
SWEEP = 300.0                       # degrees a knob turns
SEL_STEP = {2: 60.0, 3: 44.0, 4: 36.0}   # degrees between two selector positions, by number of positions
SLIDE_W, SLIDE_L, SLIDE_TRAVEL = 0.24, 0.62, 0.15

GREEN = (64, 176, 112)
BLUE = (58, 150, 214)
RED = (206, 52, 40)
BONE = (232, 230, 224)

# (page, kind of plate, [(section title, colour of its button strips, [controls top to bottom])])
# control: (parameter display name, kind, printed label, options)
PAGES = [
    ("FILTER", "prog", [
        ("VCF", None, [
            ("Cutoff", "knob", "Cutoff Freq", {}),
            ("Resonance", "knob", "Resonance", {}),
            ("HPF", "sel", "HPF", {"legend": ["0", "1", "2", "3"], "small": True}),
            ("Pitch Follow", "knob", "Pitch Follow", {}),
        ]),
        ("VCF MOD", None, [
            ("VCF Env", "knob", "ENV Mod", {}),
            ("VCF Env Pol", "slide", "ENV Polarity", {"up": 0, "legend": ("+", "-"), "glyph": "env"}),
            ("VCF LFO", "knob", "LFO Mod", {}),
            ("Velocity", "knob", "Velocity", {}),
        ]),
        ("ENVELOPE", None, [
            ("Attack", "knob", "Attack", {}),
            ("Decay", "knob", "Decay", {}),
            ("Sustain", "knob", "Sustain", {}),
            ("Release", "knob", "Release", {}),
        ]),
        ("VCA", None, [
            ("VCA Level", "knob", "Level", {}),
            ("VCA Mode", "slide", "Mode", {"up": 0, "legend": ("ENV", "GATE")}),
            ("Chorus", "slide", "Chorus", {"up": 1, "legend": ("ON", "OFF")}),
            ("Volume", "knob", "Volume", {}),
        ]),
    ]),
    ("DCO", "prog", [
        ("DCO-1", None, [
            ("Source Mix", "knob", "Source Mix", {"ends": ("DCO-1", "DCO-2")}),
            ("DCO1 Range", "sel", "Range", {"legend": ["16'", "8'", "4'"]}),
            ("DCO1 Wave", "sel", "Waveform", {"legend": ["~saw", "~pulse", "~square"]}),
            ("Cross Mod", "sel", "Cross Mod", {"legend": ["OFF", "SYNC", "METAL"]}),
        ]),
        ("DCO-2", None, [
            ("DCO2 Tune", "step", "Tune", {"steps": 25, "ends": ("-12", "+12"), "bipolar": True}),
            ("DCO2 Fine", "knob", "Fine Tune", {"ends": ("-", "+"), "bipolar": True}),
            ("DCO2 Range", "sel", "Range", {"legend": ["16'", "8'", "4'"]}),
            ("DCO2 Wave", "sel", "Waveform", {"legend": ["~saw", "~pulse", "~square", "NOISE"], "dx": 12}),
        ]),
        ("DCO MOD", None, [
            ("DCO LFO", "knob", "LFO", {}),
            ("DCO Env", "knob", "ENV", {}),
            ("DCO Env Pol", "slide", "ENV Polarity", {"up": 0, "legend": ("+", "-"), "glyph": "env"}),
            ("DCO Mod To", "slide", "Freq Mod", {"up": 0, "legend": ("BOTH", "DCO-2")}),
        ]),
        ("LFO", None, [
            ("LFO Rate", "knob", "Rate", {}),
            ("LFO Delay", "knob", "Delay Time", {}),
            ("LFO Wave", "sel", "Waveform", {"legend": ["~sine", "~square", "RND"]}),
            ("Mod Wheel", "knob", "Mod Wheel", {}),
        ]),
    ]),
    ("PLAY", "deck", [
        ("VOICE", GREEN, [
            ("Voice Mode", "buttons", "Voice Mode", {"caps": ["POLY", "UNISON", "SOLO"]}),
            ("Glide", "knob", "Glide", {}),
            ("Uni Detune", "knob", "Unison Detune", {}),
            ("Drift", "knob", "Drift", {}),
        ]),
        ("KEYS", BONE, [
            ("Transpose", "step", "Transpose", {"steps": 49, "ends": ("-24", "+24"), "bipolar": True}),
            ("Bend Range", "buttons", "Bender Range", {"caps": ["NARROW", "MID", "WIDE"]}),
            ("Hold", "buttons", "Hold", {"caps": ["HOLD"], "toggle": True}),
            None,
        ]),
        ("ARPEGGIO", BLUE, [
            ("Arp", "buttons", "Mode", {"caps": ["OFF", "UP", "DOWN", "U+D", "RND", "PLAY"]}),
            ("Arp Rate", "buttons", "Rate", {"caps": ["1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/8D"]}),
            ("Arp Octaves", "buttons", "Octaves", {"caps": ["1", "2", "3", "4"]}),
            ("Arp Gate", "knob", "Gate", {}),
        ]),
        # 0.4.0: the output stage, as on the original's front panel (Level and Brilliance) plus two extras. The
        # sequencer column that sat here lives on the SEQ page (Write Rest / Write Tie moved to its EDIT column).
        ("TONE", RED, [
            ("Volume", "knob", "Level", {}),
            ("Brilliance", "knob", "Brilliance", {"ends": ("-", "+"), "bipolar": True}),
            ("Circuit Mod", "knob", "Circuit Mod", {}),
            ("Condition", "knob", "Condition", {"ends": ("NEW", "OLD")}),
        ]),
    ]),
]


PAGES += [
    ("MOD", "prog", [
        ("DCO-1 MOD", None, [
            ("DCO1 LFO", "slide", "LFO Mod", {"up": 1, "legend": ("ON", "OFF")}),
            ("DCO1 ENV", "slide", "ENV Mod", {"up": 1, "legend": ("ON", "OFF")}),
            ("DCO1 PW", "knob", "Pulse Width", {"ends": ("50", "5")}),
            ("PWM Depth", "knob", "PWM Depth", {}),
        ]),
        ("DCO-2 MOD", None, [
            ("DCO2 LFO", "slide", "LFO Mod", {"up": 1, "legend": ("ON", "OFF")}),
            ("DCO2 ENV", "slide", "ENV Mod", {"up": 1, "legend": ("ON", "OFF")}),
            ("DCO2 PW", "knob", "Pulse Width", {"ends": ("50", "5")}),
            ("PWM Source", "sel", "PWM Source", {"legend": ["LFO", "ENV1", "ENV2"]}),
        ]),
        ("ENVELOPE 2", None, [
            ("ENV2 Attack", "knob", "Attack", {}),
            ("ENV2 Decay", "knob", "Decay", {}),
            ("ENV2 Sustain", "knob", "Sustain", {}),
            ("ENV2 Release", "knob", "Release", {}),
        ]),
        ("VCA / KEYS", None, [
            ("VCA Env", "slide", "VCA Env", {"up": 0, "legend": ("ENV-1", "ENV-2")}),
            ("LFO Sync", "slide", "LFO Sync", {"up": 0, "legend": ("FREE", "KEY")}),
            ("Vel Dest", "sel", "Velocity To", {"legend": ["BOTH", "VCF", "VCA"]}),
            ("Key Assign", "sel", "Key Assign", {"legend": ["POLY1", "ROT", "POLY2"]}),
        ]),
    ]),
    ("SEQ", "synth", [
        ("SEQUENCER", RED, [
            ("Sequencer", "buttons", "Sequencer", {"caps": ["OFF", "WRITE", "PLAY"]}),
            ("Seq Rate", "buttons", "Rate", {"caps": ["1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/8D"]}),
            ("Seq Gate", "knob", "Gate", {}),
            None,
        ]),
        ("STEP", GREEN, [
            ("Seq Step", "knob", "Step", {"ends": ("1", "128")}),
            ("Seq Edit", "buttons", "Step Edit", {"caps": ["EDIT"], "toggle": True}),
            ("Step Rest", "buttons", "Rest", {"caps": ["REST"], "momentary": True, "note": "silence this step"}),
            ("Step Tie", "buttons", "Tie", {"caps": ["TIE"], "momentary": True, "note": "hold the step before"}),
        ]),
        ("PITCH", BLUE, [
            ("Step Up", "buttons", "Semitone Up", {"caps": ["+1"], "momentary": True}),
            ("Step Down", "buttons", "Semitone Down", {"caps": ["-1"], "momentary": True}),
            ("Step Oct Up", "buttons", "Octave Up", {"caps": ["+12"], "momentary": True}),
            ("Step Oct Down", "buttons", "Octave Down", {"caps": ["-12"], "momentary": True}),
        ]),
        ("EDIT", BONE, [
            ("Step Insert", "buttons", "Insert", {"caps": ["INS"], "momentary": True, "note": "a copy of this step"}),
            ("Step Delete", "buttons", "Delete", {"caps": ["DEL"], "momentary": True, "note": "close the gap"}),
            ("Seq Rest", "buttons", "Write Rest", {"caps": ["REST"], "toggle": True}),
            ("Seq Tie", "buttons", "Write Tie", {"caps": ["TIE"], "toggle": True}),
        ]),
    ]),
    ("PATCH", "synth3", [
        ("PATCH", RED, [
            ("Patch", "knob", "Patch", {"ends": ("1", "512")}),
            ("Patch Prev", "buttons", "Previous", {"caps": ["PREV"], "momentary": True, "note": "skips empty places"}),
            ("Patch Next", "buttons", "Next", {"caps": ["NEXT"], "momentary": True, "note": "skips empty places"}),
        ]),
        ("GENERATOR", GREEN, [
            ("Gen Type", "step", "Type", {"steps": 10, "ends": ("ANY", "INIT")}),
            ("Generate", "buttons", "Generate", {"caps": ["NEW"], "momentary": True, "note": "a fresh patch"}),
            ("Chord", "buttons", "Chord Memory", {"caps": ["CHORD"], "toggle": True}),
        ]),
        ("ASSIGN 1", BLUE, [
            ("Assign1 Src", "step", "Source", {"steps": 6, "ends": ("OFF", "BRTH")}),
            ("Assign1 Dst", "step", "Destination", {"steps": 10, "ends": ("CUT", "RATE")}),
            ("Assign1 Amt", "knob", "Amount", {"ends": ("-", "+"), "bipolar": True}),
        ]),
        ("ASSIGN 2", BLUE, [
            ("Assign2 Src", "step", "Source", {"steps": 6, "ends": ("OFF", "BRTH")}),
            ("Assign2 Dst", "step", "Destination", {"steps": 10, "ends": ("CUT", "RATE")}),
            ("Assign2 Amt", "knob", "Amount", {"ends": ("-", "+"), "bipolar": True}),
        ]),
    ]),
]

# ---- the strip of sixteen (SEQ and PATCH) ----------------------------------------------------------------------------
# As on the original's panel: one line of lamp buttons just over the keys, coloured legend rows above them, and the
# group keys on their left with a thick leader line from each to its row. Ours pages 16 at a time through a parameter:
# eight group keys, two to a row. A slim smoked slot over the rows holds the live text.
SLOT = (30, 391, 1249, 427)
SLOT_SPLIT = 386                    # SEQ: the read-out is left of this, the sixteen cells right of it
ROWS_Y0, ROW_LEG_H = 435, 14        # four legend rows
STRIP_X0, STRIP_PITCH, STRIP_W = 397, 52, 47
STRIP_GROUP_GAP = 7                 # a little air after every fourth button
STRIP_BTN_Y = (498, 541)
GROUP_X0, GROUP_PITCH, GROUP_W = 31, 43.5, 39
GROUP_TAG_Y = (494, 507)
GROUP_BTN_Y = (511, 541)
STRIP = {                           # page: (parameter, its number of values, the group keys' names)
    "SEQ": ("Seq Step", 128, ["1", "2", "3", "4", "5", "6", "7", "8"]),
    "PATCH": ("Patch", 512, ["A", "B", "C", "D", "E", "F", "G", "H"]),
}
# live text in the slot: (parameter, x0, x1, font size, justification)
SLOT_TEXT = {
    "SEQ": [("Seq Info", 44, 380, 25.0, "left")],
    "PATCH": [("Patch", 46, 620, 33.0, "left"), ("Patch Info", 640, 1234, 23.0, "right")],
}


def strip_x(i):
    return STRIP_X0 + i * STRIP_PITCH + (i // 4) * STRIP_GROUP_GAP


def strip_rects():
    return [(strip_x(i), STRIP_BTN_Y[0], strip_x(i) + STRIP_W, STRIP_BTN_Y[1]) for i in range(16)]


def group_rects():
    return [(GROUP_X0 + i * GROUP_PITCH, GROUP_BTN_Y[0], GROUP_X0 + i * GROUP_PITCH + GROUP_W, GROUP_BTN_Y[1]) for i in range(8)]


def row_rect(k):
    """Legend row k, all sixteen segments."""
    return (STRIP_X0 - 1, ROWS_Y0 + k * ROW_LEG_H, strip_x(15) + STRIP_W + 1, ROWS_Y0 + (k + 1) * ROW_LEG_H)


SEQ_CELLS = ["Seq Line %d" % (i + 1) for i in range(16)]


def plate_size(kind):
    return (DECK_W, DECK_H) if kind == "deck" else (PROG_W, PROG_H)


def rows(kind):
    """(centre lines of the rows, height of a row) of a front-panel plate."""
    return {"deck": (DECK_ROW_Y, DECK_ROW_H), "synth": (SYN_ROW_Y, 84), "synth3": (SYN3_ROW_Y, 110)}[kind]


def world(kind, px, py):
    """Flat pixel on a plate -> world x, y."""
    w, h = plate_size(kind)
    return (px - w / 2.0) / PPU, (h / 2.0 - py) / PPU


def cell(kind, c, r):
    """Flat rectangle of one control's cell: (x0, y0, x1, y1)."""
    if kind == "prog":
        x0, cy, w, h = PROG_COL_X[c], PROG_ROW_Y[r], PROG_COL_W, PROG_ROW_H
    else:
        x0, cy, w, h = DECK_COL_X[c], rows(kind)[0][r], DECK_COL_W, rows(kind)[1]
    return (x0 + 10, cy - h // 2 + 3, x0 + w - 10, cy + h // 2 - 3)


def knob_xy(kind, c, r, sel=False, dx=0):
    if kind == "prog":
        return PROG_COL_X[c] + PROG_KNOB_DX + dx, PROG_ROW_Y[r] + (SEL_DY if sel else 0)
    return DECK_COL_X[c] + DECK_KNOB_DX, rows(kind)[0][r] - 4


def knob_size(kind, ctl_kind, opt):
    """(radius, height) of a control's knob in world units."""
    if kind != "prog":
        return DECK_KNOB_R, DECK_KNOB_H
    if ctl_kind == "sel" and not opt.get("small"):
        return SEL_R, SEL_H
    return KNOB_R, KNOB_H


def text_x(kind, c):
    return (PROG_COL_X[c] + PROG_TEXT_DX) if kind == "prog" else (DECK_COL_X[c] + DECK_TEXT_DX)


def button_rects(kind, c, r, n):
    """Flat rectangles of a row of n panel buttons in a deck cell."""
    if n == 1:                      # a lone button stands on the knobs' axis, its name beside it like a knob's
        x0, y0 = DECK_COL_X[c] + DECK_KNOB_DX - BTN_MAX_W // 2, rows(kind)[0][r] - 11
        return [(x0, y0, x0 + BTN_MAX_W, y0 + BTN_H + 2)]
    x0 = DECK_COL_X[c] + 12
    w = min(BTN_MAX_W, (BTN_ROW_W - BTN_GAP * (n - 1)) // n)
    y0 = rows(kind)[0][r] + 4
    return [(x0 + i * (w + BTN_GAP), y0, x0 + i * (w + BTN_GAP) + w, y0 + BTN_H) for i in range(n)]


def sel_angles(n):
    """Pointer angle (degrees, 0 = up, clockwise) of each position of an n-way selector."""
    return [(i - (n - 1) / 2.0) * SEL_STEP[n] for i in range(n)]


def controls():
    """Every control with its place: (page, kind of plate, column, row, parameter, kind, label, options)."""
    out = []
    for page, plate, sections in PAGES:
        for c, (_, _, ctls) in enumerate(sections):
            for r, ctl in enumerate(ctls):
                if ctl:
                    out.append((page, plate, c, r) + tuple(ctl))
    return out
