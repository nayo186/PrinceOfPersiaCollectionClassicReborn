// Android: the app is one program (libmain.so, which SDL's Java side starts),
// so the launcher and the four games are parts of it, each with its main
// renamed (#define main in their main.cpp). This is its entry:
// - the translations of the app's package (assets/Languages) go to the
//   app's folder, where the games look for them (Languages, next to the
//   programs on a computer);
// - the launcher runs; PLAY ends it with the game asked for, which runs
//   next; if the game asks to go back (launcherLink.h), the launcher again,
//   else the app ends. Each one opens SDL and closes it all again.

#include "launcher/launcherMain.h"
#include "platform/launcherLink.h"
#include "platform/userData.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <sstream>
#include <string>
#include <vector>

#ifndef POP_LANGUAGE_FILES
#define POP_LANGUAGE_FILES ""
#endif

int pop1dosMain(int argc, char* argv[]);
int pop1snesMain(int argc, char* argv[]);
int pop1townsMain(int argc, char* argv[]);
int pop2dosMain(int argc, char* argv[]);

namespace {

// Each translation file of the package into <app folder>/Languages
void copyLanguages()
{
    const std::string folder = platform::programFolder() + "Languages/";
    if (platform::programFolder().empty() || !SDL_CreateDirectory(folder.c_str()))
        return;
    std::stringstream names(POP_LANGUAGE_FILES);
    std::string name;
    while (std::getline(names, name, ',')) {
        if (name.empty())
            continue;
        size_t size = 0;
        void* data = SDL_LoadFile(("Languages/" + name).c_str(), &size);   // from the package's assets
        if (!data)
            continue;
        SDL_SaveFile((folder + name).c_str(), data, size);
        SDL_free(data);
    }
}

// A game's program by its name (as the launcher gives it), with its
// arguments; -1 if there is none of that name
int runGame(const std::string& program, const std::vector<std::string>& args)
{
    int (*entry)(int, char**) = program == "PrinceOfPersia"          ? pop1dosMain
                                : program == "PrinceOfPersiaSNES"    ? pop1snesMain
                                : program == "PrinceOfPersiaFMTowns" ? pop1townsMain
                                : program == "PrinceOfPersia2"       ? pop2dosMain
                                                                     : nullptr;
    if (!entry)
        return -1;
    std::vector<std::string> words;
    words.push_back(program);
    words.insert(words.end(), args.begin(), args.end());
    std::vector<char*> argv;
    for (std::string& word : words)
        argv.push_back(word.data());
    argv.push_back(nullptr);
    SDL_Log("Starting %s", program.c_str());
    return entry(int(words.size()), argv.data());
}

} // namespace

int main(int argc, char* argv[])
{
    copyLanguages();
    setGameRunner(runGame);
    for (;;) {
        const int code = launcherMain(argc, argv);
        std::string program;
        std::vector<std::string> args;
        if (!takePlayRequest(program, args))
            return code;
        if (runGame(program, args) != platform::kBackToLauncherCode)
            return 0;
    }
}
