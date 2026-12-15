#include "core/pop1snes/intro.h"

#include "core/pop1snes/picture.h"
#include "core/pop1snes/text.h"

namespace pop1snes {

namespace {
constexpr uint32_t kScrollBg1H = 0x7e0229;
constexpr uint32_t kScrollBg1V = 0x7e022b;
constexpr uint32_t kScrollBg2H = 0x7e022d;
constexpr uint32_t kScrollBg2V = 0x7e022f;
constexpr uint32_t kDither = 0x7e0020;       // 03:9828's 16 bytes (a tile of BG3)
constexpr uint32_t kDitherBytes = 0x03992f;  // 8 bytes a level, read backwards
constexpr uint32_t kWaveTable = 0x039a30;    // 224 words
constexpr int kKonamiPicture = 0x10;         // resource 91
constexpr int kKonamiPreset = 3;
constexpr int kTitlePreset = 1;
constexpr int kTitleSky = 4;                 // resource 79
constexpr int kTitleName = 7;                // resource 82
// The frames the console takes to unpack the pictures and send the music
// (the screen off), measured in Mesen: 03:9f18 at frame 141, 03:9cb4 at
// 153; 03:95e6 at 673, the screen on (03:9646) at 703, 03:9657 at 743
constexpr int kKonamiUnpackFrames = 12;
constexpr int kTitleUnpackFrames = 30;
constexpr int kMusicSendFrames = 8;

} // namespace

void Intro::start()
{
    konamiLogo();
    title();
}

void Intro::rotateColours(int first, int count)
{
    // The first colour to the end, the others one back
    const uint16_t firstColour = console_.paletteCopy(first);
    for (int c = first; c < first + count - 1; ++c)
        console_.setPaletteCopy(c, console_.paletteCopy(c + 1));
    console_.setPaletteCopy(first + count - 1, firstColour);
}

void Intro::sendPalette(int frames)
{
    add([this] { console_.sendPaletteCopy(); }, frames);
}

// --- Konami's logo ---------------------------------------------------------------

void Intro::konamiLogo()
{
    // 03:9f18: the logo (a picture of two 64x28 maps) and its palette
    add([this] {
        titleShown_ = false;
        // As after switching on (the sequence starts again after the title)
        console_.clearMemories();
        console_.screenOff();
        console_.screenPreset(kKonamiPreset);
        loadWidePicture(console_, kKonamiPicture);
    }, kKonamiUnpackFrames);
    add([this] {
        copyMapRows(console_, 0x7e2000, 0x7e7c00);
        copyMapRows(console_, 0x7e2e00, 0x7e8c00);
        // 03:9fb7: the first map's right half, with six tiles of two rows blank
        copyMapRows(console_, 0x7e2040, 0x7e8400);
        const uint16_t blank = console_.ramWord(0x7e8400);
        for (uint32_t k = 0; k < 6; ++k) {
            console_.setRamWord(0x7e8484 + 2 * k, blank);
            console_.setRamWord(0x7e84c4 + 2 * k, blank);
        }
        console_.copyListed(0x03a171);
        console_.copyListed(0x03a17a);
        console_.copyListed(0x03a183);
        // Rows 0x1a-0x20 of the palettes, to the palette and its copy
        for (int row = 0; row < 7; ++row) {
            const std::array<uint16_t, 16> colours = console_.paletteRowColours(0x1a + row);
            for (int c = 0; c < 16; ++c) {
                console_.ppu.cgram[size_t(row * 16 + c)] = colours[size_t(c)];
                console_.setPaletteCopy(row * 16 + c, colours[size_t(c)]);
            }
        }
        console_.requestScrolls();
        console_.setRamWord(kScrollBg1H, 0x100);
        console_.setRamWord(kScrollBg1V, 0x400);
        console_.setRamWord(kScrollBg2H, 0);
        console_.setRamWord(kScrollBg2V, 0);
        console_.screenOn();
        sparkle_ = 0;
    });
    // 03:9cc5: BG1 slides in from the right, 8 points a frame, with its sparkle
    add([this] { konamiSlide(); });
    // 03:9d17: three turns of colours 50-63, 4 frames each
    for (int turn = 0; turn < 3; ++turn) {
        add([this] { rotateColours(50, 14); });
        sendPalette(4);
    }
    // 03:9d3e: BG1 rises, 2 points a frame
    add([this] { konamiRise(); });
    // 03:9d67: the logo's colours (rows 4-6 to rows 0-2) and their shine
    add([this] {
        console_.sound.playSong(0);   // 00:f993: Konami's tune
        for (int c = 0; c < 16; ++c)
            console_.setPaletteCopy(16 + c, console_.paletteCopy(80 + c));
    });
    sendPalette(1);
    add([this] {
        for (int c = 0; c < 16; ++c)
            console_.setPaletteCopy(32 + c, console_.paletteCopy(96 + c));
        rotateColours(18, 14);
    });
    sendPalette(1);
    for (int turn = 0; turn < 13; ++turn) {
        add([this] {
            rotateColours(18, 14);
            rotateColours(34, 14);
        });
        sendPalette(1);
    }
    add([this] { rotateColours(34, 14); });
    sendPalette(1);
    add([this] {
        for (int c = 0; c < 16; ++c)
            console_.setPaletteCopy(c, console_.paletteCopy(64 + c));
    });
    sendPalette(2);
    for (int turn = 0; turn < 11; ++turn) {
        add([this] { rotateColours(5, 11); });
        sendPalette(2);
    }
    // 03:9e45: the backdrop from black to white, a step a frame
    for (int level = 1; level < 0x20; ++level) {
        add([this, level] { console_.setPaletteCopy(0, uint16_t(level | (level << 5) | (level << 10))); });
        sendPalette(1);
    }
    // 03:9ef0: 256 frames, then to black in 20
    add([] {}, 256);
    add([this] { console_.fadeOut(); }, 20);
}

void Intro::konamiSlide()
{
    const uint16_t scroll = console_.ramWord(kScrollBg1H);
    if (scroll == 0)
        return;
    console_.setRamWord(kScrollBg1H, uint16_t(scroll - 8));
    // Four frames of a 2x2 sparkle, from the first map's columns 32-39
    const uint32_t x = uint32_t(sparkle_ & 6) * 2;
    console_.setRamWord(0x7e8480, console_.ramWord(0x7e2140 + x));
    console_.setRamWord(0x7e8482, console_.ramWord(0x7e2142 + x));
    console_.setRamWord(0x7e84c0, console_.ramWord(0x7e21c0 + x));
    console_.setRamWord(0x7e84c2, console_.ramWord(0x7e21c2 + x));
    ++sparkle_;
    console_.requestScrolls();
    // 03:a113: that row of the map to video memory (7e:8480 -> 2440)
    for (uint32_t k = 0; k < 0x80; ++k)
        console_.ppu.vram[(0x2440 * 2 + k) & 0xffff] = *console_.ram(0x7e8480 + k);
    // One frame, then the next turn
    addFirst([this] { konamiSlide(); });
    addFirst([] {}, 1);
}

void Intro::konamiRise()
{
    const uint16_t scroll = console_.ramWord(kScrollBg1V);
    if (scroll == 0x300)
        return;
    console_.setRamWord(kScrollBg1V, uint16_t(scroll - 2));
    console_.requestScrolls();
    addFirst([this] { konamiRise(); });
    addFirst([] {}, 1);
}

// --- The title ---------------------------------------------------------------------

void Intro::title()
{
    add([this] {
        console_.screenOff();
        console_.screenPreset(kTitlePreset);
        loadFont(console_, kTitlePreset);
        // The sky (BG2) and the name (BG1, in front: bit 13 set); rows 28-31 blank
        loadPicture(console_, kTitleSky);
        for (uint32_t k = 0; k < 0x100; k += 2)
            console_.setRamWord(0x7e2700 + k, 0x0380);
        console_.copyListed(0x02d1d2);
        console_.copyListed(0x02d1db);
        loadPicture(console_, kTitleName);
        for (uint32_t k = 0; k < 0x100; k += 2)
            console_.setRamWord(0x7e2700 + k, 0x0380);
        for (uint32_t k = 0; k < 0x800; k += 2)
            console_.setRamWord(0x7e2000 + k, uint16_t(console_.ramWord(0x7e2000 + k) | 0x2000));
        console_.copyListed(0x02d1e4);
        console_.copyListed(0x02d1ed);
    }, kTitleUnpackFrames);
    add([this] {
        console_.paletteRow(4, 8);
        console_.paletteRow(5, 9);
        // BG1 and BG3 on the main screen, BG2 below; BG3 and the backdrop add it
        console_.ppu.writeRegister(0x212c, 0x05);
        console_.ppu.writeRegister(0x212d, 0x02);
        console_.ppu.writeRegister(0x2130, 0x02);
        console_.ppu.writeRegister(0x2131, 0x24);
        // 03:aa9b: the letters' colours kept; 03:aabe: BG3's colours black
        loadTextColours(console_);
        for (int c = 0; c < 16; ++c)
            console_.ppu.cgram[size_t(c)] = 0;
        console_.fadeIn();
        // 03:97fb: BG3 all tile 0 in front, its tile all dots
        for (uint32_t k = 0; k < 0x800; k += 2)
            console_.setRamWord(0x7ee000 + k, 0x2000);
        console_.copyListed(0x039916);
        ditherPattern(0x20);
        // 03:98b4: the wave, BG1 and BG3's scroll a line each (HDMA 6 and 7)
        for (size_t line = 0; line < wave_.size(); ++line)
            wave_[line] = console_.rom().word(kWaveTable + uint32_t(line) * 2);
        console_.ppu.setLineScroll(0, &wave_);
        console_.ppu.setLineScroll(2, &wave_);
        console_.screenOn();
        // 03:964a: the title's music (00:f993, 0x0f); the frames its
        // sending to the sound chip takes are waited
        console_.sound.playSong(0x0f);
    }, kMusicSendFrames + 2 * 16);
    titleIn();
    add([this] { titleShown_ = true; }, 5 * 60);
    titleOut();
}

void Intro::ditherPattern(int level)
{
    // Byte k of the level's 8 to both planes of row k: BG3's colour 3 or nothing
    const uint32_t last = kDitherBytes + uint32_t(level) * 8;
    for (uint32_t row = 0; row < 8; ++row) {
        const uint8_t bits = console_.rom().byte(last - 7 + row);
        *console_.ram(kDither + 2 * row) = bits;
        *console_.ram(kDither + 2 * row + 1) = bits;
    }
    console_.copyListed(0x03991f);
}

void Intro::waveUp()
{
    // 03:9886: every line takes the next one's scroll, the last 0
    for (size_t line = 0; line + 1 < wave_.size(); ++line)
        wave_[line] = wave_[line + 1];
    wave_.back() = 0;
    if (waveIndex_ < 0xe0)
        ++waveIndex_;
}

void Intro::waveDown()
{
    // 03:98a0: every line but the first takes the one above's scroll; the
    // first, the table's word $0b7f
    for (size_t line = wave_.size() - 1; line > 0; --line)
        wave_[line] = wave_[line - 1];
    wave_[0] = console_.rom().word(kWaveTable + uint32_t(waveIndex_) * 2);
    if (waveIndex_ == 0)
        waveIndex_ = 0x10;
    --waveIndex_;
}

void Intro::titleIn()
{
    // 03:9766: the dots thin out (level 0x20 to 0) every 5 frames while
    // the wave runs up; then the wave to its end
    add([this] { waveIndex_ = 0; });
    for (int level = 0x20; level >= 0; --level) {
        add([this, level] { ditherPattern(level); });
        for (int frame = 0; frame < 5; ++frame)
            add([this] { waveUp(); }, 1);
    }
    // While $0b7f < 0xe0 (59 more frames)
    for (int frame = 33 * 5; frame < 0xe0; ++frame)
        add([this] { waveUp(); }, 1);
}

void Intro::titleOut()
{
    // 03:97a5: a new wave from the top (63 frames), then the dots back
    // (level 0 to 0x20 every 5 frames)
    add([this] { waveIndex_ = 0xdf; });
    for (int frame = 0; frame < 0xdf - 0xa0; ++frame)
        add([this] { waveDown(); }, 1);
    for (int level = 0; level <= 0x20; ++level) {
        add([this, level] { ditherPattern(level); });
        for (int frame = 0; frame < 5; ++frame)
            add([this] { waveDown(); }, 1);
    }
}

} // namespace pop1snes
