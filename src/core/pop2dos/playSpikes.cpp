// The spikes (tile 2, in the caverns and the temple: segment 2047; see
// play.h). Hidden in holes in the floor, they come out when someone steps
// near them, stay out a while and go back; coming out under someone, they
// run him through and stay out, bloody. While they move they are a thing of
// the list of things that fall (kind 4, drawn in two parts: 4 in front and
// 5 behind). Their modifier's low byte: 0 hidden, 1-4 coming out, 0x8f-0x81
// out (counting down), 6-7 going back, 0xf0 out for good (bit 0x800 of the
// word kept).

#include "core/pop2dos/play.h"

namespace pop2dos {

namespace {

constexpr uint8_t kSpikesTile = 2;
constexpr uint8_t kSpikesMob = 4;
constexpr int kBloody = 0xf0;
constexpr int kSpikesFront = 0x0cd4;    // their pictures by the step: in front
constexpr int kSpikesBack = 0x0ce6;     // and behind

} // namespace

void Play::addSpikesMob(int tilepos, int room, uint16_t image)
{
    // (2047:0226, 0532: where the thing is and its step)
    Mob mob;
    const int row = tilepos / 10;
    mob.x = int16_t((tilepos % 10) * 0x20 + 0x2e);
    mob.y = int16_t(row * 0x3f + 0x2f);
    mob.row = int8_t(row);
    mob.room = uint8_t(room);
    mob.speed = 0;
    mob.unused = 0;
    mob.kind = kSpikesMob;
    mob.image = int16_t(image);
    mobs_.push_back(mob);
}

Play::Mob* Play::spikesMob(int row, int room)
{
    // 2047:0418 (with 1b52:19de): the first spikes moving in that row of
    // that room (null if none)
    for (Mob& mob : mobs_)
        if (mob.kind == kSpikesMob && mob.speed != -1 && mob.room == room && mob.row == row)
            return &mob;
    return nullptr;
}

void Play::spikesEntered(int tilepos, int room)
{
    // 2047:0226 (1000:0b78, entering a room): bloody spikes are shown
    const uint16_t modifier = view_.level().modifier(room, tilepos).low;
    if (!spikesMob(tilepos / 10, room) && (modifier & 0xff) == kBloody)
        addSpikesMob(tilepos, room, modifier);
}

int Play::spikesState(uint16_t modifier)
{
    // 2047:045e: 1 out, 2 coming out, else 0
    const int step = modifier & 0xff;
    if (step == 0 || step == kBloody)
        return 0;
    if ((step & 0x80) != 0)
        return 1;
    return step < 5 ? 2 : 0;
}

int Play::swordWidth()
{
    // OVL1 03aa06: with the sword drawn, how much its picture widens Char
    // (FRAM 1000: its third byte, less 2)
    if (char_.sword != 1 || char_.charid == 7 || char_.charid == 8 || frameSword_ == 0)
        return 0;
    const std::vector<uint8_t>& table = view_.swordFrames();
    const size_t at = size_t(frameSword_) * 4;
    if (at + 4 > table.size())
        return 0;
    const int width = int8_t(table[at + 2]) - 2;
    return width < 0 ? 0 : width;
}

void Play::spikesNear()
{
    // 2047:01aa: on the floor, near the spikes of the column behind his
    // (not far into it), they come out
    if (char_.currCol < 0 || char_.charid == 4)
        return;
    if (getTile(char_.room, char_.currCol - 1, char_.currRow) != kSpikesTile ||
        char_.currRow * 0x3f + 0x12 > char_.y)
        return;
    int limit = columnLeft(relativeCol() + 1) + (char_.sword == 0 ? 0xe : 0) + 0x10;
    if (char_.direction == 0)
        limit = limit + charWidth_ - swordWidth();
    if (char_.x <= limit)
        spikesOut(currTilepos_, tileRoom_);
}

void Play::spikesOut(int tilepos, int room)
{
    // 2047:0532: hidden ones start coming out (their sound); out ones
    // stay out longer
    Level& level = view_.level();
    const uint16_t modifier = level.modifier(room, tilepos).low;
    const int step = modifier & 0xff;
    if (step == 0) {
        level.setModifier(room, tilepos, uint16_t(modifier + 1));
        addSpikesMob(tilepos, room, uint16_t(modifier + 1));
        sound(0x4e);
    } else if ((step & 0x80) != 0 && step != kBloody) {
        const uint16_t out = uint16_t((modifier & 0x800) + 0x8f);
        level.setModifier(room, tilepos, out);
        if (Mob* mob = spikesMob(char_.currRow, char_.room))
            mob->image = int16_t(out);
    }
}

void Play::spikesHit()
{
    // 2047:009c: in his column or the one behind, spikes coming out (2047:
    // 045e) under him on the floor run him through (not while he jumps
    // over, frames 0x79-0x84, nor dead, nor his shadow); in the temple also
    // a sliding wall in the next columns pushing him onto them (3c9e:05be)
    if (char_.seqStarted == 0x55 || char_.charid == 4 || char_.charid == 1 || isDeadFrame(char_.frame))
        return;
    for (int col = char_.currCol - 1; col <= char_.currCol; ++col) {
        if (getTile(char_.room, col, char_.currRow) != kSpikesTile || spikesState(currModifier_) != 2)
            continue;
        const int reach = (char_.sword == 0 ? 4 : 0) + 10;
        if ((collLeft_ < columnLeft(col + 1) + 0xe + reach && char_.currRow * 0x3f + 0x1a <= char_.y &&
             (char_.frame < 0x79 || char_.frame > 0x84) && char_.frame != 0xf) ||
            (view_.level().area() == Area::Temple && wallNextToSpikes())) {
            spikesKill();
            return;
        }
    }
}

void Play::spikesKill()
{
    // 2047:02aa: the spikes stay out, bloody; he is run through on them,
    // at the column's middle, looking left (sequence 0x36 or 0xbd if he
    // looked right, 0x33 or 0xbc if left), with its sound
    Level& level = view_.level();
    const uint16_t bloody = uint16_t(((level.modifier(tileRoom_, currTilepos_).low >> 8) & 8) << 8 | kBloody);
    level.setModifier(tileRoom_, currTilepos_, bloody);
    for (Mob& mob : mobs_)
        if (mob.kind == kSpikesMob && mob.speed != -1) {
            // (1b52:19de: the first, if it is these)
            if (mob.room == tileRoom_ && mob.row == tileRow_)
                mob.image = int16_t(bloody);
            break;
        }
    setCharY();
    char_.fallY = 0;
    if (char_.charid != 0 && char_.charid != 2)
        return;   // (charid 4: 3e49:13e8, with the skeletons; never here)
    char_.repeat = 1;
    char_.x = int16_t(columnLeft(relativeCol() + 1) + 0x1b);
    int seq;
    if (char_.direction == 0) {
        seq = char_.charid == 0 ? 0x36 : 0xbd;
        char_.direction = -1;
    } else {
        seq = char_.charid == 0 ? 0x33 : 0xbc;
    }
    seqtblOffsetChar(seq);
    sound(0x4d);
    takeHp(100);
    playSeq();
}

void Play::spikesMove()
{
    // 2047:048c: the spikes of the thing a step: out to 4, then out for a
    // while (0x8f down to 0x81), back (6, 7, with their sound) and hidden
    // (the thing goes); bloody ones stay
    const int col = mob_.x < 0 ? -(-mob_.x >> 5) : mob_.x >> 5;
    getTile(mob_.room, col - 1, mob_.row);
    const int step = currModifier_ & 0xff;
    if (step == kBloody)
        return;
    int next;
    if ((step & 0x80) == 0) {
        next = step + 1;
        if (next == 5) {
            next = 0x8f;
        } else if (next == 8) {
            next = 0;
            mob_.speed = -1;
        }
    } else {
        next = uint8_t(step - 1);
        if ((next & 0x7f) == 0) {
            next = 6;
            sound(0x4f);
        }
    }
    const uint16_t modifier = uint16_t(next + ((currModifier_ >> 8) & 8) * 0x100);
    view_.level().setModifier(tileRoom_, currTilepos_, modifier);
    mob_.image = int16_t(modifier);
}

void Play::drawSpikes(Canvas& canvas, Mob& mob)
{
    // 2047:0008 with 2047:038c: in the room shown (or the last column of
    // the one on the left, then counted in it), the picture of their step
    // in front (0x84, DS:0cd4) and 4 left and 7 lower the one behind
    // (0x85, DS:0ce6), of the area's set, at their foot; out of sight the
    // thing goes (they stay as they are)
    const int col = mob.x < 0 ? -(-mob.x >> 5) : mob.x >> 5;
    if (mob.room != drawnRoom_) {
        if (mob.room != roomL_ || roomL_ == 0 || col != 10) {
            mob.speed = -1;
            return;
        }
        mob.room = drawnRoom_;
        mob.x = int16_t(mob.x - 0x140);
    }
    const int x = mob.x;
    int step = mob.image;
    if (step == kBloody)
        step = 8;
    else if ((step & 0x80) != 0)
        step = 5;
    else
        step &= 0xff;
    if (step > 8)
        return;
    auto& set = view_.pictures().sets[4];
    const int front = program_->word(kSpikesFront + step * 2);
    const int back = program_->word(kSpikesBack + step * 2);
    const int y = mob.y;
    // (the one behind is drawn first, as the game sorts its things)
    if (back != 0)
        if (const Shape* shape = set.picture(back, false))
            drawShape(canvas, *shape, y + 7 - shape->height + 1, x - 4, true);
    int top = y;
    if (front != 0)
        if (const Shape* shape = set.picture(front, false)) {
            drawShape(canvas, *shape, y - shape->height + 1, x, true);
            top = y - shape->height + 1;
        }
    drawFrontOver({top, x - 4, y + 8, x + 0x24});
}

} // namespace pop2dos
