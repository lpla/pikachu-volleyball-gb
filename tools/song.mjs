// bgm.mp3, 150 BPM, 4/4. Each string holds a bar of sixteenth notes.
// A dash ties the preceding note. A dot leaves the slot empty. CH2 is
// written at sounding pitch, normally one octave above the sampled bass.
// Its pulse oscillator cannot play the original low E1, F1, G1, A1 or B1.
// The riff has two simultaneous octaves. Let the narrow pulse
// supply the upper harmonic and double it in the gaps in the bass.
const riffC = 'C5 . B4 .  C5 . B4 C5  . C5 B4 .  C5 . B4 .';
const riffA = 'A4 . G4 .  A4 . G4 A4  . A4 G4 .  A4 . B4 .';
const bassC = 'C3 . B5 .  C3 . B5 C3  . C3 B2 .  C3 . B2 .';
const bassA = 'A2 . G5 .  A2 . G5 A2  . A2 G2 .  A2 . B2 .';

// Quiet pickup into a much brighter answer one octave up.
const call = '. . E5 .   E5 . F5 .   G5 . C5 .  C6 . B5 .';
const answer = 'A5 - - G5  - - F5 -   - - - -    - - - -';
const refrain = 'A5 - - -  C6 - - -   D6 - - -   C6 - - -';
const turn = 'G5 - - -   - - - -    - - C6 -   B5 - Bb5 -';
const a = 'A2 . A3 .   A2 . A3 .   A2 . A3 .  A2 . A3 .';
const g = 'G2 . G3 .   G2 . G3 .   G2 . G3 .  G2 . G3 .';
// In the refrain the bass plays short eighths. The alternate slots
// carry quieter fragments of the sustained harmony on the recording.
const harmonyA = 'A2 E5 A3 E5  A2 E5 A3 E5  A2 E5 A3 E5  A2 E5 A3 E5';
const harmonyG = 'G2 D5 G3 D5  G2 D5 G3 D5  G2 D5 G3 D5  G2 D5 G3 D5';
const harmonyC = 'C3 C5 C4 C5  C3 C5 C4 C5  C3 C5 C4 C5  C3 C5 C4 C5';

// CH1, CH2 and the drum pattern. drumParts below chooses the
// sampled hits. Only cymbal attacks need a layer of CH4 noise.
// C = crash, K = kick, S = snare, h = hat, r = softer snare.
export const bars = [
  // The G bends up over a six-note counterline at 2.6 seconds.
  [
    'G5 F#5 G5 A5  G5 . . .  G5 F#5 G5 A5  G5 . . .',
    'G3 - . .      . . . .   G3 - . .      . . . .',
    '.... .... C... ....',
  ],
  [
    'G5 - - -  A5 - Bb5 -  B5 - G5 -  - - - -',
    'G2 - . .  . . . .     . . C4 D4  E4 G4 C5 E5',
    'C... .... SrC. ....',
  ],

  [riffC, bassC, 'C.S. K.S. h.S. K.S.'],
  [riffA, bassA, 'K.S. K..K h.S. K.S.'],
  [riffC, bassC, 'C.S. K.SK hKS. K.S.'],
  [riffA, bassA, 'K.S. K.S. hKS. K.S.'],
  [riffC, bassC, 'C.S. ...K h.S. K.S.'],
  [riffA, bassA, '.... K.S. hKS. K.S.'],
  [riffC, bassC, 'C.S. K.SK .K.. K.S.'],
  [riffA, bassA, '..S. ..SK h.S. Kr.r'],

  [call, 'G2 . E3 .  G2 . E3 .   G2 . G3 .  G2 . G3 .', '..S. ..SK h.S. K.S.'],
  [answer, a, 'K.S. K.S. hKS. ..S.'],
  [
    '. . D5 .  D5 . E5 .  F5 . B4 .  B5 . A5 .',
    'A2 . D3 .  A2 . D3 .  A2 . B3 .  A2 . B3 .',
    '..S. K.SK hKS. K...',
  ],
  ['G5 - - A5  - - G5 -  - - - -  - - - -', g, 'K... K.SK .K.. K...'],
  [call, 'G2 . E3 .  G2 . E3 .  G2 . C4 .  G2 . C4 .', '..S. ..SK hKS. ..S.'],
  ['A5 - - G5  - - F5 -  - - - -  G5 - A5 -', a, '..S. K..K .KS. K...'],
  [
    'B5 - - -  G5 - - -  A5 - - -  B5 - - -',
    'B2 B4 B3 B4  B2 B4 B3 B4  A2 C5 A3 C5  A2 D5 A3 D5',
    'C... K.S. ..S. K...',
  ],
  [
    'C6 - - -  - - - -  - - - -  B5 - Bb5 -',
    'C3 C5 C4 C5  C3 C5 C4 C5  C3 C5 C4 C5  C3 G5 C4 G5',
    'C.S. K.S. K... S.S.',
  ],

  [refrain, harmonyA, '..S. K.S. K.S. K.S.'],
  [turn, harmonyG, 'K.S. K.SK .K.. K...'],
  [refrain, 'A2 A4 A3 A4  A2 A4 A3 A4  A2 A4 A3 A4  A2 A4 A3 A4', 'C.S. ..S. K... K.S.'],
  [turn, 'G2 D5 G3 D5  G2 D5 G3 D5  G2 F#5 G3 F#5  G2 F#5 G3 F#5', 'K.S. K.SK hKS. K...'],
  [
    'A5 - - -  C6 - - -  D6 - - -  C6 - D6 -',
    'A2 A4 A3 A4  A2 A4 A3 A4  A2 A4 A3 A4  A2 C5 A3 D5',
    'C... K.S. K.S. K...',
  ],
  [
    'E6 - D6 -  E6 - C6 -  - - C6 -  D6 - E6 -',
    'E2 E5 D3 D5  E2 E5 A2 -  - - C3 -  D3 - E3 -',
    'K.S. ..C. K.S. S.S.',
  ],
  [
    'F6 - - -  A5 - - -  B5 - - -  D6 - - -',
    'F2 D5 F3 D5  F2 F4 F3 F4  B2 B4 B3 B4  B2 B4 B3 B4',
    'C.S. K.S. K.S. K.S.',
  ],
  ['C6 - - -  - - - -  - - - -  - - - -', harmonyC, '..S. K... K.S. K.S.'],
];

// The noise channel plays one hit on a grid. The sampled kit also
// preserves combinations and ornaments audible in the MP3. These
// changes affect only the percussion, leaving both pulse parts intact.
export const drumParts = {
  flam: [8, 16], // kick, snare and crash
  roll: [24], // three strokes, 70 ms apart
  rest: [25], // the previous sample already includes this stroke
  snareCrash: [374],
  snare: [306],
  // K normally has a simultaneous closed hat. These kicks are bare.
  // The quiet one at 10 s is absent from the noise transcription.
  kick: [
    55, 71, 73, 89, 100, 103, 121, 124, 135, 137, 151, 167, 185, 199, 201, 204, 215, 217, 231, 233,
    247, 249, 311, 313, 343, 345,
  ],
};
