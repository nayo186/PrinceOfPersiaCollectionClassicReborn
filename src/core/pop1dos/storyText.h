#pragma once
// The pictures of text of TITLE.DAT (the story's pages, the credits and the
// signs "presents" and "a game by") written again in the translation's
// language with letters of our own drawn in the original's style
// (storyFontBig.inc, storyFontSmall.inc), laid out as the original pages
// are: their lines, margins and big first letter (the original's when the
// text starts with it, else our capital made bigger). Accents, the ñ, ¿ and
// ¡ are made from our letters.

#include <string>

#include "core/pop1dos/imageSet.h"

namespace pop1dos {

// Replaces the story set's pages and credits and the palace set's signs
// with those of the current translation; the ones it has no text for stay
// as they are. Returns the letters our fonts lack (left out of the texts),
// or an empty text. The 1.0 (v10) has other credits: they take the
// translation's "credits10", and stay as they are without it.
std::string translateTitleImages(ImageSet& story, ImageSet& palace, bool v10);

} // namespace pop1dos
