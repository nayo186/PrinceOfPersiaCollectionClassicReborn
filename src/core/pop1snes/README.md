# core/pop1snes

*Prince of Persia* for the **Super Nintendo** (Konami / Masaya, 1992), the
American ROM: a remade version with its own levels, pictures and music. Its
engine is apart from the DOS one (neither includes the other); what both
need goes down to `util/`. Each piece is written as the ROM's 65816 program
does it, read with Ghidra and traced in Mesen (see `docs/POP1_SNES.md`, in
Spanish, with the addresses). The player's ROM is read; nothing of it is in
the code.

It is the program `PrinceOfPersiaSNES.exe` (with `app/pop1snes/`), apart
from the DOS one. It plays the start (Konami's logo, the title and the
story, again and again); any button starts the game at level 1. The levels
are played as the ROM plays them, with its own music and sounds (the
guards and their fights are still to come). For development, `--level n`
starts a level, `--level n --room r` shows a room (the arrows go to its
neighbours) and `--level n --room r --start` plays the level from that room.

| File | What it does |
|---|---|
| `rom.h/.cpp` | Finds the ROM in the folder (`.sfc`/`.smc`, with or without a copier's header), tells the American and Japanese ones by their CRC-32, reads it at the console's addresses (LoROM) and its resource table (04:8000). |
| `console.h/.cpp` | What the ROM's program works on: the work RAM, the picture chip (`util/snesPpu`), the copies to video memory listed in the ROM, the palettes (resource 69, rows of 16 colours) and their copy in RAM, the screen presets of 00:9b87, the screen on and off, the scrolls, and the brightness fade the frame interrupt advances. |
| `picture.h/.cpp` | The screens' pictures (00:b519, 00:b5c7): the compressed map and the tiles of 16 colours (26 commands a tile) unpacked where the ROM unpacks them. |
| `intro.h/.cpp` | The start as the ROM plays it: Konami's logo (its slide, sparkle, colour turns and white backdrop, 03:9ca9) and the title (the wave and the dots that thin out and come back, 03:95e6), frame by frame, with the frames the console takes to unpack. |
| `text.h/.cpp` | The letters and pages of the story's text. |
| `script.h/.cpp` | The steps and waits of each scene (a step a frame). |
| `sprites.h/.cpp` | The sprites as the ROM draws them each frame: drawings unpacked into slots of a store and listed by depth, sent at the frame's end (shared by the story and the levels). |
| `story.h/.cpp` | The story after the title: the night sky and its pages, the garden, the arrest and the palace's hall. |
| `level.h/.cpp` | A level loaded as 00:b677 loads it: its map (11 packed tables at 7f:e440), its three sets of graphics (background, front and the middle layer's pieces) and its palette. |
| `room.h/.cpp` | A room drawn as 00:b63c draws it: the window of places around it, the background's and the front's maps, and the middle layer's tiles built for each place from its piece over its left neighbour's (with the falling floors over it); one place built again. |
| `play.h/.cpp` | Playing a level as the game loop does, with the Apple II original's names (the SNES code is its translation): the turn's order, the prince's start, his animation (sequences), falling and landing, his sprite, the sword and potions on the floor, the torches' flames. The game advances every 4 frames. |
| `playRam.h` | The names of the work RAM's addresses the level's code shares. |
| `playControl.cpp` | The prince's controls: the pad turned into the Apple II's joystick and button, and GENCTRL with the moves it starts. |
| `playCollisions.cpp` | The walls and gates in his way (CHECKBARR, COLLISIONS, CHECKGATE) and his edges. |
| `playObjects.cpp` | The objects that move (MOVER): gates, buttons and their links, the exit, loose floors shaking and falling (drawn into the places they cross), spikes, slicers; the places changed. |
| `playLife.cpp` | His strength and the life bar, picking up and drinking, the potions' effects, death and the level started again, the next level. |
| `playKills.cpp` | The traps that kill: spikes, the jaws and crushers, the traps that hold him, the floor shaken by a landing. |
| `playGuards.cpp` | The opponent: the guard of the room shown taken from the level's tables and put back, his palette, his turn and his sprite, who is drawn in front. |
| `playFight.cpp` | Sword fights: the guard's mind and his chances by skill, strikes, blocks, steps, wounds and death, the alert between the two. |
| `playSpecials.cpp` | The characters with scripts of their own and the room's entry: the guard put in each room (with each level's exceptions), the shadow (levels 4, 6, 8, 12 and its merge), the skeleton, the guard who drops, the fat guard, Jaffar's scenes, the recorded moves the shadow replays, the guard's program dispatched by his ID. |
| `playTimer.cpp` | The time left (425 counts a minute, 120 minutes) and its banners ("n MINUTES LEFT", "TIME UP"), the level's "LEVEL n" banner, the "Press button to continue" one after a death, the box drawn into the text layer's map and sent to video memory. |
| `playScenes.cpp` | The princess's scenes (02:c821): her room with its hourglass and torches, the scene's program step by step (her, Jaffar, the mouse, the prince at the end), its turns, buttons (pause, skip) and fades; the story's first scene too (then `Story::princessText`). |
| `playEffects.cpp` | The small moving drawings of the last levels: level 20's shooting star, level 21's sparks, level 17's falling rocks (with the screen shaken). |
| `playSound.cpp` | The level's sounds as the ROM asks for them: the effects, the short songs over the level's (and their waits), the level's song. |
| `sound.h/.cpp` | The sound: the console's sound unit (`util/snesApu`) running the ROM's sound program, and the ROM's sound library on the main processor's side (the program and instruments sent, songs loaded and played, effects by priority). |
| `menus.h/.cpp` | The ROM's windows on the text layer (00:8a03-8de4): the title's menu (00:9148), Select's menu with the level and time (00:8f0a), the password typed (02:d1f6) and shown (02:dd39), the best times (02:d5fd), the options (02:ddfd), the level's clear window (01:fa04), the sound test (02:e840); the password's code (02:d894, 02:da5d), the best times kept, and the memory the console keeps while on (options, best times, the last password). |
| `game.h/.cpp` | The version as the ROM's main loop plays it: the start, the story, the demo (level 0x15 playing itself) and the title again; the menu's screen (03:9bf0) and the level it chose; a frame a tick and its picture of 256x224. |
