// The caverns' darts (overlay 4, segment 3bda; see play.h). A hole in the
// wall (tile 0x24) shoots a dart when its button is pressed: the hole opens
// for a moment (its modifier's low 4 bits, 0 to 6) and the dart (a moving
// thing of kind 2, its sideways speed in Mob::unused) flies right and up
// until a wall stops it; whoever it meets is hurt.

#include "core/pop2dos/play.h"

namespace pop2dos {

namespace {

constexpr uint8_t kDartHole = 0x24;
constexpr uint8_t kDartMob = 2;
constexpr int kDartPicture = 0x67;
constexpr int kColumnX = 0x0d26;
constexpr int kRowFloor = 0x0d40;

int columnOf(int x)
{
    return x < 0 ? -(-x >> 5) : x >> 5;
}

} // namespace

void Play::shootDart(int tilepos, int room)
{
    // 3bda:04d0: the hole opens (the sound 0x50) and its dart starts at its
    // right side, 15 above the floor, 18 right and 11 up each frame
    if ((view_.level().modifier(room, tilepos).low & 0xf) != 0)
        return;
    addTrob(kDartHole, 1, tilepos, room);
    sound(0x50);
    Mob mob;
    mob.unused = 0x12;
    mob.speed = -11;
    int x = program_->word(kColumnX + (tilepos % 10) * 2) + 0x1e;
    if (x > 0x140) {
        if (room != roomL_)
            return;
        room = drawnRoom_;
        x -= 0x140;
    }
    mob.x = int16_t(x);
    mob.room = uint8_t(room);
    mob.y = int16_t(program_->word(kRowFloor + (tilepos / 10) * 2) - 0xf);
    mob.kind = kDartMob;
    mob.row = int8_t(tilepos / 10);
    addMob(mob);
}

void Play::animateDartHole()
{
    // 3bda:017c: six steps open, then shut and still
    if ((modifier_ & 0xf) < 6) {
        ++modifier_;
    } else {
        modifier_ = uint16_t(modifier_ & 0xfff0);
        trob_.state = -1;
    }
}

void Play::dartMove()
{
    // 3bda:02ac: a step; out of its room on the right or the top it goes on
    // only into the room shown, from the one on its left or below; a wall
    // (or a shut gate) in its way, a floor above it or the edge stops it
    // (the sound 0x52, but not at an edge with a room past it), and next
    // frame it goes
    if (mob_.speed == -2) {
        mob_.speed = -1;
        return;
    }
    if (mob_.speed == -1)
        return;
    Level& level = view_.level();
    int y = mob_.y + mob_.speed;
    int x = mob_.x + mob_.unused;
    if (x > 0x140) {
        if (mob_.room == roomL_) {
            mob_.room = drawnRoom_;
            x -= 0x140;
        } else {
            if (level.link(mob_.room, 1) == 0)
                sound(0x52);
            mob_.speed = -2;
        }
    }
    if (mob_.speed != -1 && y < 3) {
        if (mob_.room == roomB_) {
            mob_.room = drawnRoom_;
            y += 0xc0;
        } else {
            if (level.link(mob_.room, 2) == 0)
                sound(0x52);
            mob_.speed = -2;
        }
    }
    if (mob_.speed == -2)
        return;
    if (mob_.row * 0x3f + 3 >= y) {
        --mob_.row;
        if (!tileIsOpen(getTile(mob_.room, columnOf(x), mob_.row)))
            mob_.speed = -2;
    } else if (columnOf(x) != columnOf(mob_.x)) {
        const uint8_t type = getTile(mob_.room, columnOf(x), mob_.row);
        if (tileIsWallLike(type) || (type == 4 && gateClosed()))
            mob_.speed = -2;
    }
    if (mob_.speed == -2)
        sound(0x52);
    mob_.y = int16_t(y);
    mob_.x = int16_t(x);
}

void Play::dartsHit()
{
    // 3bda:01f4 (each frame, the prince and the guards): a dart whose tip
    // (10 to 14 right of it, 2 high) touches Char, or went through him in
    // its last step, hurts him and goes (not while he ducks: frames
    // 0x6c-0x70 of the sequence 0x4f)
    if (char_.frame >= 0x6c && char_.frame <= 0x70 && char_.seqStarted == 0x4f)
        return;
    const Rect body = {char_.rect[0], char_.rect[1], char_.rect[2], char_.rect[3]};
    for (Mob& mob : mobs_) {
        if (mob.kind != kDartMob || mob.speed == -1)
            continue;
        const Rect tip = {mob.y - 2, mob.x + 10, mob.y, mob.x + 0xe};
        Rect both;
        if (intersect(body, tip, both) ||
            (body.left <= tip.left && body.top - 2 <= tip.bottom && tip.top <= body.bottom - 2 &&
             tip.left - mob.unused < body.right && tip.bottom - mob.speed < body.bottom)) {
            dartHurts();
            mob.speed = -1;
        }
    }
}

void Play::dartHurts()
{
    // 3bda:0422: a point of life (the hurt sound, special 8); the last one
    // kills him: he falls back off an edge behind him (sequence 0x12) or
    // dead where he is; the dart's sound 0x51
    if (char_.alive >= 0)
        return;
    if (!takeHp(1)) {
        char_.special = 8;
        sound(char_.charid == 0 ? 0x1f : 0x48);
    } else {
        const int distance = distanceToEdgeWeight();
        if (!tileIsOpen(getTileBehindChar()) || distance < 4) {
            dieBySword();
            setCharY();
            char_.fallY = 0;
        } else {
            char_.x = int16_t(charDxForward(distance - 0x28));
            loadFramDetCol();
            ++char_.currRow;
            seqtblOffsetChar(0x12);
        }
    }
    sound(0x51);
    deathKind_ = 0;   // (12dc:0794)
}

void Play::drawDart(Canvas& canvas, const Mob& mob)
{
    // 3bda:01a2 with 1790:1d4e: in the room shown, its picture (0x67 of
    // the area's set) at its place
    if (mob.speed == -1 || mob.speed == -2 || mob.room != drawnRoom_)
        return;
    auto& set = view_.pictures().sets[4];
    if (const Shape* shape = set.picture(kDartPicture, false)) {
        const int top = mob.y - shape->height + 1;
        drawShape(canvas, *shape, top, mob.x, true);
        drawFrontOver({top, mob.x, mob.y + 1, mob.x + shape->width});
    }
}

} // namespace pop2dos

namespace pop2dos {

// The caverns' pits (tiles 0x17 and 0x18): their bubbles go up all the
// time while the room shows (a moving thing 0x17 whose state is its place
// in DS:2b6c); whoever stands in one sinks and dies (see room.h,
// CavernPool).

namespace {

constexpr uint8_t kPit = 0x17;
constexpr int kPitBubbles = 0x152e;   // 8 bytes each: step, kind, y, x, behind
constexpr int kPitPictures = 0x15f0;  // of each kind: a list to −1 (−2: behind)

} // namespace

void Play::pitBubble(int at, CavernPool& pool)
{
    // 3bda:0ab6: a bubble from DS:`at` in the pit's first free place
    uint8_t* bytes = pool.bytes.data();
    for (int i = 0; i < 10; ++i) {
        uint8_t* b = bytes + 1 + i * 10;
        if ((b[0] | b[1]) != 0)
            continue;
        b[0] = 1;
        b[1] = 0;
        b[2] = 0;
        b[3] = uint8_t(program_->byte(at + 1));
        for (int k = 0; k < 6; ++k)
            b[4 + k] = uint8_t(program_->byte(at + 2 + k));
        return;
    }
}

void Play::pitStart(CavernPool& pool, int kind)
{
    // 3bda:097c: from the start, with its first bubbles (three kinds, so
    // the pits side by side do not bubble together)
    uint8_t* b = pool.bytes.data();
    pool.bytes.fill(0);
    if (kind == 1) {
        b[0] = 3;
        pitBubble(0x1556, pool);
        pitBubble(0x154e, pool);
        b[0xd] = 1;
        pitBubble(0x1546, pool);
        b[0xd] = 1;
        pitBubble(0x153e, pool);
        b[0x21] = 3;
        pitBubble(0x1536, pool);
        b[0x21] = 3;
        pitBubble(0x152e, pool);
        b[0x21] = 3;
    } else if (kind == 2) {
        b[0] = 0xb;
        pitBubble(0x157e, pool);
        pitBubble(0x1576, pool);
        b[0xd] = 4;
        pitBubble(0x156e, pool);
        b[0x17] = 5;
    } else {
        b[0] = 0;
        pitBubble(0x152e, pool);
        pitBubble(0x1536, pool);
        pitBubble(0x153e, pool);
        pitBubble(0x1596, pool);
        b[0x21] = 5;
        pitBubble(0x159e, pool);
        b[0x2b] = 4;
    }
}

void Play::pitEntered(int tilepos, int room)
{
    // 3bda:0a54 (2c59:0264, entering the room): a pit without its moving
    // thing gets one, in a free place (the last one if none is)
    if (findTrob(tilepos, room))
        return;
    int slot = 0;
    while (slot < 4 && pools_[size_t(slot)].tilepos >= 0)
        ++slot;
    if (slot == 4)
        slot = 3;
    CavernPool& pool = pools_[size_t(slot)];
    pool.room = room;
    pool.tilepos = tilepos;
    pitStart(pool, tilepos % 3);
    addTrob(kPit, int8_t(slot), tilepos, room);
}

void Play::animatePit()
{
    // 3bda:05ae: out of sight it goes; at its last step (or the third after
    // someone fell in) it starts again; else a step: each bubble its next
    // picture (−1 gone, −2 behind), and those of this step come up (after
    // someone fell in, a step later its sound 0x61, and three steps behind)
    CavernPool& pool = pools_[size_t(trob_.state & 7)];
    if (!trobVisible()) {
        pool.tilepos = -1;
        trob_.state = -1;
        return;
    }
    uint8_t* b = pool.bytes.data();
    int step = b[0] & 0x3f;
    if (step == kPit || ((b[0] & 0x80) != 0 && step == 3)) {
        const uint8_t was = b[0];
        pitStart(pool, 0);
        if (step == 3)
            b[0] = (was & 0x40) != 0 ? 0xc4 : 0x84;
        return;
    }
    ++b[0];
    if ((b[0] & 0x80) != 0 && step <= 2)
        return;
    if ((b[0] & 0x80) != 0) {
        if (step == 4) {
            b[0] &= 0x7f;
            sound(0x61);
        }
        step -= 3;
    }
    for (int i = 0; i < 10; ++i) {
        uint8_t* p = b + 1 + i * 10;
        if ((p[0] | p[1]) == 0)
            continue;
        ++p[2];
        const int pictures = program_->word(kPitPictures + int8_t(p[3]) * 2);
        const int8_t next = program_->signedByte(pictures + int8_t(p[2]));
        if (next == -1) {
            p[0] = p[1] = 0;
        } else if (next == -2) {
            p[8] = 1;
            p[9] = 0;
            ++p[2];
        }
    }
    for (int i = 0; i < 15; ++i) {
        const int at = kPitBubbles + i * 8;
        const int8_t when = program_->signedByte(at);
        if (int8_t(step) < when)
            break;
        if (when == step)
            pitBubble(at, pool);
    }
}

CavernPool* Play::pitAt(int room, int col, int row)
{
    // 3bda:0844: the pit of the tile (its left half's)
    const uint8_t type = getTile(room, col, row);
    if (type != kPit && type != kPit + 1)
        return nullptr;
    const int tilepos = currTilepos_ - (type == kPit + 1 ? 1 : 0);
    for (CavernPool& pool : pools_)
        if (pool.tilepos == tilepos && pool.room == tileRoom_ && findTrob(tilepos, tileRoom_))
            return &pool;
    return nullptr;
}

void Play::pitTrap()
{
    // 3bda:06e6 (each frame, the prince and the guards): on his feet in a
    // pit (in its right half, not past its first 0x1a pixels), low enough
    if (getTile(char_.room, char_.currCol, char_.currRow) != kPit &&
        !(currTile_ == kPit + 1 && columnLeft(char_.currCol) - dxWeight() + 0x1a >= 0))
        return;
    if ((frameFlags_ & 0x40) != 0 && char_.currRow * 0x3f + 0x29 < char_.y && char_.special != 5)
        pitSinks();
}

void Play::pitSinks()
{
    // 3bda:0754 (also landing in one): he sinks (the prince sometimes the
    // other way, 0x74; else 0x73), with the sound 0x63 (a guard 0x62), and
    // dies; the pit splashes
    CavernPool* pool = pitAt(char_.room, char_.currCol, char_.currRow);
    if (!pool)
        return;
    pool->bytes[0] = 0x80;
    if (char_.charid == 0 && random(3) == 0) {
        seqtblOffsetChar(0x74);
        pool->bytes[0] |= 0x40;
        sound(0x63);
    } else {
        sound(char_.charid == 0 ? 0x63 : 0x62);
        seqtblOffsetChar(0x73);
    }
    char_.kind23 = 0;
    char_.repeat = 1;
    char_.special = 5;
    clearFall();
    takeHp(100);
    playSeq();
}

} // namespace pop2dos
