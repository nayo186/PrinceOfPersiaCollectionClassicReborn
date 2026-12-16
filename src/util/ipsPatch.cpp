#include "util/ipsPatch.h"

namespace util {

bool applyIps(std::vector<uint8_t>& data, const std::vector<uint8_t>& patch)
{
    const size_t n = patch.size();
    if (n < 8 || patch[0] != 'P' || patch[1] != 'A' || patch[2] != 'T' || patch[3] != 'C' || patch[4] != 'H')
        return false;
    auto number = [&](size_t at, int bytes) {
        size_t value = 0;
        for (int k = 0; k < bytes; ++k)
            value = (value << 8) | patch[at + size_t(k)];
        return value;
    };
    std::vector<uint8_t> result = data;
    size_t at = 5;
    for (;;) {
        if (at + 3 > n)
            return false;
        if (patch[at] == 'E' && patch[at + 1] == 'O' && patch[at + 2] == 'F') {
            at += 3;
            if (at + 3 <= n)   // the size to cut the file to
                result.resize(number(at, 3));
            else if (at != n)
                return false;
            break;
        }
        if (at + 5 > n)
            return false;
        const size_t offset = number(at, 3), size = number(at + 3, 2);
        at += 5;
        if (size == 0) {
            if (at + 3 > n)
                return false;
            const size_t count = number(at, 2);
            const uint8_t value = patch[at + 2];
            at += 3;
            if (result.size() < offset + count)
                result.resize(offset + count);
            for (size_t k = 0; k < count; ++k)
                result[offset + k] = value;
        } else {
            if (at + size > n)
                return false;
            if (result.size() < offset + size)
                result.resize(offset + size);
            for (size_t k = 0; k < size; ++k)
                result[offset + k] = patch[at + k];
            at += size;
        }
    }
    data = std::move(result);
    return true;
}

} // namespace util
