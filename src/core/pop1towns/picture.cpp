// The FM Towns version's compressed pictures (see picture.h)

#include "core/pop1towns/picture.h"

namespace pop1towns {

namespace {
constexpr int kWrapAt = 0x7D00;   // a row past the page goes back to its top (2810:24c7)

class Reader {
public:
    explicit Reader(const std::vector<uint8_t>& data) : data_(data) {}
    bool has(size_t count) const { return at_ + count <= data_.size(); }
    uint8_t next() { return data_[at_++]; }

private:
    const std::vector<uint8_t>& data_;
    size_t at_ = 4;   // after the width and the height
};
} // namespace

bool drawPicture(const std::vector<uint8_t>& data, Page& page, int at)
{
    if (data.size() < 4)
        return false;
    const int width = data[0] | data[1] << 8;    // bytes of a row
    const int height = data[2] | data[3] << 8;   // rows
    Reader in(data);
    int to = at & (kPageMemory - 1);
    // The 8 pixels of the 3 planes, `count` times
    auto put = [&](uint8_t blue, uint8_t red, uint8_t green, int count) {
        for (int k = 0; k < count; ++k) {
            const size_t where = size_t(to & (kPageMemory - 1));
            page.planes[0][where] = blue;
            page.planes[1][where] = red;
            page.planes[2][where] = green;
            ++to;
        }
    };
    for (int row = 0; row < height; ++row) {
        const int rowStart = to;
        int left = width;
        while (left > 0) {
            // A command (2810:24da, table 2810:24f4): its low 4 bits the
            // kind, the high 4 a number n
            if (!in.has(1))
                return false;
            uint8_t command = in.next();
            int count = 1;
            while ((command & 15) == 0) {
                // 0: the next command n + 1 times (n 0: the number follows)
                int n = command >> 4;
                if (n == 0) {
                    if (!in.has(1))
                        return false;
                    n = in.next();
                }
                count = n + 1;
                if (!in.has(1))
                    return false;
                command = in.next();
            }
            const int n = command >> 4;
            switch (command & 15) {
            case 1: {   // one byte, the same in the 3 planes
                if (!in.has(1))
                    return false;
                const uint8_t b = in.next();
                put(b, b, b, count);
                break;
            }
            case 2: {   // two bytes A and B: A A B, A B A or A B B
                if (!in.has(2) || n > 2)
                    return false;
                const uint8_t a = in.next(), b = in.next();
                if (n == 0)
                    put(a, a, b, count);
                else if (n == 1)
                    put(a, b, a, count);
                else
                    put(a, b, b, count);
                break;
            }
            case 3: {   // a byte for each plane
                if (!in.has(3))
                    return false;
                const uint8_t b = in.next(), r = in.next(), g = in.next();
                put(b, r, g, count);
                break;
            }
            case 4:     // some planes read, the others 0 (4) or 255 (5)
            case 5: {   // (2810:25c2; n 0 is never used)
                static const char* const kPlanes[6] = {nullptr, "CRC", "RCC", "CRR", "RCR", "RRC"};
                if (n < 1 || n > 5)
                    return false;
                const uint8_t fixed = (command & 15) == 4 ? 0x00 : 0xFF;
                uint8_t v[3];
                for (int p = 0; p < 3; ++p) {
                    if (kPlanes[n][p] == 'C') {
                        v[p] = fixed;
                    } else {
                        if (!in.has(1))
                            return false;
                        v[p] = in.next();
                    }
                }
                put(v[0], v[1], v[2], count);
                break;
            }
            case 6:     // one colour: the bits of n are the planes
                put(n & 1 ? 0xFF : 0, n & 2 ? 0xFF : 0, n & 4 ? 0xFF : 0, count);
                break;
            case 7: {   // the bytes of n + 1 rows above, as many as the next byte says
                if (!in.has(1))
                    return false;
                count = in.next();
                int from = to - (n + 1) * kRowBytes;
                if (from < 0)
                    from += kWrapAt;
                for (int k = 0; k < count; ++k) {
                    const size_t source = size_t(from & (kPageMemory - 1));
                    const size_t where = size_t(to & (kPageMemory - 1));
                    for (auto& plane : page.planes)
                        plane[where] = plane[source];
                    ++from;
                    ++to;
                }
                break;
            }
            default:
                return false;
            }
            left -= count;
        }
        to = rowStart + kRowBytes;
        if (to >= kWrapAt)
            to -= kWrapAt;
    }
    return true;
}

} // namespace pop1towns
