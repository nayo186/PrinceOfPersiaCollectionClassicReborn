#pragma once

// The Super Nintendo's picture chip (PPU) in mode 1, the one Prince of
// Persia uses: two backgrounds of 16 colours (BG1, BG2), one of 4 (BG3),
// the sprites, the colour maths (adding or subtracting the sub screen or a
// fixed colour) and the brightness. The game fills its video memory, its
// palette and its registers as the console's program does; render() makes
// the picture of 256x224 points.

#include <array>
#include <cstdint>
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

    // Copies to video memory from this word address on, a byte at a time
    // (the order of a DMA to $2118 with the address step after the high byte)
    void writeVram(uint16_t wordAddress, const uint8_t* data, size_t size);

    // The picture: 0xRRGGBB a point, row by row
    void render(std::vector<uint32_t>& pixels) const;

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

    void drawBackground(int index, int bitsPerPoint, std::vector<int>& colour, std::vector<int>& priority) const;
    void drawSprites(std::vector<int>& colour, std::vector<int>& priority) const;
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
    uint8_t scrollLatch_ = 0;
    uint8_t hScrollLatch_ = 0;
};

} // namespace util
