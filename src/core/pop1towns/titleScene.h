#pragma once

// The title's scene, as SUBPROG.COM plays it (function 0xE with DX=2,
// 2810:49bb), over the city that MAIN.COM drew on the page not shown:
// the city dissolved in (64 steps), "a game by Jordan Mechner" (TITLE4)
// dissolved in and out, then the name and the credits (TITLE2, TITLE3),
// the water of the city's lake shimmering all the while. Its song is the
// caller's to start (song 18).

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/pop1towns/gameCd.h"
#include "core/pop1towns/screen.h"

namespace pop1towns {

class TitleScene {
public:
    // Reads its pictures and SUBPROG.COM's tables (the dissolve's order,
    // the water's masks). False, with a reason in `error`, if one is missing.
    bool load(const GameCd& cd, const std::vector<uint8_t>& subprogram, std::string& error);

    // Starts it: page 1 has the city, page 0 is black
    void start(Screen& screen);
    // A frame of it; false when it has ended (page 1 then the one written)
    bool tick(Screen& screen);
    // The name of the game is fully on the screen
    bool nameShown() const { return step_ == Step::NameHeld; }

private:
    enum class Step { CityIn, Wait, ByIn, ByHeld, ByOut, NameIn, NameHeld, Done };
    void enter(Step step);
    // Step `step` (0-63) of a dissolve from page 1 to page 0: one of every
    // 8 rows from `first` up to `end` (offsets in a plane), `bytes` of each,
    // through a mask of one bit (2810:4e7c, 2810:4aeb)
    void dissolve(Screen& screen, int step, int first, int end, int bytes) const;
    // The lake's water kept as it is on page 1 (2810:4c5e)
    void keepWater(const Page& page);
    // The water drawn again through the next masks (2810:4cdf, 2810:4d1d)
    void shimmer(Page& page);

    std::vector<uint8_t> name_;      // TITLE2.DAT
    std::vector<uint8_t> credits_;   // TITLE3.DAT (the CD's)
    std::vector<uint8_t> by_;        // TITLE4.DAT
    std::array<uint8_t, 8> rowOrder_{};    // 2810:6144
    std::array<uint8_t, 64> bitOrder_{};   // 2810:616c
    std::array<uint16_t, 8> waterMasks_{}; // 2810:61cc, turned as the water moves
    int waterTurns_ = 0;                   // [f279]
    std::vector<uint8_t> water_;           // the water kept, row by row, plane by plane
    std::vector<uint8_t> behindBy_;        // the city behind TITLE4, plane by plane
    Step step_ = Step::Done;
    int frames_ = 0;
};

} // namespace pop1towns
