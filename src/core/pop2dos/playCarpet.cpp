// Level 5's flying carpet (overlay 11, CAVERNS.DAT room 3, its CUST 0; see
// play.h). The carpet lies on the floor (tile 0x12); the prince who
// crouches on it sits down (sequence 0x80) and it takes him up: through the
// hatch in the ceiling (tile 0x1b, opened and shut by a button) the level
// ends; against it shut he is crushed.

#include "core/pop2dos/play.h"

#include <algorithm>

namespace pop2dos {

namespace {

constexpr int kCarpetLevel = 5;
constexpr int kCarpetRoom = 3;
constexpr int kHatchTile = 6;           // row 0, column 6
constexpr int kCarpetShapes = 25303;    // SHAP and PALS of the area
constexpr int kCarpetPictures = 0x1c32; // the picture of each step (+ 25304)
constexpr int kCarpetPlaces = 0x1c50;   // dy, dx of each step from the prince

} // namespace

void Play::carpetRoomEntered(int room)
{
    // 2fcd:0000 / 2fcd:0012: entering the room, its carpet (DS:2b76) lies
    // still and its song plays; leaving it, gone
    const bool here = number_ == kCarpetLevel && room == kCarpetRoom;
    if (carpetHere_ && !here)
        stopSound(0x21);   // (2129:83d2(0x2731))
    carpetHere_ = here;
    if (!carpetHere_)
        return;
    carpetCount_ = 0;
    carpetCrash_ = 0;
    song(0x21);
}

bool Play::hatchOpen()
{
    // 2fcd:06ce: the hatch over the carpet open (its state 3)
    getTile(kCarpetRoom, kHatchTile % 10, kHatchTile / 10);
    return (currModifier_ & 7) >= 3;
}

int Play::hatchButton(int tile, int room)
{
    // 2fcd:0786 (1b52:12cc for tile 0x1b): its button, if not down already,
    // opens it shut (0) or shuts it open (3)
    if ((currModifier_ & 0x800) != 0)
        return -1;
    const uint16_t value = view_.level().modifier(room, tile).low;
    if (value == 0)
        return 0;
    if (value == 3)
        return 1;
    return -1;
}

void Play::animateHatch()
{
    // 2fcd:0676: opening (state 0) or shutting, a step a frame through its
    // 4 pictures, with its sounds when it starts
    const int step = modifier_ & 7;
    if (trob_.state == 0) {
        if (step >= 3) {
            trob_.state = -1;
            return;
        }
        if (step == 0)
            sound(0x4e);
        modifier_ = uint16_t((modifier_ & ~7) | (step + 1));
    } else {
        if (step == 0) {
            trob_.state = -1;
            return;
        }
        if (step == 3)
            sound(0x4f);
        modifier_ = uint16_t((modifier_ & ~7) | (step - 1));
    }
}

bool Play::carpetUnder()
{
    // OVL1 038400 (level 5's room 3): crouched on the carpet or just past it
    if (number_ != kCarpetLevel || char_.room != kCarpetRoom || char_.seqStarted == 0x11 ||
        char_.seqStarted == 0x14)
        return false;
    return getTileAtChar() == 0x12 || getTile(char_.room, char_.currCol - 1, char_.currRow) == 0x12;
}

void Play::carpetSits()
{
    // 2fcd:05e8: he sits on it (sequence 0x80) at its place; its song says
    // whether the hatch is open
    if (!carpetHere_)
        return;
    seqtblOffsetChar(0x80);
    char_.x = char_.direction == 0 ? 0x120 : 0x10c;
    song(hatchOpen() ? 0x22 : 0x23);
}

void Play::carpetFrame()
{
    // 2fcd:04fa (his frame 0x127, sitting on it): the first time, it
    // leaves the floor; up in the top row with the hatch shut, it is
    // crushed (sequence 0x81, the order 0xa, sound 0x24) and so is he
    if (!carpetHere_)
        return;
    if (carpetCount_ == 0 && char_.frame == 0x127) {
        carpetCount_ = 1;
        // (12dc:00fa(3, 3, 2), 1b52:17fc: in level 5's room 3, its tile
        // goes, modifier 0xc000)
        getTile(kCarpetRoom, 3, 2);
        Level& level = view_.level();
        level.tileAt(tileRoom_, currTilepos_) = 0;
        level.setModifier(tileRoom_, currTilepos_, 0xc000);
        return;
    }
    if (carpetCrash_ == 0 && char_.y < 0x37 && !hatchOpen()) {
        carpetCount_ = 1;
        carpetCrash_ = 1;
        char_.y = 0x14;
        char_.special = 0xa;
        seqtblOffsetChar(0x81);
        sound(0x24);
        return;
    }
    if (carpetCrash_ != 0 && carpetCount_ >= 1) {
        takeHp(100);
        if (char_.charid == 0 || char_.charid == 1)
            deathKind_ = 9;   // (12dc:0794)
    }
}

int Play::carpetStep() const
{
    // 2fcd:0360: flying, it waves (9 steps, 2 frames each); crushed, the
    // last picture
    if (carpetCrash_ == 0)
        return (carpetCount_ / 2) % 9;
    return std::min(carpetCount_ + 8, 9);
}

void Play::drawCarpet(Canvas& canvas)
{
    // 2fcd:044a with 2fcd:023a (1170:07f8, his frame 0x127): the carpet
    // under him, its picture and place by its step (8 more to the left
    // looking right: 20 less), in front; every frame a step more; crushed,
    // its colours go (PALS 25303 palettes 0-7 in row 2)
    if (!carpetHere_ || carpetCount_ == 0)
        return;
    const int step = carpetStep();
    const int picture = kCarpetShapes + 1 + program_->word(kCarpetPictures + step * 2);
    // (2fcd:002a: loaded with the prince's set's rows (DS:60ea) and row 2:
    // his colours and its own)
    RoomPictures& pictures = view_.pictures();
    const Shape* shape = pictures.sets[4].resource(picture, false, uint16_t(pictures.sets[2].rows() | 0x0004));
    if (shape) {
        const int y = objY_ + int16_t(program_->word(kCarpetPlaces + step * 4));
        int x = objX_ + int16_t(program_->word(kCarpetPlaces + step * 4 + 2));
        if (objDirection_ == 0)
            x -= 0x14;
        drawShape(canvas, *shape, y - shape->height, x, true);
        drawFrontOver({y - shape->height, x, y, x + shape->width});
    }
    if (carpetCrash_ != 0 && carpetCount_ - 4 >= 0 && carpetCount_ - 4 < 8)
        view_.putAreaColours(kCarpetShapes, carpetCount_ - 4, 0x20);
    ++carpetCount_;
}

} // namespace pop2dos
