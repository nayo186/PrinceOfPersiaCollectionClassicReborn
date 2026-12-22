#include "core/pop1dos/storyText.h"

#include <algorithm>
#include <iterator>
#include <vector>

#include "core/pop1dos/ownFont.h"
#include "core/pop1dos/translation.h"
#include "util/utf8.h"

namespace pop1dos {

namespace {
// Our own letters, in the style of the original pages (see the .inc files)
const char* const kBigFontText =
#include "core/pop1dos/storyFontBig.inc"
    ;
const char* const kSmallFontText =
#include "core/pop1dos/storyFontSmall.inc"
    ;

using Glyph = OwnGlyph;
using Font = OwnFont;

const Font& bigFont()
{
    static const Font font = [] {
        Font f;
        parseOwnFont(kBigFontText, f);
        return f;
    }();
    return font;
}

const Font& smallFont()
{
    static const Font font = [] {
        Font f;
        parseOwnFont(kSmallFontText, f);
        return f;
    }();
    return font;
}

// How a text is written: with which letters, and as the title's signs
// (colour 15 with an outline of colour 0) or as the story's pages (1 bit)
struct Style {
    const Font* font;
    bool sign;
    int thick;          // the strokes' width, for the accents
};

constexpr int kPalace = 0;
constexpr int kPresents = 1;
constexpr int kGameBy = 2;
// Where the signs are drawn over the palace (show_title, 1000:19b8)
constexpr int kSignX = 0x60;
constexpr int kPresentsY = 0x6A;
constexpr int kGameByY = 0x7A;

// A letter ready to be placed: its pixels (-1 where it has none, 0 outline,
// more ink), the row of its baseline and its ink's columns
struct Cell {
    int width = 0;
    int height = 0;
    int base = 0;
    int inkLeft = 0;
    int inkRight = 0;
    std::vector<int> pixels;
    int& at(int x, int y) { return pixels[size_t(y * width + x)]; }
    int get(int x, int y) const { return pixels[size_t(y * width + x)]; }
};

// The original pictures, kept before they are replaced
struct Sources {
    std::vector<Image> story;
    std::vector<Image> palace;
};

// The first row with ink (not outline)
int inkTop(const Cell& cell)
{
    for (int y = 0; y < cell.height; ++y) {
        for (int x = 0; x < cell.width; ++x) {
            if (cell.get(x, y) > 0)
                return y;
        }
    }
    return cell.height;
}

// Grows the cell by `rows` at the top
void growUp(Cell& cell, int rows)
{
    std::vector<int> pixels(size_t(cell.width * rows), -1);
    pixels.insert(pixels.end(), cell.pixels.begin(), cell.pixels.end());
    cell.pixels = std::move(pixels);
    cell.height += rows;
    cell.base += rows;
}

// The letter's glyph as a cell of ink 1, with a free dot around it
Cell glyphCell(const Font& font, const Glyph& glyph)
{
    Cell cell;
    cell.width = glyph.width + 2;
    cell.height = font.above + font.below + 3;
    cell.base = font.above + 1;
    cell.inkLeft = 1;
    cell.inkRight = glyph.width + 1;
    cell.pixels.assign(size_t(cell.width * cell.height), -1);
    for (size_t r = 0; r < glyph.rows.size(); ++r) {
        const int y = 1 + glyph.first + int(r);
        for (size_t x = 0; x < glyph.rows[r].size() && y < cell.height; ++x) {
            if (glyph.rows[r][x] == '#')
                cell.at(1 + int(x), y) = 1;
        }
    }
    return cell;
}

// The i without its dot (under an accent): its top rows cleared down to the
// first empty one
void removeDot(Cell& cell)
{
    int y = inkTop(cell);
    for (; y < cell.height; ++y) {
        bool any = false;
        for (int x = 0; x < cell.width; ++x) {
            if (cell.get(x, y) > 0) {
                any = true;
                cell.at(x, y) = -1;
            }
        }
        if (!any)
            break;
    }
}

// Turned round inside its ink's rows (¿ and ¡ from ? and !)
void turnRound(Cell& cell)
{
    const int top = inkTop(cell);
    int bottom = top;
    for (int y = top; y < cell.height; ++y) {
        for (int x = 0; x < cell.width; ++x) {
            if (cell.get(x, y) > 0)
                bottom = y;
        }
    }
    const Cell before = cell;
    for (int y = top; y <= bottom; ++y) {
        for (int x = 0; x < cell.width; ++x)
            cell.at(x, y) = before.get(cell.width - 1 - x, top + bottom - y);
    }
}

// Draws a mark over the letter, a row above its ink, as thick as the font's
// strokes
void addMark(Cell& cell, Mark mark, int thick)
{
    if (mark == Mark::None || mark == Mark::UpsideDown)
        return;
    if (mark == Mark::Cedilla) {
        // A hook under the letter's foot, in the middle
        const int middle = cell.inkLeft + (cell.inkRight - cell.inkLeft) / 2;
        const std::vector<std::vector<int>> hook =
            thick >= 3 ? std::vector<std::vector<int>>{{0, 1}, {1, 2}, {-1, 0, 1}}
                       : std::vector<std::vector<int>>{{0}, {0, 1}, {-1, 0}};
        for (size_t r = 0; r < hook.size(); ++r) {
            for (const int dx : hook[r]) {
                const int x = middle + dx, y = cell.base + 1 + int(r);
                if (x >= 0 && x < cell.width && y < cell.height)
                    cell.at(x, y) = 1;
            }
        }
        return;
    }
    const int need = thick + 2 - inkTop(cell);
    if (need > 0)
        growUp(cell, need);
    const int bottom = inkTop(cell) - 2;      // the mark's lowest row
    const int inkWidth = cell.inkRight - cell.inkLeft;
    const int middle = cell.inkLeft + inkWidth / 2;
    auto plot = [&](int x, int y) {
        if (x >= 0 && y >= 0 && x < cell.width && y < cell.height)
            cell.at(x, y) = 1;
    };
    // A stroke rising to the right (acute) or to the left (grave): each row
    // `thick` wide, one column further for each row up
    auto slant = [&](int startX, int direction) {
        for (int r = 0; r < thick; ++r) {
            for (int k = 0; k < thick; ++k)
                plot(startX + r * direction + k, bottom - r);
        }
    };
    switch (mark) {
    case Mark::Acute:
        slant(middle - thick / 2 - 1, 1);
        break;
    case Mark::Grave:
        slant(middle - thick / 2 + 1, -1);
        break;
    case Mark::Circumflex:
        for (int r = 0; r < thick; ++r) {
            for (int k = 0; k < 2; ++k) {
                plot(middle - thick + r + k, bottom - r);
                plot(middle + thick - r - k, bottom - r);
            }
        }
        break;
    case Mark::Tilde:
        for (int x = 0; x < inkWidth; ++x) {
            const int part = x * 4 / std::max(inkWidth, 1);
            const int y = part % 2 == 1 ? bottom - 1 : bottom;
            for (int r = 0; r < thick - 1; ++r)
                plot(cell.inkLeft + x, y - r);
        }
        break;
    case Mark::Breve:
        // A small cup: its ends a row higher than its middle
        for (int x = cell.inkLeft + 2; x < cell.inkRight - 2; ++x)
            plot(x, bottom);
        for (int k = 0; k < thick - 1; ++k) {
            plot(cell.inkLeft + 1 + k, bottom - 1);
            plot(cell.inkRight - 2 - k, bottom - 1);
        }
        break;
    case Mark::Diaeresis: {
        // Two dots as wide as the strokes, at least 2x2 so that they show
        // in the small letters
        const int wide = std::max(2, thick), high = std::max(2, thick - 1);
        for (int r = 0; r < high; ++r) {
            for (int k = 0; k < wide; ++k) {
                plot(cell.inkLeft + k, bottom - r);
                plot(cell.inkRight - 1 - k, bottom - r);
            }
        }
        break;
    }
    default:
        break;
    }
}

// For the signs: ink of colour 15 and an outline of colour 0 around it
void addOutline(Cell& cell)
{
    const Cell ink = cell;
    for (int y = 0; y < cell.height; ++y) {
        for (int x = 0; x < cell.width; ++x) {
            if (ink.get(x, y) > 0) {
                cell.at(x, y) = 15;
                continue;
            }
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx, ny = y + dy;
                    if (nx >= 0 && ny >= 0 && nx < cell.width && ny < cell.height && ink.get(nx, ny) > 0)
                        cell.at(x, y) = 0;
                }
            }
        }
    }
}

// The font's letter, or (Cyrillic) the Latin one of the same shape
const Glyph* findGlyph(const Font& font, char32_t c)
{
    if (const Glyph* glyph = font.find(c))
        return glyph;
    const char32_t twin = latinTwin(c);
    return twin ? font.find(twin) : nullptr;
}

// The letter as our font writes it: its own, the other case's if it has
// only that one; with its accent, or turned round for ¿ and ¡
bool makeCell(const Style& style, char32_t c, Cell& cell)
{
    const Letter letter = splitLetter(c);
    const Glyph* glyph = findGlyph(*style.font, letter.base);
    if (!glyph)
        glyph = findGlyph(*style.font, upperCase(letter.base));
    if (!glyph)
        glyph = findGlyph(*style.font, lowerCase(letter.base));
    if (!glyph)
        return false;
    cell = glyphCell(*style.font, *glyph);
    if (letter.mark == Mark::UpsideDown)
        turnRound(cell);
    if (letter.base == U'i' && letter.mark != Mark::None && letter.mark != Mark::UpsideDown
        && letter.mark != Mark::Cedilla)
        removeDot(cell);
    addMark(cell, letter.mark, style.thick);
    if (style.sign)
        addOutline(cell);
    return true;
}

// A word of letters, side by side
struct Word {
    std::vector<Cell> cells;
    int width = 0;
};

Word makeWord(const Style& style, const std::vector<char32_t>& text, std::string& missing)
{
    Word word;
    for (const char32_t c : text) {
        Cell cell;
        if (!makeCell(style, c, cell)) {
            const std::string name = util::encodeUtf8(c);
            if (missing.find(name) == std::string::npos)
                missing += name;
            continue;
        }
        if (!word.cells.empty())
            word.width += style.font->gap;
        word.width += cell.inkRight - cell.inkLeft;
        word.cells.push_back(std::move(cell));
    }
    return word;
}

// Puts the letters of a word with its ink starting at x and its baseline at
// y; the outlines first, so that they never cover a letter beside them
void placeWord(const Style& style, const Word& word, int x, int y, Image& image)
{
    for (int pass = 0; pass < 2; ++pass) {
        int pen = x;
        for (const Cell& cell : word.cells) {
            const int left = pen - cell.inkLeft, top = y - cell.base;
            for (int cy = 0; cy < cell.height; ++cy) {
                for (int cx = 0; cx < cell.width; ++cx) {
                    const int v = cell.get(cx, cy);
                    if (v < 0 || (pass == 0) != (v == 0))
                        continue;
                    const int ix = left + cx, iy = top + cy;
                    if (ix >= 0 && iy >= 0 && ix < image.width && iy < image.height)
                        image.pixels[size_t(iy * image.width + ix)] = uint8_t(v);
                }
            }
            pen += cell.inkRight - cell.inkLeft + style.font->gap;
        }
    }
}

// The words of a text and the line breaks ('|')
std::vector<std::vector<std::vector<char32_t>>> splitText(const std::string& text)
{
    std::vector<std::vector<std::vector<char32_t>>> lines(1);
    std::vector<char32_t> word;
    auto endWord = [&] {
        if (!word.empty())
            lines.back().push_back(word);
        word.clear();
    };
    for (const char32_t c : util::decodeUtf8(text)) {
        if (c == U' ') {
            endWord();
        } else if (c == U'|') {
            endWord();
            lines.emplace_back();
        } else {
            word.push_back(c);
        }
    }
    endWord();
    return lines;
}

// A page of the story as the original lays it out
struct PageLayout {
    int picture;
    bool big;           // the big letters (pages 1 and 2) or the small ones
    int firstBase;      // the first line's baseline
    int lineStep;       // from a baseline to the next
    int left;           // where the lines start
    int capLines;       // lines beside the big first letter
    int capLeft;        // where those start, beside the original one
    char capLetter;     // the original's big first letter (its box: capRight, capBottom)
    int capRight;
    int capBottom;
    int capX;           // where a big first letter of ours starts
    int capScale;       // ours: our capital this many times bigger
};

// Measured on TITLE.DAT: lines, margins and the big first letter's box
constexpr PageLayout kPage1{1, true, 13, 20, 16, 2, 39, 'i', 36, 40, 13, 3};
constexpr PageLayout kPage2{2, true, 10, 21, 15, 2, 73, 'm', 70, 38, 13, 3};
constexpr PageLayout kVictory{3, false, 14, 17, 10, 3, 55, 't', 52, 54, 12, 5};

Image writePage(const Sources& sources, const PageLayout& page, const std::string& text, std::string& missing)
{
    const Image& original = sources.story[size_t(page.picture)];
    const Font& font = page.big ? bigFont() : smallFont();
    const Style style{&font, false, page.big ? 3 : 2};
    auto lines = splitText(text);
    // The big first letter: the original's if the text starts with it, else
    // our capital made bigger (Latin or Cyrillic, without accents)
    bool originalCap = false;
    const Glyph* ownCap = nullptr;
    if (!lines.empty() && !lines[0].empty() && !lines[0][0].empty()) {
        const char32_t first = lines[0][0][0];
        const char32_t lower = lowerCase(first);
        const char32_t upper = upperCase(first);
        originalCap = lower == char32_t(static_cast<unsigned char>(page.capLetter));
        if (!originalCap && upper != lower)
            ownCap = findGlyph(font, upper);
        if (originalCap || ownCap) {
            lines[0][0].erase(lines[0][0].begin());
            if (lines[0][0].empty())
                lines[0].erase(lines[0].begin());
        }
    }
    const bool cap = originalCap || ownCap;
    // Ours: its foot on the baseline of its last line, the text beside it;
    // all the lines go down if it does not fit above
    int shift = 0, capLeft = page.capLeft, capTop = 0;
    if (ownCap) {
        const int bottom = page.firstBase + (page.capLines - 1) * page.lineStep;
        capTop = bottom + 1 - (ownCap->first + int(ownCap->rows.size())) * page.capScale;
        if (capTop < 1) {
            shift = 1 - capTop;
            capTop = 1;
        }
        capTop += ownCap->first * page.capScale;
        capLeft = page.capX + ownCap->width * page.capScale + font.space;
    }
    const int right = original.width - 2;
    // Words to lines: as many as fit (each break of the text a new line)
    struct Placed {
        Word word;
        int x;
        int line;
    };
    std::vector<Placed> placed;
    int line = 0;
    for (size_t l = 0; l < lines.size(); ++l) {
        if (l > 0)
            ++line;
        int x = -1;
        for (const auto& text : lines[l]) {
            Word word = makeWord(style, text, missing);
            const int start = cap && line < page.capLines ? capLeft : page.left;
            if (x < 0) {
                x = start;
            } else if (x + font.space + word.width > right) {
                ++line;
                x = cap && line < page.capLines ? capLeft : page.left;
            } else {
                x += font.space;
            }
            placed.push_back({std::move(word), x, line});
            x += placed.back().word.width;
        }
    }
    const int lineCount = line + 1;
    const int lastBottom = shift + page.firstBase + (lineCount - 1) * page.lineStep + font.below + 1;
    Image image;
    image.width = original.width;
    image.height = std::max(original.height, lastBottom);
    image.depth = original.depth;
    image.pixels.assign(size_t(image.width * image.height), 0);
    if (originalCap) {
        for (int y = 0; y < page.capBottom && y < original.height; ++y) {
            for (int x = 0; x < page.capRight; ++x)
                image.pixels[size_t(y * image.width + x)] = original.pixels[size_t(y * original.width + x)];
        }
    }
    if (ownCap) {
        for (size_t r = 0; r < ownCap->rows.size(); ++r) {
            for (size_t c = 0; c < ownCap->rows[r].size(); ++c) {
                if (ownCap->rows[r][c] != '#')
                    continue;
                for (int dy = 0; dy < page.capScale; ++dy) {
                    for (int dx = 0; dx < page.capScale; ++dx) {
                        const int x = page.capX + int(c) * page.capScale + dx;
                        const int y = capTop + int(r) * page.capScale + dy;
                        if (x < image.width && y < image.height)
                            image.pixels[size_t(y * image.width + x)] = 1;
                    }
                }
            }
        }
    }
    for (const Placed& p : placed)
        placeWord(style, p.word, p.x, shift + page.firstBase + p.line * page.lineStep, image);
    return image;
}

// The credits: a line for each job, "job / names", the names in a column
// (as the original's, which starts them all at the same place). The lines'
// baselines are those of the original's page: each line's top + 8.
constexpr int kCreditBases13[] = {8, 26, 40, 54, 72, 86, 103, 121, 139};
constexpr int kCreditBases10[] = {8, 28, 42, 56, 76, 96, 116, 136};

Image writeCredits(const Sources& sources, const std::string& text, bool v10, std::string& missing)
{
    constexpr int kPicture = 4;
    const int* const kBasesBegin = v10 ? std::begin(kCreditBases10) : std::begin(kCreditBases13);
    const size_t kBasesCount = v10 ? std::size(kCreditBases10) : std::size(kCreditBases13);
    constexpr int kMaxWidth = 272;
    const Image& original = sources.story[kPicture];
    const Style style{&smallFont(), false, 2};
    const int space = style.font->space;
    struct Line {
        std::vector<Word> job, names;
        int jobWidth = 0, namesWidth = 0;
    };
    std::vector<Line> lines;
    std::string rest = text;
    while (true) {
        const size_t bar = rest.find('|');
        const std::string part = rest.substr(0, bar);
        Line line;
        const size_t slash = part.find('/');
        const std::string job = slash == std::string::npos ? std::string() : part.substr(0, slash);
        const std::string names = slash == std::string::npos ? part : part.substr(slash + 1);
        auto add = [&](const std::string& words, std::vector<Word>& out, int& width) {
            const auto split = splitText(words);
            for (const auto& w : split[0]) {
                if (!out.empty())
                    width += space;
                out.push_back(makeWord(style, w, missing));
                width += out.back().width;
            }
        };
        add(job, line.job, line.jobWidth);
        add(names, line.names, line.namesWidth);
        lines.push_back(std::move(line));
        if (bar == std::string::npos)
            break;
        rest = rest.substr(bar + 1);
    }
    int jobs = 0, names = 0;
    for (const Line& line : lines) {
        jobs = std::max(jobs, line.jobWidth);
        names = std::max(names, line.namesWidth);
    }
    const int column = jobs > 0 ? jobs + space : 0;
    auto baseOf = [&](size_t i) {
        return i < kBasesCount ? kBasesBegin[i] : kBasesBegin[kBasesCount - 1] + int(i - kBasesCount + 1) * 18;
    };
    Image image;
    image.width = std::min(std::max(original.width, column + names + 2), kMaxWidth);
    image.depth = original.depth;
    image.height = std::max(original.height, baseOf(lines.size() - 1) + smallFont().below + 1);
    image.pixels.assign(size_t(image.width * image.height), 0);
    const int offset = std::max(0, (image.width - column - names) / 2);
    for (size_t i = 0; i < lines.size(); ++i) {
        int x = offset + column - space - lines[i].jobWidth;
        for (const Word& w : lines[i].job) {
            placeWord(style, w, x, baseOf(i), image);
            x += w.width + space;
        }
        x = offset + column;
        for (const Word& w : lines[i].names) {
            placeWord(style, w, x, baseOf(i), image);
            x += w.width + space;
        }
    }
    return image;
}

// A sign of the title with one of its lines written again over the
// palace's background: `top` to `bottom` are the line's rows, `base` its
// baseline; the new text is centred where the old one was
Image rewriteSign(const Sources& sources, int picture, int signY, int top, int bottom, int base,
                  const std::string& text, std::string& missing)
{
    const Image& original = sources.palace[size_t(picture)];
    const Image& palace = sources.palace[kPalace];
    const Style style{&smallFont(), true, 2};
    Image image = original;
    int inkLeft = image.width, inkRight = 0;
    for (int y = top; y < bottom; ++y) {
        for (int x = 0; x < image.width; ++x) {
            if (original.pixels[size_t(y * image.width + x)] == 15) {
                inkLeft = std::min(inkLeft, x);
                inkRight = std::max(inkRight, x + 1);
            }
            const int px = kSignX + x, py = signY + y;
            image.pixels[size_t(y * image.width + x)] =
                px < palace.width && py < palace.height ? palace.pixels[size_t(py * palace.width + px)] : 0;
        }
    }
    std::vector<Word> words;
    int width = 0;
    const auto split = splitText(text);
    for (const auto& w : split[0]) {
        if (!words.empty())
            width += style.font->space;
        words.push_back(makeWord(style, w, missing));
        width += words.back().width;
    }
    // Only the rows of this line change
    Image line = image;
    int x = std::max(1, (inkLeft + inkRight) / 2 - width / 2);
    for (const Word& w : words) {
        placeWord(style, w, x, base, line);
        x += w.width + style.font->space;
    }
    for (int y = top; y < bottom; ++y) {
        for (int xx = 0; xx < image.width; ++xx)
            image.pixels[size_t(y * image.width + xx)] = line.pixels[size_t(y * image.width + xx)];
    }
    return image;
}
} // namespace

std::string translateTitleImages(ImageSet& story, ImageSet& palace, bool v10)
{
    const Translation& t = translation();
    if (story.images.size() < 5 || palace.images.size() < 3)
        return std::string();
    const Sources sources{story.images, palace.images};
    std::string missing;
    if (const std::string* text = t.find("story1"))
        story.images[size_t(kPage1.picture)] = writePage(sources, kPage1, *text, missing);
    if (const std::string* text = t.find("story2"))
        story.images[size_t(kPage2.picture)] = writePage(sources, kPage2, *text, missing);
    if (const std::string* text = t.find("victory"))
        story.images[size_t(kVictory.picture)] = writePage(sources, kVictory, *text, missing);
    if (const std::string* text = t.find(v10 ? "credits10" : "credits"))
        story.images[4] = writeCredits(sources, *text, v10, missing);
    if (const std::string* text = t.find("presents"))
        palace.images[kPresents] = rewriteSign(sources, kPresents, kPresentsY, 33, 47, 42, *text, missing);
    if (const std::string* text = t.find("gameBy"))
        palace.images[kGameBy] = rewriteSign(sources, kGameBy, kGameByY, 0, 17, 12, *text, missing);
    return missing;
}

} // namespace pop1dos
