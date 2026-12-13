#include "core/pop1dos/imageSet.h"

namespace pop1dos {

namespace {
GraphicsMode currentMode = GraphicsMode::Vga;

constexpr uint16_t kEgaColors = 0x2CBA;     // DS: 16 colours (r, g, b, 0-63)

// An image resource as load_image (1cc8:1216) takes it: one starting with a
// 0 word (the 2-byte resources) gives no image
bool decodeOrEmpty(const std::vector<uint8_t>& data, Image& image)
{
    if (data.size() >= 2 && data[0] == 0 && data[1] == 0) {
        image = Image();
        return true;
    }
    return decodeImage(data, image);
}
} // namespace

void setGraphicsMode(GraphicsMode mode)
{
    currentMode = mode;
}

GraphicsMode graphicsMode()
{
    return currentMode;
}

bool egaLike(GraphicsMode mode)
{
    return mode == GraphicsMode::Ega || mode == GraphicsMode::Tandy;
}

bool cgaLike(GraphicsMode mode)
{
    return mode == GraphicsMode::Cga || mode == GraphicsMode::Hercules;
}

namespace {
const char* letterOf(GraphicsMode mode)
{
    return egaLike(mode) ? "E" : cgaLike(mode) ? "C" : "V";
}
} // namespace

const char* sceneryLetter()
{
    return letterOf(currentMode);
}

void applyModePalette(const PrinceExe& exe, GraphicsMode mode, platform::IndexedFrame& frame)
{
    if (mode == GraphicsMode::Vga)
        return;
    // The card's colours by the low bits of each index (4 in EGA, 2 in
    // CGA, as their drivers take them); those of value 0 as colour 0
    const size_t mask = egaLike(mode) ? 15 : 3;
    // CGA: palette 1, bright (BIOS mode 4): light cyan, light magenta, white
    constexpr int kCga[4] = {0, 11, 13, 15};
    const uint8_t background[3] = {frame.palette[0], frame.palette[1], frame.palette[2]};
    if (mode == GraphicsMode::Hercules) {
        constexpr uint8_t kDots[4] = {0, 0x80, 0x80, 0xFF};
        for (size_t i = 0; i < frame.palette.size(); ++i)
            frame.palette[i] = kDots[(i / 3) & 3];
        return;
    }
    for (size_t i = 0; i < frame.palette.size() / 3; ++i) {
        const size_t value = i & mask;
        int index = egaLike(mode) ? int(value) : kCga[value];
        // EGA: 1cc8:5083 sets register 13 to black, a black that is not
        // see-through
        if (egaLike(mode) && value == 13)
            index = 0;
        for (size_t k = 0; k < 3; ++k) {
            if (value == 0) {
                frame.palette[i * 3 + k] = background[k];
            } else {
                const int v = exe.byte(uint16_t(kEgaColors + index * 3 + int(k)));
                frame.palette[i * 3 + k] = uint8_t((v << 2) | (v >> 4));
            }
        }
    }
}

bool hasSceneryFiles(const std::string& gameFolder, GraphicsMode mode)
{
    std::string folder = gameFolder;
    if (!folder.empty() && folder.back() != '/' && folder.back() != '\\')
        folder += '/';
    const char* letter = letterOf(mode);
    for (const char* name : {"DUNGEON.DAT", "PALACE.DAT"}) {
        DatFile file;
        if (!file.open(folder + letter + name))
            return false;
    }
    return true;
}

bool loadImageSet(const DatFile& dat, uint16_t firstId, uint16_t rowBits, ImageSet& set, std::string& error)
{
    return loadImageSet(dat, dat, firstId, rowBits, set, error);
}

bool loadImageSet(const DatFile& paletteDat, const DatFile& dat, uint16_t firstId, uint16_t rowBits, ImageSet& set,
                  std::string& error)
{
    std::vector<uint8_t> data;
    if (!paletteDat.resource(firstId, data)) {
        error = paletteDat.error();
        return false;
    }
    // Number of images (1 byte), rows (2 bytes), number of colours (1 byte),
    // 16 colours of 3 bytes; then the CGA and EGA colours, not used in VGA
    if (data.size() < 4 + 16 * 3) {
        error = "the palette resource " + std::to_string(firstId) + " is too short";
        return false;
    }
    const int count = data[0];
    // The row is the lowest bit set of rowBits (find_first_pal_row, 1cc8:84fc)
    set.paletteRow = 0;
    for (int row = 0; row < 16; ++row) {
        if (rowBits & (1 << row)) {
            set.paletteRow = row;
            break;
        }
    }
    for (int i = 0; i < 16 * 3; ++i)
        set.colors[i] = data[4 + i] & 0x3F;
    // CGA: 16 bytes of 2-bit values from byte 52, the high bits first
    // (1cc8:8004); EGA: 32 bytes of 4-bit values from byte 68, the high
    // ones first (1cc8:8060)
    set.cgaColors.fill(0);
    set.egaColors.fill(0);
    if (data.size() >= 100) {
        for (size_t i = 0; i < 64; ++i) {
            set.cgaColors[i] = uint8_t((data[52 + i / 4] >> (6 - 2 * (i % 4))) & 3);
            set.egaColors[i] = uint8_t((data[68 + i / 2] >> (i % 2 ? 0 : 4)) & 0xF);
        }
    }
    set.images.assign(count, Image());
    for (int i = 0; i < count; ++i) {
        const uint16_t id = uint16_t(firstId + 1 + i);
        if (!dat.resource(id, data)) {
            error = dat.error();
            return false;
        }
        if (!decodeOrEmpty(data, set.images[i])) {
            error = "image " + std::to_string(id) + " cannot be decoded";
            return false;
        }
    }
    return true;
}

bool loadOptionalImages(const DatFile& dat, int first, int last, ImageSet& set, std::string& error)
{
    std::vector<uint8_t> data;
    for (int index = first - 1; index <= last - 1; ++index) {
        if (index < 0 || size_t(index) >= set.images.size())
            continue;
        const uint16_t id = uint16_t(1200 + index + 1);
        // A resource the file does not have leaves the image empty (the
        // original's loader returns a null pointer)
        if (!dat.resource(id, data)) {
            set.images[index] = Image();
            continue;
        }
        if (!decodeOrEmpty(data, set.images[index])) {
            error = "image " + std::to_string(id) + " cannot be decoded";
            return false;
        }
    }
    return true;
}

void setPaletteRow(const ImageSet& set, platform::IndexedFrame& frame)
{
    for (int i = 0; i < 16 * 3; ++i) {
        // VGA colours have 6 bits (0-63): spread them over 0-255
        const uint8_t value = set.colors[i];
        frame.palette[set.paletteRow * 16 * 3 + i] = uint8_t((value << 2) | (value >> 4));
    }
}

void drawImage(const ImageSet& set, size_t index, int x, int y, int blit, platform::IndexedFrame& frame)
{
    drawImage(set, index, x, y, blit, false, ClipRect{}, frame);
}

void drawImage(const ImageSet& set, size_t index, int x, int y, int blit, bool flipped, const ClipRect& clip,
               platform::IndexedFrame& frame)
{
    if (index >= set.images.size())
        return;
    const Image& image = set.images[index];
    // Which way the pixels are combined (draw_image in back_fore, 1000:b747)
    enum class Way { Copy, Or, Xor, Black, Transparent, Colour };
    Way way = Way::Colour;
    if (blit == 0x00)
        way = Way::Copy;
    else if (blit == 0x02)
        way = Way::Or;
    else if (blit == 0x03)
        way = Way::Xor;
    else if (blit == 0x09)
        way = Way::Black;
    else if (blit == 0x10)
        way = Way::Transparent;
    const uint8_t colour = uint8_t(blit & 0xBF);

    for (int row = 0; row < image.height; ++row) {
        const int frameY = y + row;
        if (frameY < 0 || frameY >= platform::IndexedFrame::kHeight || frameY < clip.top || frameY >= clip.bottom)
            continue;
        for (int column = 0; column < image.width; ++column) {
            const int frameX = x + column;
            if (frameX < 0 || frameX >= platform::IndexedFrame::kWidth || frameX < clip.left || frameX >= clip.right)
                continue;
            // Value 0 stays colour 0; the others go to the set's row (conv_to_8bpp, 1cc8:77fc)
            const int sourceColumn = flipped ? image.width - 1 - column : column;
            const uint8_t value = image.pixels[size_t(row) * image.width + sourceColumn];
            uint8_t source = value == 0 ? 0 : uint8_t(set.paletteRow * 16 + value);
            bool opaque = value != 0;
            if (egaLike(currentMode)) {
                // Even and odd columns; the rows counted from the bottom
                // (1cc8:7652); masks and texts as white (1 bit)
                if (image.depth == 1)
                    source = value != 0 ? 15 : 0;
                else
                    source = set.egaColors[size_t(((image.height - 1 - row) & 1) * 32 + (sourceColumn & 1) * 16 + value)];
                opaque = source != 0;
            } else if (cgaLike(currentMode)) {
                // The rows counted from the top (1cc8:7514); 1 bit as colour 3
                if (image.depth == 1)
                    source = value != 0 ? 3 : 0;
                else
                    source = set.cgaColors[size_t((row & 1) * 32 + (sourceColumn & 1) * 16 + value)];
            }
            uint8_t& target = frame.pixels[frameY * platform::IndexedFrame::kWidth + frameX];
            switch (way) {
            case Way::Copy:
                target = source;
                break;
            case Way::Or:
                target |= source;
                break;
            case Way::Xor:
                target ^= source;
                break;
            case Way::Black:
                if (opaque)
                    target = 0;
                break;
            case Way::Transparent:
                if (opaque)
                    target = source;
                break;
            case Way::Colour:
                if (opaque)
                    target = colour;
                break;
            }
        }
    }
}

} // namespace pop1dos
