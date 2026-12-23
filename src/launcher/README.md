# launcher

`Launcher.exe`, a separate program on top of `platform/` (it never includes
`core/` or `app/`: what it needs from a game, such as the picture of its
title screen, it asks the game's own program for). Drawn with Dear ImGui on
SDL's renderer.

On the left the games of the collection; on the right the chosen game's
versions, the folder of the player's copy (checked file by file, which also
tells which version it is), the game's language, and Play, which starts the
game with that folder; the launcher hides while it runs, and shows again
when the game's menu asks to go back to it (`platform/launcherLink.h`), or
ends with the game otherwise. At the bottom of the games'
column, the newest version of the collection when there is one.

| File | What it does |
|---|---|
| `main.cpp` | The window and the screen; `UserData/launcher.ini` (the launcher's language, the chosen game and version, each version's folder, kept relative when it is inside the programs' own, each game's language); with no folder chosen it looks for the game in `Game/<game>/<version>` next to the programs (`Game/Prince of Persia/MS-DOS`, `.../Super Nintendo`, `.../FM Towns`, `Game/Prince of Persia 2/MS-DOS`); starts the chosen version's own program (`PrinceOfPersia.exe`, `PrinceOfPersiaSNES.exe`, `PrinceOfPersiaFMTowns.exe` or `PrinceOfPersia2.exe`). Tests (development builds only, `POP1_DEV_TOOLS`): `--test-shot <name>` (hidden window) with `--test-language`, `--test-game`, `--test-version`, `--test-game-language`, `--test-panel`. The game's languages: English and the files `Languages/pop1dos-<code>.txt`. |
| `knownFiles.h` | What a version's folder check found (the same for every version). |
| `knownFilesDos.h/.cpp` | The DOS files by size and CRC-32: which version a folder holds (1.3, 1.0, or the 1.0 in Spanish) and which files are missing or different. |
| `knownFilesSnes.h/.cpp` | The Super Nintendo's ROM by its CRC-32 (American or Japanese). |
| `knownFilesTowns.h/.cpp` | The FM Towns CD's image (`util/cdImage`): told by the CRC-32 of its `MAIN.COM`, with the files the engine reads (`PRI1.DAT`, `RHLOGO.DAT`) checked too. |
| `knownFilesPop2.h/.cpp` | *Prince of Persia 2* for DOS: the game's folder or an image of its CD (`util/cdImage`, the game in its root, `PRINCE2` or `PRINCE/PRINCE2`), told by the CRC-32 of its `PRINCE.EXE` (1.1), with its `.DAT` files checked too. |
| `launcherText.h/.cpp` | The launcher's texts in English, Spanish, French, Portuguese, German and Russian (the Cyrillic of the Cinzel titles taken from Inter). |
| `updater.h/.cpp` | Looks for a newer release on GitHub and installs it (curl and tar of Windows): the programs and files at the package's top, and the files of `Languages` and `licenses` one by one (a file a player added there stays; never `Game` nor `UserData`), all or nothing; development builds (`POP_VERSION` "dev") never look. Once an update is installed its notice covers the launcher ("the launcher will close: open it again"), with only the button that closes it, so that the old one cannot go on. Repair: if a translation of its own version is missing (left by an update that a launcher before 0.0.5 made: those updated only the files at the top), it downloads its own version's package and puts back `Languages` and `licenses`, once per version (`repaired=` in `launcher.ini`). |
| `folderDialog.h/.cpp` | Explorer's folder dialog. |
| `launcherAssets.h`, `embedFiles.cmake` | The fonts compiled into the program. |
| `assets/fonts/` | Inter and Cinzel (SIL Open Font License, their licenses next to them). |
