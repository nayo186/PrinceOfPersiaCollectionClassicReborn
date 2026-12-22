#include "app/pop1towns/optionsFile.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "platform/gamepad.h"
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
// A list of numbers split by commas, each from `low` to `high` and none
// twice; else (a damaged file) `first`
template <size_t N>
void readList(const std::string& text, std::array<int, N>& list, int low, int high, const std::array<int, N>& first)
{
    std::array<int, N> read{};
    size_t at = 0;
    for (size_t k = 0; k < N; ++k) {
        const size_t comma = text.find(',', at);
        read[k] = std::atoi(text.substr(at, comma == std::string::npos ? std::string::npos : comma - at).c_str());
        bool twice = false;
        for (size_t j = 0; j < k; ++j)
            twice = twice || read[j] == read[k];
        if (read[k] < low || read[k] > high || twice || (comma == std::string::npos && k + 1 < N)) {
            list = first;
            return;
        }
        at = comma + 1;
    }
    list = read;
}

// The list written as readList reads it
template <size_t N>
std::string listText(const std::array<int, N>& list)
{
    std::string text;
    for (size_t k = 0; k < N; ++k)
        text += (k ? "," : "") + std::to_string(list[k]);
    return text;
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
        else if (name == "soft")
            options.softFilter = value == "1";
        else if (name == "fps") {
            const int fps = std::atoi(value.c_str());
            options.fps = fps == 30 || fps == 60 || fps == 120 ? fps : 0;
        }
        else if (name == "keys")
            readList(value, options.keys, 1, 511, pop1towns::Menus::defaultKeys());
        else if (name == "pad")
            readList(value, options.padButtons, 0, platform::kPadConsoleButtons - 1,
                     pop1towns::Menus::defaultPadButtons());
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
    std::fprintf(file, "soft=%d\n", options.softFilter ? 1 : 0);
    std::fprintf(file, "fps=%d\n", options.fps);
    std::fprintf(file, "keys=%s\n", listText(options.keys).c_str());
    std::fprintf(file, "pad=%s\n", listText(options.padButtons).c_str());
    std::fprintf(file, "musicVolume=%d\n", options.musicVolume);
    std::fprintf(file, "effectsVolume=%d\n", options.effectsVolume);
    return std::fclose(file) == 0;
}
