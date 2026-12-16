// The Super Nintendo version's ROM (see knownFilesSnes.h)

#include "knownFilesSnes.h"

#include "util/crc32.h"

#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace {
constexpr size_t kRomSize = 0x100000;
constexpr size_t kCopierHeader = 512;
constexpr uint32_t kUsaCrc = 0x891BB2BBu;
constexpr uint32_t kJapanCrc = 0xCFC71E89u;
// The American ROM patched already with the Spanish translation of
// languages/pop1snes-es.txt (Traducciones Wave): its "patched" CRC
constexpr uint32_t kUsaSpanishCrc = 0x4D2CEA94u;
} // namespace

FolderCheck checkSnesFolder(const std::string& folder)
{
    FolderCheck check;
    if (folder.empty())
        return check;
    std::error_code error;
    for (std::filesystem::directory_iterator it(std::filesystem::u8path(folder), error), end; !error && it != end;
         it.increment(error)) {
        std::string extension = it->path().extension().u8string();
        for (char& c : extension)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        if (extension != ".sfc" && extension != ".smc")
            continue;
        // Only a file of the ROM's size is read
        std::error_code sizeError;
        const auto size = std::filesystem::file_size(it->path(), sizeError);
        if (sizeError || (size != kRomSize && size != kRomSize + kCopierHeader))
            continue;
        std::ifstream file(it->path(), std::ios::binary);
        std::string bytes(std::istreambuf_iterator<char>(file), {});
        if (bytes.size() == kRomSize + kCopierHeader)
            bytes.erase(0, kCopierHeader);
        if (bytes.size() != kRomSize)
            continue;
        const uint32_t crc = util::crc32(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
        if (crc == kUsaCrc || crc == kJapanCrc || crc == kUsaSpanishCrc) {
            check.edition = crc == kJapanCrc ? Edition::SnesJapan : Edition::SnesUsa;
            if (crc == kUsaSpanishCrc)
                check.language = "es";
            return check;
        }
        check.edition = Edition::Unknown;
    }
    return check;
}
