#pragma once

// A set of pictures of Prince of Persia 2 (a SHPL resource, 2e99:012a):
// picture i of set n is SHAP n + i, all with the set's colours. The game
// puts those colours in the palette rows it gives the set (a bit a row:
// 0x3ff0 for an area's, rows 4-13) and changes the high 4 bits of each
// pixel to them (2129:0afe), the first row given for 0, the next for 1...

#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "core/pop2dos/datFile.h"
#include "core/pop2dos/shape.h"

namespace pop2dos {

class PictureSet {
public:
    using Palette = std::array<uint8_t, 768>;   // 0-63, as the VGA

    // Set `id` of `dat` in those palette rows. False if the file lacks it.
    // With `first`, a file opened after it (2f74:01d4): the set and each
    // picture looked for there first, as the game looks in its open files
    bool load(const DatFile& dat, int id, uint16_t rows, const DatFile* first = nullptr);

    // How many pictures
    int count() const { return count_; }
    // Its palette rows (a bit a row)
    uint16_t rows() const { return rows_; }
    // Picture `index` (1 to count()), mirrored or not (the game turns the
    // picture itself round, 1000:14db): null if it is missing or empty
    const Shape* picture(int index, bool mirrored, uint16_t rows = 0);
    // Picture SHAP `id` of the set's file, with the set's colours (a CUST
    // room's, 14b3:0176): null if it is missing or empty
    // (`rows`: other palette rows than the set's, as 2e99:040a loads some
    // with their own: level 13's flame pictures)
    const Shape* resource(int id, bool mirrored, uint16_t rows = 0);
    // Pictures `first` to `last` taken from SHAP `id` + i instead (2e99:0288:
    // a level's other pictures of its area)
    void replace(int first, int last, int id);
    // Puts its colours in its rows of the palette (2129:082a)
    void putColours(Palette& palette) const;

private:
    const DatFile* dat_ = nullptr;
    const DatFile* first_ = nullptr;
    int id_ = 0;
    int count_ = 0;
    uint16_t rows_ = 0;
    std::vector<uint8_t> colours_;   // 16 a row, from colour 0
    std::map<int, int> replaced_;   // picture: the SHAP it comes from
    std::map<int, Shape> pictures_, mirrored_;   // by SHAP
};

} // namespace pop2dos
