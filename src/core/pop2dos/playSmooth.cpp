// Not the original's: the smooth motion (the FPS option). The game goes on
// at its 12 frames a second (10 with the sword); between two of them the
// picture is drawn again with the people and the falling floors part of
// the way from where they were to where they are (see play.h)

#include "core/pop2dos/play.h"

#include <algorithm>
#include <cmath>

namespace pop2dos {

namespace {

// Where a body's picture is seen: the middle of its visible points (the
// same point of the body whatever the pose or the way it looks) and its
// bottom (the feet)
bool seenAt(const DrawStep& step, double& x, double& y)
{
    const Shape& shape = step.shape;
    if (step.fill || shape.width <= 0 || shape.height <= 0)
        return false;
    double sum = 0;
    int count = 0;
    for (int row = 0; row < shape.height; ++row)
        for (int column = 0; column < shape.width; ++column)
            if (shape.pixels[size_t(row) * shape.width + column] != 0) {
                sum += column;
                ++count;
            }
    x = step.left + (count > 0 ? sum / count : shape.width / 2.0);
    y = step.top + shape.height;
    return true;
}

} // namespace

void Play::drawOwner(Canvas& canvas, int owner, DrawStep::Role role)
{
    if (canvas.record) {
        canvas.record->owner = owner;
        canvas.record->role = role;
    }
}

void Play::drawRole(Canvas& canvas, DrawStep::Role role)
{
    if (canvas.record)
        canvas.record->role = role;
}

void Play::recordFrontOver(const Rect& rect)
{
    // The game's pieces drawn, not kept: kept only clipped to `rect`, they
    // would not cover him drawn elsewhere. Then, only kept, those of every
    // tile he may be over between two frames, clipped to all that place:
    // drawStep cuts them to his rectangle moved
    DrawRecord& record = smoothRecord_;
    const DrawStep::Role role = record.role;
    record.paused = true;
    drawFrontOver(rect);
    record.paused = false;
    record.role = DrawStep::Role::Covers;
    record.cover = rect;
    record.onlyRecord = true;
    const Rect around = {rect.top - kSmoothMostY, rect.left - kSmoothMostX, rect.bottom + kSmoothMostY,
                         rect.right + kSmoothMostX};
    const int firstRow = std::max(-1, around.top < 3 ? -1 : (around.top - 3) / 63);
    const int lastRow = std::min(2, around.bottom < 3 ? -1 : (around.bottom - 3) / 63);
    const int firstCol = std::max(0, around.left >> 5), lastCol = std::min(9, around.right >> 5);
    for (int row = firstRow; row <= lastRow; ++row)
        for (int col = firstCol; col <= lastCol; ++col)
            view_.drawFrontAgain(row, col, around);
    record.onlyRecord = false;
    record.role = role;
}

void Play::smoothBefore(Canvas& canvas)
{
    smoothRoom_ = canvas;
    smoothRoom_.record = nullptr;
    smoothRecord_.steps.clear();
    smoothRecord_.owner = 0;
    smoothRecord_.role = DrawStep::Role::Still;
    smoothRecord_.bounds = canvas.clip;
    canvas.record = &smoothRecord_;
}

void Play::smoothPeopleDrawn(Canvas& canvas)
{
    canvas.record = nullptr;
    smoothPeople_ = canvas;
}

void Play::smoothAfter(const Canvas& canvas, bool turned)
{
    // What the bar (and anything after the people) changed, and the whole
    // bar (its black hides whatever went under it)
    smoothOver_.clear();
    const size_t barStart = size_t(kBarTop) * Canvas::kWidth;
    for (size_t i = 0; i < canvas.pixels.size(); ++i)
        if (i >= barStart || canvas.pixels[i] != smoothPeople_.pixels[i])
            smoothOver_.push_back({int(i), canvas.pixels[i]});
    smoothTurned_ = turned;
    // Where each body is seen now, and where it was in the frame before
    // (only if the same room was shown)
    smoothSeenBefore_ = std::move(smoothSeen_);
    smoothRoomBefore_ = smoothRoomShown_;
    smoothSeen_.clear();
    smoothRoomShown_ = drawnRoom_;
    for (const DrawStep& step : smoothRecord_.steps) {
        Seen seen;
        if (step.role != DrawStep::Role::Body || step.owner == 0 || !seenAt(step, seen.x, seen.y))
            continue;
        seen.owner = step.owner;
        smoothSeen_.push_back(seen);
    }
}

bool Play::drawBetweenFrames(double t, Canvas& out) const
{
    constexpr double kMostX = kSmoothMostX, kMostY = kSmoothMostY;
    if (smoothRoomShown_ != smoothRoomBefore_ || smoothRoomShown_ == 0)
        return false;
    const double back = 1.0 - std::clamp(t, 0.0, 1.0);
    std::vector<std::pair<int, std::pair<int, int>>> shifts;   // owner, its shift
    for (const Seen& now : smoothSeen_) {
        const auto before = std::find_if(smoothSeenBefore_.begin(), smoothSeenBefore_.end(),
                                         [&](const Seen& seen) { return seen.owner == now.owner; });
        if (before == smoothSeenBefore_.end())
            continue;
        const double dx = now.x - before->x, dy = now.y - before->y;
        if (std::abs(dx) > kMostX || std::abs(dy) > kMostY)
            continue;
        const int shiftX = int(std::lround(-dx * back)), shiftY = int(std::lround(-dy * back));
        if (shiftX != 0 || shiftY != 0)
            shifts.push_back({now.owner, {shiftX, shiftY}});
    }
    if (shifts.empty())
        return false;
    out = smoothRoom_;
    for (const DrawStep& step : smoothRecord_.steps) {
        int dx = 0, dy = 0;
        if (step.owner != 0)
            for (const auto& shift : shifts)
                if (shift.first == step.owner) {
                    dx = shift.second.first;
                    dy = shift.second.second;
                    break;
                }
        drawStep(out, step, dx, dy, smoothRecord_.bounds);
    }
    for (const auto& over : smoothOver_)
        out.pixels[size_t(over.first)] = over.second;
    if (smoothTurned_)
        for (int top = 0, bottom = Canvas::kHeight - 1; top < bottom; ++top, --bottom)
            std::swap_ranges(out.pixels.begin() + top * Canvas::kWidth,
                             out.pixels.begin() + (top + 1) * Canvas::kWidth,
                             out.pixels.begin() + bottom * Canvas::kWidth);
    return true;
}

} // namespace pop2dos
