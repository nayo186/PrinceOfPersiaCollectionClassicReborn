#pragma once

// The Super Nintendo version's options, in UserData/pop1snes/options.ini
// (apart from the DOS version's): one "name=value" a line. What is missing
// or not understood keeps its default.

struct SnesOptions {
    bool fullscreen = false;    // the desktop's size, without changing its resolution
    bool crtFilter = false;     // the look of an old television
    bool exactPixels = false;   // every pixel of the game the same size (black bands around)
    int musicVolume = 100;      // 0-100 %, set in our options menu (F1)
    int effectsVolume = 100;
    bool skipScenes = true;     // our own: a button in the start goes to its next scene (Start: the menu)
};

// Reads the options; the defaults if there is no file.
SnesOptions loadSnesOptions();

// Writes the options. False if the file cannot be written.
bool saveSnesOptions(const SnesOptions& options);
