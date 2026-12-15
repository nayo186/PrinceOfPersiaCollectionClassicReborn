#pragma once

// The CRC-32 of some bytes (the zip and PNG one), to recognise files.

#include <cstddef>
#include <cstdint>

namespace util {

// The CRC-32 of `size` bytes from `data`
uint32_t crc32(const uint8_t* data, size_t size);

} // namespace util
