#include "core/pop1snes/intro.h"

#include <algorithm>
#include <array>

#include "core/pop1snes/picture.h"
#include "core/pop1snes/text.h"

namespace pop1snes {

namespace {
constexpr uint32_t kScrollBg1H = 0x7e0229;
constexpr uint32_t kScrollBg1V = 0x7e022b;
constexpr uint32_t kScrollBg2H = 0x7e022d;
constexpr uint32_t kScrollBg2V = 0x7e022f;
constexpr uint32_t kDither = 0x7e0020;       // 03:9828's 16 bytes (a tile of BG3)
constexpr RomPlace kDitherBytes{0x03992f, 0x039976};  // 8 bytes a level, read backwards
constexpr RomPlace kWaveTable{0x039a30, 0x039a77};    // 224 words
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
    if (console_.rom().japan())
        masayaLogo();
    else
        konamiLogo();
    script_.mark();   // our skip: the title is the next scene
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

// As after switching on (the sequence starts again after the title), but
// the player's settings kept: each button's action and the repeat
// ($0e1d-$0e24), the sound, best times and last password ($106e-$10c8);
// wiping them left every button doing nothing
void Intro::powerOn()
{
    titleShown_ = false;
    std::array<uint8_t, 8> buttons;
    std::array<uint8_t, 0x5b> kept;
    for (uint32_t k = 0; k < buttons.size(); ++k)
        buttons[k] = *console_.ram(0x7e0e1d + k);
    for (uint32_t k = 0; k < kept.size(); ++k)
        kept[k] = *console_.ram(0x7e106e + k);
    console_.clearMemories();
    for (uint32_t k = 0; k < buttons.size(); ++k)
        *console_.ram(0x7e0e1d + k) = buttons[k];
    for (uint32_t k = 0; k < kept.size(); ++k)
        *console_.ram(0x7e106e + k) = kept[k];
}

// --- Masaya's logo (the Japanese ROM) --------------------------------------------
//
// A horse runs in from the right over two layers of stars moving left (BG2
// 2 points a frame, BG3 6), stops, rears, and the logo (BG1) comes up from
// black; then all of it to black. The horse's drawings go in phases, each
// a list of drawings (0xff: again from the start; below it, the phase's
// end): a turn takes the next one and shows it 4 frames (6 in phase 3, 1
// in phase 4).

namespace {
constexpr int kMasayaStars = 0;            // picture 0 (resource 75)
constexpr int kMasayaLogo = 1;             // wide picture 1 (resource 76)
constexpr int kMasayaPreset = 3;
constexpr uint32_t kHorseMoves = 0x03a2a1;  // x and y of each drawing
constexpr uint32_t kHorsePhases[4] = {0x03a2d9, 0x03a2e6, 0x03a2e9, 0x03a2ee};
constexpr int kHorseDrawing = 0x455;
constexpr int kHorseStand = 0x1b;          // the drawing once the phases are done
constexpr uint8_t kHorseStop = 0x27;       // where it stops running
// Measured in Mesen: 03:9e57 at frame 141, the first turn at 153
constexpr int kMasayaUnpackFrames = 12;
} // namespace

void Intro::masayaLogo()
{
    // 03:9e57
    add([this] {
        powerOn();
        phase() = loops() = step() = 0;
        horseX() = 0xff;
        console_.screenOff();                 // 00:b60b
        console_.clearVideo();                // 00:9b4e
        console_.screenPreset(kMasayaPreset); // 00:9b40
        // 00:f69c (00:f745): the backgrounds' rows 0 and 4, the horse's
        console_.paletteRow(0, 7);
        console_.paletteRow(4, 6);
        console_.paletteRow(8, 6);
        // 00:b519, 02:d131: the stars (BG2), their map's last rows empty
        loadPicture(console_, kMasayaStars);
        for (uint32_t k = 0; k < 0x100; k += 2)
            console_.setRamWord(0x7e2700 + k, 0x0380);
        for (uint32_t k = 0; k < 0x800; k += 2)
            console_.setRamWord(0x7e2000 + k, uint16_t(console_.ramWord(0x7e2000 + k) | 0x2000));
        console_.copyListed(0x02d1e4);
        console_.copyListed(0x02d1ed);
        // 00:b5c7, 03:9f73, 03:a0fa: the logo and the far stars
        loadWidePicture(console_, kMasayaLogo);
        copyMapRows(console_, 0x7e2000, 0x7e7c00);
        copyMapRows(console_, 0x7e2e00, 0x7e8c00);
        console_.copyListed(0x03a2fd);
        console_.copyListed(0x03a306);
        console_.copyListed(0x03a30f);
        // 03:9ebd: black; the stars moving; the logo off the main screen
        console_.setBrightness(0);
        console_.setAutoScroll(true, -2, 0, -6, 0);
        console_.showLayer(0, false);
        console_.screenOn();                  // 00:b60f
    }, kMasayaUnpackFrames);
    add([this] { masayaTurn(); });
}

void Intro::masayaTurn()
{
    // 03:9d1c: done (the stars stop with the next screen preset)
    if (phase() >= 7)
        return;
    masayaStep();
    // 03:9cfe: the turn's frames, the horse drawn in each; then the next
    // turn (added first, so that it runs after them)
    const int frames = phase() == 3 ? 6 : phase() == 4 ? 1 : 4;
    addFirst([this] { masayaTurn(); });
    for (int k = 0; k < frames; ++k)
        addFirst([this] { masayaHorse(); });
}

void Intro::masayaStep()
{
    const Rom& rom = console_.rom();
    int x = step() + 1;
    int value = kHorseStand;
    bool nextPhase = false;
    auto listed = [&](int list) { return int(rom.byte(kHorsePhases[list] + uint32_t(x))); };
    switch (phase()) {
    case 0:
        value = listed(0);
        nextPhase = horseX() < kHorseStop && (value & 0x80);
        break;
    case 1:
        value = listed(1);
        nextPhase = value & 0x80;
        break;
    case 2:
        value = listed(2);
        nextPhase = (value & 0x80) && loops() >= 2;
        break;
    case 3:
        value = listed(3);
        nextPhase = value & 0x80;
        break;
    case 4:
        masayaShine(step());
        nextPhase = x >= 0x30;
        break;
    case 5:
        nextPhase = step() >= 0x1e;
        break;
    default:
        break;
    }
    if (nextPhase) {
        value = 0;
        x = 0;
        loops() = 0;
        ++phase();
    }
    if (value == 0xff) {
        ++loops();
        x = 0;
    }
    step() = uint8_t(x);
    // 03:9da6: the first phase brings the screen up from black (a step
    // every 3 frames); 03:9de0: the sixth takes it down, then ends
    if (phase() == 0) {
        if (console_.fading()) {
            if (console_.fadeLevel() == 0x0f)
                console_.stopFade();
        } else if (console_.brightness() != 0x0f)
            console_.fadeIn(3);
    } else if (phase() == 6) {
        if (console_.fading()) {
            if (console_.fadeLevel() == 0) {
                console_.stopFade();
                ++phase();
            }
        } else if (console_.brightness() != 0) {
            console_.fadeOut(3);
        }
    }
}

void Intro::masayaHorse()
{
    const Rom& rom = console_.rom();
    // 03:9ee5: the sprites drawn again; 03:9ef6: running in from the right
    sprites_.startFrame();
    if (horseX() >= kHorseStop)
        --horseX();
    const int drawing = phase() < 4 ? rom.byte(kHorsePhases[phase()] + step()) : kHorseStand;
    const int x = (horseX() + rom.byte(kHorseMoves + uint32_t(drawing) * 2)) & 0xff;
    const int y = (0x7f + rom.byte(kHorseMoves + uint32_t(drawing) * 2 + 1)) & 0xff;
    sprites_.draw(kHorseDrawing + drawing, x, y, 0, 3, 0);
    sprites_.endFrame();
    // 03:a412: a frame; two when the drawing is of 12 pieces or more (the
    // horse rearing, drawings 26 and 27: the console takes a frame more to
    // unpack it; measured in Mesen, 25 of 9 pieces takes one)
    addFirst([] {}, sprites_.lastDrawingPieces() >= 12 ? 2 : 1);
}

void Intro::masayaShine(int step)
{
    // 03:9e19: 32 steps, the logo's colours (row 6) from black to full in
    // the palette's row 4; the logo on the main screen from the second
    if (step >= 0x20)
        return;
    if (step != 0)
        console_.showLayer(0, true);
    const std::array<uint16_t, 16> colours = console_.paletteRowColours(6);
    const int less = 0x1f - step;
    for (int c = 0; c < 16; ++c) {
        uint16_t result = 0;
        for (int shift = 0; shift < 15; shift += 5) {
            const int part = (colours[size_t(c)] >> shift) & 0x1f;
            result = uint16_t(result | (std::max(part - less, 0) << shift));
        }
        console_.setPaletteCopy(16 + c, result);
    }
    console_.copyToCgram(0x7e0e8d, 64, 0x20);
}

// --- Konami's logo ---------------------------------------------------------------

void Intro::konamiLogo()
{
    // 03:9f18: the logo (a picture of two 64x28 maps) and its palette
    add([this] {
        powerOn();
        console_.screenOff();
        console_.clearVideo();      // 00:9b4e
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
        console_.clearVideo();      // 00:9b4e
        console_.screenPreset(kTitlePreset);
        if (!console_.rom().japan())        // the Japanese ROM has no letters here
            loadFont(console_, kTitlePreset);   // 00:9b6c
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
        console_.copyListed(console_.rom().place({0x039916, 0x03995d}));
        ditherPattern(0x20);
        // 03:98b4: the wave, BG1 and BG3's scroll a line each (HDMA 6 and 7)
        for (size_t line = 0; line < wave_.size(); ++line)
            wave_[line] = console_.rom().word(console_.rom().place(kWaveTable) + uint32_t(line) * 2);
        console_.ppu.setLineScroll(0, &wave_);
        console_.ppu.setLineScroll(2, &wave_);
        console_.screenOn();
        // 03:964a: the title's music (00:f993, 0x0f); the frames its
        // sending to the sound chip takes are waited
        console_.sound.playSong(console_.rom().song(0x0f));
    }, kMusicSendFrames + 2 * 16);
    titleIn();
    add([this] { titleShown_ = true; }, 5 * 60);
    titleOut();
}

void Intro::ditherPattern(int level)
{
    // Byte k of the level's 8 to both planes of row k: BG3's colour 3 or nothing
    const uint32_t last = console_.rom().place(kDitherBytes) + uint32_t(level) * 8;
    for (uint32_t row = 0; row < 8; ++row) {
        const uint8_t bits = console_.rom().byte(last - 7 + row);
        *console_.ram(kDither + 2 * row) = bits;
        *console_.ram(kDither + 2 * row + 1) = bits;
    }
    console_.copyListed(console_.rom().place({0x03991f, 0x039966}));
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
    wave_[0] = console_.rom().word(console_.rom().place(kWaveTable) + uint32_t(waveIndex_) * 2);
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
