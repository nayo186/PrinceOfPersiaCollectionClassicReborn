// The sequences, frames and positions of the people (see play.h)

#include "core/pop2dos/play.h"

namespace pop2dos {

void Play::seqtblOffsetChar(int seq)
{
    // OVL1 037bce: the sequence from its start, if SEQUENCE.DAT has it.
    // (The shadow first does 3763:0142; the hanging ones 7 and 8 turn round
    // for some sequences: they come with the guards.)
    if (char_.charid == 1)
        flameSeq();
    if (sequences_.resource("SEQS", seq).empty())
        return;
    char_.seqId = uint16_t(seq);
    char_.seqStarted = uint16_t(seq);
    char_.seqPos = 0;
}

int Play::seqWord()
{
    // 12dc:06d4: the next word of the sequence
    const size_t at = size_t(char_.seqPos) * 2;
    ++char_.seqPos;
    if (at + 1 >= seq_.size())
        return 0;
    return int16_t(seq_[at] | seq_[at + 1] << 8);
}

void Play::playSeq()
{
    // 12dc:03aa: the orders of the sequence until a frame (a positive
    // word). The sequence's bytes are those it had when this began: an
    // order that starts another one (-22) goes on reading the old one at
    // the new place, as the original does; -1 and -14 read the new one.
    const uint16_t startPos = char_.seqPos;
    seq_ = sequences_.resource("SEQS", char_.seqId);
    if (seq_.empty())
        return;
    for (int guard = 0; guard < 1000; ++guard) {
        const int word = seqWord();
        switch (word) {
        case -24: {   // 12dc:0430: a picture effect (1790:2a34 / 294c)
            if (seqWord() != 0)
                seqWord();
            break;
        }
        case -23:     // 12dc:0452: the frame before again
            char_.seqPos = startPos > 0 ? uint16_t(startPos - 1) : 0;
            break;
        case -22: {   // 12dc:0460: one sequence or another, at random
            const int chance = seqWord();
            const int yes = seqWord();
            const int no = seqWord();
            seqtblOffsetChar(random(chance) != 0 ? yes : no);
            break;
        }
        case -21:     // 12dc:0496
            char_.special = int16_t(seqWord());
            break;
        case -19:     // 12dc:04a2: on the floor of its row
            setCharY();
            break;
        case -18:     // 12dc:04aa
            char_.seqStarted = 0;
            break;
        case -17:     // 12dc:04b4: it goes (12dc:1ba2)
            // (level 14's last image of Jaffar flying up from room 6: to
            // rooms 7-8, 3c9e:07d6)
            if (char_.room == 6 && view_.level().area() == Area::Final && char_.seqStarted == 0xf0 &&
                kid_.alive < 0)
                jaffarFlees();
            char_.room = 0;
            return;
        case -16:     // 12dc:04bc: the next level
            ++nextLevel_;
            break;
        case -15:     // 12dc:04de: a sound (12dc:0716)
            seqSound(int16_t(seqWord()));
            break;
        case -14: {   // 12dc:04ec: what he took works: 1 now, 2 only the
                      // potion of kind 6 (3: 2e49:1704, the end's scene)
            const int when = seqWord();
            if (when == 1 || (when == 2 && pickedItem_ == 6))
                itemEffect();
            break;
        }
        case -13:     // 12dc:053a
            knock_ = -1;
            break;
        case -12:     // 12dc:0544
            knock_ = 1;
            break;
        case -11:     // 12dc:054e: his kind of death, for its song (12dc:0794)
            if (char_.charid == 0 || char_.charid == 1)
                deathKind_ = int8_t(seqWord());
            else
                seqWord();
            break;
        case -10: {   // 12dc:055c: with the feather, jump (as -1)
            if (featherFall_ == 0) {
                seqWord();
                break;
            }
            [[fallthrough]];
        }
        case -1: {    // 12dc:064c: another sequence (in level 5's rooms 7,
                      // 10 and 12, 0x39 is 0x56 in some places)
            int seq = seqWord();
            if (char_.currRow != 0 && view_.level().number() == 5 &&
                (char_.room == 10 || char_.room == 7 || char_.room == 12) && seq == 0x39 &&
                char_.seqStarted != 0x3c && char_.currCol == 9)
                seq = 0x56;
            char_.seqId = uint16_t(seq);
            char_.seqPos = 0;
            seq_ = sequences_.resource("SEQS", seq);
            if (seq_.empty())
                return;
            break;
        }
        case -9: {    // 12dc:0570: faster in the air, up to 16 and 32
            const int dx = seqWord();
            const int dy = seqWord();
            if (dx != 0 && char_.fallX < 0x10 && (char_.fallY == 0 || char_.fallY < 0x20)) {
                const int x = char_.fallX + dx;
                char_.fallX = int8_t(x > 0x10 ? 0x10 : x);
            }
            if (dy != 0 && char_.fallY < 0x20) {
                const int y = char_.fallY + dy;
                char_.fallY = int8_t(y > 0x20 ? 0x20 : y);
            }
            break;
        }
        case -8: {    // 12dc:05d4: the speeds in the air (10000: kept)
            const int dx = seqWord();
            if (dx != 10000)
                char_.fallX = int8_t(dx);
            const int dy = seqWord();
            if (dy != 10000)
                char_.fallY = int8_t(dy > 0x20 ? 0x20 : dy);
            break;
        }
        case -7:      // 12dc:05f8
            char_.action = int8_t(seqWord());
            break;
        case -6:      // 12dc:0604
            char_.y = int16_t(char_.y + seqWord());
            break;
        case -5:      // 12dc:0612
            char_.x = int16_t(charDxForward(seqWord()));
            break;
        case -4:      // 12dc:0624
            ++char_.currRow;
            break;
        case -3:      // 12dc:062c
            --char_.currRow;
            break;
        case -2:      // 12dc:0634: turn round (charid 10 moves too)
            if (char_.charid == 10)
                char_.x = int16_t(charDxForward(0x19));
            char_.direction = int8_t(~char_.direction);
            break;
        default:      // 12dc:0424: a frame (also -20)
            char_.frame = uint16_t(word);
            return;
        }
    }
}

void Play::loadFrame()
{
    // 12dc:02ac: the frame's picture, sword, place and flags (7 bytes). The
    // prince's (charids 0, 1 and 6) in the table of the data overlay
    // (306e:0000); the others' in the FRAM 750 of their file, from frame
    // 0x95 (some kinds use other frames for a few); kinds 3, 5 and 9 keep
    // the last one
    int frame = char_.frame;
    int at = -1;
    const uint8_t* table = nullptr;
    size_t size = 0;
    switch (char_.charid) {
    case 0:
    case 1:
    case 6:
        at = -0x2940 + frame * 7;
        frameImage_ = int16_t(program_->word(at));
        frameSword_ = int16_t(program_->word(at + 2));
        frameDx_ = program_->signedByte(at + 4);
        frameDy_ = program_->signedByte(at + 5);
        frameFlags_ = program_->byte(at + 6);
        return;
    case 2:
    case 4:
    case 10:
    case 12:
        if (frame >= 0x66 && frame < 0x6b)
            frame += 0x46;
        break;
    case 8:
        if (frame < 0xb7)
            frame += 0x2b;
        break;
    case 7:
    case 11:
        break;
    default:
        return;
    }
    table = view_.peopleFrames().data();
    size = view_.peopleFrames().size();
    at = (frame - 0x95) * 7;
    if (at < 0 || size_t(at) + 7 > size)
        return;
    frameImage_ = int16_t(table[at] | table[at + 1] << 8);
    frameSword_ = int16_t(table[at + 2] | table[at + 3] << 8);
    frameDx_ = int8_t(table[at + 4]);
    frameDy_ = int8_t(table[at + 5]);
    frameFlags_ = table[at + 6];
}

void Play::loadFramDetCol()
{
    // 12dc:0294
    loadFrame();
    determineCol();
}

void Play::determineCol()
{
    // 12dc:029e: the column of its weight
    char_.currCol = int8_t(xToCol(dxWeight()));
}

int Play::charDxForward(int delta) const
{
    // 12dc:0376
    if (char_.direction != 0)
        delta = -delta;
    return delta + char_.x;
}

void Play::setCharY()
{
    // 12dc:07b0: on the floor of its row (hanging ones higher)
    char_.y = int16_t(char_.currRow * 0x3f + 0x38);
    if (char_.charid == 7 || char_.charid == 8)
        char_.y = int16_t(char_.y - 0x13);
}

void Play::fallAccel()
{
    // 12dc:08e4: falling, faster each frame (with the feather, slowly)
    if (char_.action == 4 || char_.action == 9) {
        if (featherFall_ == 0) {
            char_.fallY = int8_t(char_.fallY + 3);
            if (char_.fallY > 0x21)
                char_.fallY = 0x21;
        } else {
            ++char_.fallY;
            if (char_.fallY > 4)
                char_.fallY = 4;
        }
    }
}

void Play::fallSpeed()
{
    // 12dc:091c
    if (char_.y >= 0x780)
        return;
    char_.y = int16_t(char_.y + char_.fallY);
    if (char_.action == 4 || char_.charid == 7 || char_.charid == 8) {
        char_.x = int16_t(charDxForward(char_.fallX));
        loadFramDetCol();
    }
}

void Play::clearFall()
{
    // 12dc:0952
    char_.fallX = 0;
    char_.fallY = 0;
}

bool Play::takeHp(int count)
{
    // 12dc:095c: true if it dies (level 5's rooms 7, 10 and 12 spare the
    // prince's shadow falling from above)
    if (char_.charid == 4 && char_.currRow != 0 && view_.level().number() == 5 &&
        (char_.room == 10 || char_.room == 7 || char_.room == 12))
        return false;
    if (count < char_.hitPoints) {
        if (-char_.deltaHitPoints < count)
            char_.deltaHitPoints = int8_t(-count);
        else
            return char_.hitPoints + char_.deltaHitPoints == 0;
        return false;
    }
    if (-char_.hitPoints < char_.deltaHitPoints)
        char_.deltaHitPoints = int8_t(-char_.hitPoints);
    return true;
}

int Play::dxWeight() const
{
    // 12dc:0fb0: where its weight is
    return charDxForward(int8_t(frameDx_ - (frameFlags_ & 0x1f)));
}

int Play::distanceToEdgeWeight()
{
    // 12dc:0fc4
    return distanceToEdge(dxWeight());
}

int Play::distanceToEdge(int x)
{
    // 12dc:0fce: from x to the edge of its tile in front
    xToCol(x);
    return char_.direction == 0 ? 0x1f - xInTile_ : xInTile_;
}

int Play::xToCol(int x)
{
    // 12dc:0ffc, 1010: the column of x (column 0 from 0x92), and where in
    // it (DS:6b70)
    const int v = x - 0xe - 4;
    xInTile_ = int8_t(v % 0x20);
    const int col = (v < 0 ? -((-v) >> 5) : v >> 5);
    return x - 0xe < 0 ? col - 5 : col - 4;
}

int Play::yToRow(int y)
{
    // 12dc:1050
    const int row = (y - 3) / 0x3f;
    return y - 3 < 1 ? row - 1 : row;
}

int Play::relativeCol()
{
    // 12dc:1078: the column of the tile looked at, counted from the room
    // drawn (a room on the left: 10 less)
    int col = tileCol_;
    if (tileRoom_ != drawnRoom_ && tileRoom_ != roomB_ && tileRoom_ != roomA_) {
        if (tileRoom_ == roomL_ || tileRoom_ == roomBL_ || tileRoom_ == roomAL_)
            col -= 10;
        else if (tileRoom_ == roomR_ || tileRoom_ == roomBR_ || tileRoom_ == roomAR_)
            col += 10;
    }
    return col;
}

} // namespace pop2dos
