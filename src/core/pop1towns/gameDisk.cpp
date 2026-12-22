// PRI1.DAT, the game disk inside the CD (see gameDisk.h)

#include "core/pop1towns/gameDisk.h"

#include <cctype>

namespace pop1towns {

namespace {
constexpr size_t kSector = 1024;
constexpr size_t kSectors = 1232;
constexpr size_t kTableAt = 1 * kSector;
constexpr size_t kFolderAt = 4 * kSector;
constexpr size_t kFolderEnd = 6 * kSector;
constexpr uint16_t kEnd = 0xFC00;

uint16_t word16(const std::vector<uint8_t>& bytes, size_t at)
{
    return uint16_t(bytes[at] | bytes[at + 1] << 8);
}

// "TITLE   DAT" of the folder as "TITLE.DAT"
std::string entryName(const uint8_t* entry)
{
    std::string name(reinterpret_cast<const char*>(entry), 8);
    std::string extension(reinterpret_cast<const char*>(entry + 8), 3);
    name.erase(name.find_last_not_of(' ') + 1);
    extension.erase(extension.find_last_not_of(' ') + 1);
    return extension.empty() ? name : name + "." + extension;
}
} // namespace

bool GameDisk::load(std::vector<uint8_t> image)
{
    if (image.size() != kSector * kSectors)
        return false;
    image_ = std::move(image);
    return true;
}

bool GameDisk::readFile(const std::string& name, std::vector<uint8_t>& data) const
{
    if (image_.empty())
        return false;
    std::string wanted = name;
    for (char& c : wanted)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    for (size_t at = kFolderAt; at < kFolderEnd; at += 16) {
        const uint8_t* entry = image_.data() + at;
        if (entry[0] == 0x00 || entry[0] == 0xFF || entryName(entry) != wanted)
            continue;
        data.clear();
        size_t sector = word16(image_, at + 14);
        for (size_t count = 0; count < kSectors; ++count) {
            if (sector >= kSectors)
                return false;
            const uint16_t next = word16(image_, kTableAt + 2 * sector);
            const auto* from = image_.data() + sector * kSector;
            if (next >= kEnd) {
                const size_t used = next - kEnd;
                if (used > kSector)
                    return false;
                data.insert(data.end(), from, from + used);
                return true;
            }
            data.insert(data.end(), from, from + kSector);
            sector = next;
        }
        return false;   // a chain that never ends
    }
    return false;
}

} // namespace pop1towns
