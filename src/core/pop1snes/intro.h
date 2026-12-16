#pragma once

// The start of the game, as the ROM plays it (03:8000 calls them first):
// Konami's logo (03:9ca9; the Japanese ROM: Masaya's, 03:9cf0) and the
// title (03:95e6), as steps of a script.

#include <array>
#include <cstdint>
#include <functional>

#include "core/pop1snes/console.h"
#include "core/pop1snes/script.h"
#include "core/pop1snes/sprites.h"

namespace pop1snes {

class Intro {
public:
    Intro(Console& console, Script& script, Sprites& sprites)
        : console_(console), script_(script), sprites_(sprites)
    {
    }

    // Adds the logo and the title to the script
    void start();
    // Adds the title alone (03:95e6: the loop again after the demo)
    void startTitle() { title(); }

    // The title is fully shown (its wave and dots gone), for the launcher's picture
    bool titleShown() const { return titleShown_; }

private:
    void add(std::function<void()> action, int frames = 0) { script_.add(std::move(action), frames); }
    void addFirst(std::function<void()> action, int frames = 0) { script_.addFirst(std::move(action), frames); }

    void powerOn();                 // the memory wiped as after switching on
    void konamiLogo();
    void masayaLogo();
    void masayaTurn();              // 03:9cfb: a turn of the horse and the logo
    void masayaStep();              // 03:9d24: the next drawing, the phase
    void masayaHorse();             // 03:9ef6: the horse drawn
    void masayaShine(int step);     // 03:9e19: the logo, from black
    void konamiSlide();
    void konamiRise();
    void title();
    void titleIn();
    void titleOut();

    void rotateColours(int first, int count);  // 03:9d1d, 9e83, 9e9d, 9eb7
    void sendPalette(int frames);              // 03:9e55, 9e5d
    void ditherPattern(int level);             // 03:9828 + 984d
    void waveUp();                             // 03:9797
    void waveDown();                           // 03:97d8

    Console& console_;
    Script& script_;
    Sprites& sprites_;
    // $0b7b-$0b7e: the logo's phase, the lists done, the drawing, the horse's x
    uint8_t& phase() { return *console_.ram(0x7e0b7b); }
    uint8_t& loops() { return *console_.ram(0x7e0b7c); }
    uint8_t& step() { return *console_.ram(0x7e0b7d); }
    uint8_t& horseX() { return *console_.ram(0x7e0b7e); }
    int sparkle_ = 0;               // 03:9cc5's Y
    uint8_t waveIndex_ = 0;         // $0b7f
    std::array<uint16_t, 224> wave_{};   // 7f:f3b4: BG1 and BG3's scroll, a line each
    bool titleShown_ = false;
};

} // namespace pop1snes
