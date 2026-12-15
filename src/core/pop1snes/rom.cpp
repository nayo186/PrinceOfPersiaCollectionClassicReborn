#include "core/pop1snes/rom.h"

#include <cctype>
#include <filesystem>

#include "util/crc32.h"
#include "util/fileData.h"

namespace pop1snes {

namespace {
constexpr size_t kRomSize = 0x100000;
constexpr size_t kCopierHeader = 512;
constexpr uint32_t kCrcUsa = 0x891BB2BBu;
constexpr uint32_t kCrcJapan = 0xCFC71E89u;
} // namespace

bool Rom::load(const std::string& folder, std::string& error)
{
    std::error_code fileError;
    const std::filesystem::path base = std::filesystem::u8path(folder);
    std::vector<std::filesystem::path> candidates;
    for (std::filesystem::directory_iterator it(base, fileError), end; !fileError && it != end; it.increment(fileError)) {
        std::string extension = it->path().extension().u8string();
        for (char& c : extension)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        std::error_code sizeError;
        const auto size = std::filesystem::file_size(it->path(), sizeError);
        if ((extension == ".sfc" || extension == ".smc") && !sizeError &&
            (size == kRomSize || size == kRomSize + kCopierHeader))
            candidates.push_back(it->path());
    }
    // A known ROM first, if there are several
    for (int pass = 0; pass < 2; ++pass) {
        for (const std::filesystem::path& path : candidates) {
            std::vector<uint8_t> bytes;
            if (!util::readWholeFile(path.u8string(), bytes))
                continue;
            if (bytes.size() == kRomSize + kCopierHeader)
                bytes.erase(bytes.begin(), bytes.begin() + kCopierHeader);
            const uint32_t crc = util::crc32(bytes.data(), bytes.size());
            const RomEdition edition = crc == kCrcUsa     ? RomEdition::Usa
                                       : crc == kCrcJapan ? RomEdition::Japan
                                                          : RomEdition::Other;
            if (pass == 0 && edition == RomEdition::Other)
                continue;
            data_ = std::move(bytes);
            edition_ = edition;
            return true;
        }
    }
    error = "no Super Nintendo ROM (.sfc or .smc of 1 MB) in " + folder;
    return false;
}

uint8_t Rom::byte(uint32_t address) const
{
    const size_t offset = size_t((address >> 16) & 0x7f) * 0x8000 + (address & 0x7fff);
    return offset < data_.size() ? data_[offset] : 0;
}

uint16_t Rom::word(uint32_t address) const
{
    return uint16_t(byte(address) | (byte(next(address)) << 8));
}

uint32_t Rom::resource(int n) const
{
    const uint32_t entry = 0x048000u + uint32_t(n) * 3;
    return uint32_t(byte(entry)) | (uint32_t(byte(entry + 1)) << 8) | (uint32_t(byte(entry + 2)) << 16);
}

uint32_t Rom::next(uint32_t address)
{
    const uint32_t low = (address & 0xffff) + 1;
    return low < 0x10000 ? (address & 0xff0000) | low : ((address & 0xff0000) + 0x10000) | 0x8000;
}

uint8_t RomReader::byte()
{
    const uint8_t value = rom_.byte(address_);
    address_ = Rom::next(address_);
    return value;
}

uint16_t RomReader::word()
{
    const uint8_t low = byte();
    return uint16_t(low | (byte() << 8));
}

} // namespace pop1snes
