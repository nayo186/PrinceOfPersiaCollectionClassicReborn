// Prince of Persia Collection: Classic Reborn: Prince of Persia 2: The
// Shadow and the Flame for DOS (PrinceOfPersia2.exe), a program apart from
// the first game's versions: they share only the window and the rest of
// platform/. It opens the player's copy and plays the game's presentation
// with its music and voices; a key starts the game (the arrows or the keypad
// and Shift move the prince), Esc leaves. It reads the player's copy (the
// game's folder or an image of its CD) and writes only to UserData/pop2dos/
// (its play.log) and UserData/launcher/ (the launcher's picture).
//
// Options:
//   --game-folder <folder>   the game's folder, or the folder of an image of its CD
//   --title-picture          for the launcher: writes the picture shown to
//                            UserData/launcher/pop2dos-title.bmp and ends
//   --from-launcher          started by the launcher: Esc goes back to it
//                            (the program ends with platform::kBackToLauncherCode)
//   --test-shot <name>       test without disturbing the user: the window stays
//                            hidden, the frame is saved to UserData/shots/<name>.bmp
//                            and the program ends
//   --test-ticks <n>         with --test-shot: ticks (1/60 s) played first
//   --test-shots <n>         with --test-shot: also a capture every n ticks,
//                            UserData/shots/<name>_<tick>.bmp
//   --test-key <n>           with --test-shot: a key pressed at tick n
//   --test-hold <from> <to> <keys>  with --test-shot: keys held down from tick
//                            <from> to <to> (letters: u d l r s = up, down,
//                            left, right, Shift); may be given several times
//   --level <n>              instead of the presentation, level n (1-14)
//                            played from its start
//   --room <n>               with --level: from that room
//   --tile <n>               with --room: from that tile (0-29, default 0)
//   --view                   with --level: only look at the rooms (the arrows
//                            go to the rooms around)
//   --scene-after <n>        instead of the presentation, level n over at once:
//                            its scene (1: the ship), then the next level
//   --test-music <n>         writes song n (of the scenes, or else of the game), as the Sound Blaster
//                            Pro plays it, to UserData/pop2dos/music/<n>.wav,
//                            and ends (silent)

#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_timer.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core/pop2dos/game.h"
#include "platform/audio.h"
#include "platform/frameFile.h"
#include "platform/launcherLink.h"
#include "platform/userData.h"
#include "platform/wavFile.h"
#include "platform/window.h"

namespace {
constexpr int kWindowWidth = 960;
constexpr int kWindowHeight = 720;
constexpr const char* kCollectionName = "Prince of Persia Collection: Classic Reborn";
constexpr const char* kWindowTitle =
    "Prince of Persia 2 \xC2\xB7 MS-DOS \xE2\x80\x94 Prince of Persia Collection: Classic Reborn";

struct Options {
    std::string gameFolder;
    std::string testShot;
    int testTicks = 0;
    int testShots = 0;
    int testKey = -1;
    int testMusic = -1;
    int level = 0;
    int room = 0;
    int tile = 0;
    bool view = false;
    int sceneAfter = 0;
    struct Hold {
        int from = 0, to = 0;
        std::string keys;
    };
    std::vector<Hold> holds;
    bool titlePicture = false;
    bool fromLauncher = false;
};

Options readOptions(int argc, char* argv[])
{
    Options options;
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        const bool hasValue = i + 1 < argc;
        if (std::strcmp(arg, "--game-folder") == 0 && hasValue)
            options.gameFolder = argv[++i];
        else if (std::strcmp(arg, "--title-picture") == 0)
            options.titlePicture = true;
        else if (std::strcmp(arg, platform::kFromLauncherArgument) == 0)
            options.fromLauncher = true;
#if POP1_DEV_TOOLS
        else if (std::strcmp(arg, "--test-shot") == 0 && hasValue)
            options.testShot = argv[++i];
        else if (std::strcmp(arg, "--test-ticks") == 0 && hasValue)
            options.testTicks = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--test-shots") == 0 && hasValue)
            options.testShots = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--test-key") == 0 && hasValue)
            options.testKey = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--test-music") == 0 && hasValue)
            options.testMusic = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--scene-after") == 0 && hasValue)
            options.sceneAfter = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--level") == 0 && hasValue)
            options.level = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--room") == 0 && hasValue)
            options.room = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--tile") == 0 && hasValue)
            options.tile = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--view") == 0)
            options.view = true;
        else if (std::strcmp(arg, "--test-hold") == 0 && i + 3 < argc) {
            Options::Hold hold;
            hold.from = std::atoi(argv[++i]);
            hold.to = std::atoi(argv[++i]);
            hold.keys = argv[++i];
            options.holds.push_back(hold);
        }
#endif
    }
    return options;
}

// The keys held at that tick of a test
pop2dos::HeldControls testHeld(const Options& options, int tick)
{
    pop2dos::HeldControls held;
    for (const Options::Hold& hold : options.holds) {
        if (tick < hold.from || tick > hold.to)
            continue;
        for (char key : hold.keys) {
            held.up |= key == 'u';
            held.down |= key == 'd';
            held.left |= key == 'l';
            held.right |= key == 'r';
            held.shift |= key == 's';
            held.sword |= key == 'c';
        }
    }
    return held;
}

// The keys held now: the arrows or the keypad (7 and 9: up and left or
// right), Shift and Ctrl (the sword)
pop2dos::HeldControls windowHeld()
{
    const platform::HeldKeys keys = platform::heldKeys();
    pop2dos::HeldControls held;
    held.up = keys.up || keys.upLeft || keys.upRight;
    held.down = keys.down || keys.center;
    held.left = keys.left || keys.upLeft;
    held.right = keys.right || keys.upRight;
    held.shift = keys.shift;
    held.sword = keys.ctrl;
    return held;
}

// UserData/pop2dos/play.log: what the program did, for the player's reports
void writeLog(const std::string& line)
{
    static bool started = false;
    const std::string folder = platform::userDataFolder("pop2dos");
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
    pop2dos::Game game;
    std::string error;
    if (options.titlePicture) {
        const std::string folder = platform::userDataFolder("launcher");
        return game.start(options.gameFolder, error) && game.drawTitlePicture(error) && !folder.empty() &&
                       platform::saveFrameBmp(game.frame(), folder + "pop2dos-title.bmp")
                   ? 0
                   : 1;
    }

    const bool testing = !options.testShot.empty() || options.testMusic >= 0;
    if (!platform::openWindow(kWindowTitle, kWindowWidth, kWindowHeight, testing))
        return 1;
    // The sound through the default output; the tests are silent (no output
    // opened, not to disturb the user)
    if (!testing)
        platform::startAudio();
    if (!game.start(options.gameFolder, error) ||
        (options.level > 0 && options.view && !game.viewLevel(options.level, options.room, error)) ||
        (options.level > 0 && !options.view &&
         !game.playLevel(options.level, options.room, options.tile, error)) ||
        (options.sceneAfter > 0 && !game.sceneAfterLevel(options.sceneAfter, error))) {
        if (!testing)
            writeLog(std::string(kWindowTitle) + "\n" + error);
        platform::showError(kCollectionName, error.c_str(), testing);
        platform::stopAudio();
        platform::closeWindow();
        return 1;
    }
    if (options.testMusic >= 0) {
        const std::string folder = platform::userDataFolder("pop2dos/music");
        const std::vector<int16_t> song = game.renderSong(options.testMusic);
        const bool saved = !folder.empty() && !song.empty() &&
                           platform::saveWav(song, pop2dos::FmMusic::kRate,
                                             folder + std::to_string(options.testMusic) + ".wav");
        platform::closeWindow();
        return saved ? 0 : 1;
    }
    if (testing) {
        // The ticks played as fast as they go, the captures between them
        const std::string folder = platform::userDataFolder("shots");
        bool saved = !folder.empty();
        for (int tick = 1; tick <= options.testTicks; ++tick) {
            if (tick == options.testKey)
                game.keyPressed();
            game.setHeld(testHeld(options, tick));
            game.tick();
            game.tickSilentMusic();
            for (const std::string& line : game.takeLog())
                std::printf("%d: %s\n", tick, line.c_str());
            if (options.testShots > 0 && tick % options.testShots == 0)
                saved = saved && platform::saveFrameBmp(game.frame(),
                                                        folder + options.testShot + "_" + std::to_string(tick) + ".bmp");
        }
        platform::presentFrame(game.frame());
        saved = saved && platform::saveFrameBmp(game.frame(), folder + options.testShot + ".bmp");
        platform::stopAudio();
        platform::closeWindow();
        return saved ? 0 : 1;
    }

    char crc[16];
    std::snprintf(crc, sizeof(crc), "%08X", unsigned(game.files().programCrc()));
    writeLog(std::string(kWindowTitle) + "\nGame: " + game.files().place() + " (PRINCE.EXE CRC " + crc + ")");
    bool backToLauncher = false;
    // A tick every 1/60 s
    constexpr Uint64 kTickNs = SDL_NS_PER_SECOND / 60;
    Uint64 nextTick = SDL_GetTicksNS();
    std::vector<platform::KeyPress> keys;
    while (platform::pumpWindowEvents(keys)) {
        bool leave = false;
        for (const platform::KeyPress& press : keys) {
            if (press.alt && press.key == '\r') {
                static bool fullscreen = false;
                fullscreen = !fullscreen;
                platform::setFullscreen(fullscreen);
            } else if (press.key == SDLK_ESCAPE && !press.pad) {
                leave = true;
                backToLauncher = options.fromLauncher;
            } else if (options.view && (press.key == SDLK_LEFT || press.key == SDLK_RIGHT ||
                                             press.key == SDLK_UP || press.key == SDLK_DOWN)) {
                game.viewNeighbour(press.key == SDLK_LEFT    ? 0
                                   : press.key == SDLK_RIGHT ? 1
                                   : press.key == SDLK_UP    ? 2
                                                             : 3);
            } else if (!press.click) {
                // Any other key or button ends the presentation's scene
                game.keyPressed(press.key == ' ' && !press.pad);
            }
        }
        keys.clear();
        if (leave)
            break;
        const Uint64 now = SDL_GetTicksNS();
        if (now > nextTick + SDL_NS_PER_SECOND)
            nextTick = now;
        while (now >= nextTick) {
            game.setHeld(windowHeld());
            game.tick();
            for (const std::string& line : game.takeLog())
                writeLog("  " + line);
            nextTick += kTickNs;
        }
        platform::presentFrame(game.frame());
        SDL_Delay(1);
    }
    platform::stopAudio();
    platform::closeWindow();
    return backToLauncher ? platform::kBackToLauncherCode : 0;
}
