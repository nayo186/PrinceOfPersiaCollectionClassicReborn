// Prince of Persia 2 for DOS (see knownFilesPop2.h)

#include "knownFilesPop2.h"

#include "util/cdImage.h"
#include "util/crc32.h"

#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <vector>

namespace {
struct KnownFile {
    const char* name;
    uint32_t size;
    uint32_t crc;
};

// PRINCE.EXE tells the version; the others are the files the game reads
// (CONFIG.DAT and SETUP.DAT, the setup's choices, change with each install)
constexpr KnownFile kProgram11 = {"PRINCE.EXE", 259583, 0x57C3E52Fu};
constexpr KnownFile kFiles11[] = {
    {"BIRD.DAT", 32151, 0x522FDEB9u},     {"CAVERNS.DAT", 183189, 0x7F83E068u},
    {"DESERT.DAT", 104211, 0x7CAF469Du},  {"DIGISND.DAT", 669947, 0x5782AFB9u},
    {"FINAL.DAT", 401268, 0xB56228BAu},   {"FLAME.DAT", 3126, 0x3274FA64u},
    {"GUARD.DAT", 27299, 0x06F706A1u},    {"HEAD.DAT", 20084, 0xC04F2A86u},
    {"IBMSND.DAT", 33142, 0x1DBFDFC2u},   {"JINNEE.DAT", 3568, 0xB3B7C294u},
    {"KID.DAT", 79395, 0xBC013E5Fu},      {"MIDISND.DAT", 414088, 0x2D60190Cu},
    {"NIS.DAT", 1083866, 0x046E42EAu},    {"NIS3VC.DAT", 124155, 0x4CFD66ECu},
    {"NISDIGI.DAT", 1118400, 0xFE5ECD5Au}, {"NISIBM.DAT", 12168, 0x0C9FAF27u},
    {"NISMIDI.DAT", 174611, 0x8C09FD5Eu}, {"PRINCE.DAT", 388168, 0x8CE01A9Eu},
    {"ROOFTOPS.DAT", 146028, 0x9E155F10u}, {"RUINS.DAT", 273461, 0x485B0BBAu},
    {"SEQUENCE.DAT", 11980, 0x6DB2E7A0u}, {"SKELETON.DAT", 13744, 0xC0EE0A23u},
    {"TEMPLE.DAT", 116801, 0x6F9119DBu},  {"TRANS.DAT", 485491, 0x8E7B78DBu},
};
// Where the game can be inside a CD image
const char* const kImageFolders[] = {"", "PRINCE2/", "PRINCE/PRINCE2/"};

// A file of the folder, its name in any case (Linux)
bool readFolderFile(const std::string& folder, const char* name, std::vector<uint8_t>& data)
{
    std::error_code error;
    for (std::filesystem::directory_iterator it(std::filesystem::u8path(folder), error), end; !error && it != end;
         it.increment(error)) {
        std::string file = it->path().filename().u8string();
        for (char& c : file)
            c = char(std::toupper(static_cast<unsigned char>(c)));
        if (file != name)
            continue;
        std::ifstream in(it->path(), std::ios::binary);
        data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        return bool(in) || in.eof();
    }
    return false;
}

// The check of a copy whose files are read by `read`
FolderCheck checkCopy(const std::function<bool(const char*, std::vector<uint8_t>&)>& read)
{
    FolderCheck check;
    std::vector<uint8_t> data;
    if (!read(kProgram11.name, data))
        return check;
    if (data.size() != kProgram11.size || util::crc32(data.data(), data.size()) != kProgram11.crc) {
        check.edition = Edition::Unknown;
        return check;
    }
    check.edition = Edition::Pop2Dos11;
    for (const KnownFile& file : kFiles11) {
        if (!read(file.name, data))
            check.missing.push_back(file.name);
        else if (data.size() != file.size || util::crc32(data.data(), data.size()) != file.crc)
            check.different.push_back(file.name);
    }
    return check;
}
} // namespace

FolderCheck checkPop2Folder(const std::string& folder)
{
    if (folder.empty())
        return FolderCheck();
    FolderCheck check = checkCopy(
        [&](const char* name, std::vector<uint8_t>& data) { return readFolderFile(folder, name, data); });
    if (check.edition != Edition::None)
        return check;
    // An image of the CD
    for (const std::string& sheet : util::findCdSheets(folder)) {
        util::CdImage image;
        std::string error;
        if (!image.open(sheet, error))
            continue;
        for (const char* inside : kImageFolders) {
            check = checkCopy([&](const char* name, std::vector<uint8_t>& data) {
                return image.readFile(std::string(inside) + name, data);
            });
            if (check.edition != Edition::None)
                return check;
        }
    }
    return check;
}
