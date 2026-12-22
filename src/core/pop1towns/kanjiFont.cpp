// The FM Towns version's letters (see kanjiFont.h)

#include "core/pop1towns/kanjiFont.h"

#include <algorithm>
#include <iterator>

#include "util/fileData.h"

namespace pop1towns {

namespace {
constexpr size_t kRomBytes = 256 * 1024;

// Our letters: a Shift-JIS code and its rows, in order of the code
struct OwnGlyph {
    uint16_t code;
    std::array<uint16_t, 16> rows;
};
constexpr OwnGlyph kOwnGlyphs[] = {
#include "core/pop1towns/townsFont.inc"
};

// Shift-JIS to the JIS row (high byte) and cell (low byte), as 2810:2230
uint16_t jisOf(uint16_t shiftJis)
{
    const int lead = shiftJis >> 8;
    const int trail = shiftJis & 0xFF;
    int row = ((lead << 1) & 0x7F) + 0x1F;
    int cell;
    if (trail >= 0x9F) {
        const int both = ((row << 8) | trail) + 0x82;
        row = (both >> 8) & 0xFF;
        cell = both & 0xFF;
    } else {
        cell = (trail - 0x7F + 0x5F + (trail < 0x7F ? 1 : 0)) & 0xFF;
    }
    return uint16_t(row << 8 | cell);
}

// Where that JIS character's 16 words start in the ROM (in words): the
// non-kanji rows 0x21-0x2F at its start; the kanji (rows 0x30-0x6F) from
// word 0x4000, in groups of 16 rows, each row 32 characters of a third of
// its cells (0x20-0x3F, 0x40-0x5F, 0x60-0x7F). -1: none.
long wordOf(int row, int cell)
{
    if (row < 0x21 || row >= 0x70 || cell < 0x21 || cell > 0x7E)
        return -1;
    if (row < 0x30)
        return ((cell & 0x1F) << 4) | (((cell - 0x20) & 0x20) << 8) | (((cell - 0x20) & 0x40) << 6) |
               ((row & 0x07) << 9);
    return 0x4000L + ((row - 0x30) >> 4) * 0x6000L + (((cell - 0x20) & 0x60) << 8) + ((row & 0x0F) << 9) +
           ((cell & 0x1F) << 4);
}
} // namespace

bool KanjiFont::loadRom(const std::string& path)
{
    rom_.clear();
    std::vector<uint8_t> data;
    if (!util::readWholeFile(path, data) || data.size() != kRomBytes)
        return false;
    rom_ = std::move(data);
    return true;
}

std::array<uint16_t, 16> KanjiFont::glyph(uint16_t shiftJis) const
{
    std::array<uint16_t, 16> rows{};
    if (rom_.empty()) {
        const auto found = std::lower_bound(std::begin(kOwnGlyphs), std::end(kOwnGlyphs), shiftJis,
                                            [](const OwnGlyph& glyph, uint16_t code) { return glyph.code < code; });
        if (found != std::end(kOwnGlyphs) && found->code == shiftJis)
            rows = found->rows;
        return rows;
    }
    const uint16_t jis = jisOf(shiftJis);
    const long word = wordOf(jis >> 8, jis & 0xFF);
    if (word < 0 || size_t(word + 16) * 2 > rom_.size())
        return rows;
    for (size_t r = 0; r < rows.size(); ++r)
        rows[r] = uint16_t(rom_[size_t(word) * 2 + r * 2] << 8 | rom_[size_t(word) * 2 + r * 2 + 1]);
    return rows;
}

} // namespace pop1towns
