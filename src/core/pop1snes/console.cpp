#include "core/pop1snes/console.h"

namespace pop1snes {

namespace {
constexpr uint32_t kPresets = 0x009fda;   // 00:9b87's table
constexpr int kPresetSize = 0x39;
constexpr uint32_t kDefaultPalette = 0x00a130;
constexpr int kPaletteResource = 0x45;    // 03:a811: the backgrounds' palettes
constexpr int kSpritePaletteResource = 0x44;  // 03:a838: the sprites'
constexpr uint32_t kPaletteRowRam = 0x7e0b99;  // 03:a8a5: the last row read
constexpr uint32_t kPaletteCopy = 0x7e0e6d;
constexpr uint32_t kScrolls = 0x7e0229;   // $0229-$0238: BG1-BG4, horizontal and vertical
} // namespace

void Console::clearMemories()
{
    wram.fill(0);
    ppu.vram.fill(0);
    ppu.cgram.fill(0);
    ppu.oam.fill(0);
}

uint8_t* Console::ram(uint32_t address)
{
    const uint32_t bank = (address >> 16) & 0xff;
    if (bank == 0x7e || bank == 0x7f)
        return &wram[address - 0x7e0000];
    return &wram[address & 0x1fff];
}

uint16_t Console::ramWord(uint32_t address)
{
    return uint16_t(*ram(address) | (*ram(address + 1) << 8));
}

void Console::setRamWord(uint32_t address, uint16_t value)
{
    *ram(address) = uint8_t(value);
    *ram(address + 1) = uint8_t(value >> 8);
}

void Console::copyListed(uint32_t entry)
{
    const uint16_t vramAddress = rom_.word(entry);
    const uint32_t source = rom_.word(entry + 4) | (uint32_t(rom_.byte(entry + 6)) << 16);
    const uint16_t size = rom_.word(entry + 7);
    // Mode 1 to $2118: the bytes in order to the video memory
    for (uint32_t k = 0; k < size; ++k) {
        ppu.vram[(size_t(vramAddress) * 2 + k) & 0xffff] = *ram(source + k);
    }
}

void Console::copyColumnToVram(uint32_t source, uint16_t vramWord, int words)
{
    for (int k = 0; k < words; ++k) {
        const size_t at = (size_t(vramWord + k * 32) * 2) & 0xffff;
        ppu.vram[at] = *ram(source + uint32_t(k) * 2);
        ppu.vram[at + 1] = *ram(source + uint32_t(k) * 2 + 1);
    }
}

void Console::copyToVram(uint32_t source, uint16_t vramWord, uint32_t bytes)
{
    for (uint32_t k = 0; k < bytes; ++k)
        ppu.vram[(size_t(vramWord) * 2 + k) & 0xffff] = *ram(source + k);
}

void Console::hdmaLines(uint32_t table, std::array<uint16_t, util::SnesPpu::kHeight>& lines) const
{
    size_t line = 0;
    for (uint32_t at = table; line < lines.size();) {
        const int count = rom_.byte(at);
        if (count == 0)
            break;
        // (bit 7: new values every line; not in these tables)
        const uint16_t value = rom_.word(at + 1);
        for (int k = 0; k < (count & 0x7f) && line < lines.size(); ++k)
            lines[line++] = value;
        at += 3;
    }
    for (; line < lines.size(); ++line)
        lines[line] = line ? lines[line - 1] : 0;
}

void Console::levelWindows()
{
    hdmaLines(0x00839e, lineWindowSelects);
    hdmaLines(*ram(0x7e0568) == 0xfe ? 0x00838c : 0x00837f, lineWindow1);
    ppu.setLineWindows(&lineWindow1, nullptr, &lineWindowSelects);
}

void Console::copyToCgram(uint32_t source, int colour, uint32_t bytes)
{
    for (uint32_t k = 0; k + 1 < bytes; k += 2)
        ppu.cgram[size_t(colour + int(k / 2)) & 0xff] = uint16_t(ramWord(source + k) & 0x7fff);
}

void Console::screenPreset(int n)
{
    const uint32_t t = kPresets + uint32_t(n) * kPresetSize;
    auto at = [&](int k) { return rom_.byte(t + uint32_t(k)); };
    screen_ = at(0);
    fading_ = false;
    mosaic_ = false;
    // 00:9b93: $0215 cleared, so the layers no longer move by themselves
    // (00:a4aa) nor change on the main screen
    autoScroll_ = false;
    layerChange_ = false;
    *ram(0x7e020a) = uint8_t(n);   // the preset in use (00:8c23 reads it)
    // No per-line DMA ($023a = 0)
    for (int b = 0; b < 3; ++b)
        ppu.setLineScroll(b, nullptr);
    ppu.setLineWindows(nullptr, nullptr, nullptr);
    ppu.writeRegister(0x2100, at(0));
    // 9c26: colour maths, windows, the screens
    ppu.writeRegister(0x2130, at(0x05));
    ppu.writeRegister(0x2131, at(0x06));
    ppu.writeRegister(0x2132, at(0x07));
    for (int r = 0; r < 3; ++r)
        ppu.writeRegister(uint16_t(0x2123 + r), uint8_t((at(0x08 + 2 * r) & 0x0f) | (at(0x09 + 2 * r) << 4)));
    for (int r = 0; r < 4; ++r)
        ppu.writeRegister(uint16_t(0x2126 + r), at(0x0e + r));
    ppu.writeRegister(0x212a, uint8_t((at(0x12) & 3) | ((at(0x13) & 3) << 2) | ((at(0x14) & 3) << 4) | ((at(0x15) & 1) << 7)));
    ppu.writeRegister(0x212b, uint8_t((at(0x16) & 3) | ((at(0x17) & 3) << 2)));
    ppu.writeRegister(0x212e, at(0x1a));
    ppu.writeRegister(0x212f, at(0x1b));
    ppu.writeRegister(0x212c, at(0x18));
    ppu.writeRegister(0x212d, at(0x19));
    // 9cf4: the sprites' size and tiles (the bytes turned through the carry)
    ppu.writeRegister(0x2101, uint8_t(((at(0x1c) & 0x0e) << 4) | ((at(0x1d) >> 5) & 3)));
    // 9d15: mode, the backgrounds' tiles and maps
    ppu.writeRegister(0x2105, uint8_t((at(0x1e) & 0x0f) | (at(0x1f) << 4)));
    ppu.writeRegister(0x210b, uint8_t((at(0x2d) >> 4) | (at(0x2e) & 0xf0)));
    ppu.writeRegister(0x210c, uint8_t((at(0x2f) >> 4) | (at(0x30) & 0xf0)));
    for (int b = 0; b < 4; ++b)
        ppu.writeRegister(uint16_t(0x2107 + b), uint8_t((at(0x31 + b) & 0xfc) | (at(0x35 + b) & 3)));
    // The scrolls: horizontal 0, vertical ffff (9de3), written by 9ee9
    for (int b = 0; b < 4; ++b) {
        setRamWord(kScrolls + uint32_t(b) * 4, 0);
        setRamWord(kScrolls + uint32_t(b) * 4 + 2, 0xffff);
    }
    screenRequest_ = -1;   // $0215 = 0
    writeScrolls();
    // 9f1c: the whole palette from 00:a130
    for (int c = 0; c < 256; ++c)
        ppu.cgram[size_t(c)] = rom_.word(kDefaultPalette + uint32_t(c) * 2);
}

std::array<uint16_t, 16> Console::paletteRowColours(int row, int resource) const
{
    std::array<uint16_t, 16> colours{};
    const uint32_t start = rom_.resource(resource) + uint32_t(row) * 32;
    for (int c = 0; c < 16; ++c)
        colours[size_t(c)] = rom_.word(start + uint32_t(c) * 2);
    return colours;
}

void Console::paletteRowScaled(int target, int row, int level)
{
    const std::array<uint16_t, 16> colours =
        paletteRowColours(row, (target & 0x10) ? kSpritePaletteResource : kPaletteResource);
    for (int c = 0; c < 16; ++c) {
        uint16_t value = 0;
        for (int shift = 0; shift <= 10; shift += 5) {
            const int part = (colours[size_t(c)] >> shift) & 0x1f;
            value = uint16_t(value | ((((part * level) + 0x20) >> 6) & 0x1f) << shift);
        }
        ppu.cgram[size_t((target & 0x0f) * 16 + c)] = value;
    }
}

void Console::paletteRow(int target, int row)
{
    const std::array<uint16_t, 16> colours =
        paletteRowColours(row, (target & 0x10) ? kSpritePaletteResource : kPaletteResource);
    for (int c = 0; c < 16; ++c) {
        setRamWord(kPaletteRowRam + uint32_t(c) * 2, colours[size_t(c)]);
        ppu.cgram[size_t((target & 0x0f) * 16 + c)] = colours[size_t(c)];
    }
}

uint16_t Console::paletteCopy(int colour)
{
    return ramWord(kPaletteCopy + uint32_t(colour) * 2);
}

void Console::setPaletteCopy(int colour, uint16_t value)
{
    setRamWord(kPaletteCopy + uint32_t(colour) * 2, value);
}

void Console::sendPaletteCopy()
{
    for (int c = 0; c < 64; ++c)
        ppu.cgram[size_t(c)] = ramWord(kPaletteCopy + uint32_t(c) * 2);
}

void Console::screenOff()
{
    ppu.writeRegister(0x2100, 0x8f);
    screen_ |= 0x80;
}

void Console::screenOn()
{
    writeScrolls();
    screen_ &= 0x7f;
}

void Console::writeScrolls()
{
    for (int b = 0; b < 4; ++b) {
        const uint16_t h = ramWord(kScrolls + uint32_t(b) * 4), v = ramWord(kScrolls + uint32_t(b) * 4 + 2);
        ppu.writeRegister(uint16_t(0x210d + 2 * b), uint8_t(h));
        ppu.writeRegister(uint16_t(0x210d + 2 * b), uint8_t(h >> 8));
        ppu.writeRegister(uint16_t(0x210e + 2 * b), uint8_t(v));
        ppu.writeRegister(uint16_t(0x210e + 2 * b), uint8_t(v >> 8));
    }
}

void Console::clearVideo()
{
    screen_ = 0x8f;
    ppu.writeRegister(0x2100, 0x8f);
    ppu.writeRegister(0x2106, 0);
    ppu.vram.fill(0);
    ppu.clearMarks();
    ppu.clearOutlined();
    for (size_t k = 0; k < 512; k += 4) {
        ppu.oam[k] = 1;
        ppu.oam[k + 1] = 0xe0;
        ppu.oam[k + 2] = 0;
        ppu.oam[k + 3] = 0;
    }
    for (size_t k = 512; k < 544; ++k)
        ppu.oam[k] = 0x55;
}

void Console::setAutoScroll(bool on, int bg2x, int bg2y, int bg3x, int bg3y)
{
    autoScroll_ = on;
    autoMove_[0] = bg2x;
    autoMove_[1] = bg2y;
    autoMove_[2] = bg3x;
    autoMove_[3] = bg3y;
    for (uint16_t& at : autoAt_)
        at = 0;
}

void Console::fadeIn(int frames)
{
    fadeLevel_ = 0;
    fadeSpeed_ = 0x01;
    fadeDivisor_ = uint8_t(frames);
    fadeCount_ = 0;
    fading_ = true;
    screen_ = 0x0f;
}

void Console::fadeOut(int frames)
{
    fadeLevel_ = 0x0f;
    fadeSpeed_ = 0x81;
    fadeDivisor_ = uint8_t(frames);
    fadeCount_ = 0;
    fading_ = true;
    screen_ = 0;
}

void Console::fadeOutMosaic(int frames)
{
    fadeOut(frames);
    mosaic_ = true;
    mosaicLevel_ = 0x0f;
    mosaicCount_ = 0;
}

void Console::frameInterrupt()
{
    // a355: the frames counted ($02)
    setRamWord(0x7e0002, uint16_t(ramWord(0x7e0002) + 1));
    // a38c: the mosaic's size; a399: the brightness of the fade (keeping
    // $020c's blank bit), or $020c (and $020e, no mosaic: a3ad)
    ppu.writeRegister(0x2106, mosaic_ ? mosaicLevel_ : 0);
    ppu.writeRegister(0x2100, fading_ ? uint8_t((screen_ & 0x80) | fadeLevel_) : screen_);
    // a477: the shake
    if (shake_ > 0) {
        --shake_;
        const uint8_t v = (shake_ & 2) ? 0x00 : 0xff;
        for (uint16_t reg : {0x210e, 0x2110, 0x2112}) {
            ppu.writeRegister(reg, v);
            ppu.writeRegister(reg, v);
        }
    }
    // a67f: what was asked for by $0228
    if (screenRequest_ == 0) {
        writeScrolls();
    } else if (screenRequest_ == 1) {
        ppu.writeRegister(0x212c, 0x17);
        ppu.writeRegister(0x212d, 0x00);
        ppu.writeRegister(0x2130, 0x00);
        ppu.writeRegister(0x2131, 0x00);
    } else if (screenRequest_ == 2) {
        ppu.writeRegister(0x212c, 0x03);
        ppu.writeRegister(0x212d, 0x04);
        ppu.writeRegister(0x2130, 0x02);
        ppu.writeRegister(0x2131, 0x03);
    }
    screenRequest_ = -1;
    // 00:a4ff: the layers moved by themselves; 00:a623: one on or off
    if (autoScroll_) {
        for (int k = 0; k < 4; ++k) {
            autoAt_[k] = uint16_t((autoAt_[k] + autoMove_[k]) & 0x1fff);
            ppu.writeRegister(uint16_t(0x210f + k), uint8_t(autoAt_[k]));
            ppu.writeRegister(uint16_t(0x210f + k), uint8_t(autoAt_[k] >> 8));
        }
    }
    if (layerChange_) {
        layerChange_ = false;
        const uint8_t main = ppu.mainScreen();
        ppu.writeRegister(0x212c, uint8_t(layerOn_ ? main | (1 << layerBit_) : main & ~(1 << layerBit_)));
    }
    // a3f7: the fade's next step
    if (!fading_)
        return;
    // a436: the mosaic's step at the fade's pace (1 each `frames`), 0x10 more
    if (mosaic_) {
        const int step = 1 + mosaicCount_;
        if (step < fadeDivisor_) {
            mosaicCount_ = uint8_t(step);
        } else {
            mosaicCount_ = uint8_t(step - fadeDivisor_);
            if (mosaicLevel_ < 0xf0)
                mosaicLevel_ = uint8_t(mosaicLevel_ + 0x10);
        }
    }
    const int sum = (fadeSpeed_ & 0x7f) + fadeCount_;
    if (sum < fadeDivisor_) {
        fadeCount_ = uint8_t(sum);
        return;
    }
    fadeCount_ = uint8_t(sum - fadeDivisor_);
    if (!(fadeSpeed_ & 0x80)) {
        if (fadeLevel_ < 0x0f)
            ++fadeLevel_;
    } else if (fadeLevel_ > 0)
        --fadeLevel_;
}

} // namespace pop1snes
