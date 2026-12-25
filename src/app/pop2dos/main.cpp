// Prince of Persia Collection: Classic Reborn: Prince of Persia 2: The
// Shadow and the Flame for DOS (PrinceOfPersia2.exe), a program apart from
// the first game's versions: they share only the window and the rest of
// platform/. It opens the player's copy and plays the game's presentation
// with its music and voices; a key starts the game (the arrows or the keypad
// and Shift move the prince, Ctrl the sword), Esc opens our menu (its last
// line leaves). It reads the player's copy (the game's folder or an image of
// its CD) and writes only to UserData/pop2dos/ (its play.log and the
// player's options.ini) and UserData/launcher/ (the launcher's picture).
//
// Options:
//   --game-folder <folder>   the game's folder, or the folder of an image of its CD
//   --language <code>        the game's language, chosen in the launcher: "en"
//                            (the original's) or a translation of ours
//                            (Languages/pop2dos-<code>.txt next to the program)
//   --title-picture          for the launcher: writes the picture shown to
//                            UserData/launcher/pop2dos-title.bmp and ends
//   --from-launcher          started by the launcher: the menu goes back to it
//                            (the program ends with platform::kBackToLauncherCode)
//   --test-shot <name>       test without disturbing the user: the window stays
//                            hidden, the frame is saved to UserData/shots/<name>.bmp
//                            and the program ends
//   --test-ticks <n>         with --test-shot: ticks (1/60 s) played first
//   --test-shots <n>         with --test-shot: also a capture every n ticks,
//                            UserData/shots/<name>_<tick>.bmp
//   --test-key <n>           with --test-shot: a key pressed at tick n
//   --test-press <n> <key>   with --test-shot: at tick n that key pressed (esc,
//                            enter, left, right, up, down), as the window gives it;
//                            may be given several times (the menu's tests)
//   --test-type <n> <text>   with --test-shot: from tick n the text typed, a
//                            letter a tick ('|' is Enter): the hall of fame's name
//   --test-hold <from> <to> <keys>  with --test-shot: keys held down from tick
//                            <from> to <to> (letters: u d l r s c = up, down,
//                            left, right, Shift, Ctrl); may be given several times
//   --level <n>              instead of the presentation, level n (1-14)
//                            played from its start
//   --room <n>               with --level: from that room
//   --tile <n>               with --room: from that tile (0-29, default 0)
//   --view                   with --level: only look at the rooms (the arrows
//                            go to the rooms around)
//   --scene-after <n>        instead of the presentation, level n over at once:
//                            its scene (1: the ship), then the next level
//   --minutes <n>            with --scene-after: that many minutes left, and the
//                            Princess's first scene already seen (her scenes 21-27);
//                            with --level: that many left (0: dying ends the game)
//   --hit-points <n>         with --level: the prince with n hit points
//   --test-music <n>         writes song n (of the scenes, or else of the game), as the Sound Blaster
//                            Pro plays it, to UserData/pop2dos/music/<n>.wav,
//                            and ends (silent)
//   --test-speaker <n>       the same with sound n of the PC speaker (NISIBM.DAT
//                            or IBMSND.DAT)
//   --test-own-letters       with --test-shot: our letters in English
//   --test-smooth            with --test-shot: FPS 120 (each tick's capture
//                            with the people part of the way between frames)
//   --test-crt               with --test-shot: the old monitor's look (seen in
//                            --test-window)
//   --test-filter <0-3>      with --test-shot: the picture filter (1 soft,
//                            2 Scale4x, 3 xBRZ; seen in --test-window)
//   --test-window            with --test-shot: also what the window shows at
//                            the end, UserData/shots/<name>_window.bmp
//   --test-sound <device>    with --test-shot: the sound's device (soundblaster,
//                            midi, speaker)

#include <SDL3/SDL_keycode.h>
#if defined(__ANDROID__)
// Android runs one program per app: this game is a part of it, started by
// src/android/androidMain.cpp
#define main pop2dosMain
#include <SDL3/SDL.h>
#else
#include <SDL3/SDL_main.h>
#endif
#include <SDL3/SDL_timer.h>

#include <cctype>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <array>
#include <cstring>
#include <string>
#include <vector>

#include "app/pop2dos/optionsFile.h"
#include "core/pop2dos/game.h"
#include "core/pop2dos/translation.h"
#include "platform/audio.h"
#include "platform/frameFile.h"
#include "platform/gamepad.h"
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
    int testSpeaker = -1;
    std::string testSound;
    bool testOwnLetters = false;
    bool testSmooth = false;
    bool testCrt = false;
    int testFilter = 0;
    bool testWindow = false;
    int level = 0;
    int room = 0;
    int tile = 0;
    bool view = false;
    int sceneAfter = 0;
    int minutes = -1;
    int hitPoints = 0;
    struct Hold {
        int from = 0, to = 0;
        std::string keys;
    };
    std::vector<Hold> holds;
    struct Press {
        int tick = 0;
        int key = 0;
        bool shift = false;
    };
    std::vector<Press> presses;
    bool titlePicture = false;
    bool fromLauncher = false;
    std::string language = "en";
};

Options readOptions(int argc, char* argv[])
{
    Options options;
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        const bool hasValue = i + 1 < argc;
        if (std::strcmp(arg, "--game-folder") == 0 && hasValue)
            options.gameFolder = argv[++i];
        else if (std::strcmp(arg, "--language") == 0 && hasValue)
            options.language = argv[++i];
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
        else if (std::strcmp(arg, "--test-speaker") == 0 && hasValue)
            options.testSpeaker = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--test-own-letters") == 0)
            options.testOwnLetters = true;
        else if (std::strcmp(arg, "--test-smooth") == 0)
            options.testSmooth = true;
        else if (std::strcmp(arg, "--test-crt") == 0)
            options.testCrt = true;
        else if (std::strcmp(arg, "--test-filter") == 0 && hasValue)
            options.testFilter = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--test-window") == 0)
            options.testWindow = true;
        else if (std::strcmp(arg, "--test-sound") == 0 && hasValue)
            options.testSound = argv[++i];
        else if (std::strcmp(arg, "--scene-after") == 0 && hasValue)
            options.sceneAfter = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--minutes") == 0 && hasValue)
            options.minutes = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--hit-points") == 0 && hasValue)
            options.hitPoints = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--level") == 0 && hasValue)
            options.level = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--room") == 0 && hasValue)
            options.room = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--tile") == 0 && hasValue)
            options.tile = std::atoi(argv[++i]);
        else if (std::strcmp(arg, "--view") == 0)
            options.view = true;
        else if (std::strcmp(arg, "--test-press") == 0 && i + 2 < argc) {
            Options::Press press;
            press.tick = std::atoi(argv[++i]);
            const std::string name = argv[++i];
            press.key = name == "esc"     ? int(SDLK_ESCAPE)
                        : name == "enter" ? int('\r')
                        : name == "left"  ? int(SDLK_LEFT)
                        : name == "right" ? int(SDLK_RIGHT)
                        : name == "up"    ? int(SDLK_UP)
                        : name == "down"  ? int(SDLK_DOWN)
                                          : 0;
            options.presses.push_back(press);
        } else if (std::strcmp(arg, "--test-type") == 0 && i + 2 < argc) {
            int tick = std::atoi(argv[++i]);
            for (const char c : std::string(argv[++i])) {
                Options::Press press;
                press.tick = tick++;
                press.key = c == '|' ? int('\r') : std::tolower(static_cast<unsigned char>(c));
                press.shift = std::isupper(static_cast<unsigned char>(c)) != 0;
                options.presses.push_back(press);
            }
        } else if (std::strcmp(arg, "--test-hold") == 0 && i + 3 < argc) {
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

// The key each of the pad's buttons stands for, by what it does
// (pop2dos::PadAction: Shift, Ctrl, Up, Down, Space, Esc)
std::array<int, platform::kPadButtons> padKeysFor(const pop2dos::Settings& settings)
{
    static const int kKeyOf[pop2dos::kPadActions] = {int(SDLK_LSHIFT), int(SDLK_LCTRL), int(SDLK_UP),
                                                     int(SDLK_DOWN),   ' ',             int(SDLK_ESCAPE)};
    std::array<int, platform::kPadButtons> keys{};
    for (int b = 0; b < pop2dos::kPadMapped; ++b) {
        const int action = settings.padActions[size_t(b)];
        keys[size_t(b)] = action >= 0 ? kKeyOf[action] : 0;
    }
    return keys;
}

// The keys held now: the arrows or the keypad (7 and 9: up and left or
// right), Shift and Ctrl (the sword), or the pad's buttons for them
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

// --language: the translation's file (Languages/pop2dos-<code>.txt next to
// the program); English, the original's, needs none. Returns what happened,
// for the play log.
static std::string loadTranslation(const std::string& language)
{
    if (language.empty() || language == "en")
        return std::string();
    for (const char c : language)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_')
            return "unknown language " + language + ", the game is in English";
    util::Translation translation;
    std::string error;
    if (!translation.load(platform::programFolder() + "Languages/pop2dos-" + language + ".txt", error))
        return error + ", the game is in English";
    pop2dos::setTranslation(translation);
    return "translation: " + translation.name();
}

int main(int argc, char* argv[])
{
    const Options options = readOptions(argc, argv);
    const std::string translationNote = loadTranslation(options.language);
    pop2dos::Game game;
    std::string error;
    if (options.titlePicture) {
        const std::string folder = platform::userDataFolder("launcher");
        return game.start(options.gameFolder, error) && game.drawTitlePicture(error) && !folder.empty() &&
                       platform::saveFrameBmp(game.frame(), folder + "pop2dos-title.bmp")
                   ? 0
                   : 1;
    }

    const bool testing = !options.testShot.empty() || options.testMusic >= 0 || options.testSpeaker >= 0;
    if (!platform::openWindow(kWindowTitle, kWindowWidth, kWindowHeight, testing))
        return 1;
    // The pad, played as the keyboard; not in the tests, which play their
    // own keys
    if (!testing)
        platform::openGamepads();
    // The sound through the default output; the tests are silent (no output
    // opened, not to disturb the user)
    if (!testing)
        platform::startAudio();
    game.setFromLauncher(options.fromLauncher);
    if (!game.start(options.gameFolder, error) ||
        (options.level > 0 && options.view && !game.viewLevel(options.level, options.room, error)) ||
        (options.level > 0 && !options.view &&
         !game.playLevel(options.level, options.room, options.tile, error, options.minutes, options.hitPoints)) ||
        (options.sceneAfter > 0 && !game.sceneAfterLevel(options.sceneAfter, options.minutes, error))) {
        if (!testing)
            writeLog(std::string(kWindowTitle) + "\n" + error);
        platform::showError(kCollectionName, error.c_str(), testing);
        platform::stopAudio();
        platform::closeWindow();
        return 1;
    }
    // The player's options (the tests keep the defaults, and write none)
    pop2dos::Settings settings;
    if (!testing) {
        settings = loadPop2Options();
        platform::setFullscreen(settings.fullscreen);
    } else if (!options.testSound.empty() || options.testOwnLetters || options.testSmooth || options.testCrt ||
               options.testFilter != 0) {
        settings.ownLetters = options.testOwnLetters;
        settings.fps = options.testSmooth ? 120 : 0;
        settings.crtFilter = options.testCrt;
        settings.pictureFilter = std::clamp(options.testFilter, 0, util::kPictureFilters - 1);
        static const char* const kNames[] = {"soundblaster", "midi", "speaker"};
        for (int d = 0; d < pop2dos::kSoundDevices; ++d)
            if (options.testSound == kNames[d])
                settings.sound = pop2dos::SoundDevice(d);
    }
    game.setSettings(settings);
    platform::setCrtFilter(settings.crtFilter);
    platform::setPictureFilter(util::PictureFilter(settings.pictureFilter));
    platform::setPadKeys(padKeysFor(settings));
    if (options.testSpeaker >= 0) {
        const std::string folder = platform::userDataFolder("pop2dos/music");
        const std::vector<int16_t> sound = game.renderSpeaker(options.testSpeaker);
        const bool saved = !folder.empty() && !sound.empty() &&
                           platform::saveWav(sound, pop2dos::SpeakerSound::kRate,
                                             folder + "speaker" + std::to_string(options.testSpeaker) + ".wav");
        platform::closeWindow();
        return saved ? 0 : 1;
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
            for (const Options::Press& press : options.presses) {
                if (press.tick != tick)
                    continue;
                platform::KeyPress key;
                key.key = press.key;
                key.shift = press.shift;
                if (game.menuOpen())
                    game.menuKey(key);
                else if (press.key == SDLK_ESCAPE)
                    game.openMenu();
                else if (game.typing())
                    game.typedKey(key);
            }
            game.setHeld(testHeld(options, tick));
            game.tick();
            game.tickSilentMusic();
            for (const std::string& line : game.takeLog())
                std::printf("%d: %s\n", tick, line.c_str());
            if (options.testShots > 0 && tick % options.testShots == 0)
                saved = saved && platform::saveFrameBmp(game.frame(),
                                                        folder + options.testShot + "_" + std::to_string(tick) + ".bmp");
        }
        if (options.testWindow)
            platform::captureNextPresent(folder + options.testShot + "_window.bmp");
        const platform::IndexedFrame& shown = game.frame();
        platform::setFrameOverlay(game.frameOverlay(), game.frameOverlayVersion());
        platform::presentFrame(shown);
        saved = saved && platform::saveFrameBmp(shown, folder + options.testShot + ".bmp");
        platform::stopAudio();
        platform::closeWindow();
        return saved ? 0 : 1;
    }

    char crc[16];
    std::snprintf(crc, sizeof(crc), "%08X", unsigned(game.files().programCrc()));
    writeLog(std::string(kWindowTitle) + "\nGame: " + game.files().place() + " (PRINCE.EXE CRC " + crc + ")" +
             (translationNote.empty() ? std::string() : "\n" + translationNote));
    bool backToLauncher = false;
    // A tick every 1/60 s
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
                savePop2Options(settings);
            } else if (game.menuOpen()) {
                game.menuKey(press);
            } else if (press.key == SDLK_ESCAPE) {
                // Esc, or the pad's button for it: our menu
                game.openMenu();
            } else if (options.view && (press.key == SDLK_LEFT || press.key == SDLK_RIGHT ||
                                             press.key == SDLK_UP || press.key == SDLK_DOWN)) {
                game.viewNeighbour(press.key == SDLK_LEFT    ? 0
                                   : press.key == SDLK_RIGHT ? 1
                                   : press.key == SDLK_UP    ? 2
                                                             : 3);
            } else if (game.typing()) {
                // The hall of fame's name
                if (!press.pad && !press.click)
                    game.typedKey(press);
            } else if (!press.click) {
                // Any other key or button ends the presentation's scene
                game.keyPressed(press.key == ' ');
            }
        }
        keys.clear();
        if (game.takeSettingsChanged()) {
            settings = game.settings();
            platform::setFullscreen(settings.fullscreen);
            platform::setCrtFilter(settings.crtFilter);
            platform::setPictureFilter(util::PictureFilter(settings.pictureFilter));
            platform::setPadKeys(padKeysFor(settings));
            savePop2Options(settings);
        }
        if (game.wantsQuit()) {
            backToLauncher = options.fromLauncher;
            break;
        }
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
        // FPS (ours): at most that many pictures a second (the screen's
        // refresh is the most; half a picture early is on time); the
        // original's, every turn of the loop
        const Uint64 shownAt = SDL_GetTicksNS();
        const int fps = game.settings().fps;
        const Uint64 every = fps > 0 ? SDL_NS_PER_SECOND / Uint64(fps) : 0;
        if (fps == 0 || shownAt + every / 2 >= nextPicture) {
            if (fps > 0)
                nextPicture = shownAt > nextPicture + every ? shownAt + every : nextPicture + every;
            // how far into the next tick the screen is now (the smooth motion)
            const Uint64 lastTick = nextTick - kTickNs;
            game.setTickFraction(shownAt <= lastTick ? 0.0
                                                     : std::min(1.0, double(shownAt - lastTick) / double(kTickNs)));
            const platform::IndexedFrame& shown = game.frame();
            platform::setFrameOverlay(game.frameOverlay(), game.frameOverlayVersion());
            platform::presentFrame(shown);
        }
        SDL_Delay(1);
    }
    platform::stopAudio();
    platform::closeWindow();
    return backToLauncher ? platform::kBackToLauncherCode : 0;
}
