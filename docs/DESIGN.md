# Juicez design notes

## The strip of sixteen replaces the display window (0.3.0, second pass, 2026-12-14)

The owner on the first 0.3.0 pages: FILTER and DCO are fine, the pages with the screen are "really ugly, the screen
looks terrible"; make them more appealing, keep the same control, resemble the original.

- The original has no screen. Its panel is known by one line of sixteen lamp buttons just over the keys, coloured legend
  rows above them, and group keys on the left with a thick leader line to each row. SEQ and PATCH now are that panel,
  seen whole (plate kinds `synth`, 4 rows of controls, and `synth3`, 3 rows): red band with the section names, four
  Q-Link columns, the slot, the rows, the buttons, the red line, the keys.
- One mechanism for both pages: sixteen Buttons inside one component per group of sixteen, each shown by
  `RangedEnabling` on the parameter (Seq Step 1-128, Patch 1-512). Group keys are Buttons on the same parameter.
  Factory places are 64 = groups A to D of 16, as on the original; E to H are the first 64 imports.
- The legend row of the group shown stays lit, the others are dimmed (`strip_rows_<g>.png`, cut from two renders,
  `plate_seq.png` and `plate_seq_b.png`, because two groups share a row).
- The slot holds live text only: the picked step's notes + sixteen cells (SEQ), the patch name + its source (PATCH).
- The running bar is a 17-frame film strip on the display-only parameter Seq Head, reported with audioMasterAutomate at
  most 10 times a second. The first pass asked for a display update on every step, which rebuilds the whole page.
- Parameters: 9 appended (Seq Line 9-16, Seq Head), 105 in all. Seq Line 1-8 changed from list lines to cells.
- A step picked past the end fills the gap with rests (up to 16), since the buttons invite it.
- SEQ's Q-Link banks were regrouped: SEQUENCER / STEP / PITCH / EDIT. The other pages' banks did not change.
- Lone buttons (PLAY too) stand on the knobs' axis with name and value beside them, like a knob. The value of a button
  row moved from the far right to beside the row's name.

## Programmer pages, step editor, patch library (0.3.0, first pass, 2026-12-14; its SEQ / PATCH look is replaced, see above)

The owner's ask: keep the 0.2.0 UI, and make everything the JX-3P's programmer can change controllable, to the
feature level of the Retroaktiv PG-2K programmer; show the sequencer's notes and add an editor; a patch menu; load the
original's SysEx so old patches play.

- FILTER, DCO and PLAY did not change (plates, Q-Link banks). Three tabs are appended: MOD (prog plate), SEQ and PATCH
  (front-panel plate under a display window in place of the instrument's picture).
- 49 parameters appended after Seq Tie (96 in all). Display-only parameters (Seq Line 1-8, Seq Info, Patch Info) carry
  live text that the plugin rewrites; the skin binds Labels to them. The plugin refreshes the display at most 8 times
  a second and not in the 2 s after an open or state load (preset_report_check counts UpdateDisplay calls).
- Action buttons (PREV, NEXT, GENERATE, +1, -1, REST, INSERT...) are toggle Buttons that never light: each press flips
  the parameter, and the plugin acts on any change. After a reset (preset pick, state load) the plugin re-reads every
  button's value first, or a pick that wrote a button would fire it.
- The patch "menu" is the Patch knob plus PREV / NEXT, with the name in the display window. The MPC's menu overlay
  draws no text for third-party plugins (see 0.2.0 below).
- Sequencer and Chord have text the plugin writes ("PLAY 16", "ON C E G"), so they get no replacementStrings.
- SEQ shows Sequencer and Seq Rate again (also on PLAY): their pictures and components are named with a page prefix.
- PG-2K features covered: patch generator with categories, init patch, chord mode, assign routes, PW / PWM, a second
  envelope, velocity routing, key assign modes, step editor, SysEx librarian (read only). Not covered: multi-unit
  poly chaining, MIDI / SysEx out (plugins cannot send MIDI), writing patches back.
- Formats: the JX-3P tone record (21 bytes, bytes 4-24 of the 26-byte tape record) from the Phaysis tape-dump notes;
  the Tauntek firmware's 1351-byte bank inferred from its size (7 framing bytes + 32 x 42 nibbles), read with every
  header length and both nibble orders and kept only if all tones are valid. Sequence SysEx (1799 bytes) is not read.
  The tape decoder is tested on synthesized tape only.
- Sound change: the pulse wave carried a DC offset in 0.2.0 (added instead of removed); 0.3.0 centres it.


## Face (0.2.0, 2026-12-14)

The owner's ask: "overhaul the Juicez synth. This synth should resemble Roland's JX-3P synthesizer and its
programmer", with a three-quarter photo of the instrument. 0.1.0 had a placeholder layout (SDK kit controls on dark
cards). 0.2.0 is a skin-only pass by the 3D route (handbook `references/pedal-3d-process.md`): parameters, order,
presets, sound and the Q-Link banks of each page are unchanged.

Reference pictures are in `<sdk>/briefs/Juicez-ref/` (the owner's photo and a browser screenshot of a straight-on
photo of the programmer). They are for study only and are never shipped.

| Part | The real thing | Ours |
|---|---|---|
| Programmer box | black textured steel, wider than deep, brick-red band top and bottom, section names in the top band | the same, as a Blender box with the print projected on its top; four sections of four per page |
| Small knobs | black ribbed body, spun aluminium cap, eleven printed lines fanning out, "0" and "10" | modelled the same; a film strip draws only the pointer (dark line on the cap, white mark on the shoulder) |
| Selector knobs | larger, the choices printed round them (feet, wave shapes) | the same, one film-strip frame per position; wave shapes are drawn, not copied |
| Slide switches | small ribbed light caps in black slots, legends beside them | rendered up and down as screen patches (Button on / off pictures) |
| Name block | red flag, maker's logo, model name in outlined block letters | red flag, the Greasy.wtf mark, JUICEZ and the page name in our own outlined letters (blur-and-threshold on Archivo Black) |
| Synth front panel | black, red line, rows of grey lamp buttons under green / blue / red / white strips | PLAY: one column per colour (VOICE green, KEYS bone, ARPEGGIO blue, SEQUENCER red) |
| Whole instrument | black slab, red lines, 61 keys, programmer on the right shoulder | the picture at the top of PLAY: original low-poly model, 61 keys, our name on the panel |

Our spin: the programmer sits on the synth, so the red line and the backs of the keys show under it on FILTER and DCO.
No maker's name, logo, artwork or lettering is used.

Choices:
- The real programmer has two rows of knobs. Ours has four rows, because a Q-Link bank is a column of four (house
  rule). Each section is one bank. The camera tilts 13 degrees, so sections lean a few pixels; cells are 20 flat
  pixels apart so the tall Q-Link frames do not overlap.
- Values are live text beside each control (the real programmer shows none). MPC text height counts the line, so 24
  gives letters about 17 px tall.
- Arp, Arp Rate, Seq Rate and Arp Octaves are button rows. 0.1.0 used the native menu overlay, which draws no text
  for third-party plugins on MPC 3.10.
- The real programmer has an LFO and an ENV switch for each DCO. 0.2.0 kept only the "DCO Mod To" switch; 0.3.0
  adds the four switches on the MOD page and keeps "DCO Mod To" on the DCO page (DCO-2 still keeps DCO-1 steady).
- No BENT page yet.

Files: `tools/panel_geom.py` (positions, shared), `tools/panel_paint.py` (prints), `tools/render_plates.py` (Blender
bake to `tools/chassis/`), `tools/make_skin.py` (live parts, TUI.json, Q-Links.json, previews).
