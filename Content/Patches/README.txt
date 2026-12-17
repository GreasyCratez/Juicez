JUICEZ - JX-3P PATCH FILES
==========================

Put JX-3P patch files in this folder (Content/Patches inside the "GreasyCratez - VST - Juicez" folder on your MPC
drive), then load Juicez again. They appear on the PATCH page after the 80 factory places: turn the Patch knob or tap
NEXT. Each patch is named by its place on the instrument and its file, for example "C-11 mybank".

Juicez reads:

  .syx   SysEx patch banks from JX-3P MIDI retrofit firmware (the 1351-byte, 32-patch bank dump) and similar
         nibble-packed banks, including 64-patch MKS-30-size banks. One file may hold several dumps.
  .bin   raw patch data: 26-byte tape records or 21-byte tone records, one after another.
  .wav   a recording of the JX-3P's tape SAVE (the cassette dump), mono or stereo, any sample rate.
         Record it clean and not too loud, and trim it to the dump itself (files over 24 MB are skipped). Records that fail
         their checksum are skipped.

Notes:
  - Up to 448 imported patches are listed. Files are read once, when Juicez loads.
  - A JX-3P patch sets the whole sound, so it plays as it did on the instrument: everything the file holds, and
    Juicez's own extras (pulse width, PWM, envelope 2, voice mode, glide, drift, velocity) back to plain settings.
    Volume, bender, hold, transpose, the arpeggiator, the sequencer and the two assigns stay as they are.
  - Sequence dumps (the 1799-byte sequence SysEx) and other programmers' own formats are not read.
  - No patches from the original instrument come with Juicez.
