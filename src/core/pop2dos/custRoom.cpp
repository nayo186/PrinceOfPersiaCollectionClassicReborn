// A room drawn with its own pictures (see custRoom.h)

#include "core/pop2dos/custRoom.h"

namespace pop2dos {

namespace {
int word(const std::vector<uint8_t>& bytes, size_t at)
{
    return int16_t(bytes[at] | bytes[at + 1] << 8);
}
} // namespace

bool loadCustRoom(const DatFile& area, int room, CustRoom& cust)
{
    // The header: how many pictures (a signed byte), which (a byte, kept
    // while the next room has the same), the first SHAP; then each picture:
    // its number, y, x, layer, op, (its SHAP and memory when loaded), the
    // part shown (top, left, bottom, right), and at byte 0x14 its kind
    const std::vector<uint8_t> bytes = area.resource("CUST", (room + 159) * 25);
    if (bytes.size() < 0x1c)
        return false;
    cust.id = bytes[1];
    cust.first = word(bytes, 2);
    cust.pictures.clear();
    const int count = int8_t(bytes[0]);
    for (int i = 0; i < count; ++i) {
        const size_t at = 0x1c + size_t(i) * 25;
        if (at + 25 > bytes.size())
            break;
        CustPicture picture;
        picture.picture = int8_t(bytes[at]);
        picture.y = word(bytes, at + 1);
        picture.x = word(bytes, at + 3);
        picture.layer = bytes[at + 5];
        picture.op = bytes[at + 6];
        picture.rect = {word(bytes, at + 0xb), word(bytes, at + 0xd), word(bytes, at + 0xf), word(bytes, at + 0x11)};
        picture.kind = bytes[at + 0x14];
        cust.pictures.push_back(picture);
    }
    return true;
}

} // namespace pop2dos
