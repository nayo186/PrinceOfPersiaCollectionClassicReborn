// Prince of Persia Collection: Classic Reborn: Prince of Persia for the
// Super Nintendo (PrinceOfPersiaSNES.exe), a program apart from the DOS
// version's: the two games share nothing of their own, only the window,
// sound and pad of platform/. For now it plays the start (Konami's logo
// and the title). It writes only to UserData/pop1snes/ (its options and
// play.log) and to UserData/launcher/ (the launcher's picture).
//
// Options:
//   --game-folder <folder>   folder of the player's ROM (.sfc or .smc)
//   --language <code>        the game in a translation of Languages/
//                            (pop1snes-<code>.txt, with the American ROM);
//                            en or none: the ROM's own
//   --title-picture          for the launcher: writes the title screen to
//                            UserData/launcher/pop1snes-title.bmp and ends
//   --from-launcher          started by the launcher: the menu goes back to it
//                            (the program ends with platform::kBackToLauncherCode)
//   --test-shot <name>       test without disturbing the user: the window stays
//                            hidden, the frame is saved to UserData/shots/<name>.bmp
//                            and the program ends
//   --test-ticks <n>         with --test-shot: frames (1/60 s) played first
//   --test-shots <n>         with --test-shot: also a capture every n frames,
//                            <name>_0001.bmp, <name>_0002.bmp...
//   --test-dump              with --test-shot: also the console's memories at
//                            the end, <name>.vram, .cgram, .oam and .wram, and
//                            the sound unit's, .aram and .dsp
//   --test-sound             with --test-shot: also the sound made, <name>.wav
//   --test-speed             with --test-shot: at the end, how long a picture
//                            takes to make (plain and smooth) and to enlarge
//                            with the filters (Scale4x, xBRZ), printed
//   --test-smooth            with --test-shots: the captures with the people
//                            moved smooth (the FPS option), and each also half
//                            a frame on, <name>_0001h.bmp...
//   --test-options <m,e>     with --test-shot: the music's and the effects'
//                            volumes (0-100)
//   --level <n>              (development) level n played, not the start
//   --room <n>               with --level: room n of the level shown instead (from
//                            1); the arrows go to the room next to it
//   --start                  with --level and --room: the level played from that
//                            room (the prince on its first floor)
//   --menu                   (development) the menu's screen at once, not the start
//   --test-poke <t:a:v,...>  (development) at frame t, byte a (hex, 7exxxx) = v (hex)
//   --test-watch <a:n>       (development) n bytes from a (hex) printed every frame
//   --scene <n>              (development) the princess's scene n (1-9)
//                            shown, then the level it comes before; 0 the
//                            story's, then its pages; 10 the ending; 11 only
//                            its names
//   --test-pad <list>        with --test-shot: the pad held from a frame on,
//                            "frame:word,frame:word..." (the word in hexadecimal,
//                            as Play::setPad's: 0100 right, 0200 left, 0800 up,
//                            0400 down, 0080 A, 8000 B, 4000 Y, 0040 X, 1000
//                            Start, 2000 Select)
//   --test-control <list>    with --test-shot: at a frame, the key or pad's
//                            button our controls' pages wait for:
//                            "frame:k:scancode" or "frame:p:PadButton"
//                            (-1 none came); or a click of the mouse,
//                            "frame:c:x:y" (the screen's pixel); separated
//                            by commas
//   --test-window            with --test-shot: also what the window shows at
//                            the end (with the pad's picture over our
//                            controls' page), as <name>_window.bmp

#include <SDL3/SDL_keycode.h>
#if defined(__ANDROID__)
// Android runs one program per app: this game is a part of it, started by
// src/android/androidMain.cpp
#define main pop1snesMain
#include <SDL3/SDL.h>
#else
#include <SDL3/SDL_main.h>
#endif
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "app/pop1snes/optionsFile.h"
#include "core/pop1snes/game.h"
#include "platform/audio.h"
#include "platform/wavFile.h"
#include "platform/frameFile.h"
#include "platform/gamepad.h"
#include "platform/launcherLink.h"
#include "platform/userData.h"
#include "platform/window.h"
#include "util/pictureFilter.h"

namespace {
constexpr int kWindowWidth = 960;
constexpr int kWindowHeight = 720;
constexpr const char* kCollectionName = "Prince of Persia Collection: Classic Reborn";
constexpr const char* kWindowTitle =
    "Prince of Persia \xC2\xB7 Super Nintendo \xE2\x80\x94 Prince of Persia Collection: Classic Reborn";
// The most frames played to reach the full title for the launcher's picture
constexpr int kTitleFramesMax = 60 * 60;

struct Options {
    std::string gameFolder;     // the folder of the ROM
    std::string language;       // a translation's code (none: the ROM's own language)
    bool titlePicture = false;  // write the launcher's picture and end
    bool fromLauncher = false;  // --from-launcher: our menu goes back to it
    std::string testShot;       // a test: the window hidden, the frame saved
    int testTicks = 0;          // frames played before the capture
    int testShots = 0;          // also a capture every n frames
    bool testDump = false;      // also the memories at the end
    std::string testOptions;    // the volumes
    int level = -1;             // a level's room shown (from 1), not the start
    int room = 0;               // with --level: a room shown (from 1), not the level played
    bool start = false;         // with --level and --room: played from that room
    int scene = -1;             // a princess's scene shown, not the start
    bool menu = false;          // the menu's screen at once
    std::string testPoke;       // bytes of the memory written at some frames
    std::string testWatch;      // bytes of the memory printed every frame
    std::string testPad;        // the pad held from some frames on, in a test
    bool testSound = false;     // also the sound of the test, to a WAV file
    bool testSmooth = false;    // the captures also half a frame on
    bool testSpeed = false;     // how long a picture takes, printed
    std::string testControl;    // keys or pad's buttons given to our controls' pages
    bool testWindow = false;    // also what the window shows, at the end
};

// The keys and the pad's buttons held, as the console's pad
uint16_t padOf(const platform::ConsoleButtons& held)
{
    // The console's pad word ($4218): B Y Select Start up down left right,
    // then A X L R
    using C = platform::ConsoleButton;
    static const C kBits[12] = {C::R, C::L, C::X, C::A, C::Right, C::Left,
                                C::Down, C::Up, C::Start, C::Select, C::Y, C::B};
    uint16_t pad = 0;
    for (int k = 0; k < 12; ++k)
        if (held[kBits[k]])
            pad |= uint16_t(0x10 << k);
    return pad;
}

// --test-pad: the word held from each frame on
std::vector<std::pair<int, uint16_t>> readTestPad(const std::string& text)
{
    std::vector<std::pair<int, uint16_t>> steps;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find(',', at);
        if (end == std::string::npos)
            end = text.size();
        const std::string item = text.substr(at, end - at);
        const size_t colon = item.find(':');
        if (colon != std::string::npos)
            steps.push_back({std::atoi(item.substr(0, colon).c_str()),
                             uint16_t(std::strtoul(item.substr(colon + 1).c_str(), nullptr, 16))});
        at = end + 1;
    }
    return steps;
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
        // For development only: the tests
        else if (std::strcmp(argv[i], "--test-shot") == 0 && hasValue)
            options.testShot = argv[++i];
        else if (std::strcmp(argv[i], "--test-ticks") == 0 && hasValue)
            options.testTicks = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--test-shots") == 0 && hasValue)
            options.testShots = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--test-dump") == 0)
            options.testDump = true;
        else if (std::strcmp(argv[i], "--test-options") == 0 && hasValue)
            options.testOptions = argv[++i];
        else if (std::strcmp(argv[i], "--test-speed") == 0)
            options.testSpeed = true;
        else if (std::strcmp(argv[i], "--test-control") == 0 && hasValue)
            options.testControl = argv[++i];
        else if (std::strcmp(argv[i], "--test-window") == 0)
            options.testWindow = true;
        else if (std::strcmp(argv[i], "--test-smooth") == 0)
            options.testSmooth = true;
        else if (std::strcmp(argv[i], "--test-sound") == 0)
            options.testSound = true;
        else if (std::strcmp(argv[i], "--test-pad") == 0 && hasValue)
            options.testPad = argv[++i];
        else if (std::strcmp(argv[i], "--level") == 0 && hasValue)
            options.level = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--room") == 0 && hasValue)
            options.room = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--start") == 0)
            options.start = true;
        else if (std::strcmp(argv[i], "--scene") == 0 && hasValue)
            options.scene = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--test-watch") == 0 && hasValue)
            options.testWatch = argv[++i];
        else if (std::strcmp(argv[i], "--test-poke") == 0 && hasValue)
            options.testPoke = argv[++i];
        else if (std::strcmp(argv[i], "--menu") == 0)
            options.menu = true;
#endif
    }
    return options;
}

// The console's memory kept between runs (UserData/pop1snes/memory.bin)
std::vector<uint8_t> readFileBytes(const std::string& path)
{
    std::vector<uint8_t> bytes;
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (!file)
        return bytes;
    uint8_t buffer[512];
    size_t got;
    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
        bytes.insert(bytes.end(), buffer, buffer + got);
    std::fclose(file);
    return bytes;
}

void writeFileBytes(const std::string& path, const std::vector<uint8_t>& bytes)
{
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file)
        return;
    std::fwrite(bytes.data(), 1, bytes.size(), file);
    std::fclose(file);
}

// --test-dump: some bytes to a file
bool writeBytes(const std::string& path, const void* data, size_t size)
{
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file)
        return false;
    const bool ok = std::fwrite(data, 1, size, file) == size;
    return std::fclose(file) == 0 && ok;
}

// A line added to UserData/pop1snes/play.log (started anew with each run of
// the program): the start, the levels, rooms and deaths, what went wrong
void writeLog(const std::string& line)
{
    static bool started = false;
    const std::string folder = platform::userDataFolder("pop1snes");
    std::FILE* file = folder.empty() ? nullptr : std::fopen((folder + "play.log").c_str(), started ? "a" : "w");
    started = true;
    if (file) {
        std::fputs(line.c_str(), file);
        std::fputc('\n', file);
        std::fclose(file);
    }
}
} // namespace

int main(int argc, char* argv[])
{
    const Options options = readOptions(argc, argv);
    pop1snes::Game game;
    std::string error, warning;
    // The translation's file, next to the program
    std::string translation;
    if (!options.language.empty() && options.language != "en")
        translation = platform::programFolder() + "Languages/pop1snes-" + options.language + ".txt";
    if (options.titlePicture) {
        if (!game.start(options.gameFolder, translation, error, warning))
            return 1;
        for (int frame = 0; frame < kTitleFramesMax && !game.titleShown(); ++frame)
            game.tick();
        const std::string folder = platform::userDataFolder("launcher");
        return game.titleShown() && !folder.empty() &&
                       platform::saveFrameBmp(game.frame(), folder + "pop1snes-title.bmp")
                   ? 0
                   : 1;
    }

    const bool testing = !options.testShot.empty();
    if (!platform::openWindow(kWindowTitle, kWindowWidth, kWindowHeight, testing))
        return 1;
    // Sound through the default output; the tests are silent (no output opened)
    if (testing)
        platform::muteAudio(true);
    else
        platform::startAudio();
    if (!testing)
        platform::openGamepads();
    if (!game.start(options.gameFolder, translation, error, warning)) {
        if (!testing)
            writeLog(std::string(kWindowTitle) + "\n" + error);
        platform::showError(kCollectionName, error.c_str(), testing);
        platform::closeWindow();
        return 1;
    }
    // The console's memory kept from the last run (options, best times,
    // the last password); not in the tests, which start as at power on
    const std::string memoryFile = platform::userDataFolder("pop1snes") + "memory.bin";
    if (!testing)
        game.setKeptMemory(readFileBytes(memoryFile));

    if (options.menu)
        game.showMenuScreen();
    else if (options.scene >= 0)
        game.startScene(options.scene);
    else if (options.level >= 1 && options.room >= 1 && options.start)
        game.startLevel(options.level - 1, options.room - 1);
    else if (options.level >= 1 && options.room >= 1)
        game.showRoom(options.level - 1, options.room - 1);
    else if (options.level >= 1)
        game.startLevel(options.level - 1);

    if (testing) {
        const std::string folder = platform::userDataFolder("shots");
        bool saved = !folder.empty();
        int shot = 0;
        const auto padSteps = readTestPad(options.testPad);
        std::vector<int16_t> recorded;
        size_t padStep = 0;
        // --test-poke "tick:address:value,...": hexadecimal address and value
        std::vector<std::array<unsigned, 3>> pokes;
        for (size_t at = 0; at < options.testPoke.size();) {
            size_t end = options.testPoke.find(',', at);
            if (end == std::string::npos)
                end = options.testPoke.size();
            std::array<unsigned, 3> p{};
            if (std::sscanf(options.testPoke.substr(at, end - at).c_str(), "%u:%x:%x", &p[0], &p[1], &p[2]) == 3)
                pokes.push_back(p);
            at = end + 1;
        }
        int testMusic = 100, testEffects = 100;
        if (!options.testOptions.empty()) {
            std::sscanf(options.testOptions.c_str(), "%d,%d", &testMusic, &testEffects);
            game.setVolumes(testMusic, testEffects);
        }
        pop1snes::MenuSettings testSettings;
        testSettings.music = testMusic;
        testSettings.effects = testEffects;
        game.setMenuSettings(testSettings, options.fromLauncher);
        uint16_t pad = 0;
        for (int tick = 1; tick <= options.testTicks; ++tick) {
            for (const auto& p : pokes)
                if (int(p[0]) == tick)
                    game.poke(p[1], uint8_t(p[2]));
            while (padStep < padSteps.size() && padSteps[padStep].first <= tick)
                pad = padSteps[padStep++].second;
            game.setPad(pad);   // every frame, as when played
            // --test-control: a key or pad's button given at a frame
            for (size_t at = 0; at < options.testControl.size();) {
                size_t end = options.testControl.find(',', at);
                if (end == std::string::npos)
                    end = options.testControl.size();
                int when = 0, code = 0, y = 0;
                char kind = 0;
                const int read = std::sscanf(options.testControl.substr(at, end - at).c_str(), "%d:%c:%d:%d", &when,
                                             &kind, &code, &y);
                if (read == 4 && kind == 'c' && when == tick)
                    game.click(code, y);
                else if (read >= 3 && kind != 'c' && when == tick)
                    game.giveControl(kind == 'p', code);
                at = end + 1;
            }
            game.tick();
            // --test-watch "address:count": those bytes (hex) each frame
            unsigned watchAt = 0, watchCount = 0;
            if (std::sscanf(options.testWatch.c_str(), "%x:%u", &watchAt, &watchCount) == 2) {
                std::printf("W %d ", tick);
                for (unsigned k = 0; k < watchCount; ++k)
                    std::printf("%02x", game.peek(watchAt + k));
                std::printf("\n");
            }
            // the play log's lines, with their frame, to the console
            for (const std::string& line : game.takeLog())
                std::printf("%5d %s\n", tick, line.c_str());
            if (options.testSound) {
                // a frame's samples, as the sound's thread would take them
                const size_t at = recorded.size();
                recorded.resize(at + 533 * 2);
                game.fillSound(recorded.data() + at, 533);
            }
            if (options.testShots > 0 && tick % options.testShots == 0) {
                char name[24];
                std::snprintf(name, sizeof(name), "_%04d.bmp", ++shot);
                saved = saved && platform::saveFrameBmp(options.testSmooth ? game.frameBetween(0) : game.frame(),
                                                         folder + options.testShot + name);
                if (options.testSmooth) {
                    std::snprintf(name, sizeof(name), "_%04dh.bmp", shot);
                    saved = saved && platform::saveFrameBmp(game.frameBetween(0.5), folder + options.testShot + name);
                }
            }
        }
        if (options.testWindow)
            platform::captureNextPresent(folder + options.testShot + "_window.bmp");
        platform::setFrameOverlay(game.menuOverlay(), game.menuOverlayVersion());
        platform::presentFrame(game.frame());
        saved = saved && platform::saveFrameBmp(game.frame(), folder + options.testShot + ".bmp");
        if (options.testSpeed) {
            constexpr int kPictures = 200;
            const Uint64 start = SDL_GetTicksNS();
            for (int k = 0; k < kPictures; ++k)
                game.frame();
            const Uint64 middle = SDL_GetTicksNS();
            for (int k = 0; k < kPictures; ++k)
                game.frameBetween(0.5);
            const Uint64 end = SDL_GetTicksNS();
            std::printf("picture %.2f ms, smooth %.2f ms", double(middle - start) / 1e6 / kPictures,
                        double(end - middle) / 1e6 / kPictures);
            // and each filter that enlarges it
            std::vector<uint32_t> enlarged;
            const platform::RgbFrame& picture = game.frame();
            for (const util::PictureFilter filter : {util::PictureFilter::Scale4x, util::PictureFilter::Xbrz}) {
                const Uint64 from = SDL_GetTicksNS();
                for (int k = 0; k < 20; ++k)
                    util::applyPictureFilter(filter, picture.pixels, picture.width, picture.height, enlarged);
                std::printf(", filter %d %.2f ms", int(filter), double(SDL_GetTicksNS() - from) / 1e6 / 20);
            }
            std::printf("\n");
        }
        if (options.testSound)
            saved = saved && platform::saveWav(recorded, 32000, folder + options.testShot + ".wav");
        if (options.testDump && game.console()) {
            const pop1snes::Console& c = *game.console();
            const std::string base = folder + options.testShot;
            saved = saved && writeBytes(base + ".vram", c.ppu.vram.data(), c.ppu.vram.size()) &&
                    writeBytes(base + ".cgram", c.ppu.cgram.data(), c.ppu.cgram.size() * 2) &&
                    writeBytes(base + ".oam", c.ppu.oam.data(), c.ppu.oam.size()) &&
                    writeBytes(base + ".wram", c.wram.data(), c.wram.size()) &&
                    writeBytes(base + ".aram", c.sound.apu().ram(), 0x10000) &&
                    writeBytes(base + ".dsp", c.sound.apu().dspRegisters(), 128);
        }
        platform::closeWindow();
        return saved ? 0 : 1;
    }

    writeLog(std::string(kWindowTitle) + "\nROM: " + options.gameFolder);
    if (!translation.empty())
        writeLog(warning.empty() ? "Translation: " + options.language
                                 : "Translation not used (" + warning + "): the ROM's own language");
    // The player's options of the window (its own file, not the DOS game's)
    SnesOptions settings = loadSnesOptions();
    platform::setFullscreen(settings.fullscreen);
    platform::setCrtFilter(settings.crtFilter);
    platform::setExactPixels(settings.exactPixels);
    platform::setPictureFilter(util::PictureFilter(settings.pictureFilter));
    platform::setConsoleKeys(settings.keys);
    platform::setPadConsoleButtons(settings.pad);
    game.setVolumes(settings.musicVolume, settings.effectsVolume);
    game.setOutline(settings.outline);
    // Our options (OPTION in the game's menus): what they show
    auto menuSettings = [&] {
        pop1snes::MenuSettings shown;
        shown.fullscreen = settings.fullscreen;
        shown.crtFilter = settings.crtFilter;
        shown.pictureFilter = settings.pictureFilter;
        shown.fps = settings.fps;
        shown.outline = settings.outline;
        shown.music = settings.musicVolume;
        shown.effects = settings.effectsVolume;
        shown.keys = settings.keys;
        shown.pad = settings.pad;
        game.setMenuSettings(shown, options.fromLauncher);
    };
    menuSettings();
    // The log: Select and Start pressed, and the window's focus lost or back
    // (without it the keys and the pad are not read)
    uint16_t loggedPad = 0;
    bool focused = platform::windowHasFocus();

    // A frame every 1/60 s
    constexpr Uint64 kTickNs = SDL_NS_PER_SECOND / 60;
    Uint64 nextTick = SDL_GetTicksNS();
    Uint64 nextPicture = 0;   // FPS: when the next picture may be shown
    std::vector<platform::KeyPress> keys;
    while (platform::pumpWindowEvents(keys)) {
        for (const platform::KeyPress& press : keys) {
            // Our controls' pages wait for a key (any but with Alt) or a
            // pad's button (Esc or Backspace: none)
            if (game.waitingControl() == 1 && !press.pad && !press.click && !press.alt && press.scancode > 0) {
                game.giveControl(false, press.scancode);
                continue;
            }
            if (game.waitingControl() == 2 && press.pad && press.padButton >= 0) {
                game.giveControl(true, platform::padButtonByLetter(press.padButton));
                continue;
            }
            if (game.waitingControl() == 2 && !press.pad && (press.key == SDLK_ESCAPE || press.key == SDLK_BACKSPACE)) {
                game.giveControl(false, -1);
                continue;
            }
            if (press.click) {
                game.click(press.x, press.y);   // a menu's line chosen
                continue;
            }
            if (press.alt && press.key == '\r') {
                // Alt+Enter: full screen or window
                settings.fullscreen = !settings.fullscreen;
                platform::setFullscreen(settings.fullscreen);
                saveSnesOptions(settings);
                menuSettings();
            }
#if POP1_DEV_TOOLS
            // --level with --room: the arrows go to the next room
            if (options.level >= 1 && options.room >= 1 && !options.start) {
                static const int kArrows[4] = {SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN};
                for (int d = 0; d < 4; ++d)
                    if (press.key == kArrows[d])
                        game.showNeighbour(d);
            }
#endif
        }
        keys.clear();
        const Uint64 now = SDL_GetTicksNS();
        if (now > nextTick + SDL_NS_PER_SECOND)
            nextTick = now;
        // (in our options, the keys and the pad as at first, so that what
        // they change never locks them, as in the DOS version's menu)
        const uint16_t pad = padOf(platform::consoleButtons(game.inOurOptions()));
        if (platform::windowHasFocus() != focused) {
            focused = !focused;
            writeLog(focused ? "  window focus back" : "  window focus lost: keys and pad not read");
        }
        const uint16_t newlyPressed = uint16_t(pad & ~loggedPad);
        loggedPad = pad;
        if (newlyPressed & 0x2000)
            writeLog("  Select pressed");
        if (newlyPressed & 0x1000)
            writeLog("  Start pressed");
        while (now >= nextTick) {
            // (nothing while a key or button is waited for)
            game.setPad(game.waitingControl() ? 0 : pad);
            game.tick();
            for (const std::string& line : game.takeLog())
                writeLog(line);
            pop1snes::MenuSettings chosen;
            if (game.takeMenuChange(chosen)) {
                // A change in our options: at once, and kept
                if (chosen.fullscreen != settings.fullscreen)
                    platform::setFullscreen(chosen.fullscreen);
                settings.fullscreen = chosen.fullscreen;
                settings.crtFilter = chosen.crtFilter;
                settings.pictureFilter = chosen.pictureFilter;
                settings.fps = chosen.fps;
                settings.outline = chosen.outline;
                game.setOutline(settings.outline);
                settings.musicVolume = chosen.music;
                settings.effectsVolume = chosen.effects;
                settings.keys = chosen.keys;
                settings.pad = chosen.pad;
                platform::setConsoleKeys(settings.keys);
                platform::setPadConsoleButtons(settings.pad);
                platform::setCrtFilter(settings.crtFilter);
                platform::setPictureFilter(util::PictureFilter(settings.pictureFilter));
                game.setVolumes(settings.musicVolume, settings.effectsVolume);
                saveSnesOptions(settings);
            }
            nextTick += kTickNs;
        }
        if (game.wantsExit())
            break;
        if (settings.fps > 0) {
            // Ours: at most that many pictures a second, the people between
            // their moves (how far into the next frame the time is)
            // (half a picture early is on time: the screen's refresh paces
            // the pictures, and one waiting for the exact time missed it)
            const Uint64 shown = SDL_GetTicksNS();
            const Uint64 every = SDL_NS_PER_SECOND / Uint64(settings.fps);
            if (shown + every / 2 >= nextPicture) {
                nextPicture = shown > nextPicture + every ? shown + every : nextPicture + every;
                const double fraction = double(shown + kTickNs - std::min(shown + kTickNs, nextTick)) / double(kTickNs);
                platform::setFrameOverlay(game.menuOverlay(), game.menuOverlayVersion());
                platform::presentFrame(game.frameBetween(std::min(1.0, fraction)));
            }
        } else {
            platform::setFrameOverlay(game.menuOverlay(), game.menuOverlayVersion());
            platform::presentFrame(game.frame());
        }
        SDL_Delay(1);
    }
    writeFileBytes(memoryFile, game.keptMemory());
    platform::stopAudio();
    platform::closeWindow();
    return game.wantsExit() && options.fromLauncher ? platform::kBackToLauncherCode : 0;
}
