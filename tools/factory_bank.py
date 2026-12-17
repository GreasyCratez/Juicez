#!/usr/bin/env python3
"""Juicez factory bank (0.5.0): the source of src/juicez_presets.h.

    python tools/factory_bank.py            write src/juicez_presets.h from BANK (levels from LEVELS)
    python tools/factory_bank.py --level    also render every program, set Volume / VCA Level so all sit at the same
                                            short-term loudness (loudest 400 ms) with peaks under -3 dBFS, rewrite

150 programs: sixteen per PATCH group key A-H (1-128), then 129-150 on the Patch knob. Each program starts from Init (the parameter defaults) and lists what it
changes. The sounds recreate the character of well-known early-80s DCO polysynth programs (factory lists of the
two-DCO Rolands and the published sound-design recipes for them, see README "Factory programs"), programmed by ear
for this engine: no factory data was copied, and names carry no maker or product names.

Engine scales (0..127 knobs), so the numbers below can be read:
  Attack     1 ms * 2^(v/127*12):     40 = 14 ms, 60 = 50 ms, 70 = 100 ms, 80 = 190 ms, 90 = 360 ms, 100 = 0.7 s, 110 = 1.4 s, 120 = 2.6 s
  Decay/Rel  3 ms * 2^(v/127*11.7):   40 = 40 ms, 50 = 70 ms, 60 = 140 ms, 70 = 260 ms, 80 = 0.5 s, 90 = 0.9 s, 100 = 1.8 s, 110 = 3.4 s
  Cutoff     16 Hz * 2^(v/127*10.2):  40 = 150 Hz, 50 = 260, 60 = 450, 70 = 780, 80 = 1.4 k, 90 = 2.4 k, 100 = 4.2 k
  VCF Env    up to 9 octaves (linear); LFO rate 0.06 Hz * 2^(v/127*8.6): 20 = 0.15, 50 = 0.6, 60 = 1, 80 = 2.6, 96 = 5.4 Hz
  DCO2 Fine  (v-64)/63*50 cents: 72 = 6 c, 76 = 9.5 c, 80 = 13 c;  DCO LFO (v/127)^2*7 semitones: 16 = 11 c, 24 = 25 c
  PW         0 = 50 % (square), 65 = 27 %, 127 = 5 %;  ASSIGN amount 64 = none, 127 = full up, 0 = full down
  ASSIGN dst 0 Cutoff 1 Reso 2 VCF Env 3 VCF LFO 4 Vibrato 5 DCO2 Pitch 6 Mix 7 PWM 8 VCA Level 9 LFO Rate
  ASSIGN src 1 Wheel 2 Pressure 3 Velocity 4 CC11 5 CC2;  key_assign 0 Poly 1, 1 Rotary, 2 Poly 2
"""
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))
OUT = os.path.join(PROJ, "src", "juicez_presets.h")
LEVELS = os.path.join(HERE, "factory_levels.json")

SAW, PULSE, SQUARE, NOISE = 0, 1, 2, 3
R16, R8, R4 = 0, 1, 2
SOLO = {"voicemode": 2, "chorus": 0}

# Each entry: (name, {param id: value}). Comments name the classic it is modelled on.
BANK = [
    # ---------------- A: brass and strings ----------------
    ("Init", {}),
    ("Pop Brass", dict(d2_fine=72, hpf=1, cutoff=56, reso=12, vcf_env=58, keyfollow=70, attack=72, decay=76,
                       sustain=84, release=66, brilliance=70, circuit_mod=10)),                  # the staple 2-saw brass
    ("Swell Brass", dict(d2_fine=74, cutoff=50, reso=10, vcf_env=46, keyfollow=64, attack=88, decay=84, sustain=96,
                         release=74, lfo_rate=94, lfo_delay=70, dco_lfo=12, circuit_mod=12)),     # slow, muted brass
    ("Fanfare", dict(d2_fine=78, cutoff=60, reso=8, vcf_env=62, keyfollow=74, attack=62, decay=84, sustain=88,
                     release=70, velocity=40, vel_dest=1, brilliance=74, circuit_mod=10)),        # full brass section
    ("Jump Stab", dict(d2_fine=84, cutoff=46, reso=20, vcf_env=70, keyfollow=50, attack=48, decay=80, sustain=88,
                       release=62, lfo_rate=96, lfo_delay=60, dco_lfo=10, brilliance=78)),        # the detuned-saw stab
    ("Big Brass Stab", dict(d2_fine=76, cutoff=52, reso=14, vcf_env=78, keyfollow=60, attack=80, decay=90,
                            sustain=127, release=64, brilliance=72, circuit_mod=8)),              # 8-voice style stab
    ("Wah Brass", dict(d2_fine=72, hpf=1, cutoff=52, reso=30, vcf_env=50, vcf_lfo=40, lfo_rate=92, attack=70,
                       decay=76, sustain=84, release=62)),                                        # brass + LFO wah
    ("Solo Trumpet", dict(SOLO, mix=0, cutoff=50, reso=26, vcf_env=56, keyfollow=80, attack=64, decay=76,
                          sustain=100, release=52, lfo_rate=95, lfo_delay=76, dco_lfo=18, glide=14, velocity=50,
                          vel_dest=1, asg1_src=2, asg1_dst=4, asg1_amt=104)),                     # press = vibrato
    ("Silk Strings", dict(d1_wave=PULSE, d1_pw=40, pwm=60, pwm_src=0, lfo_rate=54, d2_fine=74, hpf=1, cutoff=80,
                          reso=0, vcf_env=10, attack=86, decay=90, sustain=127, release=84, circuit_mod=14)),
    ("Moving Strings", dict(d1_wave=PULSE, d2_wave=PULSE, d1_pw=30, d2_pw=50, pwm=78, lfo_rate=60, d2_fine=76,
                            hpf=1, cutoff=82, reso=0, vcf_env=8, attack=84, decay=90, sustain=127, release=86,
                            circuit_mod=12)),                                                     # all-PWM strings
    ("Analog Strings", dict(d1_range=R4, d2_wave=PULSE, d2_range=R4, d2_pw=14, d2_fine=76, hpf=2, cutoff=92, reso=4,
                            vcf_env=8, attack=92, decay=90, sustain=127, release=86, lfo_rate=90, lfo_delay=80,
                            dco_lfo=10, brilliance=70)),
    ("Seasick Strings", dict(d2_fine=80, cutoff=58, reso=6, vcf_env=10, lfo_rate=40, dco_lfo=18, attack=96,
                             decay=96, sustain=120, release=90, circuit_mod=16)),                 # slow pitch sway
    ("Hollow Pad", dict(d1_wave=PULSE, d2_wave=PULSE, d1_pw=0, d2_pw=0, pwm=60, lfo_rate=58, d2_fine=80, cutoff=86,
                        reso=6, vcf_env=10, d1_env=1, d2_env=0, dco_env=34, attack=0, decay=62, sustain=0,
                        release=86, vca_env=1, e2_attack=92, e2_decay=90, e2_sustain=127, e2_release=86)),
    ("Resonant Sweep", dict(d2_fine=76, cutoff=20, reso=76, vcf_env=92, keyfollow=40, attack=118, decay=112,
                            sustain=64, release=108, circuit_mod=10)),                            # the classic sweep
    ("Dark Ensemble", dict(d2_fine=74, cutoff=46, reso=10, vcf_env=16, attack=100, decay=100, sustain=120,
                           release=104, circuit_mod=30, condition=20, brilliance=48)),
    ("Space Harp", dict(d2_wave=PULSE, d2_range=R4, d2_fine=82, hpf=2, cutoff=72, reso=32, vcf_env=24, attack=0,
                        decay=102, sustain=0, release=108, key_assign=1)),                       # rotary = long tails

    # ---------------- B: pads and textures ----------------
    ("Brass And Strings", dict(d2_wave=PULSE, pwm=40, lfo_rate=56, d2_fine=74, cutoff=64, reso=6, vcf_env=24,
                               attack=88, decay=90, sustain=110, release=80)),
    ("Orchestra Pad", dict(d2_range=R4, d2_fine=76, hpf=2, cutoff=70, reso=8, vcf_env=14, attack=100, decay=100,
                           sustain=127, release=98, circuit_mod=12)),
    ("Sweet PWM", dict(d1_wave=PULSE, d1_pw=10, pwm=76, lfo_rate=50, d2_wave=PULSE, d2_fine=72, mix=24, cutoff=66,
                       reso=20, vcf_env=10, attack=10, decay=70, sustain=127, release=70)),       # lone PWM line
    ("Smooth Pad", dict(d2_fine=78, cutoff=70, reso=8, vcf_env=40, attack=92, decay=96, sustain=100, release=90,
                        circuit_mod=10)),
    ("Ethereal", dict(d2_wave=PULSE, d2_range=R4, d2_fine=84, hpf=2, cutoff=68, reso=30, vcf_env=12, attack=104,
                      decay=100, sustain=120, release=110, circuit_mod=20)),
    ("Space Sweep", dict(d2_fine=78, cutoff=16, reso=82, vcf_env=96, keyfollow=0, attack=114, decay=118,
                         sustain=70, release=110)),
    ("Noise Riser", dict(d2_wave=NOISE, mix=127, cutoff=34, reso=86, vcf_env=100, keyfollow=0, attack=112,
                         decay=110, sustain=127, release=90, chorus=0)),
    ("Drift Pad", dict(d2_wave=PULSE, pwm=50, lfo_rate=20, vcf_lfo=26, d2_fine=76, hpf=2, cutoff=62, reso=14,
                       vcf_env=10, attack=108, decay=100, sustain=120, release=112, circuit_mod=26, drift=60)),
    ("Glass Choir", dict(d1_wave=PULSE, d1_pw=100, d2_wave=PULSE, d2_pw=90, d2_fine=78, hpf=2, cutoff=74, reso=56,
                         vcf_env=0, attack=96, decay=96, sustain=127, release=94, lfo_rate=90, lfo_delay=70,
                         dco_lfo=14)),
    ("Rotary Pad", dict(d1_wave=PULSE, d2_wave=PULSE, pwm=70, lfo_rate=56, lfo_sync=1, d2_fine=78, cutoff=72,
                        reso=10, vcf_env=12, attack=90, decay=96, sustain=120, release=100, key_assign=1)),
    ("Bloom Pad", dict(d2_wave=PULSE, pwm=36, lfo_rate=44, d2_fine=76, cutoff=36, reso=24, vcf_env=64, attack=112,
                       decay=112, sustain=80, release=104, vca_env=1, e2_attack=70, e2_decay=100, e2_sustain=127,
                       e2_release=100)),                                                          # filter opens late
    ("Tape Pad", dict(d2_fine=80, cutoff=64, reso=10, vcf_env=14, attack=90, decay=96, sustain=120, release=96,
                      condition=70, drift=80, circuit_mod=40, brilliance=52)),
    ("Vapor Chord", dict(chord=1, d2_wave=PULSE, pwm=30, lfo_rate=40, d2_fine=76, cutoff=58, reso=12, vcf_env=24,
                         attack=60, decay=96, sustain=100, release=92, condition=46, drift=70, circuit_mod=30)),
    ("Fifths Pad", dict(d2_tune=7, d2_fine=68, cutoff=60, reso=16, vcf_env=24, attack=96, decay=100, sustain=110,
                        release=96, circuit_mod=12)),
    ("Rolling Wah", dict(cutoff=50, reso=70, vcf_env=10, vcf_lfo=50, lfo_rate=83, attack=0, decay=60, sustain=100,
                         release=50)),
    ("Cinema Horns", dict(d2_fine=82, cutoff=46, reso=30, vcf_env=58, keyfollow=64, attack=89, decay=98,
                          sustain=76, release=96, vcf_lfo=14, lfo_rate=31, velocity=40, vel_dest=1,
                          asg1_src=2, asg1_dst=0, asg1_amt=110, asg2_src=2, asg2_dst=4, asg2_amt=100,
                          condition=10)),                                                         # press opens + bends

    # ---------------- C: bass ----------------
    ("Eighties Bass", dict(SOLO, d1_wave=SQUARE, d2_range=R16, mix=50, cutoff=38, reso=20, vcf_env=54, keyfollow=40,
                           attack=0, decay=66, sustain=60, release=50)),
    ("Funk Techno Bass", dict(SOLO, d1_range=R16, d1_wave=SQUARE, d2_range=R16, d2_fine=68, cutoff=46, reso=32,
                              vcf_env=62, keyfollow=50, attack=0, decay=60, sustain=44, release=40)),
    ("Retrowave Bass", dict(SOLO, d2_range=R16, d2_wave=SQUARE, mix=56, cutoff=40, reso=12, vcf_env=46,
                            keyfollow=50, attack=0, decay=62, sustain=0, release=62, vca_env=1, e2_attack=0,
                            e2_decay=64, e2_sustain=127, e2_release=50)),
    ("Acid Squelch", dict(SOLO, d1_wave=SQUARE, mix=0, cutoff=36, reso=100, vcf_env=86, keyfollow=60, attack=0,
                          decay=56, sustain=0, release=34, glide=30, velocity=60, vel_dest=1, vca_env=1,
                          e2_attack=0, e2_decay=64, e2_sustain=127, e2_release=20, drift=0)),
    ("Tech House Bass", dict(SOLO, d1_range=R16, d1_wave=SQUARE, d2_range=R16, d2_wave=SQUARE, d2_tune=-12, mix=46,
                             cutoff=58, reso=10, vcf_env=40, attack=0, decay=60, sustain=0, release=60, vca_env=1,
                             e2_attack=0, e2_decay=64, e2_sustain=127, e2_release=30)),
    ("Reese Bass", dict(voicemode=2, d1_range=R16, d1_wave=PULSE, d2_range=R16, d2_wave=PULSE, d2_fine=80, pwm=100,
                        lfo_rate=50, cutoff=52, reso=10, vcf_env=10, attack=0, sustain=127, release=40,
                        circuit_mod=20)),                                                         # chorus on, as the recipe
    ("Pluck Bass", dict(SOLO, mix=0, cutoff=42, reso=44, vcf_env=62, keyfollow=60, attack=0, decay=72, sustain=0,
                        release=56)),
    ("Detroit Bass", dict(SOLO, d1_range=R16, d1_wave=SQUARE, d2_range=R16, d2_fine=66, cutoff=40, reso=44,
                          vcf_env=56, keyfollow=50, attack=0, decay=72, sustain=0, release=52, glide=10)),
    ("Deep Sub", dict(SOLO, d1_range=R16, d1_wave=SQUARE, mix=0, cutoff=34, reso=0, vcf_env=10, keyfollow=100,
                      attack=0, sustain=127, release=40, glide=30, drift=0)),
    ("Boom Glide", dict(SOLO, d1_range=R16, d1_wave=SQUARE, mix=0, cutoff=60, reso=0, vcf_env=0, dco_env=30,
                        attack=0, decay=40, sustain=0, release=30, vca_env=1, e2_attack=0, e2_decay=108,
                        e2_sustain=0, e2_release=60, glide=40, drift=0)),                         # long 808-style tail
    ("Sync Growl Bass", dict(SOLO, xmod=1, d1_range=R16, d2_tune=5, d1_env=0, d2_env=1, dco_env=56, mix=100,
                             cutoff=56, reso=30, vcf_env=40, attack=0, decay=70, sustain=50, release=34)),
    ("Metal Bass", dict(SOLO, xmod=2, d1_range=R16, d1_wave=SQUARE, d2_wave=SQUARE, mix=30, cutoff=44, reso=20,
                        vcf_env=50, attack=0, decay=66, sustain=40, release=36)),
    ("Unison Bass", dict(voicemode=1, unidetune=60, d1_range=R16, d2_range=R16, cutoff=40, reso=24, vcf_env=60,
                         attack=0, decay=70, sustain=60, release=36, glide=16, chorus=0)),
    ("Wobble Bass", dict(SOLO, d1_range=R16, d2_range=R16, d2_wave=SQUARE, cutoff=34, reso=60, vcf_env=10,
                         vcf_lfo=74, lfo_rate=78, lfo_sync=1, attack=0, sustain=127, release=30)),
    ("Slap Bass", dict(SOLO, d1_range=R16, d1_wave=PULSE, d1_pw=90, velocity=90, cutoff=46, reso=40, vcf_env=76,
                       attack=0, decay=62, sustain=44, release=30)),
    ("Italo Octaves", dict(d1_range=R16, d2_range=R16, d2_wave=SQUARE, cutoff=52, reso=34, vcf_env=54, attack=0,
                           decay=62, sustain=0, release=28, arp=1, arp_rate=3, arp_oct=2, arp_gate=60,
                           chorus=0)),                                                            # one key, two octaves

    # ---------------- D: leads, sync and metal ----------------
    ("Sync Sweep", dict(xmod=1, d2_tune=7, d1_env=0, d2_env=1, dco_env=84, mix=120, cutoff=84, reso=12, vcf_env=10,
                        attack=0, decay=80, sustain=0, release=50, vca_env=1, e2_attack=0, e2_decay=80,
                        e2_sustain=90, e2_release=50)),                                           # the signature sweep
    ("Sync Wah", dict(xmod=1, d2_tune=5, d1_env=0, d2_env=1, dco_env=60, mix=116, cutoff=60, reso=50, vcf_env=20,
                      vcf_lfo=40, lfo_rate=90, attack=0, decay=76, sustain=60, release=44)),
    ("Sync Lead", dict(SOLO, xmod=1, d2_tune=9, d1_env=0, d2_env=1, dco_env=60, mix=116, cutoff=84, reso=14,
                       vcf_env=30, attack=12, decay=74, sustain=100, release=56, glide=16, lfo_rate=96,
                       lfo_delay=70, dco_lfo=16)),
    ("Sync Wheel Lead", dict(SOLO, xmod=1, d1_env=0, d2_env=0, mix=120, cutoff=90, reso=10, vcf_env=16, attack=4,
                             sustain=110, release=48, glide=10, modwheel=0, asg1_src=1, asg1_dst=5, asg1_amt=127,
                             lfo_rate=96, lfo_delay=76, dco_lfo=14)),                             # wheel sweeps DCO-2
    ("Retrowave Lead", dict(SOLO, d2_fine=80, cutoff=84, reso=18, vcf_env=24, attack=12, decay=74, sustain=100,
                            release=64, glide=16, lfo_rate=96, lfo_delay=76, dco_lfo=18, chorus=1,
                            brilliance=76)),
    ("Fat PWM Lead", dict(SOLO, d1_wave=PULSE, d2_wave=PULSE, d2_fine=82, pwm=64, lfo_rate=52, cutoff=72, reso=26,
                          vcf_env=30, attack=6, decay=74, sustain=100, release=50, glide=16, chorus=1)),
    ("Unison Saw Lead", dict(voicemode=1, unidetune=80, cutoff=86, reso=20, vcf_env=30, attack=4, decay=80,
                             sustain=110, release=50, glide=20, lfo_rate=96, lfo_delay=80, dco_lfo=16)),
    ("Whistle Lead", dict(SOLO, d1_range=R4, d1_wave=SQUARE, mix=0, cutoff=74, reso=0, keyfollow=120, vcf_env=0,
                          attack=30, sustain=127, release=50, glide=50, lfo_rate=96, lfo_delay=60, dco_lfo=22)),
    ("Breathy Flute", dict(SOLO, d1_wave=SQUARE, d2_wave=NOISE, mix=18, cutoff=64, reso=8, keyfollow=110,
                           vcf_env=14, attack=64, decay=80, sustain=120, release=52, lfo_rate=94, lfo_delay=76,
                           dco_lfo=14)),
    ("Pressure Lead", dict(SOLO, d2_wave=PULSE, d2_fine=74, cutoff=66, reso=24, vcf_env=26, attack=4, sustain=110,
                           release=48, glide=12, asg1_src=2, asg1_dst=0, asg1_amt=110, asg2_src=2, asg2_dst=4,
                           asg2_amt=110)),                                                        # press = brighter + vibrato
    ("Metal Lead", dict(SOLO, xmod=2, d2_wave=SQUARE, d2_range=R4, mix=40, cutoff=80, reso=14, vcf_env=24,
                        attack=4, decay=76, sustain=100, release=48, glide=10, lfo_rate=96, lfo_delay=76,
                        dco_lfo=14)),
    ("Theremin", dict(SOLO, d1_wave=SQUARE, mix=0, cutoff=68, keyfollow=127, reso=0, vcf_env=0, attack=60,
                      sustain=127, release=70, glide=90, lfo_rate=94, dco_lfo=26)),
    ("Space Chimes", dict(xmod=2, d1_wave=SQUARE, d2_wave=SQUARE, d2_tune=3, d2_fine=96, mix=20, cutoff=88,
                          reso=10, vcf_env=16, attack=0, decay=104, sustain=0, release=104)),     # ring-mod style
    ("Metal Bell", dict(xmod=2, d1_wave=SQUARE, d2_wave=SQUARE, d2_range=R4, d2_fine=84, mix=30, cutoff=80,
                        reso=8, vcf_env=14, attack=0, decay=105, sustain=0, release=105)),
    ("Clock Chimes", dict(d1_range=R4, d1_wave=SQUARE, d2_range=R4, d2_wave=SQUARE, d2_tune=7, d2_fine=80, mix=50,
                          cutoff=90, reso=12, vcf_env=14, attack=0, decay=102, sustain=0, release=102)),
    ("Hoover", dict(voicemode=1, unidetune=100, d2_wave=PULSE, d2_range=R16, pwm=90, lfo_rate=80, mix=60,
                    cutoff=82, reso=24, vcf_env=10, dco_env=44, attack=0, decay=72, sustain=0, release=60,
                    vca_env=1, e2_attack=0, e2_decay=80, e2_sustain=127, e2_release=60, glide=30)),  # rave classic

    # ---------------- E: keys, plucks, arps, chords and effects ----------------
    ("Clav", dict(d1_wave=PULSE, d1_pw=56, hpf=2, cutoff=52, reso=26, vcf_env=66, keyfollow=90, attack=0, decay=58,
                  sustain=0, release=44, chorus=0, velocity=60)),
    ("Fat Funk", dict(d2_wave=PULSE, d2_fine=74, cutoff=50, reso=36, vcf_env=56, attack=0, decay=70, sustain=50,
                      release=50, velocity=40)),
    ("Combo Organ", dict(d1_wave=SQUARE, d2_wave=SQUARE, d2_range=R4, d1_pw=10, d2_pw=10, pwm=20, lfo_rate=100,
                         cutoff=82, reso=0, vcf_env=0, vca_mode=1, attack=0, sustain=127, release=20)),
    ("Electric Piano", dict(d2_wave=PULSE, d2_range=R4, d2_pw=56, mix=40, cutoff=52, reso=4, vcf_env=46,
                            keyfollow=96, attack=0, decay=94, sustain=0, release=82, velocity=70, drift=40)),
    ("Poly Pluck", dict(d2_fine=78, cutoff=50, reso=14, vcf_env=56, attack=0, decay=88, sustain=0, release=78,
                        velocity=50)),
    ("Kernel Pop Arp", dict(d1_wave=SQUARE, mix=0, cutoff=66, reso=14, vcf_env=24, attack=0, decay=60, sustain=0,
                            release=50, arp=1, arp_rate=3, arp_oct=1, arp_gate=60, chorus=0)),
    ("Minneapolis Stab", dict(d2_wave=PULSE, d2_pw=28, d2_fine=76, hpf=1, cutoff=54, reso=20, vcf_env=70, attack=0,
                              decay=64, sustain=0, release=56, brilliance=74)),
    ("Italo Arp", dict(d1_wave=SQUARE, d2_fine=72, cutoff=62, reso=30, vcf_env=50, attack=0, decay=64, sustain=0,
                       release=50, arp=3, arp_rate=3, arp_oct=2, arp_gate=60)),
    ("Harpsichord", dict(d1_wave=PULSE, d1_pw=100, d2_range=R4, hpf=1, cutoff=74, reso=10, vcf_env=40, attack=0,
                         decay=82, sustain=0, release=60, chorus=0)),
    ("Marimba", dict(d1_wave=SQUARE, d2_wave=SQUARE, d2_range=R4, mix=30, hpf=1, cutoff=54, reso=40, vcf_env=66,
                     keyfollow=110, attack=0, decay=58, sustain=0, release=52, velocity=50, chorus=0)),
    ("House Chord", dict(chord=1, d2_wave=PULSE, d2_fine=76, cutoff=54, reso=34, vcf_env=62, attack=0, decay=60,
                         sustain=0, release=44, velocity=40)),
    ("Dub Chord", dict(chord=1, d2_wave=PULSE, hpf=1, cutoff=42, reso=56, vcf_env=54, attack=0, decay=66,
                       sustain=0, release=92, condition=20)),
    ("Laser Zap", dict(dco_env=110, attack=0, decay=50, sustain=0, release=40, cutoff=100, reso=40, vcf_env=0,
                       vca_env=1, e2_attack=0, e2_decay=82, e2_sustain=0, e2_release=50, chorus=0)),
    ("Random Bubbles", dict(lfo_wave=2, vcf_lfo=70, lfo_rate=96, cutoff=60, reso=90, vcf_env=0, attack=10,
                            sustain=127, release=60)),                                            # sample and hold
    ("Wind And Surf", dict(d2_wave=NOISE, mix=127, cutoff=68, reso=70, vcf_env=0, vcf_lfo=60, lfo_rate=30,
                           keyfollow=0, attack=100, sustain=127, release=104)),
    ("Lo-Fi Keys", dict(d1_wave=PULSE, d2_wave=SQUARE, d2_range=R4, mix=36, cutoff=52, reso=6, vcf_env=40,
                        keyfollow=90, attack=0, decay=84, sustain=30, release=60, velocity=60, drift=70,
                        circuit_mod=40, condition=60, brilliance=50)),
    # ---------------- F: more eighties poly (0.6.0) ----------------
    ("Warm Brass Pad", dict(d2_fine=72, cutoff=50, reso=8, vcf_env=44, attack=82, decay=86, sustain=108, release=84,
                            circuit_mod=12)),
    ("Horn Section", dict(d2_fine=80, cutoff=54, reso=12, vcf_env=66, keyfollow=70, attack=60, decay=76, sustain=90,
                          release=56, velocity=50, brilliance=72)),
    ("Power Chord Stab", dict(d2_tune=7, d2_fine=66, cutoff=62, reso=18, vcf_env=60, attack=0, decay=72, sustain=40,
                              release=50, chorus=0, condition=30)),
    ("Low Strings", dict(d1_range=R16, d2_range=R16, d2_fine=80, cutoff=54, reso=6, vcf_env=10, lfo_rate=40,
                         dco_lfo=16, attack=98, decay=100, sustain=120, release=96, circuit_mod=14)),
    ("Synth Choir", dict(d1_wave=PULSE, d1_pw=96, d2_wave=PULSE, d2_pw=84, d2_fine=76, hpf=2, cutoff=66, reso=60,
                         vcf_env=0, attack=100, decay=100, sustain=127, release=96, lfo_rate=88, lfo_delay=60,
                         dco_lfo=14)),
    ("Octave Strings", dict(d2_range=R4, d2_fine=76, hpf=1, cutoff=78, reso=4, vcf_env=8, attack=90, decay=96,
                            sustain=127, release=92, lfo_rate=92, lfo_delay=76, dco_lfo=10)),
    ("PWM Brass", dict(d1_wave=PULSE, d2_wave=PULSE, pwm=60, lfo_rate=52, d2_fine=74, cutoff=52, reso=10, vcf_env=60,
                       attack=70, decay=80, sustain=90, release=60)),
    ("Glass Keys", dict(d1_wave=PULSE, d1_range=R4, d2_wave=SQUARE, d2_range=R4, d2_tune=7, d2_fine=72, cutoff=82,
                        reso=10, vcf_env=24, attack=0, decay=92, sustain=20, release=80, velocity=50)),
    ("Poly Sync Keys", dict(xmod=1, d2_tune=12, d1_env=0, d2_env=1, dco_env=30, mix=110, cutoff=76, reso=8,
                            vcf_env=24, attack=0, decay=84, sustain=30, release=60, velocity=40)),
    ("Funky Wah Keys", dict(d1_wave=PULSE, d1_pw=60, d2_wave=PULSE, d2_fine=72, cutoff=44, reso=70, vcf_env=70,
                            attack=0, decay=56, sustain=20, release=40, velocity=70, chorus=0)),
    ("Eighties Brass Lead", dict(voicemode=1, unidetune=50, d2_fine=76, cutoff=58, reso=14, vcf_env=62, attack=50,
                                 decay=80, sustain=96, release=50, glide=10, lfo_rate=96, lfo_delay=80, dco_lfo=12)),
    ("Orchestra Hit", dict(d2_wave=SQUARE, d2_range=R4, cutoff=64, reso=10, vcf_env=70, attack=0, decay=70,
                           sustain=0, release=70, condition=20, brilliance=74)),
    ("Tape Flutes", dict(d1_wave=SQUARE, d2_wave=NOISE, mix=10, cutoff=62, reso=6, keyfollow=100, vcf_env=10,
                         attack=70, decay=80, sustain=120, release=70, lfo_rate=92, lfo_delay=50, dco_lfo=12,
                         drift=80, condition=40)),
    ("Soft Saw Pad", dict(d2_fine=74, cutoff=56, reso=8, vcf_env=10, attack=96, decay=100, sustain=127, release=98,
                          circuit_mod=16)),
    ("Ice Rink Pad", dict(d1_wave=PULSE, d2_wave=PULSE, pwm=50, lfo_rate=46, d2_fine=78, hpf=3, cutoff=84, reso=30,
                          vcf_env=10, attack=100, decay=100, sustain=120, release=108, brilliance=80)),
    ("Neon Poly", dict(d2_wave=PULSE, d2_fine=78, cutoff=66, reso=14, vcf_env=46, attack=0, decay=82, sustain=70,
                       release=70, brilliance=76)),

    # ---------------- G: hip-hop, R&B, soul and funk (0.6.0) ----------------
    ("Boom Bap Keys", dict(d1_wave=PULSE, d2_wave=SQUARE, d2_range=R4, mix=34, cutoff=54, reso=6, vcf_env=40,
                           keyfollow=90, attack=0, decay=90, sustain=20, release=64, velocity=60, drift=60,
                           condition=40, brilliance=50)),
    ("Funk Whine Lead", dict(SOLO, d1_wave=SQUARE, d2_wave=SQUARE, d2_fine=70, mix=40, cutoff=66, reso=4,
                             keyfollow=110, vcf_env=0, attack=24, sustain=127, release=50, glide=64, lfo_rate=96,
                             lfo_delay=50, dco_lfo=20)),
    ("Mouth Lead", dict(SOLO, cutoff=56, reso=70, vcf_env=40, attack=10, decay=70, sustain=90, release=40, glide=20,
                        asg1_src=1, asg1_dst=0, asg1_amt=120, modwheel=0)),               # wheel opens the "mouth"
    ("Funk Bass Pluck", dict(SOLO, d1_range=R16, d1_wave=PULSE, d1_pw=50, mix=0, cutoff=48, reso=50, vcf_env=70,
                             attack=0, decay=66, sustain=34, release=34, velocity=80)),
    ("Soul Strings", dict(d2_fine=78, hpf=1, cutoff=70, reso=4, vcf_env=10, attack=84, decay=96, sustain=120,
                          release=86, lfo_rate=94, lfo_delay=76, dco_lfo=12, circuit_mod=12)),
    ("Neo Soul Pad", dict(d1_wave=PULSE, d2_wave=PULSE, pwm=44, lfo_rate=40, d2_fine=74, cutoff=58, reso=10,
                          vcf_env=16, attack=88, decay=96, sustain=110, release=90, condition=20, drift=50)),
    ("Velvet Rhodes", dict(d1_wave=SQUARE, d2_range=R4, mix=30, cutoff=50, reso=4, vcf_env=40, keyfollow=100,
                           attack=0, decay=96, sustain=10, release=84, velocity=80, drift=40, circuit_mod=10)),
    ("Quiet Storm Bell", dict(xmod=2, d1_wave=SQUARE, d1_range=R4, d2_wave=SQUARE, d2_range=R4, d2_tune=12,
                              mix=40, cutoff=84, reso=6, vcf_env=14, attack=0, decay=100, sustain=0, release=96,
                              velocity=40)),
    ("Trap Bell Lead", dict(xmod=2, d1_wave=PULSE, d2_wave=SQUARE, d2_tune=5, mix=40, hpf=1, cutoff=78, reso=16,
                            vcf_env=20, attack=0, decay=92, sustain=0, release=86)),
    ("Dark Trap Pad", dict(d2_fine=76, cutoff=40, reso=40, vcf_env=16, vcf_lfo=20, lfo_rate=30, attack=100,
                           decay=100, sustain=120, release=100, circuit_mod=20)),
    ("Drill Slide Sub", dict(SOLO, d1_range=R16, d1_wave=SQUARE, mix=0, cutoff=40, reso=0, vcf_env=0, keyfollow=100,
                             attack=0, sustain=127, release=40, glide=70, drift=0)),
    ("Lo-Fi Pluck", dict(d1_wave=PULSE, d2_fine=76, cutoff=52, reso=16, vcf_env=56, attack=0, decay=70, sustain=0,
                         release=60, condition=60, drift=70, circuit_mod=30)),
    ("Dusty Choir", dict(d1_wave=PULSE, d1_pw=100, d2_wave=NOISE, mix=12, hpf=2, cutoff=62, reso=50, vcf_env=0,
                         attack=94, decay=96, sustain=127, release=92, condition=50, drift=60)),
    ("Chopped Organ", dict(d1_wave=SQUARE, d2_wave=SQUARE, d2_range=R4, cutoff=72, reso=0, vcf_env=0, vca_mode=1,
                           attack=0, sustain=127, release=16, condition=40, brilliance=56)),
    ("Wobble Keys", dict(d1_wave=PULSE, d2_wave=SQUARE, d2_range=R4, mix=34, cutoff=54, reso=6, vcf_env=40,
                         keyfollow=90, attack=0, decay=88, sustain=24, release=64, velocity=60, drift=100,
                         circuit_mod=90)),
    ("Smooth Sub Glide", dict(SOLO, d1_range=R16, mix=0, cutoff=38, reso=10, vcf_env=10, keyfollow=90, attack=0,
                              sustain=127, release=40, glide=40, drift=0)),

    # ---------------- H: house, techno, trance, electro, italo (0.6.0) ----------------
    ("Deep House Chord", dict(chord=1, d2_wave=PULSE, d2_fine=74, cutoff=46, reso=40, vcf_env=56, attack=0, decay=72,
                              sustain=10, release=70, velocity=40)),
    ("Organ House Bass", dict(SOLO, d1_wave=SQUARE, d2_wave=SQUARE, d2_range=R16, cutoff=56, reso=10, vcf_env=30,
                              attack=0, decay=56, sustain=40, release=30)),
    ("Acid Mono Two", dict(SOLO, mix=0, cutoff=36, reso=100, vcf_env=92, keyfollow=60, attack=0, decay=56,
                           sustain=0, release=30, glide=20, velocity=70, vel_dest=1, vca_env=1, e2_attack=0,
                           e2_decay=64, e2_sustain=127, e2_release=20, drift=0)),
    ("Detroit Fifth Stab", dict(d2_tune=7, d2_wave=PULSE, hpf=1, cutoff=56, reso=40, vcf_env=56, attack=0, decay=60,
                                sustain=0, release=50, velocity=40)),
    ("Techno Rumble", dict(SOLO, d1_range=R16, d2_range=R16, d2_fine=72, cutoff=36, reso=30, vcf_env=30,
                           attack=0, decay=80, sustain=60, release=60, condition=40)),
    ("Electro Arp", dict(d1_wave=SQUARE, mix=0, cutoff=60, reso=60, vcf_env=50, attack=0, decay=62, sustain=0,
                         release=40, arp=1, arp_rate=3, arp_oct=2, arp_gate=50, chorus=0)),
    ("Trance Pluck", dict(d2_fine=82, cutoff=54, reso=16, vcf_env=66, attack=0, decay=64, sustain=0, release=70,
                          velocity=40, brilliance=80)),
    ("Hands Up Lead", dict(voicemode=1, unidetune=110, d2_fine=84, cutoff=92, reso=8, vcf_env=16, attack=2,
                           decay=80, sustain=110, release=50, glide=10, brilliance=80)),
    ("Italo Lead", dict(SOLO, d1_wave=SQUARE, d2_fine=72, cutoff=76, reso=14, vcf_env=24, attack=4, decay=80,
                        sustain=100, release=50, glide=12, lfo_rate=96, lfo_delay=70, dco_lfo=14, chorus=1)),
    ("Rave Organ Stab", dict(chord=1, d1_wave=SQUARE, d2_wave=SQUARE, d2_range=R4, cutoff=70, reso=10, vcf_env=30,
                             attack=0, decay=70, sustain=0, release=40, chorus=0)),
    ("Minimal Click", dict(d1_wave=PULSE, d1_pw=110, mix=0, hpf=2, cutoff=66, reso=60, vcf_env=56, attack=0,
                           decay=50, sustain=0, release=30, chorus=0, velocity=60)),
    ("Euro Bass", dict(SOLO, d1_range=R16, d2_range=R16, d2_fine=70, cutoff=52, reso=24, vcf_env=56, attack=0,
                       decay=64, sustain=50, release=40)),
    ("Filter House Pad", dict(d2_fine=76, cutoff=46, reso=50, vcf_env=20, attack=70, decay=96, sustain=120,
                              release=80, asg1_src=1, asg1_dst=0, asg1_amt=127, modwheel=0)),  # wheel = filter sweep
    ("Random Blip Arp", dict(d1_wave=SQUARE, mix=0, cutoff=66, reso=40, vcf_env=40, attack=0, decay=50, sustain=0,
                             release=50, arp=4, arp_rate=3, arp_oct=3, arp_gate=50)),
    ("Synthpop Arp", dict(d2_wave=PULSE, d2_fine=74, cutoff=58, reso=24, vcf_env=50, attack=0, decay=66, sustain=0,
                          release=56, arp=1, arp_rate=1, arp_oct=2, arp_gate=70)),
    ("Sync Sweep Arp", dict(xmod=1, d1_lfo=0, d1_env=0, d2_lfo=1, d2_env=0, dco_lfo=60, lfo_rate=30, mix=116,
                            cutoff=80, reso=10, vcf_env=20, attack=0, decay=60, sustain=0, release=40, arp=3,
                            arp_rate=3, arp_oct=2, arp_gate=60)),                                # LFO sweeps the sync

    # ---------------- I: cinematic, ambient and effects (0.6.0) ----------------
    ("Future Noir Pad", dict(d2_fine=82, cutoff=42, reso=30, vcf_env=50, keyfollow=64, attack=104, decay=104,
                             sustain=90, release=108, asg1_src=2, asg1_dst=0, asg1_amt=110, asg2_src=2,
                             asg2_dst=4, asg2_amt=100, condition=10)),
    ("Ice Cavern", dict(xmod=2, d1_wave=SQUARE, d2_wave=SQUARE, d2_range=R4, d2_fine=80, mix=36, hpf=2, cutoff=82,
                        reso=10, vcf_env=10, attack=90, decay=104, sustain=100, release=110)),
    ("Dark Matter Drone", dict(d1_range=R16, d2_range=R16, d2_tune=7, d2_fine=74, cutoff=36, reso=60, vcf_env=0,
                               vcf_lfo=30, lfo_rate=12, keyfollow=40, attack=110, decay=100, sustain=127,
                               release=116, circuit_mod=30)),
    ("Shimmer Bells", dict(d1_wave=SQUARE, d1_range=R4, d2_wave=SQUARE, d2_range=R4, d2_tune=12, d2_fine=80,
                           cutoff=92, reso=8, vcf_env=10, attack=0, decay=106, sustain=0, release=104)),
    ("Distant Thunder", dict(d2_wave=NOISE, mix=127, cutoff=46, reso=50, vcf_env=30, keyfollow=0, attack=80,
                             decay=110, sustain=0, release=110, chorus=0)),
    ("Siren", dict(SOLO, d1_wave=SQUARE, mix=0, cutoff=80, reso=0, vcf_env=0, dco_lfo=90, lfo_rate=50, attack=10,
                   sustain=127, release=60)),
    ("UFO Landing", dict(xmod=1, d1_lfo=0, d2_lfo=1, dco_lfo=80, lfo_wave=2, lfo_rate=90, mix=110, cutoff=80,
                         reso=30, vcf_env=0, attack=40, sustain=127, release=90)),
    ("Sub Pulse Drone", dict(d1_range=R16, d1_wave=PULSE, d2_range=R16, d2_wave=PULSE, pwm=90, lfo_rate=24,
                             d2_fine=76, cutoff=44, reso=20, vcf_env=0, attack=100, sustain=127, release=110)),
    ("Arctic Wind", dict(d2_wave=NOISE, mix=127, cutoff=62, reso=90, vcf_env=0, vcf_lfo=80, lfo_rate=20,
                         keyfollow=0, attack=100, sustain=127, release=110, chorus=1)),
    ("Glass Harmonics", dict(xmod=2, d1_wave=PULSE, d1_pw=100, d2_wave=SQUARE, d2_range=R4, mix=30, hpf=3,
                             cutoff=90, reso=20, vcf_env=0, attack=60, decay=100, sustain=100, release=110)),
    ("Slow Motion Strings", dict(d2_fine=78, cutoff=60, reso=6, vcf_env=8, lfo_rate=34, dco_lfo=12, attack=116,
                                 decay=110, sustain=127, release=116, circuit_mod=30)),
    ("Haunted Music Box", dict(d1_wave=SQUARE, d1_range=R4, d2_wave=SQUARE, d2_range=R4, d2_tune=12, d2_fine=74,
                               cutoff=84, reso=10, vcf_env=10, attack=0, decay=96, sustain=0, release=90,
                               condition=50, drift=90, circuit_mod=50)),
    ("Tape Warble Pad", dict(d2_wave=PULSE, pwm=30, lfo_rate=40, d2_fine=76, cutoff=58, reso=8, vcf_env=10,
                             attack=92, decay=100, sustain=120, release=100, condition=80, circuit_mod=80,
                             drift=110)),
    ("Radar Ping", dict(d1_wave=SQUARE, mix=0, hpf=1, cutoff=70, reso=100, vcf_env=30, keyfollow=100, attack=0,
                        decay=90, sustain=0, release=90, chorus=1)),
    ("Computer Bleeps", dict(d1_wave=SQUARE, d1_range=R4, mix=0, cutoff=90, reso=10, vcf_env=0, attack=0,
                             decay=52, sustain=0, release=30, arp=4, arp_rate=3, arp_oct=4, arp_gate=40,
                             chorus=0)),
    ("Starlight Arp", dict(d1_wave=PULSE, d1_range=R4, d2_wave=SQUARE, d2_range=R4, d2_tune=7, cutoff=80, reso=14,
                           vcf_env=30, attack=0, decay=70, sustain=0, release=80, arp=3, arp_rate=3, arp_oct=3,
                           arp_gate=60, brilliance=80)),

    # ---------------- J (Patch knob, 145-150): game sounds (0.6.0) ----------------
    ("Chip Square Lead", dict(SOLO, d1_wave=SQUARE, mix=0, cutoff=127, reso=0, vcf_env=0, keyfollow=0, attack=0,
                              sustain=127, release=20, drift=0)),
    ("Chip Pulse Arp", dict(d1_wave=PULSE, d1_pw=100, mix=0, cutoff=127, reso=0, vcf_env=0, keyfollow=0, attack=0,
                            sustain=127, release=10, arp=1, arp_rate=5, arp_oct=1, arp_gate=90, chorus=0,
                            drift=0)),
    ("Chip Noise Hit", dict(d2_wave=NOISE, mix=127, hpf=2, cutoff=110, reso=0, vcf_env=0, keyfollow=100, attack=0,
                            decay=56, sustain=0, release=40, chorus=0)),
    ("Chip Bass", dict(SOLO, d1_range=R16, d1_wave=SQUARE, mix=0, cutoff=70, reso=0, vcf_env=0, keyfollow=60,
                       vca_mode=1, attack=0, sustain=127, release=10, drift=0)),
    ("Arcade Laser", dict(SOLO, d1_wave=SQUARE, mix=0, dco_env=120, attack=0, decay=60, sustain=0, release=40,
                          cutoff=110, reso=0, vcf_env=0, vca_env=1, e2_attack=0, e2_decay=70, e2_sustain=0,
                          e2_release=40, drift=0)),
    ("Power Up", dict(d1_wave=SQUARE, d1_range=R4, mix=0, cutoff=110, reso=0, vcf_env=0, keyfollow=0, attack=0,
                      sustain=127, release=20, arp=1, arp_rate=5, arp_oct=4, arp_gate=80, chorus=0, drift=0)),
]


def load_levels():
    if os.path.isfile(LEVELS):
        with open(LEVELS) as f:
            return json.load(f)
    return {}


def fmt(v):
    return str(int(v)) if float(v) == int(v) else repr(float(v))


def write_header(levels):
    lines = []
    for i, (name, sets) in enumerate(BANK):
        if i % 16 == 0:
            lines.append("        // ---- PATCH key %s ----" % "ABCDEFGHIJ"[i // 16])
        s = dict(sets)
        s.update(levels.get(name, {}))
        body = ", ".join('{ "%s", %s }' % (k, fmt(v)) for k, v in s.items())
        lines.append('        { "%s", { %s } },' % (name, body))
    text = HEADER_TOP + "\n".join(lines) + "\n" + HEADER_BOTTOM
    with open(OUT, "w", newline="\n") as f:
        f.write(text)


HEADER_TOP = """// juicez_presets.h - the built-in programs. GENERATED by tools/factory_bank.py: edit the bank there, not here.
// Original programs for Juicez in the manner of early-80s DCO polysynth classics (no factory data copied): each one
// starts from Init (the parameter defaults) and changes what it needs. 150 programs: PATCH keys A-H hold 1-128, the knob reaches 129-150.
//
// SPDX-License-Identifier: MIT
#pragma once

#include "juicez_params.h"

#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace jcz {

struct PresetSet { const char* id; float v; };
struct Preset { const char* name; std::vector<PresetSet> sets; };

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list = {
"""

HEADER_BOTTOM = """    };
    return list;
}

// Plain values for preset i, in parameter order (defaults for everything it does not set).
inline std::vector<float> presetValues(const Preset& p)
{
    std::vector<float> v(kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[i] = (float)kDefs[i].def;
    for (const auto& s : p.sets)
        for (int i = 0; i < kNumParams; ++i)
            if (std::strcmp(kDefs[i].id, s.id) == 0) { v[i] = s.v; break; }
    return v;
}

// Every id used by a preset exists (checked by the tests).
inline bool presetIdsValid(std::string& bad)
{
    for (const auto& p : presets())
        for (const auto& s : p.sets)
        {
            bool ok = false;
            for (int i = 0; i < kNumParams; ++i) ok |= std::strcmp(kDefs[i].id, s.id) == 0;
            if (!ok) { bad = std::string(p.name) + ": " + s.id; return false; }
        }
    return true;
}

}  // namespace jcz
"""


def zig():
    for p in (os.environ.get("ZIG"), os.path.join(SDK, ".sdk-tools", "zigenv", "Lib", "site-packages", "ziglang", "zig.exe"),
              os.path.join(SDK, ".sdk-tools", "zigenv", "lib", "python3", "site-packages", "ziglang", "zig")):
        if p and os.path.isfile(p):
            return [p]
    return ["zig"]


def measure():
    exe = os.path.join(PROJ, "build", "level_bank" + (".exe" if os.name == "nt" else ""))
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    subprocess.check_call(zig() + ["c++", "-std=c++17", "-O2", "-I" + os.path.join(PROJ, "src"),
                                   os.path.join(HERE, "level_bank.cpp"), "-o", exe])
    out = subprocess.check_output([exe, str(TARGET)], text=True)
    res = {}
    for line in out.splitlines():
        m = re.match(r"\s*\d+ (.+?)\s+st\s+(-?[\d.]+)\s+peak\s+(-?[\d.]+)", line)
        if m:
            res[m.group(1)] = (float(m.group(2)), float(m.group(3)))
    return res


TARGET = -17.0      # short-term loudness (loudest 400 ms of the test phrase), dBFS
PEAK_MAX = -3.0


def level():
    defaults = {"volume": 100.0, "vca_level": 96.0}
    levels = {}
    for it in range(4):
        write_header(levels)
        res = measure()
        worst = 0.0
        for name, sets in BANK:
            st, pk = res[name]
            cur = dict(defaults)
            cur.update({k: v for k, v in sets.items() if k in cur})
            cur.update(levels.get(name, {}))
            gain = min(TARGET - st, PEAK_MAX - pk)            # dB to add
            worst = max(worst, abs(TARGET - st) if gain == TARGET - st else 0.0)
            # both stages are squared: dB = 40 log10(v / v0). Volume first (up to 127), the rest on VCA Level.
            vol = cur["volume"] * 10 ** (gain / 40.0)
            vca = cur["vca_level"]
            if vol > 127.0:
                vca = vca * vol / 127.0
                vol = 127.0
            levels[name] = {"volume": round(min(vol, 127.0)), "vca_level": round(min(vca, 127.0))}
        print("pass %d: largest gap %.2f dB (counts programs held back by peak or full gain)" % (it + 1, worst))
        if worst < 0.3:
            break
    write_header(levels)
    with open(LEVELS, "w") as f:
        json.dump(levels, f, indent=1)
    for name, (st, pk) in measure().items():
        print("  %-22s st %6.1f  peak %6.1f  %s" % (name, st, pk, levels[name]))


if __name__ == "__main__":
    assert len(BANK) == 150, len(BANK)
    assert len({n for n, _ in BANK}) == len(BANK), "duplicate names"
    if "--level" in sys.argv:
        level()
    else:
        write_header(load_levels())
        print("wrote %s (%d programs)" % (OUT, len(BANK)))
