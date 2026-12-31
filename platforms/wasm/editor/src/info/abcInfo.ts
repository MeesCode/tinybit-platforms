export interface AbcEntry {
    text: string;
    abc?: string;
}

export interface AbcSection {
    title: string;
    body: AbcEntry[];
}

export const ABC_SECTIONS: AbcSection[] = [
    {
        title: 'Headers',
        body: [
            { text: 'Every score starts with header lines:' },
            { text: 'X:1 tune number. T:Title. M:4/4 meter. L:1/8 default note length. Q:1/4=120 tempo. K:C key.' },
            { text: 'A typical header block plus a few notes:', abc: 'X:1\nT:Example\nM:4/4\nL:1/8\nQ:1/4=120\nK:C\nCDEF GABc |' },
        ],
    },
    {
        title: 'Notes and accidentals',
        body: [
            { text: 'Uppercase letters C–B are the C major scale in octave 4. Lowercase c–b are octave 5.' },
            { text: 'Trailing , drops an octave (C, = C in octave 3). Trailing \' raises (c\' = C in octave 6).' },
            { text: 'Prefix ^ for sharp, _ for flat, = for natural.' },
            { text: 'Example mixing pitches and accidentals:', abc: 'K:C\n^C D _E =F C, c\'' },
        ],
    },
    {
        title: 'Durations',
        body: [
            { text: 'L:1/8 sets the default note length. A bare C is one default unit; C2 is two units; C/2 is half; C3/4 is three-quarters.' },
            { text: 'Example showing 1, 2, /2, and 3/4 durations:', abc: 'L:1/8\nK:C\nC C2 C/2 C3/4 C2 |' },
        ],
    },
    {
        title: 'Rests',
        body: [
            { text: 'z is a rest. z2 is twice the default length. Z is a whole-measure rest.' },
            { text: 'Example with rests:', abc: 'L:1/4\nK:C\nC z D z2 E |' },
        ],
    },
    {
        title: 'Bars and repeats',
        body: [
            { text: 'A single | ends a bar. || or |] ends a section. |: ... :| repeats the enclosed material once.' },
            { text: 'Example with a repeat:', abc: 'L:1/4\nK:C\n|: C D E F :| G A B c |]' },
        ],
    },
    {
        title: 'Chords',
        body: [
            { text: 'Square brackets group simultaneous notes. Up to 3 notes per chord in this engine.' },
            { text: 'C major, F major, G major chords:', abc: 'K:C\n[CEG] [FAc] [GBd] |' },
        ],
    },
    {
        title: 'Tuplets',
        body: [
            { text: '(3 marks the next three notes as a triplet (three notes in the time of two). (2 is a duplet, (5 a quintuplet, and so on.' },
            { text: 'Triplet example:', abc: 'L:1/8\nK:C\n(3CDE (3FGA c2 |' },
        ],
    },
    {
        title: 'Voices',
        body: [
            { text: 'A V: header introduces or switches to a voice. The engine supports up to 3 voices, played simultaneously.' },
            { text: 'Voice names are also how you pick a waveform: a name that starts with SINE, TRI, SQUARE, SAW, or NOISE plays that waveform (see Waveforms below). Any other name (e.g. V:MELODY) plays as SINE.' },
            { text: 'Two-voice example: a SQUARE-wave melody over a TRI-wave bass:', abc: 'L:1/8\nK:C\nV:SQUARE\nCDEF GABc |\nV:TRI\nC,4 G,4 |' },
        ],
    },
    {
        title: 'Waveforms',
        body: [
            { text: 'The start of a voice\'s name in its V: line picks its sound. Names are uppercase. A name that starts with none of these (V:MELODY), or no V: line at all, plays as SINE.' },
            { text: 'V:SINE (or V:SIN): a pure, soft tone. Good for gentle melodies.' },
            { text: 'V:TRI: soft and a little hollow, close to a sine. Good for basslines and flute-like melodies.' },
            { text: 'V:SQUARE (or V:SQR): hollow and buzzy, the classic chiptune lead.' },
            { text: 'V:SAW: bright and brassy. Good for chords, strings, and brass.' },
            { text: 'V:NOISE (or V:NSE): a hiss without a clear pitch, for drums, explosions, and wind. The note still matters: low notes rumble, high notes hiss.' },
            { text: 'The engine balances their loudness, so switching a voice to another waveform doesn\'t make it much louder or softer.' },
            { text: 'The full name tells voices apart. For two voices with the same waveform, add a number (or anything else) after it: V:SQUARE1 and V:SQUARE2 are two square voices. A later V: line with exactly the same name continues that voice.' },
            { text: 'Two square voices with NOISE drums:', abc: 'L:1/8\nQ:1/4=120\nK:C\nV:SQUARE1\ncdeg e2c2 | dedc B2G2 |\nV:SQUARE2\nC2E2 G2E2 | B,2D2 G,4 |\nV:NOISE\nc2 z2 c2 z2 | c2 z2 cc z2 |' },
        ],
    },
    {
        title: 'Engine limits',
        body: [
            { text: 'Notes per voice: 400. Voices per score: 3. SFX channel limit: 10 notes.' },
            { text: 'Sample rate: 22 kHz (browser playback retunes if the host AudioContext disagrees).' },
            { text: 'Waveforms: SINE, TRI, SQUARE, SAW, NOISE, one per voice (see Waveforms).' },
        ],
    },
    {
        title: 'Music vs SFX scores',
        body: [
            { text: 'A score annotated --@music is played through music(), which loops and has room for up to 400 notes per voice.' },
            { text: 'A score annotated --@sfx is played through sfx(), which is one-shot and is limited to 10 notes per voice.' },
            { text: 'Both kinds share 3 voices. The note-count badge in the Score tab reflects the limit of the kind you are editing.' },
            { text: 'Example of a short SFX phrase:', abc: 'L:1/8\nK:C\nc/4d/4e/4g/4' },
        ],
    },
];
