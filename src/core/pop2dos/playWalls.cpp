// The temple's sliding walls (overlay 7, tile 0x19): a button sets one
// going from its tile to the left, a thing (mob kind 6) that grinds along
// its row until it meets a wall or a gate; whoever it reaches is pushed,
// squeezed against a wall or crushed. The game's other code asks it as a
// wall: the collisions, the jumps, the floor under the prince.

#include "core/pop2dos/play.h"

#include <algorithm>


namespace pop2dos {

namespace {

constexpr uint8_t kWallMob = 6;
constexpr int kStopped = 100;        // its +7 once it met something
constexpr int kPieceDy = 0x18dc;     // DS:18dc: dy, dx of its upper pieces (words)

// x / 32 towards zero, as the overlay divides
int toCol(int x)
{
    return x < 0 ? -(-x >> 5) : x >> 5;
}

} // namespace

Play::Mob* Play::slidingWall(int room, int row)
{
    // 3c59:0526 (with 1b52:19de): the first sliding wall of that row of
    // that room (null if none)
    for (Mob& mob : mobs_)
        if (mob.kind == kWallMob && mob.speed != -1 && mob.room == room && mob.row == row)
            return &mob;
    return nullptr;
}

void Play::wallButton(int how, int tilepos, int room)
{
    // 3c59:0b3e (1b52:12cc, a button linked to tile 0x19): with no wall in
    // that row, the first button (how 1) makes one at its tile, crawling
    // (+7 -1); with one, the first slows it to a crawl again and the other
    // (how 2, button 5) sets it grinding
    const int row = tilepos / 10;
    const int col = tilepos % 10;
    if (Mob* wall = slidingWall(room, row)) {
        if (how == 1) {
            if (wall->unused >= 0 && wall->unused != kStopped)
                wall->unused = -1;
        } else if (how == 2 && wall->unused == -1) {
            wall->unused = 1;
        }
        return;
    }
    if (how != 1)
        return;
    getTile(room, col, row);
    Mob mob;
    int x = program_->word(0x0d26 + tileCol_ * 2);
    if (x > 0x140 && roomL_ == room) {
        // (the column past the room's right side, in the room on the left)
        room = drawnRoom_;
        x -= 0x140;
    }
    mob.x = int16_t(x);
    mob.image = int16_t(x);
    mob.room = uint8_t(room);
    mob.y = int16_t(program_->word(0x0d40 + tileRow_ * 2) - 5);
    mob.row = int8_t(row);
    mob.kind = kWallMob;
    mob.unused = -1;
    mob.speed = 0;
    addMob(mob);
}

bool Play::wallRowSolid(int width, int rowDelta)
{
    // 3c59:0252: every tile under the wall's span (from x + 6, as far as
    // `width` but not past its home) in its row plus `rowDelta` is solid
    // (not open, not another sliding wall)
    int col = toCol(mob_.x + 6);
    const unsigned span = unsigned(mob_.image - mob_.x);
    const int end = mob_.x + (span < unsigned(width) ? int(span) : width);
    const int last = toCol(end);
    bool solid = true;
    while (col <= last && solid) {
        const uint8_t type = getTile(mob_.room, col, mob_.row + rowDelta);
        ++col;
        solid = !tileIsOpen(type) && type != 0x19;
    }
    return solid;
}

bool Play::wallBlocked()
{
    // 3c59:0214: solid both above and in its row
    return wallRowSolid(0x20, -1) && wallRowSolid(0x20, 0);
}

void Play::wallMove()
{
    // 3c59:07d4: a pixel to the left each frame (grinding, its sound 0x36,
    // until it is blocked); past the room's left side into the one on the
    // left; at a wall or a gate (or over spikes) it stops two pixels back,
    // the spikes catching the prince; the prince hanging from its row's
    // floor lets go
    if (mob_.unused == 0 || mob_.unused == kStopped)
        return;
    int x = mob_.x;
    if (mob_.unused == -1) {
        --x;
    } else if (!wallBlocked() || mob_.unused < 8) {
        mob_.x = int16_t(mob_.x - 8);
        if (wallBlocked())
            sound(0x35);
        mob_.x = int16_t(x);
        --x;
        if (mob_.unused < 9)
            ++mob_.unused;
    } else {
        mob_.unused = 0;
        stopSound(0x36);
        if (pendingSound_ == 0x36)
            pendingSound_ = -1;
    }
    if (x < 0) {
        mob_.room = uint8_t(view_.level().link(mob_.room, 0));
        x += 0x140;
    }
    if (mob_.room == 0) {
        mob_.speed = -1;
        stopSound(0x36);
        return;
    }
    if (mob_.unused == 0 || mob_.unused == kStopped)
        return;
    int front = x - 0x14;
    int col = toCol(front);
    if (front < 1)
        --col;
    const uint8_t under = getTile(mob_.room, col, mob_.row);
    if (mob_.speed == 1) {
        mob_.speed = 0;
        mob_.unused = kStopped;
        mob_.y = int16_t(mob_.y + 1);
        mob_.x = int16_t(x + 2);
        if (under == 2) {
            char_ = kid_;
            spikesKill();
            kid_ = char_;
        }
        stopSound(0x36);
        return;
    }
    const int edge = toCol(x - 4);
    const int before = toCol(mob_.x - 4);
    if (before != edge || col != before) {
        const uint8_t type = getTile(mob_.room, edge, mob_.row);
        if ((tileIsWallLike(type) || type == 4 || under == 2) && mob_.speed == 0) {
            mob_.speed = 1;
            mob_.y = int16_t(mob_.y - 1);
            if (!soundPlaying(0x37) && under != 2)
                sound(8);
        }
    }
    char_ = kid_;
    if (char_.frame > 0x56 && char_.frame < 100 && mob_.row - char_.currRow == -1 &&
        char_.currCol == toCol(x - 8))
        hangRelease();
    kid_ = char_;
    mob_.x = int16_t(x);
    if (mob_.unused != 0)
        sound(0x36);
}

void Play::wallPushesKid()
{
    // 3c59:027a: the prince in its row, just in front of it (or already
    // squeezed, special 4), is pushed
    char_ = kid_;
    const int x = char_.x + (char_.direction == 0 ? 0 : 0xd);
    if (char_.room != mob_.room || char_.currRow != mob_.row)
        return;
    const int front = mob_.x + 0x8c;
    if (char_.special == 4 || (front < x && front + 0x10 > x)) {
        wallPushes();
        kid_ = char_;
    }
}

void Play::wallPushes()
{
    // 3c59:056c: Char is kept in front of it; with room behind him he
    // stumbles away (0x2f or 0x30; with the sword out 0x5d); against a wall
    // or a gate he is squeezed (special 4, sequence 0x47, its sound 0x37,
    // the song of his death 0xd), crushed once it stops (frame 0xb9)
    if (char_.action == 5)
        return;
    int seq = -1;
    if (mob_.x < char_.x - 0x90) {
        char_.x = int16_t(mob_.x + 0x8c);
        if (char_.direction == -1)
            char_.x = int16_t(char_.x - 0xd);
    }
    const int back = char_.x - (char_.direction == 0 ? 0x15 : 8);
    const int col = xToCol(back);
    const uint8_t type = getTile(char_.room, col, char_.currRow);
    if (!tileIsWallLike(type) && type != 4) {
        if (char_.alive < 0) {
            if (char_.sword == 1) {
                seq = 0x5d;
                char_.sword = 0;
            } else {
                seq = char_.direction == 0 ? 0x2f : 0x30;
            }
        } else {
            char_.x = int16_t(char_.x - 8);
        }
    } else {
        char_.x = int16_t(columnLeft(col + 1) + 8);
        if (char_.direction == 0)
            char_.x = int16_t(char_.x + 0x11);
        if (type != 2) {
            if (mob_.unused == kStopped) {
                if (char_.alive < 0) {
                    takeHp(char_.hitPoints);
                    char_.alive = 0;
                }
                char_.frame = 0xb9;
            } else {
                const int edge = toCol(mob_.x - 10);
                const uint8_t near = getTile(char_.room, edge, char_.currRow);
                if (!tileIsWallLike(near) && near != 4) {
                    if (char_.alive < 0) {
                        const int other = toCol(mob_.x - 0xf);
                        if (other != edge) {
                            const uint8_t next = getTile(char_.room, other, char_.currRow);
                            if (tileIsWallLike(next) || next == 4)
                                sound(1);
                        }
                    }
                } else {
                    if (char_.alive < 0) {
                        stopSound(1);
                        sound(0x37);
                    }
                    if (char_.charid == 0 || char_.charid == 1)
                        deathKind_ = 0xd;
                }
                char_.special = 4;
                seq = 0x47;
            }
        }
    }
    if (seq != -1) {
        setCharY();
        char_.fallY = 0;
        seqtblOffsetChar(seq);
        playSeq();
    }
}

int Play::wallEdge(int row, int room, bool left)
{
    // 3c59:0368: where the sliding wall of that row stops someone: its
    // left side (none: DS:0d22), out at the wall or gate behind it when it
    // has gone past one, or its right side (none: 0)
    const Mob* wall = slidingWall(room, row);
    if (!wall)
        return left ? program_->word(0x0d22) : 0;
    if (!left)
        return wall->x + 0xaf;
    const int edge = wall->x + 0x89;
    const int col = xToCol(wall->x + 0x69);
    const uint8_t type = view_.level().tile(wall->room, rowLine(wall->row) + col);
    if (!tileIsWallLike(type) && type != 4)
        return edge;
    int x = columnLeft(col + 1) + 0x18;
    if (char_.direction == 0)
        x += collRight_ - collLeft_;
    return std::max(x, edge);
}

bool Play::wallAt(int margin)
{
    // 3c9e:0630 (3c59:0a80): the sliding wall of the tile looked at reaches
    // into its column (widened by `margin`)
    int edge = wallEdge(tileRow_, tileRoom_, false);
    if (edge == 0)
        return false;
    const int left = tileCol_ * 0x20;
    if (edge - 0x8c < left - margin + 0x20 || left + 0x20 - margin + 0x20 < edge - 0x8c) {
        edge = wallEdge(tileRow_, tileRoom_, true);
        if (edge - 0x8c < left - margin)
            return false;
        if (left + 0x20 - margin < edge - 0x8c)
            return false;
    }
    return true;
}

bool Play::wallNextToSpikes()
{
    // 3c9e:05be (3c59:0a0e): the tile looked at kept, a sliding wall in
    // either of the next two columns
    const uint8_t tile = currTile_;
    const uint16_t modifier = currModifier_;
    const int8_t tilepos = currTilepos_;
    const uint8_t room = tileRoom_;
    const int8_t col = tileCol_, row = tileRow_;
    getTile(room, col + 1, row);
    bool near = wallAt(0x10);
    if (!near) {
        getTile(room, col + 2, row);
        near = wallAt(0x10);
    }
    currTile_ = tile;
    currModifier_ = modifier;
    currTilepos_ = tilepos;
    tileRoom_ = room;
    tileCol_ = col;
    tileRow_ = row;
    return near;
}

int Play::wallNearChar()
{
    // 1b52:14fc (the temple's 3c9e:06ba, 3c59:0b0a): the sliding wall of
    // Char's row: its left side if he is before its right one, else that
    // (0: none)
    if (view_.level().area() != Area::Temple)
        return 0;
    const int right = wallEdge(char_.currRow, char_.room, false);
    if (right != 0 && char_.x < right)
        return wallEdge(char_.currRow, char_.room, true);
    return right;
}

void Play::wallCollisions(RowCollision& row, int number)
{
    // 3c80:01a2 (3c59:0412): its sides marked in that row's collisions
    // like a wall's; moving, in Char's row, a side that went into the next
    // column carries what the frame before had there
    const Mob* wall = slidingWall(char_.room, number);
    if (!wall)
        return;
    auto mark = [&](int x, int next, uint8_t side) {
        const int col = xToCol(x);
        if (col < 0 || col >= 10)
            return;
        row.flags[col] |= side;
        row.room[col] = int8_t(wall->room);
        if (wall->unused == kStopped || char_.currRow != number)
            return;
        const int after = xToCol(next);
        if (after == col || after < 0 || after >= 10)
            return;
        prevRow_.flags[col] |= prevRow_.flags[after] & side;
        if ((row.flags[after] & side) == 0)
            prevRow_.flags[after] &= uint8_t(~side);
    };
    if (wall->x + 0x89 < collRight_)
        mark(wall->x + 0x89, wall->x + 0x8a, 0x0f);
    if (collLeft_ < wall->x + 0xaf)
        mark(wall->x + 0xaf, wall->x + 0xb0, 0xf0);
}

void Play::drawWall(Canvas& canvas, Mob& mob)
{
    // 3c59:0084 (with 3c59:02d6, the pictures 0x86-0x89 of its pieces):
    // seen in the room shown (or the ones around), its front (0x50), the
    // next column (0x4f), then the upper pieces as far as its home, each
    // 24 pixels (0x56-0x5a and 0x51-0x55 by the distance to its home, so
    // they do not slide over it)
    if (mob.speed == -1)
        return;
    const int tilepos = getTilepos(toCol(mob.x), yToRow(mob.y));
    if (!tileVisible(tilepos < 0 ? 0x1e : tilepos, mob.room))
        return;
    int dx = 0, dy = 0;
    if (mob.room == drawnRoom_) {
    } else if (mob.room == roomB_ && roomB_ != 0) {
        dy = 0xbf;
    } else if (mob.room == roomA_ && roomA_ != 0) {
        dy = -0xbf;
    } else if (mob.room == roomL_ && roomL_ != 0) {
        dx = -0x140;
    } else if (mob.room == roomR_ && roomR_ != 0) {
        dx = 0x140;
    } else {
        return;
    }
    auto& set = view_.pictures().sets[4];
    Rect box = {mob.y + dy, mob.x + dx, mob.y + dy + 1, mob.x + dx};
    auto draw = [&](int picture, int x, int y) {
        if (const Shape* shape = set.picture(picture, false)) {
            const int top = y + dy - shape->height + 1;
            drawShape(canvas, *shape, top, x + dx, true);
            box.top = std::min(box.top, top);
            box.right = std::max(box.right, x + dx + shape->width);
        }
    };
    const int home = mob.image;
    auto pieces = [&](int first, int x, int y) {
        for (; x < home; x += 0x18)
            draw(first + (home - x) % 5, x, y);
    };
    draw(0x50, mob.x, mob.y);
    if (mob.x + 0x20 < home)
        draw(0x4f, mob.x + 0x20, mob.y - 1);
    if (mob.x + program_->word(kPieceDy + 10) < home)
        pieces(0x56, mob.x + program_->word(kPieceDy + 10), mob.y + program_->word(kPieceDy + 8));
    if (mob.x + program_->word(kPieceDy + 2) < home) {
        pieces(0x51, mob.x + program_->word(kPieceDy + 2), mob.y + program_->word(kPieceDy));
        pieces(0x51, mob.x + program_->word(kPieceDy + 6), mob.y + program_->word(kPieceDy + 4));
    }
    drawFrontOver(box);
}

} // namespace pop2dos
