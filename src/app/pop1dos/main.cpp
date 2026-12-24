// Prince of Persia Collection: Classic Reborn: start of the program.
// For now it runs Prince of Persia (DOS 1.3) as far as it is done: the
// title sequence, then the levels, played. What happens in play is written
// to UserData/play.log.
//
// Options:
//   --game-folder <folder>   folder of the game's files (PRINCE.EXE, *.DAT)
//   --language <code>        the game's language, chosen in the launcher: "en"
//                            (the original's) or a file Languages/pop1dos-<code>.txt
//   --title-picture          for the launcher: writes the title screen to
//                            UserData/launcher/pop1dos-title.bmp and ends
//   --from-launcher          started by the launcher: the menu goes back to it
//                            (the program ends with platform::kBackToLauncherCode)
//   improved                 the original's cheat word: cheat keys on
//                            ("megahit", the 1.0's, does the same)
//   improved <0-14>          ... and start at that level (no title screen)
//   --level <0-15> --room <1-24>   start at that room of that level (0: the demo)
//   --start <room>,<tile>    with --level: the prince starts at that tile
//                            (0-29, row * 10 + column) of that room (tests)
//   --test-shot <name>       test without disturbing the user: the window stays
//                            hidden, the frame is saved to UserData/shots/<name>.bmp
//                            and the program ends
//   --test-keys <keys>       with --test-shot: keys pressed before the capture,
//                            one character each ("x" a key, "L" Shift+L)
//   --test-ticks <n>         with --test-shot: ticks (1/60 s) played first
//   --test-steps <steps>     with --test-shot: then these steps, separated by
//                            spaces, each "<ticks><held keys>": U D L R up,
//                            down, left, right; H Home, P Page Up, C keypad 5,
//                            S Shift; "'text" types text first, | for
//                            Enter, ~ for Esc, ^ for the pad's B, #n for the
//                            pad's button n (hexadecimal: 0 A, 3 Y, 9 Start),
//                            @x,y for a click at that pixel ("60" waits a
//                            second, "30RS" holds Right and Shift for half a
//                            second)
//   --test-music <n>         writes song n as the sound device plays it to
//                            UserData/music/<n>.wav, and ends (silent)
//   --test-sound <device>    in a test, this sound device (soundblaster, midi,
//                            tandy, gameblaster, speaker; with --test-music
//                            and speaker: the speaker's sound n)
//   --test-crt               in a test, the old monitor's look
//   --test-filter <0-3>      in a test, the picture filter (1 soft, 2 Scale4x,
//                            3 xBRZ; seen in --test-window)
//   --test-smooth            in a test, FPS 120 (the captures of each tick
//                            show the picture between two frames)
//   --test-graphics <mode>   in a test, the graphics card: vga, ega, cga,
//                            tandy or hercules
//   --test-window            with --test-shot: also what the window shows at
//                            the end, as <name>_window.bmp
//   --test-window-size <w>x<h>  with --test-window: the hidden window's size
//                            (960x720 if not given), e.g. 1920x1080
//   --test-shots <n>         with --test-steps: also a capture every n ticks,
//                            <name>_0001.bmp, <name>_0002.bmp...

#if defined(__ANDROID__)
// Android runs one program per app: this game is a part of it, started by
// src/android/androidMain.cpp
#define main pop1dosMain
#include <SDL3/SDL.h>
#else
#include <SDL3/SDL_main.h>
#endif
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "app/pop1dos/optionsFile.h"
#include "core/pop1dos/game.h"
#include "core/pop1dos/titleSequence.h"
#include "core/pop1dos/translation.h"
#include "platform/audio.h"
#include "platform/wavFile.h"
#include "platform/frameFile.h"
#include "platform/gamepad.h"
#include "platform/launcherLink.h"
#include "platform/userData.h"
#include "platform/window.h"

namespace {
// 320x200 shown at 4:3, three times larger
constexpr int kWindowWidth = 960;
constexpr int kWindowHeight = 720;
constexpr const char* kCollectionName = "Prince of Persia Collection: Classic Reborn";

struct Options {
    std::string gameFolder;
    std::string testShot;
    std::string testKeys;
    std::string testSteps;
    int testTicks = 0;
    int testShots = 0;
    bool improved = false;
    int improvedLevel = 0;  // the number given with "improved" (0: none)
    int level = -1;         // --level (0: the demo; none: as the original decides)
    int room = 0;           // --room (0: the level's start room)
    int startRoom = 0;      // --start (0: the level's start)
    int startTile = 0;
    int testMusic = -1;     // --test-music (-1: none)
    std::string testSound;  // --test-sound
    bool testCrt = false;   // --test-crt
    bool testSmooth = false; // --test-smooth
    int testFilter = 0;      // --test-filter
    std::string testGraphics;   // --test-graphics
    bool testWindow = false;    // --test-window
    int testWindowWidth = kWindowWidth;     // --test-window-size
    int testWindowHeight = kWindowHeight;
    std::string language = "en";    // --language
    bool titlePicture = false;      // --title-picture
    bool fromLauncher = false;      // --from-launcher: the menu goes back to it
};

bool isNumber(const char* text)
{
    if (*text == '\0')
        return false;
    for (; *text; ++text) {
        if (*text < '0' || *text > '9')
            return false;
    }
    return true;
}

Options readOptions(int argc, char* argv[])
{
    Options options;
    for (int i = 1; i < argc; ++i) {
        const bool hasValue = i + 1 < argc;
        if (std::strcmp(argv[i], "--game-folder") == 0 && hasValue)
            options.gameFolder = argv[++i];
        else if (std::strcmp(argv[i], "--language") == 0 && hasValue)
            options.language = argv[++i];
        else if (std::strcmp(argv[i], "--title-picture") == 0)
            options.titlePicture = true;
        else if (std::strcmp(argv[i], platform::kFromLauncherArgument) == 0)
            options.fromLauncher = true;
#if POP1_DEV_TOOLS
        // For development only: tests and starting at any place
        else if (std::strcmp(argv[i], "--test-shot") == 0 && hasValue)
            options.testShot = argv[++i];
        else if (std::strcmp(argv[i], "--test-keys") == 0 && hasValue)
            options.testKeys = argv[++i];
        else if (std::strcmp(argv[i], "--test-ticks") == 0 && hasValue)
            options.testTicks = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--test-steps") == 0 && hasValue)
            options.testSteps = argv[++i];
        else if (std::strcmp(argv[i], "--test-music") == 0 && hasValue)
            options.testMusic = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--test-sound") == 0 && hasValue)
            options.testSound = argv[++i];
        else if (std::strcmp(argv[i], "--test-graphics") == 0 && hasValue)
            options.testGraphics = argv[++i];
        else if (std::strcmp(argv[i], "--test-crt") == 0)
            options.testCrt = true;
        else if (std::strcmp(argv[i], "--test-filter") == 0 && hasValue)
            options.testFilter = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--test-smooth") == 0)
            options.testSmooth = true;
        else if (std::strcmp(argv[i], "--test-window") == 0)
            options.testWindow = true;
        else if (std::strcmp(argv[i], "--test-window-size") == 0 && hasValue) {
            const char* text = argv[++i];
            const char* x = std::strchr(text, 'x');
            if (x && std::atoi(text) > 0 && std::atoi(x + 1) > 0) {
                options.testWindowWidth = std::atoi(text);
                options.testWindowHeight = std::atoi(x + 1);
            }
        }
        else if (std::strcmp(argv[i], "--test-shots") == 0 && hasValue)
            options.testShots = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--level") == 0 && hasValue)
            options.level = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--room") == 0 && hasValue)
            options.room = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--start") == 0 && hasValue) {
            const char* text = argv[++i];
            options.startRoom = std::atoi(text);
            const char* comma = std::strchr(text, ',');
            options.startTile = comma ? std::atoi(comma + 1) : 0;
        }
#endif
        // The original's words, as its start-up (1000:0000) reads them:
        // "improved" (the 1.0's is "megahit"), and with it a level number
        // from 0 to 14
        else if (SDL_strcasecmp(argv[i], "improved") == 0 || SDL_strcasecmp(argv[i], "megahit") == 0)
            options.improved = true;
        else if (isNumber(argv[i]) && std::atoi(argv[i]) <= 14)
            options.improvedLevel = std::atoi(argv[i]);
    }
    if (!options.improved)
        options.improvedLevel = 0;
    return options;
}

// The window's title: the game and its version (told by PRINCE.EXE's size,
// as the launcher tells it by its files), then the collection
std::string windowTitle(const std::string& gameFolder)
{
    std::error_code error;
    const auto size = std::filesystem::file_size(std::filesystem::u8path(gameFolder) / "PRINCE.EXE", error);
    // The 1.0: 129504 bytes, or 123335 packed (the Spanish translation)
    const char* version = error              ? nullptr
                          : size == 129472   ? "MS-DOS 1.3"
                          : size == 129504 || size == 123335 ? "MS-DOS 1.0"
                                             : nullptr;
    std::string title = "Prince of Persia";
    if (version)
        title += std::string(" \xC2\xB7 ") + version;
    return title + " \xE2\x80\x94 " + kCollectionName;
}

// --title-picture: the launcher's picture of the version, drawn without a window
int writeTitlePicture(const Options& options)
{
    pop1dos::TitleSequence title;
    std::string error;
    if (options.gameFolder.empty() || !title.load(options.gameFolder, error))
        return 1;
    const std::string folder = platform::userDataFolder("launcher");
    return !folder.empty() && platform::saveFrameBmp(title.namePicture(), folder + "pop1dos-title.bmp") ? 0 : 1;
}

// The key each of the pad's buttons stands for, by what it does
std::array<int, platform::kPadButtons> padKeysFor(const pop1dos::Settings& settings)
{
    static const int kKeyOf[pop1dos::kPadActions] = {int(SDLK_LSHIFT), int(SDLK_UP), int(SDLK_DOWN), ' ',
                                                     int(SDLK_ESCAPE)};
    std::array<int, platform::kPadButtons> keys{};
    for (int b = 0; b < pop1dos::kPadMapped; ++b) {
        const int action = settings.padActions[size_t(b)];
        keys[size_t(b)] = action >= 0 ? kKeyOf[action] : 0;
    }
    return keys;
}

pop1dos::HeldControls toHeldControls(const platform::HeldKeys& keys)
{
    pop1dos::HeldControls held;
    held.up = keys.up;
    held.down = keys.down;
    held.left = keys.left;
    held.right = keys.right;
    held.upLeft = keys.upLeft;
    held.upRight = keys.upRight;
    held.center = keys.center;
    held.shift = keys.shift;
    return held;
}

// One step of --test-steps: ticks with keys held
struct TestStep {
    int ticks = 0;
    pop1dos::HeldControls held;
    // Keys typed when the step starts (a pad's button with key -1: the key
    // it stands for then)
    std::vector<platform::KeyPress> typed;
};

std::vector<TestStep> readTestSteps(const std::string& text)
{
    std::vector<TestStep> steps;
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && text[i] == ' ')
            ++i;
        if (i >= text.size())
            break;
        TestStep step;
        while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i])))
            step.ticks = step.ticks * 10 + (text[i++] - '0');
        for (; i < text.size() && text[i] != ' '; ++i) {
            if (text[i] == '\'') {
                // "'Name|": these keys are typed (| is Enter, ~ Esc, ^ the
                // pad's B, #n the pad's button n (hexadecimal, PadButton),
                // @x,y a click at that pixel)
                for (++i; i < text.size() && text[i] != ' '; ++i) {
                    platform::KeyPress press;
                    const char c = text[i];
                    if (c == '^' || (c == '#' && i + 1 < text.size())) {
                        press.pad = true;
                        press.padButton = c == '^' ? int(platform::PadButton::B)
                                                   : int(std::strtol(std::string(1, text[++i]).c_str(), nullptr, 16));
                        press.key = -1;
                    } else if (c == '@') {
                        press.click = true;
                        char* end = nullptr;
                        press.x = int(std::strtol(text.c_str() + i + 1, &end, 10));
                        press.y = *end == ',' ? int(std::strtol(end + 1, &end, 10)) : 0;
                        i = size_t(end - text.c_str()) - 1;
                    } else {
                        const char key = c == '|' ? '\r' : c == '~' ? '\x1b' : c;
                        press.shift = key >= 'A' && key <= 'Z';
                        press.key = press.shift ? key - 'A' + 'a' : key;
                    }
                    step.typed.push_back(press);
                }
                break;
            }
            switch (text[i]) {
            case 'U': step.held.up = true; break;
            case 'D': step.held.down = true; break;
            case 'L': step.held.left = true; break;
            case 'R': step.held.right = true; break;
            case 'H': step.held.upLeft = true; break;
            case 'P': step.held.upRight = true; break;
            case 'C': step.held.center = true; break;
            case 'S': step.held.shift = true; break;
            default: break;
            }
        }
        steps.push_back(step);
    }
    return steps;
}

// UserData/play.log: what happens in play, frame by frame
class PlayLog {
public:
    PlayLog()
    {
        const std::string folder = platform::userDataFolder(nullptr);
        if (!folder.empty())
            file_ = std::fopen((folder + "play.log").c_str(), "w");
    }
    ~PlayLog()
    {
        if (file_)
            std::fclose(file_);
    }
    PlayLog(const PlayLog&) = delete;
    PlayLog& operator=(const PlayLog&) = delete;

    // A line of its own (the start: which game, version and language)
    void note(const std::string& line)
    {
        if (file_) {
            std::fputs(line.c_str(), file_);
            std::fputc('\n', file_);
            std::fflush(file_);
        }
    }

    void write(pop1dos::Game& game)
    {
        const std::string line = game.takeLogLine();
        if (file_ && !line.empty()) {
            std::fputs(line.c_str(), file_);
            std::fputc('\n', file_);
            std::fflush(file_);
        }
    }

private:
    std::FILE* file_ = nullptr;
};
} // namespace

// --language: the translation's file (Languages/pop1dos-<code>.txt next to
// the program); English, the original's, needs none. Returns what happened,
// for the play log.
static std::string loadTranslation(const std::string& language)
{
    if (language.empty() || language == "en")
        return std::string();
    for (const char c : language) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_')
            return "unknown language " + language + ", the game is in English";
    }
    pop1dos::Translation translation;
    std::string error;
    if (!translation.load(platform::programFolder() + "Languages/pop1dos-" + language + ".txt", error))
        return error + ", the game is in English";
    pop1dos::setTranslation(translation);
    return "translation: " + translation.name();
}

int main(int argc, char* argv[])
{
    const Options options = readOptions(argc, argv);
    const std::string translationNote = loadTranslation(options.language);
    if (options.titlePicture)
        return writeTitlePicture(options);
    const bool testing = !options.testShot.empty() || options.testMusic >= 0;
    const int windowWidth = testing ? options.testWindowWidth : kWindowWidth;
    const int windowHeight = testing ? options.testWindowHeight : kWindowHeight;
    if (!platform::openWindow(windowTitle(options.gameFolder).c_str(), windowWidth, windowHeight, testing))
        return 1;
    // The pad, played as the keyboard; not in the tests, which play their
    // own keys
    if (!testing)
        platform::openGamepads();

    if (options.gameFolder.empty()) {
        platform::showError(kCollectionName,
                            "Give the folder of the game's files: --game-folder <folder>", testing);
        platform::stopAudio();
        platform::closeWindow();
        return 1;
    }
    // Sound through the default output; the tests are silent (no output opened)
    if (testing)
        platform::muteAudio(true);
    else
        platform::startAudio();
    pop1dos::Game game;
    game.setFromLauncher(options.fromLauncher);
    std::string error;
    const int startLevel = options.level == 0 ? -1 : options.level > 0 ? options.level : options.improvedLevel;
    if (options.startRoom > 0)
        game.setStartOverride(options.startRoom, options.startTile);
    bool ok = game.start(options.gameFolder, options.improved, startLevel, error);
    // The player's options (the tests keep the defaults, and write none)
    pop1dos::Settings settings;
    if (!testing) {
        settings = loadOptions();
        // (options kept on Windows, used where there is no MIDI synthesizer)
        if (settings.sound == pop1dos::Sound::Device::GeneralMidi && !platform::kHasMidiSynthesizer)
            settings.sound = pop1dos::Sound::Device::SoundBlaster;
        platform::setFullscreen(settings.fullscreen);
    } else if (ok && !options.testSound.empty() && !soundDeviceByName(options.testSound, settings.sound)) {
        error = "unknown sound device: " + options.testSound;
        ok = false;
    }
    if (testing) {
        settings.crtFilter = options.testCrt;
        settings.fps = options.testSmooth ? 120 : 0;
        settings.pictureFilter = std::clamp(options.testFilter, 0, util::kPictureFilters - 1);
    }
    if (testing && ok && !options.testGraphics.empty() && !graphicsModeByName(options.testGraphics, settings.graphics)) {
        error = "unknown graphics mode: " + options.testGraphics;
        ok = false;
    }
    platform::setCrtFilter(settings.crtFilter);
    platform::setPictureFilter(util::PictureFilter(settings.pictureFilter));
    platform::setExactPixels(settings.exactPixels);
    platform::setPadKeys(padKeysFor(settings));
    game.setSettings(settings);
    if (ok && options.room > 0 && !game.showRoom(options.room)) {
        error = "level " + std::to_string(startLevel) + " has no room " + std::to_string(options.room);
        ok = false;
    }
    if (!ok) {
        platform::showError(kCollectionName, error.c_str(), testing);
        platform::stopAudio();
        platform::closeWindow();
        return 1;
    }

    if (options.testMusic >= 0) {
        const std::string folder = platform::userDataFolder("music");
        const std::vector<int16_t> song = game.sound().renderSong(options.testMusic);
        const bool saved = !folder.empty() && !song.empty() &&
                           platform::saveWav(song, pop1dos::MusicDriver::kRate,
                                             folder + std::to_string(options.testMusic) + ".wav");
        platform::stopAudio();
        platform::closeWindow();
        return saved ? 0 : 1;
    }

    PlayLog playLog;
    playLog.note(windowTitle(options.gameFolder) + " (language: " + options.language + ")");
    if (!translationNote.empty()) {
        playLog.note(translationNote);
        // The letters our fonts of the pictures of text lack for this translation
        pop1dos::TitleSequence title;
        std::string titleError;
        if (title.load(options.gameFolder, titleError) && !title.missingLetters().empty())
            playLog.note("letters missing in our fonts of the pictures of text: " + title.missingLetters());
    }
    if (testing) {
        const std::string folder = platform::userDataFolder("shots");
        bool saved = !folder.empty();
        for (int i = 0; ok && i < options.testTicks; ++i)
            ok = game.tick(pop1dos::HeldControls(), error);
        for (const char key : options.testKeys) {
            platform::KeyPress press;
            press.shift = key >= 'A' && key <= 'Z';
            press.key = press.shift ? key - 'A' + 'a' : key;
            if (ok)
                ok = game.processKey(press, error);
        }
        int tick = 0;
        int shot = 0;
        for (const TestStep& step : readTestSteps(options.testSteps)) {
            for (platform::KeyPress press : step.typed) {
                if (press.click)
                    game.frame();   // where the menu's lines are, as on the screen
                if (press.pad)
                    press.key = press.padButton < pop1dos::kPadMapped
                                    ? padKeysFor(game.settings())[size_t(press.padButton)]
                                    : 0;
                if (ok)
                    ok = game.processKey(press, error);
            }
            for (int i = 0; ok && i < step.ticks; ++i) {
                ok = game.tick(step.held, error);
                playLog.write(game);
                if (options.testShots > 0 && ++tick % options.testShots == 0) {
                    char name[24];
                    std::snprintf(name, sizeof(name), "_%04d.bmp", ++shot);
                    saved = saved && platform::saveFrameBmp(game.frame(), folder + options.testShot + name);
                }
            }
        }
        if (!ok)
            platform::showError(kCollectionName, error.c_str(), true);
        if (options.testWindow)
            platform::captureNextPresent(folder + options.testShot + "_window.bmp");
        const platform::IndexedFrame& shown = game.frame();
        platform::setFrameOverlay(game.frameOverlay(), game.frameOverlayVersion());
        platform::presentFrame(shown);
        saved = saved && platform::saveFrameBmp(game.frame(), folder + options.testShot + ".bmp");
        platform::stopAudio();
        platform::closeWindow();
        return ok && saved ? 0 : 1;
    }

    // The game advances in ticks of 1/60 s, like the original's timer
    constexpr Uint64 kTickNs = SDL_NS_PER_SECOND / 60;
    Uint64 nextPicture = 0;   // FPS: when the next picture may be shown
    Uint64 nextTick = SDL_GetTicksNS();
    std::vector<platform::KeyPress> keys;
    while (platform::pumpWindowEvents(keys)) {
        for (const platform::KeyPress& press : keys) {
            if (press.alt && press.key == '\r') {
                // Alt+Enter: full screen or window
                settings = game.settings();
                settings.fullscreen = !settings.fullscreen;
                game.setSettings(settings);
                platform::setFullscreen(settings.fullscreen);
                saveOptions(settings);
                continue;
            }
            if (!game.processKey(press, error)) {
                platform::showError(kCollectionName, error.c_str());
                platform::stopAudio();
                platform::closeWindow();
                return 1;
            }
        }
        keys.clear();
        if (game.takeSettingsChanged()) {
            settings = game.settings();
            platform::setFullscreen(settings.fullscreen);
            platform::setCrtFilter(settings.crtFilter);
            platform::setPictureFilter(util::PictureFilter(settings.pictureFilter));
            platform::setExactPixels(settings.exactPixels);
            platform::setPadKeys(padKeysFor(settings));
            saveOptions(settings);
        }
        if (game.wantsQuit())
            break;
        const Uint64 now = SDL_GetTicksNS();
        // After a long pause (window moved, debugger) do not run to catch up
        if (now > nextTick + SDL_NS_PER_SECOND)
            nextTick = now;
        const pop1dos::HeldControls held = toHeldControls(platform::heldKeys());
        while (now >= nextTick) {
            if (!game.tick(held, error)) {
                platform::showError(kCollectionName, error.c_str());
                platform::stopAudio();
                platform::closeWindow();
                return 1;
            }
            playLog.write(game);
            nextTick += kTickNs;
        }
        // FPS (ours): at most that many pictures a second (the screen's
        // refresh is the most); the original's, every turn of the loop
        const Uint64 shownAt = SDL_GetTicksNS();
        // (half a picture early is on time: the screen's refresh paces the
        // pictures, and one waiting for the exact time missed it)
        const int fps = game.settings().fps;
        const Uint64 every = fps > 0 ? SDL_NS_PER_SECOND / Uint64(fps) : 0;
        if (fps == 0 || shownAt + every / 2 >= nextPicture) {
            if (fps > 0)
                nextPicture = shownAt > nextPicture + every ? shownAt + every : nextPicture + every;
            // how far into the next tick the screen is now (the smooth motion)
            const Uint64 lastTick = nextTick - kTickNs;
            game.setTickFraction(shownAt <= lastTick ? 0.0 : std::min(1.0, double(shownAt - lastTick) / double(kTickNs)));
            const platform::IndexedFrame& shown = game.frame();
            platform::setFrameOverlay(game.frameOverlay(), game.frameOverlayVersion());
            platform::presentFrame(shown);
        }
        SDL_Delay(1);
    }
    platform::stopAudio();
    platform::closeWindow();
    return game.backToLauncher() ? platform::kBackToLauncherCode : 0;
}
