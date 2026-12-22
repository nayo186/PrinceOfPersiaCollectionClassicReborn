// The player's FM Towns CD (see gameCd.h)

#include "core/pop1towns/gameCd.h"

#include "util/crc32.h"

namespace pop1towns {

namespace {
// MAIN.COM of the Japanese CD (51,512 bytes)
constexpr uint32_t kMainCrc = 0xF353FEC8u;
} // namespace

bool GameCd::open(const std::string& folder, std::string& error)
{
    const std::vector<std::string> sheets = util::findCdSheets(folder);
    if (sheets.empty()) {
        error = "No image of the FM Towns CD (a .cue or .ccd file with its .img) in " + folder;
        return false;
    }
    std::string reason;
    for (const std::string& sheet : sheets) {
        if (!image_.open(sheet, reason))
            continue;
        if (!image_.readFile("MAIN.COM", main_) || util::crc32(main_.data(), main_.size()) != kMainCrc) {
            reason = sheet + " is not the CD of Prince of Persia for the FM Towns (Japan)";
            continue;
        }
        std::vector<uint8_t> disk;
        if (!image_.readFile("PRI1.DAT", disk) || !disk_.load(std::move(disk))) {
            reason = sheet + ": its game disk (PRI1.DAT) is missing or damaged";
            continue;
        }
        return true;
    }
    error = reason;
    return false;
}

bool GameCd::cdFile(const std::string& name, std::vector<uint8_t>& data) const
{
    return image_.readFile(name, data);
}

bool GameCd::diskFile(const std::string& name, std::vector<uint8_t>& data) const
{
    return disk_.readFile(name, data);
}

} // namespace pop1towns
