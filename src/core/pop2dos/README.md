# core/pop2dos

*Prince of Persia 2: The Shadow and the Flame* for DOS (1993), version 1.1:
the game as `PRINCE.EXE` does it (checked in Ghidra: `docs/POP2_EXE.md`;
the formats in `docs/FORMATOS.md`). Its own engine: nothing of the first
game's folders is used.

So far: the player's copy opened, the `.DAT` archives and their pictures
read, the presentation played (scenes 7, 4 and 8) with its music and
voices, the levels' rooms drawn as the game draws them, and the game from
level 1 with the prince moving (things, guards and the rest come next).

| File | What it does |
|---|---|
| `gameFiles.h/.cpp` | The player's copy: the game's folder, or an image of its CD in it (`util/cdImage`: `.cue`, `.ccd`, `.iso`), with the game in its root, in `PRINCE2` or in `PRINCE\PRINCE2`; reads its files. |
| `datFile.h/.cpp` | The `.DAT` archives: resources by kind (`SHAP`, `PALT`, `STRL`...) and number, each with its sum checked. |
| `shape.h/.cpp` | The pictures (`SHAP`): bands of rows packed with RLE or LZG, across or down (`2129:0b28`); the 256-colour ones also with runs in each row, 0 transparent (`2129:0ed4`, `2129:122c`). |
| `canvas.h/.cpp` | A picture of the screen's size and the game's drawing on it: pictures, filled rectangles, copies, inside a clipping rectangle (the game's ports); ours: recording what is drawn, for the smooth motion. |
| `font.h/.cpp` | The fonts of `PRINCE.DAT` (`FONT`): letters of one bit a pixel, their widths. |
| `nisPlayer.h/.cpp` | What the scenes are made of: the clock (60 ticks a second) and its timers, the fades of 64 steps (also the ones that go on by themselves), the dissolve, the bar with its text (three passes: shadow, letters, highlight) and the big first letter; the music (by the Sound Blaster Pro, `NISMIDI.DAT`; without its files, General MIDI, `NIS3VC.DAT`) with its marks, the digital voices and sounds; the waits give back a tick (`util/blockingTask`) and a key ends the scene. |
| `fmMusic.h/.cpp` | The music with a Sound Blaster Pro: the game's MIDI player (each channel through its table, with the game's own commands for the card) and the card's driver, `MSB_PRO.DRV`, translated: 9 voices of the FM chip (Nuked OPL3) with the instruments of `PRESETS.DEF`. |
| `digitalSound.h/.cpp` | The digital sounds (`SND` of kind 1): unpacked as `2129:8466` does, 8-bit samples. |
| `animation.h/.cpp` | The animations (`SCR`), as `OVL0::03abc8` plays them: up to 32 objects over a window of the screen, their pictures, places, speeds and loops, frame by frame. |
| `storyScene.h/.cpp` | The game's scenes 7 (`OVL0::037b3c`: "Broderbund Software presents", "a game by Jordan Mechner" and the story) and 8 (`OVL0::0383c7`: the throne room), step by step. |
| `titleScene.h/.cpp` | The game's scene 4 (`ovl0_255a_0708`): the title, the clouds going by and the names with the music's marks. |
| `programData.h/.cpp` | The tables of the player's `PRINCE.EXE` the drawing uses (its data segment), read from the file, never copied into ours. |
| `level.h/.cpp` | A level of `PRINCE.DAT` (resources 2000-2013): tiles, modifiers, neighbours, area, picture groups. |
| `pictureSet.h/.cpp` | The sets of pictures (`SHPL`) with their colours, decoded when first drawn, and the area's replacement pictures (`SHAP 3700`...). |
| `custRoom.h/.cpp` | The rooms drawn as whole pictures (`CUST`): each picture with its place, layer and part shown. |
| `room.h/.cpp` | A room drawn as `1790:0122` does: each tile in layers 0, 5, 11 and in front, the pieces into the back and front lists, then painted. |
| `cavernTiles.cpp`, `ruinTiles.cpp`, `templeTiles.cpp`, `custTiles.cpp` | The function of each kind of tile in each area (the caverns', the ruins', the temple's; the desert's, rooftops' and final level's, which place `CUST` pictures), each with its address. |
| `play.h/.cpp` | A level being played: the frame (`1e78:05e0`), the keys, the prince's start, leaving a room and entering the next, the drawing (the room, the prince, the pieces in front of the tiles he covers again). |
| `playSequence.cpp` | The sequences of `SEQUENCE.DAT` (`12dc:03aa`), the frames' table, positions, columns and rows, falling speeds, hit points. |
| `playTiles.cpp` | The tiles around someone: in the room or its neighbours, outside the rooms, the kinds (open, wall, floor, loose). |
| `playControl.cpp` | What the keys do (`OVL1`): standing, turning, running, careful steps, crouching, jumping, hanging, climbing. |
| `playMoves.cpp` | Falling, landing, grabbing a ledge, getting out of a wall. |
| `playCollisions.cpp` | Walls and gates: bumping into them (`OVL1 039efc`). |
| `playObjects.cpp` | What moves (`1b52`): gates, buttons and their links, the level door, loose floors and the floors falling, potions' bubbles, torches' flames. |
| `playStatus.cpp` | The bar at the bottom: hit points, time, messages, "press button" when he dies; what a potion does; the opponent's flasks. |
| `playGuards.cpp` | The others in the rooms: their records in the level, brought out when the prince enters a room and kept when he leaves (or taken with him into the next one), their colours, their turn each frame, those who come running in (OVL1 035bfa), the song when the last one dies. |
| `playFight.cpp` | Sword fights: the guard's mind (OVL10), the sword drawn with Ctrl, strikes, parries, hits and deaths, the star of a hit, the sword's picture. |
| `playSound.cpp` | The sounds and songs of the game (1dee): each frame the most important one asked for, by its rank; digital sounds from DIGISND.DAT, songs from MIDISND.DAT or the FM chip. |
| `playSpecials.cpp` | The caverns' overlay (OVL10): skeletons that lie in pieces, get up when they see the prince and fall apart again; flames; the dead guards' poses. |
| `playHeads.cpp` | The ruins' overlay (OVL9): the heads of levels 6-9 (where they wait). |
| `playSmooth.cpp` | Ours: the smooth motion of the FPS option. The people's drawings are recorded on the canvas each frame and drawn again, moved part of the way, between two frames. |
| `playDemo.cpp` | The demonstration (1db8): the keys recorded in PRINCE.DAT replace the player's and the guards' minds. |
| `levelView.h/.cpp` | For the developers: a room of a level and its neighbours, with the colours the game changes when the prince enters some rooms. |
| `game.h/.cpp` | The game as the program shows it: opens the copy, plays the presentation a tick at a time and, after a key, the game; or shows a level's room; the picture with its colours. |

Uses: `util/`, `platform/` (`IndexedFrame`, `audio`) and Nuked OPL3.
