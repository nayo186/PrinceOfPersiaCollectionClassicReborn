#include "platform/userData.h"

#include <SDL3/SDL.h>

namespace platform {

std::string userDataFolder(const char* subfolder)
{
    const char* base = SDL_GetBasePath();
    if (!base)
        return std::string();
    std::string path = std::string(base) + "UserData/";
    if (subfolder && *subfolder)
        path += std::string(subfolder) + "/";
    if (!SDL_CreateDirectory(path.c_str()))
        return std::string();
    return path;
}

std::string programFolder()
{
    const char* base = SDL_GetBasePath();
    return base ? std::string(base) : std::string();
}

} // namespace platform
