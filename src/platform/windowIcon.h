// The collection's icon on a window (tools/makeIcon.py draws it)

#pragma once

struct SDL_Window;

namespace platform {

// Puts the collection's icon on the window. On Windows it does nothing: SDL
// takes the icon of the program's resources (src/icon.rc), with all its
// sizes; elsewhere the program has to give it.
void setWindowIcon(SDL_Window* window);

} // namespace platform
