// Launcher.exe: the window before the games of the collection. On the left
// the games (Prince of Persia, Prince of Persia 2 later); on the right the
// chosen game's versions, the folder of the player's copy (checked against
// each version's own check, knownFilesDos.h, knownFilesSnes.h and knownFilesTowns.h, which also tell
// which version it is), the game's language and
// Play, which starts that version's program with that folder. It also looks for new
// versions of the collection (updater.h). Its texts in English, Spanish and
// French (launcherText.h); what it keeps goes to UserData\launcher.ini. It
// never writes in the game's folder.
//
// Tests that do not disturb the user (the window stays hidden; nothing is
// saved, no update is looked for): --test-shot <name> saves the screen to
// UserData/shots/<name>.bmp and ends; before it --test-language <en|es|fr|pt|de|ru>,
// --test-game <pop1|pop2>, --test-version <dos|snes|fmtowns>, --test-game-language <code> and
// --test-panel <about|updates|warning>; --test-repair also puts back the
// missing translations first (in a build with a version: see updater.h).

#include "folderDialog.h"
#include "knownFilesDos.h"
#include "knownFilesSnes.h"
#include "knownFilesPop2.h"
#include "knownFilesTowns.h"
#include "launcherAssets.h"
#include "launcherText.h"
#include "updater.h"
#if defined(__ANDROID__)
#include "androidJava.h"
#include "launcherMain.h"
#endif

#include "platform/launcherLink.h"
#include "platform/userData.h"
#include "platform/windowIcon.h"

#include <SDL3/SDL.h>
#if defined(__ANDROID__)
// Android runs one program per app: the launcher is a part of it, started by
// src/android/androidMain.cpp
#define main launcherMain
#include <SDL3/SDL.h>
#else
#include <SDL3/SDL_main.h>
#endif

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr float kPi = 3.14159265f;

const char* const kWindowTitle = "Prince of Persia Collection: Classic Reborn";
const char* const kSettingsFile = "launcher.ini";
// The game's title screen, drawn by the game for the launcher (--title-picture)
const char* const kTitlePicture = "pop1dos-title.bmp";
const char* const kSnesTitlePicture = "pop1snes-title.bmp";
const char* const kTownsTitlePicture = "pop1towns-title.bmp";
const char* const kPop2TitlePicture = "pop2dos-title.bmp";

// The design's size, in units (pixels at 100 % of Windows' scaling)
constexpr float kWidth = 1100, kHeight = 700;
constexpr float kSideWidth = 300;          // the games' column
constexpr float kMainLeft = 332, kMainRight = 1068;

// Colours: night blue and gold
const ImU32 kBackground = IM_COL32(13, 18, 34, 255);
const ImU32 kSide = IM_COL32(18, 26, 48, 255);
const ImU32 kLine = IM_COL32(42, 53, 87, 255);
const ImU32 kSelected = IM_COL32(36, 49, 90, 255);
const ImU32 kSlot = IM_COL32(26, 36, 64, 255);
const ImU32 kButton = IM_COL32(29, 40, 71, 255);
const ImU32 kButtonHover = IM_COL32(40, 54, 94, 255);
const ImU32 kButtonLine = IM_COL32(58, 71, 112, 255);
const ImU32 kGold = IM_COL32(232, 184, 90, 255);
const ImU32 kGoldHover = IM_COL32(255, 210, 127, 255);
const ImU32 kOnGold = IM_COL32(26, 19, 6, 255);
const ImU32 kTitle = IM_COL32(243, 226, 181, 255);
const ImU32 kText = IM_COL32(233, 228, 214, 255);
const ImU32 kText2 = IM_COL32(207, 213, 230, 255);
const ImU32 kDim = IM_COL32(154, 163, 189, 255);
const ImU32 kFaint = IM_COL32(111, 122, 153, 255);
const ImU32 kOk = IM_COL32(143, 209, 143, 255);
const ImU32 kWarn = IM_COL32(240, 168, 104, 255);

struct Fonts {
    ImFont* label = nullptr;     // Inter SemiBold 11, the sections' names
    ImFont* small = nullptr;     // Inter 12
    ImFont* normal = nullptr;    // Inter 13
    ImFont* bold = nullptr;      // Inter SemiBold 14
    ImFont* emblem = nullptr;    // Cinzel 13, CLASSIC REBORN
    ImFont* game = nullptr;      // Cinzel 16, the games' names
    ImFont* play = nullptr;      // Cinzel 18, PLAY
    ImFont* name = nullptr;      // Cinzel 23, the collection's name
    ImFont* hero = nullptr;      // Cinzel 24, the chosen version
};

enum class GameId { Pop1, Pop2 };
enum class VersionId { Dos, Snes, FmTowns, Pop2Dos };

struct Version {
    VersionId id;
    GameId game;
    const char* name;
    const char* key;      // in launcher.ini
    const char* folder;   // where the launcher looks for it first, next to the programs
    bool playable;        // the collection has its engine
    LauncherText year;
    LauncherText text;
};

const Version kVersions[] = {
    {VersionId::Dos, GameId::Pop1, "MS-DOS", "dos", "Game/Prince of Persia/MS-DOS", true, LauncherText::HeroDosYear,
     LauncherText::HeroDosText},
    {VersionId::Snes, GameId::Pop1, "Super Nintendo", "snes", "Game/Prince of Persia/Super Nintendo", true,
     LauncherText::HeroSnesYear, LauncherText::HeroSnesText},
    {VersionId::FmTowns, GameId::Pop1, "FM Towns", "fmtowns", "Game/Prince of Persia/FM Towns", true,
     LauncherText::HeroFmtYear, LauncherText::HeroFmtText},
    {VersionId::Pop2Dos, GameId::Pop2, "MS-DOS", "dos", "Game/Prince of Persia 2/MS-DOS", true,
     LauncherText::HeroPop2Year, LauncherText::HeroPop2Text},
};

// What a panel over the screen shows
enum class Panel { None, Warning, About, Updates };

// A translation of a game: Languages/<game>-<code>.txt next to the programs,
// with its name in its "name = ..." line
struct GameLanguage {
    std::string code;
    std::string name;
};

struct Launcher {
    LauncherLanguage language = LauncherLanguage::English;
    GameId game = GameId::Pop1;
    VersionId version = VersionId::Dos;
    std::string dosFolder;            // Prince of Persia for DOS (UTF-8)
    std::string snesFolder;           // Prince of Persia for the Super Nintendo: its ROM's folder
    std::string townsFolder;          // Prince of Persia for the FM Towns: its CD image's folder
    std::string pop2Folder;           // Prince of Persia 2 for DOS: its folder, or its CD image's
    std::string pop1Language = "en";  // the game's language: "en" (the original) or a translation's code
    std::vector<GameLanguage> pop1Languages;    // the translations next to the programs
    std::string snesLanguage = "en";  // the Super Nintendo version's (its own: not the DOS texts)
    std::vector<GameLanguage> snesLanguages;    // its translations (Languages/pop1snes-<code>.txt, for the American ROM)
    std::string townsLanguage = "ja"; // the FM Towns version's: "ja" its own Japanese, or a translation's code
    std::vector<GameLanguage> townsLanguages;   // its translations (Languages/pop1towns-<code>.txt)
    std::string pop2Language = "en";  // Prince of Persia 2's: "en" (the original) or a translation's code
    std::vector<GameLanguage> pop2Languages;    // its translations (Languages/pop2dos-<code>.txt)
    FolderCheck check;                // of the chosen version's folder
    FolderCheck dosCheck;             // each version's folder, as last checked
    FolderCheck snesCheck;
    FolderCheck townsCheck;
    FolderCheck pop2Check;
    bool versionChanged = false;      // another version chosen: its check and picture
    SDL_Texture* titlePicture = nullptr;      // the chosen version's (one of these:)
    SDL_Texture* titlePictures[4] = {};       // each version's (DOS, Super Nintendo, FM Towns, PoP2 DOS), made once
    bool titleMade[4] = {};                   // its picture asked of the game already
    int titlePending = -1;                    // the one to make after this frame (shown "loading")
    Panel panel = Panel::None;
    bool updateDismissed = false;     // Not now pressed
    std::string repairedVersion;      // the version whose Languages and licenses were put back (once)
    bool quit = false;
    SDL_Process* playing = nullptr;   // the game started by PLAY, while it runs (the window hidden)
};

const char* text(const Launcher& l, LauncherText t)
{
    return launcherText(l.language, t);
}

const Version& versionOf(VersionId id)
{
    for (const Version& v : kVersions)
        if (v.id == id)
            return v;
    return kVersions[0];
}

// The folder of a version's copy
std::string& folderOf(Launcher& l, VersionId version)
{
    return version == VersionId::Snes      ? l.snesFolder
           : version == VersionId::FmTowns ? l.townsFolder
           : version == VersionId::Pop2Dos ? l.pop2Folder
                                           : l.dosFolder;
}

const std::string& folderOf(const Launcher& l, VersionId version)
{
    return version == VersionId::Snes      ? l.snesFolder
           : version == VersionId::FmTowns ? l.townsFolder
           : version == VersionId::Pop2Dos ? l.pop2Folder
                                           : l.dosFolder;
}

// The folder of the chosen version's copy
std::string& folderOf(Launcher& l)
{
    return folderOf(l, l.version);
}

const std::string& folderOf(const Launcher& l)
{
    return folderOf(l, l.version);
}

// A version's folder as last checked
FolderCheck& checkOf(Launcher& l, VersionId version)
{
    return version == VersionId::Snes      ? l.snesCheck
           : version == VersionId::FmTowns ? l.townsCheck
           : version == VersionId::Pop2Dos ? l.pop2Check
                                           : l.dosCheck;
}

const FolderCheck& checkOf(const Launcher& l, VersionId version)
{
    return version == VersionId::Snes      ? l.snesCheck
           : version == VersionId::FmTowns ? l.townsCheck
           : version == VersionId::Pop2Dos ? l.pop2Check
                                           : l.dosCheck;
}

// A version's own check of a folder
FolderCheck checkVersionFolder(VersionId version, const std::string& folder)
{
    return version == VersionId::Snes      ? checkSnesFolder(folder)
           : version == VersionId::FmTowns ? checkTownsFolder(folder)
           : version == VersionId::Pop2Dos ? checkPop2Folder(folder)
                                           : checkDosFolder(folder);
}

// The version's place among the title pictures
int pictureIndex(VersionId version)
{
    return version == VersionId::Snes ? 1 : version == VersionId::FmTowns ? 2 : version == VersionId::Pop2Dos ? 3 : 0;
}

// The version's game can be played with what its check found
bool editionPlayable(VersionId version, Edition edition)
{
    if (version == VersionId::Snes)
        return edition == Edition::SnesUsa || edition == Edition::SnesJapan;
    if (version == VersionId::FmTowns)
        return edition == Edition::TownsJapan;
    if (version == VersionId::Pop2Dos)
        return edition == Edition::Pop2Dos11;
    return version == VersionId::Dos && edition != Edition::None;
}

using platform::programFolder;

std::vector<GameLanguage> findLanguages(const std::string& game)
{
    std::vector<GameLanguage> found;
    std::error_code error;
    const std::filesystem::path folder = std::filesystem::u8path(programFolder() + "Languages");
    const std::string prefix = game + "-";
    for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
        const std::string file = entry.path().filename().u8string();
        if (file.size() <= prefix.size() + 4 || file.compare(0, prefix.size(), prefix) != 0 ||
            file.compare(file.size() - 4, 4, ".txt") != 0)
            continue;
        GameLanguage language;
        language.code = file.substr(prefix.size(), file.size() - prefix.size() - 4);
        std::ifstream in(entry.path());
        std::string line;
        while (std::getline(in, line)) {
            if (line.compare(0, 3, "\xEF\xBB\xBF") == 0)
                line.erase(0, 3);
            const size_t equals = line.find('=');
            if (equals == std::string::npos)
                continue;
            std::string key = line.substr(0, equals), value = line.substr(equals + 1);
            auto trim = [](std::string& t) {
                t.erase(0, t.find_first_not_of(" \t\r"));
                t.erase(t.find_last_not_of(" \t\r") + 1);
            };
            trim(key);
            trim(value);
            if (key == "name") {
                language.name = value;
                break;
            }
        }
        if (language.name.empty())
            language.name = language.code;
        found.push_back(language);
    }
    std::sort(found.begin(), found.end(),
              [](const GameLanguage& a, const GameLanguage& b) { return a.name < b.name; });
    return found;
}

// Each version's translations; with forget, a language no longer there is
// the original's again
void findAllLanguages(Launcher& l, bool forget)
{
    auto known = [](const std::vector<GameLanguage>& languages, const std::string& code) {
        return std::any_of(languages.begin(), languages.end(),
                           [&](const GameLanguage& language) { return language.code == code; });
    };
    l.pop1Languages = findLanguages("pop1dos");
    if (forget && !known(l.pop1Languages, l.pop1Language))
        l.pop1Language = "en";
    l.snesLanguages = findLanguages("pop1snes");
    if (forget && !known(l.snesLanguages, l.snesLanguage))
        l.snesLanguage = "en";
    l.townsLanguages = findLanguages("pop1towns");
    if (forget && !known(l.townsLanguages, l.townsLanguage))
        l.townsLanguage = "ja";
    l.pop2Languages = findLanguages("pop2dos");
    if (forget && !known(l.pop2Languages, l.pop2Language))
        l.pop2Language = "en";
}

// --- launcher.ini -------------------------------------------------------------

std::string settingsPath()
{
    const std::string folder = platform::userDataFolder("");
    return folder.empty() ? std::string() : folder + kSettingsFile;
}

// A folder inside the programs' own (the package's Game folder) is kept
// relative to it, so that the package can be carried anywhere
std::string savedFolder(const std::string& folder)
{
    const std::string base = programFolder();
    if (!base.empty() && folder.size() > base.size() && folder.compare(0, base.size(), base) == 0)
        return folder.substr(base.size());
    return folder;
}

std::string loadedFolder(const std::string& folder)
{
    if (folder.empty() || std::filesystem::u8path(folder).is_absolute())
        return folder;
    return std::filesystem::u8path(programFolder() + folder).make_preferred().u8string();
}

// With no folder chosen yet (the first start), each version's copy in its
// folder next to the programs (Game/Prince of Persia/MS-DOS, .../Super
// Nintendo, .../FM Towns, Game/Prince of Persia 2/MS-DOS), if it is there
void findGameFolder(Launcher& l)
{
    for (const VersionId version : {VersionId::Dos, VersionId::Snes, VersionId::FmTowns, VersionId::Pop2Dos}) {
        if (!folderOf(l, version).empty())
            continue;
        const std::string folder =
            std::filesystem::u8path(programFolder() + versionOf(version).folder).make_preferred().u8string();
        if (checkVersionFolder(version, folder).edition != Edition::None)
            folderOf(l, version) = folder;
    }
}

void loadSettings(Launcher& l)
{
    l.language = systemLanguage();
    std::ifstream in(std::filesystem::u8path(settingsPath()));
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t equals = line.find('=');
        if (equals == std::string::npos)
            continue;
        const std::string key = line.substr(0, equals), value = line.substr(equals + 1);
        if (key == "language") {
            for (int k = 0; k < int(LauncherLanguage::Count); ++k)
                if (value == languageCode(LauncherLanguage(k)))
                    l.language = LauncherLanguage(k);
        } else if (key == "game")
            l.game = value == "pop2" ? GameId::Pop2 : GameId::Pop1;
        else if (key == "version") {
            for (const Version& v : kVersions)
                if (v.game == l.game && value == v.key)
                    l.version = v.id;
        } else if (key == "pop1.dos.folder")
            l.dosFolder = loadedFolder(value);
        else if (key == "pop1.snes.folder")
            l.snesFolder = loadedFolder(value);
        else if (key == "pop1.fmtowns.folder")
            l.townsFolder = loadedFolder(value);
        else if (key == "pop2.dos.folder")
            l.pop2Folder = loadedFolder(value);
        else if (key == "pop1.language")
            l.pop1Language = value;
        else if (key == "pop1.snes.language")
            l.snesLanguage = value;
        else if (key == "pop1.fmtowns.language")
            l.townsLanguage = value;
        else if (key == "pop2.language")
            l.pop2Language = value;
        else if (key == "repaired")
            l.repairedVersion = value;
    }
    if (versionOf(l.version).game != l.game)
        l.version = l.game == GameId::Pop1 ? VersionId::Dos : VersionId::Pop2Dos;
}

void saveSettings(const Launcher& l)
{
    std::ofstream out(std::filesystem::u8path(settingsPath()), std::ios::binary);
    out << "language=" << languageCode(l.language) << "\n"
        << "game=" << (l.game == GameId::Pop2 ? "pop2" : "pop1") << "\n"
        << "version=" << versionOf(l.version).key << "\n"
        << "pop1.dos.folder=" << savedFolder(l.dosFolder) << "\n"
        << "pop1.snes.folder=" << savedFolder(l.snesFolder) << "\n"
        << "pop1.fmtowns.folder=" << savedFolder(l.townsFolder) << "\n"
        << "pop2.dos.folder=" << savedFolder(l.pop2Folder) << "\n"
        << "pop1.language=" << l.pop1Language << "\n"
        << "pop1.snes.language=" << l.snesLanguage << "\n"
        << "pop1.fmtowns.language=" << l.townsLanguage << "\n"
        << "pop2.language=" << l.pop2Language << "\n";
    if (!l.repairedVersion.empty())
        out << "repaired=" << l.repairedVersion << "\n";
}

// --- The game ------------------------------------------------------------------

// Each version is a program of its own (their engines share nothing)
#ifdef _WIN32
const char* const kDosProgram = "PrinceOfPersia.exe";
const char* const kSnesProgram = "PrinceOfPersiaSNES.exe";
const char* const kTownsProgram = "PrinceOfPersiaFMTowns.exe";
const char* const kPop2Program = "PrinceOfPersia2.exe";
#else
const char* const kDosProgram = "PrinceOfPersia";
const char* const kSnesProgram = "PrinceOfPersiaSNES";
const char* const kTownsProgram = "PrinceOfPersiaFMTowns";
const char* const kPop2Program = "PrinceOfPersia2";
#endif

// Starts the chosen version's program with those arguments; waits for it to
// end if asked (its exit code in `exitCode`), or keeps it in `running`. False
// if it could not be started
const char* programOf(const Launcher& l)
{
    return l.version == VersionId::Snes      ? kSnesProgram
           : l.version == VersionId::FmTowns ? kTownsProgram
           : l.version == VersionId::Pop2Dos ? kPop2Program
                                             : kDosProgram;
}

#if defined(__ANDROID__)
// Android: the games are parts of this program (launcherMain.h)
GameRunner s_gameRunner = nullptr;
std::string s_playProgram;
std::vector<std::string> s_playArgs;
bool s_playAsked = false;
#endif

bool runGame(const Launcher& l, const std::vector<std::string>& args, bool wait, int* exitCode = nullptr,
             SDL_Process** running = nullptr)
{
#if defined(__ANDROID__)
    // Waited for (the title pictures): run here, now. Played: when the
    // launcher has ended (play)
    (void)running;
    if (!wait) {
        s_playProgram = programOf(l);
        s_playArgs = args;
        s_playAsked = true;
        return true;
    }
    const int code = s_gameRunner ? s_gameRunner(programOf(l), args) : -1;
    if (exitCode)
        *exitCode = code;
    return code != -1;
#else
    const std::string program = programFolder() + programOf(l);
    std::vector<const char*> argv = {program.c_str()};
    for (const std::string& arg : args)
        argv.push_back(arg.c_str());
    argv.push_back(nullptr);
    // Without a console (the launcher has none): SDL's default, the
    // launcher's own, cannot be given and the game would not start
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, argv.data());
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_Process* process = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!process)
        return false;
    if (wait) {
        int code = 1;
        SDL_WaitProcess(process, true, &code);
        if (exitCode)
            *exitCode = code;
    } else if (running) {
        *running = process;
        return true;
    }
    SDL_DestroyProcess(process);  // if not waited for, it keeps running
    return true;
#endif
}

// The game asked to draw the chosen version's title screen (nullptr: none)
SDL_Texture* makeTitlePicture(Launcher& l, SDL_Renderer* renderer)
{
    if (l.check.edition == Edition::None || l.check.edition == Edition::Unknown)
        return nullptr;
    const std::string folder = platform::userDataFolder("launcher");
    if (folder.empty())
        return nullptr;
    const char* const pictures[4] = {kTitlePicture, kSnesTitlePicture, kTownsTitlePicture, kPop2TitlePicture};
    const std::string path = folder + pictures[pictureIndex(l.version)];
    std::error_code error;
    std::filesystem::remove(std::filesystem::u8path(path), error);
    int code = 1;
    if (!runGame(l, {"--game-folder", folderOf(l), "--title-picture"}, true, &code) || code != 0)
        return nullptr;
    SDL_Surface* surface = SDL_LoadBMP(path.c_str());
    if (!surface)
        return nullptr;
    SDL_Texture* picture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
    if (picture)
        SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_LINEAR);
    return picture;
}

// The picture of the version: its title screen, drawn by the game itself
// from the player's copy into UserData\launcher (only for the version the
// engine plays). The game takes a while to draw it (the Super Nintendo's
// plays its start until the title shows), so each version's is made once
// and kept, and made again only when its folder changes (`again`); while it
// is made, a frame saying so is shown first (makePendingPicture)
void loadTitlePicture(Launcher& l, SDL_Renderer*, bool again)
{
    const int index = pictureIndex(l.version);
    if (again || !l.titleMade[index]) {
        if (l.titlePictures[index]) {
            SDL_DestroyTexture(l.titlePictures[index]);
            l.titlePictures[index] = nullptr;
        }
        l.titleMade[index] = true;
        l.titlePending = index;
    }
    l.titlePicture = l.titlePictures[index];
}

// After a frame that said "loading": the picture asked for, made
void makePendingPicture(Launcher& l, SDL_Renderer* renderer)
{
    const int index = l.titlePending;
    l.titlePending = -1;
    if (index != pictureIndex(l.version))
        return;
    l.titlePictures[index] = makeTitlePicture(l, renderer);
    l.titlePicture = l.titlePictures[index];
}

void checkFolder(Launcher& l, SDL_Renderer* renderer)
{
    l.check = checkOf(l, l.version) = checkVersionFolder(l.version, folderOf(l));
    loadTitlePicture(l, renderer, true);
}

// At the start: every version's folder, then the chosen one's picture
void checkAllFolders(Launcher& l, SDL_Renderer* renderer)
{
    for (const VersionId version : {VersionId::Dos, VersionId::Snes, VersionId::FmTowns, VersionId::Pop2Dos})
        checkOf(l, version) = checkVersionFolder(version, folderOf(l, version));
    l.check = checkOf(l, l.version);
    loadTitlePicture(l, renderer, false);
}

// Another version chosen: its last check and its picture (made the first
// time only)
void versionChosen(Launcher& l, SDL_Renderer* renderer)
{
    l.check = checkOf(l, l.version);
    loadTitlePicture(l, renderer, false);
}

bool hasProblems(const FolderCheck& check)
{
    return check.edition == Edition::Unknown || !check.missing.empty() || !check.different.empty();
}

// The chosen version can be played now
bool canPlay(const Launcher& l)
{
    return editionPlayable(l.version, l.check.edition);
}

void play(Launcher& l)
{
    std::vector<std::string> args = {"--game-folder", folderOf(l), platform::kFromLauncherArgument};
    if (l.version == VersionId::Dos)
        args.insert(args.end(), {"--language", l.pop1Language});
    else if (l.version == VersionId::Snes && l.check.edition == Edition::SnesUsa && l.snesLanguage != "en")
        args.insert(args.end(), {"--language", l.snesLanguage});
    else if (l.version == VersionId::FmTowns && l.townsLanguage != "ja")
        args.insert(args.end(), {"--language", l.townsLanguage});
    else if (l.version == VersionId::Pop2Dos && l.pop2Language != "en")
        args.insert(args.end(), {"--language", l.pop2Language});
    if (!runGame(l, args, false, nullptr, &l.playing)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kWindowTitle, text(l, LauncherText::NotStarted), nullptr);
        return;
    }
#if defined(__ANDROID__)
    // Android: the launcher ends and the game runs after it (launcherMain.h)
    l.quit = true;
    return;
#endif
    // The launcher hides and waits (waitForGame): the game's menu can bring
    // it back, to choose another
}

// While the game started by PLAY runs: the window hidden, nothing drawn.
// When it ends, back if it asked so (its menu), else the launcher ends too.
// True while it still runs
bool waitForGame(Launcher& l, SDL_Window* window)
{
    if (!l.playing)
        return false;
    if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN))
        SDL_HideWindow(window);
    int code = 0;
    if (!SDL_WaitProcess(l.playing, false, &code)) {
        SDL_Event event;
        if (SDL_WaitEventTimeout(&event, 100))
            while (SDL_PollEvent(&event)) {
            }
        return true;
    }
    SDL_DestroyProcess(l.playing);
    l.playing = nullptr;
    if (code == platform::kBackToLauncherCode) {
        SDL_ShowWindow(window);
        SDL_RaiseWindow(window);
    } else {
        l.quit = true;
    }
    return false;
}

// --- Drawing, in units of the design (U) -------------------------------------------

float s_scale = 1;
// Where the design starts in the window: in the middle of a screen of another
// shape (a phone's)
float s_left = 0, s_top = 0;

ImVec2 U(float x, float y)
{
    return ImVec2(s_left + x * s_scale, s_top + y * s_scale);
}

// A size of the design, in the window's pixels
ImVec2 sizeU(float w, float h)
{
    return ImVec2(w * s_scale, h * s_scale);
}

ImDrawList* draw()
{
    return ImGui::GetWindowDrawList();
}

void textAt(ImFont* font, float x, float y, ImU32 colour, const char* t)
{
    draw()->AddText(font, font->FontSize, U(x, y), colour, t);
}

float textWidth(ImFont* font, const char* t)
{
    return font->CalcTextSizeA(font->FontSize, FLT_MAX, 0, t).x / s_scale;
}

// Text broken into lines of that width; its height
float wrappedText(ImFont* font, float x, float y, float width, ImU32 colour, const char* t)
{
    draw()->AddText(font, font->FontSize, U(x, y), colour, t, nullptr, width * s_scale);
    return font->CalcTextSizeA(font->FontSize, FLT_MAX, width * s_scale, t).y / s_scale;
}

// Text with room between its letters (the sections' names); its width
float spacedText(ImFont* font, float x, float y, ImU32 colour, const char* t, float spacing)
{
    const float start = x;
    for (const char* c = t; *c;) {
        const char* next = c + 1;
        while ((*next & 0xC0) == 0x80)
            ++next;
        draw()->AddText(font, font->FontSize, U(x, y), colour, c, next);
        x += font->CalcTextSizeA(font->FontSize, FLT_MAX, 0, c, next).x / s_scale + spacing;
        c = next;
    }
    return x - start;
}

// An area that can be pressed: true when it was; `hovered` while the mouse is on it
bool pressArea(const char* id, float x0, float y0, float x1, float y1, bool enabled, bool* hovered = nullptr)
{
    if (hovered)
        *hovered = false;
    // Nothing under a panel takes the mouse (the panel's buttons, drawn after, would not get it)
    if (!enabled)
        return false;
    ImGui::SetCursorScreenPos(U(x0, y0));
    ImGui::PushID(id);
    const bool pressed = ImGui::InvisibleButton("b", sizeU(x1 - x0, y1 - y0)) && enabled;
    if (hovered)
        *hovered = ImGui::IsItemHovered() && enabled;
    if (ImGui::IsItemHovered() && enabled)
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImGui::PopID();
    return pressed;
}

// A button with a line around it (or golden: `gold`)
bool button(const char* id, float x0, float y0, float x1, float y1, ImFont* font, const char* label, bool gold,
            bool enabled = true)
{
    bool hovered = false;
    const bool pressed = pressArea(id, x0, y0, x1, y1, enabled, &hovered);
    if (gold && enabled)
        draw()->AddRectFilled(U(x0, y0), U(x1, y1), hovered ? kGoldHover : kGold, 6 * s_scale);
    else {
        draw()->AddRectFilled(U(x0, y0), U(x1, y1), hovered ? kButtonHover : kButton, 6 * s_scale);
        draw()->AddRect(U(x0, y0), U(x1, y1), kButtonLine, 6 * s_scale, 0, s_scale);
    }
    const float w = textWidth(font, label), h = font->FontSize / s_scale;
    textAt(font, (x0 + x1) / 2 - w / 2, (y0 + y1) / 2 - h / 2, gold && enabled ? kOnGold : enabled ? kText : kFaint,
           label);
    return pressed;
}

// A button of the bottom row, as wide as its text, from x; its right edge
float rowButton(const char* id, float x, float y, ImFont* font, const char* label, bool& pressed)
{
    const float right = x + textWidth(font, label) + 32;
    bool hovered = false;
    pressed = pressArea(id, x, y, right, y + 44, true, &hovered);
    draw()->AddRectFilled(U(x, y), U(right, y + 44), hovered ? kButton : IM_COL32(0, 0, 0, 0), 8 * s_scale);
    draw()->AddRect(U(x, y), U(right, y + 44), kLine, 8 * s_scale, 0, s_scale);
    textAt(font, x + 16, y + 22 - font->FontSize / s_scale / 2, kText2, label);
    return right;
}

// A panel in the middle, over the screen darkened
void panelBox(float x0, float y0, float x1, float y1)
{
    draw()->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, IM_COL32(0, 0, 0, 160));
    draw()->AddRectFilled(U(x0, y0), U(x1, y1), kSide, 12 * s_scale);
    draw()->AddRect(U(x0, y0), U(x1, y1), kGold, 12 * s_scale, 0, s_scale);
}

// The emblem: a palace's arch
void drawArch(float x, float y)
{
    ImDrawList* d = draw();
    d->PathLineTo(U(x + 4, y + 39));
    d->PathLineTo(U(x + 4, y + 20));
    d->PathArcTo(U(x + 23, y + 20), 19 * s_scale, kPi, 2 * kPi, 24);
    d->PathLineTo(U(x + 42, y + 39));
    d->PathStroke(kGold, 0, 2.5f * s_scale);
    d->PathLineTo(U(x + 12, y + 39));
    d->PathLineTo(U(x + 12, y + 22));
    d->PathArcTo(U(x + 23, y + 22), 11 * s_scale, kPi, 2 * kPi, 16);
    d->PathLineTo(U(x + 34, y + 39));
    d->PathStroke(IM_COL32(232, 184, 90, 150), 0, 1.5f * s_scale);
}

// The mark before the check's line: a tick, or a circle
void drawCheckMark(float x, float y, ImU32 colour, bool tick)
{
    ImDrawList* d = draw();
    d->AddCircle(U(x + 8, y + 8), 7 * s_scale, colour, 20, 1.5f * s_scale);
    if (tick) {
        d->PathLineTo(U(x + 4.5f, y + 8.2f));
        d->PathLineTo(U(x + 6.8f, y + 10.5f));
        d->PathLineTo(U(x + 11.5f, y + 5.7f));
        d->PathStroke(colour, 0, 1.5f * s_scale);
    }
}

// --- The screen ------------------------------------------------------------------

// The folder chosen in SDL's dialog (Linux, macOS), which answers from
// another thread, for the version it was asked for; taken by the main loop
// (takeChosenFolder)
std::mutex s_chosenMutex;
std::string s_chosenFolder;
bool s_folderChosen = false;
VersionId s_chosenFor = VersionId::Dos;

void SDLCALL folderChosen(void*, const char* const* files, int)
{
    std::lock_guard<std::mutex> lock(s_chosenMutex);
    if (files && files[0]) {
        s_chosenFolder = files[0];
        s_folderChosen = true;
    }
}

void useFolder(Launcher& l, VersionId version, const std::string& chosen, SDL_Renderer* renderer)
{
    folderOf(l, version) = chosen;
    saveSettings(l);
    if (l.version == version)
        checkFolder(l, renderer);
}

#if defined(__ANDROID__)
// Android: the game copied from a folder of the phone into the version's
// folder of the app (androidJava.h), for that version; the main loop
// follows it (followImport)
bool s_importing = false;
bool s_importFailed = false;
VersionId s_importFor = VersionId::Dos;

std::string importFolderOf(VersionId version)
{
    return programFolder() + versionOf(version).folder + "/";
}

void followImport(Launcher& l, SDL_Renderer* renderer)
{
    if (!s_importing)
        return;
    const ImportProgress progress = androidImportProgress();
    if (progress.state == ImportState::Done) {
        s_importing = false;
        std::string folder = importFolderOf(s_importFor);
        folder.pop_back();
        useFolder(l, s_importFor, std::filesystem::u8path(folder).make_preferred().u8string(), renderer);
    } else if (progress.state == ImportState::Failed) {
        s_importing = false;
        s_importFailed = true;
    } else if (progress.state == ImportState::Cancelled || progress.state == ImportState::Idle) {
        s_importing = false;
    }
}

// While it copies: a line over everything, with how far it is
void drawImport(Launcher& l, const Fonts& f);
#endif

void chooseFolder(Launcher& l, SDL_Window* window, SDL_Renderer* renderer)
{
#if defined(__ANDROID__)
    (void)window;
    (void)renderer;
    if (!s_importing) {
        s_importing = true;
        s_importFailed = false;
        s_importFor = l.version;
        androidImportStart(importFolderOf(l.version));
    }
    return;
#endif
    std::string chosen;
    if (chooseFolderNative(window, folderOf(l), text(l, LauncherText::ChooseFolderTitle), chosen)) {
        useFolder(l, l.version, chosen, renderer);
        return;
    }
#ifndef _WIN32
    // Elsewhere SDL's dialog (the desktop's own, through its portal or
    // zenity), which answers later
    {
        std::lock_guard<std::mutex> lock(s_chosenMutex);
        s_folderChosen = false;
        s_chosenFor = l.version;
    }
    SDL_ShowOpenFolderDialog(folderChosen, nullptr, window, folderOf(l).empty() ? nullptr : folderOf(l).c_str(),
                             false);
#endif
}

// A folder chosen in SDL's dialog, once it answered
void takeChosenFolder(Launcher& l, SDL_Renderer* renderer)
{
    std::string chosen;
    VersionId version;
    {
        std::lock_guard<std::mutex> lock(s_chosenMutex);
        if (!s_folderChosen)
            return;
        s_folderChosen = false;
        chosen = s_chosenFolder;
        version = s_chosenFor;
    }
    useFolder(l, version, chosen, renderer);
}

void drawSide(Launcher& l, const Fonts& f)
{
    ImDrawList* d = draw();
    d->AddRectFilled(U(0, 0), U(kSideWidth, kHeight), kSide);
    d->AddLine(U(kSideWidth, 0), U(kSideWidth, kHeight), kLine, s_scale);

    drawArch(22, 26);
    textAt(f.name, 22, 74, kTitle, "Prince of Persia");
    textAt(f.name, 22, 102, kTitle, "Collection");
    spacedText(f.emblem, 22, 134, kGold, "CLASSIC REBORN", 3);

    spacedText(f.label, 22, 174, kDim, text(l, LauncherText::Games), 2);
    struct GameRow {
        GameId id;
        const char* name;
        LauncherText sub;
    };
    const GameRow games[] = {{GameId::Pop1, "Prince of Persia", LauncherText::Pop1Sub},
                             {GameId::Pop2, "Prince of Persia 2", LauncherText::Pop2Sub}};
    float y = 196;
    for (const GameRow& g : games) {
        const float y1 = y + 76;
        bool hovered = false;
        const bool chosen = l.game == g.id;
        if (pressArea(g.name, 22, y, 278, y1, l.panel == Panel::None, &hovered) && !chosen) {
            l.game = g.id;
            l.version = g.id == GameId::Pop1 ? VersionId::Dos : VersionId::Pop2Dos;
            l.versionChanged = true;
            saveSettings(l);
        }
        d->AddRectFilled(U(22, y), U(278, y1), chosen ? kSelected : hovered ? kButton : IM_COL32(0, 0, 0, 0),
                         10 * s_scale);
        d->AddRect(U(22, y), U(278, y1), chosen ? kGold : kLine, 10 * s_scale, 0, s_scale);
        textAt(f.game, 38, y + 14, kText, g.name);
        wrappedText(f.small, 38, y + 38, 226, kDim, text(l, g.sub));
        y = y1 + 10;
    }
}

// The new version of the collection, at the bottom of the games' column
void drawUpdateBox(Launcher& l, const Fonts& f)
{
    const UpdateState state = updaterState();
    const bool shown = state == UpdateState::Installing || state == UpdateState::InstallFailed
                       || (state == UpdateState::Available && !l.updateDismissed);
    if (!shown)
        return;
    const std::string latest = updaterLatestVersion();
    ImDrawList* d = draw();
    d->AddRectFilled(U(22, 506), U(278, 624), kButton, 10 * s_scale);
    d->AddRect(U(22, 506), U(278, 624), kGold, 10 * s_scale, 0, s_scale);
    char line[256];
    std::snprintf(line, sizeof(line), text(l, LauncherText::UpdateNew), latest.c_str());
    textAt(f.bold, 36, 518, kTitle, line);
    switch (state) {
    case UpdateState::Available:
        std::snprintf(line, sizeof(line), text(l, LauncherText::UpdateNewText), launcherVersion());
        break;
    case UpdateState::Installing:
        std::snprintf(line, sizeof(line), text(l, LauncherText::UpdateInstalling), latest.c_str());
        break;
    default: std::snprintf(line, sizeof(line), "%s", text(l, LauncherText::UpdateFailed)); break;
    }
    wrappedText(f.small, 36, 540, 228, state == UpdateState::InstallFailed ? kWarn : kDim, line);
    const bool free = l.panel == Panel::None;
    if (state == UpdateState::Available || state == UpdateState::InstallFailed) {
        const float w = textWidth(f.bold, text(l, LauncherText::Update)) + 28;
        if (button("install", 36, 580, 36 + w, 612, f.bold, text(l, LauncherText::Update), true, free))
            updaterStartInstall();
        if (button("notNow", 44 + w, 580, 44 + w + textWidth(f.normal, text(l, LauncherText::NotNow)) + 24, 612, f.normal,
                   text(l, LauncherText::NotNow), false, free))
            l.updateDismissed = true;
    }
}

void drawLanguageRow(Launcher& l, const Fonts& f)
{
    const char* label = text(l, LauncherText::InterfaceLanguage);
    textAt(f.small, 22, 656, kDim, label);
    ImGui::SetCursorScreenPos(U(22 + textWidth(f.small, label) + 10, 650));
    ImGui::SetNextItemWidth(104 * s_scale);
    ImGui::BeginDisabled(l.panel != Panel::None);
    if (ImGui::BeginCombo("##language", languageName(l.language))) {
        for (int k = 0; k < int(LauncherLanguage::Count); ++k)
            if (ImGui::Selectable(languageName(LauncherLanguage(k)), int(l.language) == k)) {
                l.language = LauncherLanguage(k);
                saveSettings(l);
            }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    char version[64];
    // "v0.1.0", or "dev" for a development build
    std::snprintf(version, sizeof(version), updatesEnabled() ? "v%s" : "%s", launcherVersion());
    textAt(f.small, 278 - textWidth(f.small, version), 656, kDim, version);
}

// The state of a version, under its name
LauncherText versionState(const Launcher& l, const Version& v, ImU32& colour)
{
    colour = kDim;
    if (!v.playable)
        return LauncherText::StateLater;
    colour = kWarn;
    const FolderCheck& check = checkOf(l, v.id);
    if (folderOf(l, v.id).empty() || check.edition == Edition::None)
        return LauncherText::StateNoFolder;
    if (hasProblems(check) || !editionPlayable(v.id, check.edition))
        return LauncherText::StateCheck;
    colour = kOk;
    return LauncherText::StateReady;
}

void drawMain(Launcher& l, const Fonts& f, SDL_Window* window, SDL_Renderer* renderer)
{
    ImDrawList* d = draw();
    const Version& v = versionOf(l.version);
    const bool free = l.panel == Panel::None;

    // The picture and what the version is
    const float px0 = kMainLeft, py0 = 28, px1 = px0 + 266, py1 = py0 + 200;
    d->AddRectFilled(U(px0, py0), U(px1, py1), kSlot, 8 * s_scale);
    if (l.titlePicture)
        d->AddImageRounded(ImTextureID(intptr_t(l.titlePicture)), U(px0, py0), U(px1, py1), ImVec2(0, 0), ImVec2(1, 1),
                           IM_COL32_WHITE, 8 * s_scale);
    else {
        const bool later = !v.playable;
        const char* note = text(l, later                  ? LauncherText::PictureSoon
                                   : l.titlePending >= 0 ? LauncherText::PictureLoading
                                                         : LauncherText::PictureLater);
        const float tw = 226;
        const float th = f.small->CalcTextSizeA(f.small->FontSize, FLT_MAX, tw * s_scale, note).y / s_scale;
        wrappedText(f.small, px0 + 20, (py0 + py1) / 2 - th / 2, tw, kFaint, note);
    }
    d->AddRect(U(px0, py0), U(px1, py1), kLine, 8 * s_scale, 0, s_scale);
    const float ix = px1 + 24, iw = kMainRight - ix;
    const std::string heroTitle =
        std::string(l.game == GameId::Pop1 ? "Prince of Persia" : "Prince of Persia 2") + " \xC2\xB7 " + v.name;
    textAt(f.hero, ix, 32, kTitle, heroTitle.c_str());
    textAt(f.bold, ix, 72, kGold, text(l, v.year));
    wrappedText(f.normal, ix, 98, iw, kText2, text(l, v.text));

    // The versions of the game
    spacedText(f.label, kMainLeft, 248, kDim, text(l, LauncherText::VersionLabel), 2);
    float x = kMainLeft;
    for (const Version& other : kVersions) {
        if (other.game != l.game)
            continue;
        const bool chosen = other.id == l.version;
        bool hovered = false;
        if (pressArea(other.key, x, 268, x + 170, 320, free, &hovered) && !chosen) {
            l.version = other.id;
            l.versionChanged = true;
            saveSettings(l);
        }
        d->AddRectFilled(U(x, 268), U(x + 170, 320), chosen ? kSelected : hovered ? kButton : kSide, 8 * s_scale);
        d->AddRect(U(x, 268), U(x + 170, 320), chosen ? kGold : kLine, 8 * s_scale, 0, s_scale);
        textAt(f.bold, x + 14, 277, kText, other.name);
        ImU32 colour = kDim;
        const LauncherText state = versionState(l, other, colour);
        textAt(f.small, x + 14, 298, colour, text(l, state));
        x += 180;
    }

    // The folder of the player's copy, and what is in it
    spacedText(f.label, kMainLeft, 340, kDim, text(l, LauncherText::FolderLabel), 2);
    const float browseLeft = kMainRight - 118;
    d->AddRectFilled(U(kMainLeft, 360), U(browseLeft - 10, 402), kSide, 8 * s_scale);
    d->AddRect(U(kMainLeft, 360), U(browseLeft - 10, 402), kLine, 8 * s_scale, 0, s_scale);
    const bool snes = l.version == VersionId::Snes;
    const bool towns = l.version == VersionId::FmTowns;
    const bool hasFolder = v.playable && !folderOf(l).empty();
    std::string path = hasFolder ? folderOf(l) : text(l, LauncherText::FolderNone);
    const float pathRoom = browseLeft - 10 - kMainLeft - 28;
    if (textWidth(f.normal, path.c_str()) > pathRoom) {
        while (path.size() > 4 && textWidth(f.normal, ("\xE2\x80\xA6" + path).c_str()) > pathRoom)
            path.erase(0, 1);
        while (!path.empty() && (path[0] & 0xC0) == 0x80)
            path.erase(0, 1);
        path = "\xE2\x80\xA6" + path;
    }
    textAt(f.normal, kMainLeft + 14, 381 - f.normal->FontSize / s_scale / 2, hasFolder ? kText2 : kFaint, path.c_str());
    if (button("browse", browseLeft, 360, kMainRight, 402, f.bold, text(l, LauncherText::Browse), false,
               free && v.playable))
        chooseFolder(l, window, renderer);
    if (v.playable) {
        ImU32 colour = kWarn;
        bool tick = false;
        std::string line;
        char part[160];
        if (folderOf(l).empty())
            line = text(l, LauncherText::CheckNone);
        else if (snes && (l.check.edition == Edition::None || l.check.edition == Edition::Unknown))
            line = text(l, LauncherText::CheckNoRom);
        else if (towns && l.check.edition == Edition::None)
            line = text(l, LauncherText::CheckNoCd);
        else if (l.check.edition == Edition::None)
            line = text(l, LauncherText::CheckNotGame);
        else if (!hasProblems(l.check) && l.check.noCdMusic)
            line = text(l, LauncherText::CheckNoCdMusic);
        else if (!hasProblems(l.check)) {
            line = text(l, LauncherText::CheckOk);
            colour = kOk;
            tick = true;
        } else {
            if (l.check.edition == Edition::Unknown)
                line = text(l, LauncherText::CheckUnknown);
            if (!l.check.missing.empty()) {
                std::snprintf(part, sizeof(part), text(l, LauncherText::CheckMissing), int(l.check.missing.size()));
                line += (line.empty() ? "" : " \xC2\xB7 ") + std::string(part);
            }
            if (!l.check.different.empty()) {
                std::snprintf(part, sizeof(part), text(l, LauncherText::CheckDifferent), int(l.check.different.size()));
                line += (line.empty() ? "" : " \xC2\xB7 ") + std::string(part);
            }
        }
        drawCheckMark(kMainLeft, 412, colour, tick);
        textAt(f.normal, kMainLeft + 24, 413, colour, line.c_str());
    }

    // The version found, and the game's language
    spacedText(f.label, kMainLeft, 452, kDim, text(l, LauncherText::DetectedLabel), 2);
    d->AddRectFilled(U(kMainLeft, 472), U(kMainLeft + 240, 510), kSide, 8 * s_scale);
    d->AddRect(U(kMainLeft, 472), U(kMainLeft + 240, 510), kButtonLine, 8 * s_scale, 0, s_scale);
    LauncherText found = LauncherText::DetectedNone;
    if (v.playable && !folderOf(l).empty()) {
        if (l.check.edition == Edition::SnesUsa)
            found = LauncherText::DetectedSnesUsa;
        else if (l.check.edition == Edition::SnesJapan)
            found = LauncherText::DetectedSnesJapan;
        else if (l.check.edition == Edition::TownsJapan)
            found = LauncherText::DetectedTownsJapan;
        else if (l.check.edition == Edition::Pop2Dos11)
            found = LauncherText::DetectedPop2Dos11;
        else if (l.check.edition == Edition::Dos13)
            found = LauncherText::Detected13;
        else if (l.check.edition == Edition::Dos10)
            found = LauncherText::Detected10;
        else if (l.check.edition == Edition::Dos10Es)
            found = LauncherText::Detected10Es;
        else if (l.check.edition == Edition::Unknown)
            found = LauncherText::DetectedUnknown;
    }
    textAt(f.bold, kMainLeft + 14, 491 - f.bold->FontSize / s_scale / 2,
           found == LauncherText::DetectedNone ? kDim : kTitle, text(l, found));
    wrappedText(f.small, kMainLeft, 518, 250, kDim, text(l, LauncherText::DetectedNote));

    const float lx = kMainLeft + 280;
    spacedText(f.label, lx, 452, kDim, text(l, LauncherText::GameLanguageLabel), 2);
    ImGui::SetCursorScreenPos(U(lx, 472));
    ImGui::SetNextItemWidth(260 * s_scale);
    // Each version its own translations: the DOS texts' files, the Super
    // Nintendo's (for the American ROM only), the FM Towns ones, Prince of
    // Persia 2's
    const bool snesChoice = snes && l.check.edition == Edition::SnesUsa;
    const bool pop2 = l.version == VersionId::Pop2Dos;
    ImGui::BeginDisabled(!free || (snes && !snesChoice));
    ImGui::PushFont(f.normal);
    std::string& chosen = snes ? l.snesLanguage : towns ? l.townsLanguage : pop2 ? l.pop2Language : l.pop1Language;
    const std::vector<GameLanguage>& languages = snes    ? l.snesLanguages
                                                 : towns ? l.townsLanguages
                                                 : pop2  ? l.pop2Languages
                                                         : l.pop1Languages;
    // No translation: the copy's own language (the Spanish 1.0's is Spanish,
    // the Japanese ROM's Japanese)
    const LauncherText original = l.check.edition == Edition::Dos10Es                ? LauncherText::GameLanguageSpanish
                                  : l.check.edition == Edition::SnesJapan || towns ? LauncherText::GameLanguageJapanese
                                                                                   : LauncherText::GameLanguageEnglish;
    std::string shown = text(l, original);
    const std::string& current = snes && !snesChoice ? std::string("en") : chosen;
    for (const GameLanguage& language : languages) {
        if (language.code == current)
            shown = language.name;
    }
    if (ImGui::BeginCombo("##gameLanguage", shown.c_str())) {
        // (the original's code: "ja" for the Japanese CD, whose texts are also
        // translated to English; "en" for the others)
        const char* const originalCode = towns ? "ja" : "en";
        if (ImGui::Selectable(text(l, original), chosen == originalCode)) {
            chosen = originalCode;
            saveSettings(l);
        }
        for (const GameLanguage& language : languages) {
            if (ImGui::Selectable(language.name.c_str(), chosen == language.code)) {
                chosen = language.code;
                saveSettings(l);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::PopFont();
    ImGui::EndDisabled();
    wrappedText(f.small, lx, 518, kMainRight - lx, kDim, text(l, LauncherText::GameLanguageNote));

    // Bottom: updates, about, exit, and Play
    bool updates = false, about = false, exit = false;
    float bx = rowButton("updates", kMainLeft, 628, f.normal, text(l, LauncherText::Updates), updates) + 10;
    bx = rowButton("about", bx, 628, f.normal, text(l, LauncherText::About), about) + 10;
    rowButton("exit", bx, 628, f.normal, text(l, LauncherText::Exit), exit);
    if (free) {
        if (updates) {
            if (updaterState() != UpdateState::Available)
                updaterStartCheck();
            l.panel = Panel::Updates;
        }
        if (about)
            l.panel = Panel::About;
        if (exit)
            l.quit = true;
    }
    const bool needsFolder = v.playable && (folderOf(l).empty() || l.check.edition == Edition::None);
    const bool ready = canPlay(l);
    const char* label = text(l, needsFolder ? LauncherText::ChooseFolder : LauncherText::Play);
    const float playLeft = kMainRight - std::max(230.0f, textWidth(f.play, label) + 22 * 2 + 30);
    bool hovered = false;
    const bool active = ready || needsFolder;
    const bool pressed = pressArea("play", playLeft, 622, kMainRight, 678, free && active, &hovered);
    d->AddRectFilled(U(playLeft, 622), U(kMainRight, 678), active ? (hovered ? kGoldHover : kGold) : kLine,
                     10 * s_scale);
    // The label with room between its letters, in the middle
    float labelWidth = 0;
    for (const char* c = label; *c;) {
        const char* next = c + 1;
        while ((*next & 0xC0) == 0x80)
            ++next;
        labelWidth += f.play->CalcTextSizeA(f.play->FontSize, FLT_MAX, 0, c, next).x / s_scale + 2;
        c = next;
    }
    spacedText(f.play, (playLeft + kMainRight) / 2 - (labelWidth - 2) / 2, 650 - f.play->FontSize / s_scale / 2,
               active ? kOnGold : kDim, label, 2);
    if (pressed) {
        if (needsFolder)
            chooseFolder(l, window, renderer);
        else if (hasProblems(l.check))
            l.panel = Panel::Warning;
        else
            play(l);
    }
}

#if defined(__ANDROID__)
void drawImport(Launcher& l, const Fonts& f)
{
    static Uint64 failedSince = 0;
    if (s_importFailed && failedSince == 0)
        failedSince = SDL_GetTicks();
    if (s_importFailed && SDL_GetTicks() - failedSince > 5000) {
        s_importFailed = false;
        failedSince = 0;
    }
    if (!s_importing && !s_importFailed)
        return;
    const ImportProgress progress = androidImportProgress();
    if (s_importing && progress.state != ImportState::Copying)
        return;   // the picker is open
    panelBox(300, 300, 800, 400);
    char line[160];
    if (s_importFailed)
        std::snprintf(line, sizeof(line), "%s", text(l, LauncherText::ImportFailed));
    else if (progress.total > 0)
        std::snprintf(line, sizeof(line), "%s %d %%", text(l, LauncherText::Importing),
                      int(progress.copied * 100 / progress.total));
    else
        std::snprintf(line, sizeof(line), "%s", text(l, LauncherText::Importing));
    const float w = textWidth(f.bold, line);
    textAt(f.bold, 550 - w / 2, 342, kText, line);
}
#endif

void drawPanels(Launcher& l, const Fonts& f)
{
    if (l.panel == Panel::Warning) {
        panelBox(250, 230, 850, 460);
        textAt(f.hero, 280, 252, kTitle, text(l, LauncherText::WarningTitle));
        wrappedText(f.normal, 280, 296, 540, kText2, text(l, LauncherText::WarningText));
        std::string list;
        const std::vector<std::string>& names = l.check.missing.empty() ? l.check.different : l.check.missing;
        for (size_t k = 0; k < names.size() && k < 3; ++k)
            list += names[k] + "\n";
        if (names.size() > 3)
            list += "\xE2\x80\xA6";
        wrappedText(f.small, 280, 330, 540, kWarn, list.c_str());
        if (button("anyway", 470, 404, 650, 440, f.bold, text(l, LauncherText::PlayAnyway), true)) {
            l.panel = Panel::None;
            play(l);
        }
        if (button("cancel", 660, 404, 820, 440, f.normal, text(l, LauncherText::Cancel), false))
            l.panel = Panel::None;
    }
    if (l.panel == Panel::About) {
        panelBox(230, 180, 870, 450);
        drawArch(260, 206);
        textAt(f.name, 318, 210, kTitle, "Prince of Persia Collection");
        spacedText(f.emblem, 318, 240, kGold, "CLASSIC REBORN", 3);
        wrappedText(f.normal, 260, 280, 580, kText2, text(l, LauncherText::AboutText));
        if (button("close", 690, 396, 840, 432, f.normal, text(l, LauncherText::Close), false))
            l.panel = Panel::None;
    }
    if (l.panel == Panel::Updates) {
        const UpdateState state = updaterState();
        const std::string latest = updaterLatestVersion();
        char line[256] = "";
        ImU32 colour = kText2;
        if (!updatesEnabled())
            std::snprintf(line, sizeof(line), "%s", text(l, LauncherText::UpdatesDev));
        else
            switch (state) {
            case UpdateState::Idle:
            case UpdateState::Checking:
                std::snprintf(line, sizeof(line), "%s", text(l, LauncherText::UpdateChecking));
                break;
            case UpdateState::UpToDate:
                std::snprintf(line, sizeof(line), text(l, LauncherText::UpdateLatest), launcherVersion());
                colour = kOk;
                break;
            case UpdateState::CheckFailed:
                std::snprintf(line, sizeof(line), "%s", text(l, LauncherText::UpdateCheckFailed));
                colour = kWarn;
                break;
            case UpdateState::Available:
                std::snprintf(line, sizeof(line), text(l, LauncherText::UpdateNew), latest.c_str());
                break;
            case UpdateState::Installing:
                std::snprintf(line, sizeof(line), text(l, LauncherText::UpdateInstalling), latest.c_str());
                break;
            case UpdateState::Installed:
                std::snprintf(line, sizeof(line), text(l, LauncherText::UpdateDone), latest.c_str());
                colour = kOk;
                break;
            case UpdateState::InstallFailed:
                std::snprintf(line, sizeof(line), "%s", text(l, LauncherText::UpdateFailed));
                colour = kWarn;
                break;
            }
        panelBox(300, 240, 800, 440);
        textAt(f.hero, 330, 262, kTitle, text(l, LauncherText::UpdateTitle));
        wrappedText(f.normal, 330, 306, 440, colour, line);
        if (updatesEnabled() && (state == UpdateState::Available || state == UpdateState::InstallFailed)) {
            if (button("install", 470, 388, 620, 422, f.bold, text(l, LauncherText::Update), true)) {
                l.updateDismissed = false;
                updaterStartInstall();
            }
        }
        if (state == UpdateState::Installed && updatesEnabled()) {
            // The only way on: the new launcher must be opened
            const char* label = text(l, LauncherText::CloseLauncher);
            if (button("closeAll", 770 - textWidth(f.bold, label) - 36, 388, 770, 422, f.bold, label, true))
                l.quit = true;
        } else if (state != UpdateState::Installing
                   && button("closeUpdates", 630, 388, 770, 422, f.normal, text(l, LauncherText::Close), false))
            l.panel = Panel::None;
    }
}

ImFont* addFont(const char* name, float size)
{
    const LauncherAsset asset = launcherAsset(name);
    if (!asset.data)
        return nullptr;
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;  // compiled in
    // Latin with its accents, Cyrillic (Russian), dashes, «», the ellipsis
    static const ImWchar ranges[] = {0x0020, 0x00FF, 0x0400, 0x045F, 0x2013, 0x2014, 0x2026, 0x2026, 0};
    ImFont* font = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(asset.data),
                                                              int(asset.size), size, &config, ranges);
    // Cinzel has no Cyrillic: Inter's letters are merged into it for Russian
    if (font && std::strncmp(name, "Cinzel", 6) == 0) {
        const LauncherAsset inter = launcherAsset("Inter-SemiBold.ttf");
        if (inter.data) {
            ImFontConfig merge;
            merge.FontDataOwnedByAtlas = false;
            merge.MergeMode = true;
            static const ImWchar cyrillic[] = {0x0400, 0x045F, 0};
            ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(inter.data), int(inter.size),
                                                       size * 0.9f, &merge, cyrillic);
        }
    }
    return font;
}

Fonts loadFonts(float scale)
{
    Fonts f;
    f.normal = addFont("Inter-Regular.ttf", 13 * scale);  // the first: ImGui's own
    f.small = addFont("Inter-Regular.ttf", 12 * scale);
    f.label = addFont("Inter-SemiBold.ttf", 11 * scale);
    f.bold = addFont("Inter-SemiBold.ttf", 14 * scale);
    f.emblem = addFont("Cinzel-Bold.ttf", 13 * scale);
    f.game = addFont("Cinzel-Bold.ttf", 16 * scale);
    f.play = addFont("Cinzel-Bold.ttf", 18 * scale);
    f.name = addFont("Cinzel-Bold.ttf", 23 * scale);
    f.hero = addFont("Cinzel-Bold.ttf", 24 * scale);
    return f;
}

// Saves what the renderer drew to UserData/shots/<name>.bmp
bool saveShot(SDL_Renderer* renderer, const std::string& name)
{
    const std::string folder = platform::userDataFolder("shots");
    SDL_Surface* surface = folder.empty() ? nullptr : SDL_RenderReadPixels(renderer, nullptr);
    if (!surface)
        return false;
    const bool saved = SDL_SaveBMP(surface, (folder + name + ".bmp").c_str());
    SDL_DestroySurface(surface);
    return saved;
}

} // namespace

#if defined(__ANDROID__)
void setGameRunner(GameRunner runner)
{
    s_gameRunner = runner;
}

bool takePlayRequest(std::string& program, std::vector<std::string>& args)
{
    if (!s_playAsked)
        return false;
    s_playAsked = false;
    program = s_playProgram;
    args = s_playArgs;
    return true;
}
#endif

int main(int argc, char* argv[])
{
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;
    Launcher l;
    std::string testShot, testPanel, givenFolder;
    bool testRepair = false;
#if POP1_DEV_TOOLS
    // The tests' captures, for development only
    for (int k = 1; k < argc; ++k) {
        if (k + 1 < argc && std::strcmp(argv[k], "--test-shot") == 0)
            testShot = argv[k + 1];
        if (std::strcmp(argv[k], "--test-repair") == 0)
            testRepair = true;
    }
#endif
    const bool testing = !testShot.empty();
    loadSettings(l);
    // A translation of this version missing (an update by an older launcher):
    // the Languages folder is put back (below), the choices kept meanwhile
    const bool repairing = (!testing || testRepair) && l.repairedVersion != launcherVersion() && updaterFilesMissing();
    findAllLanguages(l, !repairing);
    for (int k = 1; k + 1 < argc; ++k) {
        const std::string option = argv[k], value = argv[k + 1];
        // A folder given (from Visual Studio, or a test) when none was chosen yet
        if (option == "--game-folder" && (l.dosFolder.empty() || testing))
            givenFolder = value;
        else if (testing && option == "--test-language") {
            for (int n = 0; n < int(LauncherLanguage::Count); ++n)
                if (value == languageCode(LauncherLanguage(n)))
                    l.language = LauncherLanguage(n);
        } else if (testing && option == "--test-game-language") {
            l.pop1Language = l.snesLanguage = l.townsLanguage = l.pop2Language = value;
        } else if (testing && option == "--test-game") {
            l.game = value == "pop2" ? GameId::Pop2 : GameId::Pop1;
            l.version = l.game == GameId::Pop1 ? VersionId::Dos : VersionId::Pop2Dos;
        } else if (testing && option == "--test-version") {
            for (const Version& v : kVersions)
                if (v.game == l.game && value == v.key)
                    l.version = v.id;
        } else if (testing && option == "--test-panel")
            testPanel = value;
    }
    // A test: the folder of the version it shows; otherwise the DOS one
    if (!givenFolder.empty())
        (testing ? folderOf(l) : l.dosFolder) = givenFolder;
    findGameFolder(l);
    if (testPanel == "about")
        l.panel = Panel::About;
    else if (testPanel == "updates")
        l.panel = Panel::Updates;
    else if (testPanel == "warning")
        l.panel = Panel::Warning;

#if defined(__ANDROID__)
    // The whole screen, its design as big as it fits (the back key as Esc)
    // (lying down, as the games: the screen's long side across)
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
    const float screenWidth = mode ? float(std::max(mode->w, mode->h)) : kWidth;
    const float screenHeight = mode ? float(std::min(mode->w, mode->h)) : kHeight;
    const float scale = std::min(screenWidth / kWidth, screenHeight / kHeight);
    SDL_Window* window = SDL_CreateWindow(kWindowTitle, int(screenWidth), int(screenHeight), SDL_WINDOW_FULLSCREEN);
    s_scale = scale;
#else
    const float scale = std::max(SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay()), 1.0f);
    s_scale = scale;
    SDL_Window* window =
        SDL_CreateWindow(kWindowTitle, int(kWidth * scale), int(kHeight * scale), testing ? SDL_WINDOW_HIDDEN : 0);
#endif
    platform::setWindowIcon(window);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (!renderer) {
        SDL_Quit();
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.FrameRounding = 8;
    style.PopupRounding = 8;
    style.FrameBorderSize = 1;
    style.FramePadding = ImVec2(12, 9);
    style.ItemSpacing = ImVec2(8, 6);
    style.Colors[ImGuiCol_FrameBg] = ImColor(18, 26, 48, 255);
    style.Colors[ImGuiCol_FrameBgHovered] = ImColor(29, 40, 71, 255);
    style.Colors[ImGuiCol_Button] = ImColor(18, 26, 48, 255);
    style.Colors[ImGuiCol_ButtonHovered] = ImColor(29, 40, 71, 255);
    style.Colors[ImGuiCol_Border] = ImColor(58, 71, 112, 255);
    style.Colors[ImGuiCol_PopupBg] = ImColor(18, 26, 48, 252);
    style.Colors[ImGuiCol_Header] = ImColor(36, 49, 90, 255);
    style.Colors[ImGuiCol_HeaderHovered] = ImColor(58, 71, 112, 255);
    style.Colors[ImGuiCol_HeaderActive] = ImColor(232, 184, 90, 200);
    style.Colors[ImGuiCol_Text] = ImColor(233, 228, 214, 255);
    style.ScaleAllSizes(scale);
    const Fonts fonts = loadFonts(scale);
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    checkAllFolders(l, renderer);
    if (!testing) {
        saveSettings(l);
        // What the last update left, the missing translations, then a look
        // for a newer version
        updaterCleanup();
        if (repairing)
            updaterStartRepair();
        updaterStartCheck();
    } else if (repairing) {
        updaterCleanup();
        updaterStartRepair();
    }

    int frames = 0;
    bool repairSeen = !repairing;
    while (!l.quit) {
        if (waitForGame(l, window))
            continue;
        // The repair done (or failed): the translations as they are now
        if (!repairSeen && updaterRepairState() != RepairState::Repairing) {
            repairSeen = true;
            if (updaterRepairState() == RepairState::Repaired)
                l.repairedVersion = launcherVersion();
            findAllLanguages(l, true);
            if (!testing)
                saveSettings(l);
        }
        if (l.quit)
            break;
        SDL_Event event;
        if (testing) {
            while (SDL_PollEvent(&event))
                ImGui_ImplSDL3_ProcessEvent(&event);
        } else if (SDL_WaitEventTimeout(&event, 30)) {
            do {
                ImGui_ImplSDL3_ProcessEvent(&event);
                if (event.type == SDL_EVENT_QUIT)
                    l.quit = true;
                if (event.type == SDL_EVENT_KEY_DOWN &&
                    (event.key.key == SDLK_ESCAPE || event.key.key == SDLK_AC_BACK)) {
                    const UpdateState update = updaterState();
                    if (update == UpdateState::Installing)
                        ;  // it waits for the updater
                    else if (update == UpdateState::Installed)
                        l.quit = true;  // the new launcher must be opened
                    else if (l.panel != Panel::None)
                        l.panel = Panel::None;
                    else
                        l.quit = true;
                }
            } while (SDL_PollEvent(&event));
        }
        if (l.versionChanged) {
            l.versionChanged = false;
            versionChosen(l, renderer);
        }
        takeChosenFolder(l, renderer);
#if defined(__ANDROID__)
        followImport(l, renderer);
#endif
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        s_left = std::max(0.0f, (io.DisplaySize.x - kWidth * s_scale) / 2);
        s_top = std::max(0.0f, (io.DisplaySize.y - kHeight * s_scale) / 2);
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::Begin("launcher", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                         | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse
                         | ImGuiWindowFlags_NoBackground);
        draw()->AddRectFilled(ImVec2(0, 0), io.DisplaySize, kBackground);
        // An update installed: its notice over everything, until the
        // launcher is closed (the old one must not go on)
        if (updaterState() == UpdateState::Installed && updatesEnabled())
            l.panel = Panel::Updates;
        drawSide(l, fonts);
        drawUpdateBox(l, fonts);
        drawLanguageRow(l, fonts);
        drawMain(l, fonts, window, renderer);
        drawPanels(l, fonts);
#if defined(__ANDROID__)
        drawImport(l, fonts);
#endif
        ImGui::End();
        ImGui::PopStyleVar();
        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 13, 18, 34, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        // A test: the third frame (ImGui lays some things out in the first ones)
        if (testing && repairSeen && ++frames == 3) {
            saveShot(renderer, testShot);
            l.quit = true;
        }
        SDL_RenderPresent(renderer);
        if (l.titlePending >= 0)
            makePendingPicture(l, renderer);
    }
    if (!testing)
        saveSettings(l);
    updaterShutdown();
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    for (SDL_Texture* picture : l.titlePictures)
        if (picture)
            SDL_DestroyTexture(picture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
