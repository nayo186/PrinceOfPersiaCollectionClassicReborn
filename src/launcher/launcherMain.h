#pragma once

// Android only: Android runs one program per app, so the launcher and the
// four games are parts of one (src/android/androidMain.cpp starts them).
// The launcher's main is launcherMain there; PLAY does not start another
// program but ends the launcher with the game asked for, which androidMain
// then runs (and the launcher again if the game asks to go back). The title
// pictures are drawn by the games in the launcher's own run (runner below).

#include <string>
#include <vector>

// The launcher's main (main.cpp, renamed on Android)
int launcherMain(int argc, char* argv[]);

// Runs a game's program in this process (its name as on a computer:
// PrinceOfPersia, PrinceOfPersiaSNES...) with those arguments, and gives its
// exit code; -1 if there is no such program
using GameRunner = int (*)(const std::string& program, const std::vector<std::string>& args);

// The runner the launcher uses for the title pictures (androidMain gives it
// before launcherMain)
void setGameRunner(GameRunner runner);

// What PLAY asked for when the launcher ended, taken once: false if the
// launcher was just left
bool takePlayRequest(std::string& program, std::vector<std::string>& args);
