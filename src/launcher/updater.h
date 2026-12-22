#pragma once

// Updates from GitHub's releases (nayo186/PrinceOfPersiaCollectionClassicReborn),
// as the other Classic Reborn launchers do. The launcher is the only part of
// the project that connects to the internet, only for this; the games never
// do. The work runs on a thread of its own:
// - check: asks GitHub for its newest release (alphas and betas included) and
//   compares its tag with this build's version (POP_VERSION, set when a
//   release is built; "dev" builds never look for updates);
// - install: downloads the Windows package to the Update folder next to the
//   programs, unpacks it and replaces the files at its top (programs,
//   libraries, documents) and those of its Languages and licenses folders
//   (one by one: a file a player added stays). UserData (settings, saves) is
//   never touched, nor the player's game. The running launcher cannot be overwritten, so every
//   old file is first moved to Update\old (deleted the next time the
//   launcher opens); if anything fails, the old files go back.
// - repair: the launchers before 0.0.5 updated only the files at the top,
//   so an update made by one of them left Languages and licenses old. The new
//   launcher sees a translation of its version missing, downloads its own
//   version's package and puts back those two folders.
// curl and tar of Windows (System32; its tar also opens .zip) do the
// downloading and unpacking.

#include <filesystem>
#include <string>

enum class UpdateState {
    Idle,           // nothing asked yet
    Checking,
    UpToDate,
    Available,      // a newer release with the Windows package
    CheckFailed,
    Installing,
    Installed,      // the launcher must be closed and opened again
    InstallFailed,  // nothing was changed
};

enum class RepairState {
    Idle,       // nothing to repair, or not asked
    Repairing,
    Repaired,   // Languages and licenses are this version's again
    Failed,     // nothing was changed (no internet, say); tried again at the next start
};

// This build's version ("0.1.0-alpha.1"), or "dev"
const char* launcherVersion();
// False for development builds: no checks, no Update button
bool updatesEnabled();

// Removes what the previous update left (the Update folder); when the
// launcher opens
void updaterCleanup();
// Looks for a newer release on a thread of its own
void updaterStartCheck();
// Downloads and installs the release found by the check
void updaterStartInstall();
// What the updater is doing now
UpdateState updaterState();
// The newest version found ("0.1.0-alpha.2"); valid from Available on
std::string updaterLatestVersion();
// True if a file of this version's Languages folder is missing next to the
// programs (left by an update made by an older launcher); always false in
// development builds
bool updaterFilesMissing();
// Downloads this version's own package and puts back its Languages and
// licenses folders, on a thread of its own
void updaterStartRepair();
// What the repair is doing
RepairState updaterRepairState();
// Waits while files are being replaced (never leaves the programs half done)
void updaterShutdown();

