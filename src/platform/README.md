# platform

Everything that talks to the computer: window, drawing, sound, keyboard,
controllers, and the `UserData` folder (options, saves, logs). Built on SDL3.

Uses: `util/`. Never includes `core/`, `app/` or `launcher/`: when something
here must tell the game about an event, it does so through a hook (a function
the upper layer registers).

| File | What it does |
|---|---|
| `window.h/.cpp` | Opens the program's window, handles its events (the mouse pointer hides while the pad is played and shows again with the mouse or a key) and shows the frame in it (4:3, sharp; or with exact pixels: every pixel of the game a whole number of the screen's pixels wide and high, black bands around), with the optional CRT filter (scanlines) and picture filter (soft, Scale4x, xBRZ: `util/pictureFilter`); a click on the frame comes as a key press with the frame's pixel; a picture finer than the frame (with transparency) can go over it (`setFrameOverlay`, the menus' pad); for tests it can capture what the window shows. The keyboard as a console's pad: the key of each of its buttons, which the game can change (`setConsoleKeys`). |
| `gamepad.h/.cpp` | The pad (SDL3 gamepads) played as the keyboard: the directional pad (or the left stick) as the arrows, and each button (the triggers too) as the key the game gives it (`setPadKeys`; at first A Shift, B Enter, Start Esc, Back Space, the left stick pressed F1); or as a console's pad: the directions, and the console's button each button gives (`setPadConsoleButtons`; the face buttons by the letters printed on them). |
| `windowIcon.h/.cpp` | The collection's icon on a window: on Windows SDL takes it from the program's resources (`src/icon.rc`, `assets/icon.ico`); elsewhere it is set from `windowIcon.inc` (64x64). Both made by `tools/makeIcon.py`. |
| `padPicture.h/.cpp` | The pad's picture of the controls' menus (`padPicture.inc`, made by `tools/padPicture.py` from our `assets/padPicture.png`: 16 colours in runs, with the place of each button), drawn in any colours (or its own made again in a game's two: `padPictureColours(outline, inside)`) on a picture finer than the frame, and the smooth lines that point at its buttons. |
| `indexedFrame.h` | The 320x200 picture with a palette of 256 colours that the games draw into. |
| `rgbFrame.h` | A picture with its own colour a pixel, of any size: the consoles' frames (the Super Nintendo's 256x224), shown by the window at 4:3 like the others. |
| `frameFile.h/.cpp` | Saves a frame as a BMP file (test captures). |
| `userData.h/.cpp` | The `UserData` folder next to the executable. |
| `audio.h/.cpp` | Sound: one voice of samples and the music the game makes (a hook that fills a stereo stream) through SDL's default output, or MIDI songs through the system's default MIDI synthesizer (Windows), sent at their times by a thread. |
| `wavFile.h/.cpp` | Writes sound to a WAV file (test recordings). |
| `launcherLink.h` | What the launcher and the games say to each other: the game's argument when the launcher starts it, and the exit code that brings the launcher back. |
