// The character against walls and gates, as the ROM checks it each turn
// (the Apple II original's COLL): for the rows around him, which barriers'
// edges he is past now and was not the turn before (01:96e2); a new one
// stops him with a bump (01:9875); a closed gate pushes him out (01:9aef).

#include "core/pop1snes/play.h"
#include "core/pop1snes/playRam.h"

namespace pop1snes {

namespace {
using namespace playRam;
// The collision rows, a byte a column: the barrier's left edge past his
// right one (0x0f) and its right edge past his left one (0xf0); and the
// room each column was read in. This turn's row, last turn's, below, above.
constexpr uint32_t CDthisframe = 0x7e05a5, CDlastframe = 0x7e05b5;
constexpr uint32_t CDbelow = 0x7e05c5, CDabove = 0x7e05d5;
constexpr uint32_t SNthisframe = 0x7e05e5, SNlastframe = 0x7e05f5;
constexpr uint32_t SNbelow = 0x7e0605, SNabove = 0x7e0615;
constexpr uint32_t CDrow = 0x7e0625, CDlastRow = 0x7e0626;
constexpr uint32_t collideL = 0x7e04fe, collideR = 0x7e04ff;
constexpr uint32_t CDLeftEj = 0x7e04f9, CDRightEj = 0x7e04fa;
constexpr uint32_t BarLeft = 0x019f40, BarRight = 0x019f47;   // by barrierKind
constexpr int bumpfall = 0x2d, hardbump = 0x2e, bump = 0x2f;
} // namespace

void Play::checkBarr()
{
    at(collideL) = 0xff;
    at(collideR) = 0xff;
    if (at(CharAction) == 7)
        return;
    at(CDrow) = at(CharBlockY);
    shiftCData();
    at(CDlastRow) = at(CDrow);
    // The columns from the one left of him to two right of his right edge
    int last = blockOfX(at(CDRightEj)) + 2;
    if (last >= 0x0b)
        last = 0x0b;
    at(0x7e04fb) = uint8_t(last);
    at(0x7e0503) = uint8_t(blockOfX(at(CDLeftEj)) - 1);
    getCData(CDthisframe, SNthisframe, at(CDrow));
    getCData(CDbelow, SNbelow, (at(CDrow) + 1) & 0xff);
    getCData(CDabove, SNabove, (at(CDrow) - 1) & 0xff);
    for (int x = 9; x >= 0; --x) {
        const int scrn = at(SNthisframe + uint32_t(x));
        if (((scrn + 1) & 0x80) || scrn != at(SNlastframe + uint32_t(x)))
            continue;
        const int now = at(CDthisframe + uint32_t(x)), before = at(CDlastframe + uint32_t(x));
        if (!(before & 0x0f) && (now & 0x0f))
            at(collideL) = uint8_t(x);
        if (!(before & 0xf0) && (now & 0xf0))
            at(collideR) = uint8_t(x);
    }
}

void Play::shiftCData()
{
    // Last turn's row is this turn's, or the one below or above it
    const int row = at(CDrow), lastRow = at(CDlastRow);
    uint32_t cd = CDbelow, scrn = SNbelow;
    if (row == lastRow || ((row + 3) & 0xff) == lastRow || ((row - 3) & 0xff) == lastRow) {
        cd = CDthisframe;
        scrn = SNthisframe;
    } else if (((row + 1) & 0xff) == lastRow || ((row - 2) & 0xff) == lastRow) {
        cd = CDabove;
        scrn = SNabove;
    }
    for (uint32_t k = 0; k < 10; ++k) {
        at(CDlastframe + k) = at(cd + k);
        at(SNlastframe + k) = at(scrn + k);
    }
    for (uint32_t k = 0; k < 10; ++k)
        at(SNthisframe + k) = at(SNabove + k) = at(SNbelow + k) = 0xfe;
}

void Play::getCData(uint32_t cd, uint32_t scrn, int row)
{
    at(0x7e04c9) = uint8_t(row);
    int left = console_.rom().byte(kBlockLeft + uint32_t(int8_t(at(0x7e0503)))) + 7;
    for (int x = int8_t(at(0x7e0503)); x != int8_t(at(0x7e04fb)); ++x) {
        bool found = false;
        at(0x7e04fd) = uint8_t(left);
        const int leftBar = getLeftBar(at(CharScrn), x, row, found);
        const int flags = leftBar >= at(CDRightEj) ? 0 : 0x0f;
        const int rightBar = getRightBar(at(CharScrn), x, row, found);
        const int value = (rightBar > at(CDLeftEj) ? 0xf0 : 0) | flags;
        const uint32_t column = at(0x7e04cd);
        if (column < 10) {
            at(cd + column) = uint8_t(value);
            at(scrn + column) = at(0x7e04cf);
        }
        left = (left + 0x0e) & 0xff;
    }
}

int Play::getLeftBar(int scrn, int x, int y, bool& found)
{
    const int kind = barrierKind(rdBlock(scrn, x, y));
    found = kind != 0;
    return found ? (at(0x7e04fd) + console_.rom().byte(BarLeft + uint32_t(kind))) & 0xff : 0xff;
}

int Play::getRightBar(int scrn, int x, int y, bool& found)
{
    const int kind = barrierKind(rdBlock(scrn, x, y));
    found = kind != 0;
    return found ? (at(0x7e04fd) + 0x0d - console_.rom().byte(BarRight + uint32_t(kind))) & 0xff : 0;
}

void Play::collisions()
{
    if (at(0x7e0502)) {   // passing through for a while
        --at(0x7e0502);
        return;
    }
    const int action = at(CharAction), posn = at(CharPosn);
    if (action == 2 || action == 6 || (posn >= 0x87 && posn < 0x95))
        return;   // hanging, climbing: through the barrier
    bool found = false;
    if (!(at(collideL) & 0x80)) {
        // A barrier's left side, facing right
        const int x = at(collideL);
        at(0x7e04c2) = uint8_t(x);
        if (at(CharSword) != 2 && at(CharFace) != 0)
            return;
        if (!checkColl1(x))
            return;
        const int edge = getLeftBar(at(0x7e04cf), at(0x7e04cd), at(0x7e04ce), found);
        collide((edge - at(CDRightEj)) & 0xff, 0xff);
    } else if (!(at(collideR) & 0x80)) {
        const int x = at(collideR);
        at(0x7e04c2) = uint8_t(x);
        if (at(CharSword) != 2 && !(at(CharFace) & 0x80))
            return;
        if (!checkColl1(x))
            return;
        const int edge = getRightBar(at(0x7e04cf), at(0x7e04cd), at(0x7e04ce), found);
        collide((edge - at(CDLeftEj)) & 0xff, 0);
    }
}

bool Play::checkColl1(int column)
{
    at(0x7e04cd) = uint8_t(column);
    int row = int8_t(at(CharBlockY));
    if (row < 0)
        row += 3;
    else if (row >= 3)
        row -= 3;
    at(0x7e04ce) = uint8_t(row);
    at(0x7e04cf) = at(SNthisframe + uint32_t(column));
    return barrierAt(rdBlock1());
}

// 01:9a49: a barrier at the place read ($04cf, $04cd, $04ce): its left
// edge to $04fd
bool Play::barrierAt(const Block& b)
{
    bool barrier = true;
    switch (b.object) {
    case 0x06:   // a gate high enough to pass under?
        barrier = !gateOpen(b);
        break;
    case 0x0c:
    case 0x0d:
        barrier = b.modifier == 2;
        break;
    case 0x1e:
    case 0x19:
        barrier = false;
        break;
    case 0x10:
        barrier = b.modifier >= 3 && b.modifier < 0x0a;
        break;
    case 0x08:
        // 01:9a74: level 5's mirror (room 16, place 5): the prince goes
        // through it in a running jump to the left; it breaks (01:d486)
        // and his shadow comes out of it this turn (01:d147, $0521)
        if (at(CharID) == 0 && at(0x7e0579) == 4 && at(CharScrn) == 0x0f && at(CharBlockY) == 0 &&
            int8_t(at(0x7e04ce)) * 10 + int8_t(at(0x7e04cd)) == 5 && at(CharPosn) >= 0x27 && at(CharPosn) < 0x2c &&
            (at(CharFace) & 0x80)) {
            setPlace(at(0x7e04cf), 5, 2, 0x7f);
            at(0x7e0521) = 0xff;
            barrier = false;
        }
        break;
    default:
        break;
    }
    if (!barrier)
        return false;
    at(0x7e04fd) = uint8_t(roomShiftX(console_.rom().byte(kBlockLeft + at(0x7e04cd))) + 7);
    return true;
}

int Play::roomShiftX(int x)
{
    const int room = at(0x7e04cf);
    if (room == at(VisScrn))
        return x;
    if (room == at(0x7e0566) || room == at(0x7e056a))
        return (x - 0x8c) & 0xff;
    if (room == at(0x7e0567) || room == at(0x7e056d))
        return (x + 0x8c) & 0xff;
    return x;
}

void Play::bumpSound()
{
    at(0x7e0520) = 1;
    // (the sound 0x0a, 01:c93a: not done yet)
}

void Play::collide(int distance, int direction)
{
    at(0x7e0585) = uint8_t(direction);
    if (!(at(CharLife) & 0x80) || at(CharPosn) == 0xb1)
        return;
    at(CharX) = uint8_t(at(CharX) + distance);
    Block b = rdBlock1();
    if (direction & 0x80) {
        if (b.kind == 2) {
            --at(0x7e04cd);
            b = rdBlock1();
        }
    } else if (b.object == 0x18 || b.kind == 2) {
        ++at(0x7e04cd);
        if (at(0x7e04cf) >= 0x18 && at(0x7e04cd) == 0x0a) {
            at(0x7e04cd) = 0;
            at(0x7e04cf) = at(CharScrn);
        }
        b = rdBlock1();
    }
    auto bumpFall = [&]() {
        at(CharX) = uint8_t(addCharX(0xfc));
        if (at(CharAction) != 4) {
            jumpSeq(bumpfall);
            animChar();
        } else
            at(CharXVel) = 0;
        bumpSound();
    };
    if (cmpSpace(b)) {
        bumpFall();
        return;
    }
    const int floor = console_.rom().byte(kFloorY + at(CharBlockY));
    if (at(CharSword) != 2 && ((floor - at(CharY)) & 0xff) >= 0x0f) {
        bumpFall();   // in the air
        return;
    }
    at(CharY) = uint8_t(floor);
    if (at(CharYVel) >= OofVelocity) {
        at(CharX) = uint8_t(addCharX(0xfb));
        return;
    }
    at(CharYVel) = 0;
    if (at(CharLife) == 0)
        return;
    if (at(CharSword) == 2) {
        if (at(0x7e0585) == at(CharFace)) {
            jumpSeq(0x41);
            animChar();
            at(CharX) = uint8_t(addCharX(1));
            return;
        }
        jumpSeq(0x40);
    } else {
        const int posn = at(CharPosn);
        const bool hard = posn == 0x18 || posn == 0x19 || (posn >= 0x28 && posn < 0x2b) || (posn >= 0x66 && posn < 0x6b);
        jumpSeq(hard ? hardbump : bump);
    }
    animChar();
    bumpSound();
}

bool Play::gateOpen(const Block& b)
{
    return (b.modifier >> 2) + 6 >= at(0x7e04f0);
}

void Play::checkGate()
{
    const int posn = at(CharPosn);
    if (!(at(CharAction) == 7 || posn == 0x0f || (posn >= 0x6c && posn < 0x6f)))
        return;
    Block b = getUnderFt();
    if (b.object != 6) {
        --at(0x7e04cd);
        b = rdBlock1();
        if (b.object != 6)
            return;
    }
    const uint32_t x = at(0x7e04cd);
    if (x >= 10 || (at(CDthisframe + x) & at(CDlastframe + x)) != 0xff || gateOpen(b))
        return;
    bumpSound();
    // 01:9b5d: pushed out the side he is on
    auto column = [&](int c) {
        const int room = at(0x7e04cf);
        if (room == at(0x7e0566) || room == at(0x7e056a))
            return c;
        if (room == at(0x7e0567) || room == at(0x7e056d))
            return c + 20;
        return c + 10;
    };
    at(0x7e04c2) = uint8_t(column(at(0x7e04cd)));
    getUnderFt();
    const int here = column(at(0x7e04cd));
    at(CharX) = uint8_t(at(CharX) + (here > at(0x7e04c2) ? 5 : 0xfb));
    at(0x7e04c2) = uint8_t(at(0x7e04c2) - 10);
}

} // namespace pop1snes
