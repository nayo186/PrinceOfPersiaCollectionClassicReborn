#pragma once

// EXEPACK, the compressor of Microsoft's linker for DOS programs: a packed
// .EXE keeps its program compressed, with a small stub that unpacks it in
// memory before it runs.

#include <cstdint>
#include <vector>

namespace util {

// The program image of the packed DOS .EXE in `file` (what follows the MZ
// header once unpacked, its segment addresses not relocated, as an unpacked
// .EXE keeps it). Empty if `file` is not an EXEPACK program or is damaged.
std::vector<uint8_t> unpackExepack(const std::vector<uint8_t>& file);

} // namespace util
