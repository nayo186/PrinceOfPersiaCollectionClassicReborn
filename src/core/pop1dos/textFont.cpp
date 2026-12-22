#include "core/pop1dos/textFont.h"

#include <algorithm>
#include <initializer_list>
#include <vector>

#include "core/pop1dos/ownFont.h"
#include "core/pop1dos/translation.h"
#include "util/utf8.h"

namespace pop1dos {

namespace {
constexpr uint16_t kFontPointer = 0x3152;   // far pointer to the font (in the program's image)

// The font: first and last character, pixels above and below the baseline,
// between lines and between characters, then a word per character pointing
// to its image (height, width, a word, rows of whole bytes)
struct Font {
    const PrinceExe& exe;
    uint16_t offset;
    uint16_t segment;
    explicit Font(const PrinceExe& e)
        : exe(e), offset(e.word(kFontPointer)), segment(e.word(uint16_t(kFontPointer + 2))) {}
    int byte(int at) const { return exe.farByte(segment, uint16_t(offset + at)); }
    int word(int at) const { return byte(at) | (byte(at + 1) << 8); }
    int first() const { return byte(0); }
    int last() const { return byte(1); }
    int above() const { return word(2); }
    int below() const { return word(4); }
    int betweenLines() const { return word(6); }
    int betweenChars() const { return word(8); }
    bool has(unsigned char c) const { return c >= first() && c <= last(); }
    int glyph(unsigned char c) const { return word(0x0A + (c - first()) * 2); }
    int width(unsigned char c) const
    {
        if (!has(c))
            return 0;
        const int w = word(glyph(c) + 2);
        return w != 0 ? w + betweenChars() : 0;
    }
};
} // namespace

TextRect exeRect(const PrinceExe& exe, uint16_t offset)
{
    return TextRect{exe.signedWord(offset), exe.signedWord(uint16_t(offset + 2)),
                    exe.signedWord(uint16_t(offset + 4)), exe.signedWord(uint16_t(offset + 6))};
}

namespace {
// Our letters in the font's style for those it lacks (ß, Cyrillic)
const char* const kExtraText =
#include "core/pop1dos/exeFontExtra.inc"
    ;

const OwnFont& extraFont()
{
    static const OwnFont font = [] {
        OwnFont f;
        parseOwnFont(kExtraText, f);
        return f;
    }();
    return font;
}

// The rows of an exe character, each a bit mask (bit 0 the first column)
std::vector<uint32_t> glyphRows(const Font& font, unsigned char c)
{
    const int at = font.glyph(c);
    const int rows = font.word(at);
    const int width = std::min(font.word(at + 2), 32);
    const int bytesPerRow = (font.word(at + 2) + 7) / 8;
    std::vector<uint32_t> out(size_t(rows), 0);
    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < width; ++col) {
            if (font.byte(at + 6 + row * bytesPerRow + col / 8) & (0x80 >> (col % 8)))
                out[size_t(row)] |= 1u << col;
        }
    }
    return out;
}

// A letter as the font writes it: its rows (the first one the font's top)
// and its ink's width; the step to the next one adds the font's spacing
struct Shape {
    std::vector<uint32_t> rows;
    int width = 0;
};

// The exe's letter, or (Cyrillic) its Latin twin, or one of ours (ß, Cyrillic)
bool findShape(const Font& font, char32_t c, Shape& shape)
{
    if (const char32_t twin = latinTwin(c))
        c = twin;
    if (c < 0x80) {
        const unsigned char ch = static_cast<unsigned char>(c);
        if (!font.has(ch) || font.width(ch) == 0)
            return false;
        shape.rows = glyphRows(font, ch);
        shape.width = font.width(ch) - font.betweenChars();
        return true;
    }
    const OwnGlyph* glyph = extraFont().find(c);
    if (!glyph)
        return false;
    shape.rows.assign(size_t(glyph->first) + glyph->rows.size(), 0);
    for (size_t r = 0; r < glyph->rows.size(); ++r) {
        for (size_t col = 0; col < glyph->rows[r].size() && col < 32; ++col) {
            if (glyph->rows[r][col] == '#')
                shape.rows[size_t(glyph->first) + r] |= 1u << col;
        }
    }
    shape.width = glyph->width;
    return true;
}
} // namespace

int textWidth(const PrinceExe& exe, const std::string& text)
{
    const Font font(exe);
    int width = 0;
    for (const char32_t c : util::decodeUtf8(text)) {
        Shape shape;
        if (findShape(font, splitLetter(c).base, shape))
            width += shape.width + font.betweenChars();
    }
    return width;
}

int fontAbove(const PrinceExe& exe)
{
    return Font(exe).above();
}

int fontBelow(const PrinceExe& exe)
{
    return Font(exe).below();
}

namespace {
void plot(platform::IndexedFrame& frame, int x, int y, int colour)
{
    if (x >= 0 && x < platform::IndexedFrame::kWidth && y >= 0 && y < platform::IndexedFrame::kHeight)
        frame.pixels[size_t(y * platform::IndexedFrame::kWidth + x)] = uint8_t(colour);
}

// Draws rows of a character with its baseline at y (`lift` rows more at
// the top than the font has)
void drawRows(const Font& font, platform::IndexedFrame& frame, const std::vector<uint32_t>& rows, int x, int y,
              int colour, int lift = 0)
{
    y -= lift;
    for (size_t row = 0; row < rows.size(); ++row) {
        for (int col = 0; col < 32; ++col) {
            if (rows[row] & (1u << col))
                plot(frame, x + col, y - font.above() + int(row), colour);
        }
    }
}

int inkTop(const std::vector<uint32_t>& rows)
{
    for (size_t row = 0; row < rows.size(); ++row) {
        if (rows[row])
            return int(row);
    }
    return int(rows.size());
}

// Makes room above a letter: `count` times, one of two equal rows next to
// each other is left out and the rows above it come down one (as the 8-dot
// fonts of the time made room for accents on capitals)
void squash(std::vector<uint32_t>& rows, int count)
{
    for (; count > 0; --count) {
        size_t found = 0;
        for (size_t row = rows.size() - 1; row > 0 && !found; --row) {
            if (rows[row] && rows[row] == rows[row - 1])
                found = row;
        }
        if (!found)
            return;
        for (size_t row = found; row > 0; --row)
            rows[row] = rows[row - 1];
        rows[0] = 0;
    }
}

uint32_t bits(std::initializer_list<int> cols)
{
    uint32_t value = 0;
    for (const int col : cols) {
        if (col >= 0 && col < 32)
            value |= 1u << col;
    }
    return value;
}

// The mark over a letter `width` wide, as rows of bits (the top one first)
std::vector<uint32_t> markRows(Mark mark, int width, bool capital)
{
    const int middle = width / 2;
    switch (mark) {
    case Mark::Acute:
        if (capital)
            return {bits({middle, middle + 1})};
        return {bits({middle, middle + 1}), bits({middle - 1, middle})};
    case Mark::Grave:
        if (capital)
            return {bits({middle - 2, middle - 1})};
        return {bits({middle - 2, middle - 1}), bits({middle - 1, middle})};
    case Mark::Circumflex:
        return {bits({middle - 1, middle}), bits({middle - 2, middle + 1})};
    case Mark::Tilde:
        return {bits({1, 2, width - 1}), bits({0, 3, 4})};
    case Mark::Diaeresis:
        return {bits({0, 1, width - 2, width - 1})};
    case Mark::Breve:
        return {bits({0, width - 1}), bits({1, 2, width - 3, width - 2})};
    default:
        return {};
    }
}

bool isCapital(char32_t c)
{
    return (c >= U'A' && c <= U'Z') || (c >= U'Ѐ' && c <= U'Я');
}

// A letter with its mark: the i without its dot; the mark at the top with
// an empty row under it. `roomAbove` rows over the line are free (the menu
// has many): the mark goes up into them, and the letter is squashed only
// for what is still lacking, to keep it inside. The cedilla goes under the
// letter. `lift` gives the rows added above the font's height
std::vector<uint32_t> markedRows(const Font& font, const Shape& shape, char32_t base, Mark mark, int roomAbove,
                                 int& lift)
{
    lift = 0;
    std::vector<uint32_t> rows = shape.rows;
    if (mark == Mark::Cedilla) {
        // Its hook under the letter's foot, in the middle
        const int middle = shape.width / 2;
        rows.resize(std::max(rows.size(), size_t(font.above() + 2)), 0);
        rows[size_t(font.above())] |= bits({middle});
        rows[size_t(font.above() + 1)] |= bits({middle - 1, middle});
        return rows;
    }
    if (base == 'i' && !rows.empty()) {
        // Its dot: the rows down to the first empty one
        size_t row = size_t(inkTop(rows));
        while (row < rows.size() && rows[row])
            rows[row++] = 0;
    }
    const bool capital = isCapital(base);
    const std::vector<uint32_t> marks = markRows(mark, shape.width, capital);
    int gap = capital && marks.size() > 1 && roomAbove == 0 ? 0 : 1;
    squash(rows, int(marks.size()) + gap - inkTop(rows) - roomAbove);
    // Without room enough the mark touches the letter, or else goes above
    // the line (rows added at the top: the letter keeps its baseline)
    if (inkTop(rows) + roomAbove < int(marks.size()) + gap)
        gap = 0;
    const int lacking = int(marks.size()) + gap - inkTop(rows);
    if (lacking > 0)
        rows.insert(rows.begin(), size_t(lacking), 0);
    const int bottom = inkTop(rows) - gap - 1;    // the mark's lowest row
    for (size_t k = 0; k < marks.size(); ++k)
        rows[size_t(bottom - int(marks.size()) + 1 + int(k))] |= marks[k];
    lift = std::max(lacking, 0);
    return rows;
}

// Rows of a letter below the baseline (its row is `above`)
int rowsBelow(const std::vector<uint32_t>& rows, int above)
{
    for (int row = int(rows.size()) - 1; row >= above; --row) {
        if (rows[size_t(row)])
            return row - above + 1;
    }
    return 0;
}

// A letter whose tail goes deeper than `maxBelow` rows: one of two equal
// rows of its body is left out for each row too many, and what is under it
// goes up (the tail stays whole)
void fitBelow(std::vector<uint32_t>& rows, int above, int maxBelow)
{
    for (int excess = rowsBelow(rows, above) - maxBelow; excess > 0; --excess) {
        size_t found = 0;
        for (size_t row = size_t(above) - 1; row > 0 && !found; --row) {
            if (rows[row] && rows[row] == rows[row - 1])
                found = row;
        }
        if (!found)
            return;
        rows.erase(rows.begin() + std::ptrdiff_t(found));
        rows.push_back(0);
    }
}

// The rows of a letter as drawString writes it, and the step to the next
// one; false if the font cannot write it
bool letterRows(const Font& font, char32_t c, int roomAbove, std::vector<uint32_t>& rows, int& advance,
                int& lift)
{
    const Letter letter = splitLetter(c);
    Shape shape;
    if (!findShape(font, letter.base, shape))
        return false;
    advance = shape.width + font.betweenChars();
    lift = 0;
    if (letter.mark == Mark::UpsideDown) {
        // ¿ and ¡: turned round inside the letter's own box
        rows.assign(shape.rows.size(), 0);
        for (size_t row = 0; row < shape.rows.size(); ++row) {
            for (int col = 0; col < shape.width; ++col) {
                if (shape.rows[row] & (1u << col))
                    rows[shape.rows.size() - 1 - row] |= 1u << (shape.width - 1 - col);
            }
        }
    } else if (letter.mark != Mark::None) {
        rows = markedRows(font, shape, letter.base, letter.mark, roomAbove, lift);
    } else {
        rows = shape.rows;
    }
    return true;
}

int drawLine(const Font& font, platform::IndexedFrame& frame, const std::string& text, int x, int y, int colour,
             int roomAbove, int maxBelow)
{
    for (const char32_t c : util::decodeUtf8(text)) {
        std::vector<uint32_t> rows;
        int advance = 0, lift = 0;
        if (!letterRows(font, c, roomAbove, rows, advance, lift))
            continue;
        if (maxBelow >= 0)
            fitBelow(rows, font.above() + lift, maxBelow);
        drawRows(font, frame, rows, x, y, colour, lift);
        x += advance;
    }
    return x;
}
} // namespace

int drawChar(const PrinceExe& exe, platform::IndexedFrame& frame, unsigned char c, int x, int y, int colour)
{
    const Font font(exe);
    if (!font.has(c))
        return 0;
    drawRows(font, frame, glyphRows(font, c), x, y, colour);
    return font.width(c);
}

int drawString(const PrinceExe& exe, platform::IndexedFrame& frame, const std::string& text, int x, int y,
               int colour, bool roomAbove)
{
    // Over the menu's lines: room for any mark
    return drawLine(Font(exe), frame, text, x, y, colour, roomAbove ? 8 : 0, -1);
}

void drawTextInRect(const PrinceExe& exe, platform::IndexedFrame& frame, const std::string& text,
                    const TextRect& rect, int vertical, int horizontal, int colour)
{
    const Font font(exe);
    const int lineWidth = textWidth(exe, text);
    const int height = font.above() + font.below();     // one line
    const int rectHeight = rect.bottom - rect.top;
    int top = rect.top;
    if (vertical > 0)
        top += rectHeight - height;
    else if (vertical == 0)
        top += (rectHeight + 1) / 2 - (height + 1) / 2;
    int x = rect.left;
    if (horizontal > 0)
        x = rect.right - lineWidth;
    else if (horizontal == 0)
        x = rect.left + (rect.right - rect.left) / 2 - lineWidth / 2;
    // The bottom line of the game ends below the screen (DS:10a8 reaches
    // row 202): its letters' tails would not be seen (the original's texts
    // have none). With tails the line goes up a row, the bar's free row
    // over it, and the letters lose a row of their body if they need it.
    // Without tails the row over the line (the bar's first one; the other
    // texts have space between their lines) takes the capitals' accents
    int baseline = top + font.above();
    const int screenBelow = platform::IndexedFrame::kHeight - baseline;
    int deepest = 0;
    for (const char32_t c : util::decodeUtf8(text)) {
        std::vector<uint32_t> rows;
        int advance = 0, lift = 0;
        if (letterRows(font, c, 0, rows, advance, lift))
            deepest = std::max(deepest, rowsBelow(rows, font.above() + lift));
    }
    int maxBelow = -1;
    int roomAbove = 1;
    if (deepest > screenBelow) {
        baseline -= 1;
        maxBelow = screenBelow + 1;
        roomAbove = 0;
    }
    drawLine(font, frame, text, x, baseline, colour, roomAbove, maxBelow);
}

} // namespace pop1dos
