// The screen's canvas and its drawing (see canvas.h)

#include "core/pop2dos/canvas.h"

#include <algorithm>

namespace pop2dos {

namespace {
// The part of `rect` inside the canvas' clipping rectangle
Rect clipped(const Canvas& canvas, const Rect& rect)
{
    return {std::max(rect.top, canvas.clip.top), std::max(rect.left, canvas.clip.left),
            std::min(rect.bottom, canvas.clip.bottom), std::min(rect.right, canvas.clip.right)};
}
} // namespace

bool intersect(const Rect& a, const Rect& b, Rect& out)
{
    const int left = std::max(a.left, b.left), right = std::min(a.right, b.right);
    const int top = std::max(a.top, b.top), bottom = std::min(a.bottom, b.bottom);
    if (left < right && top < bottom) {
        out = {top, left, bottom, right};
        return true;
    }
    out = {};
    return false;
}

Rect unite(const Rect& a, const Rect& b)
{
    return {std::min(a.top, b.top), std::min(a.left, b.left), std::max(a.bottom, b.bottom),
            std::max(a.right, b.right)};
}

void fillRect(Canvas& canvas, const Rect& rect, uint8_t colour)
{
    const Rect r = clipped(canvas, rect);
    for (int y = r.top; y < r.bottom; ++y)
        for (int x = r.left; x < r.right; ++x)
            canvas.at(x, y) = colour;
}

void drawShape(Canvas& canvas, const Shape& shape, int top, int left, bool transparent)
{
    const Rect r = clipped(canvas, {top, left, top + shape.height, left + shape.width});
    for (int y = r.top; y < r.bottom; ++y)
        for (int x = r.left; x < r.right; ++x) {
            const uint8_t value = shape.pixels[size_t(y - top) * shape.width + (x - left)];
            if (!transparent || value != 0)
                canvas.at(x, y) = value;
        }
}

void copyRect(const Canvas& from, Canvas& to, const Rect& rect)
{
    const Rect r = clipped(to, rect);
    for (int y = r.top; y < r.bottom; ++y)
        for (int x = r.left; x < r.right; ++x)
            to.at(x, y) = from.at(x, y);
}

} // namespace pop2dos
