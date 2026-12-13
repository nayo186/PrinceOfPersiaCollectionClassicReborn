#pragma once

// The images of the .DAT files: a 6-byte header (height, width, flags) and
// the pixels, compressed with one of five methods. Decoded as PRINCE.EXE
// does it (decompress_image, 1cc8:7c54; docs/FORMATOS.md).

#include <cstdint>
#include <vector>

namespace pop1dos {

struct Image {
    int width = 0;
    int height = 0;
    int depth = 1;                  // bits a pixel: 1 (masks, texts) or 4 (16 colours)
    std::vector<uint8_t> pixels;    // one value a pixel (0 to 2^depth - 1), row by row
};

// Decodes an image resource. Returns false if the data is not a valid image.
bool decodeImage(const std::vector<uint8_t>& data, Image& image);

} // namespace pop1dos
