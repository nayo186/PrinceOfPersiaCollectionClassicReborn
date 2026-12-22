// A game's texts in another language (see translation.h)

#include "util/translation.h"

#include <fstream>
#include <sstream>

namespace util {

namespace {
std::string trim(const std::string& text)
{
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return std::string();
    const size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}
} // namespace

bool Translation::load(const std::string& path, std::string& error)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        error = "cannot open " + path;
        return false;
    }
    texts_.clear();
    std::string line;
    bool first = true;
    while (std::getline(file, line)) {
        // The mark some editors put at the start of a UTF-8 file
        if (first && line.compare(0, 3, "\xEF\xBB\xBF") == 0)
            line.erase(0, 3);
        first = false;
        const std::string text = trim(line);
        if (text.empty() || text[0] == '#')
            continue;
        const size_t equals = text.find('=');
        if (equals == std::string::npos)
            continue;
        texts_[trim(text.substr(0, equals))] = trim(text.substr(equals + 1));
    }
    return true;
}

const std::string* Translation::find(const std::string& key) const
{
    const auto it = texts_.find(key);
    return it == texts_.end() ? nullptr : &it->second;
}

std::string Translation::name() const
{
    const std::string* text = find("name");
    return text ? *text : std::string();
}

Letter splitLetter(char32_t c)
{
    struct Entry {
        char32_t letter;
        char base;
        Mark mark;
    };
    static const Entry kLetters[] = {
        {U'\u00E1', 'a', Mark::Acute},  {U'\u00E9', 'e', Mark::Acute},  {U'\u00ED', 'i', Mark::Acute},
        {U'\u00F3', 'o', Mark::Acute},  {U'\u00FA', 'u', Mark::Acute},  {U'\u00C1', 'A', Mark::Acute},
        {U'\u00C9', 'E', Mark::Acute},  {U'\u00CD', 'I', Mark::Acute},  {U'\u00D3', 'O', Mark::Acute},
        {U'\u00DA', 'U', Mark::Acute},  {U'\u00E0', 'a', Mark::Grave},  {U'\u00E8', 'e', Mark::Grave},
        {U'\u00EC', 'i', Mark::Grave},  {U'\u00F2', 'o', Mark::Grave},  {U'\u00F9', 'u', Mark::Grave},
        {U'\u00C0', 'A', Mark::Grave},  {U'\u00C8', 'E', Mark::Grave},  {U'\u00E2', 'a', Mark::Circumflex},
        {U'\u00EA', 'e', Mark::Circumflex}, {U'\u00EE', 'i', Mark::Circumflex}, {U'\u00F4', 'o', Mark::Circumflex},
        {U'\u00FB', 'u', Mark::Circumflex}, {U'\u00F1', 'n', Mark::Tilde},  {U'\u00D1', 'N', Mark::Tilde},
        {U'\u00FC', 'u', Mark::Diaeresis}, {U'\u00DC', 'U', Mark::Diaeresis}, {U'\u00EF', 'i', Mark::Diaeresis},
        {U'\u00EB', 'e', Mark::Diaeresis}, {U'\u00E7', 'c', Mark::Cedilla}, {U'\u00C7', 'C', Mark::Cedilla},
        {U'\u00BF', '?', Mark::UpsideDown}, {U'\u00A1', '!', Mark::UpsideDown},
        // French and Portuguese
        {U'\u00C2', 'A', Mark::Circumflex}, {U'\u00CA', 'E', Mark::Circumflex}, {U'\u00CE', 'I', Mark::Circumflex},
        {U'\u00D4', 'O', Mark::Circumflex}, {U'\u00DB', 'U', Mark::Circumflex}, {U'\u00CC', 'I', Mark::Grave},
        {U'\u00D2', 'O', Mark::Grave},  {U'\u00D9', 'U', Mark::Grave},  {U'\u00CB', 'E', Mark::Diaeresis},
        {U'\u00CF', 'I', Mark::Diaeresis}, {U'\u00FF', 'y', Mark::Diaeresis}, {U'\u00E3', 'a', Mark::Tilde},
        {U'\u00F5', 'o', Mark::Tilde},  {U'\u00C3', 'A', Mark::Tilde},  {U'\u00D5', 'O', Mark::Tilde},
        // German
        {U'\u00E4', 'a', Mark::Diaeresis}, {U'\u00F6', 'o', Mark::Diaeresis}, {U'\u00C4', 'A', Mark::Diaeresis},
        {U'\u00D6', 'O', Mark::Diaeresis},
    };
    for (const Entry& e : kLetters) {
        if (e.letter == c)
            return Letter{char32_t(static_cast<unsigned char>(e.base)), e.mark};
    }
    // Russian: ё and й are е and и with their marks
    switch (c) {
    case U'\u0401': return Letter{U'\u0415', Mark::Diaeresis};
    case U'\u0451': return Letter{U'\u0435', Mark::Diaeresis};
    case U'\u0419': return Letter{U'\u0418', Mark::Breve};
    case U'\u0439': return Letter{U'\u0438', Mark::Breve};
    default: return Letter{c, Mark::None};
    }
}

char32_t latinTwin(char32_t c)
{
    static const char32_t kTwins[][2] = {
        {U'\u0410', U'A'}, {U'\u0412', U'B'}, {U'\u0415', U'E'}, {U'\u041A', U'K'}, {U'\u041C', U'M'},
        {U'\u041D', U'H'}, {U'\u041E', U'O'}, {U'\u0420', U'P'}, {U'\u0421', U'C'}, {U'\u0422', U'T'},
        {U'\u0425', U'X'}, {U'\u0430', U'a'}, {U'\u0435', U'e'}, {U'\u043E', U'o'}, {U'\u0440', U'p'},
        {U'\u0441', U'c'}, {U'\u0443', U'y'}, {U'\u0445', U'x'},
    };
    for (const auto& twin : kTwins) {
        if (twin[0] == c)
            return twin[1];
    }
    return 0;
}

char32_t upperCase(char32_t c)
{
    if (c >= U'a' && c <= U'z')
        return c - U'a' + U'A';
    if (c >= U'\u00E0' && c <= U'\u00FE' && c != U'\u00F7')
        return c - 0x20;
    if (c == U'\u00FF')
        return U'\u0178';
    if (c >= U'\u0430' && c <= U'\u044F')
        return c - 0x20;
    if (c == U'\u0451')
        return U'\u0401';
    return c;
}

char32_t lowerCase(char32_t c)
{
    if (c >= U'A' && c <= U'Z')
        return c - U'A' + U'a';
    if (c >= U'\u00C0' && c <= U'\u00DE' && c != U'\u00D7')
        return c + 0x20;
    if (c >= U'\u0410' && c <= U'\u042F')
        return c + 0x20;
    if (c == U'\u0401')
        return U'\u0451';
    return c;
}

} // namespace util
