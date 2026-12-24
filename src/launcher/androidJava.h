#pragma once

// Android only: what the launcher asks of the app's Java side
// (android/app/src/main/java/.../PrinceOfPersiaActivity.java):
// - importing: Android lets an app read only the folders the player picks,
//   so the game is copied from the chosen folder (on the phone or a memory
//   card) into the app's own folder for that version
//   (Game/<game>/<version>, where the launcher looks for it first);
// - downloads (Android has no curl) and the new app handed to Android's
//   installer, which asks the player (updater.cpp).

#include <string>

enum class ImportState { Idle, Picking, Copying, Done, Failed, Cancelled };

struct ImportProgress {
    ImportState state = ImportState::Idle;
    long long copied = 0;  // bytes
    long long total = 0;
};

// Opens Android's folder picker; what the chosen folder holds goes into
// `into` (the UTF-8 path of a folder of the app, made if missing)
void androidImportStart(const std::string& into);

// Where the import is (read every frame)
ImportProgress androidImportProgress();

// Downloads url into the file at path (UTF-8); false if it failed. Waits
// until it ends (any thread)
bool androidDownload(const std::string& url, const std::string& path, int seconds);

// Hands the app's package at path to Android's installer, which asks the
// player to confirm; false if it could not (any thread)
bool androidInstallPackage(const std::string& path);
