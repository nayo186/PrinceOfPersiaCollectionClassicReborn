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
//   --game-folder <folder>   folder of the player's CD image (.cue, .ccd or .iso)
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
//   --test-smooth            with --test-shot: the captures with the smooth motion,
//                            and each frame drawn again unmoved compared with the game's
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
#if defined(__ANDROID__)
// Android runs one program per app: this game is a part of it, started by
// src/android/androidMain.cpp
#define main pop1townsMain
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
// Our video options to the window (all but the full screen)
void applyVideo(const pop1towns::Menus::Options& options)
{
    platform::setPictureFilter(options.softFilter ? util::PictureFilter::Soft : util::PictureFilter::None);
}

constexpr int kWindowWidth = 960;
constexpr int kWindowHeight = 720;
constexpr const char* kCollectionName = "Prince of Persia Collection: Classic Reborn";
constexpr const char* kWindowTitle =
    "Prince of Persia \xC2\xB7 FM Towns \xE2\x80\x94 Prince of Persia Collection: Classic Reborn";
// The most frames played to reach the title for the launcher's picture
constexpr int kTitleFramesMax = 60 * 60;

// The pad's buttons the player chose (the action as the FM Towns pad's A,
// the jump as its B, the menu as its RUN; Back as its SELECT if it has
// nothing else)
void applyControls(const pop1towns::Menus::Options& options)
{
    using platform::ConsoleButton;
    std::array<int, platform::kPadConsoleButtons> buttons;
    buttons.fill(-1);
    const ConsoleButton gives[3] = {ConsoleButton::A, ConsoleButton::B, ConsoleButton::Start};
    for (size_t k = 0; k < 3; ++k)
        buttons[size_t(options.padButtons[k])] = int(gives[k]);
    if (buttons[size_t(platform::PadButton::Back)] < 0)
        buttons[size_t(platform::PadButton::Back)] = int(ConsoleButton::Select);
    platform::setPadConsoleButtons(buttons);
}

// The game's pad as the machine's: its 6 bits (up, down, left, right, A,
// B) from the player's pad (A the action, B jump); in the menus also as at
// first (so that they can always be used)
uint8_t padBits(bool menus)
{
    if (!platform::windowHasFocus())
        return 0;
    using platform::ConsoleButton;
    platform::ConsoleButtons held = platform::padConsoleButtons();
    if (menus) {
        const platform::ConsoleButtons first = platform::padConsoleButtons(true);
        for (size_t k = 0; k < held.held.size(); ++k)
            held.held[k] = held.held[k] || first.held[k];
    }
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
// 7 8 9 up, 1 2 3 down, 7 4 1 left, 9 6 3 right, and Space the action. Not
// the original's: the arrows and the action the keys the player chose (in
// the menus also the first ones)
uint8_t keyBits(const pop1towns::Menus::Options& options, bool menus)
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
    if (any({SDL_SCANCODE_KP_7, SDL_SCANCODE_KP_8, SDL_SCANCODE_KP_9}))
        bits |= 1;
    if (any({SDL_SCANCODE_KP_1, SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_3}))
        bits |= 2;
    if (any({SDL_SCANCODE_KP_7, SDL_SCANCODE_KP_4, SDL_SCANCODE_KP_1}))
        bits |= 4;
    if (any({SDL_SCANCODE_KP_9, SDL_SCANCODE_KP_6, SDL_SCANCODE_KP_3}))
        bits |= 8;
    const std::array<int, 5> first = pop1towns::Menus::defaultKeys();
    for (size_t k = 0; k < 5; ++k) {
        const int code = options.keys[k];
        if ((code > 0 && code < SDL_SCANCODE_COUNT && key[code]) || (menus && key[first[k]]))
            bits |= uint8_t(k < 4 ? 1 << k : 0x10);
    }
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
    bool testSmooth = false;    // the smooth motion in the captures, and checked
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
    int newKey = 0;     // a key (its scancode) for the controls' window waiting for one
    int newPad = -1;    // a pad's button (PadButton) for it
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
            case 'W': step.newKey = SDL_SCANCODE_W; break;
            case 'X': step.newPad = int(platform::PadButton::X); break;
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
        else if (std::strcmp(argv[i], "--test-smooth") == 0)
            options.testSmooth = true;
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
static std::string loadTranslation(const std::string& language, pop1towns::Game& game)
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
        applyVideo(game.options());
        applyControls(game.options());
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
        int smoothSame = 0;
        int smoothDiffer = 0;
        const auto shown = [&]() -> const platform::RgbFrame& {
            return options.testSmooth ? game.frameBetween(0) : game.frame();
        };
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
                if (stepFrames == 0 && steps[step].newKey != 0 && game.waitingControl() == 1)
                    game.control(steps[step].newKey);
                if (stepFrames == 0 && steps[step].newPad >= 0 && game.waitingControl() == 2)
                    game.control(steps[step].newPad);
                game.input(steps[step].pad, steps[step].keys);
                ++stepFrames;
            } else {
                game.input(0, 0);
            }
            game.tick();
            if (options.testSmooth) {
                const int same = game.betweenSame();
                if (same == 0 && smoothDiffer++ < 10)
                    std::printf("%5d Drawn again unmoved: not the same\n", tick);
                smoothSame += same == 1 ? 1 : 0;
            }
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
                saved = saved && platform::saveFrameBmp(shown(), folder + options.testShot + name);
            }
        }
        // With the soft filter chosen in the test, what the window shows as
        // well (<name>_window.bmp)
        if (game.options().softFilter || game.overlay() != nullptr) {
            platform::setFrameOverlay(game.overlay(), game.overlayVersion());
            applyVideo(game.options());
            platform::captureNextPresent(folder + options.testShot + "_window.bmp");
        }
        if (options.testSmooth)
            std::printf("Smooth motion: %d frames drawn again the same, %d not\n", smoothSame, smoothDiffer);
        platform::presentFrame(shown());
        saved = saved && platform::saveFrameBmp(shown(), folder + options.testShot + ".bmp");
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
    Uint64 nextPicture = nextTick;
    std::vector<platform::KeyPress> keys;
    while (platform::pumpWindowEvents(keys)) {
        bool leave = false;
        for (const platform::KeyPress& press : keys) {
            if (const int waiting = game.waitingControl(); waiting != 0 && !press.click) {
                // A new key or button for the controls' window (Esc gives up)
                if (!press.pad && press.scancode == SDL_SCANCODE_ESCAPE)
                    game.control(-1);
                else if (waiting == 1 && !press.pad && press.scancode > 0)
                    game.control(press.scancode);
                else if (waiting == 2 && press.pad && press.padButton >= 0)
                    game.control(platform::padButtonByLetter(press.padButton));
                continue;
            }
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
        game.input(padBits(game.inMenus()), keyBits(game.options(), game.inMenus()));
        bool fullscreen = game.options().fullscreen;
        while (now >= nextTick && !game.leaving()) {
            game.tick();
            for (const std::string& line : game.takeLog())
                writeLog("  " + line);
            nextTick += kTickNs;
        }
        // Our options changed in the game's menu: the full screen now, the
        // video filters, the file written (the volumes the game sets itself)
        if (game.takeOptionsChanged()) {
            if (game.options().fullscreen != fullscreen)
                platform::setFullscreen(game.options().fullscreen);
            applyVideo(game.options());
            applyControls(game.options());
            saveTownsOptions(game.options());
        }
        if (game.leaving()) {
            writeLog(options.fromLauncher ? "  Back to the launcher chosen" : "  Quitting the program chosen");
            backToLauncher = options.fromLauncher;
            break;
        }
        // The pad's picture of the controls' window, or none
        platform::setFrameOverlay(game.overlay(), game.overlayVersion());
        if (game.options().fps > 0) {
            // Ours: at most that many pictures a second, the people between
            // their steps (how far into the next tick the time is); half a
            // picture early is on time (the screen's refresh paces them)
            const Uint64 shown = SDL_GetTicksNS();
            const Uint64 every = SDL_NS_PER_SECOND / Uint64(game.options().fps);
            if (shown + every / 2 >= nextPicture) {
                nextPicture = shown > nextPicture + every ? shown + every : nextPicture + every;
                const double fraction =
                    double(shown + kTickNs - std::min(shown + kTickNs, nextTick)) / double(kTickNs);
                platform::presentFrame(game.frameBetween(std::min(1.0, fraction)));
            }
        } else {
            platform::presentFrame(game.frame());
        }
        SDL_Delay(1);
    }
    platform::stopAudio();
    platform::closeWindow();
    return backToLauncher ? platform::kBackToLauncherCode : 0;
}
