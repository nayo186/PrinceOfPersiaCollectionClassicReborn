#include "app/pop1towns/optionsFile.h"

#include <cstdio>
#include <cstdlib>
#include <string>

#include "platform/userData.h"

namespace {
std::string optionsPath()
{
    const std::string folder = platform::userDataFolder("pop1towns");
    return folder.empty() ? std::string() : folder + "options.ini";
}

// A volume: 0 to 100 in tens
int volume(const std::string& text)
{
    const int value = std::atoi(text.c_str());
    return value < 0 ? 0 : value > 100 ? 100 : value / 10 * 10;
}
} // namespace

pop1towns::Menus::Options loadTownsOptions()
{
    pop1towns::Menus::Options options;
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
        const std::string value = text.substr(equals + 1);
        if (name == "fullscreen")
            options.fullscreen = value == "1";
        else if (name == "musicVolume")
            options.musicVolume = volume(value);
        else if (name == "effectsVolume")
            options.effectsVolume = volume(value);
    }
    std::fclose(file);
    return options;
}

bool saveTownsOptions(const pop1towns::Menus::Options& options)
{
    const std::string path = optionsPath();
    std::FILE* file = path.empty() ? nullptr : std::fopen(path.c_str(), "w");
    if (!file)
        return false;
    std::fprintf(file, "fullscreen=%d\n", options.fullscreen ? 1 : 0);
    std::fprintf(file, "musicVolume=%d\n", options.musicVolume);
    std::fprintf(file, "effectsVolume=%d\n", options.effectsVolume);
    return std::fclose(file) == 0;
}
