#pragma once
// The DOS game's texts in another language (Languages/pop1dos-<code>.txt,
// util/translation). The original has only English: without a file, every
// text is the exe's.

#include <string>

#include "util/translation.h"

namespace pop1dos {

using util::latinTwin;
using util::Letter;
using util::lowerCase;
using util::Mark;
using util::splitLetter;
using util::Translation;
using util::upperCase;

// The translation used from now on (none at first: English).
void setTranslation(const Translation& translation);
const Translation& translation();

// The translated text of `key`, or `english` if there is none.
std::string tr(const std::string& key, const std::string& english);

} // namespace pop1dos
