# Quad Dreamz design notes

Modelled on the Alesis QuadraVerb (1989) and the QuadraVerb Plus firmware. Sources, all reference only, saved in
`briefs/QuadDreamz-ref/`: the QuadraVerb reference manual v1.0 (a scan; pages rendered to `manpages/`), the Plus
addendum, front-panel photos of the original, Plus and later models, and the manual's front-panel drawing. Plus a
v1.07 EPROM image the user supplied: only numbers read from it are used (the factory programs, the page wording); the
image is not in the project or the plugin.

Airwindows has no QuadraVerb model (checked 2026-12-09), so none of its code is used. The reverb is our own, built the
way Keith Barr (who designed the unit's hardware) built his allpass-loop reverbs.

## The EPROM (tools/qv_factory.py)

- The image's low eight address lines are wired in reverse: logical byte `a` is at `(a & ~0xFF) | rev8(a & 0xFF)`.
  Found by trying permutations of the low address bits until the strings read as text. (In-joke for BENT SCRAMBLE.)
- Factory programs: name at `0xD368 + 0x80 * n` (14 characters), its 0x72 data bytes just before the name.
- Bytes inside a program (p = offset; u16 = 16-bit, big end first):

| Section | Bytes |
|---|---|
| EQ | low f u16@8, low amp u16@10 (`(v-280) * 0.05` dB), mid f @12, mid bandwidth p14/100 oct, mid amp @15, high f @17, high amp @19, rotor high level p21-20 dB, low-mid f @22, width p24, amp @25, high-mid f @27, width p29, amp @30 |
| Graphic EQ (config 2) | p8..p18, dB = v-14 |
| Pitch | mode p34, input p35 (our reading), LFO wave p36 (our reading; reverb chorus in config 4), speed p37, depth p38, feedback p40, detune p41-99, rotor separation p42, motor p43, rotor speed p44, trigger flange p45 |
| Delay | type p47, input p48, input mix p49, left time u16@50, left feedback p52, right time u16@53, right feedback p55 |
| Reverb | type p58, input 1 p60, input 2 p61, input mix p62, pre-delay p63, pre-delay mix p64, decay p65, diffusion p66, low decay p67, high decay p68, density p69, gate p70, hold p71, release p72, gated level p73 |
| Config / mix | config p76; direct select p77, direct p78, master p79, pitch p80, delay p81, reverb p82 |
| MIDI mod table | 8 x 3 bytes at the end: ignored (no MIDI for effects) |

Checked against the names: "167 ms DELAY", "250 ms DELAY", "500 ms DELAY", "1500 ms DELAY" decode to those times;
program 00 decodes to config 0, stereo chorus, stereo delay 229 / 396 ms, hall. Values are clamped to the manual's
ranges; ten names are changed (brands, a person, a catchphrase; list in the README).

## Behaviour: the unit's numbers and our readings

| Item | Source | Ours |
|---|---|---|
| Configurations | manual + Plus addendum: 7 usable configs (the 8th, sampling, needs MIDI) | all seven; a config change crossfades the wet path over 12 ms and clears the sections |
| Delay limits | manual: configs 0/1/5/6 mono 800 ms, stereo 400 ms; configs 2/3 mono 1500 ms, stereo 750 ms | the same clamps, shown on screen as `MAX` |
| Multi-tap | addendum: 8 taps, each time relative to the previous, total <= 1500 ms, volume, pan, feedback; master feedback | same |
| Reverb types | manual: Plate, Room, Chamber, Hall, Reverse; "2" variants in config 4 | 4 input allpasses, a 4-stage loop (modulated allpass, allpass, optional third allpass for the "2" types, delay, HF and LF damping), a rising-gain tap bank at the input of PLATE / ROOM (the swell), loop output taps pulled early for CHAMBER / HALL (HALL also gets a second, later tap set), a fixed output tone (one-pole 2.2 kHz + broad -1.2 dB cut at 4.5 kHz + -1.4 dB high shelf + 16 kHz low-pass); reverse = 24 rising taps up to 1.2 s |
| Decay | manual: 00-99 | per-type RT60 table at DECAY 0, 10 .. 80, 90, 99 (log-space interpolation) measured on captures of a real unit (mansardian, Freesound, CC BY 4.0); 90 and 99 extrapolated, capped at 30 s; the loop gain is set so the measured RT60 lands on it |
| Low / high decay | manual: 0 to -60 | LF cut and HF one-pole in the loop, scaled by the value (our curve); HIGH 0 = no damping at all (the unit has none) |
| Gate | manual: hold, release, gated level 0-99 | opens on the reverb input's envelope, holds, releases toward the gated level |
| Pre-delay mix | manual: Pre <00-99> Post | 0 = all through the pre-delay (our reading of the direction) |
| Pitch | manual: chorus, flange, detune, phaser, LFO speed / depth, triangle / square, feedback, trigger flange | chorus 12 ms +-8 ms, flange 0.3-10 ms with feedback, detune by two crossfaded taps in a 40 ms window (cents), 6-stage phaser 160 Hz-4 kHz, square LFO slightly rounded; LFO 0.05-10 Hz (our curve) |
| Rotor | manual: separation, motor, speed slow / fast, high rotor level | horn 0.83 / 6.8 Hz, drum 0.70 / 5.9 Hz, 800 Hz crossover, acceleration about 0.8 s up and 3.5 s down, Doppler + AM (our numbers) |
| Ring mod | addendum: spectrum shift 1-300 Hz, output mix Down <> Up | a frequency shifter: Hilbert allpass pair + quadrature oscillator, down and up sidebands mixed |
| Resonators | addendum: 5 tuned, -24..+36 semitones (0 = C3), decay 0-99 | 5 damped combs, panned across the field |
| EQ | manual: frequencies, bandwidth .20-2.55 oct, +-14 dB; graphic 11 bands | RBJ shelves and peaks; graphic as 11 peaking bands at 1 octave |
| Levels | manual: 0-99 | `1.6 * v / 99` linear (our curve) |
| Converter | 16-bit, 20 kHz | ours: 16-BIT quantises the wet path and low-passes it at 20 kHz, CLEAN does neither |
| Output | | a soft knee above -1 dBFS that never passes 0 dBFS (the DAC's rails) |

Level rule: the unit's programs keep their mix values; 32 carry an OUTPUT trim (`src/qd_trim.h`, `tools/level_trim.py`).
Measured 2026-12-09 with `level_check`: defaults +1.4 / -0.5 dB, programs -3.8 to +3.0 dB, peak 0.98.

## BENT (GC-57)

Board parts: U1 the reverb DSP, U2 / U3 32K delay RAMs, U4 the 16-bit DAC, X1 the 12 MHz crystal, U5 the v1.07 EPROM.

| Bend | What it does |
|---|---|
| CLOCK | finger on the crystal: the output (dry runs through the converters too, as on the unit) is sample-and-held, rate down to 1/16 |
| BITS | data lines lifted: the output drops from 16 to 4 bits |
| SCRAMBLE | two address lines swapped on the delay RAM: echoes come back from the wrong places |
| LEAK | reverb output bleeds into the delay input |
| DRIFT | the LFO's timing cap warmed: chorus and delay times wander |
| OVERLOAD | the DAC's reference pulled down: the output crunches, levelled back to the input's loudness |
| CHIP | which RAM the scramble wire lands on (Lo / Hi / Both) |
| BEND | master; off is bit-identical to the stock unit (tested) |

## Face

Built by `tools/make_skin.py` (brief `briefs/QuadDreamz-brief.md`), 4 compare rounds against
`briefs/QuadDreamz-ref/photo_front.jpg` and the close-ups of the original unit.

| Part | Real unit (photos, manual drawing) | Ours |
|---|---|---|
| Panel | 1U, matte charcoal, ears with oblong slots, screws | same, 1268 x 140 on every tab (a little taller than 1U for touch) |
| Headroom LEDs | CLIP red, -6 / -12 / -18 dB green | same |
| Logos | white maker wordmark, teal extra-bold italic outlined product name, thin blue rule, subtitle in small italic caps | GREASYCRATEZ in the maker's place (our letterforms), QUAD DREAMZ in teal italic outlined small caps, the rule, "20K BANDWIDTH SIMULTANEOUS CRATE-DUG EFFECTS PROCESSOR" |
| INPUT / OUTPUT | tall black fluted collet knobs, white pointer | live film-strip knobs, fluted, white pointer, seen from above |
| LCD | 2x16 dot matrix, grey-green, unlit | same font and size; lit green so it reads; line 2 is live (the page's main choice) |
| Keys | grey rubber PAGE / VALUE with outlined triangles; 12 function keys with red LEDs, white bold italic labels | same; the current section's LED lit; BYPASS 0 is a live toggle |
| POWER, Plus badge | push button; blue printed box on the Plus | same; the box says PLUS / GC-QD4 |
| Menu dive | none (ours) | the unit's LCD pages blown up, 4 Q-Link columns of 4 cells, captioned "MENU · THE UNIT'S LCD, BLOWN UP · OURS" |

Still differs: knobs face-on (a film strip must work face-on), the lit LCD, flat ear slots and screws, rack text about
12 px tall (true proportions on a 140 px rack).
