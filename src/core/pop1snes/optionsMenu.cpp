#include "core/pop1snes/optionsMenu.h"

#include <cstdio>

namespace pop1snes {

namespace {
// The pad word's buttons
constexpr uint16_t kB = 0x8000, kSelect = 0x2000, kStart = 0x1000, kUp = 0x0800, kDown = 0x0400,
                   kLeft = 0x0200, kRight = 0x0100, kA = 0x0080;
// The box: 18 letters wide, 8 rows high, in the middle of 256x224
constexpr int kColumns = 18, kRows = 8;
constexpr int kLines = 4;   // music, effects, skip, close
constexpr int kLeftX = (256 - kColumns * 8) / 2, kTopY = (224 - kRows * 8) / 2;
// The colours of the ROM's windows: dark blue, a light frame, white letters
constexpr uint32_t kBox = 0x10186b, kFrame = 0xb5bdde, kLetters = 0xffffff, kChosen = 0xffde52;
} // namespace

OptionsMenu::OptionsMenu(const Rom& rom)
{
    const uint32_t font = rom.resource(0);
    font_.resize(0x1000);
    for (uint32_t k = 0; k < 0x1000; ++k)
        font_[k] = rom.byte(font + k);
}

void OptionsMenu::open(int music, int effects, bool skipScenes)
{
    open_ = true;
    line_ = 0;
    volumes_[0] = music;
    volumes_[1] = effects;
    skipScenes_ = skipScenes;
}

bool OptionsMenu::press(uint16_t pressed)
{
    if (!open_ || !pressed)
        return false;
    if (pressed & (kB | kStart | kSelect) || ((pressed & kA) && line_ == 3)) {
        open_ = false;
        return false;
    }
    if (pressed & kDown)
        line_ = (line_ + 1) % kLines;
    else if (pressed & kUp)
        line_ = (line_ + kLines - 1) % kLines;
    else if (line_ == 2 && (pressed & (kLeft | kRight | kA))) {
        skipScenes_ = !skipScenes_;
        return true;
    } else if (line_ < 2 && (pressed & (kLeft | kRight))) {
        int& volume = volumes_[line_];
        const int changed = (pressed & kRight) ? (volume + 10 > 100 ? 100 : volume + 10)
                                               : (volume - 10 < 0 ? 0 : volume - 10);
        if (changed != volume) {
            volume = changed;
            return true;
        }
    }
    return false;
}

void OptionsMenu::text(platform::RgbFrame& out, int x, int y, const char* line, uint32_t colour) const
{
    for (; *line; ++line, x += 8) {
        // The letter's tile: plane 0 holds its points (plane 1 is full)
        const size_t tile = size_t(uint8_t(*line)) * 16;
        for (int row = 0; row < 8; ++row) {
            const uint8_t bits = font_[tile + size_t(row) * 2];
            for (int column = 0; column < 8; ++column)
                if (bits & (0x80 >> column))
                    out.pixels[size_t(y + row) * size_t(out.width) + size_t(x + column)] = colour;
        }
    }
}

void OptionsMenu::draw(const platform::RgbFrame& game, platform::RgbFrame& out) const
{
    out = game;
    if (out.width < 256 || out.height < 224)
        return;
    for (uint32_t& p : out.pixels)
        p = (p >> 1) & 0x7f7f7f;
    for (int y = kTopY; y < kTopY + kRows * 8; ++y)
        for (int x = kLeftX; x < kLeftX + kColumns * 8; ++x) {
            const bool edge = y == kTopY + 1 || y == kTopY + kRows * 8 - 2 || x == kLeftX + 1 || x == kLeftX + kColumns * 8 - 2;
            out.pixels[size_t(y) * size_t(out.width) + size_t(x)] = edge ? kFrame : kBox;
        }
    text(out, kLeftX + 8 * 5, kTopY + 8, "OPTIONS", kLetters);
    char line[24];
    std::snprintf(line, sizeof(line), "MUSIC     %3d%%", volumes_[0]);
    text(out, kLeftX + 16, kTopY + 8 * 3, line, line_ == 0 ? kChosen : kLetters);
    std::snprintf(line, sizeof(line), "EFFECTS   %3d%%", volumes_[1]);
    text(out, kLeftX + 16, kTopY + 8 * 4, line, line_ == 1 ? kChosen : kLetters);
    std::snprintf(line, sizeof(line), "SKIP      %s", skipScenes_ ? "SCENE" : "STORY");
    text(out, kLeftX + 16, kTopY + 8 * 5, line, line_ == 2 ? kChosen : kLetters);
    text(out, kLeftX + 16, kTopY + 8 * 6, "CLOSE", line_ == 3 ? kChosen : kLetters);
    text(out, kLeftX + 8, kTopY + 8 * (3 + line_), "\x7f", kChosen);
}

} // namespace pop1snes
