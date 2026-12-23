// The FM Towns version's CD (see knownFilesTowns.h)

#include "knownFilesTowns.h"

#include "util/cdImage.h"
#include "util/crc32.h"

#include <cstdint>
#include <vector>

namespace {
struct KnownFile {
    const char* name;
    uint32_t size;
    uint32_t crc;
};

// MAIN.COM tells the CD; the others are the files the engine reads
constexpr KnownFile kMain = {"MAIN.COM", 51512, 0xF353FEC8u};
constexpr KnownFile kFiles[] = {
    {"PRI1.DAT", 1261568, 0xD47E19E5u},
    {"RHLOGO.DAT", 2377, 0x0F0F88C8u},
};
} // namespace

FolderCheck checkTownsFolder(const std::string& folder)
{
    FolderCheck check;
    for (const std::string& sheet : util::findCdSheets(folder)) {
        util::CdImage image;
        std::string error;
        std::vector<uint8_t> data;
        if (!image.open(sheet, error) || !image.readFile(kMain.name, data))
            continue;
        if (data.size() != kMain.size || util::crc32(data.data(), data.size()) != kMain.crc) {
            check.edition = Edition::Unknown;
            continue;
        }
        check = FolderCheck();
        check.edition = Edition::TownsJapan;
        check.noCdMusic = !image.hasAudio();
        for (const KnownFile& file : kFiles) {
            if (!image.readFile(file.name, data))
                check.missing.push_back(file.name);
            else if (data.size() != file.size || util::crc32(data.data(), data.size()) != file.crc)
                check.different.push_back(file.name);
        }
        return check;
    }
    return check;
}
