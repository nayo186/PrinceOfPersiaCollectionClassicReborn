# core/pop1dos

*Prince of Persia* (Jordan Mechner / Broderbund, 1989), **DOS versions 1.3
and 1.0**, English (and the 1.0 translated to Spanish): the formats of its `.DAT` files and the game's logic, as `PRINCE.EXE`
does it. What is learned about the formats is written in `docs/FORMATOS.md`,
and about the executable's functions in `docs/PRINCE_EXE.md` (both in Spanish).

| File | What it does |
|---|---|
| `datFile.h/.cpp` | Reads a `.DAT` file and its resources, checking their checksums. |
| `image.h/.cpp` | Decodes an image (its five compression methods). |
| `imageSet.h/.cpp` | A set of images with its palette ("chtab"), and drawing its images into the frame with the VGA drawing modes; the graphics card (VGA, EGA, CGA, Tandy, Hercules): the images' colours, transparency and palette of each. |
| `titleSequence.h/.cpp` | The title sequence (palace, texts, story pages, credits, Hall of Fame) with the original's timing, fades and wipes; the victory and the name entry; the picture of the game's name for the launcher. |
| `princeExe.h/.cpp` | Reads the tables the original keeps in its data segment, from the player's `PRINCE.EXE` (no game data in the code); with the 1.0, the 1.3's addresses are moved to where its data are, and a packed `PRINCE.EXE` is unpacked first. |
| `level.h/.cpp` | Loads a level of `LEVELS.DAT` and prepares its tiles as the original does after loading. |
| `levelGraphics.h/.cpp` | Loads the image sets of a level (swords, flames, the prince, scenery, walls, the guards) and its colours. |
| `roomRenderer.h/.cpp` | Draws a room: every part of every tile, in the original's order and with its drawing modes; the functions keep the original names. |
| `levelView.h/.cpp` | A level loaded once: the exe's tables, the level and its graphics. |
| `play.h`, `play.cpp` | A frame of play as `play_frame` does it: the keys, the prince, leaving a room, the room shown; the start of a level. |
| `playMoves.cpp` | The prince's sequences and frames, falling and landing, the tiles around him, edges and walls. |
| `playCollisions.cpp` | Bumping into walls and gates. |
| `playControl.cpp` | What the keys make the prince do in each frame (`control`). |
| `playDraw.cpp` | The picture of a frame: the room, then the tiles to redraw with the prince, the falling floors, the sword in his hand and the blood among them. Also our smooth motion (the FPS option): the last two frames kept, and the picture between them drawn again with the people (by the middle of their body), the falling floors, the gates and the level's door part of the way (`drawBetweenFrames`); the scenes' people too (`sceneProgress`). |
| `playObjects.cpp` | What moves in the rooms: gates and buttons, loose floors that fall, spikes, chompers, torches, potions and their effects, the sword, the exit door. |
| `playGuards.cpp` | The guards: entering and leaving rooms, following the prince, what each kind does on its own (guard, skeleton, shadow, Jaffar, mouse) by the skill tables, the mirror. |
| `playFight.cpp` | Sword fighting: drawing the sword, striking, parrying, being hurt. |
| `playStatus.cpp` | The bottom bar: life, "LEVEL n", the 60 minutes, "Press Button to Continue", the messages of the keys. |
| `playCutscene.cpp` | The scenes with the princess (title, before some levels, time over, the end), as lists of steps run one per tick. |
| `textFont.h/.cpp` | The font kept in `PRINCE.EXE` and a line of text placed in a rectangle; UTF-8, with the accents, ñ, ç, ¿ and ¡ it lacks drawn over (or under) its own letters, and Cyrillic from our letters in its style. |
| `translation.h/.cpp` | The game's texts in another language: our file `Languages/pop1dos-<code>.txt`, read once at the start; English (the exe's) where it has none. |
| `storyText.h/.cpp` | The pictures of text of `TITLE.DAT` (story pages, victory, credits, the signs "presents" and "a game by") written again in the translation's language with our own letters, laid out as the original pages. |
| `storyFontBig.inc`, `storyFontSmall.inc` | Our own letters in the style of the story's pages, drawn as text (`#` ink, `.` none) and compiled into the program; Latin and Cyrillic. |
| `exeFontCyrillic.inc` | Our Cyrillic letters (Russian) in the style of the exe's font, which has none, for the bottom line and the menu. |
| `ownFont.h/.cpp` | Reads those fonts of ours drawn as text. |
| `sound.h/.cpp` | The sounds and the music, by the original's priorities, on the devices chosen apart for each: songs on the FM chip (`MIDISND*.DAT`), the system's MIDI synthesizer or the PC speaker (`IBM_SND*.DAT`); effects digitized (`DIGISND*.DAT`), on the speaker or none. Volumes, pause, and a change of device that goes on from where the song was. |
| `pcSpeaker.h/.cpp` | The PC's speaker emulated as the exe plays it (1cc8:6a6c, 6add): notes on the timer's interrupts, vibrato, sounds that start again. |
| `settings.h` | The player's options (full screen, the graphics card, the CRT filter, the FPS, the sound device, the volumes). |
| `gameMenu.h/.cpp` | The menu of options inside the game (Esc / Start): drawn over the darkened game with the exe's font; video, sound and controls pages (the keyboard's keys; the pad's picture with what each button does, changed with a 3-second wait for the new button or left and right, and restored). Moved with keys, the pad or clicks. |
| `padPicture.inc` | The pad's picture of the menu (4 times finer than the game's pixels, 16 colours in runs), made by `tools/padPicture.py` from `assets/padPicture.png`; the menu draws it with its lines over the frame (`platform::setFrameOverlay`). |
| `musicDriver.h/.cpp` | What the original's music drivers share: its sequencer, giving a song's MIDI messages at their time, ticking the driver 60 times a second, resetting it at the end. |
| `adlibMusic.h/.cpp` | The music as the original's AdLib driver plays it, with the game's instruments (`PRINCE.DAT` resource 1), on the FM chip emulated by Nuked OPL3. |
| `tandyMusic.h/.cpp` | The music as the original's Tandy driver plays it (1cc8:c34c): MIDI channels 0-2 on the three tones of the Tandy's chip, with the envelopes of `PRINCE.DAT` resource 2. |
| `gameBlasterMusic.h/.cpp` | The music as the original's Game Blaster driver plays it (1cc8:b650): twelve voices on the card's two chips, with envelope, tremolo and vibrato from the first instrument of `PRINCE.DAT` resource 1. |
| `game.h/.cpp` | The whole game: title, demo, scenes, levels (a frame of play every 5 ticks of 1/60 s), victory; saved games and the Hall of Fame go to `UserData`. |
