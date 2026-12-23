#pragma once

// Prince of Persia 2's .DAT files: archives of resources, each of a kind
// (four letters: SHAP a picture, PALT a palette, STRL texts...) and a number
// (docs/FORMATOS.md, "Prince of Persia 2"). The game asks for a resource by
// its kind and number (2129:6f4c), in all its open files.

#include <cstdint>
#include <string>
#include <vector>

namespace pop2dos {

class DatFile {
public:
    // Reads the archive from the file's bytes (name: for the messages).
    // False, with a reason in `error`, if it is not an archive or a
    // resource's sum is wrong.
    bool load(const std::string& name, std::vector<uint8_t> bytes, std::string& error);

    // The resource of that kind ("SHAP", "PALT"; "\0SCR" for the three-letter
    // ones) and number: its bytes, without the sum. Empty if there is none.
    std::vector<uint8_t> resource(const char* kind, int id) const;
    // The archive has that resource
    bool has(const char* kind, int id) const { return find(kind, id) != nullptr; }

private:
    struct Entry {
        char kind[4];
        int id = 0;
        uint32_t offset = 0;   // of its sum byte; its bytes follow
        uint16_t size = 0;
    };
    const Entry* find(const char* kind, int id) const;

    std::vector<uint8_t> bytes_;
    std::vector<Entry> entries_;
};

} // namespace pop2dos
