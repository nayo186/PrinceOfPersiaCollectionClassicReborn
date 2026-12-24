#include "platform/userData.h"

#include <SDL3/SDL.h>

namespace platform {

namespace {
// The folder of the programs, or on Android the app's own folder on the
// phone's storage (Android/data/<app>/files: no permission asked, and
// reachable from a computer by cable), ending in a separator
std::string baseFolder()
{
#if defined(__ANDROID__)
    const char* base = SDL_GetAndroidExternalStoragePath();
    return base ? std::string(base) + "/" : std::string();
#else
    const char* base = SDL_GetBasePath();
    return base ? std::string(base) : std::string();
#endif
}
} // namespace

std::string userDataFolder(const char* subfolder)
{
    const std::string base = baseFolder();
    if (base.empty())
        return std::string();
    std::string path = base + "UserData/";
    if (subfolder && *subfolder)
        path += std::string(subfolder) + "/";
    if (!SDL_CreateDirectory(path.c_str()))
        return std::string();
    return path;
}

std::string programFolder()
{
    return baseFolder();
}

} // namespace platform
