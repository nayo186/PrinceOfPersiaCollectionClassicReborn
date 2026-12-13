#include "core/pop1dos/levelView.h"

#include "core/pop1dos/datFile.h"

namespace pop1dos {

bool LevelView::load(const std::string& gameFolder, int number, std::string& error)
{
    std::string folder = gameFolder;
    if (!folder.empty() && folder.back() != '/' && folder.back() != '\\')
        folder += '/';
    number_ = -1;
    if (!exe_.open(folder + "PRINCE.EXE")) {
        error = exe_.error();
        return false;
    }
    DatFile levels;
    if (!levels.open(folder + "LEVELS.DAT")) {
        error = levels.error();
        return false;
    }
    if (!loadLevel(levels, number, level_, error))
        return false;
    if (!loadLevelGraphics(folder, exe_, number, graphics_, error))
        return false;
    number_ = number;
    return true;
}

bool LevelView::reloadGraphics(const std::string& gameFolder, std::string& error)
{
    if (number_ < 0)
        return true;
    std::string folder = gameFolder;
    if (!folder.empty() && folder.back() != '/' && folder.back() != '\\')
        folder += '/';
    return loadLevelGraphics(folder, exe_, number_, graphics_, error);
}

} // namespace pop1dos
