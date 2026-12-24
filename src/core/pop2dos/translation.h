#pragma once

// Prince of Persia 2's texts in another language (Languages/pop2dos-<code>.txt,
// util/translation). The original has only English: without a file, every
// text is the game's own. A translation is written with our letters
// (ownFont.h), which English can use too (an option of ours).

#include <string>

#include "util/translation.h"

namespace pop2dos {

// The translation used from now on (none at first: English)
void setTranslation(const util::Translation& translation);
// True if a translation is used
bool translated();
// The translated text of `key` ('|' a new line, given as '\r'), or
// `english` without a translation or with no text for it
std::string translatedText(const std::string& key, const std::string& english);

// Ours: the texts written with our letters in English too (the player's
// option); with a translation always
void setOwnLettersInEnglish(bool own);
bool ownLetters();

} // namespace pop2dos
