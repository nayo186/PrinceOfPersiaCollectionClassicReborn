# platform

Everything that talks to the computer: window, drawing, sound, keyboard,
controllers, and the `UserData` folder (options, saves, logs). Built on SDL3.

Uses: `util/`. Never includes `core/`, `app/` or `launcher/`: when something
here must tell the game about an event, it does so through a hook (a function
the upper layer registers).

| File | What it does |
|---|---|
| `window.h/.cpp` | Opens the program's window, handles its events (the mouse pointer hides while the pad is played and shows again with the mouse or a key) and shows the frame in it (4:3, sharp; or with exact pixels: every pixel of the game a whole number of the screen's pixels wide and high, black bands around), with the optional CRT filter (scanlines); for tests it can capture what the window shows. |
| `gamepad.h/.cpp` | The pad (SDL3 gamepads) played as the keyboard: the directional pad (or the left stick) as the arrows, A as Shift, B as Enter, Start as Esc, Back as Space. |
| `indexedFrame.h` | The 320x200 picture with a palette of 256 colours that the games draw into. |
| `rgbFrame.h` | A picture with its own colour a pixel, of any size: the consoles' frames (the Super Nintendo's 256x224), shown by the window at 4:3 like the others. |
| `frameFile.h/.cpp` | Saves a frame as a BMP file (test captures). |
| `userData.h/.cpp` | The `UserData` folder next to the executable. |
| `audio.h/.cpp` | Sound: one voice of samples and the music the game makes (a hook that fills a stereo stream) through SDL's default output, or MIDI songs through the system's default MIDI synthesizer (Windows), sent at their times by a thread. |
| `wavFile.h/.cpp` | Writes sound to a WAV file (test recordings). |
