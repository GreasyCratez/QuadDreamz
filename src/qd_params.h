// qd_params.h - Quad Dreamz parameter list.
//
// SPDX-License-Identifier: MIT
//
// PARAMETER ORDER IS FROZEN once released (saved projects, the skin, the Q-Links and the MPC Sample Knob FX mapping
// depend on it). Only ever append.
//
// The order follows the 1989 rack unit's own pages (its reference manual's page chart and the LCD page order in its
// firmware), section by section: the front-panel knobs and BYPASS, CONFIG, REVERB, DELAY, PITCH, the rotor (the
// unit's "Lezlie"), EQ (3/5-band parametric, then the 11-band graphic), MIX, then the four things the later "Plus"
// firmware added (auto-pan / tremolo, the ring modulator, the resonators, the 8-tap delay), then ours, then BENT.
// Every value is the unit's own number (Decay 00-99, Pre-Delay 000-140 ms, Diffusion 1-9, ...), so a page chart or
// a printed patch sheet from 1989 can be typed straight in.

#pragma once

namespace qdp {

enum P
{
    kLevel,                 // OUTPUT knob on the front panel. Parameter 0 is nudged by the host on load: harmless.
    kInput,                 // INPUT knob: drive into the 16-bit converter (the headroom LEDs' job on the real unit)
    kBypass,                // BYPASS button: direct signal only (pre-EQ), as the unit does
    kConfig,                // CONFIGURATION: the signal path and which four effects run (7 with the Plus ones)

    // --- REVERB ----------------------------------------------------------------------------------------------------
    kRvType,                // PLATE / ROOM / CHAMBER / HALL / REVERSE (the LCD adds 1 or 2: 2 = the 3-band config)
    kRvIn1, kRvIn2,         // REVERB INPUT 1 (Pre-EQ, Post-EQ, Pitch Out, Delay Mix) / INPUT 2 (Pitch Out, Delay Out)
    kRvInMix,               // REVERB INPUT MIX 1 <00..99> 2 (stored 0..198 like the unit)
    kRvPreDelay,            // 000..140 ms
    kRvPreMix,              // PRE-DELAY MIX Pre <00..99> Post (stored 0..198)
    kRvDecay,               // 00..99 (REVERSE TIME on the Reverse type)
    kRvDiffusion,           // 1..9
    kRvDensity,             // 1..9
    kRvLoDecay,             // LOW FREQUENCY DECAY -00..-60
    kRvHiDecay,             // HIGH FREQUENCY DECAY -00..-60
    kRvGate,                // REVERB GATE On/Off
    kRvGateHold,            // 00..99
    kRvGateRelease,         // 00..99
    kRvGatedLevel,          // 00..99 %
    kRvChorus,              // REVERB CHORUS On/Off (the 3 BAND EQ>REVERB configuration only)

    // --- DELAY -----------------------------------------------------------------------------------------------------
    kDlType,                // MONO / STEREO / PING PONG / MULTI TAP (Plus)
    kDlInput,               // DELAY INPUT 1: Pre-EQ / Post-EQ
    kDlInMix,               // DELAY INPUT MIX 1 <00..99> Pitch (stored 0..198)
    kDlLTime, kDlLFb,       // LEFT (or MONO) DELAY TIME ms, FEEDBACK 00..99 %
    kDlRTime, kDlRFb,       // RIGHT DELAY TIME ms, FEEDBACK (Stereo only)

    // --- PITCH -----------------------------------------------------------------------------------------------------
    kPtMode,                // MONO CHORUS / STEREO CHORUS / MONO FLANGE / STEREO FLANGE / PITCH DETUNE / PHASE SHIFTER
    kPtInput,               // Pre-EQ / Post-EQ
    kPtWave,                // LFO WAVESHAPE Triangle / Square
    kPtSpeed, kPtDepth,     // LFO SPEED / DEPTH 00..99 (also the phaser's)
    kPtFeedback,            // PITCH FEEDBACK 00..99 %
    kPtTrigger,             // TRIGGER FLANGE On/Off
    kPtDetune,              // DETUNE AMOUNT -99..+99

    // --- ROTOR (the unit's "Lezlie" configuration) -----------------------------------------------------------------
    kRtSeparation,          // STEREO SEPARATION 00..99
    kRtMotor,               // MOTOR CONTROL Off/On
    kRtSpeed,               // SPEED Slow/Fast
    kRtHiLevel,             // HIGH ROTOR LEVEL -20..+06 dB

    // --- EQ: 3 and 5 band parametric -------------------------------------------------------------------------------
    kEqLoF, kEqLoA,         // LOW EQ FREQUENCY 20..999 Hz, AMPLITUDE -14..+14 dB
    kEqLmF, kEqLmW, kEqLmA, // LOW MID (5 band only)
    kEqMidF, kEqMidW, kEqMidA,
    kEqHmF, kEqHmW, kEqHmA, // HIGH MID (5 band only)
    kEqHiF, kEqHiA,
    // --- EQ: the 11-band graphic (GRAPHIC EQ>DELAY) ----------------------------------------------------------------
    kGeq16, kGeq32, kGeq62, kGeq126, kGeq250, kGeq500, kGeq1k, kGeq2k, kGeq4k, kGeq8k, kGeq16k,

    // --- MIX -------------------------------------------------------------------------------------------------------
    kMxDirectSel,           // DIRECT SIGNAL Pre-EQ / Post-EQ (+ Plus: Post-EQ Panning / Post-EQ Tremolo)
    kMxDirect,              // DIRECT SIGNAL LEVEL 00..99
    kMxMaster,              // MASTER EFFECTS LEVEL 00..99
    kMxEq, kMxPitch, kMxDelay, kMxReverb,   // the four effect outputs (Pitch = Rotor / Ring / Resonator out there)

    // --- Plus firmware ---------------------------------------------------------------------------------------------
    kPnDepth, kPnSpeed,     // EQ PANNING / TREMOLO DEPTH and SPEED 00..99
    kRgShift,               // RING MOD SPECTRUM SHIFT 1..300 Hz
    kRgMix,                 // RING MOD OUTPUT MIX Down <00> Up (stored 0..198)
    kRgDlMix,               // DEL/REVERB INPUT MIX Down <00> Up (stored 0..198)
    kRsDecay,               // RESONATOR DECAY 00..99
    kRsTune1, kRsTune2, kRsTune3, kRsTune4, kRsTune5,   // RESONATOR 1..5 TUNE -24..+36 semitones (00 = C3)
    kMtFeedback,            // MULTI TAP MASTER FEEDBACK 00..99 %
    kMt1Time, kMt1Vol, kMt1Pan, kMt1Fb,    // TAP n DELAY TIME (after the tap before it), VOLUME, PANNING, FEEDBACK
    kMt2Time, kMt2Vol, kMt2Pan, kMt2Fb,
    kMt3Time, kMt3Vol, kMt3Pan, kMt3Fb,
    kMt4Time, kMt4Vol, kMt4Pan, kMt4Fb,
    kMt5Time, kMt5Vol, kMt5Pan, kMt5Fb,
    kMt6Time, kMt6Vol, kMt6Pan, kMt6Fb,
    kMt7Time, kMt7Vol, kMt7Pan, kMt7Fb,
    kMt8Time, kMt8Vol, kMt8Pan, kMt8Fb,

    // --- ours (not on the unit) ------------------------------------------------------------------------------------
    kConverter,             // 16-Bit (the unit's linear 16-bit converters and 20 kHz bandwidth on the wet path) / Clean

    // --- BENT page: circuit bends on the DSP board, all inert while Bend is down -----------------------------------
    kBClock,                // the DSP's master clock slowed by a finger on the crystal: the wet path drops in rate
    kBBits,                 // data lines lifted off the RAM: the wet path loses bits
    kBScramble,             // two address lines swapped on the delay RAM: reads jump to the wrong places
    kBLeak,                 // the reverb output bled back into the delay input
    kBDrift,                // the LFO's timing cap warmed with a fingertip: chorus and delay times wander
    kBOverload,             // the output DAC's reference pulled down: it hits the rails
    kBChip,                 // which RAM chip the scramble wire lands on: Lo / Hi / Both
    kBend,                  // the master toggle: down = the stock unit, bit for bit

    kNumParams
};

constexpr int kNumConfigs = 7;
enum Config { cfgQuad, cfgRotor, cfgGraphic, cfgFiveBand, cfgThreeBand, cfgRing, cfgResonator };

}  // namespace qdp
