#include "platform/padPicture.h"

#include <algorithm>
#include <cmath>

namespace platform {

namespace {
#include "platform/padPicture.inc"
} // namespace

int padPictureWidth()
{
    return kPictureWidth;
}

int padPictureHeight()
{
    return kPictureHeight;
}

std::array<uint32_t, 16> padPictureColours()
{
    std::array<uint32_t, 16> colours{};
    for (size_t k = 0; k < colours.size(); ++k) {
        const uint8_t* rgb = &kPicturePalette[k * 3];
        colours[k] = 0xFF000000u | (uint32_t(rgb[0]) << 16) | (uint32_t(rgb[1]) << 8) | rgb[2];
    }
    return colours;
}

std::array<uint32_t, 16> padPictureColours(uint32_t outline, uint32_t inside)
{
    constexpr float kGold[3] = {187, 155, 108}, kInside[3] = {24, 31, 41};
    const float newOutline[3] = {float(outline >> 16 & 0xff), float(outline >> 8 & 0xff), float(outline & 0xff)};
    const float newInside[3] = {float(inside >> 16 & 0xff), float(inside >> 8 & 0xff), float(inside & 0xff)};
    std::array<uint32_t, 16> colours = padPictureColours();
    for (uint32_t& colour : colours) {
        const float c[3] = {float(colour >> 16 & 0xff), float(colour >> 8 & 0xff), float(colour & 0xff)};
        // The least squares: c = a gold + f inside
        float gg = 0, gi = 0, ii = 0, cg = 0, ci = 0;
        for (int k = 0; k < 3; ++k) {
            gg += kGold[k] * kGold[k];
            gi += kGold[k] * kInside[k];
            ii += kInside[k] * kInside[k];
            cg += c[k] * kGold[k];
            ci += c[k] * kInside[k];
        }
        const float det = gg * ii - gi * gi;
        const float a = std::max(0.0f, (cg * ii - ci * gi) / det);
        const float f = std::max(0.0f, (ci * gg - cg * gi) / det);
        const float alpha = std::min(1.0f, a + f);
        if (alpha < 0.02f) {
            colour = 0;
            continue;
        }
        uint32_t made = uint32_t(alpha * 255 + 0.5f) << 24;
        for (int k = 0; k < 3; ++k) {
            const float v = (a * newOutline[k] + f * newInside[k]) / (a + f);
            made |= uint32_t(std::min(255.0f, v) + 0.5f) << (16 - 8 * k);
        }
        colour = made;
    }
    return colours;
}

void drawPadPicture(RgbFrame& picture, int x, int y, const std::array<uint32_t, 16>& colours)
{
    const size_t pixels = size_t(kPictureWidth) * size_t(kPictureHeight);
    size_t at = 0;
    for (size_t r = 0; r + 1 < sizeof(kPictureRuns) && at < pixels; r += 2) {
        const uint32_t colour = colours[kPictureRuns[r + 1] & 15];
        for (int k = 0; k < kPictureRuns[r] && at < pixels; ++k, ++at) {
            const int px = x + int(at % size_t(kPictureWidth));
            const int py = y + int(at / size_t(kPictureWidth));
            if (px >= 0 && py >= 0 && px < picture.width && py < picture.height)
                picture.pixels[size_t(py) * size_t(picture.width) + size_t(px)] = colour;
        }
    }
}

void padPicturePoint(int button, float& x, float& y)
{
    const int k = button < 0 || button > kPadPictureDpad ? 0 : button;
    x = float(kPicturePoints[k][0]);
    y = float(kPicturePoints[k][1]);
}

void drawOverlayLine(RgbFrame& picture, float x0, float y0, float x1, float y1, float width, uint32_t colour)
{
    const float half = width / 2;
    const int left = std::max(0, int(std::min(x0, x1) - half - 1));
    const int right = std::min(picture.width - 1, int(std::max(x0, x1) + half + 1));
    const int top = std::max(0, int(std::min(y0, y1) - half - 1));
    const int bottom = std::min(picture.height - 1, int(std::max(y0, y1) + half + 1));
    const float dx = x1 - x0, dy = y1 - y0;
    const float length2 = dx * dx + dy * dy;
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right; ++x) {
            const float cx = float(x) + 0.5f, cy = float(y) + 0.5f;
            float t = length2 > 0 ? ((cx - x0) * dx + (cy - y0) * dy) / length2 : 0;
            t = std::clamp(t, 0.0f, 1.0f);
            const float ox = x0 + t * dx - cx, oy = y0 + t * dy - cy;
            const float cover = std::clamp(half + 0.5f - std::sqrt(ox * ox + oy * oy), 0.0f, 1.0f);
            if (cover <= 0)
                continue;
            // Over what is there
            uint32_t& pixel = picture.pixels[size_t(y) * size_t(picture.width) + size_t(x)];
            const float under = float(pixel >> 24) / 255.0f;
            const float alpha = cover + under * (1 - cover);
            uint32_t mixed = uint32_t(std::lround(alpha * 255)) << 24;
            for (int shift = 0; shift < 24; shift += 8) {
                const float a = float((colour >> shift) & 0xFF);
                const float b = float((pixel >> shift) & 0xFF);
                const float c = alpha > 0 ? (a * cover + b * under * (1 - cover)) / alpha : 0;
                mixed |= uint32_t(std::lround(c)) << shift;
            }
            pixel = mixed;
        }
    }
}

} // namespace platform
