// The prince's life in a level, as the ROM keeps it: his strength, what he
// picks up (the sword, potions and their effects), dying and starting the
// level again, and the way to the next level.

#include "core/pop1snes/play.h"

#include "core/pop1snes/playRam.h"

namespace pop1snes {

using namespace playRam;

namespace {
constexpr uint32_t Strength = 0x7e0508, StrengthChange = 0x7e0509, MaxStrength = 0x7e050a;
constexpr uint32_t GuardStrength = 0x7e050b, GuardChange = 0x7e050c;
constexpr uint32_t KeptMaxStrength = 0x7e051d;   // the strength each level starts with
constexpr uint32_t ItemTaken = 0x7e051c;         // ff the sword, or the potion's object
constexpr uint32_t GotSword = 0x7e0532;
constexpr uint32_t Weightless = 0x7e0500;
constexpr uint32_t NextLevel = 0x7e0544;         // the level asked for (== $0579: none)
constexpr uint32_t Level = 0x7e0579;
}

// 01:f33b ctrlplayer: off the level's bottom he dies; his controls; dead,
// the time until a button starts the level again
void Play::ctrlPlayer()
{
    // 01:f404
    if (at(CharScrn) >= 0x18) {
        if (at(CharLife) & 0x80) {
            sound(0x13);
            decStrength(0x64);
            at(0x7e0518) = 0;
        }
        if (at(CharLife) & 0x80)
            at(CharLife) = 0;
        at(CharPosn) = 0xb9;
    }
    playerCtrl();
    if (at(CharLife) & 0x80)
        return;
    at(0x7e04b5) = 0;
    // 01:f834: lying dead
    static const uint8_t kDead[] = {0xb0, 0xb1, 0xb2, 0xb8, 0xb9, 0xba};
    bool lying = false;
    for (uint8_t p : kDead)
        lying = lying || at(CharPosn) == p;
    if (!lying)
        return;
    if (at(CharLife) == 0)
        music(console_.rom().song(at(0x7e0484) == 1 || at(0x7e050f) ? 0x15 : 0x16), 2);   // 01:f42f: the death's music
    if (at(CharLife) < 4) {
        ++at(CharLife);
        return;
    }
    if (getUnderFt().object != 2 && at(CharLife) < 0x24)
        ++at(CharLife);
    // 01:f387: "Press button to continue" for a while, then the game ends
    // ($0579 fe); a button pressed, the level again
    if (at(Level) == 0x15 || (at(Level) > 0x15 && at(Level) - 0x16 >= 5)) {
        if (at(Level) != 0x80)
            at(Level) = 0xfe;
        return;
    }
    if (at(0x7e0541))
        return;
    int left = at(0x7e0518);
    if (at(0x7e0533) != 2 || left == 0) {
        at(0x7e0533) = 2;
        at(0x7e0518) = 0xff;
        left = 0xff;
    }
    if (left == 1) {
        at(Level) = 0xfe;   // 01:f3f1
        return;
    }
    if (at(0x7e0280) | at(0x7e0281)) {
        at(NextLevel) = at(Level);
        at(Level) = 0xff;
    }
}

// 01:a5cc: the sword or a potion under him or in front of him picked up
bool Play::tryPickup()
{
    auto isItem = [](int object) {
        return object == 0x0a || object == 0x12 || object == 0x13 || object == 0x14 || object == 0x15
               || object == 0x16 || object == 0x1c || object == 0x1a;
    };
    if (isItem(getUnderFt().object)) {
        if (cmpSpace(getBehind()))
            return false;
        at(CharX) = uint8_t(addCharX(-14));
        rereadBlocks();
    }
    const Block front = getInFront();
    if (!isItem(front.object))
        return false;
    pickItUp(front.object);
    return true;
}

// 01:a605 PickItUp: he steps to it and crouches, then takes it
void Play::pickItUp(int object)
{
    if (at(CharPosn) != 0x6d) {
        const Barrier b = barrierDist();
        if (b.what != 2)
            at(CharX) = uint8_t(addCharX(b.distance));
        if (!(at(CharFace) & 0x80))
            at(CharX) = uint8_t(addCharX(-2));
        doCrouch();
        return;
    }
    at(0x7e0264) = 0;
    const int scrn = at(0x7e04cf), place = at(0x7e04ce) * 10 + int8_t(at(0x7e04cd));
    // 01:e37f: the item taken
    at(ItemTaken) = uint8_t(object == 0x0a ? 0xff : objectAt(scrn, place));
    at(clrbtn) = 1;
    setPlace(scrn, place, 1, 0);
    setPlace(scrn, place, 2, 0);
    jumpSeq(object == 0x0a ? 0x5b : 0x4e);
}

// 01:cfdd / 01:cfff: the sequence's effect: what he took works
void Play::itemEffect()
{
    if (at(CharID) != 0) {
        if (at(ItemTaken) == 0x13) {
            if (at(0x7e050d) < 0x0f)
                ++at(0x7e050d);
            at(GuardChange) = uint8_t(at(0x7e050d) - at(GuardStrength));
        }
        return;
    }
    const int item = at(ItemTaken);
    if (item == 0)
        return;
    if (item & 0x80) {   // the sword
        at(GotSword) = 1;
        music(console_.rom().song(0x17), 3);
        at(0x7e04c4) = 0x7f;
        at(0x7e04c3) = 3;
        return;
    }
    switch (item) {
    case 0x12:   // strength back
        if (at(Strength) == at(MaxStrength))
            return;
        at(0x7e04c4) = 0x2f;
        at(0x7e04c3) = 2;
        music(console_.rom().song(0x1f), 1);
        at(StrengthChange) = 1;
        break;
    case 0x13:   // one more
        at(0x7e04c4) = 0x6f;
        at(0x7e04c3) = 5;
        music(console_.rom().song(0x18), 1);
        if (at(MaxStrength) < 0x0f)
            ++at(MaxStrength);
        at(StrengthChange) = uint8_t(at(MaxStrength) - at(Strength));
        break;
    case 0x16:   // weightless
        music(console_.rom().song(0x18), 1);
        at(Weightless) = 0xc8;
        at(0x7e0540) = 3;
        break;
    case 0x15:   // the screen upside down
        at(0x7e04db) ^= 0xff;
        at(0x7e04d4) = 2;
        break;
    case 0x14:   // poison
        sound(0x14);
        at(StrengthChange) = 0xff;
        break;
    case 0x1c:   // all of it
        sound(0x14);
        at(StrengthChange) = uint8_t(-at(Strength));
        break;
    case 0x1a:
        sound(0x0b);
        at(0x7e04b4) = 3;
        break;
    default:
        break;
    }
}

// 01:d0ad: the other effects (the character's kind, or $04b4)
void Play::otherEffect(int value)
{
    if (!(value & 0x80)) {
        at(0x7e04b4) = uint8_t(value);
        return;
    }
    static const uint8_t kKinds[] = {0x00, 0x64, 0xc8, 0xc9};
    const int k = value & 0x7f;
    if (k < 4)
        at(CharID) = kKinds[k];
}

// 01:f865: the strength changed this turn (no more than its most)
void Play::updateStrength()
{
    const int s = (at(Strength) + at(StrengthChange)) & 0xff;
    if (s <= at(MaxStrength))
        at(Strength) = uint8_t(s);
    const int g = (at(GuardStrength) + at(GuardChange)) & 0xff;
    if (g <= at(0x7e050d))
        at(GuardStrength) = uint8_t(g);
}

// 00:d0cc (00:b613): the strength row at the screen's bottom (the middle
// layer's row 26): the prince's on the left (full, empty), the guard's
// on the right; 01:c726 sends it to video memory
void Play::drawLifeBar()
{
    uint32_t to = 0x7eee82;
    const int strength = at(Strength), most = at(MaxStrength);
    for (int k = 0; k < 15; ++k, to += 2)
        console_.setRamWord(to, k < strength ? 0x3efc : k < most ? 0x3efe : 0x3eff);
    const int guardKind = at(0x7e0484);
    const int guard = guardKind == 4 || guardKind == 6 ? 0 : at(GuardStrength);
    for (int y = 15; y > 0; --y, to += 2)
        console_.setRamWord(to, y - 1 < guard ? 0x3efd : 0x3eff);
    console_.copyToVram(0x7eee80, 0x5f40, 0x40);
}

// 01:c4f4: where the flames sit on each kind of torch, for the level
void Play::torchSettings()
{
    const uint32_t entry = 0x010000 | console_.rom().word(0x01c54e + uint32_t(at(Level)) * 2);
    for (uint32_t k = 0; k < 4; ++k) {
        at(0x7e0836 + k) = console_.rom().byte(entry + k * 2);
        at(0x7e083a + k) = console_.rom().byte(entry + k * 2 + 1);
    }
    at(0x7e083e) = uint8_t(at(0x7e0269) * 2 + console_.rom().byte(0x01c5c4 + at(Level)));
}

// 01:c330: the torches' flames, two 8x8 sprites each, a frame more each
// time (tiles 0x1a0-0x1b7, 00:f81c's drawing 0x43f)
void Play::drawTorches()
{
    for (int x = at(0x7e0825) - 1; x >= 0; --x) {
        const uint32_t i = uint32_t(x);
        at(0x7e0826 + i) = uint8_t(at(0x7e0826 + i) + 0x20);
        const int value = at(0x7e0826 + i), kind = at(0x7e082e + i);
        const int place = value & 0x1f;
        int px = console_.rom().byte(0x00889f + uint32_t(place)) + at(0x7e0836 + uint32_t(kind & 0x7f));
        if (kind & 0x80)
            px += 0xe8 - 0x100;
        if (px < 0 || px > 0xff)
            continue;
        const int py = console_.rom().byte(0x0088bd + uint32_t(place)) + at(0x7e083a + uint32_t(kind & 0x7f));
        const int tile = (value >> 5) + 0xa0;
        sprites_.addTile(px, py & 0xff, tile, at(0x7e083e), 4);
        sprites_.addTile(px, (py + 8) & 0xff, tile + 0x10, at(0x7e083e), 4);
    }
}

// 01:f8af: the weightless time
void Play::weightlessTime()
{
    const int t = at(Weightless);
    if (t == 0)
        return;
    at(Weightless) = uint8_t(t - 1);
    int flash = 0;
    if (t - 1 != 0) {
        flash = 0xff;
        if (t - 1 < 0x0f)
            flash = at(0x7e0540) ^ 0xff;
    }
    at(0x7e0540) = uint8_t(flash);
}

} // namespace pop1snes
