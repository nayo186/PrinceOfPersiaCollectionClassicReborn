// The small moving drawings of the last levels (02:c3c3, 02:c4a8, 02:c5bb):
// on level 20 something that crosses room 6 flying, on level 21 the sparks
// around the prince when he touches the trap of action 0x60. Each has a
// drawing of its list ($0dbc, ff: gone), an x of 16 bits on the screen
// ($0dcc/$0ddc), a y ($0dec) and its steps ($0dfc across, $0e0c down).

#include "core/pop1snes/play.h"
#include "core/pop1snes/playRam.h"

namespace pop1snes {

using namespace playRam;

namespace {
constexpr uint32_t EffectCount = 0x7e0dbb, EffectImage = 0x7e0dbc, EffectXLow = 0x7e0dcc;
constexpr uint32_t EffectXHigh = 0x7e0ddc, EffectY = 0x7e0dec, EffectDx = 0x7e0dfc, EffectDy = 0x7e0e0c;
constexpr uint32_t DrawingCount = 0x7e0d9a, DrawingLow = 0x7e0dab, DrawingHigh = 0x7e0db3;
constexpr uint32_t EffectPalette = 0x7e0270;
constexpr uint32_t kScreenX = 0x0083ab;   // a position (0-255) on the screen, 16 bits

// A random step from -8 to 7
uint8_t step(int random)
{
    const int v = random & 0x0f;
    return uint8_t(v >= 8 ? v | 0xf0 : v);
}
} // namespace

// 02:c3c3
void Play::startEffects()
{
    const int level = at(0x7e0579);
    if (level == 0x13) {
        // 02:c469: drawings 0x471-0x472; one, from the right edge leftwards
        at(DrawingCount) = 2;
        for (uint32_t k = 0; k < 2; ++k) {
            at(DrawingLow + k) = uint8_t(0x71 + k);
            at(DrawingHigh + k) = 0x04;
        }
        at(EffectCount) = 1;
        at(EffectXLow) = 0xf0;
        at(EffectXHigh) = 0;
        at(EffectY) = 8;
        at(EffectImage) = 0;
        at(EffectDx) = 0xf8;
        at(EffectDy) = 7;
    } else if (level == 0x14) {
        // 02:c3e1: drawings 0x31c-0x323 in the prince's palette; 16 sparks
        // in front of him, thrown every way
        at(EffectPalette) = at(0x7e0266);
        at(DrawingCount) = 8;
        for (uint32_t k = 0; k < 8; ++k) {
            at(DrawingLow + k) = uint8_t(0x1c + k);
            at(DrawingHigh + k) = 0x03;
        }
        at(EffectCount) = 0x10;
        const int offset = (at(0x7e046a) & 0x80) ? 0x10 : 0xf0;
        const uint16_t x = console_.rom().word(kScreenX + uint32_t((at(0x7e0468) + offset) & 0xff) * 2);
        for (uint32_t k = 0x10; k-- > 0;) {
            at(EffectXLow + k) = uint8_t(x);
            at(EffectXHigh + k) = uint8_t(x >> 8);
            at(EffectY + k) = uint8_t(at(0x7e0469) + 8);
            at(EffectImage + k) = uint8_t((random() & 3) + 4);
            at(EffectDx + k) = step(random());
            at(EffectDy + k) = step(random());
        }
    }
}

// 02:c4a8: each one moved, then the gone ones taken out of the list
void Play::moveEffects()
{
    const int count = at(EffectCount);
    if (count == 0)
        return;
    const int level = at(0x7e0579);
    for (int k = count - 1; k >= 0; --k) {
        const uint32_t i = uint32_t(k);
        if (level == 0x13) {
            if (at(VisScrn) != 6) {
                at(EffectImage + i) = 0xff;
                continue;
            }
            at(EffectImage + i) ^= 1;
            moveEffectX(i);
            at(EffectY + i) = uint8_t(at(EffectY + i) + at(EffectDy + i));
            if (at(EffectY + i) >= 0xa0)
                at(EffectImage + i) = 0xff;
            else
                dropEffectOffScreen(i);
        } else if (level == 0x14) {
            moveEffectX(i);
            int image = (at(EffectImage + i) & 3) + 4;
            ++at(EffectDy + i);
            const int y = uint8_t(at(EffectY + i) + at(EffectDy + i));
            at(EffectY + i) = uint8_t(y);
            // down to the floor's height they fall smaller; below it, gone
            if (y >= console_.rom().byte(0x01ed01)) {
                at(EffectImage + i) = 0xff;
                continue;
            }
            if (y >= console_.rom().byte(0x01ed00))
                image &= 3;
            at(EffectImage + i) = uint8_t(image);
            dropEffectOffScreen(i);
        }
    }
    int kept = 0;
    for (int k = 0; k < count; ++k) {
        const uint32_t from = uint32_t(k), to = uint32_t(kept);
        if (at(EffectImage + from) == 0xff)
            continue;
        for (uint32_t field : {EffectImage, EffectXLow, EffectXHigh, EffectY, EffectDx, EffectDy})
            at(field + to) = at(field + from);
        ++kept;
    }
    at(EffectCount) = uint8_t(kept);
}

void Play::moveEffectX(uint32_t i)
{
    const int dx = int8_t(at(EffectDx + i));
    const int x = ((at(EffectXHigh + i) << 8 | at(EffectXLow + i)) + dx) & 0xffff;
    at(EffectXLow + i) = uint8_t(x);
    at(EffectXHigh + i) = uint8_t(x >> 8);
}

void Play::dropEffectOffScreen(uint32_t i)
{
    const int x = at(EffectXHigh + i) << 8 | at(EffectXLow + i);
    if (x >= 0x100 && x < 0xfff0)
        at(EffectImage + i) = 0xff;
}

// 02:c5bb: each one's drawing, in the palette $0270
void Play::drawEffects()
{
    for (int k = at(EffectCount) - 1; k >= 0; --k) {
        const uint32_t i = uint32_t(k);
        const uint32_t image = at(EffectImage + i);
        const int drawing = at(DrawingHigh + image) << 8 | at(DrawingLow + image);
        const int x = at(EffectXHigh + i) << 8 | at(EffectXLow + i);
        sprites_.draw(drawing, x, at(EffectY + i), 0, 2, at(EffectPalette), 0, false);
    }
}

// --- Level 17: the rocks the skeleton shakes down (02:bed6, 02:be27) --------
// $0d79 how many, $0d7a x (0-255), $0d82 y, $0d8a speed, $0d92 drawing
// (0x429 + n: 0-7 falling, 8-0x0b breaking; ff gone)

namespace {
constexpr uint32_t RockCount = 0x7e0d79, RockX = 0x7e0d7a, RockY = 0x7e0d82;
constexpr uint32_t RockSpeed = 0x7e0d8a, RockImage = 0x7e0d92;
constexpr uint32_t kRockMask = 0x02bfd7, kRockLimit = 0x02bfdf, kRockBits = 0x02bfe7;
} // namespace

// 02:bed6 (from DoShad, 01:f12d)
void Play::rocksTurn()
{
    // 02:bf13: the skeleton's blow on the floor: the screen shaken, rocks
    // up to 8, above the screen over the prince
    if (at(0x7e0579) == 0x10 && at(0x7e047a) != 0x7f && at(0x7e0484) == 7 && at(0x7e0477) == 0x31 &&
        at(0x7e047d) == 2) {
        console_.shake(0x10);
        const Rom& rom = console_.rom();
        uint32_t k = at(RockCount);
        for (; k < 8; ++k) {
            at(RockImage + k) = 0;
            at(RockSpeed + k) = 0;
            at(RockY + k) = uint8_t((random() & 7) | 0xf8);
            int x = random() & rom.byte(kRockMask + k);
            if (x >= rom.byte(kRockLimit + k))
                x |= rom.byte(kRockBits + k);
            at(RockX + k) = uint8_t(x + at(0x7e0468));
        }
        at(RockCount) = uint8_t(k);
    }
    const int count = at(RockCount);
    if (count == 0)
        return;
    // 02:bf7d: each falls faster till the floor, where it breaks
    for (int k = count - 1; k >= 0; --k) {
        const uint32_t i = uint32_t(k);
        int image = (at(RockImage + i) + 1) & 0xff;
        if (image == 0)
            continue;
        if (image == 8)
            image = 0;
        if (image == 0x0c)
            image = 0xff;
        at(RockImage + i) = uint8_t(image);
        if (at(0x7e047a) == 0x7f || at(0x7e0484) != 7) {
            at(RockImage + i) = 0xff;
            continue;
        }
        if (at(RockY + i) >= 0xf0) {
            ++at(RockY + i);
            continue;
        }
        at(RockSpeed + i) = uint8_t(at(RockSpeed + i) + 2);
        const int y = (at(RockSpeed + i) + at(RockY + i)) & 0xff;
        if (y >= 0x71 && y < 0xf0) {
            if (at(RockImage + i) >= 8)
                continue;
            at(RockImage + i) = 8;
            at(RockY + i) = 0x70;
        } else {
            at(RockY + i) = uint8_t(y);
        }
    }
    int kept = 0;
    for (int k = 0; k < count; ++k) {
        const uint32_t from = uint32_t(k), to = uint32_t(kept);
        if (at(RockImage + from) == 0xff)
            continue;
        for (uint32_t field : {RockImage, RockX, RockY, RockSpeed})
            at(field + to) = at(field + from);
        ++kept;
    }
    at(RockCount) = uint8_t(kept);
}

// 02:be27: each rock on the screen, in the palette $026e
void Play::drawRocks()
{
    for (int k = at(RockCount) - 1; k >= 0; --k) {
        const uint32_t i = uint32_t(k);
        if ((at(RockImage + i) & 0x80) || at(RockY + i) >= 0xf0)
            continue;
        const int x = console_.rom().word(0x0083ab + uint32_t(at(RockX + i)) * 2);
        sprites_.draw(0x429 + at(RockImage + i), x, at(RockY + i) + 8, 0, 2, at(0x7e026e), 0, false);
    }
}

} // namespace pop1snes
