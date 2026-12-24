// Our own letters for Prince of Persia 2 (see ownFont.h)

#include "core/pop2dos/ownFont.h"

#include <algorithm>
#include <sstream>

#include "util/translation.h"
#include "util/utf8.h"

namespace pop2dos {

namespace {
const char* const kSceneFont =
#include "core/pop2dos/sceneFont.inc"
    ;
const char* const kBarFont =
#include "core/pop2dos/barFont.inc"
    ;
const char* const kCapitalFont =
#include "core/pop2dos/capitalFont.inc"
    ;

// The colours of the big first letters, as the original's pictures have
// them (and the scenes' letters: 2e0e's 0x0E, 0x0F and the shadow 0)
constexpr uint8_t kCapitalInk = 0x0E;
constexpr uint8_t kCapitalLight = 0x0F;
constexpr uint8_t kCapitalShadow = 0x00;

// The quotes and apostrophes of the translations, as our fonts have them
char32_t plainLetter(char32_t c)
{
    switch (c) {
    case U'\u2019':
    case U'\u2018': return U'\'';
    case U'\u2013':
    case U'\u2014': return U'-';
    default: return c;
    }
}
} // namespace

bool OwnFont::parse(const char* text)
{
    std::istringstream in(text);
    std::string line;
    Glyph* glyph = nullptr;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (line.compare(0, 2, "//") == 0)
            continue;
        if (line.empty()) {
            glyph = nullptr;
        } else if (line.compare(0, 2, "= ") == 0) {
            const std::vector<char32_t> rest = util::decodeUtf8(line.substr(2));
            if (rest.empty())
                continue;
            glyph = &glyphs_[rest[0]];
            *glyph = Glyph();
            std::string number;
            for (size_t i = 1; i < rest.size(); ++i)
                if (rest[i] >= U'0' && rest[i] <= U'9')
                    number += char(rest[i]);
            glyph->first = number.empty() ? 0 : std::stoi(number);
        } else if (glyph && line.find_first_not_of("#.") == std::string::npos) {
            glyph->rows.push_back(line);
            glyph->width = std::max(glyph->width, int(line.size()));
        } else {
            std::istringstream words(line);
            std::string key;
            int value = 0;
            words >> key >> value;
            if (key == "above")
                above_ = value;
            else if (key == "below")
                below_ = value;
            else if (key == "lines")
                lineSpace_ = value;
            else if (key == "space")
                space_ = value;
            else if (key == "gap")
                gap_ = value;
            else if (key == "thick")
                thick_ = value;
        }
    }
    return !glyphs_.empty();
}

bool OwnFont::Letter::ink(int x, int y) const
{
    const int row = y - top;
    if (x < 0 || row < 0 || row >= int(rows.size()) || x >= int(rows[size_t(row)].size()))
        return false;
    return rows[size_t(row)][size_t(x)] == '#';
}

const OwnFont::Glyph* OwnFont::findGlyph(char32_t c) const
{
    auto found = glyphs_.find(c);
    if (found == glyphs_.end()) {
        // (Cyrillic) the Latin letter of its shape, or the other case's (the
        // small font has capitals only)
        const char32_t others[] = {util::latinTwin(c), util::upperCase(c), util::latinTwin(util::upperCase(c)),
                                   util::lowerCase(c)};
        for (const char32_t other : others)
            if (other != 0 && (found = glyphs_.find(other)) != glyphs_.end())
                break;
    }
    return found == glyphs_.end() ? nullptr : &found->second;
}

const OwnFont::Letter* OwnFont::letter(char32_t c) const
{
    c = plainLetter(c);
    const auto made = letters_.find(c);
    if (made != letters_.end())
        return made->second.width > 0 ? &made->second : nullptr;
    Letter& out = letters_[c];
    const util::Letter split = util::splitLetter(c);
    const Glyph* glyph = findGlyph(split.base);
    if (glyph == nullptr)
        return nullptr;
    out.top = glyph->first;
    out.width = glyph->width;
    out.rows = glyph->rows;
    for (std::string& row : out.rows)
        row.resize(size_t(out.width), '.');
    auto inkTop = [&]() {
        for (size_t r = 0; r < out.rows.size(); ++r)
            if (out.rows[r].find('#') != std::string::npos)
                return int(r);
        return int(out.rows.size());
    };
    auto addRowsAbove = [&](int count) {
        out.rows.insert(out.rows.begin(), size_t(count), std::string(size_t(out.width), '.'));
        out.top -= count;
    };
    auto plot = [&](int x, int y) {   // y from the letter's first row
        if (x >= 0 && x < out.width && y >= 0 && y < int(out.rows.size()))
            out.rows[size_t(y)][size_t(x)] = '#';
    };
    if (split.mark == util::Mark::UpsideDown) {
        // ? and ! turned round inside their ink's rows (¿ and ¡), below the
        // baseline as far as they rise above the x-height
        std::vector<std::string> turned(out.rows.rbegin(), out.rows.rend());
        for (std::string& row : turned)
            std::reverse(row.begin(), row.end());
        out.rows = turned;
        const int rows = int(out.rows.size());
        out.top = above_ - rows + std::min(below_, rows / 3);
        return &out;
    }
    // The i and j lose their dot under a mark
    if ((split.base == U'i' || split.base == U'j') && split.mark != util::Mark::None &&
        split.mark != util::Mark::Cedilla) {
        int r = inkTop();
        for (; r < int(out.rows.size()) && out.rows[size_t(r)].find('#') != std::string::npos; ++r)
            out.rows[size_t(r)].assign(size_t(out.width), '.');
    }
    // The ink's columns
    int inkLeft = out.width, inkRight = 0;
    for (const std::string& row : out.rows)
        for (int x = 0; x < out.width; ++x)
            if (row[size_t(x)] == '#') {
                inkLeft = std::min(inkLeft, x);
                inkRight = std::max(inkRight, x + 1);
            }
    if (inkRight <= inkLeft)
        return &out;
    const int middle = inkLeft + (inkRight - inkLeft) / 2;
    const int thick = thick_;
    if (split.mark == util::Mark::Cedilla) {
        // A hook under the letter's foot, in the middle
        const int base = above_ - out.top;   // the first row under the baseline
        while (int(out.rows.size()) < base + 3)
            out.rows.emplace_back(size_t(out.width), '.');
        plot(middle, base);
        plot(middle, base + 1);
        plot(middle + 1, base + 1);
        plot(middle - 1, base + 2);
        plot(middle, base + 2);
        return &out;
    }
    if (split.mark == util::Mark::None)
        return &out;
    // The marks over the ink: `rise` rows high, `space` rows over it. The
    // small font's are a row high (its bar has room for two rows only); its
    // circumflex and tilde two, touching the letter
    const bool small = thick == 1;
    int rise = thick + 1, space = 1;
    if (split.mark == util::Mark::Diaeresis || split.mark == util::Mark::Breve)
        rise = 2;
    if (split.mark == util::Mark::Tilde)
        rise = 2;
    if (small) {
        rise = 1;
        if (split.mark == util::Mark::Tilde || split.mark == util::Mark::Circumflex ||
            split.mark == util::Mark::Breve) {
            rise = 2;
            space = 0;
        }
    }
    const int need = rise + space - inkTop();
    if (need > 0)
        addRowsAbove(need);
    const int bottom = inkTop() - 1 - space;   // the mark's lowest row
    switch (split.mark) {
    case util::Mark::Acute:
        if (small) {
            plot(middle, bottom);
            plot(middle + 1, bottom);
            break;
        }
        for (int r = 0; r < rise; ++r)
            for (int k = 0; k < thick; ++k)
                plot(middle - 1 + r + k, bottom - r);
        break;
    case util::Mark::Grave:
        if (small) {
            plot(middle - 1, bottom);
            plot(middle, bottom);
            break;
        }
        for (int r = 0; r < rise; ++r)
            for (int k = 0; k < thick; ++k)
                plot(middle + 1 - r + k, bottom - r);
        break;
    case util::Mark::Circumflex:
        if (small) {
            plot(middle - 1, bottom);
            plot(middle + 1, bottom);
            plot(middle, bottom - 1);
            break;
        }
        for (int r = 0; r < rise; ++r)
            for (int k = 0; k < thick; ++k) {
                plot(middle - rise + 1 + r + k - (thick - 1), bottom - r);
                plot(middle + rise - 1 - r - k + (thick > 1 ? 1 : 0), bottom - r);
            }
        break;
    case util::Mark::Tilde: {
        // A wave over the ink: up, then down
        if (small) {
            const int left = middle - 2;
            plot(left, bottom);
            plot(left + 1, bottom - 1);
            plot(left + 2, bottom - 1);
            plot(left + 3, bottom);
            plot(left + 4, bottom - 1);
            break;
        }
        const int width = std::max(4, std::min(inkRight - inkLeft, 7));
        const int left = middle - width / 2;
        for (int x = 0; x < width; ++x) {
            const bool high = (x * 4 / width) % 2 == 1;
            plot(left + x, high ? bottom - 1 : bottom);
        }
        for (int x = 1; x < width - 1; ++x) {
            const bool high = (x * 4 / width) % 2 == 1;
            plot(left + x, high ? bottom : bottom - 1);
        }
        break;
    }
    case util::Mark::Breve:
        for (int x = inkLeft + 1; x < inkRight - 1; ++x)
            plot(x, bottom);
        plot(inkLeft, bottom - 1);
        plot(inkRight - 1, bottom - 1);
        break;
    case util::Mark::Diaeresis: {
        // Two dots as wide as the strokes, apart
        const int dot = thick;
        const int gap = std::max(1, (inkRight - inkLeft) - 2 * dot - 2);
        const int left = middle - (2 * dot + gap) / 2;
        for (int r = 0; r < std::min(dot, rise); ++r)
            for (int k = 0; k < dot; ++k) {
                plot(left + k, bottom - r);
                plot(left + dot + gap + k, bottom - r);
            }
        break;
    }
    default:
        break;
    }
    return &out;
}

template <typename Each>
void OwnFont::walk(const std::string& text, int left, Each each) const
{
    int x = left;
    for (const char32_t c : util::decodeUtf8(text)) {
        if (c == U' ') {
            x += space_;
            continue;
        }
        const Letter* l = letter(c);
        if (l == nullptr)
            continue;
        each(*l, x);
        x += l->width + gap_;
    }
}

int OwnFont::width(const std::string& text) const
{
    int x = 0;
    for (const char32_t c : util::decodeUtf8(text)) {
        if (c == U' ')
            x += space_;
        else if (const Letter* l = letter(c))
            x += l->width + gap_;
    }
    return x;
}

bool OwnFont::canWrite(const std::string& text) const
{
    for (const char32_t c : util::decodeUtf8(text))
        if (c != U' ' && c != U'\r' && letter(c) == nullptr)
            return false;
    return true;
}

void OwnFont::draw(Canvas& canvas, const std::string& text, int top, int left, uint8_t colour) const
{
    walk(text, left, [&](const Letter& l, int x) {
        for (size_t r = 0; r < l.rows.size(); ++r)
            for (int column = 0; column < l.width; ++column)
                if (l.rows[r][size_t(column)] == '#' && canvas.inside(x + column, top + l.top + int(r)))
                    canvas.at(x + column, top + l.top + int(r)) = colour;
    });
}

void OwnFont::drawHighlight(Canvas& canvas, const std::string& text, int top, int left, uint8_t colour) const
{
    // The point right of the ink, and the one under a stroke's end that
    // leans right (as FONT 11 has them)
    walk(text, left, [&](const Letter& l, int x) {
        const int lastRow = l.top + int(l.rows.size());
        for (int y = l.top; y <= lastRow; ++y)
            for (int column = 0; column <= l.width; ++column) {
                if (l.ink(column, y))
                    continue;
                const bool light =
                    l.ink(column - 1, y) || (l.ink(column - 1, y - 1) && !l.ink(column, y - 1));
                if (light && canvas.inside(x + column, top + y))
                    canvas.at(x + column, top + y) = colour;
            }
    });
}

int OwnFont::capitalWidth(char32_t c) const
{
    const Letter* l = letter(c);
    return l ? l->width + 1 : 0;
}

bool OwnFont::drawCapital(Canvas& canvas, char32_t c, int top, int left) const
{
    const Letter* l = letter(c);
    if (l == nullptr)
        return false;
    auto put = [&](int x, int y, uint8_t colour) {
        if (canvas.inside(x, y))
            canvas.at(x, y) = colour;
    };
    for (size_t r = 0; r < l->rows.size(); ++r) {
        const std::string& row = l->rows[r];
        const int y = top + l->top + int(r);
        for (int x = 0; x < l->width; ++x) {
            if (row[size_t(x)] != '#')
                continue;
            // The run of ink this point is in: its last two points light
            int end = x;
            while (end + 1 < l->width && row[size_t(end + 1)] == '#')
                ++end;
            for (int k = x; k <= end; ++k)
                put(left + k, y, end - k < 2 ? kCapitalLight : kCapitalInk);
            put(left + end + 1, y, kCapitalShadow);
            x = end;
        }
    }
    return true;
}

const OwnFont& sceneFont()
{
    static OwnFont font = [] {
        OwnFont f;
        f.parse(kSceneFont);
        return f;
    }();
    return font;
}

const OwnFont& barFont()
{
    static OwnFont font = [] {
        OwnFont f;
        f.parse(kBarFont);
        return f;
    }();
    return font;
}

const OwnFont& capitalFont()
{
    static OwnFont font = [] {
        OwnFont f;
        f.parse(kCapitalFont);
        return f;
    }();
    return font;
}

} // namespace pop2dos
