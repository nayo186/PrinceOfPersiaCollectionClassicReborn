#include "core/pop1snes/picture.h"

namespace pop1snes {

namespace {
constexpr int kPictureResources = 0x4b;   // 00:997f

// Writes words to work RAM one after another
struct RamWriter {
    Console& console;
    uint32_t address;
    void word(uint16_t value)
    {
        console.setRamWord(address, value);
        address += 2;
    }
};

// 00:b561: `count` words of a screen's map. A word without bit 13 is
// itself (with bits 14-15 both set too); otherwise bits 0-9 are how many
// times the next word goes: the same (bits 14-15 clear), adding one
// (bit 14) or taking one (bit 15)
void unpackMap(RomReader& source, RamWriter& out, int count)
{
    while (count > 0) {
        const uint16_t head = source.word();
        if (!(head & 0x2000) || (head & 0xc000) == 0xc000) {
            out.word(head);
            --count;
            continue;
        }
        const int times = head & 0x3ff;
        uint16_t value = source.word();
        for (int k = 0; k < times; ++k) {
            out.word(value);
            if (head & 0x4000)
                ++value;
            else if (head & 0x8000)
                --value;
        }
        count -= times;
    }
}

} // namespace

// 00:afee: `count` tiles of 32 bytes (rows of planes 0-1 in bytes 0-15,
// planes 2-3 in 16-31), each after its command byte (table 00:b00f)
void unpackTiles(Console& console, RomReader& source, uint32_t start, int count)
{
    for (int n = 0; n < count; ++n) {
        uint8_t t[32] = {};
        auto row = [&](int r, uint16_t planes01, uint16_t planes23) {
            t[2 * r] = uint8_t(planes01);
            t[2 * r + 1] = uint8_t(planes01 >> 8);
            t[16 + 2 * r] = uint8_t(planes23);
            t[17 + 2 * r] = uint8_t(planes23 >> 8);
        };
        const int command = source.byte();
        if (command == 0) {
            for (int i = 0; i < 16; ++i) {
                const uint16_t w = source.word();
                t[2 * i] = uint8_t(w);
                t[2 * i + 1] = uint8_t(w >> 8);
            }
        } else if (command == 1) {
            const uint8_t b = source.byte();
            for (uint8_t& v : t)
                v = b;
        } else if (command == 2) {
            for (int half = 0; half < 32; half += 16) {
                const uint16_t w = source.word();
                for (int r = 0; r < 8; ++r) {
                    t[half + 2 * r] = uint8_t(w);
                    t[half + 2 * r + 1] = uint8_t(w >> 8);
                }
            }
        } else if (command >= 3 && command <= 6) {
            int used = 0;
            for (int g = 0; g < command - 2; ++g) {
                const int mask = source.byte();
                used |= mask;
                const uint16_t w1 = source.word(), w2 = source.word();
                for (int r = 0; r < 8; ++r)
                    if (mask >> r & 1)
                        row(r, w1, w2);
            }
            for (int r = 0; r < 8; ++r)
                if (!(used >> r & 1)) {
                    const uint16_t w1 = source.word(), w2 = source.word();
                    row(r, w1, w2);
                }
        } else if (command == 7) {
            const int b = source.byte();
            for (int r = 0; r < 8; ++r)
                row(r, uint16_t(((b & 1) ? 0x00ff : 0) | ((b & 2) ? 0xff00 : 0)),
                    uint16_t(((b & 4) ? 0x00ff : 0) | ((b & 8) ? 0xff00 : 0)));
        } else if (command == 8) {
            static const uint8_t kFill[4] = {0x00, 0x55, 0xaa, 0xff};
            const int mask = source.byte();
            for (int r = 0; r < 8; ++r) {
                if (mask >> r & 1) {
                    const int c = source.byte();
                    t[2 * r] = kFill[c & 3];
                    t[2 * r + 1] = kFill[(c >> 2) & 3];
                    t[16 + 2 * r] = kFill[(c >> 4) & 3];
                    t[17 + 2 * r] = kFill[(c >> 6) & 3];
                } else {
                    const uint16_t w1 = source.word(), w2 = source.word();
                    row(r, w1, w2);
                }
            }
        } else if (command >= 9 && command <= 23) {
            static const int kPlaneStart[4] = {0, 1, 16, 17};
            const int planes = command - 8;
            for (int p = 0; p < 4; ++p) {
                if (planes >> p & 1) {
                    const uint8_t fill = source.byte();
                    const int mask = source.byte();
                    for (int r = 0; r < 8; ++r)
                        t[kPlaneStart[p] + 2 * r] = (mask >> r & 1) ? fill : source.byte();
                } else {
                    for (int r = 0; r < 8; ++r)
                        t[kPlaneStart[p] + 2 * r] = source.byte();
                }
            }
        } else if (command == 24 || command == 25) {
            // An earlier tile of this call ($5a = its start)
            const int number = command == 24 ? source.byte() : source.word();
            const uint32_t from = start + uint32_t(number) * 32;
            const int mask = source.byte();
            for (int r = 0; r < 8; ++r) {
                for (const int k : {0, 1, 16, 17}) {
                    t[k + 2 * r] = (mask >> r & 1) ? *console.ram(from + uint32_t(k + 2 * r)) : source.byte();
                }
            }
        }
        // Other commands are not in the table: the tile stays empty
        const uint32_t at = start + uint32_t(n) * 32;
        for (int k = 0; k < 32; ++k)
            *console.ram(at + uint32_t(k)) = t[k];
    }
}

void loadPicture(Console& console, int n)
{
    RomReader source(console.rom(), console.rom().resource(n + kPictureResources));
    RamWriter map{console, 0x7e2000};
    unpackMap(source, map, 0x380);
    const int count = source.word();   // $0a73
    unpackTiles(console, source, 0x7e2800, count);
}

void loadPictureResource(Console& console, int resource)
{
    RomReader source(console.rom(), console.rom().resource(resource));
    RamWriter map{console, 0x7e2000};
    unpackMap(source, map, 0x380);
    const int count = source.word();
    unpackTiles(console, source, 0x7e2800, count);
}

void loadWidePicture(Console& console, int n)
{
    RomReader source(console.rom(), console.rom().resource(n + kPictureResources));
    RamWriter first{console, 0x7e2000};
    unpackMap(source, first, 0x700);
    RamWriter second{console, 0x7e2e00};
    unpackMap(source, second, 0x700);
    const int count = source.word();
    unpackTiles(console, source, 0x7e3c00, count);
}

void copyMapRows(Console& console, uint32_t from, uint32_t to)
{
    for (int row = 0; row < 28; ++row)
        for (uint32_t k = 0; k < 0x40; ++k)
            *console.ram(to + uint32_t(row) * 0x40 + k) = *console.ram(from + uint32_t(row) * 0x80 + k);
}

} // namespace pop1snes
