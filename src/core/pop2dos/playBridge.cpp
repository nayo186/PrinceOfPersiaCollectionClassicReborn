// The rope bridge of level 5 (room 10, overlay 12 of PRINCE.EXE at 2fcd):
// its planks (tile 0x2c) sag under whoever stands on them and creak; the
// prince and the skeleton fighting on it long enough bring it down, plank
// by plank; the skeleton keeps to it; the planks that fall swing from
// their rope or drop (moving things of kind 0xb).
#include "core/pop2dos/play.h"

#include <algorithm>
#include <cstdlib>

namespace pop2dos {

namespace {

constexpr int kSag = 0x1c87;        // the planks lower by their column (9 bytes)
constexpr int kPlankPictures = 0x1c90;   // a falling plank's picture by its step (CUST pictures)
constexpr int kPlankDy = 0x1c9a;    // and its place by its step (words)
constexpr int kPlankDx = 0x1cae;
constexpr int kColumnX = 0xd26;     // the left of each column (words)
constexpr int kRowY = 0xd40;        // the bottom of each row (words)
constexpr int kBridgeRoom = 10;
constexpr uint8_t kPlank = 0x2c;

} // namespace

bool Play::onBridgeRooms() const
{
    // The test before each of the overlay's calls: Char not on the top row,
    // in level 5's rooms 10, 7 and 12
    return char_.currRow != 0 && number_ == 5 &&
           (char_.room == kBridgeRoom || char_.room == 7 || char_.room == 12);
}

int Play::bridgeCol(int col, int room) const
{
    // 2fcd:0164: a column counted from the bridge's room (7 on its left, 12
    // on its right)
    if (number_ == 5 && room == 7)
        return col - 10;
    if (number_ == 5 && room == 12)
        return col + 10;
    return col;
}

bool Play::charOnPlank()
{
    // 2fcd:0408
    return getTile(char_.room, char_.currCol, char_.currRow) == kPlank;
}

void Play::sagOnPlank()
{
    // 2fcd:050c: on a plank (not climbing up or down: frames 0x22-0x2c), on
    // its floor lowered by its column; standing, a creaking plank moves him
    // a pixel up or down (the bridge's row 1, room 10)
    if (!charOnPlank() || (char_.frame >= 0x22 && char_.frame <= 0x2c))
        return;
    char_.y = int16_t(char_.currRow * 0x3f + 0x38 + program_->signedByte(kSag + char_.currCol));
    loadFrame();
    if ((frameFlags_ & 0x40) == 0)
        return;
    const int creak = (view_.level().modifier(kBridgeRoom, char_.currCol + 10).low >> 4) & 3;
    if (creak == 1)
        --char_.y;
    else if (creak == 2)
        ++char_.y;
}

bool Play::endGateMoving()
{
    // 2fcd:03a6: the gate of room 7 (tile 13) is going up or shut
    const Trob* trob = findTrob(13, 7);
    return trob != nullptr && (trob->state == 0 || trob->state == 2);
}

bool Play::kidOnBridge()
{
    // 2fcd:0194: the prince on a plank (standing still or dead does not
    // count); in room 7, with his sword, near the bridge while its gate
    // moves, the gate's button is pressed for him (2bda:0000)
    char_ = kid_;
    bool on = charOnPlank();
    if (on) {
        sagOnPlank();
        if (char_.frame == 0xf || char_.frame == 0xb9)
            on = false;
    } else if (char_.room == 7 && char_.sword != -1 && endGateMoving() && char_.currCol <= 5) {
        cavernGateButton(13, 7);
    }
    kid_ = char_;
    return on;
}

bool Play::guardOnBridge()
{
    // 2fcd:0206: the first of the room shown on a plank
    if (guardCount(drawnRoom_) == 0)
        return false;
    char_ = slots_[0];
    const bool on = charOnPlank();
    if (on)
        sagOnPlank();
    slots_[0] = char_;
    return on;
}

void Play::bridgeCreaks(bool kidOn, bool guardOn)
{
    // 2fcd:0454: the planks around each one on the bridge creak (all of
    // them with both), and now and then its sound
    bridgeCreak_ = 0;
    int often = 0;
    if (kidOn && guardOn) {
        bridgeCreak_ = 0xff;
        often = 1;
    } else if (kidOn || guardOn) {
        const int col = kidOn ? kid_.currCol : slots_[0].currCol;
        const int last = std::min(col + 1, 8) - 1;
        for (int bit = std::max(col - 1, 1) - 1; bit <= last; ++bit)
            bridgeCreak_ = uint8_t(bridgeCreak_ | (1 << bit));
        often = 2;
    }
    if (often != 0 && !soundPlaying(0x43) && random(often * 0x28) == 0)
        sound(0x43);
}

void Play::bridgeBreaks(bool kidOn, bool guardOn)
{
    // 2fcd:001e: both on it, close together, for 60 frames, in the middle
    // (and the prince not falling): it breaks. Three frames later a plank
    // a frame drops, from column 7 down to 3 (the first one's sound and
    // song); when none is left (or the prince falls) it is over, and the
    // prince, if on the left looking right, is set 10 forward
    if (bridgeState_ == 0) {
        if (kidOn && guardOn) {
            if (std::abs(kid_.currCol - slots_[0].currCol) <= 3) {
                ++bridgeCount_;
                if (bridgeCount_ >= 0x3c && kid_.currCol >= 4 && kid_.currCol <= 6 && slots_[0].currCol >= 5 &&
                    slots_[0].currCol <= 6 && kid_.seqStarted != 0x55)
                    bridgeState_ = 1;
            } else if (bridgeCount_ != 0) {
                --bridgeCount_;
            }
        } else if (bridgeCount_ > 1) {
            bridgeCount_ = int16_t(bridgeCount_ - 2);
        }
        return;
    }
    if (bridgeState_ < 0)
        return;
    if (bridgeState_ != 3) {
        ++bridgeState_;
        return;
    }
    int col = 7;
    for (; col >= 3; --col)
        if (bridgeFallen_[size_t(col)] == 0) {
            plankFalls(col + 10, kBridgeRoom);
            break;
        }
    if (col == 7) {
        sound(0x44);
        song(0x42);
    }
    if (col < 3 || kid_.seqStarted == 0x55) {
        bridgeState_ = -1;
        char_ = kid_;
        if (char_.currCol <= 4 && char_.direction == 0)
            char_.x = int16_t(charDxForward(10));
        kid_ = char_;
    }
}

void Play::bridgeFrame()
{
    // 2fcd:0000 (from the caverns' step, 2bda:0bea, in level 5's rooms 10,
    // 7 and 12)
    const bool kidOn = kidOnBridge();
    const bool guardOn = guardOnBridge();
    bridgeCreaks(kidOn, guardOn);
    bridgeBreaks(kidOn, guardOn);
}

void Play::bridgeRoomEntered(int room, int before)
{
    // 2fcd:0426 (entering room 10, and rooms 7 and 12 from it, 14b3:02be):
    // no plank creaks, the count starts again
    if (number_ == 5 && (room == kBridgeRoom || ((room == 7 || room == 12) && before == kBridgeRoom))) {
        bridgeCreak_ = 0;
        bridgeCount_ = 0;
    }
}

bool Play::bridgeHoldsGuard()
{
    // 2fcd:023c: Char at the bridge's end it looks to (in its first two
    // columns looking right, perhaps the prince there too; past its eighth
    // looking left): it does not turn nor step back from it
    const int col = bridgeCol(char_.currCol, char_.room);
    if (char_.direction == 0)
        return col < 2 || oppAtBridgeStart();
    return col >= 8;
}

bool Play::oppAtBridgeStart()
{
    // 2fcd:035e: the opponent in the bridge's first two columns while the
    // gate of room 7 moves
    const int col = bridgeCol(opp_.currCol, opp_.room);
    if (!endGateMoving())
        return false;
    return (opp_.direction == 0 || opp_.direction == -1) && col < 2;
}

bool Play::bridgeLetsAdvance() const
{
    // 2fcd:03d2: forward only towards the middle (column 3)
    const int col = bridgeCol(char_.currCol, char_.room);
    return char_.direction == 0 ? col < 3 : col > 3;
}

bool Play::skeletonOnBridge()
{
    // 2fcd:0286: the skeleton by the bridge (true: its usual mind). Falling
    // there it lives on; falling elsewhere it goes. Looking right: once
    // drawn (sequences 0x66, 0xd8), it takes its sword again (0x65) near the
    // bridge's end while the gate moves; if the prince is behind it, it
    // puts its sword away (03e56e) when he is at the start, or turns
    // (039b76) at the bridge's end. Looking left with him at the start, it
    // turns round 10 forward.
    const int col = bridgeCol(char_.currCol, char_.room);
    if (char_.action == 5)
        return true;
    if (char_.action == 4) {
        if (char_.currRow >= 3 || number_ != 5 ||
            (char_.room != kBridgeRoom && char_.room != 7 && char_.room != 12)) {
            char_.room = 0;   // (12dc:1ba2)
            return false;
        }
    }
    if (char_.direction == 0) {
        if (char_.seqStarted == 0x66 || char_.seqStarted == 0xd8) {
            if (col >= 9 || !endGateMoving()) {
                char_.kind23 = 2;
                char_.sword = 1;
                seqtblOffsetChar(0x65);
            }
            return false;
        }
        if (char_.x <= kid_.x)
            return true;
        if (oppAtBridgeStart()) {
            seqtblOffsetChar(char_.charid == 4 ? 0x66 : 0x54);   // 3e49:00de
            char_.sword = 0;
            char_.kind23 = 0;
            return false;
        }
        if (col >= 9) {
            turnInFight();
            return false;
        }
        return true;
    }
    if (oppAtBridgeStart()) {
        char_.direction = 0;
        char_.x = int16_t(charDxForward(10));
        return false;
    }
    return true;
}

void Play::plankTrob(int tile, int room)
{
    // 2fcd:0742: entering, a plank of the bridge is still, and creaks from
    // now on
    Level& level = view_.level();
    level.setModifier(room, tile, uint16_t(level.modifier(room, tile).low & 0xffc0));
    addTrob(kPlank, 1, tile, room);
}

void Play::animatePlank()
{
    // 2fcd:0588: in room 10 a plank where someone stands may creak: its
    // picture (CUST 3, 4 or 5 lowered by its column, 2fcd:06ce) at random;
    // elsewhere it stops. (The game keeps the plank's state in bits 0-3
    // and draws the picture at once; here the state is in bits 4-5 and the
    // picture in bits 0-3, drawn with the room.)
    if (number_ != 5 || drawnRoom_ != kBridgeRoom) {
        trob_.state = -1;
        return;
    }
    int state = (modifier_ >> 4) & 3;
    int shown = 0;
    if ((bridgeCreak_ & (1 << ((trob_.tilepos % 10 - 1) & 0x1f))) != 0) {
        const int chance = random(3);
        if (chance <= 1) {
            shown = state;
            state = 0;
        } else if (state == 0) {
            shown = state = chance - 1;
        } else {
            state = 0;
        }
    } else {
        state = 0;
    }
    modifier_ = uint16_t((modifier_ & 0xffc0) | state << 4 | shown);
}

void Play::plankFalls(int tile, int room)
{
    // 2fcd:094a: the plank leaves its tile (nothing there now, its own
    // pictures in no layer) and becomes a moving thing of kind 0xb: half of
    // them swing from the rope (steps 0-4), the others drop (steps 5-9)
    Level& level = view_.level();
    level.tileAt(room, tile) = 0;
    level.setModifier(room, tile, 0xc000);
    const int col = tile % 10, row = tile / 10;
    Mob mob;
    mob.x = int16_t(program_->word(kColumnX + col * 2));
    mob.speed = 0;
    mob.unused = 0;
    int group;
    if (random(1) != 0) {
        mob.image = 5;
        group = 2;
    } else {
        mob.image = 0;
        group = 1;
    }
    bridgeFallen_[size_t(col)] = int8_t(group);
    mob.image = int16_t(mob.image | group << 4);
    mob.room = uint8_t(room);
    mob.row = int8_t(row);
    mob.y = int16_t(program_->word(kRowY + row * 2) + program_->signedByte(kSag + col));
    mob.kind = 0xb;
    if (mobs_.size() < 30)
        mobs_.push_back(mob);
}

void Play::plankMove()
{
    // 2fcd:08f6: a step of its fall while room 10 is shown (the swinging
    // ones stop at step 4, the others leave after step 9); elsewhere it
    // leaves
    if (number_ != 5 || drawnRoom_ != kBridgeRoom) {
        mob_.speed = -1;
        return;
    }
    const int step = mob_.image & 0xf;
    const int group = (mob_.image & 0x30) >> 4;
    if ((group == 1 && step != 4) || (group == 2 && step != 9)) {
        mob_.image = int16_t((mob_.image & 0xfff0) | (step + 1));
        return;
    }
    if (group == 2 && step == 9)
        mob_.speed = -1;
}

void Play::drawPlank(Canvas& canvas, const Mob& mob)
{
    // 2fcd:0782, 2fcd:08d2: its picture by its step (the room's own), moved
    // by its step, as a thing; the pieces in front over it
    if (number_ != 5 || mob.room != drawnRoom_ || drawnRoom_ != kBridgeRoom)
        return;
    const int step = mob.image & 0xf;
    const Shape* shape = view_.custShape(program_->byte(kPlankPictures + step));
    if (!shape)
        return;
    const int left = mob.x + int16_t(program_->word(kPlankDx + step * 2));
    const int bottom = mob.y + int16_t(program_->word(kPlankDy + step * 2));
    drawShape(canvas, *shape, bottom - shape->height, left, true);
    drawFrontOver({bottom - shape->height - 1 + 0x10, left, bottom + 1, left + shape->width + 1});
}

} // namespace pop2dos
