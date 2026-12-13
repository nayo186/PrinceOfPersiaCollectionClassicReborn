#include "core/pop1dos/datFile.h"

#include "util/fileData.h"

namespace pop1dos {

namespace {
uint16_t read16(const std::vector<uint8_t>& b, size_t at)
{
    return uint16_t(b[at] | (b[at + 1] << 8));
}

uint32_t read32(const std::vector<uint8_t>& b, size_t at)
{
    return uint32_t(read16(b, at)) | (uint32_t(read16(b, at + 2)) << 16);
}
} // namespace

bool DatFile::open(const std::string& path)
{
    name_ = path;
    entries_.clear();
    if (!util::readWholeFile(path, bytes_)) {
        error_ = "cannot read " + path;
        return false;
    }
    // Header: offset (4 bytes) and size (2 bytes) of the table
    if (bytes_.size() < 6) {
        error_ = path + " is too short";
        return false;
    }
    const uint32_t tableOffset = read32(bytes_, 0);
    const uint16_t tableSize = read16(bytes_, 4);
    if (uint64_t(tableOffset) + tableSize > bytes_.size() || tableSize < 2) {
        error_ = path + ": the table of resources is outside the file";
        return false;
    }
    // Table: count, then (id, offset, size) for each resource
    const uint16_t count = read16(bytes_, tableOffset);
    if (2u + count * 8u != tableSize) {
        error_ = path + ": the table of resources has a wrong size";
        return false;
    }
    for (uint16_t i = 0; i < count; ++i) {
        const size_t at = tableOffset + 2 + i * 8u;
        Entry entry{read16(bytes_, at), read32(bytes_, at + 2), read16(bytes_, at + 6)};
        if (uint64_t(entry.offset) + 1 + entry.size > bytes_.size()) {
            error_ = path + ": resource " + std::to_string(entry.id) + " is outside the file";
            return false;
        }
        entries_.push_back(entry);
    }
    return true;
}

bool DatFile::resource(uint16_t id, std::vector<uint8_t>& data) const
{
    for (const Entry& entry : entries_) {
        if (entry.id != id)
            continue;
        // The checksum byte and the data add up to 0xFF
        uint8_t sum = 0;
        for (uint32_t i = 0; i <= entry.size; ++i)
            sum = uint8_t(sum + bytes_[entry.offset + i]);
        if (sum != 0xFF) {
            error_ = name_ + ": resource " + std::to_string(id) + " has a wrong checksum";
            return false;
        }
        data.assign(bytes_.begin() + entry.offset + 1, bytes_.begin() + entry.offset + 1 + entry.size);
        return true;
    }
    error_ = name_ + " has no resource " + std::to_string(id);
    return false;
}

} // namespace pop1dos
