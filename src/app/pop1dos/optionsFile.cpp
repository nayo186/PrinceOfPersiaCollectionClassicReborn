#include "app/pop1dos/optionsFile.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "platform/userData.h"
#include "util/pictureFilter.h"

namespace {
using pop1dos::GraphicsMode;
using pop1dos::Sound;

// As Sound::Device
const char* const kSoundNames[] = { "soundblaster", "midi", "tandy", "gameblaster", "speaker" };
constexpr int kSoundCount = 5;
// The graphics modes in the file, in the order of pop1dos::GraphicsMode
const char* const kGraphicsNames[] = {"vga", "ega", "cga", "tandy", "hercules"};
constexpr int kGraphicsCount = 5;

std::string optionsPath()
{
    const std::string folder = platform::userDataFolder(nullptr);
    return folder.empty() ? std::string() : folder + "options.ini";
}

int indexOf(const char* const* names, int count, const std::string& value, int fallback)
{
    for (int i = 0; i < count; ++i) {
        if (value == names[i])
            return i;
    }
    return fallback;
}

int volume(const std::string& value, int fallback)
{
    char* end = nullptr;
    const long number = std::strtol(value.c_str(), &end, 10);
    if (end == value.c_str() || number < 0 || number > 100)
        return fallback;
    return int(number);
}
} // namespace

pop1dos::Settings loadOptions()
{
    pop1dos::Settings settings;
    const std::string path = optionsPath();
    std::FILE* file = path.empty() ? nullptr : std::fopen(path.c_str(), "r");
    if (!file)
        return settings;
    bool soundGiven = false;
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
            settings.fullscreen = value == "1";
        else if (name == "crt")
            settings.crtFilter = value == "1";
        else if (name == "exactPixels")
            settings.exactPixels = value == "1";
        else if (name == "filter")
            settings.pictureFilter = std::clamp(std::atoi(value.c_str()), 0, util::kPictureFilters - 1);
        else if (name == "pad") {
            // padActions, by button: "0,-1,..."
            size_t at = 0;
            for (int& action : settings.padActions) {
                if (at >= value.size())
                    break;
                action = std::clamp(std::atoi(value.c_str() + at), -1, pop1dos::kPadActions - 1);
                const size_t comma = value.find(',', at);
                at = comma == std::string::npos ? value.size() + 1 : comma + 1;
            }
        } else if (name == "fps")
            settings.fps = value == "30" ? 30 : value == "60" ? 60 : value == "120" ? 120 : 0;
        else if (name == "graphics")
            settings.graphics = GraphicsMode(indexOf(kGraphicsNames, kGraphicsCount, value, int(settings.graphics)));
        else if (name == "sound") {
            settings.sound = Sound::Device(indexOf(kSoundNames, kSoundCount, value, int(settings.sound)));
            soundGiven = true;
        } else if (name == "music" && !soundGiven) {
            // Older files chose the songs' device apart: its device now
            if (value == "midi")
                settings.sound = Sound::Device::GeneralMidi;
            else if (value == "speaker")
                settings.sound = Sound::Device::Speaker;
        }
        else if (name == "musicVolume")
            settings.musicVolume = volume(value, settings.musicVolume);
        else if (name == "effectsVolume")
            settings.effectsVolume = volume(value, settings.effectsVolume);
    }
    std::fclose(file);
    return settings;
}

bool graphicsModeByName(const std::string& name, pop1dos::GraphicsMode& mode)
{
    const int index = indexOf(kGraphicsNames, kGraphicsCount, name, -1);
    if (index < 0)
        return false;
    mode = GraphicsMode(index);
    return true;
}

bool soundDeviceByName(const std::string& name, pop1dos::Sound::Device& device)
{
    const int index = indexOf(kSoundNames, kSoundCount, name, -1);
    if (index < 0)
        return false;
    device = Sound::Device(index);
    return true;
}

bool saveOptions(const pop1dos::Settings& settings)
{
    const std::string path = optionsPath();
    std::FILE* file = path.empty() ? nullptr : std::fopen(path.c_str(), "w");
    if (!file)
        return false;
    std::fprintf(file, "fullscreen=%d\n", settings.fullscreen ? 1 : 0);
    std::fprintf(file, "graphics=%s\n", kGraphicsNames[int(settings.graphics)]);
    std::fprintf(file, "crt=%d\n", settings.crtFilter ? 1 : 0);
    std::fprintf(file, "exactPixels=%d\n", settings.exactPixels ? 1 : 0);
    std::fprintf(file, "filter=%d\n", settings.pictureFilter);
    std::fprintf(file, "fps=%d\n", settings.fps);
    std::string pad;
    for (const int action : settings.padActions)
        pad += (pad.empty() ? "" : ",") + std::to_string(action);
    std::fprintf(file, "pad=%s\n", pad.c_str());
    std::fprintf(file, "sound=%s\n", kSoundNames[int(settings.sound)]);
    std::fprintf(file, "musicVolume=%d\n", settings.musicVolume);
    std::fprintf(file, "effectsVolume=%d\n", settings.effectsVolume);
    return std::fclose(file) == 0;
}
