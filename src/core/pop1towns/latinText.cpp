// The translations' letters in the FM Towns game (see latinText.h)

#include "core/pop1towns/latinText.h"

#include <algorithm>

#include "util/translation.h"
#include "util/utf8.h"

namespace pop1towns {

namespace {
struct OwnLatin {
    char32_t code;
    int width;
    std::array<uint16_t, 16> rows;
};
const OwnLatin kLetters[] = {
#include "core/pop1towns/townsLatin.inc"
};

const OwnLatin* findLetter(char32_t c)
{
    for (const OwnLatin& letter : kLetters)
        if (letter.code == c)
            return &letter;
    return nullptr;
}

// The Japanese signs a translation may use, by their Shift-JIS code
struct Sign {
    char32_t c;
    uint16_t shiftJis;
};
constexpr Sign kSigns[] = {{U'\u3000', 0x8140}, {U'\u30FB', 0x8145}, {U'\uFF1A', 0x8146}, {U'\u301C', 0x8160},
                           {U'\u2212', 0x817C}, {U'\u3010', 0x8179}, {U'\u3011', 0x817A}};

bool isOurs(char32_t c)
{
    return (c >= 0x20 && c < 0x100) || (c >= 0x400 && c < 0x500);
}

void putLetter(std::vector<uint8_t>& out, char32_t c)
{
    out.push_back(c >= 0x400 ? kCyrillic : kLatin);
    out.push_back(uint8_t(c & 0xff));
}

int widthOf(const std::vector<char32_t>& word)
{
    int width = 0;
    for (const char32_t c : word) {
        LatinGlyph glyph;
        if (latinGlyph(c, glyph))
            width += glyph.advance;
    }
    return width;
}
} // namespace

bool latinGlyph(char32_t code, LatinGlyph& glyph)
{
    glyph.rows.fill(0);
    if (code == ' ') {
        glyph.advance = kLatinSpace;
        return true;
    }
    // The font's own letter (the Cyrillic Ё and Й too), else the accented
    // one's letter with its mark
    const OwnLatin* own = findLetter(code);
    util::Letter letter{code, util::Mark::None};
    if (own == nullptr) {
        letter = util::splitLetter(code);
        own = findLetter(letter.base);
    }
    if (own == nullptr)
        return false;
    std::copy(own->rows.begin(), own->rows.end(), glyph.rows.begin() + kLatinAbove);
    glyph.advance = own->width + kLatinGap;
    if (letter.mark == util::Mark::None)
        return true;
    // The mark over the letter: two rows over a small letter (the i
    // without its dot), over the top of a capital
    auto& rows = glyph.rows;
    const auto dot = [&rows](int row, int x) {
        row += kLatinAbove;
        if (row >= 0 && row < int(rows.size()) && x >= 0 && x < 16)
            rows[size_t(row)] = uint16_t(rows[size_t(row)] | 0x8000 >> x);
    };
    const bool small = letter.base >= 'a' && letter.base <= 'z';
    const int top = small ? 2 : -1;
    const int x = own->width / 2;
    if (letter.base == 'i')
        for (size_t r = 0; r < 5 + kLatinAbove; ++r)
            rows[r] = 0;
    // A capital's mark lies on its top row: that row cleared under it
    if (!small && letter.mark != util::Mark::Cedilla && letter.mark != util::Mark::UpsideDown)
        rows[size_t(top + 1 + kLatinAbove)] = 0;
    switch (letter.mark) {
    case util::Mark::Acute:
        dot(top, x + 1);
        dot(top + 1, x);
        break;
    case util::Mark::Grave:
        dot(top, x - 1);
        dot(top + 1, x);
        break;
    case util::Mark::Circumflex:
        dot(top, x);
        dot(top + 1, x - 1);
        dot(top + 1, x + 1);
        break;
    case util::Mark::Diaeresis:
        dot(top + 1, x - 2);
        dot(top + 1, x + 2);
        break;
    case util::Mark::Tilde:
        for (const int dx : {-2, -1, 2})
            dot(top, x + dx);
        for (const int dx : {-3, 0, 1})
            dot(top + 1, x + dx);
        break;
    case util::Mark::Breve:
        dot(top, x - 2);
        dot(top, x + 2);
        for (const int dx : {-1, 0, 1})
            dot(top + 1, x + dx);
        break;
    case util::Mark::Cedilla:
        dot(14, x);
        dot(15, x - 1);
        break;
    case util::Mark::UpsideDown: {
        const auto turned = rows;
        for (size_t r = 0; r < 16; ++r)
            rows[r + kLatinAbove] = turned[15 - r + kLatinAbove];
        break;
    }
    case util::Mark::None:
        break;
    }
    return true;
}

int textWidth(const std::vector<uint8_t>& text, int& lines)
{
    int widest = 0;
    int x = 0;
    lines = 1;
    for (size_t k = 0; k < text.size() && text[k] != 0; ++k) {
        const uint8_t c = text[k];
        const uint8_t next = k + 1 < text.size() ? text[k + 1] : 0;
        if (c == 0x0d) {
            ++lines;
            x = 0;
        } else if (isOwnLetter(c)) {
            LatinGlyph glyph;
            if (latinGlyph(ownLetter(c, next), glyph))
                x += glyph.advance;
            ++k;
        } else if (c == kColumn) {
            x = next * 8;
            ++k;
        } else {
            x = (x + 7) & ~7;
            if (c == 0x1e || c == 0x1f) {
                x += 8;
            } else {
                x += 16;
                if ((c >= 0x81 && c < 0xa0) || (c >= 0xe0 && c < 0xfc))
                    ++k;
            }
        }
        widest = std::max(widest, x);
    }
    return widest;
}

std::vector<uint8_t> encodeText(const std::string& text)
{
    const std::vector<char32_t> chars = util::decodeUtf8(text);
    std::vector<uint8_t> out;
    for (size_t k = 0; k < chars.size(); ++k) {
        const char32_t c = chars[k];
        if (c == '|') {
            out.push_back(0x0d);
            continue;
        }
        if (c == '[') {
            int column = 0;
            size_t at = k + 1;
            while (at < chars.size() && chars[at] >= '0' && chars[at] <= '9')
                column = column * 10 + int(chars[at++] - '0');
            if (at < chars.size() && chars[at] == ']' && at > k + 1) {
                out.push_back(kColumn);
                out.push_back(uint8_t(column));
                k = at;
                continue;
            }
        }
        if (c == '{' && k + 2 < chars.size() && chars[k + 2] == '}' && chars[k + 1] < 0x80) {
            out.push_back(uint8_t(chars[k + 1]));
            k += 2;
            continue;
        }
        if (isOurs(c)) {
            putLetter(out, c);
            continue;
        }
        for (const Sign& sign : kSigns)
            if (sign.c == c) {
                out.push_back(uint8_t(sign.shiftJis >> 8));
                out.push_back(uint8_t(sign.shiftJis));
            }
    }
    out.push_back(0);
    return out;
}

std::vector<uint8_t> encodePage(const std::string& text, int width)
{
    constexpr int kIndent = 16;   // the original's wide space
    std::vector<uint8_t> out;
    const auto put = [&out](const std::vector<char32_t>& word) {
        for (const char32_t c : word)
            putLetter(out, c);
    };
    const auto endLine = [&out] {
        out.push_back(0x0d);
        out.push_back(0x0a);
    };
    const std::vector<char32_t> chars = util::decodeUtf8(text);
    size_t k = 0;
    while (k <= chars.size()) {
        // A paragraph: its words wrapped
        std::vector<std::vector<char32_t>> words(1);
        for (; k < chars.size() && chars[k] != '|'; ++k) {
            if (chars[k] == ' ') {
                if (!words.back().empty())
                    words.emplace_back();
            } else if (isOurs(chars[k])) {
                words.back().push_back(chars[k]);
            }
        }
        ++k;
        out.push_back(0x81);
        out.push_back(0x40);
        int x = kIndent;
        bool first = true;
        for (const std::vector<char32_t>& word : words) {
            if (word.empty())
                continue;
            const int w = widthOf(word);
            if (!first && x + kLatinSpace + w > width) {
                endLine();
                x = 0;
                first = true;
            }
            if (!first) {
                put({U' '});
                x += kLatinSpace;
            }
            put(word);
            x += w;
            first = false;
        }
        endLine();
    }
    out.push_back(0);
    out.push_back(0);
    return out;
}

} // namespace pop1towns
