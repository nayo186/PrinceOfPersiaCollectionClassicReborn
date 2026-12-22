#pragma once

// The FM Towns screen as the game uses it: the FMR's mode of 640 x 400 with
// 3 planes (8 colours) and two pages, one shown while the other is drawn
// (ports 0xFF82 and 0xFF83). A byte of a plane is 8 pixels, the leftmost
// in its highest bit; the colour of a pixel is blue + 2 x red + 4 x green
// (planes 0, 1, 2). The palette: 8 colours of 4 bits a component.

#include <array>
#include <cstdint>
#include <vector>

#include "platform/rgbFrame.h"

namespace pop1towns {

constexpr int kScreenWidth = 640;
constexpr int kScreenHeight = 400;
constexpr int kRowBytes = 80;                          // a row of a plane
constexpr int kPageBytes = kRowBytes * kScreenHeight;  // 32000, shown
constexpr int kPageMemory = 0x8000;                    // a page's memory: the rest is not shown

struct Page {
    std::array<std::vector<uint8_t>, 3> planes;
    Page();
    void clear();
};

struct Screen {
    std::array<Page, 2> pages;
    int shown = 0;                    // the page on the screen
    std::array<uint16_t, 8> palette{};  // 0GRB words, as the game's tables

    // A palette of 8 words (0GRB, 4 bits each) at `at` of those bytes
    // (little-endian); missing bytes leave black
    void setPalette(const std::vector<uint8_t>& bytes, size_t at, int first = 0, int count = 8);

    // Step `step` (0-15) of the game's dissolve (1000:ad8a): page 1's pixels
    // of one of 8 rows copied over page 0's through a mask of 4 of their 8
    // bits (16 steps: the whole page)
    void dissolveIn(int step);
    // The same steps to black (1000:aca9): page 0's pixels cleared
    void dissolveOut(int step);
    // The end's finer ones, of 64 steps with 2 bits a row: page 1 over
    // page 0 (SUBPROG.COM 2810:5804) and to black (1000:ad03)
    void fineDissolveIn(int step);
    void fineDissolveOut(int step);

    // The shown page in colours
    void toFrame(platform::RgbFrame& frame) const;
};

} // namespace pop1towns
