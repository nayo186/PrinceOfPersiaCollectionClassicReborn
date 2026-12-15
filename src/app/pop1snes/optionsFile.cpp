#include "app/pop1snes/optionsFile.h"

#include <cstdio>
#include <string>

#include "platform/userData.h"

namespace {
std::string optionsPath()
{
    const std::string folder = platform::userDataFolder("pop1snes");
    return folder.empty() ? std::string() : folder + "options.ini";
}
} // namespace

SnesOptions loadSnesOptions()
{
    SnesOptions options;
    const std::string path = optionsPath();
    std::FILE* file = path.empty() ? nullptr : std::fopen(path.c_str(), "r");
    if (!file)
        return options;
    char line[256];
    while (std::fgets(line, sizeof(line), file)) {
        std::string text(line);
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' '))
            text.pop_back();
        const size_t equals = text.find('=');
        if (equals == std::string::npos)
            continue;
        const std::string name = text.substr(0, equals);
        const bool on = text.substr(equals + 1) == "1";
        if (name == "fullscreen")
            options.fullscreen = on;
        else if (name == "crt")
            options.crtFilter = on;
        else if (name == "exactPixels")
            options.exactPixels = on;
    }
    std::fclose(file);
    return options;
}

bool saveSnesOptions(const SnesOptions& options)
{
    const std::string path = optionsPath();
    std::FILE* file = path.empty() ? nullptr : std::fopen(path.c_str(), "w");
    if (!file)
        return false;
    std::fprintf(file, "fullscreen=%d\n", options.fullscreen ? 1 : 0);
    std::fprintf(file, "crt=%d\n", options.crtFilter ? 1 : 0);
    std::fprintf(file, "exactPixels=%d\n", options.exactPixels ? 1 : 0);
    return std::fclose(file) == 0;
}
