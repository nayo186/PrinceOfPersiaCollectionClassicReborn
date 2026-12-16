#include "util/pictureFilter.h"

#include <algorithm>
#include <thread>

#include "xbrz.h"

namespace util {

namespace {
// Scale2x (Andrea Mazzoleni, AdvanceMAME): each pixel becomes four; a corner
// takes the colour of its two neighbours when they match and the others do
// not, so that the edges' stairs become slopes
void scale2x(const std::vector<uint32_t>& source, int width, int height, std::vector<uint32_t>& target)
{
    target.resize(size_t(width) * size_t(height) * 4);
    const int out = width * 2;
    for (int y = 0; y < height; ++y) {
        const uint32_t* row = &source[size_t(y) * size_t(width)];
        const uint32_t* above = y > 0 ? row - width : row;
        const uint32_t* below = y + 1 < height ? row + width : row;
        for (int x = 0; x < width; ++x) {
            const uint32_t b = above[x], h = below[x], e = row[x];
            const uint32_t d = x > 0 ? row[x - 1] : e, f = x + 1 < width ? row[x + 1] : e;
            uint32_t e0 = e, e1 = e, e2 = e, e3 = e;
            if (b != h && d != f) {
                e0 = d == b ? d : e;
                e1 = b == f ? f : e;
                e2 = d == h ? d : e;
                e3 = h == f ? f : e;
            }
            uint32_t* top = &target[size_t(y * 2) * size_t(out) + size_t(x * 2)];
            top[0] = e0;
            top[1] = e1;
            top[out] = e2;
            top[out + 1] = e3;
        }
    }
}
} // namespace

int pictureFilterScale(PictureFilter filter)
{
    return filter == PictureFilter::Scale4x || filter == PictureFilter::Xbrz ? 4 : 1;
}

void applyPictureFilter(PictureFilter filter, const std::vector<uint32_t>& source, int width, int height,
                        std::vector<uint32_t>& target)
{
    if (filter == PictureFilter::Scale4x) {
        static thread_local std::vector<uint32_t> twice;
        scale2x(source, width, height, twice);
        scale2x(twice, width * 2, height * 2, target);
        return;
    }
    if (filter != PictureFilter::Xbrz)
        return;
    target.resize(size_t(width) * size_t(height) * 16);
    // in slices of rows, side by side (a picture every 1/120 s is too much
    // for one core)
    const unsigned cores = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
    const int slice = (height + int(cores) - 1) / int(cores);
    std::vector<std::thread> workers;
    for (int first = 0; first < height; first += slice) {
        const int last = std::min(height, first + slice);
        workers.emplace_back([&, first, last] {
            xbrz::scale(4, source.data(), target.data(), width, height, xbrz::ColorFormat::RGB, xbrz::ScalerCfg(),
                        first, last);
        });
    }
    for (std::thread& worker : workers)
        worker.join();
}

} // namespace util
