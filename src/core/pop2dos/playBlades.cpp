// The blades of the ruins and the temple (tiles 0xc and 0xd side by side:
// overlay 5, segment 3bda; see play.h). Someone stepping into them sets
// them going once: the two halves close across the passage and open again;
// closed, they cut whoever stands between them, and stay bloody. Their
// step (bits 0-4 of the modifier, the same in both tiles: 0 to 0x13), and
// bit 0x40 the blood, 0x80 drawn with it. The pictures of each step
// (DS:1784) are drawn with the area's tiles (ruinTiles.cpp).

#include "core/pop2dos/play.h"

namespace pop2dos {

namespace {

constexpr uint8_t kBladeLeft = 0xc;
constexpr uint8_t kBladeRight = 0xd;
constexpr int kBladeLeftCut = 0x1774;   // where each half cuts (top, left,
constexpr int kBladeRightCut = 0x177c;  // bottom, right), from the tile

} // namespace

void Play::animateBlades()
{
    // 3bda:0000 (the trob, on the right half): a step up to 0x13 (at 0
    // their sound, at 0xf the other; past 0x10 the blood drawn, if any),
    // then still; the left half takes the same step
    int step = modifier_ & 0x1f;
    if (step < 0x13) {
        ++modifier_;
        if (step == 0)
            sound(0x54);
        else if (step == 0xf)
            sound(0x53);
        else if (step >= 0x10 && (modifier_ & 0x40) != 0 && (modifier_ & 0x80) == 0)
            modifier_ = uint16_t(modifier_ | 0x80);
    } else {
        modifier_ = uint16_t(modifier_ & 0xffe0);
        trob_.state = -1;
    }
    Level& level = view_.level();
    getTile(trob_.room, trob_.tilepos % 10 - 1, trob_.tilepos / 10);
    if (tileRoom_ != 0)
        level.setModifier(tileRoom_, currTilepos_, uint16_t((currModifier_ & 0xff00) | (modifier_ & 0xff)));
}

void Play::bladesNear()
{
    // 3bda:00b2: someone alive on the floor, past the first 0x12 pixels of
    // a blade's tile, sets it going
    if (char_.charid == 7 || char_.charid == 8 || char_.charid == 0xb || char_.alive >= 0)
        return;
    if (char_.currRow * 0x3f + 0x28 > char_.y)
        return;
    const uint8_t type = getTile(char_.room, char_.currCol, char_.currRow);
    if ((type == kBladeLeft || type == kBladeRight) && columnLeft(char_.currCol) + 0x12 < char_.x)
        bladesStart(currTilepos_, tileRoom_);
}

void Play::bladesStart(int tilepos, int room)
{
    // 3bda:0412: the trob goes on the right half, if they are still
    if (currTile_ == kBladeLeft) {
        getTile(room, tileCol_ + 1, tileRow_);
        room = tileRoom_;
        tilepos = currTilepos_;
    }
    if (room != 0 && (view_.level().modifier(room, tilepos).low & 0x1f) == 0)
        addTrob(kBladeRight, 1, tilepos, room);
}

bool Play::bladesCutRect(Rect& rect)
{
    // 3bda:0264 (3bda:02f8 the steps that cut): at step 2 both halves, at
    // 0x10 the left one, at 0x11 the right one, moved to the tile
    const int step = currModifier_ & 0x1f;
    auto cut = [&](int at) {
        return Rect{program_->word(at), program_->word(at + 2), program_->word(at + 4),
                    program_->word(at + 6)};
    };
    if (step == 2) {
        const Rect a = cut(kBladeLeftCut), b = cut(kBladeRightCut);
        rect = {std::min(a.top, b.top), std::min(a.left, b.left), std::max(a.bottom, b.bottom),
                std::max(a.right, b.right)};
    } else if (step == 0x10) {
        rect = cut(kBladeLeftCut);
    } else if (step == 0x11) {
        rect = cut(kBladeRightCut);
    } else {
        return false;
    }
    const int dx = (tileCol_ + (currTile_ == kBladeRight ? 1 : 0)) * 0x20;
    const int dy = tileRow_ * 0x3f;
    rect = {rect.top + dy, rect.left + dx, rect.bottom + dy, rect.right + dx};
    return true;
}

void Play::bladesCut()
{
    // 3bda:0118: the prince or a guard (not while it crouches under them,
    // 0x2c) between closing blades of his column or the ones beside: cut
    // (sequence 0x71 and his death 5, or 0xbe), with the sound 0x55, and
    // both halves bloody. The first blade found decides
    if ((char_.charid != 0 && char_.charid != 2) || char_.seqStarted == 0x2c)
        return;
    for (int col = char_.currCol - 1; col <= char_.currCol + 1; ++col) {
        const uint8_t type = getTile(char_.room, col, char_.currRow);
        if (type != kBladeLeft && type != kBladeRight)
            continue;
        Rect cut;
        const Rect body = {char_.rect[0], char_.rect[1], char_.rect[2], char_.rect[3]};
        Rect both;
        if (bladesCutRect(cut) && intersect(cut, body, both) && (char_.frame < 0x10b || char_.frame > 0x10f)) {
            if (char_.charid == 0) {
                seqtblOffsetChar(0x71);
                deathKind_ = 5;   // (12dc:0794)
            } else {
                seqtblOffsetChar(0xbe);
                char_.alive = 1;
            }
            playSeq();
            takeHp(100);
            sound(0x55);
            Level& level = view_.level();
            const int row = tileRow_, room = char_.room;
            level.setModifier(tileRoom_, currTilepos_, uint16_t(currModifier_ | 0x40));
            getTile(room, type == kBladeLeft ? col + 1 : col - 1, row);
            if (tileRoom_ != 0)
                level.setModifier(tileRoom_, currTilepos_, uint16_t(currModifier_ | 0x40));
        }
        return;
    }
}

bool Play::bladesShut()
{
    // 3bda:0380 (3bda:03f2: steps 3-0xf): crouched under closed blades he
    // cannot stand up (in the right half, only near its left side)
    const uint8_t type = getTile(char_.room, char_.currCol, char_.currRow);
    auto closed = [&]() { const int step = currModifier_ & 0x1f; return step >= 3 && step <= 0xf; };
    if (type == kBladeLeft && closed())
        return true;
    if (type == kBladeRight) {
        getTile(char_.room, char_.currCol - 1, char_.currRow);
        if (closed() && columnLeft(char_.currCol) + 9 >= charLeft_)
            return true;
    }
    return false;
}

} // namespace pop2dos
