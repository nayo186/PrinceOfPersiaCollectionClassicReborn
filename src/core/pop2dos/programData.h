#pragma once

// The data segment of the player's PRINCE.EXE (1.1): the engine reads from
// it the tables the original keeps there (where columns and rows are, which
// picture a piece uses by its column...), so no data of the game is copied
// into this project. Offsets as the game uses them (DS:xxxx, as
// docs/POP2_EXE.md gives them).

#include <cstdint>
#include <string>
#include <vector>

namespace pop2dos {

class ProgramData {
public:
    // Takes the program's bytes. False, with a reason, if its data segment
    // is not where version 1.1 has it
    bool load(std::vector<uint8_t> program, std::string& error);

    // A byte, a signed byte or a signed word at DS:offset (0 outside it;
    // from DS:-2940, the start of the data overlay)
    uint8_t byte(int offset) const;
    int8_t signedByte(int offset) const { return int8_t(byte(offset)); }
    int word(int offset) const { return int16_t(byte(offset) | byte(offset + 1) << 8); }
    // The text that ends with a 0 at DS:offset
    std::string text(int offset) const;

private:
    std::vector<uint8_t> program_;
    size_t dataStart_ = 0;   // DS:0000 in the file
};

} // namespace pop2dos
