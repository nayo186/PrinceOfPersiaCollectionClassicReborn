// Level 13's blue flame (overlay 13, TEMPLE.DAT room 4, its CUST 0x20; see
// play.h). The flame burns in its bowl (tile 0x2b) beyond a pit; the
// prince who walks into it burns for good. Killed there by the guard
// instead, his shadow rises from his body (a new one of the room, kind 1),
// jumps the pit, takes the flame, comes back and kneels at the body: the
// prince lives again, the flame in him. Meanwhile "press button" waits
// (DS:0996).

#include "core/pop2dos/play.h"

namespace pop2dos {

namespace {

constexpr int kFlameRoom = 4;
constexpr int kFlameLevel = 13;
constexpr int kFlameTile = 11;          // row 1, column 1: the bowl (DS:310c)
constexpr int kFlamePictures = 0x1cc2;  // the burst's pictures (bit 7 of the modifier)
constexpr int kFirstFlame = 0xb;        // the flame's 12 pictures: 0xb-0x16
constexpr int kFirstBurning = 0x17;     // those over the prince burning
constexpr int kFlameCust = 0x20;

} // namespace

bool Play::inFlameRoom(int room) const
{
    return number_ == kFlameLevel && room == kFlameRoom;
}

void Play::templeFlame()
{
    // 2fcd:040a: in the room with its pictures, the flame's next picture
    // (its 12 in turn; with bit 7, the burst's from the table, down to 0);
    // elsewhere it stops
    if (view_.custId() != kFlameCust) {
        trob_.state = -1;
        return;
    }
    int value = modifier_;
    if ((value & 0x80) != 0) {
        if ((value & 0xf) == 0)
            value = 0;
        else
            --value;
    } else {
        value = value < kFirstFlame ? value + 1 : 0;
    }
    modifier_ = uint16_t(value);
}

void Play::flameRoomFrame()
{
    // 2fcd:0236 (the temple's step, 2c59:0fc4, in level 13's room 4): on
    // the bowl's row, the prince near it hears its song; at it he burns
    // (sequence 0xe6, the burst); once dead, while "press button" waits
    // (DS:0996 = 1), his shadow rises
    char_ = kid_;
    if (char_.currRow == 1 && char_.seqStarted != 0xe6) {
        if (char_.x <= 0xda) {
            seqtblOffsetChar(0xe6);
            char_.x = 0xd2;
            takeHp(100);
            sound(0x39);
            if (char_.charid == 0 || char_.charid == 1)
                deathKind_ = 0x10;   // (12dc:0794)
            view_.level().setModifier(kFlameRoom, kFlameTile, 0x85);
        } else if (char_.x <= 0xec && !soundPlaying(0x3d)) {
            song(0x3d);
        } else if (char_.frame == 0xb9 && char_.currRow == 1 && char_.special != 0xc && flameShadow_ == 1) {
            shadowSeparates();
            flameShadow_ = -1;
        }
    }
    kid_ = char_;
}

void Play::shadowSeparates()
{
    // 2fcd:02e4: a new one of the room at the prince's place (its record
    // keeps what the place had), his shadow (kind 1, colours 8, one hit
    // point), rising (sequence 0xe7), with its song
    if (char_.room != kFlameRoom || number_ != kFlameLevel)
        return;
    kid_ = char_;
    Level& level = view_.level();
    const int room = char_.room;
    const int index = guardCount(room);
    if (index >= 5)
        return;
    const int at = 0x43ab + 1 + index * kGuardEntry + room * 0x74;
    std::array<uint8_t, kGuardEntry> entry{};
    for (int k = 0; k < kGuardEntry; ++k)
        entry[size_t(k)] = level.at(at + k);
    entry[0] = uint8_t(char_.currRow * 10 + char_.currCol);
    entry[1] = uint8_t(char_.x);
    entry[2] = uint8_t(char_.x >> 8);
    entry[3] = uint8_t(char_.direction);
    entry[4] = 0;
    entry[9] = 0;
    entry[0xb] = 0;
    entry[0xc] = 1;
    entry[0xd] = 0;
    addGuardEntry(entry, room);
    char_.slot = int8_t(index);
    char_.charid = 1;
    char_.hitPoints = 1;
    char_.alive = -1;
    char_.picturePalette = 8;
    setCharY();
    --char_.y;
    clearFall();
    char_.special = 0;
    char_.sword = 0;
    char_.kind23 = 0;
    seqtblOffsetChar(0xe7);
    playSeq();
    song(0x3f);
    slots_[size_t(index)] = char_;
    char_ = kid_;
}

void Play::flameShadowMind()
{
    // 2fcd:0078 (the mind of kind 1, 351b:1918, in level 13's room 4): the
    // shadow's own way, by its frame. Standing: looking left it runs from
    // the right (a running jump from columns 6 on), or turns round at the
    // left (sequence 0xe8 first); looking right it turns, or with the
    // order 0xd goes to the body and kneels (0x47). Climbing up, the burst
    // of the flame; at the body (dead frame) the prince lives again.
    int seq = -1;
    const int frame = char_.frame;
    auto stepOrTurn = [&]() {
        safeStep(0);
        if (char_.seqStarted == 0x2c)
            seq = 3;
    };
    if (frame == 0xf) {
        if (char_.direction == -1) {
            if (char_.currCol >= 6) {
                if (char_.special == 0xd)
                    seq = 0x47;
                else if (char_.currCol >= 8)
                    seq = 1;
                else
                    stepOrTurn();
            } else if (char_.special != 0xd && char_.seqStarted != 0xe8) {
                seq = 0xe8;
            } else {
                seq = 5;
                song(0x3b);
            }
        } else if (char_.special != 0xd) {
            seq = 5;
        } else if (char_.currCol < 6) {
            stepOrTurn();
        } else {
            int dx = kid_.x - char_.x;
            if (kid_.direction == char_.direction)
                dx += 6;
            if (dx != 0)
                safeStep(dx);
            else if (kid_.direction == char_.direction)
                seq = 0x47;
            else
                seq = 5;
        }
    } else if (((frame >= 1 && frame <= 0xe) || (frame >= 0x31 && frame <= 0x38)) && char_.currCol >= 6) {
        runJump(4);
    } else if (frame >= 0x67 && frame <= 0x6a) {
        ctrlShift_ = -1;
        checkGrab();
    } else if (frame == 0x5b) {
        if (!sequenceGoesBack()) {
            climbUp();
            if (char_.special == 0xd)
                char_.y = int16_t(char_.y - 2);
            if (char_.direction == 0)
                setCharCollision();
            // (1b52:0f5a: the pieces in front over it, with every frame's
            // drawing)
        }
    } else if (frame == 0x9a) {
        view_.level().setModifier(kFlameRoom, kFlameTile, 0x85);
    } else if (frame == 0x99 && char_.special == 0xd) {
        view_.putCustColours(0x30);   // (1790:2b1c(0, 0x10, 0x30, CUST first))
    } else if (char_.special == 0xd && frame == 0xb9) {
        shadowRejoins();
    } else if (frame == 0x2c) {
        seq = 0xd;
        char_.x = int16_t(charDxForward(-8));
    }
    if (seq != -1)
        seqtblOffsetChar(seq);
}

void Play::shadowRejoins()
{
    // 2fcd:0000: the prince rises (sequence 0xe7) with all his hit points,
    // the bar's message gone (1790:2104) and the order 0xd; the shadow
    // leaves (12dc:1ba2); its song
    const int slot = char_.slot;
    slots_[size_t(slot)] = char_;
    char_ = kid_;
    seqtblOffsetChar(0xe7);
    char_.alive = -1;
    char_.hitPoints = char_.maxHitPoints;
    clearMessage();
    char_.special = 0xd;
    char_.sword = 0;
    kid_ = char_;
    char_ = slots_[size_t(slot)];
    removeChar();
    song(0x3c);
}

bool Play::shadowInRoom() const
{
    // 2fcd:03ca: one of the room shown is a shadow (kind 1)
    for (int i = 0, count = int8_t(view_.level().at(0x43ab + drawnRoom_ * 0x74)); i < count && drawnRoom_ != 0; ++i)
        if (slots_[size_t(i)].charid == 1)
            return true;
    return false;
}

void Play::drawBurning(Canvas& canvas)
{
    // 2fcd:05fc (1170:07f8, the prince's frames 0x132-0x13e in level 13's
    // room 4): the flame's picture over him by the table of his frame (the
    // sword's, FRAM 1000: picture 0x17 + its first byte, moved by its third
    // and fourth), behind him
    if (char_.room != kFlameRoom || number_ != kFlameLevel)
        return;
    const std::vector<uint8_t>& table = view_.swordFrames();
    const size_t at = size_t(frameSword_) * 4;
    if (at + 4 > table.size())
        return;
    const Shape* shape = view_.custShape(table[at] + kFirstBurning);
    if (!shape)
        return;
    const int dx = int8_t(table[at + 2]);
    const int left = objX_ + (objDirection_ != 0 ? -dx : dx);   // (12dc:0390)
    const int top = objY_ + int8_t(table[at + 3]);
    drawShape(canvas, *shape, top, left, true);
}

void Play::removeChar()
{
    // 12dc:1ba2 with 12dc:1bce: Char leaves the room (its flasks off the
    // bar, gone, no hit points)
    char_.direction = 0x56;
    char_.action = 0;
    char_.alive = 0;
    char_.hitPoints = 0;
    char_.room = 0;
}

} // namespace pop2dos
