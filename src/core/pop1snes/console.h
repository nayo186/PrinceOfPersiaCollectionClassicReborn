#pragma once

// What the ROM's program works on: the console's work RAM, its picture chip
// (util::SnesPpu) and the pieces of the program every screen shares: the
// copies to video memory listed in the ROM, the palettes, the screen
// presets of 00:9b87 and the brightness fade the frame interrupt
// (00:a3f7) advances. Addresses as in docs/POP1_SNES.md.

#include <array>
#include <cstdint>

#include "core/pop1snes/rom.h"
#include "core/pop1snes/sound.h"
#include "core/pop1snes/translation.h"
#include "util/snesPpu.h"

namespace pop1snes {

class Console {
public:
    explicit Console(const Rom& rom) : sound(rom), rom_(rom) {}

    util::SnesPpu ppu;
    // The sound unit and the ROM's sound library
    Sound sound;
    // Ours: the texts in another language, if one was chosen
    Translation translation;

    // Work RAM, video memory, palette and sprites cleared, as when switched on
    void clearMemories();
    // 00:9b4e (00:9e0b): the screen dark, the video memory all 0, the
    // sprites out of sight (y e0) and their high table 0x55
    void clearVideo();

    // Work RAM: 7e:0000-7f:ffff (bank 00's 0000-1fff is 7e:0000-1fff)
    std::array<uint8_t, 0x20000> wram{};

    // The work RAM at a console address (bank 7e/7f, or 00-3f below 2000)
    uint8_t* ram(uint32_t address);
    uint16_t ramWord(uint32_t address);
    void setRamWord(uint32_t address, uint16_t value);

    // A copy to video memory described by 9 bytes of the ROM (03:a787,
    // 02:d18c): word address, DMA mode, register, source (3 bytes), size
    void copyListed(uint32_t entry);

    // 01:c759, kinds 1 and 3 of the copy queue ($0806-$080d): bytes of the
    // work RAM to video memory (a word address) or to the palette (a colour)
    void copyToVram(uint32_t source, uint16_t vramWord, uint32_t bytes);
    // Kind 5 of the copy queue (03:a7cd): `words` words down a map's column
    // (video memory a row of 32 words apart)
    void copyColumnToVram(uint32_t source, uint16_t vramWord, int words);
    void copyToCgram(uint32_t source, int colour, uint32_t bytes);

    // 00:9b87: the screen's registers from preset n of the table at 00:9fda
    // (57 bytes each), the scrolls reset and the palette of 00:a130
    void screenPreset(int n);

    // 03:a7ee + 03:a8d7: row `row` of the palettes, 16 colours, into the
    // palette's row `target & 15` (and $0b99); `target` below 16 takes the
    // backgrounds' palettes (resource 69), 16-31 the sprites' (resource 68)
    void paletteRow(int target, int row);
    // 03:ab17: the same, its colours times level/64 (03:a9e1)
    void paletteRowScaled(int target, int row, int level);
    // 03:a7ee only: the row's 16 colours
    std::array<uint16_t, 16> paletteRowColours(int row, int resource = 0x45) const;

    // The palette's copy in RAM ($0e6d, 256 colours) and 03:a142: its
    // first 64 colours sent to the palette
    uint16_t paletteCopy(int colour);
    void setPaletteCopy(int colour, uint16_t value);
    void sendPaletteCopy();

    // 00:cf04: the screen off (forced blank); 00:cf22: on again, with the
    // scrolls written
    void screenOff();
    void screenOn();

    // The scrolls ($0229-$0238, BG1-BG4, horizontal then vertical) written
    // to the registers (00:9ee9), now or by the next frame interrupt
    // ($0215 bit 5 with $0228 = 0: 00:a6bc)
    void writeScrolls();
    void requestScrolls() { screenRequest_ = 0; }
    // 00:a477: the screen shaken for `frames` frames ($021e; $0215 bit 3):
    // the backgrounds a point up and down every 2 frames
    void shake(int frames) { shake_ = frames; }
    // $0228 with $0215 bit 5: what the next frame interrupt sets (00:a67f):
    // 0 the scrolls; 1 BG1-BG3 and the sprites, no colour maths; 2 BG1 and
    // BG2 with BG3 added from below (the story's glowing letters)
    void requestScreen(int setting) { screenRequest_ = setting; }

    // The brightness fade ($0215 bit 0, $0216-$0219): 03:a2d3 from black,
    // a step every `frames` frames (2; 02:b45a: 3); 03:9ef0 to black, a step every `frames` frames
    // (1; 03:a2f4: 2)
    void fadeIn(int frames = 2);
    void fadeOut(int frames = 1);
    // 01:9f09: to black and, at the same pace, the points growing into
    // blocks of up to 16 (the mosaic, $0215 bit 1, $021a-$021d): a level's end
    void fadeOutMosaic(int frames);
    // The fade's brightness now ($0216), and the fade stopped (02:c86a:
    // $0215 bits 0-1 cleared; the brightness then $020c's)
    int fadeLevel() const { return fadeLevel_; }
    void stopFade() { fading_ = false; mosaic_ = false; }
    // $020c: the brightness when no fade runs (00:a3ad)
    void setBrightness(uint8_t value) { screen_ = value; }
    uint8_t brightness() const { return screen_; }
    // $0215 bit 0: a fade running (it stays set until the game clears it)
    bool fading() const { return fading_; }

    // $0215 bit 4 and $021f bits 1-2 (00:a4ff): BG2 and BG3 moved every
    // frame by these points ($0222-$0225, from $022d-$0233); false stops it,
    // as a screen preset does
    void setAutoScroll(bool on, int bg2x = 0, int bg2y = 0, int bg3x = 0, int bg3y = 0);
    // $021f bits 4-7 (00:a623): a layer (bit 0 BG1...) taken off the main
    // screen or put back on, at the next frame interrupt
    void showLayer(int bit, bool on) { layerBit_ = bit; layerOn_ = on; layerChange_ = true; }

    // The frame interrupt's work (00:a34a): the brightness of this frame,
    // then the fade's next step
    void frameInterrupt();

    const Rom& rom() const { return rom_; }

    // What the per-line DMA (HDMA) sends to the windows: window 1's and
    // 2's ends (low byte left, high byte right) and $2123/$2124, a word a line
    std::array<uint16_t, util::SnesPpu::kHeight> lineWindow1{}, lineWindow2{}, lineWindowSelects{};
    // 00:cf3c (after each room, 00:b655): window 1 and the layers' windows
    // by lines: the sides hidden, and the top 16 lines (12 with a room
    // above, $0568 not fe); none on the last 16
    void levelWindows();
    // A table of the ROM for the per-line DMA (two registers a line, each
    // count's lines the same) into a word a line
    void hdmaLines(uint32_t table, std::array<uint16_t, util::SnesPpu::kHeight>& lines) const;

private:
    const Rom& rom_;
    uint8_t screen_ = 0x8f;     // $020c
    bool autoScroll_ = false;
    int autoMove_[4] = {};      // $0222-$0225
    uint16_t autoAt_[4] = {};   // $022d-$0233
    bool layerChange_ = false, layerOn_ = false;
    int layerBit_ = 0;
    bool fading_ = false;       // $0215 bit 0
    bool mosaic_ = false;       // $0215 bit 1
    uint8_t mosaicLevel_ = 0;   // $021a ($2106)
    uint8_t mosaicCount_ = 0;   // $021d
    uint8_t fadeLevel_ = 0;     // $0216
    uint8_t fadeSpeed_ = 0;     // $0217 (bit 7: darker)
    uint8_t fadeDivisor_ = 1;   // $0218
    uint8_t fadeCount_ = 0;     // $0219
    int screenRequest_ = -1;
    int shake_ = 0;    // $0228 when $0215 bit 5 is set, else -1
};

} // namespace pop1snes
