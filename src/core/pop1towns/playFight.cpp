// The guard's mind and the sword fights of the FM Towns game (see play.h):
// the keys the guard presses (ram guard + 0x26, read like the kid's), by its
// skill's chances in MAIN.COM; the scripted guards of some levels; the
// swords meeting, the parries and the wounds.

#include "core/pop1towns/play.h"

#include "core/pop1towns/level.h"

namespace pop1towns {

namespace {
// The guards' chances by skill (out of 256), in MAIN.COM
constexpr uint16_t kStrikeChance = 0xb5da;
constexpr uint16_t kStrikeAgainChance = 0xb5e6;
constexpr uint16_t kParryChance = 0xb5f2;
constexpr uint16_t kParryAgainChance = 0xb5fe;
constexpr uint16_t kAdvanceChance = 0xb60a;
constexpr uint16_t kRestTime = 0xb616;
constexpr uint16_t kStrikeReach = 0xb656;  // by the kid's frame - 0x22
} // namespace

// ---------------------------------------------------------------- the guard's keys

void Play::pressBack(uint16_t si)
{
    // 1000:3af7
    setB(uint16_t(si + 0x26), b(uint16_t(si + 0x26)) | uint8_t((b(uint16_t(si + 3)) & 0x80) ? 8 : 4));
}

void Play::pressForward(uint16_t si)
{
    // 1000:3b05
    setB(uint16_t(si + 0x26), b(uint16_t(si + 0x26)) | uint8_t((b(uint16_t(si + 3)) & 0x80) ? 4 : 8));
}

void Play::pressKeys(uint16_t si, uint8_t al)
{
    // 1000:3b13 (up, 1), 3b18 (down, 2), 3b2c (the button, 0x10)
    setB(uint16_t(si + 0x26), b(uint16_t(si + 0x26)) | al);
}

bool Play::guardChance(uint16_t si, uint16_t table)
{
    // 1000:3b36: a random number under the guard's skill's chance
    const uint8_t al = random2();
    return al < b(uint16_t(table + b(uint16_t(si + 0x27))));
}

// ---------------------------------------------------------------- the guard's mind

void Play::guardMind(uint16_t si, uint16_t di)
{
    // 1000:35d4
    setB(uint16_t(si + 0x26), 0);
    for (uint16_t at : {uint16_t(0xf21a), uint16_t(0xf21b), uint16_t(0xf219)}) {
        if (b(at) != 0)
            setB(at, uint8_t(b(at) - 1));
    }
    const uint8_t type = b(si);
    if (type == 4) {
        setB(uint16_t(si + 0x23), 2);
        guardFights(si, di);
        return;
    }
    if (type == 0x18) {
        mouseMind(si);
        return;
    }
    if (type >= 2) {
        guardFights(si, di);
        return;
    }
    // The kid's copies of some levels
    switch (b(ram::kLevel)) {
    case 4:
        // the mirror's shadow runs away
        if (w(uint16_t(si + 0x1c)) != 3)
            return;
        if (w(uint16_t(si + 4)) >= 0x40 && w(uint16_t(si + 4)) < 0xb0)
            pressBack(si);
        else
            removeGuard(si);
        return;
    case 5:
        // the shadow drinks the flask
        if (w(uint16_t(si + 0x1c)) != 0x17) {
            removeGuard(si);
            return;
        }
        if (b(0xe748) == 0) {
            if ((tileAt(0x17, 1, 0) >> 8) < 0x14)
                return;
            setB(0xe749, 0);
        }
        guardScript(si, 0xb696);
        if (sw(uint16_t(si + 4)) < -0x2a)
            removeGuard(si);
        return;
    case 6:
        // the shadow at the gap
        if (w(uint16_t(si + 0x1c)) != 0) {
            removeGuard(si);
            return;
        }
        if ((b(uint16_t(si + 3)) & 0x7f) == 0x56)
            return;
        if (b(0xf22e) == 0) {
            if (b(0xf26d) != 2) {
                setB(0xf26d, 2);
                song(0xa, 0xff);
                return;
            }
            if (!musicDone())
                return;
            setB(0xf26d, 0);
            setB(0xf22e, 0xff);
        }
        if (b(uint16_t(di + 2)) == 0x2b && w(uint16_t(di + 4)) < 0x58)
            pressKeys(si, 0x10);
        pressBack(si);
        return;
    case 0xc:
        shadowMind(si, di);
        return;
    default:
        return;
    }
}

void Play::shadowMind(uint16_t si, uint16_t di)
{
    // 1000:36c7: level 12's shadow
    if (w(uint16_t(si + 0x1c)) == 0xe && b(0xf223) == 0) {
        if (w(uint16_t(di + 4)) >= 0x68) {
            copyKid(0xb684);
            return;
        }
        setB(0xf223, 1);
    }
    if (b(uint16_t(si + 0x23)) >= 2) {
        if (b(0xf217) != 0 && b(0xf219) == 0)
            pressKeys(si, 2);
        else
            guardSword(si, di);
        return;
    }
    if (b(uint16_t(di + 0x23)) < 2 && b(0xf217) != 0) {
        // 1000:3733: the kid puts his sword away: they become one
        if (distance(si, di) >= 0) {
            if (b(0xf265) != 2)
                return;
            const uint8_t al = b(uint16_t(di + 2));
            if (al < 3)
                return;
            if (al >= 0xf && !(al >= 0x7f && al < 0x85))
                return;
            pressBack(si);
            return;
        }
        setB(0xf21d, 7);
        setB(0xf21e, 0xa);
        lifeUp(di);
        setB(ram::kKidFlash, 0x2a);
        setB(uint16_t(di + 3), b(uint16_t(si + 3)));
        setB(si, 2);
        removeGuard(si);
        return;
    }
    if (b(0xf265) >= 2 && distance(si, di) < 0x5a) {
        if (b(uint16_t(si + 2)) == 0xf) {
            pressKeys(si, 2);
            pressBack(si);
        }
        return;
    }
    if (distance(si, di) < 0)
        pressForward(si);
}

void Play::guardScript(uint16_t si, uint16_t bx)
{
    // 1000:377b: a scripted guard's moves (pairs of pass and move)
    setW(0xe746, bx);
    if (b(0xe748) >= 0xfe)
        return;
    setB(0xe748, uint8_t(b(0xe748) + 1));
    uint8_t ah = b(0xe749);
    uint8_t al = b(uint16_t(bx + ah));
    if (al > b(0xe748)) {
        --ah;
        al = b(uint16_t(bx + ah));
    } else {
        ++ah;
        al = b(uint16_t(bx + ah));
        ++ah;
        setB(0xe749, ah);
    }
    switch (al) {
    case 1: pressBack(si); break;
    case 2: pressForward(si); break;
    case 3: pressKeys(si, 1); break;
    case 4: pressKeys(si, 2); break;
    case 5: pressKeys(si, 1); pressBack(si); break;
    case 6: pressKeys(si, 0x10); break;
    default: break;
    }
}

void Play::mouseMind(uint16_t si)
{
    // 1000:37d7: level 8's mouse (type 0x18)
    if ((b(uint16_t(si + 3)) & 0x7f) == 0x56)
        return;
    if (b(uint16_t(si + 1)) != 0) {
        if (w(uint16_t(si + 4)) != 0x7e)
            return;
        setB(0xf212, 0xff);
        setSequence(si, 0x6b);
        runSequence(si);
        return;
    }
    if (w(uint16_t(si + 4)) >= 0xa2)
        removeGuard(si);
}

void Play::guardFights(uint16_t si, uint16_t di)
{
    // 1000:3809
    if (w(0xcd1e) == 0 && b(ram::kLevel) == 0xd && b(0xf212) == 0) {
        // Jaffar waits for his music
        if ((b(uint16_t(si + 3)) & 0x7f) == 0x56)
            return;
        if (b(0xf22e) == 0 && b(uint16_t(si + 0x23)) != 2) {
            if (b(0xf26d) != 2) {
                setB(0xf26d, 2);
                song(0xa, 0xff);
                return;
            }
            if (!musicDone())
                return;
            setB(0xf26d, 0);
            setB(0xf22e, 0xff);
        }
    }
    if (b(ram::kLevel) == 0xe && b(0xf212) == 0) {
        // the princess
        if ((b(uint16_t(si + 3)) & 0x7f) == 0x56)
            return;
        if (b(uint16_t(si + 0x23)) != 2) {
            const uint8_t frame = b(uint16_t(si + 2));
            if (frame == 0xca) {
                setB(0xf21d, 7);
                setB(0xf21e, 8);
                return;
            }
            if (frame != 0xbe)
                return;
            if (b(0xf26d) != 2) {
                setB(0xf26d, 2);
                setB(0xf26e, 0xff);
                song(9, 0xff);
                return;
            }
            if (!musicDone2())
                return;
            setSequence(si, 0x75);
            return;
        }
    }
    if (b(uint16_t(si + 0x23)) >= 2) {
        guardSword(si, di);
        return;
    }
    // 1000:38b6: the sword still put away
    if (b(uint16_t(di + 0x25)) == 0)
        return;
    const uint16_t ax = uint16_t(distance(si, di));
    const int row = int16_t(uint16_t(w(uint16_t(di + 6)) + 0x37)) >> 6;
    if (!(uint8_t(row) == b(uint16_t(si + 0x1b)) && ax >= 0xfff8)) {
        if (b(0xf218) != 0) {
            setB(0xf218, 0);
            if (ax >= 0x80 && ax < 0xfffc) {
                pressKeys(si, 2);
                return;
            }
        }
        if (ax >= 0x80)
            return;
    }
    if (b(0xf265) != 0) {
        pressKeys(si, 2);
        pressBack(si);
    }
}

void Play::guardSword(uint16_t si, uint16_t di)
{
    // 1000:38fa: the sword out
    const uint8_t frame = b(uint16_t(si + 2));
    if (frame == 0xa6 || frame < 0x96)
        return;
    const uint8_t sees = b(0xf265);
    if (sees < 2) {
        if (sees == 1)
            return;
        if (b(0xf25f) != 0) {
            guardFollows(si, di);
            return;
        }
        if (b(si) == 4)
            return;
        pressKeys(si, 2);
        pressForward(si);
        return;
    }
    uint16_t ax = uint16_t(distance(si, di));
    if (int16_t(ax) >= 0 && ax >= 0xc) {
        const uint8_t dl = b(uint16_t(di + 2));
        if (dl >= 0x66 && dl < 0x76 && b(uint16_t(di + 1)) == 5)
            return;
    }
    ax = uint16_t(distance(si, di));
    if (ax < 0x23) {
        const uint16_t close = b(uint16_t(si + 0x23)) >= 2 ? 0xc : 8;
        if (ax >= close) {
            guardDuel(si, di);
            return;
        }
        if (b(uint16_t(si + 3)) != b(uint16_t(di + 3)))
            pressBack(si);
        else
            pressForward(si);
        return;
    }
    // 1000:396d: far
    if (b(0xf219) != 0)
        return;
    if ((b(uint16_t(si + 3)) ^ b(uint16_t(di + 3))) & 0x80) {
        const uint8_t al = b(uint16_t(di + 2));
        if (al >= 7 && al < 0xf) {
            if (uint16_t(distance(si, di)) < 0x28)
                pressKeys(si, 0x10);
            return;
        }
        if (al >= 0x22 && al < 0x2c) {
            const uint16_t reach = uint16_t(int8_t(b(uint16_t(kStrikeReach + al - 0x22))));
            if (uint16_t(distance(si, di)) < reach)
                pressKeys(si, 0x10);
            return;
        }
    }
    if (!standable(uint8_t(lookAhead(si))) || !standable(uint8_t(lookAheadFar(si))))
        pressForward(si);
    else
        pressBack(si);
}

void Play::guardFollows(uint16_t si, uint16_t di)
{
    // 1000:39c2: after the kid, who fell
    const uint8_t action = b(uint16_t(di + 1));
    if (action == 2 || action == 6)
        return;
    const auto passes = [&](uint16_t look, bool floor) {
        const int dx = blockKind(look);
        return dx == 0 || (dx == 1 && bool(look & 1) == floor && (b(uint16_t(si + 3)) & 0x80));
    };
    uint16_t look = lookAhead(si);
    if (passes(look, false)) {
        if (standable(uint8_t(look))) {
            pressBack(si);
            return;
        }
        setW(ram::kLookRow, uint16_t(w(ram::kLookRow) + 1));
        look = tileAt();
        const uint8_t kind = uint8_t(look) >> 3;
        if (kind != 5 && kind != 1 && passes(look, true) && standable(uint8_t(look))
            && uint8_t(b(uint16_t(si + 0x1b)) + 1) == b(uint16_t(di + 0x1b))) {
            pressBack(si);
            return;
        }
    }
    setB(0xf25f, 0);
    pressForward(si);
}

void Play::guardDuel(uint16_t si, uint16_t di)
{
    // 1000:3a38: at the sword's length
    if (b(uint16_t(di + 0x23)) != 2) {
        if (b(0xf219) != 0)
            return;
        if (uint16_t(distance(si, di)) < 0x1d)
            pressKeys(si, 0x10);
        else
            pressBack(si);
        return;
    }
    uint16_t ax = uint16_t(distance(si, di));
    if (ax >= 0xa && ax < 0x1d) {
        guardParries(si, di);
        if (b(0xf219) != 0)
            return;
        ax = uint16_t(distance(si, di));
        if (ax >= 0xa && ax < 0x1d) {
            guardStrikes(si, di);
            return;
        }
    }
    // 1000:3a7a
    if (b(uint16_t(si + 0x27)) != 0 && b(0xf21b) != 0)
        return;
    if (guardChance(si, kAdvanceChance))
        pressBack(si);
}

void Play::guardParries(uint16_t si, uint16_t di)
{
    // 1000:3a91
    const uint8_t al = b(uint16_t(di + 2));
    if (al != 0x98 && al != 0x99 && al != 0xa2)
        return;
    if (!guardChance(si, b(0xf21a) == 0 ? kParryChance : kParryAgainChance))
        return;
    const uint8_t r = random2();
    if (r < (b(ram::kLevel) >= 0xc ? 0xdc : 0xcc))
        pressKeys(si, 1);
}

void Play::guardStrikes(uint16_t si, uint16_t di)
{
    // 1000:3acd
    const uint8_t dl = b(uint16_t(di + 2));
    if (dl == 0xa9 || dl == 0x97)
        return;
    const uint8_t al = b(uint16_t(si + 2));
    if (guardChance(si, (al == 0xa1 || al == 0x96) ? kStrikeAgainChance : kStrikeChance))
        pressKeys(si, 0x10);
}

// ---------------------------------------------------------------- swords meeting

void Play::swordsMeet()
{
    // 1000:3dc8
    if (b(0xf265) < 2)
        return;
    const uint8_t al = b(uint16_t(ram::kKid + 2));
    if (al == 0 || (al >= 0xdb && al < 0xe5))
        return;
    swordHits(ram::kGuard, ram::kKid);
    swordHits(ram::kKid, ram::kGuard);
}

void Play::swordHits(uint16_t si, uint16_t di)
{
    // 1000:3dee: si's strike parried by di, or reaching him (action 0x63)
    if (b(uint16_t(si + 0x23)) != 2 || b(uint16_t(si + 0x1b)) != b(uint16_t(di + 0x1b)))
        return;
    const uint8_t frame = b(uint16_t(si + 2));
    if (frame != 0x99 && frame != 0x9a)
        return;
    uint16_t ax = uint16_t(distance(si, di));
    if (ax < 0x1d) {
        const uint8_t dl = b(uint16_t(di + 2));
        if (dl == 0x96 || dl == 0xa1) {
            setB(uint16_t(di + 2), 0xa1);
            if (b(si) != 0)
                setB(0xf21a, 4);
            setSequence(si, 0x45);
            runSequence(si);
            return;
        }
    }
    if (frame != 0x9a)
        return;
    ax = uint16_t(distance(si, di));
    const uint16_t near = b(uint16_t(di + 0x23)) >= 2 ? 0xc : 8;
    if (ax >= near && ax < 0x1d)
        setB(uint16_t(di + 1), 0x63);
}

void Play::swordWounds()
{
    // 1000:3e56
    if (b(ram::kGuard) == 1) {
        if (b(uint16_t(ram::kGuard + 1)) == 0x63)
            hurt(ram::kKid, 1);
        else if (b(uint16_t(ram::kKid + 1)) == 0x63)
            hurt(ram::kGuard, 1);
    }
    if (b(uint16_t(ram::kGuard + 1)) == 0x63) {
        if (b(uint16_t(ram::kKid + 1)) == 0x63)
            setB(uint16_t(ram::kKid + 1), 1);
        wounded(ram::kGuard);
        random2();
        setB(0xf219, b(uint16_t(kRestTime + b(uint16_t(ram::kGuard + 0x27)))));
    }
    if (b(uint16_t(ram::kKid + 1)) == 0x63)
        wounded(ram::kKid);
}

void Play::wounded(uint16_t si)
{
    // 1000:3eaf
    if (b(uint16_t(si + 0x25)) == 0)
        return;
    bool killed;
    if (b(uint16_t(si + 0x23)) != 2) {
        hurt(si, 0x64);
        killed = true;
    } else if (b(si) == 4) {
        killed = false;
    } else {
        hurt(si, 1);
        killed = dead(si);
    }
    if (!killed) {
        woundedLands(si, 0x4a);
        return;
    }
    // 1000:3ed1
    kidSound(si, 1);
    setW(0xf118, uint16_t(int16_t(int8_t(b(uint16_t(si + 0x1a))))));
    setW(0xf11a, uint16_t(int16_t(int8_t(b(uint16_t(si + 0x1b))))));
    const uint16_t look = lookAhead2(si);
    if ((uint8_t(look) >> 3) != 1 && !(look & 3) && edgeDistance(si) < 4) {
        setW(uint16_t(si + 4), uint16_t(xFacing(si, edgeDistance(si) - 0x10)));
        setW(0xf11a, uint16_t(w(0xf11a) + 1));
        setB(uint16_t(si + 0x1b), uint8_t(b(uint16_t(si + 0x1b)) + 1));
        setSequence(si, 0x51);
        hurtSound(si);
        runSequence(si);
        return;
    }
    woundedLands(si, 0x55);
}

void Play::woundedLands(uint16_t si, int n)
{
    // 1000:3f21
    setSequence(si, n);
    setW(uint16_t(si + 6), uint16_t(rowBottom(sw(0xf11a))));
    setB(uint16_t(si + 0x1f), 0);
    hurtSound(si);
    runSequence(si);
}

} // namespace pop1towns
