// The FM Towns game's own letters for the translations (see ownFonts.h)

#include "core/pop1towns/ownFonts.h"

namespace pop1towns {

namespace {
struct SignLetter {
    char32_t code;
    std::array<uint16_t, kSignRows> rows;
};
const SignLetter kSignLetters[] = {
#include "core/pop1towns/townsSign.inc"
};

const HeadingGlyph kHeadingLetters[] = {
#include "core/pop1towns/townsHeading.inc"
};
} // namespace

bool signGlyph(char32_t c, std::array<uint16_t, kSignRows>& rows)
{
    for (const SignLetter& letter : kSignLetters)
        if (letter.code == c) {
            rows = letter.rows;
            return true;
        }
    return false;
}

const HeadingGlyph* headingGlyph(char32_t c)
{
    for (const HeadingGlyph& letter : kHeadingLetters)
        if (letter.code == c)
            return &letter;
    return nullptr;
}

} // namespace pop1towns
