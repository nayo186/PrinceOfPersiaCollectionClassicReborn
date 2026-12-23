// The player's copy of Prince of Persia 2 (see gameFiles.h)

#include "core/pop2dos/gameFiles.h"

#include "util/crc32.h"
#include "util/fileData.h"

namespace pop2dos {

namespace {
// Where the game can be inside a CD image
const char* const kImageFolders[] = {"", "PRINCE2/", "PRINCE/PRINCE2/"};
} // namespace

bool GameFiles::open(const std::string& folder, std::string& error)
{
    folder_.clear();
    inImage_ = false;
    std::vector<uint8_t> program;
    std::string base = folder;
    if (!base.empty() && base.back() != '/' && base.back() != '\\')
        base += '/';
    // The folder as installed
    if (util::readWholeFile(base + "PRINCE.EXE", program)) {
        folder_ = base;
        place_ = folder;
    } else {
        // An image of the CD
        for (const std::string& sheet : util::findCdSheets(folder)) {
            std::string reason;
            if (!image_.open(sheet, reason))
                continue;
            for (const char* inside : kImageFolders) {
                if (image_.readFile(std::string(inside) + "PRINCE.EXE", program)) {
                    inImage_ = true;
                    imageFolder_ = inside;
                    place_ = sheet + (*inside ? std::string(" (") + inside + ")" : std::string());
                    break;
                }
            }
            if (inImage_)
                break;
        }
        if (!inImage_) {
            error = "Prince of Persia 2 (PRINCE.EXE, or an image of its CD) is not in " + folder;
            return false;
        }
    }
    programCrc_ = util::crc32(program.data(), program.size());
    return true;
}

bool GameFiles::read(const std::string& name, std::vector<uint8_t>& data) const
{
    if (inImage_)
        return image_.readFile(imageFolder_ + name, data);
    return util::readWholeFile(folder_ + name, data);
}

} // namespace pop2dos
