# core/pop1towns

*Prince of Persia* for the **FM Towns** (Riverhill Soft, 1992, Japan): its
own version, with pictures of 640 x 400 in 8 colours (the FMR's mode of the
machine) and music on the CD. Its engine is apart from the other versions'
(none includes another); what they share goes down to `util/`. Each piece
is written as the CD's program `MAIN.COM` and its graphics module
`SUBPROG.COM` do it, read with Ghidra (see `docs/POP1_FMTOWNS.md`, in
Spanish, with the addresses). The player's CD image is read; nothing of it
is in the code.

It is the program `PrinceOfPersiaFMTowns.exe` (with `app/pop1towns/`). For
now it plays the start: Riverhill Soft's logo and the whole presentation
(the title, the story in the crystal ball, Jaffar, the princess's scene and
the words over her room) with its music from the CD, then the demo: level 0
played by its recorded keys, with the game's whole logic; a key starts the
game from level 1, with the FM chip's sound effects and songs.

| File | What it does |
|---|---|
| `gameCd.h/.cpp` | Finds the CD's image in the folder (`util/cdImage`), tells it by the CRC-32 of `MAIN.COM`, and gives the files of the CD and of its game disk. |
| `gameDisk.h/.cpp` | `PRI1.DAT`, the game disk inside the CD (a 1.2 MB floppy's image): its folder and the chains of sectors of its files. |
| `screen.h/.cpp` | The screen as the game uses it: two pages of 3 planes, the palette of 8 colours (0GRB words), the dissolves (`1000:ad8a`, `1000:aca9`), and the shown page in colours. |
| `picture.h/.cpp` | The compressed pictures (the screens and scenes), drawn as `SUBPROG.COM` draws them (`2810:24a9`): rows of commands of 7 kinds. |
| `cdMusic.h/.cpp` | The CD's music as the game's `INT 51h` plays it (`1000:114e`): a track from its start to the next one's, once or repeated; read from the image on the sound's thread. |
| `fmMusic.h/.cpp` | The FM chip's songs and sound effects as the CD's driver `TPLAY_R.COM` plays them (`INT 50h`): its 12 tracks, voices (`PRI.TON`) and songs (`TMD.DAT`) on its own memory, the chip's timers, the YM3438 emulated by Nuked OPN2; mixed over the CD. Ours: the songs' and the effects' volumes apart, channel by channel at the chip's output. |
| `titleScene.h/.cpp` | The title's scene as `SUBPROG.COM` plays it (function `0xE`, `DX=2`, `2810:49bb`): the city, "a game by", the name and the credits, with their dissolves of 64 steps and the lake's water shimmering. |
| `kanjiFont.h/.cpp`, `townsFont.inc` | The 16 × 16 Japanese letters. The game takes them from the machine's font ROM, which is not the game's; ours come from the free Shinonome font (`townsFont.inc`, made by `tools/fmtownsFont.py` with only the characters the game's texts use). For development the ROM can be read instead, to compare. |
| `latinText.h/.cpp`, `townsLatin.inc` | The translations' Latin and Cyrillic letters (from the same Shinonome font, each as wide as it is, made by `tools/fmtownsFont.py`; accents drawn over them), and a translation's texts in the game's bytes: a letter as `F0` and its Latin-1 code (`F2` and the low byte of a Cyrillic one), `F1 n` to byte `n` of the line; the story's pages wrapped to the original's 512 pixels. |
| (smooth motion) | Ours: `PlayDraw::frame` keeps what each page drew (`DrawnFrame`) and `PlayDraw::between` draws the page shown again with the people slid towards the next page's; `Game::frameBetween`. |
| `ownFonts.h/.cpp`, `townsSign.inc`, `townsHeading.inc` | Our letters where the game writes with letters of its own: the signs over the room (16-pixel capitals like `FONT.DAT`'s, from PT Serif Bold) and the end's headings (24 rows like `EFONT.DAT`'s, from Kurale), with accents and Cyrillic; made by `tools/fmtownsOwnFonts.py`. |
| `translation.h/.cpp` | Which of `SUBPROG.COM`'s texts each key of `Languages/pop1towns-<code>.txt` takes the place of: the menus' and messages' (given to `menuWindow`), the story's pages and the words over the room (in a copy of `SUBPROG.COM` the scenes read). |
| `textLine.h/.cpp` | A line of the Japanese texts as `SUBPROG.COM` makes it in its work memory (`2810:4326`, the outline of `2810:435a`/`2810:43e7`): the letters bold and their black outline apart. |
| `storyScene.h/.cpp` | A page of the story in the crystal ball (`SUBPROG.COM` function `0xE`, `DX=0`, `2810:37ab`): the rising text with its outline, colours and fades, two pages in turns, the moving pool and tower. |
| `unpack.h/.cpp` | The other compression, that of the characters, traps, plates and levels (`SUBPROG.COM` function 8, `2810:2d10`): groups of 4 bytes made by commands of 11 kinds. |
| `sprites.h/.cpp` | The characters' pictures (an unpacked `CHTAB*.DAT`) and how `MAIN.COM` draws them (`1000:7151` and its kin): byte columns with runs, turned left to right, half a byte to the right, through their mask and the screen's (what stands in front). |
| `princessScene.h/.cpp` | The princess's scenes (`1000:a21c`: the presentation's, those between levels, the time over's and the end's; each step `1000:a431`): her room, the kid and the mouse, the princess and Jaffar moving by `MAIN.COM`'s sequences and frames, the flames, the hourglass and its sand, the white flashes, the background kept under each picture; ours: with the FPS option, the characters slid between steps (`between`). |
| `captionScene.h/.cpp` | Words over a picture (`SUBPROG.COM` function `0xE`, `DX=1`, `2810:3fd0`): the screen darkened, then each line dissolved in with its outline and colours. |
| `playRam.h/.cpp` | `MAIN.COM`'s memory as the game uses it (the program loaded at `0x100`, the variables at their own addresses), the level's map, the picture tables, the random numbers (`1000:4e28`) and the characters' frames. |
| `level.h/.cpp` | A level's files (`LEV??.CHR`, `LEV??.MAP`, `TRAP.DAT`, `PLATE?.DAT`, its guard), the fixed picture tables, the room shown made as tiles (`1000:93b0`) and the tile looked at (`1000:4d64`). |
| `playDraw.h/.cpp` | A frame of the game drawn as `1000:56a1` draws it: tiles, flames, the list of what moves in front or behind, the spikes' fronts, the lives. |
| `play.h` | The game, a pass of its loop (`1000:074c`) at a time, on that memory; its parts: |
| `playStart.cpp` | The program's start (`1000:8c7e`), the demo's (`1000:0608`) and its level's (`1000:0b2d`); the pass's wait and the page shown (`1000:6e2b`). |
| `playTurn.cpp` | The pass: timers, death, messages, the palette flashes, sounds and music, the level's end, the demo's keys, the room changes and what a new room starts. |
| `playControl.cpp` | The keys (and the demo's recorded ones), the kid's turn, his control by his pose, places and distances. |
| `playMoves.cpp` | The sequences' instructions, falling, bumping into walls and gates, landing and grabbing, floors pressed, spikes and slicers. |
| `playObjects.cpp` | What moves on the floor: gates, plates, loose floors, spikes, slicers, potions, the exit. |
| `playGuards.cpp` | The guard: seeing the kid, his turn, coming in and leaving a room, dying, the skeleton, the shadow. |
| `playFight.cpp` | The guard's mind and keys, and the swords: meeting, hitting, wounds. |
| `userDisk.h/.cpp` | The user disk (`ユーザーディスク`), where the game keeps the name, the saved games, the best times and their keys: a file in `UserData` standing for the floppy (36 tracks of 8 sectors of 1 KB), read, written and formatted as the BIOS's `INT 93h` does; always in the drive (no file yet: a user disk just made). |
| `menuWindow.h/.cpp` | `SUBPROG.COM`'s windows (`2810:0071`): the box with its frame and shadow, the last one darkened, the texts (the font's letters and `FONT.DAT`'s, a translation's in their place, the window made bigger if it needs), the item chosen and blinking (`2810:1ecf`), the keys and the keyboard's codes as it reads them; its loops wait a frame at a time (`util::BlockingTask`). |
| `menus.h/.cpp` | The title's menu (`SUBPROG.COM` function 1, `2810:146a`): start, load a saved game, make the user disk, the player's name, a best time's replay, back to the demo; the game's menu (function 0); in both, ours (not the original's): the options (the music's and the effects' volumes; the full screen, the soft filter, the FPS; the controls: the keyboard's keys and the pad's buttons, with the pad's picture in the windows' colours) and back to the launcher; a level's best time kept with its keys (function 2) and, in a replay, the next level's keys (function 5). |
| `ending.h/.cpp` | The end (`1000:082b`): three pictures with CD track 11, nine clips of the game played by their own keys, each closed by a black frame with the names rising beside it (`SUBPROG.COM` function 7, 3, letters of `EFONT.DAT`), the palace with "The End" and its waving flags (function 7, 5). |
| `game.h/.cpp` | The game a frame at a time: the logo (`1000:01ef`, its colours read from `MAIN.COM`), the title, the crystal ball, the story, Jaffar, the princess's scene and its words, the dissolve to black (`1000:ac73`), the demo, the title's menu over `MOYOU.DAT`, the game (a life lost, the next level with its best time and scene, the time over, the game over), the end and the presentation again; the songs of the CD or the FM chip. |
