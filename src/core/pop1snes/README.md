# core/pop1snes

*Prince of Persia* for the **Super Nintendo** (Konami / Masaya, 1992), the
American and Japanese ROMs: a remade version with its own levels, pictures and music. Its
engine is apart from the DOS one (neither includes the other); what both
need goes down to `util/`. Each piece is written as the ROM's 65816 program
does it, read with Ghidra and traced in Mesen (see `docs/POP1_SNES.md`, in
Spanish, with the addresses). The player's ROM is read; nothing of it is in
the code. The Japanese ROM is played by the same code: where it differs
(its bank 03 moved, its Japanese letters, its own logo and two more story
scenes, one song number less), `Rom::japan()` and the address pairs of
`RomPlace` choose its data.

It is the program `PrinceOfPersiaSNES.exe` (with `app/pop1snes/`), apart
from the DOS one. It plays the whole game as the ROM does: the start (Konami's logo, or Masaya's in the Japanese ROM, the
title, the story and the demo), the menus, the levels with their guards,
scenes, music and sounds, and the ending. The console's slowdowns (a turn
that takes it a frame or two more when much is drawn) are not imitated. For development, `--level n`
starts a level, `--level n --room r` shows a room (the arrows go to its
neighbours), `--level n --room r --start` plays the level from that room,
and `--scene 10` shows the ending (`--scene 11`, only its names).

| File | What it does |
|---|---|
| `rom.h/.cpp` | Finds the ROM in the folder (`.sfc`/`.smc`, with or without a copier's header), tells the American and Japanese ones by their CRC-32 (with the places that differ: `RomPlace`, `song()`), reads it at the console's addresses (LoROM) and its resource table (04:8000). |
| `console.h/.cpp` | What the ROM's program works on: the work RAM, the picture chip (`util/snesPpu`), the copies to video memory listed in the ROM, the palettes (resource 69, rows of 16 colours) and their copy in RAM, the screen presets of 00:9b87, the screen on and off, the scrolls, and the brightness fade the frame interrupt advances. |
| `picture.h/.cpp` | The screens' pictures (00:b519, 00:b5c7): the compressed map and the tiles of 16 colours (26 commands a tile) unpacked where the ROM unpacks them. |
| `intro.h/.cpp` | The start as the ROM plays it: Konami's logo (its slide, sparkle, colour turns and white backdrop, 03:9ca9), or in the Japanese ROM Masaya's (the running horse, the stars moving by themselves and the logo's shine, 03:9cf0) and the title (the wave and the dots that thin out and come back, 03:95e6), frame by frame, with the frames the console takes to unpack. |
| `text.h/.cpp` | The letters and pages of the story's text, and the Japanese ROM's letters (2x2 tiles each, 03:c0b9) and pages. |
| `translation.h/.cpp` | Ours: the texts in another language (`Languages/pop1snes-<code>.txt`) where the American ROM writes its own: the story, the menus, the signs, the ending's text and its headings. |
| `letters.h/.cpp` | Ours: the letters the translations need that the ROM's fonts have not (accented ones, ñ, ¿ ¡, ç, ß, « », Cyrillic), made in free codes of the font from its own letters read from video memory, the capitals' marks in the tile above. |
| `script.h/.cpp` | The steps and waits of each scene (a step a frame). |
| `sprites.h/.cpp` | The sprites as the ROM draws them each frame: drawings unpacked into slots of a store and listed by depth, sent at the frame's end (shared by the story and the levels). Ours: whose each one is (the people), followed by what shows of them, to move them between their steps (the FPS option). |
| `story.h/.cpp` | The story after the title: the night sky and its pages, the garden, the arrest, the Japanese ROM's two dungeon scenes (03:8a63, 03:8dcd) and the palace's hall. |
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
| `playSpecials.cpp` | The characters with scripts of their own and the room's entry: the guard put in each room (with each level's exceptions), the shadow (levels 4, 6, 8, 12 and its merge), the skeleton, the guard who drops, the fat guard, Jaffar's scenes, the recorded moves the shadow replays, the guard's program dispatched by his ID, level 4's mirror and its reflection. |
| `playTimer.cpp` | The time left (425 counts a minute, 120 minutes) and its banners ("n MINUTES LEFT", "TIME UP"), the level's "LEVEL n" banner, the "Press button to continue" one after a death, the box drawn into the text layer's map and sent to video memory. |
| `playScenes.cpp` | The princess's scenes (02:c821): her room with its hourglass and torches, the scene's program step by step (her, Jaffar, the mouse, the prince at the end), its turns, buttons (pause, skip) and fades; the story's first scene too (then `Story::princessText`). |
| `playEffects.cpp` | The small moving drawings of the last levels: level 20's shooting star, level 21's sparks, level 17's falling rocks (with the screen shaken). |
| `playBackground.cpp` | The background that moves (02:b6b6, 02:b773): the places of the room and of the row above listed with their kind, their counters, and the blocks copied into the map each turn. |
| `playSound.cpp` | The level's sounds as the ROM asks for them: the effects, the short songs over the level's (and their waits), the level's song. |
| `sound.h/.cpp` | The sound: the console's sound unit (`util/snesApu`) running the ROM's sound program, and the ROM's sound library on the main processor's side (the program and instruments sent, songs loaded and played, effects by priority). |
| `menus.h/.cpp` | The ROM's windows on the text layer (00:8a03-8de4): the title's menu (00:9148), Select's menu with the level and time (00:8f0a), the password typed (02:d1f6) and shown (02:dd39), the best times (02:d5fd), our options (optionsMenu, in place of the ROM's 02:ddfd), the level's clear window (01:fa04), the sound test (02:e840), the test mode's menu (02:e51d) and level select (02:e642); the password's code (02:d894, 02:da5d), the best times kept, and the memory the console keeps while on (options, best times, the last password). |
| `ending.h/.cpp` | The ending (03:aba8): the palace's pictures melting under the rising text, the journey (ten levels played by themselves, each closed in a shape drawn with the picture chip's windows), the names over the sunset with the walking elephant and the sun's wave, until a button. |
| `optionsMenu.h/.cpp` | What OPTION opens in the title's and Select's menus, in place of the ROM's options: one more of the ROM's windows, with pages: video (window or full screen, CRT filter, picture filter, FPS), sound (the music's and the effects' volumes), controls (the keyboard: the key of each of the console's buttons; the pad: the DOS version's picture of the pad in the windows' colours, with a line from each button to the console's button it gives; in it the keys and the pad work as at first, and the mouse chooses lines, as in the DOS version's menu) ; the black outline of the letters over the scenes (ours) (the words in the chosen language). The title's and Select's menus have one more line of ours, BACK TO LAUNCHER (QUIT without the launcher), that ends the game. |
| `game.h/.cpp` | The version as the ROM's main loop plays it: the start, the story, the demo (level 0x15 playing itself) and the title again; the menu's screen (03:9bf0) and the level it chose; a frame a tick and its picture of 256x224; with the FPS option, also a picture with the people between their steps. |
