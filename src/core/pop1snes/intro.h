#pragma once

// The start of the game, as the ROM plays it (03:8000 calls them first):
// Konami's logo (03:9ca9) and the title (03:95e6), as steps of a script.

#include <array>
#include <cstdint>
#include <functional>

#include "core/pop1snes/console.h"
#include "core/pop1snes/script.h"

namespace pop1snes {

class Intro {
public:
    Intro(Console& console, Script& script) : console_(console), script_(script) {}

    // Adds the logo and the title to the script
    void start();
    // Adds the title alone (03:95e6: the loop again after the demo)
    void startTitle() { title(); }

    // The title is fully shown (its wave and dots gone), for the launcher's picture
    bool titleShown() const { return titleShown_; }

private:
    void add(std::function<void()> action, int frames = 0) { script_.add(std::move(action), frames); }
    void addFirst(std::function<void()> action, int frames = 0) { script_.addFirst(std::move(action), frames); }

    void konamiLogo();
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
    int sparkle_ = 0;               // 03:9cc5's Y
    uint8_t waveIndex_ = 0;         // $0b7f
    std::array<uint16_t, 224> wave_{};   // 7f:f3b4: BG1 and BG3's scroll, a line each
    bool titleShown_ = false;
};

} // namespace pop1snes
