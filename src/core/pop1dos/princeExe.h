#pragma once

// The player's PRINCE.EXE (DOS 1.3): the engine reads from it the tables the
// original keeps in its data segment (which image each tile uses, positions,
// frames), so no data of the game is copied into this project.

#include <cstdint>
#include <string>
#include <vector>

namespace pop1dos {

class PrinceExe {
public:
    // Reads the file and checks that it is version 1.3 (129472 bytes).
    // Returns false if not; error() says why.
    bool open(const std::string& path);

    // A byte, signed byte or 16-bit word of the data segment at DS:offset
    // (offsets as docs/PRINCE_EXE.md gives them). 0 outside the file's data.
    uint8_t byte(uint16_t offset) const;
    int8_t signedByte(uint16_t offset) const { return int8_t(byte(offset)); }
    uint16_t word(uint16_t offset) const;
    int16_t signedWord(uint16_t offset) const { return int16_t(word(offset)); }
    // The text ending with a 0 at DS:offset (80 characters at most).
    std::string cString(uint16_t offset) const;

    // A byte of the program's image at segment:offset, the segment as the
    // data keep it (from the image's start: far pointers before relocation,
    // as DS:3152 points to the font). 0 outside the file.
    uint8_t farByte(uint16_t segment, uint16_t offset) const;

    // Why open() failed, in English.
    const std::string& error() const { return error_; }

private:
    std::vector<uint8_t> bytes_;
    std::string error_;
};

} // namespace pop1dos
