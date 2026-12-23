// A level of Prince of Persia 2 (see level.h)

#include "core/pop2dos/level.h"

#include <cstring>

namespace pop2dos {

Modifier Level::modifier(int room, int index) const
{
    const size_t at = 0x2f78 - 0x2bb8 + (size_t(room - 1) * kTiles + index) * 4;
    return {uint16_t(bytes[at] | bytes[at + 1] << 8), uint16_t(bytes[at + 2] | bytes[at + 3] << 8)};
}

void Level::setModifier(int room, int index, uint16_t low)
{
    const size_t at = 0x2f78 - 0x2bb8 + (size_t(room - 1) * kTiles + index) * 4;
    bytes[at] = uint8_t(low);
    bytes[at + 1] = uint8_t(low >> 8);
}

bool loadLevel(const DatFile& prince, int number, Level& level)
{
    if (number < 1 || number > 14)
        return false;
    // 1a63:02ee: resource 1999 + n (2019 + n with a word of the command line
    // at DS:075a, another series the game's players never see)
    std::vector<uint8_t> bytes = prince.resource("\0\0\0\0", 1999 + number);
    if (bytes.size() != Level::kSize || std::memcmp(&bytes[0x43f9 - 0x2bb8], "JEFF", 4) != 0)
        return false;
    level.bytes = std::move(bytes);
    return true;
}

} // namespace pop2dos
