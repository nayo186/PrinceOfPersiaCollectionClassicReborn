// The FM Towns version's characters (see sprites.h)

#include "core/pop1towns/sprites.h"

#include <utility>

namespace pop1towns {

namespace {
uint8_t reversed(uint8_t b)
{
    // 1000:b06a: the bits the other way round, for a picture turned
    b = uint8_t((b & 0xf0) >> 4 | (b & 0x0f) << 4);
    b = uint8_t((b & 0xcc) >> 2 | (b & 0x33) << 2);
    return uint8_t((b & 0xaa) >> 1 | (b & 0x55) << 1);
}

// One byte of the 3 planes through its mask at one place of the page
void put(Page& page, const std::vector<uint8_t>& screenMask, size_t at, const uint8_t* planes, uint8_t mask)
{
    at &= kPageMemory - 1;
    const uint8_t m = uint8_t(mask & (at < screenMask.size() ? screenMask[at] : 0xff));
    for (size_t p = 0; p < 3; ++p) {
        uint8_t& to = page.planes[p][at];
        to = uint8_t((to & ~m) | (planes[p] & m));
    }
}
} // namespace

bool SpriteTable::load(std::vector<uint8_t> unpacked)
{
    data_ = std::move(unpacked);
    count_ = data_.size() >= 2 ? data_[0] | data_[1] << 8 : 0;
    if (data_.size() < 2 + size_t(count_) * 4) {
        count_ = 0;
        return false;
    }
    return true;
}

size_t SpriteTable::start(int index) const
{
    // 1000:782c: the index's low 8 bits; a word of offset and one of
    // segment after the count
    index &= 0xff;
    if (index >= count_)
        return 0;
    const size_t at = 2 + size_t(index) * 4;
    const size_t offset = size_t(data_[at] | data_[at + 1] << 8);
    const size_t segment = size_t(data_[at + 2] | data_[at + 3] << 8);
    const size_t start = segment * 16 + offset;
    return start + 2 <= data_.size() ? start : 0;
}

SpriteSize SpriteTable::size(int index) const
{
    const size_t at = start(index);
    if (at == 0)
        return {};
    return {data_[at], data_[at + 1]};
}

void SpriteTable::draw(Page& page, const std::vector<uint8_t>& screenMask, int index, int x, int row, bool mirrored) const
{
    const int pixels = x >= 0 ? x % 4 : 0;
    drawAt(page, screenMask, index, (x - pixels) / 4, row, mirrored, 0, SpriteEffect::None, pixels);
}

double SpriteTable::middle(int index, bool mirrored, int cut) const
{
    size_t at = start(index);
    if (at == 0)
        return -1;
    const int width = data_[at];
    const int height = data_[at + 1];
    at += 2;
    double sum = 0;
    long count = 0;
    for (int column = 0; column < width; ++column) {
        for (int y = 0; y < height;) {
            if (at >= data_.size())
                return -1;
            const uint8_t n = data_[at++];
            if (n & 0x80) {
                y += (n & 0x7f) + 1;
                continue;
            }
            for (int k = 0; k <= n; ++k, ++y) {
                if (at + 4 > data_.size())
                    return -1;
                const uint8_t mask = data_[at + 3];
                at += 4;
                if (y < cut)
                    continue;
                for (int bit = 0; bit < 8; ++bit)
                    if (mask & (0x80 >> bit)) {
                        sum += column * 8 + bit + 0.5;
                        ++count;
                    }
            }
        }
    }
    if (count == 0)
        return -1;
    const double middle = sum / double(count);
    return mirrored ? width * 8 - middle : middle;
}

void SpriteTable::drawAt(Page& page, const std::vector<uint8_t>& screenMask, int index, int x, int row, bool mirrored, int cut,
                         SpriteEffect effect, int pixels) const
{
    size_t at = start(index);
    if (at == 0)
        return;
    const int width = data_[at];
    const int height = data_[at + 1];
    at += 2;
    // In bytes: x / 2, and half a byte more if x is odd (and ours, `pixels`
    // more)
    const int firstByte = x >> 1;  // rounded down, also below 0
    const int shift = (x & 1) * 4 + pixels;  // 0 to 7
    // Each byte column from the top (1000:795f): a count n, with 0x80 n + 1
    // rows left as they are, otherwise n + 1 rows of 4 bytes (blue, red,
    // green, mask)
    for (int column = 0; column < width; ++column) {
        const int byte = firstByte + (mirrored ? width - 1 - column : column);
        for (int y = 0; y < height;) {
            if (at >= data_.size())
                return;
            const uint8_t n = data_[at++];
            if (n & 0x80) {
                y += (n & 0x7f) + 1;
                continue;
            }
            for (int k = 0; k <= n; ++k, ++y) {
                if (at + 4 > data_.size())
                    return;
                uint8_t planes[3] = {data_[at], data_[at + 1], data_[at + 2]};
                uint8_t mask = data_[at + 3];
                at += 4;
                const int screenRow = row + y - cut;
                if (y < cut || screenRow < 0 || screenRow >= kScreenHeight)
                    continue;
                if (effect == SpriteEffect::Flash) {
                    // 1000:7f84: all planes the green's opposite
                    const uint8_t white = uint8_t(~planes[2] & mask);
                    planes[0] = planes[1] = planes[2] = white;
                } else if (effect == SpriteEffect::Guard) {
                    // 1000:8004: green alone becomes blue
                    const uint8_t keep = uint8_t(~planes[2] | planes[0] | planes[1]);
                    const uint8_t green = planes[2];
                    planes[2] = uint8_t(green & keep);
                    planes[0] = uint8_t(planes[0] | (green & ~keep));
                }
                if (mirrored) {
                    for (auto& b : planes)
                        b = reversed(b);
                    mask = reversed(mask);
                }
                const size_t rowAt = size_t(screenRow) * kRowBytes;
                if (shift == 0) {
                    if (byte >= 0 && byte < kRowBytes)
                        put(page, screenMask, rowAt + size_t(byte), planes, mask);
                    continue;
                }
                // Half a byte to the right (1000:7ab1; ours, any number of
                // pixels): the left part into this byte, the right one into
                // the next
                const uint8_t high[3] = {uint8_t(planes[0] >> shift), uint8_t(planes[1] >> shift),
                                         uint8_t(planes[2] >> shift)};
                const uint8_t low[3] = {uint8_t(planes[0] << (8 - shift)), uint8_t(planes[1] << (8 - shift)),
                                        uint8_t(planes[2] << (8 - shift))};
                if (byte >= 0 && byte < kRowBytes)
                    put(page, screenMask, rowAt + size_t(byte), high, uint8_t(mask >> shift));
                if (byte + 1 >= 0 && byte + 1 < kRowBytes)
                    put(page, screenMask, rowAt + size_t(byte) + 1, low, uint8_t(mask << (8 - shift)));
            }
        }
    }
}

} // namespace pop1towns
