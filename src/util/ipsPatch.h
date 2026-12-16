#pragma once

// IPS patches, the usual format of fan translations and fixes for old
// consoles: "PATCH", then records (3-byte offset, 2-byte size and that many
// bytes; size 0: a 2-byte count and one byte repeated), then "EOF" and
// perhaps a 3-byte size to cut the file to. Applied to a copy in memory, so
// the original file is never changed.

#include <cstdint>
#include <vector>

namespace util {

// Applies the IPS patch to `data` (grown if a record writes past its end).
// False, and `data` left as it was, if the patch is not a whole IPS file
bool applyIps(std::vector<uint8_t>& data, const std::vector<uint8_t>& patch);

} // namespace util
