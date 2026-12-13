#pragma once

// The UserData folder next to the executable: everything the program writes
// (options, saves, logs, test captures) goes there, never into the game's folder.

#include <string>

namespace platform {

// Path of a subfolder of UserData (empty for UserData itself), ending in a
// separator; the folders are created if missing. Empty string if that fails.
std::string userDataFolder(const char* subfolder);

// The folder of the executable, ending in a separator (empty if unknown):
// where the program's own files are, such as its Languages folder.
std::string programFolder();

} // namespace platform
