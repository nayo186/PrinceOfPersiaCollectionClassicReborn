#pragma once

// The Super Nintendo's picture chip (PPU) in mode 1, the one Prince of
// Persia uses: two backgrounds of 16 colours (BG1, BG2), one of 4 (BG3),
// the sprites, the two windows that hide parts of the layers, the colour
// maths (adding or subtracting the sub screen or a fixed colour) and the
// brightness. The game fills its video memory, its
// palette and its registers as the console's program does; render() makes
// the picture of 256x224 points.

#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace util {

class SnesPpu {
public:
    static constexpr int kWidth = 256;
    static constexpr int kHeight = 224;

    // Video memory (64 KB), the palette (256 colours of 15 bits: red in
    // bits 0-4, green 5-9, blue 10-14) and the sprites' table (544 bytes)
    std::array<uint8_t, 0x10000> vram{};
    std::array<uint16_t, 256> cgram{};
    std::array<uint8_t, 544> oam{};

    // A register of the chip ($2100-$2133) written as the console's program
    // does; the scroll registers take two writes (low, then high byte)
    void writeRegister(uint16_t address, uint8_t value);

    // A horizontal scroll for each line of a background (0-2), as the
    // console's per-line DMA (HDMA) writes it; off: the register's own
    void setLineScroll(int background, const std::array<uint16_t, kHeight>* scroll);

    // For each line, window 1's and window 2's left (low byte) and right
    // (high byte) ends, and $2123 (low byte) and $2124 (high byte), as the
    // console's per-line DMA (HDMA) writes them; null: the registers' own
    void setLineWindows(const std::array<uint16_t, kHeight>* window1, const std::array<uint16_t, kHeight>* window2,
                        const std::array<uint16_t, kHeight>* selects);

    // Copies to video memory from this word address on, a byte at a time
    // (the order of a DMA to $2118 with the address step after the high byte)
    void writeVram(uint16_t wordAddress, const uint8_t* data, size_t size);

    // The picture: 0xRRGGBB a point, row by row
    void render(std::vector<uint32_t>& pixels) const;

    // Not the console's: a mark drawn over a BG3 tile (2 bits a point) in
    // the tile above it, so that the letter under it keeps its size (an
    // accented capital): `points` its row (bit 7 the left point), `ink` its
    // colour number, `paper` the background's. It goes on the tile's row 6
    // with row 7 as the gap when those points are paper there, else on row
    // 7. The tile is named by its word address in video memory
    void setMarkAbove(uint16_t tileWord, uint8_t points, uint8_t ink, uint8_t paper);
    void clearMarkAbove(uint16_t tileWord) { marks_.erase(tileWord); }
    void clearMarks() { marks_.clear(); }

    // Not the console's: a black edge around letters. BG3's see-through
    // points next to a point of these tiles (from this word address,
    // `count` of them: a font's) are drawn black, as part of BG3 (so they
    // fade and hide with it). clearOutlined forgets them; setOutlineOn(false)
    // draws none
    void addOutlined(uint16_t wordAddress, int count);
    void clearOutlined() { outlined_.clear(); }
    void setOutlineOn(bool on) { outlineOn_ = on; }

    // Sprite n of the table: how many of its points are drawn on the
    // screen (not see-through), and the sum of their x and the largest y
    // (to follow what it shows)
    void spritePoints(int n, int& count, long& sumX, int& bottom) const;

    // The layers on the main screen ($212c)
    uint8_t mainScreen() const { return mainScreen_; }

private:
    struct Background {
        uint16_t mapAddress = 0;   // words
        bool wide = false;         // 64 tiles wide
        bool tall = false;         // 64 tiles tall
        uint16_t charAddress = 0;  // words
        uint16_t hScroll = 0;
        uint16_t vScroll = 0;
        const std::array<uint16_t, kHeight>* lineScroll = nullptr;
    };

    // A point of a screen: its colour number, or -1 where nothing is drawn;
    // `layer` 0-2 for the backgrounds, 4 for the sprites, 5 the backdrop
    struct Point {
        int colour = -1;
        int layer = 5;
    };

    // For each point of line `y`, true where the layer (0-3 the
    // backgrounds, 4 the sprites, 5 the colour window) is inside its windows
    void lineWindows(int layer, int y, bool* inside) const;

    void drawBackground(int index, int bitsPerPoint, std::vector<int16_t>& colour, std::vector<uint8_t>& priority) const;
    void drawSprites(std::vector<int16_t>& colour, std::vector<uint8_t>& priority) const;
    int tilePoint(uint16_t charAddress, int tile, int bitsPerPoint, int x, int y) const;

    std::array<Background, 4> bg_{};
    uint8_t brightness_ = 0;
    bool forcedBlank_ = true;
    bool bg3Priority_ = false;
    uint8_t mosaic_ = 0;       // $2106: the block's size less 1 (bits 4-7), the backgrounds (0-3)
    uint8_t objSize_ = 0;      // $2101 bits 5-7
    uint16_t objBase_ = 0;     // words
    uint16_t objGap_ = 0;      // words between the two halves of the sprites' tiles
    uint8_t mainScreen_ = 0;   // $212c
    uint8_t subScreen_ = 0;    // $212d
    uint8_t mathControl_ = 0;  // $2130
    uint8_t mathSelect_ = 0;   // $2131
    uint16_t fixedColour_ = 0; // $2132
    // The windows: $2123-$2125 (4 bits a layer: window 1 inverted, on,
    // window 2 inverted, on), the two windows' ends ($2126-$2129), how
    // the two mix ($212a-$212b: or, and, xor, xnor) and the layers they
    // hide on the main and sub screens ($212e, $212f)
    std::array<uint8_t, 3> windowSelect_{};
    std::array<uint8_t, 4> windowEnds_{};
    uint8_t windowLogicBg_ = 0;
    uint8_t windowLogicObj_ = 0;
    uint8_t mainWindows_ = 0;
    uint8_t subWindows_ = 0;
    const std::array<uint16_t, kHeight>* lineWindow1_ = nullptr;
    const std::array<uint16_t, kHeight>* lineWindow2_ = nullptr;
    const std::array<uint16_t, kHeight>* lineWindowSelects_ = nullptr;
    uint8_t scrollLatch_ = 0;
    uint8_t hScrollLatch_ = 0;
    // render()'s work: each layer's colour number (-1 none) and priority a
    // point, kept between pictures (not made again each time)
    mutable std::vector<int16_t> layerColour_[5];
    mutable std::vector<uint8_t> layerPriority_[5];

    // The tiles with a black edge (word address, count); BG3's colour
    // number for that black (after the palette's 256)
    std::vector<std::pair<uint16_t, int>> outlined_;
    bool outlineOn_ = true;
    static constexpr int16_t kOutline = 256;
    mutable std::vector<uint8_t> letterPoints_;   // outline()'s work
    void outline(std::vector<int16_t>& colour, std::vector<uint8_t>& priority) const;
    // The marks over tiles: by the tile's word address
    struct MarkAbove {
        uint8_t points, ink, paper;
    };
    std::unordered_map<uint16_t, MarkAbove> marks_;
    // The map entry of BG3's tile (tx, ty) (map tiles)
    int entryOf(int tx, int ty) const;
    // BG3's tile (tx, ty) as 16 bytes, with the mark of the tile under it;
    // false if there is none (its bytes then not read)
    bool markedTile(int tx, int ty, int entry, uint8_t bytes[16]) const;
};

} // namespace util
