#pragma once

// The player's ROM of Prince of Persia for the Super Nintendo (Konami /
// Masaya, 1992): found in the game's folder, recognised by its CRC-32, and
// read at the console's addresses (LoROM: bank:8000-ffff, 32 KB a bank).
// See docs/POP1_SNES.md.

#include <cstdint>
#include <string>
#include <vector>

namespace pop1snes {

enum class RomEdition {
    Usa,    // Prince of Persia (USA), CRC 891BB2BB
    Japan,  // Prince of Persia (Japan), CRC CFC71E89
    Other,
};

class Rom {
public:
    // Finds the ROM in the folder (a .sfc or .smc file of 1 MB, with or
    // without a copier's 512-byte header) and reads it. False, with the
    // reason in `error`, if there is none or it cannot be read.
    bool load(const std::string& folder, std::string& error);

    RomEdition edition() const { return edition_; }

    // The byte and the little-endian word at a console address (bank 00-7f
    // or its mirror 80-ff, offset 8000-ffff)
    uint8_t byte(uint32_t address) const;
    uint16_t word(uint32_t address) const;

    // The address of resource n: the 3-byte pointers at 04:8000
    // (00:98f2; 00:997f adds 0x4b for the screens' pictures)
    uint32_t resource(int n) const;

    // The address that follows `address` (to the next bank's 8000 after ffff)
    static uint32_t next(uint32_t address);

private:
    std::vector<uint8_t> data_;
    RomEdition edition_ = RomEdition::Other;
};

// Reads a ROM's bytes in order, as the decompressors do ($40-$42)
class RomReader {
public:
    RomReader(const Rom& rom, uint32_t address) : rom_(rom), address_(address) {}
    uint8_t byte();
    uint16_t word();
    uint32_t address() const { return address_; }

private:
    const Rom& rom_;
    uint32_t address_;
};

} // namespace pop1snes
