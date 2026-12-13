# util

Support code with **nothing of the games** in it: text, files in memory,
checksums, small containers. Any program could use it.

| File | What it does |
|---|---|
| `fileData.h/.cpp` | Reads a whole file into memory. |
| `midiFile.h/.cpp` | Reads a standard MIDI file into its messages (system exclusive included), each with its time in milliseconds. |
| `sn76496.h/.cpp` | The Tandy's (and PCjr's) sound chip, emulated: three square-wave tones with their divider and attenuation, written a byte at a time. |
| `saa1099.h/.cpp` | The Game Blaster's sound chip (it has two), emulated: six square-wave tones with octave, frequency and an amplitude a side, written by register. |
| `utf8.h/.cpp` | Reads UTF-8 text one character at a time (a stray byte stays as it is) and writes one character as UTF-8. |
| `squareWave.h` | A square wave's mean over one sample, so the emulated chips do not whistle. |

Uses: only the C++ standard library. Never includes a header of another layer.
