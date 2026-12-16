#pragma once

// What the launcher and the games say to each other when the launcher
// starts one: the game is told so on its command line, and then offers to
// go back to the launcher instead of quitting; it ends with that code when
// the player chooses it, and the launcher shows itself again (any other end,
// such as the game's window closed, ends the launcher too).

namespace platform {

// The game's argument: started by the launcher
constexpr const char* kFromLauncherArgument = "--from-launcher";

// The game's exit code: back to the launcher
constexpr int kBackToLauncherCode = 3;

} // namespace platform
