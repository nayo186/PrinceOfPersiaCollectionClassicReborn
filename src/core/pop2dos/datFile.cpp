// Prince of Persia 2's .DAT files (see datFile.h)

#include "core/pop2dos/datFile.h"

#include <cstring>

namespace pop2dos {

namespace {
uint16_t word(const std::vector<uint8_t>& b, size_t at)
{
    return uint16_t(b[at] | b[at + 1] << 8);
}

uint32_t dword(const std::vector<uint8_t>& b, size_t at)
{
    return uint32_t(word(b, at)) | uint32_t(word(b, at + 2)) << 16;
}
} // namespace

bool DatFile::load(const std::string& name, std::vector<uint8_t> bytes, std::string& error)
{
    bytes_ = std::move(bytes);
    entries_.clear();
    // Header: where the table is and its size; the table ends the file
    if (bytes_.size() < 6) {
        error = name + " is not an archive of the game";
        return false;
    }
    const uint32_t table = dword(bytes_, 0);
    const uint16_t tableSize = word(bytes_, 4);
    if (size_t(table) + tableSize != bytes_.size() || tableSize < 2) {
        error = name + " is not an archive of the game";
        return false;
    }
    // The kinds: four letters written backwards, and where their list is
    const int kinds = word(bytes_, table);
    for (int k = 0; k < kinds; ++k) {
        const size_t at = table + 2 + size_t(k) * 6;
        if (at + 6 > bytes_.size())
            break;
        char kind[4];
        for (int c = 0; c < 4; ++c)
            kind[c] = char(bytes_[at + 3 - c]);
        const size_t list = table + word(bytes_, at + 4);
        if (list + 2 > bytes_.size())
            break;
        const int count = word(bytes_, list);
        for (int n = 0; n < count; ++n) {
            // u16 number, u32 offset, u16 size, 3 bytes of flags
            const size_t e = list + 2 + size_t(n) * 11;
            if (e + 11 > bytes_.size())
                break;
            Entry entry;
            std::memcpy(entry.kind, kind, 4);
            entry.id = word(bytes_, e);
            entry.offset = dword(bytes_, e + 2);
            entry.size = word(bytes_, e + 6);
            if (size_t(entry.offset) + 1 + entry.size > table) {
                error = name + ": a resource outside the file";
                return false;
            }
            // Its sum byte and its bytes add up to 0xFF
            uint8_t sum = 0;
            for (size_t b = 0; b <= entry.size; ++b)
                sum = uint8_t(sum + bytes_[entry.offset + b]);
            if (sum != 0xFF) {
                error = name + ": damaged (resource " + std::string(kind, 4) + " " + std::to_string(entry.id) + ")";
                return false;
            }
            entries_.push_back(entry);
        }
    }
    return true;
}

const DatFile::Entry* DatFile::find(const char* kind, int id) const
{
    for (const Entry& entry : entries_)
        if (entry.id == id && std::memcmp(entry.kind, kind, 4) == 0)
            return &entry;
    return nullptr;
}

std::vector<uint8_t> DatFile::resource(const char* kind, int id) const
{
    const Entry* entry = find(kind, id);
    if (!entry)
        return {};
    const auto first = bytes_.begin() + std::ptrdiff_t(entry->offset) + 1;
    return std::vector<uint8_t>(first, first + entry->size);
}

} // namespace pop2dos
