#pragma once

// A set of images with its palette ("chtab"), as load_sprites_from_file
// (1cc8:104a) loads it: a first resource with the number of images and 16
// colours, then the images in the following resources.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/pop1dos/datFile.h"
#include "core/pop1dos/image.h"
#include "core/pop1dos/princeExe.h"
#include "platform/indexedFrame.h"

namespace pop1dos {

// The graphics card the game draws for (DS:3135 of PRINCE.EXE: 5 VGA,
// 3 EGA, 1 CGA, 4 Tandy, 2 Hercules). The others draw the same images with
// the colours of those cards and their own scenery files (E... and C...DAT):
// Tandy as EGA, Hercules as CGA on a one-colour screen.
enum class GraphicsMode { Vga, Ega, Cga, Tandy, Hercules };

// True for the modes drawn with the EGA colours (EGA, Tandy) and for those
// drawn with the CGA ones (CGA, Hercules).
bool egaLike(GraphicsMode mode);
bool cgaLike(GraphicsMode mode);

// The mode the images are drawn in from now on (VGA at first).
void setGraphicsMode(GraphicsMode mode);
GraphicsMode graphicsMode();

// The letter of the scenery files of the mode ("V", "E" or "C", DS:382).
const char* sceneryLetter();

// For a frame drawn in a mode other than VGA, its palette made the card's:
// EGA and Tandy their 16 colours with 13 black (the registers of 1cc8:5083
// and 1cc8:4163) for each index & 15, CGA black, light cyan, light magenta
// and white (BIOS mode 4) for each index & 3. Colour 0 stays as it is
// (black, or a flash). Hercules: each value of 2 bits is two dots of the
// screen, off or on: black, grey (one dot of two) or white, and no flashes
// (its BIOS has no background colour). Nothing in VGA.
void applyModePalette(const PrinceExe& exe, GraphicsMode mode, platform::IndexedFrame& frame);

// True if the game folder has the scenery files of `mode`.
bool hasSceneryFiles(const std::string& gameFolder, GraphicsMode mode);

struct ImageSet {
    // Row of 16 colours of the VGA palette the set uses (0-15): a pixel of
    // value n (not 0) is shown with colour row * 16 + n
    int paletteRow = 0;
    // The set's 16 colours, VGA style: red, green, blue from 0 to 63
    std::array<uint8_t, 16 * 3> colors{};
    // The colours of each of the 16 values in EGA (0-15) and CGA (0-3):
    // four tables of 16, for even and odd columns and alternate rows
    // (copy_palette, 1cc8:80aa)
    std::array<uint8_t, 64> egaColors{};
    std::array<uint8_t, 64> cgaColors{};
    // The images; an empty one (width 0) where the game has none
    std::vector<Image> images;
};

// Loads the set whose palette resource is `firstId` (the images follow it),
// into the palette row given by `rowBits` (the lowest bit set: 0x800 is row
// 11). Returns false if a resource is missing or wrong; `error` says why.
bool loadImageSet(const DatFile& dat, uint16_t firstId, uint16_t rowBits, ImageSet& set, std::string& error);
// The same, with the palette resource taken from `paletteDat` (the game
// opens another file first that has it, as GUARD1.DAT for GUARD.DAT).
bool loadImageSet(const DatFile& paletteDat, const DatFile& dat, uint16_t firstId, uint16_t rowBits, ImageSet& set,
                  std::string& error);

// Replaces images first-1 to last-1 of the set with resources 1201 + index,
// as load_opt_sprites (1cc8:12e8) does; where the file has none, the image
// becomes empty. Returns false if one cannot be decoded; `error` says why.
bool loadOptionalImages(const DatFile& dat, int first, int last, ImageSet& set, std::string& error);

// Puts the set's 16 colours into its row of the frame's palette
// (set_loaded_palette, 1cc8:8572).
void setPaletteRow(const ImageSet& set, platform::IndexedFrame& frame);

// Draws image `index` of the set with its top left corner at (x, y),
// clipped to the frame, as the VGA driver of PRINCE.EXE does (1cc8:6384,
// 1cc8:2270, 1cc8:619b) with the blitter `blit`: 0 copy, 2 OR, 3 XOR,
// 9 black where the image is not 0, 0x10 transparent; the others paint
// colour (blit & 0xBF) where the image is not 0. An empty image draws nothing.
// In EGA and CGA the values become the card's colours first (1cc8:7652,
// 1cc8:7514); the transparent parts are those of colour 0 in EGA and those
// of value 0 in CGA (draw_image_transp, 1cc8:13ba).
void drawImage(const ImageSet& set, size_t index, int x, int y, int blit, platform::IndexedFrame& frame);

// The part of the screen an image may draw on: x from left to right - 1,
// y from top to bottom - 1 (the clip rectangle of the original's driver).
struct ClipRect {
    int left = 0;
    int top = 0;
    int right = platform::IndexedFrame::kWidth;
    int bottom = platform::IndexedFrame::kHeight;
};

// As drawImage, but only inside `clip`, and mirrored left to right if
// `flipped` (flip_img, 1cc8:15de: the people's images look left; the game
// mirrors them to look right).
void drawImage(const ImageSet& set, size_t index, int x, int y, int blit, bool flipped, const ClipRect& clip,
               platform::IndexedFrame& frame);

} // namespace pop1dos
