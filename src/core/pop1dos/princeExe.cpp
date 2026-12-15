#include "core/pop1dos/princeExe.h"

#include <iterator>

#include "util/exepack.h"
#include "util/fileData.h"

namespace pop1dos {

namespace {
// 1.3: DGROUP is 1ba3 paragraphs into the program's image, which starts
// after the 0x940-byte header; from DS:3650 on the data are set at run time
constexpr size_t kExeSize13 = 129472;
constexpr size_t kHeader13 = 0x940;
constexpr size_t kDataSegment13 = 0x1BA3;
constexpr size_t kInitializedEnd13 = 0x3650;

// 1.0: header of 0x18b0 bytes, DGROUP 1ace (its start: MOV DI,0x1ace), data
// set in the file up to DS:3450
constexpr size_t kExeSize10 = 129504;
constexpr size_t kHeader10 = 0x18B0;
constexpr size_t kDataSegment10 = 0x1ACE;
constexpr size_t kInitializedEnd10 = 0x3450;
// The 1.0 packed with EXEPACK (a translation of it to Spanish): unpacked, the
// same image as the 1.0's (only its texts and the copy protection differ)
constexpr size_t kExeSizePacked10 = 123335;
constexpr size_t kImageSize10 = kExeSize10 - kHeader10;

// Where the 1.3's data are in the 1.0: stretches of the 1.3's data segment
// [first, end) found in the 1.0 moved by `shift` (comparing both data
// segments and checked with the instructions that use them in the paired
// functions; docs/PRINCE_EXE.md, "La versión 1.0"). Only the stretches with
// tables the engine reads.
struct Stretch {
    uint16_t first;
    uint16_t end;
    int shift;
};
constexpr Stretch kStretches10[] = {
    {0x0112, 0x0129, 0x0A06 - 0x0112},  // "PRINCE OF PERSIA  V1.x"
    {0x0186, 0x0214, 108},              // which image groups each level loads
    {0x0231, 0x02A5, 92},               // dungeon or palace, the debug texts
    {0x02EA, 0x03B2, 66},               // the guards' files and types
    {0x03D2, 0x03FF, 34},               // the image groups' first and last
    {0x0A5A, 0x0B32, -300},             // time, level and sound texts
    {0x0B32, 0x0C51, -276},             // joystick, pause and saving texts
    // the Hall of Fame, the scenes (far pointers: they differ), guards, demo,
    // frames, sequences, tiles, objects
    {0x0C51, 0x2A78, -274},
    {0x2A82, 0x2FCA, -276},             // the EGA colours
    {0x3116, 0x316A, -276},             // the font's pointer
};
} // namespace

bool PrinceExe::open(const std::string& path)
{
    if (!util::readWholeFile(path, bytes_)) {
        error_ = "cannot read " + path;
        return false;
    }
    if (bytes_.size() == kExeSize13) {
        version_ = DosVersion::V13;
        headerSize_ = kHeader13;
        dataStart_ = kHeader13 + kDataSegment13 * 16;
        dataEnd_ = kInitializedEnd13;
    } else if (bytes_.size() == kExeSize10) {
        version_ = DosVersion::V10;
        headerSize_ = kHeader10;
        dataStart_ = kHeader10 + kDataSegment10 * 16;
        dataEnd_ = kInitializedEnd10;
    } else if (bytes_.size() == kExeSizePacked10 && (bytes_ = util::unpackExepack(bytes_)).size() == kImageSize10) {
        // Kept as its image alone: no header before it
        version_ = DosVersion::V10;
        headerSize_ = 0;
        dataStart_ = kDataSegment10 * 16;
        dataEnd_ = kInitializedEnd10;
    } else {
        error_ = path + " is not PRINCE.EXE of version 1.3 or 1.0";
        bytes_.clear();
        return false;
    }
    return true;
}

bool PrinceExe::translate(uint16_t offset, uint16_t& native) const
{
    if (version_ == DosVersion::V13) {
        native = offset;
        return true;
    }
    for (const Stretch& s : kStretches10) {
        if (offset >= s.first && offset < s.end) {
            native = uint16_t(offset + s.shift);
            return true;
        }
    }
    return false;
}

bool PrinceExe::has(uint16_t offset) const
{
    uint16_t native = 0;
    return translate(offset, native);
}

uint8_t PrinceExe::nativeByte(uint16_t offset) const
{
    if (offset >= dataEnd_ || bytes_.empty())
        return 0;
    return bytes_[dataStart_ + offset];
}

uint16_t PrinceExe::nativeWord(uint16_t offset) const
{
    return uint16_t(nativeByte(offset) | (nativeByte(uint16_t(offset + 1)) << 8));
}

std::string PrinceExe::nativeCString(uint16_t offset) const
{
    std::string text;
    for (uint16_t at = offset; text.size() < 80; ++at) {
        const char c = char(nativeByte(at));
        if (c == 0)
            break;
        text += c;
    }
    return text;
}

uint8_t PrinceExe::byte(uint16_t offset) const
{
    uint16_t native = 0;
    return translate(offset, native) ? nativeByte(native) : 0;
}

uint8_t PrinceExe::farByte(uint16_t segment, uint16_t offset) const
{
    const size_t at = headerSize_ + size_t(segment) * 16 + offset;
    return at < bytes_.size() ? bytes_[at] : 0;
}

uint16_t PrinceExe::word(uint16_t offset) const
{
    return uint16_t(byte(offset) | (byte(uint16_t(offset + 1)) << 8));
}

std::string PrinceExe::cString(uint16_t offset) const
{
    uint16_t native = 0;
    return translate(offset, native) ? nativeCString(native) : std::string();
}

} // namespace pop1dos
