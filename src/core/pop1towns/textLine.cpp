// A line of the Japanese texts (see textLine.h)

#include "core/pop1towns/textLine.h"

#include <array>

#include "core/pop1towns/latinText.h"

namespace pop1towns {

uint16_t drawTextLine(std::vector<uint8_t>& work, size_t line, size_t outline, const std::vector<uint8_t>& subprogram,
                      uint16_t text, const KanjiFont& font)
{
    auto at = [&](size_t address) -> uint8_t& { return work[address & 0xffff]; };
    auto textByte = [&](size_t address) -> uint8_t { return address < subprogram.size() ? subprogram[address] : 0; };
    for (size_t k = 0; k < size_t(kTextLineSize); ++k)
        at(line + k) = 0;
    // 2810:4326: up to 32 characters, to a CR LF or the text's end (a
    // translation's letters as wide as they are: up to as wide as the 32)
    constexpr int kLineWidth = 32 * 16;
    int x = 0;
    while (x < kLineWidth) {
        const uint8_t lead = textByte(text);
        const uint8_t trail = textByte(size_t(text) + 1);
        if (lead == 0 && trail == 0)
            break;
        text = uint16_t(text + 2);
        if (lead == 0x0d && trail == 0x0a)
            break;
        if (isOwnLetter(lead)) {
            LatinGlyph glyph;
            if (!latinGlyph(ownLetter(lead, trail), glyph))
                continue;
            // (its row above the cell on the line's first row)
            for (size_t r = 0; r < glyph.rows.size(); ++r) {
                const uint32_t bold = uint32_t(glyph.rows[r] | glyph.rows[r] >> 1) << 16 >> (x & 7);
                const size_t to = line + kTextLineBytes + (r - kLatinAbove) * kTextLineBytes + size_t(x >> 3);
                for (size_t b = 0; b < 3 && size_t(x >> 3) + b < size_t(kTextLineBytes); ++b)
                    at(to + b) = uint8_t(at(to + b) | bold >> (24 - 8 * b));
            }
            x += glyph.advance;
            continue;
        }
        if (lead == kColumn) {
            x = trail * 8;
            continue;
        }
        // 2810:48ad: the letters (the ROM's in the game; ours), made bold
        // (each row ORed with itself a pixel to the right); the game's own
        // A-Z (Shift-JIS 0x8260-0x8279) are not in its texts
        x = (x + 7) & ~7;
        const std::array<uint16_t, 16> glyph = font.glyph(uint16_t(lead << 8 | trail));
        for (size_t r = 0; r < 16; ++r) {
            const uint16_t bold = uint16_t(glyph[r] | glyph[r] >> 1);
            const size_t to = line + kTextLineBytes + r * kTextLineBytes + size_t(x >> 3);
            at(to) = uint8_t(at(to) | bold >> 8);
            at(to + 1) = uint8_t(at(to + 1) | bold);
        }
        x += 16;
    }
    // 2810:435a, 2810:43e7: the outline: the letters a row up, a row down,
    // a pixel left and right (a pixel pushed out of a word goes into the
    // next byte; out of a row's first word to the left, it is lost:
    // 2810:4512)
    const size_t letters = line + kTextLineBytes;
    for (size_t k = 0; k < 0x400; ++k)
        at(outline + k) = at(letters + k);
    for (size_t k = 0x400; k < 0x480; ++k)
        at(outline + k) = 0;
    for (size_t k = 0; k < 0x400; ++k)
        at(outline + 0x80 + k) |= at(letters + k);
    for (size_t k = 0; k < size_t(17 * kTextLineBytes); k += 2) {
        const uint16_t v = uint16_t(at(letters + k) << 8 | at(letters + k + 1));
        const uint16_t both = uint16_t(v << 1 | v >> 1);
        at(outline + 0x40 + k) |= uint8_t(both >> 8);
        at(outline + 0x41 + k) |= uint8_t(both);
        at(outline + 0x42 + k) |= uint8_t((v & 1) << 7);
        if (k % kTextLineBytes != 0)
            at(outline + 0x3f + k) |= uint8_t(v >> 15);
    }
    return text;
}

} // namespace pop1towns
