// Prince of Persia 2's texts in another language (see translation.h)

#include "core/pop2dos/translation.h"

namespace pop2dos {

namespace {
util::Translation current;
bool loaded = false;
bool ownInEnglish = false;
} // namespace

void setTranslation(const util::Translation& translation)
{
    current = translation;
    loaded = true;
}

bool translated()
{
    return loaded;
}

std::string translatedText(const std::string& key, const std::string& english)
{
    const std::string* text = loaded ? current.find(key) : nullptr;
    if (text == nullptr || text->empty())
        return english;
    std::string result = *text;
    for (char& c : result)
        if (c == '|')
            c = '\r';
    return result;
}

void setOwnLettersInEnglish(bool own)
{
    ownInEnglish = own;
}

bool ownLetters()
{
    return loaded || ownInEnglish;
}

} // namespace pop2dos
