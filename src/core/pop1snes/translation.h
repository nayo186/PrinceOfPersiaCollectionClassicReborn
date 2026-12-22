#pragma once

// Not the original's: the Super Nintendo game's texts in another language
// (Languages/pop1snes-<code>.txt, util/translation), written with the
// ROM's font and our letters (core/pop1snes/letters) where the ROM writes
// its own: the story's pages, the menus, the signs over the rooms, the
// ending's text and the headings of its names. Only for the American ROM
// (the Japanese one writes its story with its own font). Without a file,
// or a key the file has not, the ROM's text. See docs/POP1_SNES.md,
// "Las traducciones".

#include <cstdint>
#include <string>
#include <vector>

#include "core/pop1snes/letters.h"
#include "util/translation.h"

namespace pop1snes {

class Translation {
public:
    // Reads the translation's file; false, with the reason in `error`, if
    // it cannot be read (the game then in the ROM's language)
    bool load(const std::string& path, std::string& error);

    bool active() const { return active_; }

    // The key's text as it is (UTF-8), or nullptr
    const std::string* find(const std::string& key) const;

    // The key's text in the font's codes ('|' a new line, 0x0d), its
    // letters made where needed; empty if the file has none
    std::vector<uint8_t> codes(util::SnesPpu& ppu, const std::string& key);
    // A text of ours (UTF-8) the same way
    std::vector<uint8_t> encode(util::SnesPpu& ppu, const std::string& text);

    // The key's text cut in lines of at most `width` letters (between
    // words; '|' starts a new paragraph); empty if the file has none
    std::vector<std::u32string> lines(const std::string& key, size_t width) const;
    // A line's letters in the font's codes
    std::vector<uint8_t> encode(util::SnesPpu& ppu, const std::u32string& line);

    // The font now in video memory (see Letters::fontLoaded)
    void fontLoaded(util::SnesPpu& ppu, uint16_t vramWord, const std::vector<uint8_t>& freeCodes);

private:
    util::Translation texts_;
    Letters letters_;
    bool active_ = false;
};

} // namespace pop1snes
