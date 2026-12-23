# util

Support code with **nothing of the games** in it: text, files in memory,
checksums, small containers. Any program could use it.

| File | What it does |
|---|---|
| `fileData.h/.cpp` | Reads a whole file into memory; a name not found is looked for in its folder in any case (on Linux names tell capitals from small letters). |
| `exepack.h/.cpp` | Unpacks a DOS program compressed with EXEPACK (Microsoft's linker), giving its program image. |
| `midiFile.h/.cpp` | Reads a standard MIDI file into its messages (system exclusive included), each with its time in milliseconds, and its cue points (what a game reads to follow its song). |
| `sn76496.h/.cpp` | The Tandy's (and PCjr's) sound chip, emulated: three square-wave tones with their divider and attenuation, written a byte at a time. |
| `saa1099.h/.cpp` | The Game Blaster's sound chip (it has two), emulated: six square-wave tones with octave, frequency and an amplitude a side, written by register. |
| `utf8.h/.cpp` | Reads UTF-8 text one character at a time (a stray byte stays as it is) and writes one character as UTF-8. |
| `crc32.h/.cpp` | The CRC-32 of some bytes, to recognise the players' files. |
| `cdImage.h/.cpp` | A CD's image (a `.cue` with one file for the disc or one for each track, `.bin` or `.wav`; a CloneCD `.ccd` with its `.img`; or an `.iso` alone, without audio; sectors of 2352 or 2048 bytes): the files of its data track (ISO 9660), read a sector at a time, and its tracks (where each audio track starts and how long it is). |
| `translation.h/.cpp` | A game's texts in another language: our files of `key = value` lines (UTF-8, `#` comments); and what the fonts need for its letters: an accented letter split into its letter and its mark, the Cyrillic letters that look like Latin ones, the other case. |
| `pictureFilter.h/.cpp` | The picture filters the window can enlarge a frame with: soft, Scale4x (Scale2x twice) and xBRZ 4x (`ThirdParty/xBRZ`, in slices of rows on several cores). |
| `snesPpu.h/.cpp` | The Super Nintendo's picture chip in mode 1: two backgrounds of 16 colours and one of 4, the sprites, the colour maths (adding the sub screen or a fixed colour), the brightness, and a scroll for each line (HDMA), the two windows (also set line by line); written by register, as the console's programs do; also how many points of a sprite show (to follow what it draws); ours: a mark drawn in the tile above a letter (the translations' accented capitals) and a black outline around the letters of the text layer. |
| `snesApu.h/.cpp` | The Super Nintendo's sound unit: the SPC700 processor with its RAM, timers and ports, and the S-DSP that mixes 8 voices of BRR samples (envelopes, noise, pitch modulation, echo) at 32 kHz; it runs the game's own sound program. Not the chip's: two groups of samples, each with its own volume (a game's music and effects). |
| `blockingTask.h/.cpp` | A function that runs a step at a time, for code written to wait in loops (a program's menus waiting for the next frame): on its own thread, but only while the caller waits for it; cancelled where it waits. |
| `squareWave.h` | A square wave's mean over one sample, so the emulated chips do not whistle. |

Uses: only the C++ standard library. Never includes a header of another layer.
