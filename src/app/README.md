# app

The program as the player sees it: start-up, menus, options, and the choice
of which game and version to run.

Uses: every layer below (`util/`, `platform/`, `core/`).

| File | What it does |
|---|---|
| `main.cpp` | Start of the program: reads the options (`--game-folder`, `--language` chosen in the launcher (loads the translation `Languages/pop1dos-<code>.txt` next to the program and notes in the log the letters our fonts of the story pictures lack), `--title-picture` to draw the title screen for the launcher into `UserData/launcher/pop1dos-title.bmp`, the original's `improved` word and level number, `--level`, `--room`, `--test-shot`, `--test-keys`, `--test-ticks`, `--test-steps`, `--test-shots`, `--start`, `--test-music` to write a song as the sound device plays it to `UserData/music/<n>.wav`, `--test-sound <device>` for a sound device in tests and in `--test-music`, `--test-graphics <vga|ega|cga|tandy|hercules>` for the graphics card, `--test-crt` for the old monitor's look and `--test-window` to capture the window too, `~` for Esc and `^` for the pad's B in the test steps) and runs the game in ticks of 1/60 s (its window says the game and its version, e.g. "Prince of Persia · MS-DOS 1.3"), passing it the keys pressed and held; writes `UserData/play.log`; opens the sound (not in test runs, which are silent). In test runs errors only go to the log. |
| `optionsFile.h/.cpp` | The player's options (full screen, the graphics card, the CRT filter, the sound device, the volumes) in `UserData/options.ini`; read at the start (an older file's `music=` gives the device), written when the game's menu or Alt+Enter changes them. Test runs neither read nor write it. |
