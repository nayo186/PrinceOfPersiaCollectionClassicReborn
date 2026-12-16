#pragma once

// The player's ROM of Prince of Persia for the Super Nintendo (Konami /
// Masaya, 1992): found in the game's folder, recognised by its CRC-32, and
// read at the console's addresses (LoROM: bank:8000-ffff, 32 KB a bank).
// See docs/POP1_SNES.md.

#include <cstdint>
#include <string>
#include <vector>

namespace pop1snes {

// An address of the American ROM's bank 03 and its twin in the Japanese
// one (the code there is the same with pieces added, so its data moved;
// each pair found by lining up the code both ran)
struct RomPlace {
    uint32_t usa, japan;
};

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

    // A translation applied to the copy in memory (never to the file): the
    // translation file (languages/pop1snes-<code>.txt: its IPS patch, the
    // CRC-32 of the ROM it is for and of the result). True if applied, or
    // if this copy is that translation already; false, with the reason in
    // `error` and the ROM unchanged, if it is for another ROM or broken
    bool translate(const std::string& file, std::string& error);

    RomEdition edition() const { return edition_; }
    bool japan() const { return edition_ == RomEdition::Japan; }

    // This ROM's address of a pair
    uint32_t place(RomPlace p) const { return japan() ? p.japan : p.usa; }

    // An American song number as this ROM's: the Japanese one has every
    // song one lower (the American added one before them; seen in each
    // call of 01:ea4d and 00:f993 and in 02:945c's table)
    int song(int usaSong) const { return edition_ == RomEdition::Japan ? usaSong - 1 : usaSong; }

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
    uint32_t crc_ = 0;   // of the bytes as read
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
