# Quad Dreamz

Four effects at once for the Akai MPC, modelled on the Alesis QuadraVerb (1989), the 20K-bandwidth rack multi-effect,
and its later QuadraVerb Plus firmware: EQ, pitch (chorus, flange, detune, phaser), delay and reverb running together in
seven configurations, with the unit's 90 factory programs. Its 1U rack face is at the top of the screen, and the
"menu dive" below is the unit's 2x16 LCD blown up into cells, one LCD page in each.

**GreasyCratez - VST - Quad Dreamz** · version 0.2.4 · uid `QdDz` · BENT GC-57 · effect (stereo in / out), MIT licence.

Status: 0.2.4 (2026-12-28), tested on the MPC Key 61 (MPC OS 3.11.0.12). 0.2.0 (2026-12-10) was the
first public release, tested on the MPC Key 61 (MPC OS 3.10.1.12). The name is ours, after the unit's own factory
program 84, "QUADREAMVERB".

![Quad Dreamz on the MPC, QUAD page](docs/screenshots/quad-dreamz.png)

Download the zip for your MPC from [Releases](https://github.com/GreasyCratez/QuadDreamz/releases): `-mpc-sdk.zip` to
copy one folder by hand into `VST2 Plugins` on a drive, or install it from OpenMPC's Plugin Manager once it is listed.
Needs MPC OS 3.10.1 or later with External plugins enabled (Preferences, Enhancements (Beta), Enable Enhancements and
External Plugin Support). It also runs on the MPC Sample as a Knob FX (firmware v1.4.0 or later; see below).

## Configurations (CONFIG)

| # | Name on the LCD | What runs |
|---|---|---|
| 0 | `EQ>PCH>DL>REVERB` | 3-band EQ, pitch, delay (mono 800 ms, stereo 400 ms), reverb: the QuadraVerb's signature mode |
| 1 | `ROTOR>DL>REVERB` | rotating-speaker cabinet (the unit says "LEZLIE"), delay, reverb |
| 2 | `GRAPHIC EQ>DELAY` | 11-band graphic EQ (16 Hz to 16 kHz, +-14 dB), long delay (mono 1500 ms, stereo 750 ms) |
| 3 | `5BAND EQ>PCH>DL` | 5-band parametric EQ, pitch, long delay |
| 4 | `3 BAND EQ>REVERB` | 3-band EQ and the richer "2" reverbs (an extra diffusion stage), with reverb chorus |
| 5 | `RING MOD>DL>REV` | the Plus ring modulator (really a frequency shifter, 1 to 300 Hz, up / down mix), delay, reverb |
| 6 | `RESONATOR>DL>REV` | the Plus resonators (5 tuned combs, -24 to +36 semitones from C3), delay, reverb |

The Plus's sampling configuration is not recreated (it held 1.5 s of audio in the delay RAM, triggered by MIDI, and the
MPC gives effects no MIDI).

## Sections

- **REVERB**: Plate, Room, Chamber, Hall, Reverse. Pre-delay 0 to 140 ms, pre-delay mix (pre / post), decay 0 to 99,
  diffusion and density 1 to 9, low and high frequency decay 0 to -60, two inputs with an input mix, and the gate (hold,
  release, gated level). Reverse is a swell up to 1.2 s.

### Reverb tuning (0.2.0)

PLATE, ROOM, CHAMBER and HALL were tuned against 30 impulse responses captured from a real QuadraVerb (DECAY 00 to 80,
several DIFFUSION settings): RT60 at every DECAY, a flat reverb tone that rolls off like the unit (about -5 dB at 4 kHz,
-10 dB at 8 kHz), no high-frequency damping at HIGH FREQUENCY DECAY 0, and the smooth build-up of the unit's ROOM (it
swells in over ~170 ms), CHAMBER and HALL instead of a burst of early reflections. The captures are by *mansardian*
(Freesound, CC BY 4.0): https://freesound.org/people/mansardian/ . Only measurements were used (decay times, spectra,
envelopes); no audio from them is in the plugin. **DECAY above 80 is extrapolated** (nothing was captured there): the
last measured growth per 10 steps is continued, capped at 30 s. The measured RT60 (seconds) at DECAY 0 / 20 / 50 / 80:
PLATE 0.4 / 0.79 / 2.4 / 11, ROOM 0.62 / 0.88 / 2.5 / 11, CHAMBER 0.59 / 0.88 / 1.95 / 8.6, HALL 0.9 / 0.99 / 2.6 / 5.7.
`tools/ir_compare.py --ref <folder>` re-measures and prints PASS / FAIL lines. REVERSE is unchanged.
- **DELAY**: mono, stereo, ping-pong and the Plus's 8-tap delay (each tap: time from the previous tap, volume, pan,
  feedback; a master feedback). Times are clamped to the current configuration's maximum, as on the unit (the screen
  says `MAX`).
- **PITCH**: mono / stereo chorus, mono / stereo flange (with trigger flange: the sweep restarts on every attack), pitch
  detune (+-99 cents), phase shifter; LFO speed, depth, triangle or square. The chorus and flange wet is
  high-passed at 150 Hz (ours, 0.2.1) so the bass stays centred. In configuration 1 the same page drives the
  rotor (speed slow / fast with acceleration, motor on / off, stereo separation, high rotor level).
- **EQ**: low shelf, mid peak, high shelf (and low-mid, high-mid in the 5-band mode), frequency, bandwidth in octaves,
  +-14 dB; the graphic EQ.
- **MIX**: direct signal pre- or post-EQ, with the Plus's post-EQ panning or tremolo; direct, master effects, EQ, pitch,
  delay and reverb levels 0 to 99.
- **Converter** (ours): 16-BIT (the unit's 16-bit, 20 kHz wet path) or CLEAN.

## Pages

QUAD (the controls you play, CONFIG and MIX), REVERB, DELAY (DELAY, TAPS 1-4, TAPS 5-8), PITCH (PITCH + ROTOR, PLUS:
ring modulator and resonators), EQ (PARA, GRAPHIC), BENT. Every page has the rack at the top: INPUT and OUTPUT are live
knobs, BYPASS is a live key, the section's key is lit and the rack's LCD shows the page's main choice. Cells for a section
the current configuration does not use are veiled with the unit's own message, `NOT USED IN THIS CONFIGURATION`.

BENT: circuit bends on the DSP board (Clock, Bits, Scramble, Leak, Drift, Overload, a Chip switch Lo / Hi / Both, and
the BEND master). Bend off is bit-identical to the stock unit.

## Q-Links (vertical columns of four)

Each page's cells are in four columns of four, read top to bottom; the Q-Link frames follow the columns.

## Programs

Program 0 is **Init**, the state the plugin starts in: EQ flat, a slow triangle stereo chorus (Pitch Out 25), one
centred 300 ms mono echo (30 % feedback), a medium hall, the direct signal at unity. Then the unit's 90 factory
programs, 00 to 89 under their own names, with the values read from the v1.07 EPROM, then five
bent ones (Clock Sag, Scrambled RAM, Leaky Tank, Dying DAC, Bit Rot Echo). Program names that use a brand, a person or a
catchphrase are renamed: LEZLY aftr tch -> ROTOR CABINET, LOOSE LEZLIE -> LOOSE ROTOR, P.BEND LEZLIE -> SLOW ROTOR,
SUSPEDAL LEZLY -> SUSPEDAL ROTOR, WET ECHO STRAT -> WET ECHO GTR, Roadz Chorus+ -> TINES CHORUS+, HOLMES'Plate -> SLEUTH
PLATE, TAJ MAHAL modw -> MARBLE DOME, BEAM ME UP !!! -> TRANSPORTER !!, QUADREAMVERB -> QUAD DREAMZ.

Levels: every program is within -3.8 to +3.0 dB of bypass on a plucked saw and a pad. The unit's programs keep their own
mix and EQ values; the 31 that are outliers (some boost the lows by 14 dB, some have the direct signal off) carry an
OUTPUT trim instead (`src/qd_trim.h`, from `tools/level_trim.py`). Defaults = Init (-0.3 / +1.2 dB, with a -2 dB OUTPUT trim).

Exempt from the "tail dies away" test: 77 VELOCITY ECHO- (99 % delay feedback). On the unit MIDI velocity pulled the
feedback down; the MPC gives effects no MIDI, so it echoes for a minute or more. The MIDI page and the eight MOD routings
are not recreated, for the same reason.

## MPC Sample (Knob FX)

| Knob | Normal | SHIFT |
|---|---|---|
| 1 | Decay (reverb decay) | Config |
| 2 | Time (left / mono delay time) | Rev Type |
| 3 | Effects (master effects level) | Feedbk (left / mono delay feedback) |

Program 0 on the MPC Sample is Init (EQ flat, chorus, one mono 300 ms echo, hall): it plays with the knobs alone, and
Time / Feedbk set the whole echo.

## Look

Drawn from photos of the unit and the front-panel drawing in its manual (reference only, never shipped): a charcoal 1U
rack panel with the headroom LEDs, INPUT and OUTPUT collet knobs, the 2x16 grey-green LCD, PAGE / VALUE rubber keys and
the twelve function keys with their red LEDs. GREASYCRATEZ is where the maker's logo is and QUAD DREAMZ is in the teal
outlined italic where the product name is. The menu-dive LCD module below the rack is ours and says so.

## CPU and memory

About 0.8 % of one desktop core per instance at 48 kHz (host_sim, 128-frame blocks), so a few percent of one MPC core.
Buffers (a few MB, sized for 96 kHz) are allocated in the constructor; nothing is allocated in `process()`. Plugin
identity (uid `QdDz`, parameter order, the Knob FX mapping) is permanent once released.

## What is our reading, and what is not implemented

See `docs/DESIGN.md` for the sources and the firmware decode. In short:
- From the unit: every program value (decoded from the EPROM), every range and step, the page wording, the
  configurations and their delay limits.
- Our reading: the reverb itself (a Keith Barr-style allpass loop; Barr designed the unit's hardware, but its microcode is
  not in the EPROM), the decay-to-RT60 curve, the 0-99 level curve, the LFO rates, the pitch detune method, the rotor's
  speeds and acceleration, what two of the program bytes mean (pitch input and LFO wave), the pre-delay mix direction,
  and the EQ output level (set to 0 in the factory programs).
- Not implemented: MIDI, the MOD routings, the Plus's sampling configuration, program storing (the MPC stores your
  settings with the project).

## Tests

`python tools/build_all.py`: DSP tests (`tests/dsp_test.cpp`: every program finite, under full scale, not silent and
quiet again after the input stops at 44.1 / 48 / 96 kHz; BEND off bit-identical; delay echoes land at the screen's time
in three configurations; reverse reverb swells, the gate closes; the ring modulator shifts a 1 kHz sine to 1100 Hz up and 900 Hz down; 6000 random blocks with configuration switching), the
three builds, the validator (0 errors, 0 warnings) and host_sim (PASS).

## Changes

- 0.2.4 (2026-12-28): switching presets quickly is much lighter on the MPC. A pick no longer clears the long sound memories in one go, and only the knobs that changed are sent to the screen, once you stop on a preset. The sound, the parameters and the presets are the same. Tested on the MPC Key 61 (MPC OS 3.11.0.12).
- 0.2.3 (2026-12-14): skin only: the Greasy.wtf mark on the BENT board. Sound, parameters and behaviour unchanged.
- 0.2.2 (2026-12-12): picking a preset in the MPC's PRESET menu now moves the knobs on the screen to the preset's values. Before, the sound changed but the knobs kept showing the old settings. Sound and parameters unchanged.
- 0.2.1 (2026-12-11): fixes the sound "occasionally panning left". The stereo chorus and flange taps are different
  lengths on each side, and mixed against the dry signal they cut the bass at different frequencies left and right;
  with a slow or square LFO that held for seconds (factory 00 pulled kicks about 8 dB to one side, then the other).
  Their wet output is now high-passed at 150 Hz (2-pole; ours, not the unit's), so the bass stays centred: 00 on
  kicks is now within 0.5 dB. Feedback inside the chorus / flange is unchanged. Level trims redone (16 moved; all
  programs still -3.8 to +3.0 dB of bypass). New **Init** program first in the list and as the start state; the
  factory programs now start at program 1, so a project that remembers a program by number lands one earlier (the
  sound saved in a project should come back from its own state either way; not checked on the MPC).
- 0.2.0 (2026-12-10): first public release. PLATE, ROOM, CHAMBER and HALL retuned against captures of a real unit.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

MIT, Copyright (c) 2026 GreasyCratez. The DSP is our own (the reverb follows the published structure of Keith Barr's
allpass-loop reverbs; no code of anyone else's). The factory program values are numbers read from a v1.07 EPROM image;
the image itself is not included or distributed. The fonts under `tools/fonts/` are OFL (licences included). Modelled on
the Alesis QuadraVerb and QuadraVerb Plus from their manuals and photos; no code or artwork of theirs is used.
"Alesis" and "QuadraVerb" are trademarks of their owner, used here only to say what this is modelled on. This project
is not made or endorsed by them.
