#include "core/pop1dos/ownFont.h"

#include <algorithm>
#include <sstream>

#include "util/utf8.h"

namespace pop1dos {

const OwnGlyph* OwnFont::find(char32_t c) const
{
    const auto it = glyphs.find(c);
    return it == glyphs.end() ? nullptr : &it->second;
}

void parseOwnFont(const char* text, OwnFont& font)
{
    std::istringstream in(text);
    std::string line;
    OwnGlyph* glyph = nullptr;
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
            glyph = &font.glyphs[rest[0]];
            *glyph = OwnGlyph();
            std::string number;
            for (size_t i = 1; i < rest.size(); ++i) {
                if (rest[i] >= U'0' && rest[i] <= U'9')
                    number += char(rest[i]);
            }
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
                font.above = value;
            else if (key == "below")
                font.below = value;
            else if (key == "space")
                font.space = value;
            else if (key == "gap")
                font.gap = value;
        }
    }
}

} // namespace pop1dos
