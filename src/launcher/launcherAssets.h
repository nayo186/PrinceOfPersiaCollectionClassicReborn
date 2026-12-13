#pragma once

// The launcher's fonts, compiled into Launcher.exe from launcher/assets
// (embedFiles.cmake): Inter and Cinzel (both under the SIL Open Font License)

#include <cstddef>

struct LauncherAsset {
    const unsigned char* data = nullptr;
    size_t size = 0;
};

// A file of launcher/assets by its name ("Inter-Regular.ttf"); empty if there is none
LauncherAsset launcherAsset(const char* name);
