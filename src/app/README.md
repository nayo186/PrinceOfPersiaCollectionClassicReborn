# app

The programs as the player sees them: start-up, menus, options. **One
program for each version**, each in its folder, since their engines share
nothing of their own (a mistake in one never stops the other): each uses
only its own `core/` folder and the common `util/` and `platform/`, and
writes its own files in `UserData`.

Uses: every layer below (`util/`, `platform/`, `core/`).

## pop1dos/ — PrinceOfPersia.exe (DOS 1.3 and 1.0)

| File | What it does |
|---|---|
| `main.cpp` | Start of the program: reads the options (`--game-folder`, `--language` chosen in the launcher (loads the translation `Languages/pop1dos-<code>.txt` next to the program and notes in the log the letters our fonts of the story pictures lack), `--title-picture` to draw the title screen for the launcher into `UserData/launcher/pop1dos-title.bmp`, the original's `improved` word and level number, `--level`, `--room`, `--test-shot`, `--test-keys`, `--test-ticks`, `--test-steps`, `--test-shots`, `--start`, `--test-music` to write a song as the sound device plays it to `UserData/music/<n>.wav`, `--test-sound <device>` for a sound device in tests and in `--test-music`, `--test-graphics <vga|ega|cga|tandy|hercules>` for the graphics card, `--test-crt` for the old monitor's look and `--test-window` to capture the window too (`--test-window-size <w>x<h>` for its size), `~` for Esc and `^` for the pad's B in the test steps) and runs the game in ticks of 1/60 s (its window says the game and its version, e.g. "Prince of Persia · MS-DOS 1.3"), passing it the keys pressed and held; writes `UserData/play.log`; opens the sound (not in test runs, which are silent). In test runs errors only go to the log. |
| `optionsFile.h/.cpp` | The player's options (full screen, the graphics card, the CRT filter, the sound device, the volumes) in `UserData/options.ini`; read at the start (an older file's `music=` gives the device), written when the game's menu or Alt+Enter changes them. Test runs neither read nor write it. |

## pop1snes/ — PrinceOfPersiaSNES.exe (Super Nintendo)

| File | What it does |
|---|---|
| `main.cpp` | Start of the program: `--game-folder` (the ROM's folder), `--title-picture` to draw the title for the launcher into `UserData/launcher/pop1snes-title.bmp`, the tests `--test-shot`, `--test-ticks`, `--test-shots`; its window and frames at 60 a second, Alt+Enter; writes `UserData/pop1snes/play.log`. |
| `optionsFile.h/.cpp` | Its options (full screen, the CRT filter, exact pixels) in `UserData/pop1snes/options.ini`, apart from the DOS version's. |

## pop1towns/ — PrinceOfPersiaFMTowns.exe (FM Towns)

| File | What it does |
|---|---|
| `main.cpp` | Start of the program: `--game-folder` (the folder of the CD's image), `--from-launcher` (Esc goes back to it), `--title-picture` to draw the title for the launcher into `UserData/launcher/pop1towns-title.bmp`, the tests `--test-shot`, `--test-ticks`, `--test-shots`, `--test-from` (the captures only from that frame), `--test-sound` (the sound to `<name>.wav`), `--test-steps` (what is held), `--test-poke` (a word of the game's memory changed at a frame), `--level`/`--room`, `--scene`/`--minutes` (the game started at a scene between levels), `--test-smooth` (the captures with the smooth motion, and each frame drawn again unmoved compared with the game's); its window and frames at 60 a second, the sound at our options' volumes (silent in tests), the full screen (Alt+Enter, or the game's menu); writes `UserData/pop1towns/play.log`. `--font-rom` (in tests: the machine's font ROM in place of our letters, to compare). The whole game, from the logo to the end; Esc leaves (in the game it opens its menu). |
| `optionsFile.h/.cpp` | Its options (the music's and the effects' volumes, the full screen, the soft filter, the FPS; changed in the game's menus) in `UserData/pop1towns/options.ini`. |

## pop2dos/ — PrinceOfPersia2.exe (Prince of Persia 2, DOS)

| File | What it does |
|---|---|
| `main.cpp` | Start of the program: `--game-folder` (the game's folder, or the folder of an image of its CD), `--from-launcher` (Esc goes back to it), `--title-picture` to draw the picture shown for the launcher into `UserData/launcher/pop2dos-title.bmp`, the tests `--test-shot`, `--test-ticks`, `--test-shots`, `--test-key` (a key pressed at that tick), `--test-music <n>` (song n of the scenes, as the Sound Blaster Pro plays it, to `UserData/pop2dos/music/<n>.wav`), `--test-hold <from> <to> <keys>` (keys held down between two ticks), `--level <n>` with `--room <r>` and `--tile <t>` (instead of the presentation, a level played from its start or from that room and tile), `--view` (with `--level`: only look at the rooms; the arrows go to the neighbours), `--scene-after <n>` (level n over at once: its scene, then the next level); its window (Alt+Enter, the full screen) and the game's clock at 60 ticks a second; the keys held (arrows or keypad, Shift) for the prince; writes `UserData/pop2dos/play.log`. It plays the presentation (scenes 7, 4 and 8) with its music and voices; a key starts the game at level 1 (the tests are silent); Esc leaves. |
