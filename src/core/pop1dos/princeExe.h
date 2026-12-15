#pragma once

// The player's PRINCE.EXE (DOS 1.3 or 1.0): the engine reads from it the
// tables the original keeps in its data segment (which image each tile uses,
// positions, frames), so no data of the game is copied into this project.
// The engine asks with the offsets of version 1.3 (as docs/PRINCE_EXE.md
// gives them); with the 1.0 they are moved to where its data are.

#include <cstdint>
#include <string>
#include <vector>

namespace pop1dos {

// The versions of PRINCE.EXE the engine knows
enum class DosVersion { V10, V13 };

class PrinceExe {
public:
    // Reads the file and checks that it is version 1.3 (129472 bytes) or
    // 1.0 (129504 bytes, or 123335 packed with EXEPACK). Returns false if
    // not; error() says why.
    bool open(const std::string& path);

    // Which version it is (after a successful open()).
    DosVersion version() const { return version_; }
    bool isV10() const { return version_ == DosVersion::V10; }

    // Whether the 1.3 offset has its data in this version (the 1.0 lacks
    // some tables, as the levels' colours at DS:03b2).
    bool has(uint16_t offset) const;

    // A byte, signed byte or 16-bit word of the data segment at DS:offset
    // (offsets of the 1.3, as docs/PRINCE_EXE.md gives them). 0 outside the
    // file's data or where this version has none.
    uint8_t byte(uint16_t offset) const;
    int8_t signedByte(uint16_t offset) const { return int8_t(byte(offset)); }
    uint16_t word(uint16_t offset) const;
    int16_t signedWord(uint16_t offset) const { return int16_t(word(offset)); }
    // The text ending with a 0 at DS:offset (80 characters at most).
    std::string cString(uint16_t offset) const;

    // The same, at an offset of this version's own data segment: for the
    // offsets the data themselves keep (where a sequence starts and its
    // jumps, the names of the guards' files).
    uint8_t nativeByte(uint16_t offset) const;
    uint16_t nativeWord(uint16_t offset) const;
    std::string nativeCString(uint16_t offset) const;

    // A byte of the program's image at segment:offset, the segment as the
    // data keep it (from the image's start: far pointers before relocation,
    // as DS:3152 points to the font). 0 outside the file.
    uint8_t farByte(uint16_t segment, uint16_t offset) const;

    // Why open() failed, in English.
    const std::string& error() const { return error_; }

private:
    // The 1.3 offset in this version's data segment; false if it has none
    bool translate(uint16_t offset, uint16_t& native) const;

    std::vector<uint8_t> bytes_;
    DosVersion version_ = DosVersion::V13;
    size_t headerSize_ = 0;     // the program's image starts after it
    size_t dataStart_ = 0;      // DS:0000 in the file
    size_t dataEnd_ = 0;        // the data set in the file end here (from DS:0)
    std::string error_;
};

} // namespace pop1dos
