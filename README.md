# Prince of Persia Collection: Classic Reborn

Play the classic **Prince of Persia** games on modern computers, from your own
copy of the games, with careful fixes and options (high
resolutions, controllers, a launcher, improved graphics, languages, modding).

Classic Reborn is a **new engine written from scratch in C++17**: nothing of
the original executables is used or copied; the engine reads the games' own
files and does what the originals do with them. It is part of the
*Classic Reborn* family, with
[Alone in the Dark: Classic Reborn](https://github.com/nayo186/AloneInTheDarkClassicReborn)
and
[Alone in the Dark: The New Nightmare – Classic Reborn](https://github.com/nayo186/TheNewNightmareClassicReborn).

> **The game data is not included.** You need your own copy of the games.
> Nothing of the original games is in this repository, and the engine never
> writes into the game's folder.

## The collection

| Game | Version | State |
|---|---|---|
| *Prince of Persia* (1989) | DOS 1.3 and 1.0, English; DOS 1.0, Spanish | **Playable from start to end**: the whole game, the title sequence, cutscenes and ending, guards and sword fights, the original's keys, saving; translated into Spanish, Portuguese, French, German and Russian |
| *Prince of Persia* (1992) | Super Nintendo (USA and Japan) | **Playable from start to end**: the whole game, its story, bosses, passwords, best times and ending, with the console's own sound chip; in Spanish, Portuguese, French, German and Russian (American ROM) |
| *Prince of Persia* (1992) | FM Towns (Japanese CD) | **Playable from start to end**: the whole game, its scenes, CD music and FM songs, menus, saved games and replays on a user disk; translated into English, Spanish, Portuguese, French, German and Russian |
| *Prince of Persia 2: The Shadow and the Flame* (1993) | DOS 1.1, English | **Playable from start to end**: from your copy (the game's folder or the image of its CD), the whole game, its presentation, scenes and ending with their music and voices, every area's traps and guards, sword fights, a menu with sound, video and controls; translated into Spanish, Portuguese, French, German and Russian |

These are the versions the collection will have: no other version of
*Prince of Persia* is planned for now, and *Prince of Persia 2* comes in
its DOS version.

Each game and each version has its own engine code; what they share (window,
sound, controllers, launcher, languages, updates) is written once.

## What it has

- **A launcher**: choose the game, its version and the folder of your copy,
  which is checked file by file (it tells which version you have); in
  English, Spanish, French, Portuguese, German and Russian.
- **Controllers** and a **controls page** in every version: change each key
  and each controller button, with a picture of the controller; the mouse
  pointer hides while you play with one.
- **Smooth motion** (optional): up to 120 frames per second, the characters
  moving between their steps, in every version.
- **Full screen**, **picture filters** (soft in every version; Scale4x and
  xBRZ in both DOS games and Super Nintendo) and an optional **CRT filter**
  (all but FM Towns), the picture always in 4:3; optional **exact pixels** in
  *Prince of Persia* (DOS and Super Nintendo): every pixel of the game the
  same size.
- **Back to the launcher** from the menus of every version.
- **Every graphics mode** of the original: VGA, EGA, CGA, Tandy and Hercules,
  chosen in the game's menu (Esc).
- **Every sound card** of the original: AdLib and Sound Blaster (with an
  emulated FM chip), MT-32, Tandy, Game Blaster and the PC speaker; in
  *Prince of Persia 2*, the Sound Blaster Pro, General MIDI and the PC
  speaker, changed while you play.
- **Translations** of the DOS version into Spanish, French, Portuguese,
  German and Russian, of the Super Nintendo version into the same five, of
  the FM Towns version into English, Spanish, Portuguese, French, German
  and Russian, and of *Prince of Persia 2* into Spanish, Portuguese, French,
  German and Russian, the story's pages included, written with letters drawn
  in the style of each game (in *Prince of Persia 2*, also in English as an
  option).

## Download

**Windows** (10/11, 64-bit): download
`PrinceOfPersiaCollectionClassicReborn-<version>-windows-x64.zip` from the
[latest release](https://github.com/nayo186/PrinceOfPersiaCollectionClassicReborn/releases/latest).

1. Unpack it anywhere: nothing is installed.
2. Copy your *Prince of Persia* (DOS) into `Game\Prince of Persia\MS-DOS`,
   and your *Prince of Persia 2* (DOS: its files, or the image of its CD,
   `.cue`, `.ccd` or `.iso`) into `Game\Prince of Persia 2\MS-DOS`; or choose
   each game's folder in the launcher with **Browse...**. The launcher finds
   the games in those folders by itself the first time it starts.
3. Start **`Launcher.exe`** and press **Play**.

**Linux** (x64; any distribution from Ubuntu 24.04's time on): download
`PrinceOfPersiaCollectionClassicReborn-<version>-linux-x64.tar.gz`, unpack
it (`tar -xzf ...`), put your game in the same `Game` folders and start
**`./Launcher`**. The file names of the game may be in capitals or not. On
Linux there is no system MIDI synthesizer, so General MIDI is not offered
(AdLib/Sound Blaster plays the same songs).

Your copy of the Super Nintendo ROM (`.sfc` or `.smc`) goes into
`Game/Prince of Persia/Super Nintendo`, and the image of the FM Towns CD
into `Game/Prince of Persia/FM Towns`: a `.cue` with its `.bin` (one file, or
one for each track; `.wav` audio tracks too), a `.ccd` with its `.img`, or an
`.iso` (that one has no CD music: the game plays without it).

**macOS** (11 or newer, Apple Silicon or Intel; experimental): download
`PrinceOfPersiaCollectionClassicReborn-<version>-macos.tar.gz`, unpack it
(double-click it) and put your games in the same `Game` folders. **The first
time**, macOS stops the programs, because they are not signed with a paid
Apple developer account: open **Terminal**, type
`xattr -dr com.apple.quarantine ` (with a space at the end), drag the
unpacked folder onto the Terminal window and press Return (only once). Then
start **`Launcher`**.

**Android** (7 or newer, 64-bit phones and tablets; experimental): download
`PrinceOfPersiaCollectionClassicReborn-<version>-android.apk` on the phone
and open it to install it (Android asks to allow installing apps from your
browser or file manager).

1. Copy the folder of your game (as for the PC: the DOS files, the ROM, or
   the image of the CD) anywhere on the phone, with a cable or a memory card.
2. Open the app, choose the game and its version and press **Browse...**:
   choose that folder, and the app copies it into its own (only once).
3. Press **Play**. The controls on the screen are those of a controller (the
   D-pad on the left, A B X Y on the right, LB, RB, Back and Start at the
   top), with the buttons each game gives them in its controls menu; a
   controller connected to the phone hides them. The back key is Esc.

What the app writes (settings, saves, `play.log`) is in
`Android/data/com.classicreborn.princeofpersia/files/UserData`.

The launcher offers each new version when it opens; your settings and saves
are kept. If a translation of its version is missing (an update made by a
launcher older than 0.0.5 left them out), it puts them back by itself.

## Building

**Windows** (Visual Studio 2026 Community, with its CMake):

```
cmake -G "Visual Studio 18 2026" -A x64 -S . -B build\vs2026
```

Then open `build\vs2026\PrinceOfPersia.slnx` (or `.sln`) in Visual Studio and
build. The programs are in `build\vs2026\src\<Config>\`: `Launcher.exe`
(choose the game, its version and the folder of your copy, then Play),
`PrinceOfPersia.exe`, the DOS version, with the `Languages` folder of the
translations, `PrinceOfPersiaSNES.exe`, the Super Nintendo version, and
`PrinceOfPersiaFMTowns.exe`, the FM Towns version, and `PrinceOfPersia2.exe`, *Prince of Persia 2*. SDL3 and Dear ImGui are in `ThirdParty/`: nothing else to
download.

**Linux** (GCC or Clang, CMake and Ninja, and SDL3's usual development
packages: X11, Wayland, ALSA, PulseAudio, PipeWire, udev...; see
`.github/workflows/release.yml` for the list on Ubuntu):

```
cmake -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -S . -B build/linux
ninja -C build/linux
```

The programs are in `build/linux/src/`: `Launcher`, `PrinceOfPersia`,
`PrinceOfPersiaSNES`, `PrinceOfPersiaFMTowns` and `PrinceOfPersia2`.

**macOS** (Xcode or its Command Line Tools, CMake, Ninja and Python 3):
`python3 tools/makeRelease.py <version>` builds the programs for both kinds
of Mac (macOS 11 or newer) and makes the package in `release/`. On GitHub,
`.github/workflows/macos-check.yml` builds and checks the Mac version on a
Mac without the games.

**Android** (Android's SDK with platform 35 and CMake 3.22.1, NDK r27c,
JDK 17):

```
cd android
gradlew assembleDebug
```

The launcher and the four games are one library (`libmain.so`, entry in
`src/android/`) in one app: the launcher runs first and Play goes on into
the game. `python tools/makeRelease.py <version> --android` builds the signed
`.apk` for players (the key is given with the environment variables
`CLASSIC_REBORN_KEYSTORE`, `CLASSIC_REBORN_KEYSTORE_PASSWORD`,
`CLASSIC_REBORN_KEY_ALIAS` and `CLASSIC_REBORN_KEY_PASSWORD`).

**Translations.** The original exists only in English. Each language is a
text file of ours in `languages/` (`pop1dos-<code>.txt`; the FM Towns
version's, `pop1towns-<code>.txt`, translate its Japanese texts): the texts of the
bottom line and the menu are written with the game's font (accents and the
ß drawn in its style), and the story's pages and the title's signs with the
letters of our own drawn in the style of the original pages. There are
Spanish, French, Portuguese, German and Russian (its letters drawn in the style of
the game's font and of the pages).

The Super Nintendo version's American ROM can be played in Spanish,
Portuguese, French, German and Russian (`languages/pop1snes-*.txt`): the
story, the menus, the signs and the ending are written with the ROM's own
font, the letters it lacks (accents, ñ, ç, ß, Cyrillic) made from its
letters and drawn in its style, capitals at full size. An option (on by
default) puts a black outline around the letters over the scenes. The ROM
file is never changed.

To start it from Visual Studio (F5) with your copy of the game, give its
folder once when generating the project:

```
cmake -S . -B build\vs2026 -DPOP1_GAME_FOLDER=C:/Games/PrinceOfPersia
```

Or start the program with `--game-folder <folder>`. As in the original, a
key during the title sequence starts level 1; the prince moves with the
arrows or the keypad (Home and Page Up jump, Shift for careful steps and to
hang on), Ctrl+A starts the level again and Shift+L goes to the next one
(levels 1-3). The word `improved` turns on the cheat keys (`h` `j` `u` `n`
look at the neighbouring rooms, Shift+L on any level); `improved 5` starts
at level 5. `--level <0-15>` starts at a given level. What happens while
playing is written to `UserData\play.log`.

**Developers' and players' builds.** A normal build has the development
tools: the tests below and `--level`, `--room` and `--start` to begin
anywhere. The players' build leaves them out (the original's `improved`
stays):

```
cmake -S . -B build\player -DPOP1_DEV_TOOLS=OFF
```

`python tools/makeRelease.py <version>` makes the players' package,
`release\PrinceOfPersiaCollectionClassicReborn-<version>-windows-x64.zip`
(the programs, the translations, the licences; no file of the games). Its
`Game` folders (`Game\Prince of Persia\MS-DOS`, `...\Super Nintendo`,
`...\FM Towns`, `Game\Prince of Persia 2\MS-DOS`) may hold the games: the
launcher finds them there by itself the first time. When a
release is published on GitHub, the same package is built and attached to it
(`.github/workflows/release.yml`), with those of Linux, macOS and Android. On
Linux the same command makes
`PrinceOfPersiaCollectionClassicReborn-<version>-linux-x64.tar.gz` (the C++
runtime inside the programs, as on Windows), and on a Mac `-macos.tar.gz`.

For tests, `--test-shot <name>` plays with the window hidden and saves the
screen to `UserData\shots\<name>.bmp`: first the keys of `--test-keys`,
then the steps of `--test-steps` (e.g. `"300 60R 20RU"`: wait 300 ticks,
hold Right for 60, then Right and Up for 20), with a capture every n ticks
if `--test-shots <n>` is given.

The engine contains no data of the games: it reads the graphics and the
levels from the player's own copy, and also the small tables the original
executable keeps (which image each kind of tile uses, and where), straight
from the player's `PRINCE.EXE`.

## How the code is organized

The program is built in **layers**. Each layer only uses the layers below
it, never the ones above: that way every part can be understood, tested and
changed on its own. When a lower layer has to tell an upper one about
something, it calls a hook (a function the upper layer registers).

Each version is **a program of its own**, since their engines share nothing
of their own: `PrinceOfPersia.exe` (DOS) is built from `core/pop1dos` and
`app/pop1dos`, `PrinceOfPersiaSNES.exe` (Super Nintendo) from `core/pop1snes`
and `app/pop1snes`, `PrinceOfPersiaFMTowns.exe` (FM Towns) from
`core/pop1towns` and `app/pop1towns`, `PrinceOfPersia2.exe` (*Prince of Persia 2*, DOS) from
`core/pop2dos` and `app/pop2dos`; all on the common library `PopCommon`
(`util` and `platform`). A change in one version never touches the others.

```
app/        the programs as the player sees them: start-up, menus, options
  ↓            app/pop1dos/   PrinceOfPersia.exe     app/pop1snes/  PrinceOfPersiaSNES.exe
               app/pop1towns/ PrinceOfPersiaFMTowns.exe
               app/pop2dos/   PrinceOfPersia2.exe
core/       the games: their file formats and their logic
  ↓            core/pop1dos/  Prince of Persia, DOS 1.3 and 1.0
               core/pop1snes/ Prince of Persia, Super Nintendo
               core/pop1towns/ Prince of Persia, FM Towns
               core/pop2dos/  Prince of Persia 2, DOS 1.1
platform/   window, drawing, sound, keyboard, controllers, UserData
  ↓
util/       general support, nothing of the games

launcher/   Launcher.exe: the games, their versions, the game's folder, the game's
            language, updates
```

Folder map:

| Path | Contents |
|---|---|
| `src/` | The source code, one folder per layer; each has a `README.md` saying what goes in it. |
| `ThirdParty/SDL/` | SDL 3.2 (zlib license), built with the project. |
| `ThirdParty/NukedOPL3/` | Nuked OPL3 1.8 (LGPL 2.1 or later): the FM chip of the AdLib and Sound Blaster, for the music. |
| `ThirdParty/NukedOPN2/` | Nuked OPN2 1.0.9 (LGPL 2.1 or later): the FM chip of the FM Towns (YM3438), for its music and sound effects. |
| `ThirdParty/imgui/` | Dear ImGui 1.91.9b (MIT): the launcher's screen. |
| `ThirdParty/xBRZ/` | xBRZ 1.8 (GPL 3) by Zenju: the picture filter that redraws the pixels' curves and slopes smooth. |
| `languages/` | The translations, a text file per game and language, and the Super Nintendo's Spanish patch (copied next to the programs). |
| `docs/` | Notes of the study of the original games (in Spanish): file formats, the executable's functions, fixed bugs, lessons. |
| `tools/` | Python tools to read and export the games' files, and to make the data of our own pictures. |
| `assets/` | Our own source pictures (the pad of the controls' menu), turned into code by `tools/`. |

Rules the code follows:

- **The original first**: everything is done as the original executable does
  it, studied in Ghidra; the original names are kept when they are known.
  Our own improvements come after, as options.
- One file, one subject, with a name that says what it does. Every public
  function has a `//` comment in its header.
- Everything the program writes (options, saves, logs) goes to the
  `UserData` folder next to the executable; never into the game's folder.
- The engine never connects to the internet (only the launcher, for updates).

## Thanks

- [SDL](https://www.libsdl.org/) (zlib license).
- [Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3) by Nuke.YKT (LGPL 2.1
  or later), the emulation of the FM chip that plays the music.
- [Nuked OPN2](https://github.com/nukeykt/Nuked-OPN2) by Nuke.YKT (LGPL 2.1
  or later), the emulation of the FM Towns' FM chip (its music and effects).
- [Dear ImGui](https://github.com/ocornut/imgui) (MIT), the launcher's screen.
- [xBRZ](https://sourceforge.net/projects/xbrz/) by Zenju (GPL 3), the xBRZ
  picture filter; and Scale2x by Andrea Mazzoleni (AdvanceMAME), the
  algorithm of the Scale4x filter.
- The [Inter](https://rsms.me/inter/) and
  [Cinzel](https://github.com/NDISCOVER/Cinzel) fonts of the launcher (SIL
  Open Font License).
- The [Shinonome](http://openlab.ring.gr.jp/efont/shinonome/) font by
  Yasuyuki Furukawa and the /efont/ project (public domain), the Japanese
  letters of the FM Towns version.
- The [PT Serif](https://www.paratype.com/fonts/pt/pt-serif) font by
  ParaType and the [Kurale](https://github.com/etunni/kurale) font by The
  Kurale Project Authors (SIL Open Font License), from which the FM Towns
  version's own letters of the signs and of the end's headings are made
  for the translations.
- [SDLPoP](https://github.com/NagyD/SDLPoP), used as a reference to check
  names, formats and behaviours.
- Jordan Mechner, for publishing the source code of the Apple II version.
- Everyone who tests the games and reports problems.

*Prince of Persia* is a trademark of its owners. This project is not
affiliated with them.

## License

GNU General Public License v3: see [LICENSE](LICENSE). Anyone may use,
study, improve and share this code, as long as what they share stays under
the same license. The libraries in `ThirdParty` keep their own licenses.
