// The background's moving pieces (02:b6b6, 02:b773): places whose
// background block belongs to an animation class change their block on
// the back map (BG3) every turn: the bottom row of the room above and the
// room on the screen, 40 places.
#include "core/pop1snes/play.h"

#include "core/pop1snes/level.h"
#include "core/pop1snes/playRam.h"

#include <utility>

namespace pop1snes {

using namespace playRam;

namespace {

constexpr uint32_t kClasses = 0x7e0a13;    // the 40 places' animation class (0: none)
constexpr uint32_t kCounters = 0x7e0a43;   // and where each one is in it
constexpr uint32_t kPlaceMap = 0x02bdd7;   // a place's top left word in the back map (bank 7e)
constexpr uint32_t kBackMapBank = 0x7e0000;
constexpr uint32_t kBannerSend = 0x7e02ba; // the back map sent again (01:c5f5)

// 02:ba9f: each class's table of blocks, read by the counter, or by
// "counter not 0" (02:bce0); class 0x0c has none
struct BlockTable {
    uint16_t table;   // in bank 02
    bool twoFrames;
};
constexpr BlockTable kBlockTables[0x37] = {
    {0, false},
    {0xbcf2, false}, {0xbd02, false}, {0xbd12, false}, {0xbd22, false}, {0xbce6, false}, {0xbce9, false},
    {0xbcec, false}, {0xbcef, false}, {0xbd32, true}, {0xbd34, true}, {0xbd36, true}, {0, false},
    {0xbd38, true}, {0xbd3a, true}, {0xbd3c, true}, {0xbd3e, true}, {0xbd40, true}, {0xbd42, false},
    {0xbd44, false}, {0xbd46, true}, {0xbd48, true}, {0xbd4a, true}, {0xbd4c, true}, {0xbd4e, true},
    {0xbd50, false}, {0xbd68, false}, {0xbd6e, false}, {0xbd74, false}, {0xbd7a, false}, {0xbd80, false},
    {0xbd86, false}, {0xbd88, false}, {0xbd8a, false}, {0xbd8c, false}, {0xbd8e, false}, {0xbd90, false},
    {0xbd92, false}, {0xbd94, false}, {0xbdb4, false}, {0xbdb6, false}, {0xbdb8, false}, {0xbdba, false},
    {0xbdbd, false}, {0xbdc0, false}, {0xbdc3, true}, {0xbdc5, true}, {0xbdc7, true}, {0xbdc9, true},
    {0xbdcb, true}, {0xbdcd, true}, {0xbdcf, true}, {0xbdd1, true}, {0xbdd3, true}, {0xbdd5, true},
};

// 02:b6ee: the classes that start at a random point (and, 02:b8b3, count
// down to a new random wait)
bool waitsAtRandom(int c)
{
    return (c >= 0x09 && c <= 0x11 && c != 0x0c) || (c >= 0x14 && c <= 0x18) || (c >= 0x2e && c <= 0x37);
}

} // namespace

void Play::listBackPlaces()
{
    int n = 0;
    auto list = [&](int room, int first, int count) {
        // 02:b757: the room's row of background blocks (a 16-bit sum: a
        // room from 0x18 up reads elsewhere in bank 7f, as the console)
        const uint32_t row = 0x7f0000 | ((levelData::kBack + uint32_t(room) * 30) & 0xffff);
        for (int k = 0; k < count; ++k, ++n) {
            const int c = at(levelData::kKindClass + at(row + uint32_t(first + k))) >> 2;
            at(kClasses + uint32_t(n)) = uint8_t(c);
            at(kCounters + uint32_t(n)) = waitsAtRandom(c) ? uint8_t(random() & 0x0f) : 0;
        }
    };
    list(at(0x7e0568), 20, 10);   // the room above's bottom row
    list(at(VisScrn), 0, 30);
}

void Play::animateBack()
{
    auto step = [&](int n) {
        // 02:b8b3: the class's counter a step on
        const uint32_t counter = kCounters + uint32_t(n);
        const int c = at(kClasses + uint32_t(n));
        auto cycle = [&](int length) { at(counter) = uint8_t(at(counter) + 1 < length ? at(counter) + 1 : 0); };
        if (c >= 0x01 && c <= 0x04)
            cycle(0x10);
        else if (c >= 0x05 && c <= 0x08)
            cycle(3);
        else if (waitsAtRandom(c)) {
            const int next = int8_t(at(counter) - 1);
            at(counter) = uint8_t(next >= 0 ? next : (random() & 0x0f) + 8);
        } else if (c == 0x12 || c == 0x13 || (c >= 0x1f && c <= 0x25))
            at(counter) = uint8_t((at(counter) + 1) & 1);
        else if (c == 0x19)
            cycle(0x18);
        else if (c >= 0x1a && c <= 0x1e)
            cycle(6);
        else if (c == 0x26)
            cycle(0x20);
        else if (c >= 0x28 && c <= 0x2a)
            cycle(2);
        else if (c >= 0x2b && c <= 0x2d)
            cycle(3);
        // 02:ba9f: the block it shows now
        const int counterNow = at(counter);
        int block;
        if (c < 0x37 && kBlockTables[c].table != 0) {
            const int index = kBlockTables[c].twoFrames ? (counterNow != 0 ? 1 : 0) : counterNow;
            block = console_.rom().byte(0x020000 + kBlockTables[c].table + uint32_t(index));
        } else {
            block = (c - 0x36) & 0xff;   // (past the table's end: what A was left with)
        }
        at(kBannerSend) = 1;
        const uint32_t from = levelGraphics::kBackBlocks + uint32_t(block) * 0x30;
        const uint32_t to = kBackMapBank | console_.rom().word(kPlaceMap + uint32_t(n) * 2);
        return std::pair<uint32_t, uint32_t>(from, to);
    };
    // 02:b792: the room above's places: only their bottom tile row, on the
    // map's top row
    for (int n = 9; n >= 0; --n) {
        if (at(kClasses + uint32_t(n)) == 0)
            continue;
        const auto [from, to] = step(n);
        for (uint32_t w = 0; w < 6; ++w)
            at(to + w) = at(from + 0x2a + w);
    }
    // 02:b7e0: the room's places, 3 words by 8 rows each
    for (int n = 39; n >= 10; --n) {
        if (at(kClasses + uint32_t(n)) == 0)
            continue;
        const auto [from, to] = step(n);
        for (uint32_t row = 0; row < 8; ++row)
            for (uint32_t w = 0; w < 6; ++w)
                at(to + row * 0x40 + w) = at(from + row * 6 + w);
    }
}

} // namespace pop1snes
