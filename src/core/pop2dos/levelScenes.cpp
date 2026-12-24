// The scenes between levels (see levelScenes.h), step by step as ovl0
// 255a:0708, 03a035 and 255a:04f9 play them.

#include "core/pop2dos/levelScenes.h"

#include <algorithm>

#include "core/pop2dos/animation.h"

namespace pop2dos {

namespace {
// The frame's set (its picture 1, the big letters) and the sets of the
// animations of TRANS.DAT
constexpr int kFrameSet = 25000;
constexpr int kTransSet = 25000;
constexpr int kTileSet = 3500;
// The top of the screen (DS:097e) and the picture area of the frame (DS:13b0)
constexpr Rect kTop = {0, 0, 192, 320};
constexpr Rect kPictureArea = {32, 40, 152, 280};
// The pictures the scenes' functions turn round (the handles of the
// animation from +0x4c0, 400 to 0x1b3)
constexpr int kFirstTurned = 400, kEndTurned = 0x1B4;
// Drawn with all their pixels (2e99:0876 mode 0) or without colour 0 (10)
constexpr bool kOpaque = false, kSeeThrough = true;

const NisPlayer::Palette kBlack{};

void draw(NisPlayer& nis, Canvas& on, int set, int index, int top, int left, bool seeThrough)
{
    drawShape(on, nis.shape(set, index), top, left, seeThrough);
}

// ovl0 035910: the row of 10 tiles at the top (picture 7 of set 3500)
void drawTiles(NisPlayer& nis)
{
    for (int i = 0; i < 10; ++i)
        draw(nis, nis.screen(), kTileSet, 7, 0, i * 0x20, kOpaque);
}

// ovl0 035942: the animation's pictures turned round
void turnPictures(NisPlayer& nis, const Animation& animation)
{
    for (const int index : animation.pictures())
        if (index >= kFirstTurned && index < kEndTurned)
            nis.mirrorShape(kTransSet, index);
}

// The screen black and cleared (2129:79a3, 2129:6632)
void clear(NisPlayer& nis)
{
    nis.blackPalette();
    fillRect(nis.screen(), nis.screen().clip, 0);
}

// An animation of TRANS.DAT (ovl0 2ab1:0be4 with base 25000): stopped by
// its function as by a key
void animate(Animation& animation)
{
    if (animation.play())
        throw NisPlayer::Ended{};
}

// ovl0 036e48 / 037087: at the start the colours fade in by themselves
// (036dec, a step a tick), waiting for the mark 0x61 if `wait`; at the
// next call they fade to black (036e25)
Animation::Call fadeInOut(NisPlayer& nis, const NisPlayer::Palette& colours, bool wait)
{
    return [&nis, colours, wait](Animation&, int number) {
        if (number == 0) {
            nis.startFade(0xFFFF, colours, 1);
            if (wait)
                nis.waitMark(0x61);
        } else {
            nis.startFade(0xFFFF, kBlack, 1);
        }
        return false;
    };
}

// The scene 1, after level 5 (ovl0 255a:0708 with 1)
void scene1(NisPlayer& nis)
{
    Canvas& screen = nis.screen();
    fillRect(screen, kTop, 0x30);
    draw(nis, screen, kTransSet, 0x166, -0x22, -0x7F, kOpaque);
    draw(nis, screen, kTransSet, 0x162, 0x69, 0, kOpaque);
    draw(nis, screen, kTransSet, 0x171, 0x2E, 0xB9, kSeeThrough);
    {
        Animation first(nis, 25001, kTransSet);
        first.setCall(fadeInOut(nis, nis.paletteOf(25001), true));
        animate(first);
    }
    clear(nis);
    fillRect(screen, kTop, 0x10);
    draw(nis, screen, kTransSet, 0x140, 0, 0x75, kSeeThrough);
    draw(nis, screen, kTransSet, 0x141, 0x3C, 0x49, kSeeThrough);
    draw(nis, screen, kTransSet, 0x142, 0x22, -0x29, kSeeThrough);
    {
        Animation second(nis, 25002, kTransSet);
        second.setCall(fadeInOut(nis, nis.paletteOf(25002), true));
        animate(second);
    }
    clear(nis);
    // The sets again: the scene's from the second row, the ruins' from the
    // fifth (ovl0 0355ae with 0xfffe and 0xfff0)
    nis.loadSet(kTransSet, 0xFFFE);
    nis.loadSet(kTileSet, 0xFFF0);
    draw(nis, screen, kTileSet, 0x44C, 0, 0, kOpaque);
    draw(nis, screen, kTileSet, 0x44D, 100, 10, kOpaque);
    draw(nis, screen, kTileSet, 0x44E, 100, 0, kOpaque);
    nis.fade(0xFFFF, nis.paletteOf(25011));
    Animation third(nis, 25003, kTransSet);
    animate(third);
}

// The scene 2, after level 9 (ovl0 255a:0708 with 2)
void scene2(NisPlayer& nis, const RoomPainter& room)
{
    Canvas& screen = nis.screen();
    // The ruins' set from the fourth row (ovl0 0355ae with 0xfff8)
    nis.loadSet(kTileSet, 0xFFF8);
    drawTiles(nis);
    draw(nis, screen, kTileSet, 0x2FB, 0x27, 0, kSeeThrough);
    draw(nis, screen, kTileSet, 0x2FC, 99, 0, kOpaque);
    draw(nis, screen, kTransSet, 0x13D, 0xA6, 0x4B, kSeeThrough);
    const NisPlayer::Palette third = nis.paletteOf(25003), fourth = nis.paletteOf(25004);
    {
        // ovl0 036e84
        Animation a(nis, 25004, kTransSet);
        a.setCall([&](Animation& animation, int number) {
            if (number == 0) {
                turnPictures(nis, animation);
                nis.playSound(25004);
            } else if (number == 1) {
                nis.setPalette(third);
            } else {
                nis.startFade(7, fourth, 1);
            }
            return false;
        });
        animate(a);
    }
    {
        // ovl0 036ecf: a new background drawn under the window
        Animation a(nis, 25005, kTransSet);
        a.setCall([&](Animation& animation, int number) {
            if (number == 0) {
                turnPictures(nis, animation);
                nis.blackPalette();
                fillRect(screen, kTop, 0);
                drawTiles(nis);
                fillRect(screen, {0x50, 0, 0xC0, 0x140}, 0xA2);
                draw(nis, screen, kTransSet, 0x14C, 0x23, 0, kSeeThrough);
                animation.keepScreen();
            } else if (number == 1) {
                nis.setPalette(fourth);
            } else {
                nis.blackPalette();
            }
            return false;
        });
        animate(a);
    }
    nis.blackPalette();
    drawTiles(nis);
    draw(nis, screen, kTileSet, 0x2FE, 0xB, 0, kSeeThrough);
    draw(nis, screen, kTileSet, 0x2FF, 0x65, 0, kOpaque);
    nis.setPalette(fourth);
    {
        // ovl0 036fbd
        Animation a(nis, 25006, kTransSet);
        a.setCall([&](Animation& animation, int number) {
            if (number == 0)
                turnPictures(nis, animation);
            else
                nis.playSound(25006);
            return false;
        });
        animate(a);
    }
    nis.fade(0xFFFF, kBlack);
    fillRect(screen, screen.clip, 0);
    draw(nis, screen, kTransSet, 0x15B, 0, 0, kSeeThrough);
    nis.fade(0xFFFF, nis.paletteOf(25005));
    {
        // ovl0 036fe0: each call turns them round
        Animation a(nis, 25007, kTransSet);
        a.setCall([&](Animation& animation, int) {
            turnPictures(nis, animation);
            return false;
        });
        animate(a);
    }
    nis.fade(0xFFFF, kBlack);
    fillRect(screen, screen.clip, 0);
    fillRect(screen, kTop, 0);
    nis.loadSet(kTransSet, 0xFFFE);
    const NisPlayer::Palette sixth = nis.paletteOf(25006), seventh = nis.paletteOf(25007);
    // 1289:0376: room 0x16 of level 10
    if (room)
        room(10, 0x16, screen);
    // ovl0 036ff2
    Animation last(nis, 25008, kTransSet);
    last.setCall([&](Animation&, int number) {
        if (number == 0) {
            nis.mirrorShape(kTransSet, 15);
            nis.setPalette(sixth);
        } else if (number == 1) {
            nis.startFade(7, seventh, 1);
        }
        return false;
    });
    animate(last);
}

// The scene 3, after level 13 (ovl0 255a:0708 with 3)
void scene3(NisPlayer& nis, const RoomPainter& room)
{
    Canvas& screen = nis.screen();
    fillRect(screen, kTop, 0x30);
    draw(nis, screen, kTransSet, 0x16A, 0x7E, 0, kOpaque);
    draw(nis, screen, kTransSet, 0x16B, 0xA0, 0, kSeeThrough);
    draw(nis, screen, kTransSet, 0x16C, 0xA8, 0, kSeeThrough);
    draw(nis, screen, kTransSet, 0x16D, 0x61, 0xB7, kSeeThrough);
    draw(nis, screen, kTransSet, 0x170, 0x4D, 0xB, kSeeThrough);
    draw(nis, screen, kTransSet, 0x171, 0x28, -0xC, kSeeThrough);
    draw(nis, screen, kTransSet, 0x175, 0xD, 0x1C, kSeeThrough);
    draw(nis, screen, kTransSet, 0x175, 0x1F, 0x9A, kSeeThrough);
    draw(nis, screen, kTransSet, 0x176, 0x32, 0x7E, kSeeThrough);
    draw(nis, screen, kTransSet, 0x160, 0, 0, kSeeThrough);
    const NisPlayer::Palette eighth = nis.paletteOf(25008);
    {
        // ovl0 037032: its song, the colours, and the mark 0x61
        Animation a(nis, 25009, kTransSet);
        a.setCall([&](Animation&, int) {
            nis.playSound(25009);
            nis.fade(0xFFFF, eighth);
            nis.waitMark(0x61);
            return false;
        });
        animate(a);
    }
    nis.fade(0xFFFF, kBlack);
    fillRect(screen, screen.clip, 0);
    fillRect(screen, kTop, 0x30);
    draw(nis, screen, kTransSet, 0x175, 0x21, 0x99, kOpaque);
    draw(nis, screen, kTransSet, 0x176, 0x33, 0x81, kOpaque);
    draw(nis, screen, kTransSet, 0x177, 0x27, -8, kOpaque);
    draw(nis, screen, kTransSet, 0x175, 10, 2, kOpaque);
    draw(nis, screen, kTransSet, 0x16A, 0x87, 0, kOpaque);
    draw(nis, screen, kTransSet, 0x16B, 0xA8, 0, kOpaque);
    draw(nis, screen, kTransSet, 0x16C, 0xB0, 0, kSeeThrough);
    {
        Animation a(nis, 25010, kTransSet);
        a.setCall(fadeInOut(nis, eighth, false));
        animate(a);
    }
    clear(nis);
    nis.loadSet(kTransSet, 0xFFFE);
    // 1289:0376: room 1 of level 14
    if (room)
        room(14, 1, screen);
    nis.fade(0xFFFF, nis.paletteOf(25009));
    const NisPlayer::Palette tenth = nis.paletteOf(25010);
    // ovl0 0370b0
    Animation last(nis, 25011, kTransSet);
    last.setCall([&](Animation&, int number) {
        if (number == 0)
            nis.mirrorShape(kTransSet, 15);
        else
            nis.startFade(7, tenth, 1);
        return false;
    });
    animate(last);
}

// The scene 10, after level 3 (ovl0 03a035)
void scene10(NisPlayer& nis)
{
    constexpr int kSet = 29000;
    Canvas& screen = nis.screen();
    Canvas picture;
    picture.clip = kPictureArea;
    auto paint = [&](int index, int top, int left, bool seeThrough) {
        draw(nis, picture, kSet, index, top, left, seeThrough);
    };
    auto blank = [&]() { fillRect(picture, kPictureArea, 0); };
    nis.playSound(29100);
    nis.blackPalette();
    draw(nis, screen, kFrameSet, 1, 0, 0, kOpaque);
    nis.caption(0, 0);
    draw(nis, screen, kSet, 2, 0x20, 0x28, kOpaque);
    NisPlayer::Palette colours = nis.paletteOf(29001);
    nis.fade(0xFFFF, colours);
    nis.wait(0xF0);
    nis.voice(0x10E, 29001);
    nis.dropCap(kFrameSet, 6, 0xA8, 0x60);
    nis.caption(1, kSet);
    nis.wait(0x3C);
    nis.caption(2, kSet);
    nis.waitVoice(29001);
    nis.wait(0x5A);
    nis.say(0x9D, 29002, 3, kSet);
    nis.wait(0x28);
    nis.say(0xBB, 29003, 4, kSet);
    nis.wait(0x14);
    nis.caption(0, 0);
    blank();
    paint(3, 0x20, 0x28, kOpaque);
    paint(4, 0x28, 0x33, kSeeThrough);
    const Rect fourth = nis.shapeRect(kSet, 4, 0x28, 0x33);
    nis.waitMark(0x61);
    nis.fadeThrough(picture, colours);
    nis.wait(0x18);
    nis.say(0xA8, 29004, 5, kSet);
    nis.wait(0x14);
    nis.say(0x89, 29005, 6, kSet);
    nis.wait(0x14);
    nis.say(0xDC, 29006, 7, kSet);
    nis.wait(0x3C);
    nis.waitMark(0x62);
    nis.voice(0, 30501);
    nis.waitVoice(30501);
    nis.caption(0, 0);
    blank();
    paint(3, 0x20, 0x28, kOpaque);
    paint(5, 0x21, 0x32, kSeeThrough);
    const Rect fifth = nis.shapeRect(kSet, 5, 0x21, 0x32);
    nis.playSound(29007);
    nis.dissolve(picture, unite(fifth, fourth), 0xF);
    nis.wait(0x1E);
    blank();
    paint(8, 0x20, 0x28, kOpaque);
    nis.cut(picture, colours);
    nis.wait(0x3C);
    blank();
    paint(3, 0x20, 0x28, kOpaque);
    paint(5, 0x21, 0x32, kSeeThrough);
    nis.cut(picture, colours);
    nis.say(0x42, 29008, 8, kSet);
    nis.wait(0x14);
    nis.playSound(30500);
    blank();
    paint(3, 0x20, 0x28, kOpaque);
    paint(6, 0x21, 0x32, kSeeThrough);
    nis.caption(0, 0);
    nis.show(picture);
    nis.wait(6);
    blank();
    paint(3, 0x20, 0x28, kOpaque);
    paint(7, 0x20, 0x28, kSeeThrough);
    nis.show(picture);
    nis.wait(6);
    // The flash: colours 16-255 white (2fef:19d0, 2129:79a3)
    NisPlayer::Palette white = nis.palette();
    std::fill(white.begin() + 0x30, white.end(), uint8_t(0x3F));
    nis.setPalette(white);
    nis.playSound(29101);
    nis.wait(6);
    blank();
    paint(9, 0x1F, 0x27, kOpaque);
    nis.cut(picture, colours);
    nis.wait(6);
    blank();
    paint(8, 0x20, 0x28, kOpaque);
    nis.show(picture);
    nis.wait(0x90);
    // (drawn on the work picture only: the next fade shows it)
    paint(10, 0x1F, 0x32, kSeeThrough);
    nis.wait(0x9C);
    nis.fade(0xFFFE, kBlack, 2);
    blank();
    paint(0xB, 0x20, 0x28, kOpaque);
    paint(0xD, 0x59, 0xBF, kSeeThrough);
    colours = nis.paletteOf(29002);
    nis.waitWhilePlaying(0);
    nis.playSound(29102);
    nis.fadeThrough(picture, colours, 2);
    nis.wait(0x3C);
    nis.say(0x11E, 29009, 9, kSet);
    nis.wait(0x14);
    nis.say(0x11E, 29010, 10, kSet);
    nis.wait(0x14);
    nis.say(200, 29011, 11, kSet);
    nis.wait(0x78);
    // ovl0 03a8d2: the picture 0xb under the objects
    for (const int script : {29001, 29002}) {
        Animation a(nis, script, kSet);
        a.setCall([&](Animation& animation, int) {
            draw(nis, animation.background(), kSet, 0xB, 0x20, 0x28, kOpaque);
            return false;
        });
        animate(a);
    }
    nis.fade(0xFFFF, kBlack, 2);
}

// The scene 11's beginning (ovl0 039c0b): the palace of FINAL.DAT (its
// set 25000 and animation 25002), the prince on it
void palace(NisPlayer& nis)
{
    Canvas& screen = nis.screen();
    nis.blackPalette();
    // ovl0 03681e
    draw(nis, screen, kTransSet, 0x158, -7, 0, kOpaque);
    draw(nis, screen, kTransSet, 0x159, 0x5D, 0, kOpaque);
    draw(nis, screen, kTransSet, 0x15C, 0x4F, 0x22, kSeeThrough);
    draw(nis, screen, kTransSet, 0x15C, 0x4F, 0xDF, kSeeThrough);
    // 2e99:08b2: the picture 0xf of the set 25001, in the first row
    nis.loadSet(25001, 1);
    draw(nis, screen, 25001, 0xF, 0x8B, 0xA6, kSeeThrough);
    const NisPlayer::Palette colours = nis.paletteOf(25000);
    // ovl0 036e84
    Animation a(nis, 25002, kTransSet);
    a.setCall([&](Animation& animation, int number) {
        if (number == 0) {
            turnPictures(nis, animation);
            nis.playSound(25004);
        } else if (number == 1) {
            nis.setPalette(colours);
        } else {
            nis.startFade(7, colours, 1);
        }
        return false;
    });
    animate(a);
    nis.wait(0x3C);
    nis.fade(0xFFFF, kBlack);
}

// The scene 5, in level 14 when the prince reaches the tower's edge (ovl0
// 03671a), with FINAL.DAT's files first: the palace (03681e), the prince
// looking left on the tower (set 25001's picture 0xf9 turned round), the
// sound 31030 and the colours; FINAL.DAT's SCR 25000, a wait, then its SCR
// 25001 (ovl0 0370e6: at 0 its pictures of the prince turned round and the
// picture 0x16b under the window; then the colours PALT 25000 + n, at 1
// the sound 31031)
void scene5(NisPlayer& nis)
{
    Canvas& screen = nis.screen();
    draw(nis, screen, kTransSet, 0x158, -7, 0, kOpaque);
    draw(nis, screen, kTransSet, 0x159, 0x5D, 0, kOpaque);
    draw(nis, screen, kTransSet, 0x15C, 0x4F, 0x22, kSeeThrough);
    draw(nis, screen, kTransSet, 0x15C, 0x4F, 0xDF, kSeeThrough);
    // 2e99:08b2 (DS:13c0, 13c2)
    nis.loadSet(25001, 2);
    nis.mirrorShape(25001, 0xF9);
    draw(nis, screen, 25001, 0xF9, 0x89, 0x5A, kSeeThrough);
    nis.mirrorShape(25001, 0xF9);
    nis.playSound(31030);
    nis.fade(0xFFFF, nis.paletteOf(25000));
    {
        Animation first(nis, 25000, kTransSet);
        animate(first);
    }
    nis.wait(0x5A);
    nis.loadSet(kTransSet, 0xFFFE);
    Animation second(nis, 25001, kTransSet);
    second.setCall([&](Animation& animation, int number) {
        if (number == 0) {
            // ovl0 035991, 037154
            for (const int index : animation.pictures())
                if (index >= 0xF9 && index < 0x107)
                    nis.mirrorShape(kTransSet, index);
            nis.loadSet(kTransSet, 0xFFFF);
            draw(nis, animation.background(), kTransSet, 0x16B, -3, -6, kOpaque);
        } else {
            if (number == 1)
                nis.playSound(31031);
            nis.setPalette(nis.paletteOf(25000 + number));
        }
        return false;
    });
    animate(second);
}

// The scene 11, the end (ovl0 039751): the Prince and the Princess
void theEnd(NisPlayer& nis)
{
    constexpr Rect kTopStrip{0, 0, 8, 320};   // (DS:13c4: over the frame's top)
    constexpr int kSet = 30000;
    Canvas& screen = nis.screen();
    Canvas picture;
    picture.clip = kPictureArea;
    nis.blackPalette();
    draw(nis, screen, kFrameSet, 1, 0, 0, kOpaque);
    draw(nis, screen, kSet, 2, 0x20, 0x28, kOpaque);
    draw(nis, screen, kSet, 5, 0x5A, 0x34, kSeeThrough);
    nis.caption(0, 0);
    const NisPlayer::Palette first = nis.paletteOf(30001);
    nis.playSound(30010);
    nis.fade(0xFFFF, first, 2);
    nis.wait(0x30);
    copyRect(screen, picture, kPictureArea);
    draw(nis, picture, kSet, 3, 0x2D, 0xA0, kSeeThrough);
    nis.waitMark(0x61);
    // ovl0 039cec: what the animations' marks do
    const NisPlayer::Palette second = nis.paletteOf(30002), third = nis.paletteOf(30003),
                             fourth = nis.paletteOf(30004), fifth = nis.paletteOf(30005);
    Canvas under;
    auto line = [&](int n) {
        // ovl0 039f56: its voice and its caption over the picture
        nis.playSound(kSet + n);
        nis.captionOver(n, kSet, under);
    };
    auto call = [&](Animation& animation, int number) {
        switch (number) {
        case 0:
            nis.waitMark(0x65);
            nis.startFade(0xFFFF, second, 1);
            line(4);
            break;
        case 1: nis.startFade(7, third, 1); break;
        case 2: nis.startFade(0xFFF8, fourth, 2); break;
        case 3:
            // (the frame's strip at the top, DS:13c4, black on the screen)
            draw(nis, animation.background(), kSet, 10, 8, 0, kOpaque);
            fillRect(screen, kTopStrip, 0);
            draw(nis, screen, kSet, 10, 8, 0, kSeeThrough);
            nis.playSound(30020);
            nis.startFade(0xFFFF, fifth, 1);
            break;
        case 4: nis.startFade(0xFFFF, kBlack, 1); break;
        case 5: case 6: case 7: case 8: line(number); break;
        case 0x62: draw(nis, animation.background(), kSet, 2, 0x20, 0x28, kOpaque); break;
        case 99:
            draw(nis, screen, kSet, 0x2C, 0x40, 0xA1, kSeeThrough);
            nis.wait(6);
            break;
        default: break;
        }
        return false;
    };
    {
        Animation a(nis, 30002, kSet);
        a.setCall(call);
        animate(a);
    }
    nis.wait(0x28);
    nis.waitMark(0x62);
    nis.dropCap(kFrameSet, 7, 0x9F, 0x4D);
    nis.voice(0xB5, 30001);
    nis.caption(1, kSet);
    copyRect(screen, picture, kPictureArea);
    draw(nis, picture, kSet, 7, 0x20, 0x28, kOpaque);
    draw(nis, screen, kSet, 0x2C, 0x40, 0xA1, kSeeThrough);
    nis.wait(6);
    nis.wait(0x3C);
    const NisPlayer::Palette now = nis.palette();   // (a copy: the fade changes it)
    nis.fadeThrough(picture, now);
    nis.waitVoice(30001);
    nis.wait(0x28);
    nis.waitMark(99);
    nis.voice(0x116, 30002);
    nis.caption(2, kSet);
    nis.wait(0x5A);
    nis.caption(3, kSet);
    nis.waitVoice(30002);
    nis.wait(0x5A);
    nis.waitMark(100);
    nis.fade(0xFFFF, kBlack, 3);
    // The last picture over the whole screen (the strip at the top in the
    // colour 0x30); the captions over it
    fillRect(screen, kTopStrip, 0x30);
    draw(nis, screen, kSet, 8, 6, 0, kOpaque);
    under = screen;
    Animation last(nis, 30001, kSet);
    last.setCall(call);
    animate(last);
}

// 1289:0442: the prince (KID.DAT's picture 0x50, in the colours of row 1;
// turned round looking right) and the sword on its stand (PRINCE.DAT's set
// 1000, picture 0xb, row 15)
void drawVisionPrince(NisPlayer& nis, Canvas& on, const VisionPrince& prince)
{
    constexpr int kKidSet = 25001, kThingSet = 1000;
    nis.loadSet(kKidSet, 0x0002);
    nis.loadSet(kThingSet, 0x8000);
    int left = prince.x - 0x89;
    if (prince.facingRight) {
        nis.mirrorShape(kKidSet, 0x50);
        left = prince.x - 0x9C;
    }
    draw(nis, on, kKidSet, 0x50, prince.y - 10, left, kSeeThrough);
    if (prince.facingRight)
        nis.mirrorShape(kKidSet, 0x50);
    draw(nis, on, kThingSet, 0xB, 0xB5, 0xAA, kSeeThrough);
}

// 1790:2b1c(0, 0x10, 0xf0, 1000): the sword's colours
void putSwordColours(NisPlayer& nis, NisPlayer::Palette& palette)
{
    const std::vector<uint8_t> colours = nis.resource("PALS", 1000);
    for (size_t i = 0; i < 0x30 && i < colours.size(); ++i)
        palette[0xF0 * 3 + i] = colours[i];
}

// Colours `count` from `first` taken from the start of the palette `id` at
// once (2129:79a3)
void putColours(NisPlayer& nis, int id, int count, int first)
{
    const std::vector<uint8_t> colours = nis.resource("PALT", id);
    NisPlayer::Palette palette = nis.palette();
    for (size_t i = 0; i < size_t(count) * 3 && i < colours.size() && first * 3 + i < palette.size(); ++i)
        palette[size_t(first) * 3 + i] = colours[i];
    nis.setPalette(palette);
}

void vision(NisPlayer& nis, const VisionPrince& prince)
{
    constexpr int kTexts = 31000;
    constexpr int kVisionSet = 0x1071;   // the set patched to begin at 0x1072
    constexpr Rect kSword = {0x7E, 0x8C, 0xAF, 0xB4};   // DS:13b8
    Canvas& screen = nis.screen();
    // The room again on another picture (local_a), with the prince
    Canvas off = screen;
    off.clip = kTop;
    nis.loadSet(kTileSet, 0xFFF0);
    draw(nis, off, kTileSet, 0x2C4, 0, 0, kOpaque);
    draw(nis, off, kTileSet, 0x2C5, 100, 0, kOpaque);
    drawVisionPrince(nis, off, prince);
    putColours(nis, 0x1070, 0xE0, 0);
    nis.playSound(31020);
    nis.dissolve(off, kTop, 0xF0);
    putColours(nis, 0x1072, 0x10, 0x20);
    nis.loadSet(kVisionSet, 0x0004);
    nis.waitMark(0x61);
    {
        // ovl0 036d7f: the sword's place uncovered, then the mark 0x62
        Animation a(nis, 0x1072, kVisionSet);
        a.setCall([&](Animation& animation, int) {
            nis.dissolve(animation.picture(), kSword, 0xB4);
            nis.waitMark(0x62);
            return false;
        });
        animate(a);
    }
    // The voice's words at the top, over what the screen shows now
    const Canvas under = screen;
    nis.captionsAtTop(&under);
    nis.say(0x137, 31001, 1, kTexts);
    nis.say(0x116, 31002, 2, kTexts);
    nis.say(0x79, 31003, 3, kTexts);
    nis.say(0x146, 31004, 4, kTexts);
    nis.caption(0, 0);
    nis.wait(0x3C);
    nis.say(0xDE, 31005, 5, kTexts);
    nis.wait(0x3C);
    nis.say(0xE0, 31006, 6, kTexts);
    nis.wait(0x3C);
    nis.caption(0, 0);
    nis.captionsAtTop(nullptr);
    nis.waitWhilePlaying(31020);
    // The sword's place as before, then the room with the prince again
    draw(nis, off, kTileSet, 0x2C5, 100, 0, kOpaque);
    nis.dissolve(off, kSword, 0xB4);
    draw(nis, off, kTileSet, 700, 0, 0x1B, kOpaque);
    draw(nis, off, kTileSet, 0x2BD, 100, 0x1C, kOpaque);
    draw(nis, off, kTileSet, 0x2BE, 0, 0, kSeeThrough);
    draw(nis, off, kTileSet, 0x2BF, 0x5A, 0x121, kSeeThrough);
    draw(nis, off, kTileSet, 0x2C0, 0xB5, 0x38, kSeeThrough);
    draw(nis, off, kTileSet, 0x2C1, 0xB9, 0x38, kSeeThrough);
    draw(nis, off, kTileSet, 0x2C3, 0x5A, 0x112, kSeeThrough);
    drawVisionPrince(nis, off, prince);
    NisPlayer::Palette target = nis.paletteOf(0x1071);
    putSwordColours(nis, target);
    nis.fade(0xFFFF, target, 1);
    copyRect(off, screen, kTop);
    target = nis.paletteOf(0x1073);
    putSwordColours(nis, target);
    nis.fade(0xFFFF, target, 1);
    nis.wait(0x3C);
}

// The scenes 20-28: the Princess (ovl0 255a:04f9 with 1-9)
void princess(NisPlayer& nis, int n)
{
    constexpr int kSet = 26000;
    Canvas& screen = nis.screen();
    nis.blackPalette();
    draw(nis, screen, kFrameSet, 1, 0, 0, kOpaque);
    if (n == 1)
        nis.caption(0, 0);
    draw(nis, screen, kSet, 2, 0x20, 0x28, kOpaque);
    const NisPlayer::Palette colours = nis.paletteOf(26001 + std::min(2, (n - 1) / 3));
    {
        // ovl0 035a12: its song and colours; the first one speaks
        Animation a(nis, kSet + n, kSet);
        a.setCall([&](Animation&, int) {
            nis.setMark(0);
            nis.playSound(26010 + n);
            nis.fade(0xFFFF, colours);
            if (n == 1) {
                nis.say(0x45, 26001, 1, kSet);
                nis.voice(0x78, 26002);
            } else if (n == 9) {
                nis.waitMark(0x61);
            }
            return false;
        });
        animate(a);
    }
    if (n == 1) {
        nis.waitVoice(26002);
        nis.say(0x6E, 26004, 2, kSet);
        nis.wait(0x3C);
        nis.voice(0x79, 10500);
        nis.caption(3, kSet);
        nis.waitVoice(10500);
    } else if (n == 9) {
        nis.waitMark(0x62);
        draw(nis, screen, kSet, 0xF, 0x38, 0x45, kSeeThrough);
        nis.waitMark(99);
        nis.fade(0xFFFF, nis.paletteOf(26004), 2);
    }
    nis.waitWhilePlaying(0);
}

} // namespace

void playVision(NisPlayer& nis, const VisionPrince& prince)
{
    try {
        nis.forgetShapes();
        vision(nis, prince);
    } catch (const NisPlayer::Ended&) {
        nis.captionsAtTop(nullptr);
        nis.forgetShapes();
        nis.stopSound(0);
        throw;
    }
    nis.forgetShapes();
}

bool playLevelScene(NisPlayer& nis, int number, const RoomPainter& room)
{
    if (number != 1 && number != 2 && number != 3 && number != 5 && number != 10 && number != 11 &&
        (number < 20 || number > 28))
        return false;
    bool ended = false;
    try {
        if (number <= 3 || number == 5)
            clear(nis);   // (255a:0708: black, the screen cleared)
        nis.forgetShapes();
        switch (number) {
        case 1: scene1(nis); break;
        case 2: scene2(nis, room); break;
        case 3: scene3(nis, room); break;
        case 5: scene5(nis); break;
        case 10: scene10(nis); break;
        case 11:
            // (the palace from FINAL.DAT; then NIS.DAT opened, 2f74:01d4
            // with DS:136a, comes first)
            palace(nis);
            nis.forgetShapes();
            nis.setExtraFirst(false);
            theEnd(nis);
            break;
        default: princess(nis, number - 19); break;
        }
    } catch (const NisPlayer::Ended&) {
        ended = true;
    }
    // 2e0e:064a: the colours to black, which no key stops, the screen
    // cleared; a key also stops the sounds (2129:3320). The pictures turned
    // round are read again
    nis.keysOff();
    nis.fade(0xFFFF, kBlack);
    nis.screen().pixels.fill(0);
    nis.keysOn();
    nis.forgetShapes();
    if (ended) {
        nis.stopSound(0);
        throw NisPlayer::Ended{};
    }
    return true;
}

} // namespace pop2dos
