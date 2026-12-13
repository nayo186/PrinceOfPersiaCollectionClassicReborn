#include "core/pop1dos/princeExe.h"

#include "util/fileData.h"

namespace pop1dos {

namespace {
constexpr size_t kExeSize = 129472;
// DGROUP is 1ba3 paragraphs into the program's image, which starts after the
// 0x940-byte header; from DS:3650 on the data are set at run time
constexpr size_t kDataSegmentStart = 0x1BA3 * 16 + 0x940;
constexpr size_t kInitializedEnd = 0x3650;
} // namespace

bool PrinceExe::open(const std::string& path)
{
    if (!util::readWholeFile(path, bytes_)) {
        error_ = "cannot read " + path;
        return false;
    }
    if (bytes_.size() != kExeSize) {
        error_ = path + " is not PRINCE.EXE of version 1.3 (" + std::to_string(kExeSize) + " bytes)";
        bytes_.clear();
        return false;
    }
    return true;
}

uint8_t PrinceExe::byte(uint16_t offset) const
{
    if (offset >= kInitializedEnd || bytes_.empty())
        return 0;
    return bytes_[kDataSegmentStart + offset];
}

uint8_t PrinceExe::farByte(uint16_t segment, uint16_t offset) const
{
    const size_t at = 0x940 + size_t(segment) * 16 + offset;
    return at < bytes_.size() ? bytes_[at] : 0;
}

uint16_t PrinceExe::word(uint16_t offset) const
{
    return uint16_t(byte(offset) | (byte(uint16_t(offset + 1)) << 8));
}

std::string PrinceExe::cString(uint16_t offset) const
{
    std::string text;
    for (uint16_t at = offset; text.size() < 80; ++at) {
        const char c = char(byte(at));
        if (c == 0)
            break;
        text += c;
    }
    return text;
}

} // namespace pop1dos
