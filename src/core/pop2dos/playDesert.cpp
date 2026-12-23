// Level 2's desert (overlay 3; see play.h). The beach, room 1: six sand
// spots (tile 0x1e, row 1, columns 2-7) rise when he comes in, each after a
// while, and sink when he walks off one (sunk, they swallow him: 12dc:09f8);
// the door in the rock (tile 4, column 0) opens when only the one with the
// mark (DS:2b6a, the door's carving) is up and he is off it, and through
// it, on the left, the level ends. The sea of the
// other rooms moves (its pictures, its colours), and beyond the rocks of
// room 3 he cannot go.

#include "core/pop2dos/play.h"

namespace pop2dos {

namespace {

constexpr int kSandRoom = 1;
constexpr int kDoorTile = 10;          // row 1, column 0
constexpr int kFirstSpot = 12;         // row 1, column 2
constexpr int kSpots = 6;
constexpr uint8_t kSpotType = 0x1e;

} // namespace

void Play::desertRoomEntered(int room)
{
    // 2bda:0380 (CUST 6, room 1): the door's carving and the spot with the
    // mark chosen once in the level (DS:14a0 = 0xff at its start: 2bda:0324);
    // the column he stood on forgotten
    if (view_.level().area() != Area::Desert || room != kSandRoom)
        return;
    sandLastCol_ = -1;
    if (sandVariant_ < 0) {
        sandVariant_ = int8_t(random(2));
        sandTarget_ = int8_t(random(4) + 1);
    }
    showDesertSand();
}

void Play::showDesertSand()
{
    DesertSand sand;
    sand.target = sandTarget_;
    sand.variant = sandVariant_ < 0 ? 2 : sandVariant_;
    view_.setDesertSand(sand);
}

void Play::desertFrame()
{
    // 2bda:0170: the colours of the sea, the prince's step, the door; the
    // waves' sound out of room 1, the beach's song in it
    desertColours();
    desertKid();
    desertDoorCount();
    if (drawnRoom_ != kSandRoom) {
        if (!soundPlaying(0x26))
            sound(0x26);
        if (soundPlaying(0xfb))
            stopSound(0xfb);
        return;
    }
    if (soundPlaying(0xfb)) {
        if (soundPlaying(0x26))
            stopSound(0x26);
        return;
    }
    // (2bda:01d0: not after the song of his death, nor while the music
    // plays, a spot moves or the door counts)
    if (kid_.special == 7 || kid_.alive >= 0 || soundPlaying(musicSong_) || nthTrob(1, kSpotType) ||
        (doorModifier() & 0x1f) != 0)
        return;
    beachSong();
}

void Play::beachSong()
{
    // 2bda:0000: the beach's song (with the music on, DS:2085 bit 1: here
    // always)
    song(0xfb);
}

void Play::desertColours()
{
    // 2bda:011a: out of room 1, every 3 frames, three runs of the sea's
    // colours turn
    if (drawnRoom_ == kSandRoom || frameCount_ % 3 != 0)
        return;
    view_.rotateColours(0xb0, 0xd);
    view_.rotateColours(0xc4, 4);
    view_.rotateColours(0xbf, 5);
}

bool Play::isStepFrame(int frame)
{
    // 2bda:032a: the frames with his feet on the ground
    return frame == 0xf || frame == 0x6d || frame == 7 || frame == 0x2e || (frame >= 0xb && frame <= 0xe) ||
           frame == 0x26 || frame == 0x2c || frame == 0x1a || frame == 0x9e || frame == 0xaa || frame == 0xab;
}

void Play::desertKid()
{
    // 2bda:020a: in room 1, walking off a spot (columns 2-7) it sinks, and
    // off the one with the mark its song; the column he stands on kept; out
    // on the left (through the door) the next level, standing (sequence 2).
    // In room 3, past the rocks (x 0x1e9) he stops (and a gull, now and
    // then)
    char_ = kid_;
    if (char_.room == kSandRoom) {
        if (char_.currCol != sandLastCol_ && isStepFrame(char_.frame) && sandLastCol_ >= 2 &&
            sandLastCol_ <= 7 && stepOnSpot(sandLastCol_ + 10) && sandTarget_ - sandLastCol_ == -2)
            song(0x29);
        if (isStepFrame(char_.frame))
            sandLastCol_ = char_.currCol;
        if (char_.x < 0x82) {
            if (number_ == nextLevel_) {
                ++nextLevel_;
                seqtblOffsetChar(2);
            } else {
                seqtblOffsetChar(2);
                pendingSound_ = -1;
            }
        }
    } else if (char_.room == 3 && char_.x >= 0x1e9) {
        if (ctrlUp_ != 0 || ctrlDown_ != 0 || (char_.direction == 0 && ctrlForward_ != 0)) {
            seqtblOffsetChar(2);
            setCharY();   // (12dc:07b0)
        }
        if (!soundPlaying(0x2e) && (ctrlShift_ < 0 || random(0x14) == 0))
            sound(0x2e);
    }
    kid_ = char_;
}

uint16_t Play::doorModifier()
{
    return view_.level().modifier(kSandRoom, kDoorTile).low;
}

void Play::desertDoorCount()
{
    // 2bda:002a: with the door shut (bits 0-4), its count (bits 8-12) goes
    // on while every spot but the one with the mark is down, that one up
    // (down too once the count passed 10) and he did not last stand on it;
    // at 6 a song, at 9 a sound, at 10 the marked spot sinks, at 0x14 the
    // door opens (its song); else the count starts again
    Level& level = view_.level();
    uint16_t door = doorModifier();
    if ((door & 0x1f) != 0)
        return;
    int count = (door >> 8) & 0x1f;
    bool good = sandTarget_ - sandLastCol_ != -2;
    for (int i = 0; good && i < kSpots; ++i) {
        const int state = level.modifier(kSandRoom, kFirstSpot + i).low & 0xf;
        if ((state != 0 && i != sandTarget_) || (state == 0 && i == sandTarget_ && count < 10))
            good = false;
    }
    if (!good) {
        door &= 0xe0ff;
    } else if (count >= 0x14) {
        // 2bda:0620: the door opens (once)
        if (!findTrob(kDoorTile, kSandRoom)) {
            addTrob(4, 1, kDoorTile, kSandRoom);
            song(0x27);
        }
    } else {
        if (count == 6)
            song(0x25);
        else if (count == 9)
            sound(0x2d);
        else if (count == 10)
            stepOnSpot(sandTarget_ + kFirstSpot);
        ++count;
        door = uint16_t((door & 0xe0ff) | (count << 8));
    }
    level.setModifier(kSandRoom, kDoorTile, door);
}

int Play::sandSpot(int state, int tile, int room)
{
    // 2bda:0a18: a spot told to rise (3: entering the room, after a random
    // wait 0x15-0x1e frames, bits 4-8) or to sink (1: he walked off it; if
    // it is up, its sound); one already up told to rise, at the last
    // column with no other moving, the beach's song. (2bda:0904 then drops
    // the screen copy kept over it, DS:5fee: here the whole screen is drawn)
    Level& level = view_.level();
    uint16_t mod = level.modifier(room, tile).low;
    const int step = mod & 0xf;
    int moves = 1;
    if (state == 3 && step == 0) {
        mod = uint16_t((mod & 0xfe0f) | ((random(10) + 0x15) << 4));
        level.setModifier(room, tile, mod);
    } else if (state == 1) {
        if (step != 0) {
            sound(0x2b);
        } else {
            moves = findTrob(tile, room) ? 1 : 0;
            if ((mod & 0x1f0) != 0)
                level.setModifier(room, tile, uint16_t(mod & 0xfe0f));
        }
    } else {
        moves = 0;
        if (state == 3 && tile % 10 == 7 && !nthTrob(1, kSpotType))
            beachSong();
    }
    if (moves != 0)
        addTrob(kSpotType, int8_t(state), tile, room);
    return moves;
}

int Play::stepOnSpot(int tile)
{
    // 2bda:099e: a spot of room 1 told to sink moves its first step now
    if (tile < 0 || tile >= 30)
        return 0;
    // (with the state of the tile animated last, DS:6674, as the game)
    const int moves = sandSpot(1, tile, kSandRoom);
    if (moves != 0) {
        Level& level = view_.level();
        const uint16_t saved = modifier_;
        modifier_ = level.modifier(kSandRoom, tile).low;
        animateSpot();
        level.setModifier(kSandRoom, tile, modifier_);
        modifier_ = saved;
    }
    return moves;
}

void Play::stepOnSpotsFalling()
{
    // 2bda:09ee (12dc:0aaa, falling in the desert): the spots of the
    // column he stood on and of his own sink
    if (sandLastCol_ != -1 && sandLastCol_ >= 2 && sandLastCol_ <= 7)
        stepOnSpot(sandLastCol_ + 10);
    stepOnSpot(char_.currCol + 10);
}

void Play::animateSpot()
{
    // 2bda:07ce: after its wait (bits 4-8, counted while he lives and is
    // not falling in), a spot rises (3, with its sound) to 10 or sinks (1)
    // to 0, a step a frame; risen, the last one moving plays the beach's
    // song
    const int wait = (modifier_ & 0x1f0) >> 4;
    if (wait != 0) {
        if (kid_.seqStarted != 0x1b && kid_.alive < 0)
            modifier_ = uint16_t((modifier_ & 0xfe0f) | ((wait - 1) << 4));
        return;
    }
    const int step = modifier_ & 0xf;
    if (trob_.state == 3 && step == 0)
        sound(0x2a);
    if ((step == 10 && trob_.state == 3) || (step == 0 && trob_.state == 1)) {
        if (trob_.state == 3 && !nthTrob(2, kSpotType))
            beachSong();
        trob_.state = -1;
    } else {
        modifier_ = uint16_t((modifier_ & 0xfff0) | (step + trob_.state - 2));
    }
}

void Play::animateDesertDoor()
{
    // 2bda:0538: the door in the rock slides open a step a frame (its
    // sound, unless 0x2d plays) to 0x14, then its sound stops
    int step = modifier_ & 0x1f;
    if (step == 0x14) {
        trob_.state = -1;
        stopSound(7);
    } else {
        ++step;
        if (!soundPlaying(0x2d))
            sound(7);
    }
    modifier_ = uint16_t((modifier_ & ~0x1f) | step);
}

void Play::animateWaves()
{
    // 2bda:0658, 06e4: the sea's pictures, while seen, 8 steps round
    if (!trobVisible()) {
        trob_.state = -1;
        return;
    }
    const int step = modifier_ & 0xf;
    modifier_ = uint16_t((modifier_ & 0xfff0) | (step == 7 ? 0 : step + 1));
}

void Play::drawSplashInSea(Canvas& canvas)
{
    // 2bda:0478 (1170:07f8, the desert, sequence 0x1b: fallen in the sea):
    // CUST picture 3 or 4 (by the frame) at y 0x77 where he is, in front
    const int index = 3 + (demoFrame_ & 1);   // (DS:5d04)
    const Shape* shape = view_.custShape(index);
    if (!shape)
        return;
    int x = objX_;
    if (objDirection_ == 0)
        x -= charWidth_;
    drawShape(canvas, *shape, 0x77, x, true);
}

} // namespace pop2dos
