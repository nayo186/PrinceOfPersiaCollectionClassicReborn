// The game's fonts (see font.h)
//
// FONT: first and last character (a byte each), then words: the height
// above the baseline, below it, the space between lines, the space after
// each letter (-2 in the scenes' fonts), and the offset of each letter from
// the start. A letter: its height, width and a word of flags, then its rows
// of one bit a pixel.

#include "core/pop2dos/font.h"

namespace pop2dos {

namespace {
int word(const std::vector<uint8_t>& data, size_t at)
{
    return int16_t(data[at] | data[at + 1] << 8);
}
} // namespace

bool Font::load(const std::vector<uint8_t>& data)
{
    letters_.clear();
    if (data.size() < 10)
        return false;
    first_ = data[0];
    const int last = data[1];
    above_ = word(data, 2);
    below_ = word(data, 4);
    lineSpace_ = word(data, 6);
    letterSpace_ = word(data, 8);
    if (last < first_ || data.size() < 10 + size_t(last - first_ + 1) * 2)
        return false;
    for (int c = first_; c <= last; ++c) {
        const size_t at = size_t(uint16_t(word(data, 10 + size_t(c - first_) * 2)));
        Letter letter;
        if (at + 6 > data.size())
            return false;
        letter.height = word(data, at);
        letter.width = word(data, at + 2);
        const size_t size = size_t((letter.width + 7) / 8) * size_t(letter.height);
        if (letter.height < 0 || letter.width < 0 || at + 6 + size > data.size())
            return false;
        letter.rows.assign(data.begin() + std::ptrdiff_t(at + 6), data.begin() + std::ptrdiff_t(at + 6 + size));
        letters_.push_back(std::move(letter));
    }
    return true;
}

const Font::Letter* Font::letter(char c) const
{
    const int code = static_cast<unsigned char>(c);
    if (code < first_ || code >= first_ + int(letters_.size()))
        return nullptr;
    return &letters_[size_t(code - first_)];
}

int Font::width(const std::string& text) const
{
    int total = 0;
    for (const char c : text)
        if (const Letter* l = letter(c))
            total += l->width + letterSpace_;
    return total;
}

void Font::draw(Canvas& canvas, const std::string& text, int top, int left, uint8_t colour) const
{
    int x = left;
    for (const char c : text) {
        const Letter* l = letter(c);
        if (!l)
            continue;
        const int stride = (l->width + 7) / 8;
        for (int row = 0; row < l->height; ++row)
            for (int column = 0; column < l->width; ++column)
                if (l->rows[size_t(row * stride + column / 8)] & (0x80 >> (column % 8)) &&
                    canvas.inside(x + column, top + row))
                    canvas.at(x + column, top + row) = colour;
        x += l->width + letterSpace_;
    }
}

} // namespace pop2dos
