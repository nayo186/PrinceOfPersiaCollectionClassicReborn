#pragma once

// A picture of Prince of Persia 2 (a SHAP resource), unpacked as the game
// does (2129:0b28 and 2129:0ed4): a header of height, width and flags, then
// the rows packed in bands, with the first game's methods (RLE, LZG; across
// or down); the 256-colour pictures also with runs in each row, where 0 is
// a transparent pixel (docs/FORMATOS.md).

#include <cstdint>
#include <vector>

namespace pop2dos {

struct Shape {
    int width = 0;
    int height = 0;
    int depth = 0;                 // bits a pixel: 1, 4 or 8
    std::vector<uint8_t> pixels;   // one value a pixel, row by row
};

// Unpacks the picture. False if its data is damaged or of an unknown kind.
bool decodeShape(const std::vector<uint8_t>& data, Shape& shape);

} // namespace pop2dos
