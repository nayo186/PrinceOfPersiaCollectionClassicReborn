#include "util/exepack.h"

#include <algorithm>

namespace util {

namespace {
uint16_t word(const std::vector<uint8_t>& data, size_t at)
{
    return at + 1 < data.size() ? uint16_t(data[at] | data[at + 1] << 8) : 0;
}
} // namespace

std::vector<uint8_t> unpackExepack(const std::vector<uint8_t>& file)
{
    if (file.size() < 0x20 || file[0] != 'M' || file[1] != 'Z')
        return {};
    const size_t header = size_t(word(file, 8)) * 16;
    const size_t stubAt = header + size_t(word(file, 0x16)) * 16;   // CS:0
    // The stub's header: real IP, CS, memory start, stub size, real SP, SS,
    // the unpacked size in paragraphs, then "RB" (with or without a word
    // more before it)
    if (stubAt + 18 > file.size())
        return {};
    const bool rbAt16 = file[stubAt + 16] == 'R' && file[stubAt + 17] == 'B';
    const bool rbAt14 = file[stubAt + 14] == 'R' && file[stubAt + 15] == 'B';
    if (!rbAt16 && !rbAt14)
        return {};
    const size_t packedSize = stubAt - header;
    const size_t unpackedSize = size_t(word(file, stubAt + 12)) * 16;
    if (unpackedSize < packedSize)
        return {};

    // It unpacks backwards in one buffer: the packed bytes at its start,
    // read from their end (after the 0xFF padding), written from the end
    std::vector<uint8_t> out(unpackedSize, 0);
    std::copy(file.begin() + std::ptrdiff_t(header), file.begin() + std::ptrdiff_t(stubAt), out.begin());
    ptrdiff_t src = ptrdiff_t(packedSize) - 1;
    while (src >= 0 && out[size_t(src)] == 0xFF)
        --src;
    ptrdiff_t dst = ptrdiff_t(unpackedSize) - 1;
    for (;;) {
        if (src < 2)
            return {};
        const uint8_t command = out[size_t(src)];
        const size_t count = size_t(out[size_t(src - 1)]) << 8 | out[size_t(src - 2)];
        src -= 3;
        if ((command & 0xFE) == 0xB0) {     // a byte, `count` times
            if (src < 0 || dst + 1 < ptrdiff_t(count))
                return {};
            const uint8_t fill = out[size_t(src--)];
            for (size_t i = 0; i < count; ++i)
                out[size_t(dst--)] = fill;
        } else if ((command & 0xFE) == 0xB2) {  // `count` bytes as they are
            if (src + 1 < ptrdiff_t(count) || dst + 1 < ptrdiff_t(count))
                return {};
            for (size_t i = 0; i < count; ++i)
                out[size_t(dst--)] = out[size_t(src--)];
        } else {
            return {};
        }
        if (command & 1)                     // the last one
            break;
    }
    return out;
}

} // namespace util
