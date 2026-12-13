# launcher

`Launcher.exe`, a separate program on top of `platform/` (it never includes
`core/` or `app/`: what it needs from a game, such as the picture of its
title screen, it asks the game's own program for). Drawn with Dear ImGui on
SDL's renderer.

On the left the games of the collection; on the right the chosen game's
versions, the folder of the player's copy (checked file by file, which also
tells which version it is), the game's language, and Play, which starts the
game with that folder and closes the launcher. At the bottom of the games'
column, the newest version of the collection when there is one.

| File | What it does |
|---|---|
| `main.cpp` | The window and the screen; `UserData/launcher.ini` (the launcher's language, the chosen game and version, each version's folder, each game's language); starts the game. Tests: `--test-shot <name>` (hidden window) with `--test-language`, `--test-game`, `--test-version`, `--test-game-language`, `--test-panel`. The game's languages: English and the files `Languages/pop1dos-<code>.txt`. |
| `knownFiles.h/.cpp` | The files of each version by size and CRC-32: which version a folder holds (DOS 1.0 or 1.3) and which files are missing or different. |
| `launcherText.h/.cpp` | The launcher's texts in English, Spanish, French, Portuguese and Russian (the Cyrillic of the Cinzel titles taken from Inter). |
| `updater.h/.cpp` | Looks for a newer release on GitHub and installs it (curl and tar of Windows); development builds (`POP_VERSION` "dev") never look. |
| `folderDialog.h/.cpp` | Explorer's folder dialog. |
| `launcherAssets.h`, `embedFiles.cmake` | The fonts compiled into the program. |
| `assets/fonts/` | Inter and Cinzel (SIL Open Font License, their licenses next to them). |
