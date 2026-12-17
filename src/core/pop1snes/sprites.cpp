#include "core/pop1snes/sprites.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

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
    owner_ = 0;
    anchored_.fill(false);
}

void Sprites::setAnchor(int y)
{
    if (owner_ <= 0 || owner_ >= kOwners || anchored_[size_t(owner_)])
        return;
    anchored_[size_t(owner_)] = true;
    anchorY_[size_t(owner_)] = y;
}

void Sprites::moveBetweenTurns(std::array<uint8_t, 544>& oam, double fraction) const
{
    // Each owner's shift: from where it was to where it is
    int shiftX[kOwners] = {}, shiftY[kOwners] = {};
    for (int o = 1; o < kOwners; ++o) {
        const Track& t = tracks_[size_t(o)];
        if (!t.present || t.since >= t.interval)
            continue;
        const int dx = t.x - t.fromX, dy = t.y - t.fromY;
        // Another room, or a jump of the game's own: a climb's last step
        // moves the place a floor up while the drawing stays where it was
        if (std::abs(dx) > 48 || std::abs(dy) > 40)
            continue;
        const double left = 1.0 - std::min(1.0, (double(t.since) + fraction) / double(t.interval));
        shiftX[o] = -int(std::lround(dx * left));
        shiftY[o] = -int(std::lround(dy * left));
    }
    for (int k = 0; k < 128; ++k) {
        const int o = oamOwner_[size_t(k)];
        if (o == 0 || (shiftX[o] == 0 && shiftY[o] == 0))
            continue;
        uint8_t& high = oam[size_t(512 + k / 4)];
        const int bit = (k & 3) * 2;
        const int x = (oam[size_t(k * 4)] | (((high >> bit) & 1) << 8)) + shiftX[o];
        oam[size_t(k * 4)] = uint8_t(x);
        high = uint8_t((high & ~(1 << bit)) | (((x >> 8) & 1) << bit));
        oam[size_t(k * 4 + 1)] = uint8_t(oam[size_t(k * 4 + 1)] + shiftY[o]);
    }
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
    e.owner = uint8_t(owner_ > 0 && owner_ < kOwners ? owner_ : 0);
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
    oamOwner_.fill(0);
    int at = first_;
    for (int k = 0; k < count_; ++k) {
        const Entry& e = entries_[size_t(at)];
        oamOwner_[size_t(k)] = e.owner;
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
    // Ours: where each owner is now (the smooth motion), if it showed
    int count[kOwners] = {}, bottom[kOwners] = {};
    long sumX[kOwners] = {};
    for (int k = 0; k < count_; ++k) {
        const int o = oamOwner_[size_t(k)];
        if (o != 0)
            console_.ppu.spritePoints(k, count[o], sumX[o], bottom[o]);
    }
    for (int o = 1; o < kOwners; ++o) {
        Track& track = tracks_[size_t(o)];
        if (count[o] < 8 || !anchored_[size_t(o)]) {
            track.present = false;
            continue;
        }
        // Across, the middle of what shows (a pose's own offsets are not
        // moves: following the game's x made it step back); up and down,
        // the game's own y (the drawing's lowest point goes up and down
        // with the feet, which made it shake)
        const int x = int(std::lround(double(sumX[o]) / count[o])), y = anchorY_[size_t(o)];
        if (!track.present) {
            track.x = track.fromX = x;
            track.y = track.fromY = y;
            track.since = 99;
        } else if (x != track.x || y != track.y) {
            // From where the last picture showed it (it may still have been
            // on its way: a jump to its place would shake it), over the
            // frames since its last move; after standing still, a turn
            double fromX = track.x, fromY = track.y;
            if (track.since < track.interval) {
                const double left = 1.0 - double(track.since + 1) / double(track.interval);
                fromX -= (track.x - track.fromX) * left;
                fromY -= (track.y - track.fromY) * left;
            }
            track.interval = track.since + 1 <= 8 ? track.since + 1 : 4;
            track.fromX = int(std::lround(fromX));
            track.fromY = int(std::lround(fromY));
            track.x = x;
            track.y = y;
            track.since = 0;
        } else if (track.since < 99) {
            ++track.since;
        }
        track.present = true;
    }
}

} // namespace pop1snes
