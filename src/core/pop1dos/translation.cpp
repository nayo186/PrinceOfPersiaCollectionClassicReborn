// The DOS game's texts in another language (see translation.h)

#include "core/pop1dos/translation.h"

namespace pop1dos {

namespace {
Translation current;
} // namespace

void setTranslation(const Translation& translation)
{
    current = translation;
}

const Translation& translation()
{
    return current;
}

std::string tr(const std::string& key, const std::string& english)
{
    const std::string* text = current.find(key);
    return text ? *text : english;
}

} // namespace pop1dos
