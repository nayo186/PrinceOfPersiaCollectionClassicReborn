// A set of pictures of Prince of Persia 2 (see pictureSet.h)

#include "core/pop2dos/pictureSet.h"

#include <algorithm>

namespace pop2dos {

bool PictureSet::load(const DatFile& dat, int id, uint16_t rows, const DatFile* first)
{
    // SHPL: its first picture (id + 1) and how many (words), the rows the
    // game gave it (a word, 0 in the file) and how many colours (a byte);
    // then 16 colours a row, RGB, from colour 0
    const std::vector<uint8_t> data = (first && first->has("SHPL", id) ? *first : dat).resource("SHPL", id);
    if (data.size() < 7)
        return false;
    dat_ = &dat;
    first_ = first;
    id_ = id;
    count_ = data[2] | data[3] << 8;
    rows_ = rows;
    colours_.assign(data.begin() + 7, data.end());
    replaced_.clear();
    pictures_.clear();
    mirrored_.clear();
    return true;
}

void PictureSet::replace(int first, int last, int id)
{
    for (int index = first; index <= last; ++index)
        replaced_[index] = id + index;
}

const Shape* PictureSet::picture(int index, bool mirrored, uint16_t rows)
{
    if (index < 1 || index > count_)
        return nullptr;
    const auto other = replaced_.find(index);
    return resource(other != replaced_.end() ? other->second : id_ + index, mirrored, rows);
}

const Shape* PictureSet::resource(int id, bool mirrored, uint16_t rows)
{
    auto& cache = mirrored ? mirrored_ : pictures_;
    if (rows == 0)
        rows = rows_;
    const int key = rows == rows_ ? id : id | int(rows & 0x7fff) << 16;
    auto found = cache.find(key);
    if (found == cache.end()) {
        Shape shape;
        const DatFile* file = first_ && first_->has("SHAP", id) ? first_ : dat_;
        if (!file || !decodeShape(file->resource("SHAP", id), shape))
            shape = Shape{};
        // Each pixel's high 4 bits: the set's rows in order (0 stays 0, the
        // transparent one)
        int row[16] = {};
        int n = 0;
        for (int bit = 0; bit < 16 && n < 16; ++bit)
            if (rows & (1 << bit))
                row[n++] = bit;
        for (uint8_t& pixel : shape.pixels)
            if (pixel != 0)
                pixel = uint8_t(row[pixel >> 4] << 4 | (pixel & 15));
        if (mirrored)
            for (int y = 0; y < shape.height; ++y)
                std::reverse(shape.pixels.begin() + size_t(y) * shape.width,
                             shape.pixels.begin() + size_t(y + 1) * shape.width);
        found = cache.emplace(key, std::move(shape)).first;
    }
    return found->second.height > 0 ? &found->second : nullptr;
}

void PictureSet::putColours(Palette& palette) const
{
    size_t from = 0;
    for (int bit = 0; bit < 16; ++bit) {
        if (!(rows_ & (1 << bit)))
            continue;
        for (int k = 0; k < 48 && from + k < colours_.size(); ++k)
            palette[size_t(bit) * 48 + k] = colours_[from + k];
        from += 48;
    }
}

} // namespace pop2dos
