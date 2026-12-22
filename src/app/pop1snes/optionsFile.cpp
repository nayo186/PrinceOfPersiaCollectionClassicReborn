#include "app/pop1snes/optionsFile.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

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
        else if (name == "outline")
            options.outline = on;
        else if (name == "exactPixels")
            options.exactPixels = on;
        else if (name == "filter") {
            const int value = std::atoi(text.substr(equals + 1).c_str());
            options.pictureFilter = value < 0 || value > 3 ? 0 : value;
        } else if (name == "fps") {
            const int value = std::atoi(text.substr(equals + 1).c_str());
            options.fps = value == 30 || value == 60 || value == 120 ? value : 0;
        } else if (name == "keys" || name == "pad") {
            // Numbers separated by commas: all of them, or none taken
            const bool keys = name == "keys";
            std::vector<int> values;
            const std::string list = text.substr(equals + 1);
            for (size_t at = 0; at <= list.size();) {
                size_t end = list.find(',', at);
                if (end == std::string::npos)
                    end = list.size();
                values.push_back(std::atoi(list.substr(at, end - at).c_str()));
                at = end + 1;
            }
            bool good = values.size() == (keys ? options.keys.size() : options.pad.size());
            for (int v : values)
                good = good && (keys ? v > 0 && v < 512 : v >= -1 && v < platform::kConsoleButtons);
            if (good && keys)
                std::copy(values.begin(), values.end(), options.keys.begin());
            else if (good)
                std::copy(values.begin(), values.end(), options.pad.begin());
        } else if (name == "musicVolume" || name == "effectsVolume") {
            int value = std::atoi(text.substr(equals + 1).c_str());
            value = value < 0 ? 0 : value > 100 ? 100 : value;
            (name == "musicVolume" ? options.musicVolume : options.effectsVolume) = value;
        }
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
    std::fprintf(file, "outline=%d\n", options.outline ? 1 : 0);
    std::fprintf(file, "exactPixels=%d\n", options.exactPixels ? 1 : 0);
    std::fprintf(file, "filter=%d\n", options.pictureFilter);
    std::fprintf(file, "fps=%d\n", options.fps);
    std::fprintf(file, "musicVolume=%d\n", options.musicVolume);
    std::fprintf(file, "effectsVolume=%d\n", options.effectsVolume);
    auto list = [&](const char* name, const int* values, size_t count) {
        std::fprintf(file, "%s=", name);
        for (size_t k = 0; k < count; ++k)
            std::fprintf(file, k ? ",%d" : "%d", values[k]);
        std::fprintf(file, "\n");
    };
    list("keys", options.keys.data(), options.keys.size());
    list("pad", options.pad.data(), options.pad.size());
    return std::fclose(file) == 0;
}
