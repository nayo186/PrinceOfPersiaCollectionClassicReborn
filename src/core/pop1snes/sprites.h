#pragma once

// The game's sprites, as the ROM draws them each frame (the same for the
// story and the levels). A drawing ("frame" of a figure, resource-like
// pointers at 0f:8000) is a block of 16x16 cells; drawing it (03:a18c)
// unpacks its cells into free slots of a store in RAM (7f:9dc0, 00:ef01)
// and lists its 16x16 sprites, kept in order of their depth (00:f16f,
// 00:f25e). At the end of the frame (01:c5ee) the list becomes the sprite
// table (00:f2ef) and the store's rows used this frame go to video memory
// (from word 6000). 01:c7d8 starts a new frame.

#include <array>
#include <cstdint>

#include "core/pop1snes/console.h"

namespace pop1snes {

class Sprites {
public:
    explicit Sprites(Console& console) : console_(console) {}

    // 01:c7d8: no sprites yet, every slot free
    void startFrame();

    // 03:a18c: drawing `frame` with its top-left at (x, y) (less the
    // drawing's own height offset); `depth` orders the sprites (smaller in
    // front: $0258), `priority` against the backgrounds ($025a), `palette`
    // the sprite palette ($025b), `flip` 1 to mirror it; `lifted` false
    // for the drawings kept in video memory (00:d281), not lifted
    void draw(int frame, int x, int y, int depth, int priority, int palette, int flip = 0, bool lifted = true);

    // 01:c5ee: the sprite table and the slots' rows to video memory
    void endFrame();

    // 00:f81c: drawing `frame` unpacked into the store's first slot row and
    // sent at once to video memory from `vramWord` (a drawing kept there,
    // its tiles used by addTile)
    void loadFixed(int frame, uint16_t vramWord);

    // 00:f25e: an 8x8 sprite of its own (x, y, tile, OAM attributes), in
    // the list by `order` (bits 0-5 the depth, 6 x's 9th bit, 7 large)
    void addTile(int x, int y, int tile, uint8_t attributes, uint8_t order);

    // The frame's copies take the console one frame more (its loop waits
    // for them, 03:a286): measured in Mesen, a frame with 4 or more rows of
    // slots sent does (the story's turns: 3 rows 2 frames, 4 rows 3)
    bool slowFrame() const { return rowsSent_ >= 4; }
    // The pieces (16x16) of the last drawing: its columns times its rows
    int lastDrawingPieces() const { return (((size_ & 0xf0) >> 4) + 1) * ((((size_ >> 8) & 0xf0) >> 4) + 1); }

    // $0344: the size of the last drawing drawn (width low, height high)
    int lastSize() const { return size_; }

    // Ours, for the smooth motion (the FPS option): the sprites drawn from
    // now on belong to this one (1 to 7: the people; 0 nobody)...
    void setOwner(int owner) { owner_ = owner; }
    // ...whose height in the game is this (its y, not its drawing's, whose
    // lowest point goes up and down with each pose). The first call of a
    // frame counts. Across, each one is followed by the middle of what
    // shows of it.
    void setAnchor(int y);
    // Moves each one's sprites in `oam` (a copy of the sprite table) to
    // where it would be between its place before and its place now:
    // `fraction` of the frame after this one gone (0-1). The game moves
    // its people once a turn (4 frames); a jump too large (another room)
    // is not smoothed.
    void moveBetweenTurns(std::array<uint8_t, 544>& oam, double fraction) const;

private:
    void unpack(int frame);                       // 00:ef01
    void unpackTile(uint32_t& p, uint32_t at);    // 00:ef6b, half of it (00:ef74)
    void unpackPlanes(uint32_t& p, uint32_t at, uint8_t& flags);
    void add(int x, int y, int tile, int depth, int priority, int palette, int flip);  // 00:f1d5
    struct Entry;
    void insert(const Entry& e);                  // 00:f25e

    struct Entry {
        uint8_t x = 0, y = 0, tile = 0, attributes = 0;
        uint8_t order = 0;   // bit 7 large, bit 6 x's 9th bit, 0-5 depth
        uint8_t next = 0;
        uint8_t owner = 0;   // ours (setOwner)
    };
    // Ours: where each owner was and is, frame by frame
    struct Track {
        bool present = false;         // drawn the frame before
        int x = 0, y = 0;             // its place now
        int fromX = 0, fromY = 0;     // before its last move
        int since = 99;               // frames since it moved
        int interval = 4;             // frames between its last two moves
    };
    static constexpr int kOwners = 8;

    Console& console_;
    std::array<Entry, 128> entries_{};
    int count_ = 0;                   // 7f:f3a4
    int first_ = 0;                   // 7f:f3a5
    int slot_ = 0;                    // $0342: the next free slot
    std::array<bool, 0x68> used_{};   // 7f:df10: slots used this frame
    uint16_t size_ = 0;               // $0344: the last drawing's size
    int rowsSent_ = 0;                // store rows sent at the last endFrame
    int owner_ = 0;
    std::array<Track, kOwners> tracks_{};
    std::array<uint8_t, 128> oamOwner_{};   // the owner of each sprite of the table
    std::array<bool, kOwners> anchored_{};  // this frame: setAnchor called
    std::array<int, kOwners> anchorY_{};
};

} // namespace pop1snes
