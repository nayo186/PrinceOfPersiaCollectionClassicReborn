#include "core/pop1snes/sprites.h"

namespace pop1snes {

namespace {
constexpr uint32_t kDrawings = 0x0f8000;   // 3-byte pointers (00:991d)
constexpr uint32_t kSlotStore = 0x00869b;  // each slot's offset in the store
constexpr uint32_t kSlotTiles = 0x00879b;  // each slot's tile number
constexpr uint32_t kStore = 0x7f9dc0;      // 13 rows of 8 slots, 0x400 bytes a row
constexpr int kRows = 13;
constexpr uint16_t kVramSprites = 0x6000;
} // namespace

void Sprites::startFrame()
{
    // 00:f24d: an empty list; 01:c7d8: the slots free again
    count_ = 0;
    first_ = 0;
    used_.fill(false);
    slot_ = 0;
}

void Sprites::draw(int frame, int x, int y, int depth, int priority, int palette, int flip, bool lifted)
{
    unpack(frame);
    // 03:a197: the size's high byte also lifts the drawing
    const int lift = lifted ? size_ >> 8 : 0;
    const int columns = ((size_ & 0xf0) >> 4) + 1;
    const int rows = (((size_ >> 8) & 0xf0) >> 4) + 1;
    int tile = console_.rom().word(kSlotTiles + uint32_t(slot_) * 2);
    // 01:c794: its slots used
    for (int k = 0; k < columns * rows; ++k)
        if (slot_ + k < int(used_.size()))
            used_[size_t(slot_ + k)] = true;
    slot_ += columns * rows;
    // 00:f16f: its 16x16 sprites, row by row
    int top = (y - lift) & 0xffff;
    for (int row = 0; row < rows; ++row, top = (top + 16) & 0xffff) {
        int left = x & 0xffff;
        for (int column = 0; column < columns; ++column) {
            add(left, top, tile, depth, priority, palette, flip);
            left = (flip & 1 ? left - 16 : left + 16) & 0xffff;
            tile += 2;
            if (tile & 0x10)
                tile += 0x10;
        }
    }
}

void Sprites::unpack(int frame)
{
    const uint32_t entry = kDrawings + uint32_t(frame) * 3;
    uint32_t p = console_.rom().word(entry) | (uint32_t(console_.rom().byte(entry + 2)) << 16);
    const uint16_t size = console_.rom().word(p);
    p += 2;
    // An empty drawing keeps the last size
    if (size == 0)
        return;
    const uint8_t cells = console_.rom().byte(p++);
    int slot = slot_;
    for (int row = 0; row < cells >> 4; ++row)
        for (int column = 0; column < (cells & 0x0f); ++column, ++slot) {
            const uint32_t at = console_.rom().word(kSlotStore + uint32_t(slot) * 2);
            unpackTile(p, at);            // the cell's top two tiles
            unpackTile(p, at + 0x200);    // its bottom two
        }
    size_ = size;
}

void Sprites::unpackTile(uint32_t& p, uint32_t at)
{
    // A flag byte for two 8x8 tiles side by side: a bit for each pair of planes
    uint8_t flags = console_.rom().byte(p++);
    for (int tile = 0; tile < 2; ++tile, at += 0x20) {
        unpackPlanes(p, at, flags);          // planes 0 and 1
        unpackPlanes(p, at + 0x10, flags);   // planes 2 and 3
    }
}

void Sprites::unpackPlanes(uint32_t& p, uint32_t at, uint8_t& flags)
{
    const Rom& rom = console_.rom();
    for (uint32_t plane = 0; plane < 2; ++plane) {
        const bool packed = flags & 1;
        flags >>= 1;
        uint8_t* out[8];
        for (uint32_t row = 0; row < 8; ++row)
            out[row] = console_.ram(kStore + at + plane + row * 2);
        if (!packed) {
            // 00:efbf: the plane empty
            for (uint8_t* o : out)
                *o = 0;
            continue;
        }
        const uint8_t kind = rom.byte(p++);
        if (kind == 0) {
            // 00:efe2: eight bytes
            for (uint8_t* o : out)
                *o = rom.byte(p++);
        } else if (kind == 0xff) {
            // 00:f0aa: a mask (a bit set: an empty row), then one byte for
            // the other rows
            uint8_t mask = rom.byte(p++);
            const uint8_t value = rom.byte(p);
            for (uint8_t* o : out) {
                *o = (mask & 1) ? 0 : value;
                mask >>= 1;
            }
            ++p;
        } else {
            // 00:f02f: the byte is the mask; a byte for each row not empty
            uint8_t mask = kind;
            for (uint8_t* o : out) {
                *o = (mask & 1) ? 0 : rom.byte(p++);
                mask >>= 1;
            }
        }
    }
}

void Sprites::add(int x, int y, int tile, int depth, int priority, int palette, int flip)
{
    // 00:f1d5: not below the screen
    if (y >= 0xe0 && y < 0xfff0)
        return;
    Entry e;
    e.x = uint8_t(x);
    e.y = uint8_t(y);
    e.tile = uint8_t(tile);
    e.attributes = uint8_t(((tile >> 8) & 1) | ((palette & 7) << 1) | ((priority & 3) << 4) |
                           ((flip & 1) << 6) | ((flip & 2) << 6));
    e.order = uint8_t(0x80 | (((x >> 8) & 1) << 6) | (depth & 0xff));
    insert(e);
}

void Sprites::addTile(int x, int y, int tile, uint8_t attributes, uint8_t order)
{
    Entry e;
    e.x = uint8_t(x);
    e.y = uint8_t(y);
    e.tile = uint8_t(tile);
    e.attributes = attributes;
    e.order = order;
    insert(e);
}

void Sprites::loadFixed(int frame, uint16_t vramWord)
{
    const int slot = slot_;
    slot_ = 0;
    unpack(frame);
    slot_ = slot;
    console_.copyToVram(kStore, vramWord, 0x400);
}

void Sprites::insert(const Entry& entry)
{
    Entry e = entry;
    // 00:f25e: before the first one as deep or deeper
    if (count_ == 0x80)
        return;
    const int key = e.order & 0x3f;
    int previous = -1;
    int at = first_;
    int left = count_;
    while (left > 0 && (entries_[size_t(at)].order & 0x3f) < key) {
        previous = at;
        at = entries_[size_t(at)].next;
        --left;
    }
    const int index = count_++;
    e.next = uint8_t(at);
    entries_[size_t(index)] = e;
    if (previous < 0)
        first_ = index;
    else
        entries_[size_t(previous)].next = uint8_t(index);
}

void Sprites::endFrame()
{
    // 00:f2ef: the list in order; the rest out of sight (x 0x101)
    std::array<uint8_t, 544>& oam = console_.ppu.oam;
    for (int k = 0; k < 128; ++k) {
        oam[size_t(k * 4)] = 1;
        oam[size_t(k * 4 + 1)] = 0;
        oam[size_t(k * 4 + 2)] = 0;
        oam[size_t(k * 4 + 3)] = 0;
    }
    for (int k = 0; k < 32; ++k)
        oam[size_t(512 + k)] = 0xff;
    int at = first_;
    for (int k = 0; k < count_; ++k) {
        const Entry& e = entries_[size_t(at)];
        oam[size_t(k * 4)] = e.x;
        oam[size_t(k * 4 + 1)] = e.y;
        oam[size_t(k * 4 + 2)] = e.tile;
        oam[size_t(k * 4 + 3)] = e.attributes;
        const int shift = (k & 3) * 2;
        const uint8_t high = uint8_t(((e.order >> 6) & 1) | (((e.order >> 7) & 1) << 1));
        uint8_t& b = oam[size_t(512 + k / 4)];
        b = uint8_t((b & ~(3 << shift)) | (high << shift));
        at = e.next;
    }
    // 01:c6f6: the store's rows with a slot used, to video memory
    rowsSent_ = 0;
    for (int row = 0; row < kRows; ++row) {
        bool rowUsed = false;
        for (int k = 0; k < 8; ++k)
            rowUsed = rowUsed || used_[size_t(row * 8 + k)];
        rowsSent_ += rowUsed ? 1 : 0;
        if (rowUsed)
            console_.copyToVram(kStore + uint32_t(row) * 0x400, uint16_t(kVramSprites + row * 0x200), 0x400);
    }
}

} // namespace pop1snes
