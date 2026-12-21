// The collection's icon on a window (see windowIcon.h)

#include "windowIcon.h"

#include <SDL3/SDL.h>

#ifndef _WIN32
#include "windowIcon.inc"
#endif

namespace platform {

void setWindowIcon(SDL_Window* window)
{
#ifndef _WIN32
    if (!window)
        return;
    SDL_Surface* icon = SDL_CreateSurfaceFrom(kWindowIconSize, kWindowIconSize, SDL_PIXELFORMAT_RGBA32,
                                              const_cast<unsigned char*>(kWindowIcon), kWindowIconSize * 4);
    if (!icon)
        return;
    SDL_SetWindowIcon(window, icon);
    SDL_DestroySurface(icon);
#else
    (void)window;
#endif
}

} // namespace platform
