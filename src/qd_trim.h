// qd_trim.h - per-program Output trims in dB (written by tools/level_trim.py; do not edit by hand)
#pragma once
namespace qdp {
static const float kProgTrim[96] = {
     -2.0f,   // Init                   pluck  +1.3  pad  +3.1
      0.0f,   // 00 EQ+CRS+DLY+RVB      pluck  +0.7  pad  +0.2
      0.0f,   // 01 PRE EQ REVERB       pluck  +1.2  pad  +1.4
      0.0f,   // 02 POST EQ REVERB      pluck  +1.5  pad  +1.8
     -3.5f,   // 03 GATED REVERB        pluck  +5.5  pad  +2.7
      0.0f,   // 04 STEREO  CHORUS      pluck  +0.1  pad  +0.2
     -2.5f,   // 05 STEREO  FLANGE      pluck  +3.3  pad  +4.2
      0.0f,   // 06 PINGPONG DELAY      pluck  +1.1  pad  +2.4
      0.0f,   // 07 DETUNE  +12         pluck  +2.0  pad  +0.9
     -4.5f,   // 08 ROTOR CABINET       pluck  +6.4  pad  +6.1
      0.0f,   // 09 5 BAND PARA EQ      pluck  -0.1  pad  -0.5
      0.0f,   // 10 SMALL ROOM          pluck  +3.0  pad  +2.7
      0.0f,   // 11 MEDIUM ROOM         pluck  +1.9  pad  +2.1
      0.0f,   // 12 LARGE ROOM          pluck  +1.6  pad  +1.4
      0.0f,   // 13 SMALL HALL          pluck  +1.5  pad  +0.2
      0.0f,   // 14 MEDIUM HALL         pluck  +1.1  pad  -0.0
      0.0f,   // 15 Concert Hall 1      pluck  +0.7  pad  +1.4
      0.0f,   // 16 Concert Hall 2      pluck  +0.5  pad  +1.2
     -2.5f,   // 17 SML VOCALPLATE      pluck  +4.3  pad  +2.7
     -2.5f,   // 18 MED VOCALPLATE      pluck  +4.5  pad  +2.4
     -3.0f,   // 19 LRG VOCALPLATE      pluck  +5.0  pad  +3.9
      0.0f,   // 20 LO DIFUZ CHMBR      pluck  +1.0  pad  +0.4
      0.0f,   // 21 RICH CHAMBER        pluck  +0.9  pad  +0.7
      0.0f,   // 22 KINGS  CHAMBER      pluck  +1.6  pad  +1.4
     -6.5f,   // 23 SML TIGHT GATE      pluck  +8.1  pad  +5.5
     -1.5f,   // 24 BRITELITE GATE      pluck  +3.4  pad  +3.3
     -5.0f,   // 25 SMOOTH  GATE        pluck  +5.5  pad  +7.0
     -5.0f,   // 26 MEAN GATE           pluck  +6.8  pad  +4.3
     -5.5f,   // 27 GATE PLUS VERB      pluck  +7.2  pad  +5.2
      0.0f,   // 28 FLANGE/GATE         pluck  +1.1  pad  +0.9
      0.0f,   // 29 FLANGE/GATE 2       pluck  +2.1  pad  +2.9
      0.0f,   // 30 MONO  FLANGE        pluck  +0.3  pad  +1.2
      0.0f,   // 31 TRIGGER FLANGE      pluck  +1.1  pad  +0.8
      0.0f,   // 32 TWITCH FLANGER      pluck  -3.5  pad  -0.8
      0.0f,   // 33 MONO  CHORUS        pluck  +1.2  pad  +2.3
      0.0f,   // 34 CHORUS ROOM         pluck  -0.1  pad  +1.2
      0.0f,   // 35 CHORUS REVERB       pluck  -1.5  pad  -1.9
      0.0f,   // 36 CHORUS DELAY        pluck  -0.3  pad  +0.3
      0.0f,   // 37 STEREO PITCH        pluck  -0.1  pad  -0.9
     -5.0f,   // 38 LOOSE ROTOR         pluck  +6.7  pad  +6.5
      0.0f,   // 39 SLOW ROTOR          pluck  -1.8  pad  -1.8
      0.0f,   // 40 167 ms DELAY        pluck  +0.9  pad  +1.7
      0.0f,   // 41 250 ms DELAY        pluck  +1.3  pad  +2.5
      0.0f,   // 42 500 ms DELAY        pluck  +1.9  pad  +2.8
      0.0f,   // 43 1500 ms DELAY       pluck  -0.2  pad  +0.4
      3.0f,   // 44 ECHO 2the LEFT      pluck  -5.1  pad  -2.1
     -2.0f,   // 45 ECHO-FLANGE         pluck  +3.0  pad  +4.0
      0.0f,   // 46 FLANGED ECHOES      pluck  +0.7  pad  +0.9
     -3.5f,   // 47 FLANGED ECHO 2      pluck  +5.2  pad  +2.8
     -1.5f,   // 48 REVERSE ECHO        pluck  +3.4  pad  +1.3
     -2.5f,   // 49 PichReversEcho      pluck  +4.2  pad  +4.3
      0.0f,   // 50 RAD KICK            pluck  +2.9  pad  +0.9
      0.0f,   // 51 AMAZING BASS        pluck  +1.4  pad  +1.3
     -2.0f,   // 52 BALLAD SNARE 1      pluck  +3.8  pad  +3.4
      0.0f,   // 53 BALLAD SNARE 2      pluck  +0.3  pad  -1.0
      0.0f,   // 54 WET RHYTHM GTR      pluck  -0.6  pad  -0.4
      0.0f,   // 55 WET ECHO GTR        pluck  -0.9  pad  +0.8
      0.0f,   // 56 SKANK GUITAR        pluck  -1.5  pad  -1.2
     -2.5f,   // 57 LEAD GUITAR 1       pluck  +4.4  pad  +4.1
      0.0f,   // 58 Lead Guitar 2       pluck  -0.7  pad  -0.5
      0.0f,   // 59 GREASE GUITAR       pluck  +0.7  pad  +0.8
      3.5f,   // 60 CONCERT GUITAR      pluck  -6.0  pad  -5.1
      7.5f,   // 61 ACOUSTIC GTR        pluck  -9.6  pad  -7.8
      0.0f,   // 62 ROCK ACOUSTIC       pluck  -1.9  pad  -1.9
      0.0f,   // 63 CHORUSTRINGS 1      pluck  +1.0  pad  +0.2
      0.0f,   // 64 CHORUSTRINGS 2      pluck  +2.5  pad  +1.4
      0.0f,   // 65 TINES CHORUS+       pluck  -0.3  pad  +1.8
     -1.5f,   // 66 SLEUTH PLATE        pluck  +3.2  pad  +1.8
      0.0f,   // 67 SUSPEDAL ROTOR      pluck  -1.1  pad  -0.8
      0.0f,   // 68 STEREO SPREAD1      pluck  +2.0  pad  +1.9
     -3.0f,   // 69 STEREO SPREAD2      pluck  +4.7  pad  +3.9
      0.0f,   // 70 DELAYED REVERB      pluck  +1.4  pad  +2.8
     12.0f,   // 71 DEEP SPACE EKO      pluck -15.5  pad -13.2
     -1.5f,   // 72 RONG WAY VERB       pluck  +2.9  pad  +3.4
      0.0f,   // 73 VERB SHIFTER        pluck  -0.1  pad  +1.9
      0.0f,   // 74 MULTI  VOCAL        pluck  -1.4  pad  -1.1
     10.0f,   // 75 MARBLE DOME         pluck -12.1  pad -10.7
      0.0f,   // 76 VELOCITY ECHO+      pluck  -0.6  pad  -1.6
      0.0f,   // 77 VELOCITY ECHO-      pluck  +2.4  pad  -0.5
      0.0f,   // 78 VELOCITY+REVRB      pluck  +0.7  pad  -2.2
      0.0f,   // 79 VELOCITY-REVRB      pluck  +2.4  pad  +1.5
     -7.0f,   // 80 ROUGH TUBE !        pluck  +9.0  pad  +3.8
     -1.5f,   // 81 ROUGH PIPE !        pluck  +2.3  pad  +3.2
      0.0f,   // 82 TRANSPORTER !!      pluck  -3.2  pad  -3.8
      0.0f,   // 83 VERBATUM DELI       pluck  -0.9  pad  -0.0
      0.0f,   // 84 QUAD DREAMZ         pluck  -1.0  pad  -0.7
     -8.0f,   // 85 ELECTRIC BLUE!      pluck  +9.7  pad  +7.0
     -2.5f,   // 86 DTUNE~SPRD~RVB      pluck  +4.1  pad  +1.5
      0.0f,   // 87 CHRUS~ECHO~RVB      pluck  +1.7  pad  +2.6
      0.0f,   // 88 FLANG~ECHO~RVB      pluck  +0.8  pad  +0.6
     -1.5f,   // 89 DEMO CONFIG         pluck  +1.3  pad  +3.4
      0.0f,   // Bent: Clock Sag        pluck  +0.8  pad  +1.5
      0.0f,   // Bent: Scrambled RAM    pluck  +0.4  pad  +1.7
      0.0f,   // Bent: Leaky Tank       pluck  +0.6  pad  +0.3
      0.0f,   // Bent: Dying DAC        pluck  +0.1  pad  +1.6
      0.0f,   // Bent: Bit Rot Echo     pluck  -0.5  pad  -0.1
};
}  // namespace qdp
