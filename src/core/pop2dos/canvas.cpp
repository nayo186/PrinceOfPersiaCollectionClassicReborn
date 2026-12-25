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
    if (canvas.record && !canvas.record->paused) {
        DrawStep step;
        step.role = canvas.record->role;
        step.owner = canvas.record->owner;
        step.clip = canvas.clip;
        step.fill = true;
        step.rect = rect;
        step.colour = colour;
        step.cover = canvas.record->cover;
        canvas.record->steps.push_back(std::move(step));
        if (canvas.record->onlyRecord)
            return;
    }
    const Rect r = clipped(canvas, rect);
    for (int y = r.top; y < r.bottom; ++y)
        for (int x = r.left; x < r.right; ++x)
            canvas.at(x, y) = colour;
}

void drawShape(Canvas& canvas, const Shape& shape, int top, int left, bool transparent)
{
    if (canvas.record && !canvas.record->paused) {
        DrawStep step;
        step.role = canvas.record->role;
        step.owner = canvas.record->owner;
        step.clip = canvas.clip;
        step.shape = shape;
        step.top = top;
        step.left = left;
        step.transparent = transparent;
        step.cover = canvas.record->cover;
        canvas.record->steps.push_back(std::move(step));
        if (canvas.record->onlyRecord)
            return;
    }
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

void drawStep(Canvas& canvas, const DrawStep& step, int dx, int dy, const Rect& bounds)
{
    const bool moves = step.role == DrawStep::Role::Body || step.role == DrawStep::Role::Moves;
    const Rect clip = canvas.clip;
    canvas.clip = step.clip;
    if (step.role == DrawStep::Role::Covers) {
        // the piece in place, only over the owner where it is now
        const Rect cover = {step.cover.top + dy, step.cover.left + dx, step.cover.bottom + dy,
                            step.cover.right + dx};
        Rect inside;
        if (intersect(step.clip, cover, inside) && intersect(inside, bounds, canvas.clip)) {
            if (step.fill)
                fillRect(canvas, step.rect, step.colour);
            else
                drawShape(canvas, step.shape, step.top, step.left, step.transparent);
        }
        canvas.clip = clip;
        return;
    }
    if (step.role != DrawStep::Role::Still && (dx != 0 || dy != 0)) {
        const Rect shifted = {step.clip.top + dy, step.clip.left + dx, step.clip.bottom + dy, step.clip.right + dx};
        if (!intersect(shifted, bounds, canvas.clip)) {
            canvas.clip = clip;
            return;
        }
    }
    const int x = moves ? dx : 0, y = moves ? dy : 0;
    if (step.fill)
        fillRect(canvas, {step.rect.top + y, step.rect.left + x, step.rect.bottom + y, step.rect.right + x},
                 step.colour);
    else
        drawShape(canvas, step.shape, step.top + y, step.left + x, step.transparent);
    canvas.clip = clip;
}

} // namespace pop2dos
