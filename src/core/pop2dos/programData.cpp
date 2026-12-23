// The data segment of PRINCE.EXE (see programData.h)

#include "core/pop2dos/programData.h"

#include <cstring>

namespace pop2dos {

bool ProgramData::load(std::vector<uint8_t> program, std::string& error)
{
    // The image after the header (its size in paragraphs at offset 8); the
    // data segment (DGROUP) at paragraph 0x3ae4 of the image in 1.1, which
    // begins with the game's name at DS:007e
    if (program.size() < 0x20) {
        error = "PRINCE.EXE is too short";
        return false;
    }
    const size_t header = size_t(program[8] | program[9] << 8) * 16;
    dataStart_ = header + 0x3ae4 * 16;
    static const char kName[] = "PRINCE OF PERSIA 2 v1.1";
    if (dataStart_ + 0x7e + sizeof(kName) > program.size() ||
        std::memcmp(&program[dataStart_ + 0x7e], kName, sizeof(kName) - 1) != 0) {
        error = "PRINCE.EXE is not version 1.1 (its data are not where they should be)";
        return false;
    }
    program_ = std::move(program);
    return true;
}

uint8_t ProgramData::byte(int offset) const
{
    // Also before DS:0000: the data overlay (15) begins at segment 306e,
    // 0x2940 bytes before it (the prince's frames at 306e:0000)
    const long long at = static_cast<long long>(dataStart_) + offset;
    return offset >= -0x2940 && at >= 0 && at < static_cast<long long>(program_.size()) ? program_[size_t(at)] : 0;
}

std::string ProgramData::text(int offset) const
{
    std::string text;
    for (uint8_t c = byte(offset); c != 0 && text.size() < 256; c = byte(++offset))
        text += char(c);
    return text;
}

} // namespace pop2dos
