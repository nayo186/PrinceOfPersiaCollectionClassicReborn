// The FM Towns game's memory (see playRam.h)

#include "core/pop1towns/playRam.h"

#include <algorithm>

namespace pop1towns {

namespace {
// MAIN.COM's tables
constexpr uint16_t kKidFrames = 0xc0c0;      // 6 bytes a frame
constexpr uint16_t kGuardFrames = 0xc660;    // the guards' own frames
constexpr uint16_t kSceneFrames = 0xc7a4;    // the princess's and Jaffar's
constexpr uint16_t kTableOf = 0x5bd2;        // 8 bytes: a frame's picture table
} // namespace

void PlayRam::loadProgram(const std::vector<uint8_t>& mainProgram)
{
    seg.fill(0);
    const size_t count = std::min(mainProgram.size(), seg.size() - 0x100);
    std::copy_n(mainProgram.begin(), count, seg.begin() + 0x100);
    // 1000:8e1e: the mask of what stands in front starts all 1 (nothing)
    frontMask.assign(kPageMemory, 0xff);
}

uint8_t PlayRam::random()
{
    const uint16_t seed = w(ram::kRandom);
    uint16_t ax = uint16_t(seed << 1 | seed >> 15);
    if (seed & 0x80)
        ax ^= 1;
    ax = uint16_t((ax + 1) ^ seed);
    setW(ram::kRandom, ax);
    return uint8_t(ax ^ ax >> 8);
}

const SpriteTable* PlayRam::table(int n) const
{
    return n >= 0 && n < int(tables.size()) ? &tables[size_t(n)] : nullptr;
}

uint16_t PlayRam::pictureSize(int table, int image) const
{
    const SpriteTable* t = this->table(table);
    if (t == nullptr)
        return 0;
    const SpriteSize size = t->size(image);
    return uint16_t(size.width | size.height << 8);
}

int PlayRam::loadFrame(uint16_t si)
{
    // 1000:48e6, 1000:48fe, 1000:492b: the frame's table by the character
    const uint8_t type = b(si);
    int frame = b(uint16_t(si + 2));
    const auto at = [](uint16_t table, int f) { return uint16_t(table + 6 * ((f == 0 ? 0xf : f) - 1)); };
    uint16_t di = at(kKidFrames, frame);
    if (type != 0 && type != 0x18) {
        if (type >= 5) {
            di = at(kSceneFrames, frame);
        } else {
            int f = frame;
            bool own = true;
            if (type >= 2) {
                if (f < 0x66)
                    own = false;
                else if (f < 0x6b)
                    f += 0x46;
            }
            if (own && (f < 0x96 || (type == 1 && f >= 0xbe) || f >= 0xcc))
                own = false;
            if (own)
                di = uint16_t(kGuardFrames + 6 * ((f - 0x95) - 1));
        }
    }
    for (int k = 0; k < 6; ++k)
        setB(uint16_t(si + 0x14 + k), b(uint16_t(di + k)));
    return frame;
}

int PlayRam::frameTable(uint16_t si) const
{
    // 1000:5b94: the table from 3 bits of the frame
    const int bits = (b(uint16_t(si + 0x15)) & 0x80) >> 5 | (b(uint16_t(si + 0x16)) & 0xc0) >> 6;
    const int which = b(uint16_t(kTableOf + bits));
    if (which == 4)
        return w(ram::kGuardTable);
    if (which == 5)
        return w(ram::kSceneTable);
    if (which == 6)
        return w(ram::kSceneTable) + 1;
    return w(ram::kKidTables) + which;
}

} // namespace pop1towns
