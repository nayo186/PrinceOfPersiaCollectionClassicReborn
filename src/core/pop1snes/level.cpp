#include "core/pop1snes/level.h"

#include <vector>

#include "core/pop1snes/picture.h"

namespace pop1snes {

namespace {
constexpr int kLevelResources = 0x29;      // 00:b737: resource 0x29 + level
constexpr uint32_t kLevelSet = 0x00b6ee;   // 00:b6c8: the graphics' set of each level ($024d)
constexpr uint32_t kTemporaryTiles = 0x7f4000;
constexpr uint16_t kBackTilesVram = 0x4000;
constexpr uint16_t kFrontTilesVram = 0x3000;
constexpr int kPlayPreset = 0;             // BG1 front, BG2 middle, BG3 background

// 00:aaeb (size 0x100, values of 8 bits), 00:ac56 (0x200, 9 bits) and
// 00:af8c: a list of numbers, each word itself unless bit 14 or 15 of it is
// set: then a run, the same value (bit 14) or one more each time (bit 15)
std::vector<int> readList(RomReader& source, int size, bool nineBits)
{
    std::vector<int> list;
    while (int(list.size()) < size) {
        const uint16_t w = source.word();
        const int high = w >> 8;
        if (!(high & 0xc0)) {
            list.push_back(w);
            continue;
        }
        int value, count;
        if (nineBits) {
            value = w & 0x1ff;
            count = (high & 0x80) ? ((high & 0x7f) >> 1) : ((high & 0x3f) >> 1);
            if (count == 0)
                count = (high & 0x80) ? 0x40 : 0x20;
        } else {
            value = w & 0xff;
            count = (high & 0x80) ? (high & 0x7f) : (high & 0x3f);
            if (count == 0)
                count = (high & 0x80) ? 0x80 : 0x40;
        }
        for (int i = 0; i < count; ++i)
            list.push_back((high & 0x80) ? ((value + i) & 0xffff) : value);
    }
    list.resize(size_t(size));
    return list;
}

// 00:ab42: the first place of each value 0..count-1 in the list
std::vector<int> firstPlaces(const std::vector<int>& list, int count)
{
    std::vector<int> places(size_t(count), 0);
    for (int v = 0; v < count; ++v)
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i] == v) {
                places[size_t(v)] = int(i);
                break;
            }
    return places;
}

// The blocks of map words (00:ab76: 24 words, 00:b30d: 48 words). The first
// time a value comes in the list its block is read; later ones copy it.
// A block's byte c: bits 5-7 0x20, a run of one word (byte-swapped), 0x60
// the same adding one each time; 0xa0 (and 0xe0 in the 48-word kind) a
// word already in the block; anything else c and the next byte
void readBlocks(Console& console, RomReader& source, const std::vector<int>& list,
                const std::vector<int>& first, uint32_t start, int words)
{
    const bool wide = words == 48;
    int next = 0;
    for (int i = 0; i < 256; ++i) {
        const uint32_t block = start + uint32_t(i * words * 2);
        if (list[size_t(i)] != next) {
            const uint32_t from = start + uint32_t(first[size_t(list[size_t(i)])] * words * 2);
            for (int k = 0; k < words; ++k)
                console.setRamWord(block + uint32_t(k) * 2, console.ramWord(from + uint32_t(k) * 2));
            continue;
        }
        ++next;
        int k = 0;
        auto put = [&](uint16_t v) {
            if (k < words)
                console.setRamWord(block + uint32_t(k) * 2, v);
            ++k;
        };
        while (k < words) {
            const int c = source.byte();
            const int type = c & 0xe0;
            if (type == 0x20 || type == 0x60) {
                const int count = wide ? (source.byte() & 0x3f) : (c & 0x1f);
                const uint16_t w = source.word();
                const uint16_t value = uint16_t((w >> 8) | (w << 8));
                for (int j = 0; j < count; ++j)
                    put(uint16_t(value + (type == 0x60 ? j : 0)));
            } else if (type == 0xa0 || (wide && type == 0xe0)) {
                int index = wide ? (c & 0x5f) : (c & 0x1f);
                if (wide && index >= 0x40)
                    index -= 0x20;
                put(console.ramWord(block + uint32_t(index) * 2));
            } else {
                put(uint16_t(c << 8 | source.byte()));
            }
        }
    }
}

// 00:acaf: `count` tiles of 4 colours (16 bytes: the rows' two planes),
// each after its command byte
std::vector<uint8_t> unpackTiles2(RomReader& source, int count)
{
    std::vector<uint8_t> out;
    for (int n = 0; n < count; ++n) {
        uint8_t t[16] = {};
        // Groups of rows (a mask, then a byte) for one plane, then the rows
        // no group took
        auto groups = [&](int plane, int number) {
            int used = 0;
            for (int g = 0; g < number; ++g) {
                const int mask = source.byte();
                used |= mask;
                const uint8_t v = source.byte();
                for (int r = 0; r < 8; ++r)
                    if (mask >> r & 1)
                        t[plane + 2 * r] = v;
            }
            for (int r = 0; r < 8; ++r)
                if (!(used >> r & 1))
                    t[plane + 2 * r] = source.byte();
        };
        auto plain = [&](int plane) {
            for (int r = 0; r < 8; ++r)
                t[plane + 2 * r] = source.byte();
        };
        const int command = source.byte();
        if (command == 0) {
            for (uint8_t& b : t)
                b = source.byte();
        } else if (command == 1) {
            const uint8_t v = source.byte();
            for (uint8_t& b : t)
                b = v;
        } else if (command == 2) {
            const uint16_t w = source.word();
            for (int r = 0; r < 8; ++r) {
                t[2 * r] = uint8_t(w);
                t[2 * r + 1] = uint8_t(w >> 8);
            }
        } else if (command == 3) {
            for (int r = 0; r < 8; ++r)
                t[2 * r] = t[2 * r + 1] = source.byte();
        } else if (command == 4 || command == 5) {
            groups(0, command - 3);
            for (int r = 0; r < 8; ++r)
                t[2 * r + 1] = t[2 * r];
        } else if (command >= 6 && command <= 9) {
            int used = 0;
            for (int g = 0; g < command - 5; ++g) {
                const int mask = source.byte();
                used |= mask;
                const uint16_t w = source.word();
                for (int r = 0; r < 8; ++r)
                    if (mask >> r & 1) {
                        t[2 * r] = uint8_t(w);
                        t[2 * r + 1] = uint8_t(w >> 8);
                    }
            }
            for (int r = 0; r < 8; ++r)
                if (!(used >> r & 1)) {
                    const uint16_t w = source.word();
                    t[2 * r] = uint8_t(w);
                    t[2 * r + 1] = uint8_t(w >> 8);
                }
        } else if (command == 10) {
            plain(0);
            groups(1, 2);
        } else if (command == 11) {
            groups(0, 1);
            groups(1, 2);
        } else if (command == 12) {
            groups(0, 2);
            plain(1);
        } else if (command == 13) {
            groups(0, 2);
            groups(1, 1);
        } else if (command == 14) {
            groups(0, 2);
            groups(1, 2);
        } else if (command == 15) {
            continue;   // 00:acd2: nothing written, the place not advanced
        } else if (command >= 16 && command <= 19) {
            static const uint8_t kFill[4] = {0x00, 0x55, 0xaa, 0xff};
            const uint16_t mask = source.word();
            for (int i = 0; i < 16; ++i)
                t[i] = (mask >> i & 1) ? kFill[command - 16] : source.byte();
        } else if (command == 20) {
            const size_t ref = size_t(source.word()) * 16;
            const int mask = source.byte();
            for (int r = 0; r < 8; ++r) {
                if (mask >> r & 1) {
                    t[2 * r] = ref + 2 * r < out.size() ? out[ref + 2 * r] : 0;
                    t[2 * r + 1] = ref + 2 * r + 1 < out.size() ? out[ref + 2 * r + 1] : 0;
                } else {
                    t[2 * r] = source.byte();
                    t[2 * r + 1] = source.byte();
                }
            }
        }
        out.insert(out.end(), t, t + 16);
    }
    return out;
}

// 00:af09: the front's blocks (7e:b000: with priority, palettes moved up
// two) and its tiles of 16 colours (video memory 0x3000, 0x100 tiles)
void loadFrontGraphics(Console& console, int n)
{
    RomReader source(console.rom(), console.rom().resource(n));
    const int count = source.word();
    const std::vector<int> list = readList(source, 0x100, false);
    readBlocks(console, source, list, firstPlaces(list, count), levelGraphics::kFrontBlocks, 24);
    for (uint32_t k = 0; k < 256 * 24; ++k) {
        const uint32_t at = levelGraphics::kFrontBlocks + k * 2;
        uint16_t e = uint16_t(console.ramWord(at) | 0x2000);
        e = uint16_t((e & 0xe3ff) | (((e & 0x1c00) + 0x0800) & 0x1c00));
        console.setRamWord(at, e);
    }
    const int tileCount = source.word();
    const std::vector<int> tiles = readList(source, 0x100, false);
    unpackTiles(console, source, kTemporaryTiles, tileCount);
    std::vector<uint8_t> vram(0x2000, 0);
    for (int i = 0; i < 0x100; ++i)
        for (int k = 0; k < 32; ++k)
            vram[size_t(i) * 32 + size_t(k)] = *console.ram(kTemporaryTiles + uint32_t(tiles[size_t(i)]) * 32 + uint32_t(k));
    console.ppu.writeVram(kFrontTilesVram, vram.data(), vram.size());
}

// 00:b2b8: the middle layer's pieces (7e:2000, 48 tile numbers each: rows
// of 3 for the place itself and 3 that fall on the next place to the
// right) and their tiles (7f:0000, 64 bytes each: the picture's 32 bytes,
// 8 extra bytes from 00:b401 and the rows where the picture has colour 0,
// each doubled)
void loadPieces(Console& console, int n)
{
    RomReader source(console.rom(), console.rom().resource(n));
    const int count = source.word();
    const std::vector<int> list = readList(source, 0x100, false);
    readBlocks(console, source, list, firstPlaces(list, count), levelGraphics::kPieces, 48);
    const int tileCount = source.word();
    const std::vector<int> tiles = readList(source, 0x100, false);
    unpackTiles(console, source, kTemporaryTiles, tileCount);
    // 00:b401: 8 bytes a tile (7f:6000): read, all clear or all set
    constexpr uint32_t kExtra = 0x7f6000;
    for (int i = 0; i < tileCount; ++i) {
        const int command = source.byte();
        for (int k = 0; k < 4; ++k) {
            const uint16_t v = command == 0 ? source.word() : command == 1 ? 0 : 0xffff;
            console.setRamWord(kExtra + uint32_t(i) * 8 + uint32_t(k) * 2, v);
        }
    }
    // 00:b448
    for (int i = 0; i < 256; ++i) {
        const uint32_t to = levelGraphics::kPieceTiles + uint32_t(i) * 64;
        const uint32_t tile = kTemporaryTiles + uint32_t(tiles[size_t(i)]) * 32;
        const uint32_t extra = kExtra + uint32_t(tiles[size_t(i)]) * 8;
        for (uint32_t k = 0; k < 32; ++k)
            *console.ram(to + k) = *console.ram(tile + k);
        for (uint32_t r = 0; r < 8; ++r) {
            const uint8_t e = *console.ram(extra + r);
            *console.ram(to + 0x20 + 2 * r) = e;
            *console.ram(to + 0x21 + 2 * r) = e;
            const uint8_t m = uint8_t(~(*console.ram(tile + 2 * r) | *console.ram(tile + 2 * r + 1)
                                        | *console.ram(tile + 16 + 2 * r) | *console.ram(tile + 17 + 2 * r)));
            *console.ram(to + 0x30 + 2 * r) = m;
            *console.ram(to + 0x31 + 2 * r) = m;
        }
    }
}

// 00:b709: the level's palette: 28 colours from colour 0, then (4 words
// later) 96 from colour 0x20
void loadPalette(Console& console, int n)
{
    RomReader source(console.rom(), console.rom().resource(n));
    for (int c = 0; c < 0x1c; ++c)
        console.ppu.cgram[size_t(c)] = source.word();
    for (int k = 0; k < 4; ++k)
        source.word();
    for (int c = 0; c < 0x60; ++c)
        console.ppu.cgram[size_t(0x20 + c)] = source.word();
}

// 00:b737: the level's map, 11 tables each packed on its own. A byte c:
// bit 7, (c & 0x7f, 0 = 0x80) bytes as they are; 1, a count (0 = 0x100)
// and a value repeated; 2 and 3, a value going up or down; anything else,
// a count and a place in the table (a byte if c = 4, else a word): bytes
// already written, copied
void loadMap(Console& console, int level)
{
    static const int kSizes[] = {0x2d0, 0x2d0, 0x2d0, 0x100, 0x100, 0x100, 0x100, 0xf4, 0x100, 0x100, 0x100};
    RomReader source(console.rom(), console.rom().resource(kLevelResources + level));
    uint32_t at = levelData::kBack;
    for (int size : kSizes) {
        const uint32_t start = at;
        int left = size;
        auto put = [&](uint8_t v) {
            *console.ram(at++) = v;
            --left;
        };
        while (left > 0) {
            const int c = source.byte();
            if (c & 0x80) {
                int count = c & 0x7f;
                if (count == 0)
                    count = 0x80;
                for (int k = 0; k < count; ++k)
                    put(source.byte());
            } else if (c >= 1 && c <= 3) {
                int count = source.byte();
                if (count == 0)
                    count = 0x100;
                uint8_t v = source.byte();
                for (int k = 0; k < count; ++k) {
                    put(v);
                    v = uint8_t(c == 2 ? v + 1 : c == 3 ? v - 1 : v);
                }
            } else {
                int count = source.byte();
                if (count == 0)
                    count = 0x100;
                const uint32_t from = start + (c == 4 ? source.byte() : source.word());
                for (int k = 0; k < count; ++k)
                    put(*console.ram(from + uint32_t(k)));
            }
        }
    }
    // Each place's object, from its kind
    for (uint32_t x = 0; x < 0x2d0; ++x)
        *console.ram(levelData::kObjects + x) = *console.ram(levelData::kObjectOf + *console.ram(levelData::kTiles + x));
}
} // namespace

// 00:aa9d: the background's blocks (7e:8000) and its tiles of 4 colours
// (video memory 0x4000, 0x200 tiles)
void loadBackGraphics(Console& console, int n)
{
    RomReader source(console.rom(), console.rom().resource(n));
    const int count = source.word();
    const std::vector<int> list = readList(source, 0x100, false);
    readBlocks(console, source, list, firstPlaces(list, count), levelGraphics::kBackBlocks, 24);
    const int tileCount = source.word();
    const std::vector<int> tiles = readList(source, 0x200, true);
    const std::vector<uint8_t> data = unpackTiles2(source, tileCount);
    std::vector<uint8_t> vram(0x2000, 0);
    for (int i = 0; i < 0x200; ++i)
        for (int k = 0; k < 16; ++k) {
            const size_t from = size_t(tiles[size_t(i)]) * 16 + size_t(k);
            vram[size_t(i) * 16 + size_t(k)] = from < data.size() ? data[from] : 0;
        }
    for (size_t i = 0; i < data.size() && i < 0x4000; ++i)
        *console.ram(kTemporaryTiles + uint32_t(i)) = data[i];
    console.ppu.writeVram(kBackTilesVram, vram.data(), vram.size());
}

void loadLevel(Console& console, int level)
{
    console.screenOff();
    console.screenPreset(kPlayPreset);
    *console.ram(0x7e024c) = uint8_t(level);
    // 01:f946: the level ($0579), its group of object pictures ($0580)
    // and that group's first picture ($057e, 6 a group)
    *console.ram(0x7e0579) = uint8_t(level);
    *console.ram(0x7e0580) = console.rom().byte(0x01ed08 + uint32_t(level));
    *console.ram(0x7e057e) = uint8_t(*console.ram(0x7e0580) * 6);
    // 00:d060 (00:b6c3): the strength row's palette (row 0 into the
    // backgrounds' palette 7) and its 4 tiles (resource 0x46) at word 0x2fc0
    {
        const uint32_t from = console.rom().resource(0x46);
        for (uint32_t k = 0; k < 0x80; ++k)
            console.ppu.vram[0x2fc0 * 2 + k] = console.rom().byte(from + k);
    }
    // 00:b6c8: the level's set of graphics and its first resource
    const int set = console.rom().byte(kLevelSet + uint32_t(level));
    *console.ram(0x7e024d) = uint8_t(set);
    const int first = set * 4 + 1;
    *console.ram(0x7e024e) = uint8_t(first);
    loadBackGraphics(console, first);
    loadFrontGraphics(console, first + 2);
    loadPieces(console, first + 1);
    loadPalette(console, first + 3);
    loadMap(console, level);
    console.paletteRow(7, 0);   // (00:d060's palette: after the level's, which fills row 7)
}

} // namespace pop1snes
