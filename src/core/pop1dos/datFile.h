#pragma once

// The .DAT files of Prince of Persia (DOS): numbered resources (images,
// palettes, levels, sounds) with a checksum each. Format: docs/FORMATOS.md.

#include <cstdint>
#include <string>
#include <vector>

namespace pop1dos {

class DatFile {
public:
    // Reads the whole file and its table of resources. Returns false if it
    // is missing or not in the format; error() says why.
    bool open(const std::string& path);

    // Copies the data of resource `id` (without its checksum byte) into
    // `data`. Returns false if the file has no such resource, or its
    // checksum is wrong; error() says why.
    bool resource(uint16_t id, std::vector<uint8_t>& data) const;

    // Why the last open() or resource() failed, in English.
    const std::string& error() const { return error_; }

private:
    struct Entry {
        uint16_t id;
        uint32_t offset;
        uint16_t size;
    };
    std::string name_;
    std::vector<uint8_t> bytes_;
    std::vector<Entry> entries_;
    mutable std::string error_;
};

} // namespace pop1dos
