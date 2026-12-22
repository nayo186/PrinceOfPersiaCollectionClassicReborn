// Prince of Persia Collection: Classic Reborn: Prince of Persia for the FM
// Towns (PrinceOfPersiaFMTowns.exe), a program apart from the other
// versions': they share nothing of their own, only the window and the
// sound of platform/. It plays Riverhill Soft's logo, the presentation
// with its music from the CD, the demo and, after a key, the title's menu
// and the game (the arrows or the keypad, Space; the pad's A and B; the
// keyboard for the player's name; in the game Esc, or the pad's Start or
// Select, opens its menu; in the menus' windows Esc gives up). It reads the player's CD image and
// writes only to UserData/pop1towns/ (its play.log and userdisk.img, the
// game's user disk) and UserData/launcher/ (the launcher's picture).
//
// Options:
//   --game-folder <folder>   folder of the player's CD image (.cue or .ccd with its .img)
//   --title-picture          for the launcher: writes the title screen to
//                            UserData/launcher/pop1towns-title.bmp and ends
//   --from-launcher          started by the launcher: Esc goes back to it
//                            (the program ends with platform::kBackToLauncherCode)
//   --language <code>        the texts' language, chosen in the launcher: "ja"
//                            (the original's) or a file Languages/pop1towns-<code>.txt
//   --test-shot <name>       test without disturbing the user: the window stays
//                            hidden, the frame is saved to UserData/shots/<name>.bmp
//                            and the program ends
//   --test-ticks <n>         with --test-shot: frames (1/60 s) played first
//   --test-shots <n>         with --test-shot: also a capture every n frames,
//                            <name>_0001.bmp, <name>_0002.bmp...
//   --test-from <n>          with --test-shots: the captures only from frame n
//                            on (the first, <name>_0001.bmp, at frame n)
//   --test-sound             with --test-shot: also the sound made, <name>.wav
//   --font-rom <file>        the FM Towns' font ROM (FMT_FNT.ROM) in place of our
//                            letters, to compare them with the original's
//   --level <1-14>           the game started at once at that level
//   --room <1-24>            with --level: the kid starts in that room (at
//                            the level's own starting place)
//   --scene <level>          the game started with the princess's scene
//                            before that level (2, 4, 6, 8, 9, 12; 15 the
//                            end, 16 the time over), then the level
//   --minutes <n>            with --scene: the time left (the hourglass;
//                            60 by default)
//   --test-poke <t:a:v,...>  with --test-shot: at frame t, the word at a (hex)
//                            of MAIN.COM's memory = v (hex); "100:cd98:ffff"
//                            takes the level's exit
//   --test-steps <steps>     with --test-shot: what is held from the first
//                            frame, steps separated by spaces, each
//                            "<frames><held>": U D L R the arrows, S Space,
//                            B the pad's B, M its RUN (the game's menu),
//                            K a key pressed at its start
//                            ("60" waits a second, "30RS" holds Right and
//                            Space for half a second)

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_timer.h>

#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core/pop1towns/game.h"
#include "platform/audio.h"
#include "platform/frameFile.h"
#include "platform/gamepad.h"
#include "app/pop1towns/optionsFile.h"
#include "platform/launcherLink.h"
#include "platform/userData.h"
#include "platform/wavFile.h"
#include "platform/window.h"
#include "util/translation.h"

namespace {
constexpr int kWindowWidth = 960;
constexpr int kWindowHeight = 720;
constexpr const char* kCollectionName = "Prince of Persia Collection: Classic Reborn";
constexpr const char* kWindowTitle =
    "Prince of Persia \xC2\xB7 FM Towns \xE2\x80\x94 Prince of Persia Collection: Classic Reborn";
// The most frames played to reach the title for the launcher's picture
constexpr int kTitleFramesMax = 60 * 60;

// The game's pad as the machine's: its 6 bits (up, down, left, right, A,
// B) from the player's pad (A the action, B jump)
uint8_t padBits()
{
    if (!platform::windowHasFocus())
        return 0;
    using platform::ConsoleButton;
    const platform::ConsoleButtons held = platform::padConsoleButtons();
    // The FM Towns pad's RUN and SELECT are up and down, and left and
    // right, together (the game's menu): our Start and Select
    if (held[ConsoleButton::Start])
        return 0x03;
    if (held[ConsoleButton::Select])
        return 0x0c;
    return uint8_t((held[ConsoleButton::Up] ? 1 : 0) | (held[ConsoleButton::Down] ? 2 : 0) |
                   (held[ConsoleButton::Left] ? 4 : 0) | (held[ConsoleButton::Right] ? 8 : 0) |
                   (held[ConsoleButton::A] ? 0x10 : 0) | (held[ConsoleButton::B] ? 0x20 : 0));
}

// The keyboard as MAIN.COM reads it (1000:8ae5): the arrows, the keypad's
// 7 8 9 up, 1 2 3 down, 7 4 1 left, 9 6 3 right, and Space the action
uint8_t keyBits()
{
    if (!platform::windowHasFocus())
        return 0;
    const bool* key = SDL_GetKeyboardState(nullptr);
    const auto any = [key](std::initializer_list<SDL_Scancode> codes) {
        for (SDL_Scancode code : codes)
            if (key[code])
                return true;
        return false;
    };
    uint8_t bits = 0;
    if (any({SDL_SCANCODE_UP, SDL_SCANCODE_KP_7, SDL_SCANCODE_KP_8, SDL_SCANCODE_KP_9}))
        bits |= 1;
    if (any({SDL_SCANCODE_DOWN, SDL_SCANCODE_KP_1, SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_3}))
        bits |= 2;
    if (any({SDL_SCANCODE_LEFT, SDL_SCANCODE_KP_7, SDL_SCANCODE_KP_4, SDL_SCANCODE_KP_1}))
        bits |= 4;
    if (any({SDL_SCANCODE_RIGHT, SDL_SCANCODE_KP_9, SDL_SCANCODE_KP_6, SDL_SCANCODE_KP_3}))
        bits |= 8;
    if (any({SDL_SCANCODE_SPACE}))
        bits |= 0x10;
    return bits;
}

// The FM Towns keyboard's code of a key the game's menus read (the player's
// name: letters, digits, - . / and space; Back Space, Delete, Return, Esc,
// the arrows), 0 if none
uint8_t townsKey(const platform::KeyPress& press)
{
    const int key = press.key;
    if (key >= '1' && key <= '9')
        return uint8_t(0x02 + key - '1');
    if (key == '0')
        return 0x0b;
    static const char kRows[3][11] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    static const uint8_t kRowStart[3] = {0x11, 0x1e, 0x2a};
    for (int row = 0; row < 3; ++row)
        for (int k = 0; kRows[row][k] != 0; ++k)
            if (key == kRows[row][k])
                return uint8_t(kRowStart[row] + k);
    switch (key) {
    case SDLK_ESCAPE: return 0x01;
    case SDLK_BACKSPACE: return 0x0f;
    case SDLK_RETURN: return 0x1d;
    case '-': return 0x31;
    case '.': return 0x32;
    case '/': return 0x33;
    case ' ': return 0x35;
    case SDLK_DELETE: return 0x3a;
    case SDLK_UP: return 0x3b;
    case SDLK_LEFT: return 0x3c;
    case SDLK_RIGHT: return 0x3d;
    case SDLK_DOWN: return 0x3e;
    default: return 0;
    }
}

struct Options {
    std::string gameFolder;     // the folder of the CD's image
    std::string fontRom;        // the FM Towns' font ROM, to compare our letters
    std::string language = "ja";  // --language
    bool titlePicture = false;  // write the launcher's picture and end
    bool fromLauncher = false;  // --from-launcher: Esc goes back to it
    std::string testShot;       // a test: the window hidden, the frame saved
    int testTicks = 0;          // frames played before the capture
    int testShots = 0;          // also a capture every n frames
    int testFrom = 0;           // the captures only from this frame
    bool testSound = false;     // also the sound of the test, to a WAV file
    std::string testSteps;      // what is held during the test
    std::string testPoke;       // words of the game's memory changed during it
    int level = 0;              // the game started at once at that level
    int room = 0;               // with it, the kid's room (0: the level's own)
    int scene = 0;              // the game started with the scene before that level
    int minutes = 60;           // with it, the time left
};

// A step of --test-steps
struct TestStep {
    int frames = 0;
    uint8_t pad = 0;
    uint8_t keys = 0;
    bool press = false;
};

std::vector<TestStep> readTestSteps(const std::string& text)
{
    std::vector<TestStep> steps;
    size_t at = 0;
    while (at < text.size()) {
        while (at < text.size() && text[at] == ' ')
            ++at;
        if (at >= text.size())
            break;
        TestStep step;
        while (at < text.size() && text[at] >= '0' && text[at] <= '9')
            step.frames = step.frames * 10 + (text[at++] - '0');
        for (; at < text.size() && text[at] != ' '; ++at)
            switch (text[at]) {
            case 'U': step.keys |= 1; break;
            case 'D': step.keys |= 2; break;
            case 'L': step.keys |= 4; break;
            case 'R': step.keys |= 8; break;
            case 'S': step.keys |= 0x10; break;
            case 'B': step.pad |= 0x20; break;
            case 'M': step.pad |= 0x03; break;
            case 'K': step.press = true; break;
            default: break;
            }
        steps.push_back(step);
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
        else if (std::strcmp(argv[i], "--title-picture") == 0)
            options.titlePicture = true;
        else if (std::strcmp(argv[i], platform::kFromLauncherArgument) == 0)
            options.fromLauncher = true;
        else if (std::strcmp(argv[i], "--language") == 0 && hasValue)
            options.language = argv[++i];
#if POP1_DEV_TOOLS
        // For development only: the tests
        else if (std::strcmp(argv[i], "--test-shot") == 0 && hasValue)
            options.testShot = argv[++i];
        else if (std::strcmp(argv[i], "--test-ticks") == 0 && hasValue)
            options.testTicks = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--test-shots") == 0 && hasValue)
            options.testShots = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--test-from") == 0 && hasValue)
            options.testFrom = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--test-sound") == 0)
            options.testSound = true;
        else if (std::strcmp(argv[i], "--font-rom") == 0 && hasValue)
            options.fontRom = argv[++i];
        else if (std::strcmp(argv[i], "--test-steps") == 0 && hasValue)
            options.testSteps = argv[++i];
        else if (std::strcmp(argv[i], "--test-poke") == 0 && hasValue)
            options.testPoke = argv[++i];
        else if (std::strcmp(argv[i], "--scene") == 0 && hasValue)
            options.scene = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--minutes") == 0 && hasValue)
            options.minutes = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--level") == 0 && hasValue)
            options.level = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--room") == 0 && hasValue)
            options.room = std::atoi(argv[++i]);
#endif
    }
    return options;
}

// A line added to UserData/pop1towns/play.log (started anew with each run of
// the program)
void writeLog(const std::string& line)
{
    static bool started = false;
    const std::string folder = platform::userDataFolder("pop1towns");
    std::FILE* file = folder.empty() ? nullptr : std::fopen((folder + "play.log").c_str(), started ? "a" : "w");
    started = true;
    if (file) {
        std::fputs(line.c_str(), file);
        std::fputc('\n', file);
        std::fclose(file);
    }
}
// --language: the translation's file (Languages/pop1towns-<code>.txt next
// to the program); Japanese, the original's, needs none. What happened, for
// the play log.
std::string loadTranslation(const std::string& language, pop1towns::Game& game)
{
    if (language.empty() || language == "ja")
        return std::string();
    for (const char c : language) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_')
            return "unknown language " + language + ", the game is in Japanese";
    }
    util::Translation translation;
    std::string error;
    if (!translation.load(platform::programFolder() + "Languages/pop1towns-" + language + ".txt", error))
        return error + ", the game is in Japanese";
    game.setTranslation(translation);
    return "translation: " + translation.name();
}
} // namespace

int main(int argc, char* argv[])
{
    const Options options = readOptions(argc, argv);
    pop1towns::Game game;
    game.setFromLauncher(options.fromLauncher);
    const std::string translationNote = loadTranslation(options.language, game);
    std::string error;
    if (options.titlePicture) {
        if (!game.start(options.gameFolder, options.fontRom, error))
            return 1;
        for (int frame = 0; frame < kTitleFramesMax && !game.titleShown(); ++frame)
            game.tick();
        const std::string folder = platform::userDataFolder("launcher");
        return game.titleShown() && !folder.empty() &&
                       platform::saveFrameBmp(game.frame(), folder + "pop1towns-title.bmp")
                   ? 0
                   : 1;
    }

    const bool testing = !options.testShot.empty();
    if (!platform::openWindow(kWindowTitle, kWindowWidth, kWindowHeight, testing))
        return 1;
    // Sound through the default output, at full volume; the tests are
    // silent (no output opened)
    if (testing)
        platform::muteAudio(true);
    else
        platform::startAudio();
    if (!testing)
        platform::openGamepads();
    if (const std::string folder = platform::userDataFolder("pop1towns"); !folder.empty())
        game.setUserDisk(folder + "userdisk.img");
    if (!game.start(options.gameFolder, options.fontRom, error)) {
        if (!testing)
            writeLog(std::string(kWindowTitle) + "\n" + error);
        platform::showError(kCollectionName, error.c_str(), testing);
        platform::closeWindow();
        return 1;
    }

    // Our options (the tests keep the defaults: full volume, a window)
    if (!testing) {
        game.setOptions(loadTownsOptions());
        platform::setFullscreen(game.options().fullscreen);
    }
    if (options.level > 0)
        game.startAtLevel(options.level, options.room);
    else if (options.scene > 0)
        game.startAtScene(options.scene, options.minutes);
    platform::setMusicSource(util::kCdAudioRate,
                             [&game](int16_t* stereo, int frames) { game.fillSound(stereo, frames); });

    if (testing) {
        const std::string folder = platform::userDataFolder("shots");
        bool saved = !folder.empty();
        int shot = 0;
        std::vector<int16_t> recorded;
        const std::vector<TestStep> steps = readTestSteps(options.testSteps);
        size_t step = 0;
        int stepFrames = 0;
        // --test-poke "tick:address:value,...", hexadecimal address and value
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
        for (int tick = 1; tick <= options.testTicks; ++tick) {
            for (const auto& p : pokes)
                if (int(p[0]) == tick)
                    game.poke(uint16_t(p[1]), uint16_t(p[2]));
            // What the steps hold now
            while (step < steps.size() && stepFrames >= steps[step].frames) {
                ++step;
                stepFrames = 0;
            }
            if (step < steps.size()) {
                if (stepFrames == 0 && steps[step].press)
                    game.keyPressed();
                game.input(steps[step].pad, steps[step].keys);
                ++stepFrames;
            } else {
                game.input(0, 0);
            }
            game.tick();
            if (game.leaving()) {
                std::printf("%5d Leaving chosen: the test ends\n", tick);
                break;
            }
            if (options.testSound) {
                // a frame's sound, as the sound's thread would take it
                const size_t at = recorded.size();
                const int frames = util::kCdAudioRate / 60;
                recorded.resize(at + size_t(frames) * 2);
                game.fillSound(recorded.data() + at, frames);
            }
            for (const std::string& line : game.takeLog())
                std::printf("%5d %s\n", tick, line.c_str());
            if (options.testShots > 0 && tick >= options.testFrom && (tick - options.testFrom) % options.testShots == 0) {
                char name[24];
                std::snprintf(name, sizeof(name), "_%04d.bmp", ++shot);
                saved = saved && platform::saveFrameBmp(game.frame(), folder + options.testShot + name);
            }
        }
        platform::presentFrame(game.frame());
        saved = saved && platform::saveFrameBmp(game.frame(), folder + options.testShot + ".bmp");
        if (options.testSound)
            saved = saved && platform::saveWav(recorded, util::kCdAudioRate, folder + options.testShot + ".wav");
        platform::closeWindow();
        return saved ? 0 : 1;
    }

    writeLog(std::string(kWindowTitle) + "\nCD: " + options.gameFolder + " (language: " + options.language + ")");
    if (!translationNote.empty())
        writeLog("  " + translationNote);
    for (const std::string& line : game.takeLog())
        writeLog("  " + line);
    bool backToLauncher = false;
    // A frame every 1/60 s
    constexpr Uint64 kTickNs = SDL_NS_PER_SECOND / 60;
    Uint64 nextTick = SDL_GetTicksNS();
    std::vector<platform::KeyPress> keys;
    while (platform::pumpWindowEvents(keys)) {
        bool leave = false;
        for (const platform::KeyPress& press : keys) {
            if (press.alt && press.key == '\r') {
                // Alt+Enter: full screen or window (kept as the options' one)
                pop1towns::Menus::Options chosen = game.options();
                chosen.fullscreen = !chosen.fullscreen;
                platform::setFullscreen(chosen.fullscreen);
                game.setOptions(chosen);
                saveTownsOptions(chosen);
            } else if (press.key == SDLK_ESCAPE && !press.pad && game.escapeLeaves()) {
                // Esc leaves (back to the launcher if it started us), but in
                // the menus' windows it gives up
                leave = true;
            } else {
                // Any other key or button ends the presentation and the demo;
                // the menus read the keyboard's keys
                game.keyPressed();
                if (!press.pad)
                    if (const uint8_t code = townsKey(press))
                        game.typed(code);
            }
        }
        keys.clear();
        if (leave) {
            writeLog("  Esc pressed: leaving");
            backToLauncher = options.fromLauncher;
            break;
        }
        const Uint64 now = SDL_GetTicksNS();
        if (now > nextTick + SDL_NS_PER_SECOND)
            nextTick = now;
        game.input(padBits(), keyBits());
        bool fullscreen = game.options().fullscreen;
        while (now >= nextTick && !game.leaving()) {
            game.tick();
            for (const std::string& line : game.takeLog())
                writeLog("  " + line);
            nextTick += kTickNs;
        }
        // Our options changed in the game's menu: the full screen now, the
        // file written (the volumes the game sets itself)
        if (game.takeOptionsChanged()) {
            if (game.options().fullscreen != fullscreen)
                platform::setFullscreen(game.options().fullscreen);
            saveTownsOptions(game.options());
        }
        if (game.leaving()) {
            writeLog(options.fromLauncher ? "  Back to the launcher chosen" : "  Quitting the program chosen");
            backToLauncher = options.fromLauncher;
            break;
        }
        platform::presentFrame(game.frame());
        SDL_Delay(1);
    }
    platform::stopAudio();
    platform::closeWindow();
    return backToLauncher ? platform::kBackToLauncherCode : 0;
}
