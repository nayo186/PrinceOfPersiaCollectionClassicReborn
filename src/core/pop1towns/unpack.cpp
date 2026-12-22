// The FM Towns version's packed files (see unpack.h)

#include "core/pop1towns/unpack.h"

#include <algorithm>
#include <array>

namespace pop1towns {

namespace {
// The bytes come in groups of 4 (a character's row: blue, red, green and
// mask). A command byte: its low 4 bits the kind, the high 4 a number n.
// The kinds 3, 4 and 7-10 make a group from 1 to 3 bytes read and, in the
// other places ('x'), a fixed byte: 0 (7), 255 (8), that of the group
// before at the same place (9) or of the one before it (10). A digit is
// the byte read in that order (tables 2810:2e81, 2810:2f59, 2810:31a3,
// 2810:3412; the numbers not listed are never used).
constexpr const char* kKind3[4] = {"0111", "0100", "0010", "0001"};
constexpr const char* kKind4[10] = {"0011", "0101", "0110", nullptr, "0012",
                                    "0102", "0120", "0112", "0121", "0122"};
constexpr const char* kKindFixed[16] = {"xxx0", "xx0x", "x0xx", "0xxx", "xx01", "x0x1", "x01x", "0xx1",
                                        "0x1x", "01xx", "x012", "0x12", "01x2", "012x", nullptr, "xxxx"};

using Group = std::array<uint8_t, 4>;

class Reader {
public:
    explicit Reader(const std::vector<uint8_t>& data) : data_(data) {}
    bool next(uint8_t& value)
    {
        if (at_ >= data_.size())
            return false;
        value = data_[at_++];
        return true;
    }

private:
    const std::vector<uint8_t>& data_;
    size_t at_ = 0;
};
} // namespace

bool unpackFile(const std::vector<uint8_t>& packed, std::vector<uint8_t>& out)
{
    out.clear();
    Reader in(packed);
    // 2810:36f7: the group made last and the two before it (left as they
    // were by the file before; ours start at 0)
    Group current{}, before{}, beforeThat{};
    // 2810:2d7b: before each command the groups move one place back
    auto shift = [&] {
        beforeThat = before;
        before = current;
    };
    auto emit = [&] { out.insert(out.end(), current.begin(), current.end()); };
    for (;;) {
        shift();
        uint8_t command;
        if (!in.next(command))
            return true;   // the file's end
        const int kind = command & 15;
        const int n = command >> 4;
        if (kind >= 11)
            return true;   // 2810:2d49: the end
        switch (kind) {
        case 0:    // 2810:2da0: 4 bytes
            for (auto& b : current)
                if (!in.next(b))
                    return true;
            break;
        case 1: {  // 2810:2dcb: the group before (0x80: the one before it) again
            const bool older = (command & 0x80) != 0;
            unsigned count = 0;
            uint8_t low = 0, high = 0;
            if (command & 0x10) {
                if (!in.next(low))
                    return true;
                count = low;
            } else if (command & 0x20) {
                if (!in.next(low) || !in.next(high))
                    return true;
                count = unsigned(low | high << 8);
            }
            // count + 1 groups, the groups moving back between them (so
            // that the older one makes two groups in turns)
            for (unsigned k = 0;; ++k) {
                current = older ? beforeThat : before;
                emit();
                if (k == count)
                    break;
                shift();
            }
            continue;
        }
        case 2: {  // 2810:2e52: one byte, 4 times
            uint8_t b;
            if (!in.next(b))
                return true;
            current.fill(b);
            break;
        }
        case 5:    // 2810:30ef: 2 bytes, a byte from each half with n above it
        case 6: {  // 2810:3138: the same, n below it
            for (int k = 0; k < 2; ++k) {
                uint8_t b;
                if (!in.next(b))
                    return true;
                if (kind == 5) {
                    current[size_t(2 * k)] = uint8_t((b & 15) | (n << 4));
                    current[size_t(2 * k + 1)] = uint8_t((b >> 4) | (n << 4));
                } else {
                    current[size_t(2 * k)] = uint8_t((b & 15) << 4 | n);
                    current[size_t(2 * k + 1)] = uint8_t((b & 0xf0) | n);
                }
            }
            break;
        }
        case 3:
        case 4:
        case 7:
        case 8:
        case 9:
        case 10: {
            const char* pattern = kind == 3   ? (n < 4 ? kKind3[n] : nullptr)
                                  : kind == 4 ? (n < 10 ? kKind4[n] : nullptr)
                                              : kKindFixed[n];
            if (pattern == nullptr || (kind >= 9 && n == 15))
                return false;
            Group fixed{};
            if (kind == 8)
                fixed.fill(0xff);
            else if (kind == 9)
                fixed = before;
            else if (kind == 10)
                fixed = beforeThat;
            uint8_t read[3] = {};
            int count = 0;
            for (int k = 0; k < 4; ++k)
                if (pattern[k] != 'x')
                    count = std::max(count, pattern[k] - '0' + 1);
            for (int k = 0; k < count; ++k)
                if (!in.next(read[k]))
                    return true;
            for (size_t k = 0; k < 4; ++k)
                current[k] = pattern[k] == 'x' ? fixed[k] : read[pattern[k] - '0'];
            break;
        }
        default:
            return false;
        }
        emit();
    }
}

} // namespace pop1towns
