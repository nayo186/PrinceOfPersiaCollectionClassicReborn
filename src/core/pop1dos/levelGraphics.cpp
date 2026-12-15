#include "core/pop1dos/levelGraphics.h"

#include "core/pop1dos/datFile.h"

namespace pop1dos {

namespace {
// Data segment of PRINCE.EXE
constexpr uint16_t kTblLevelType = 0x256;       // 16 bytes: 0 dungeon, 1 palace
constexpr uint16_t kOptGrafUsed = 0x186;        // 8 groups x 16 levels: load the group?
constexpr uint16_t kOptGrafFirst = 0x3DE;       // 8 bytes: first image of each group
constexpr uint16_t kOptGrafLast = 0x3E6;        // 8 bytes: last image of each group
constexpr uint16_t kTblGuardType = 0x392;       // 16 words: the level's guard (-1 none)
constexpr uint16_t kGuardDatNames = 0x378;      // 5 words: DS offsets of the guards' file names
constexpr uint16_t kTblLevelColor = 0x3B2;      // 16 words: the scenery's colours (0 as they are)
constexpr uint16_t kGuardPalettes = 10;         // PRINCE.DAT resource
constexpr uint16_t kLevelPalettes = 20;         // PRINCE.DAT resource
constexpr int kSetGuard = 5;

constexpr int kSetSword = 0;
constexpr int kSetFlames = 1;
constexpr int kSetKid = 2;
constexpr int kSetEnvironment = 6;
constexpr int kSetEnvironmentWall = 7;

std::string withSeparator(const std::string& folder)
{
    if (!folder.empty() && folder.back() != '/' && folder.back() != '\\')
        return folder + '/';
    return folder;
}
} // namespace

bool loadLevelGraphics(const std::string& gameFolder, const PrinceExe& exe, int number,
                       LevelGraphics& graphics, std::string& error)
{
    const std::string folder = withSeparator(gameFolder);
    graphics = LevelGraphics();
    graphics.levelType = exe.byte(uint16_t(kTblLevelType + number));

    // Set 1: PRINCE.DAT from 150, palette row 3 (as the common graphics are loaded at 1000:0381)
    DatFile prince;
    if (!prince.open(folder + "PRINCE.DAT")) {
        error = prince.error();
        return false;
    }
    if (!loadImageSet(prince, 150, 0x8, graphics.sets[kSetFlames], error))
        return false;
    // Set 0: the swords in the hands, PRINCE.DAT from 700, palette row 2
    // (loaded just before, at 1000:036a)
    if (!loadImageSet(prince, 700, 0x4, graphics.sets[kSetSword], error))
        return false;

    // Set 2: the prince, KID.DAT from 400, palette row 7 (1000:1efa:
    // load_chtab_slot(2, 400, "kid.dat", 0x80))
    DatFile kid;
    if (!kid.open(folder + "KID.DAT")) {
        error = kid.error();
        return false;
    }
    if (!loadImageSet(kid, 400, 0x80, graphics.sets[kSetKid], error))
        return false;

    // The scenery: the mode's letter ("V" VGA, "E" EGA, "C" CGA) + DUNGEON or PALACE
    DatFile environment;
    const std::string name = std::string(sceneryLetter()) + (graphics.levelType ? "PALACE" : "DUNGEON") + ".DAT";
    if (!environment.open(folder + name)) {
        error = environment.error();
        return false;
    }
    if (!loadImageSet(environment, 200, 0x20, graphics.sets[kSetEnvironment], error))
        return false;
    // load_more_opt_graf (1000:15bf)
    for (int group = 0; group < 8; ++group) {
        if (exe.byte(uint16_t(kOptGrafUsed + group * 16 + number)) == 0)
            continue;
        if (!loadOptionalImages(environment, exe.byte(uint16_t(kOptGrafFirst + group)),
                                exe.byte(uint16_t(kOptGrafLast + group)), graphics.sets[kSetEnvironment], error))
            return false;
    }
    if (!loadImageSet(environment, 360, 0x40, graphics.sets[kSetEnvironmentWall], error))
        return false;

    // The level's guard (1000:0e9b): set 5, palette row 8; a plain guard's
    // colours come from GUARD2.DAT in the dungeon and GUARD1.DAT in the palace
    graphics.guardType = exe.signedWord(uint16_t(kTblGuardType + number * 2));
    if (graphics.guardType >= 0 && graphics.guardType <= 4) {
        const std::string guardName =
            exe.nativeCString(exe.word(uint16_t(kGuardDatNames + graphics.guardType * 2)));
        DatFile guard;
        if (!guard.open(folder + guardName)) {
            error = guard.error();
            return false;
        }
        if (graphics.guardType == 0) {
            DatFile colours;
            const std::string coloursName = graphics.levelType ? "GUARD1.DAT" : "GUARD2.DAT";
            if (!colours.open(folder + coloursName)) {
                error = colours.error();
                return false;
            }
            if (!loadImageSet(colours, guard, 750, 0x100, graphics.sets[kSetGuard], error))
                return false;
        } else if (!loadImageSet(guard, 750, 0x100, graphics.sets[kSetGuard], error)) {
            return false;
        }
    }

    // The colours of the guards (any colour but the first) and of the levels
    // with other colours (1000:0f2c): rows 5 and 6 from PRINCE.DAT resource 20
    prince.resource(kGuardPalettes, graphics.guardPalettes);
    const int levelColor = exe.word(uint16_t(kTblLevelColor + number * 2));
    std::vector<uint8_t> levelPalettes;
    if (levelColor != 0 && prince.resource(kLevelPalettes, levelPalettes)) {
        auto setRow = [&](ImageSet& set, int index) {
            const size_t at = size_t(index - 1) * 48;
            if (index >= 1 && at + 48 <= levelPalettes.size()) {
                for (size_t i = 0; i < 48; ++i)
                    set.colors[i] = levelPalettes[at + i] & 0x3F;
            }
        };
        setRow(graphics.sets[kSetEnvironment], levelColor);
        setRow(graphics.sets[kSetEnvironmentWall], levelColor + graphics.levelType);
    }
    return true;
}

bool loadCutsceneGraphics(const std::string& gameFolder, bool princessInCutscenes, LevelGraphics& graphics,
                          std::string& error)
{
    const std::string folder = withSeparator(gameFolder);
    graphics = LevelGraphics();
    DatFile prince;
    DatFile kid;
    DatFile pv;
    if (!prince.open(folder + "PRINCE.DAT")) {
        error = prince.error();
        return false;
    }
    if (!kid.open(folder + "KID.DAT")) {
        error = kid.error();
        return false;
    }
    if (!pv.open(folder + "PV.DAT")) {
        error = pv.error();
        return false;
    }
    return loadImageSet(prince, 150, 0x8, graphics.sets[kSetFlames], error) &&
           loadImageSet(kid, 400, 0x80, graphics.sets[kSetKid], error) &&
           loadImageSet(pv, 800, 0x200, graphics.sets[3], error) &&
           loadImageSet(pv, uint16_t(princessInCutscenes ? 900 : 850), 0x400, graphics.sets[4], error) &&
           loadImageSet(pv, 950, 0x2000, graphics.sets[8], error) &&
           loadImageSet(pv, 980, 0x4000, graphics.sets[9], error);
}

void setLevelPalette(const LevelGraphics& graphics, platform::IndexedFrame& frame)
{
    for (const ImageSet& set : graphics.sets) {
        if (!set.images.empty())
            setPaletteRow(set, frame);
    }
}

} // namespace pop1dos
