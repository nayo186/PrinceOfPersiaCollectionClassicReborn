#pragma once
// A game's texts in another language: a file of ours per language and
// version (Languages/<version>-<code>.txt next to the program, UTF-8),
// lines of "key = value"; '#' starts a comment and '|' in a value starts a
// new line. And what the fonts need to write its letters: the marks over
// them, the other case.

#include <map>
#include <string>

namespace util {

class Translation {
public:
    // Reads a translation file. Returns false if it cannot be read; `error`
    // says why.
    bool load(const std::string& path, std::string& error);

    // The text of `key`, or nullptr if the file has none.
    const std::string* find(const std::string& key) const;

    // The language's name, as the file gives it ("name"), or empty.
    std::string name() const;

private:
    std::map<std::string, std::string> texts_;
};

// A letter as the fonts can write it: a letter they have and a mark drawn
// over it (or under it: the cedilla of the ç), or the letter turned upside
// down (¿ and ¡). The breve is the mark of the Russian й.
enum class Mark { None, Acute, Tilde, Diaeresis, Grave, Circumflex, UpsideDown, Cedilla, Breve };
struct Letter {
    char32_t base = 0;
    Mark mark = Mark::None;
};
Letter splitLetter(char32_t c);

// The Latin letter a Cyrillic one has the shape of (А and A, р and p...),
// or 0 if it has its own.
char32_t latinTwin(char32_t c);

// A letter's other case (Latin and Cyrillic), or the same character.
char32_t upperCase(char32_t c);
char32_t lowerCase(char32_t c);

} // namespace util
