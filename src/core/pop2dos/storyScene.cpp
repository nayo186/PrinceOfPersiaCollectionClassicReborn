// The game's scenes 7 and 8 (see storyScene.h), step by step as ovl0 037b3c
// and 0383c7 do them, with their music (SND 25010 to 25015) and its marks,
// the voices (SND 27001-27026) and the sounds (30503, 10049).

#include "core/pop2dos/storyScene.h"

#include <algorithm>
#include <array>

namespace pop2dos {

namespace {
// The frame's set and the scene's (ovl0 0355ae)
constexpr int kFrameSet = 25000;
constexpr int kStorySet = 27000;
// The texts of the bar
constexpr int kTexts = 27000;
// The picture area inside the frame (DS:13b0) and its first colour
constexpr Rect kPictureArea = {32, 40, 152, 280};
constexpr uint8_t kAreaColour = 0xD4;
// The dissolves: 45 ticks, one of 60
constexpr int kDissolve = 0x2D;
constexpr int kSlowDissolve = 0x3C;
// The pictures' places
constexpr int kPresentsTop = 0x3E, kPresentsLeft = 0x62;
constexpr int kGameByTop = 0x44, kGameByLeft = 0x4B;
// The songs of the story (SND 25010-25015) and its sounds (the doors'
// creak, Jaffar's spell)
constexpr int kFirstSong = 25010, kSecondSong = 25011, kDoorsSong = 25012, kThroneSong = 25013,
              kGuardsSong = 25014, kJaffarSong = 25015;
constexpr int kCreak = 30503, kSpell = 10049;

// The frame, an empty bar, the picture area in its colour: what the scene
// draws before its first fade (ovl0 037b3c up to 2129:4cb0)
void drawFrame(NisPlayer& nis)
{
    drawShape(nis.screen(), nis.shape(kFrameSet, 1), 0, 0, false);
    fillRect(nis.screen(), kPictureArea, kAreaColour);
    nis.caption(0, 0);
}

// The scene's own picture of the area (local_38: a port of DS:13b0)
Canvas pictureArea()
{
    Canvas picture;
    picture.clip = kPictureArea;
    return picture;
}

void story(NisPlayer& nis)
{
    Canvas picture = pictureArea();
    nis.setMark(0);
    nis.playSound(kFirstSong);
    // Black, the frame, then its colours
    nis.blackPalette();
    drawFrame(nis);
    const NisPlayer::Palette first = nis.paletteOf(27001);
    nis.fade(0xFFFF, first);

    // "Broderbund Software presents" uncovered, and covered again
    fillRect(picture, kPictureArea, kAreaColour);
    drawShape(picture, nis.shape(kStorySet, 4), kPresentsTop, kPresentsLeft, true);
    const Rect presents = nis.shapeRect(kStorySet, 4, kPresentsTop, kPresentsLeft);
    nis.waitMark(0x61);
    nis.dissolve(picture, presents, kDissolve);
    nis.wait(0x78);
    fillRect(picture, kPictureArea, kAreaColour);
    nis.dissolve(picture, presents, kDissolve);
    nis.wait(0x30);
    // "a game by Jordan Mechner", the same
    drawShape(picture, nis.shape(kStorySet, 5), kGameByTop, kGameByLeft, true);
    const Rect gameBy = nis.shapeRect(kStorySet, 5, kGameByTop, kGameByLeft);
    nis.waitMark(0x62);
    nis.dissolve(picture, gameBy, kDissolve);
    nis.wait(0x78);
    fillRect(picture, kPictureArea, kAreaColour);
    nis.dissolve(picture, gameBy, kDissolve);
    nis.wait(0x30);

    // The city by the sea: its colours fade in over it
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 6), 0x20, 0x28, false);
    nis.fade(0xFFFE, NisPlayer::Palette{});
    copyRect(picture, nis.screen(), kPictureArea);
    nis.waitMark(0x63);
    nis.fade(0xFFFF, first);
    // "In ancient Persia...", with the big I
    nis.voice(0x101, 27001);
    nis.dropCap(kFrameSet, 4, 0xA7, 0x58);
    nis.caption(1, kTexts);
    nis.wait(0x5A);
    nis.caption(2, kTexts);
    nis.waitVoice(27001);
    nis.setTimer(0x2D);
    nis.waitTimer();
    nis.say(0xB8, 27002, 3, kTexts);

    // The Sultan leaves
    nis.setTimer(0x55);
    nis.waitTimer();
    nis.voice(0xFE, 27003);
    nis.setTimer(0xAA);
    nis.caption(4, kTexts);
    const NisPlayer::Palette second = nis.paletteOf(27002);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 7), 0x1F, 0x27, false);
    nis.waitTimer();
    nis.caption(5, kTexts);
    nis.fade(0xFFFE, NisPlayer::Palette{});
    copyRect(picture, nis.screen(), kPictureArea);
    nis.waitMark(0x64);
    nis.caption(0, 0);
    nis.fade(0xFFFF, second);

    // The Princess and the young traveller
    nis.waitMark(0x65);
    nis.say(0xDF, 27004, 6, kTexts);
    nis.wait(0x14);
    nis.say(0x87, 27005, 7, kTexts);
    nis.waitMark(0x66);
    nis.voice(0xC5, 27006);
    nis.caption(8, kTexts);
    nis.wait(0x96);
    drawShape(picture, nis.shape(kStorySet, 8), 0x1F, 0x28, true);
    nis.dissolve(picture, nis.shapeRect(kStorySet, 8, 0x1F, 0x28), kDissolve);
    nis.waitVoice(27006);
    nis.wait(0x1E);
    nis.say(0x83, 27007, 9, kTexts);
    nis.wait(0x14);
    nis.caption(0, 0);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 10), 0x1E, 0x27, false);
    nis.dissolve(picture, kPictureArea, kSlowDissolve);
    nis.wait(0x12);
    nis.say(0xFA, 27008, 10, kTexts);
    nis.wait(0x14);
    nis.voice(0xEC, 27009);
    nis.caption(11, kTexts);
    drawShape(picture, nis.shape(kStorySet, 9), 0x1E, 0x27, true);
    nis.dissolve(picture, kPictureArea, kDissolve);
    nis.waitVoice(27009);

    // Jaffar
    const NisPlayer::Palette third = nis.paletteOf(27003);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 12), 0x20, 0x28, false);
    nis.waitWhilePlaying(kFirstSong);
    nis.caption(0, 0);
    nis.fadeThrough(picture, third);
    nis.setMark(0);
    nis.playSound(kSecondSong);
    nis.say(0x7C, 27010, 12, kTexts);
    nis.wait(0x14);
    nis.say(0x75, 27011, 13, kTexts);
    nis.wait(0x14);
    nis.say(0xB0, 27012, 14, kTexts);

    // The Sultan's return
    nis.caption(0, 0);
    const NisPlayer::Palette fourth = nis.paletteOf(27004);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 11), 0x20, 0x28, false);
    nis.waitMark(0x61);
    nis.fadeThrough(picture, fourth);
    nis.waitMark(0x62);
    nis.say(0xD0, 27013, 15, kTexts);
    nis.wait(0x14);
    nis.waitMark(0x63);
    nis.say(0x91, 27014, 16, kTexts);
    nis.wait(0x5A);
}

void throneRoom(NisPlayer& nis)
{
    Canvas picture = pictureArea();
    const NisPlayer::Palette fifth = nis.paletteOf(27005);
    const NisPlayer::Palette sixth = nis.paletteOf(27006);
    // Black, the frame; its colours (the first 16) fade in slowly
    nis.blackPalette();
    drawShape(nis.screen(), nis.shape(kFrameSet, 1), 0, 0, false);
    nis.caption(0, 0);
    nis.waitMark(0x6A);
    nis.fade(0x0001, fifth, 2);
    // The doors of the throne room, and the Prince before them
    drawShape(picture, nis.shape(kStorySet, 0x0D), 0x1F, 9, false);
    drawShape(picture, nis.shape(kStorySet, 0x0E), 0x20, 0xA0, true);
    drawShape(picture, nis.shape(kStorySet, 0x0F), 0x37, 0xC1, true);
    const Rect prince = nis.shapeRect(kStorySet, 0x0F, 0x37, 0xC1);
    nis.show(picture);
    nis.waitWhilePlaying(kSecondSong);
    nis.setMark(0);
    nis.playSound(kDoorsSong);
    nis.fade(0xFFFF, fifth);
    // "One morning...", with the big O
    nis.dropCap(kFrameSet, 3, 0xA7, 99);
    nis.waitMark(0x61);
    nis.voice(0xE7, 27015);
    nis.caption(17, kTexts);
    nis.wait(0x3C);
    nis.caption(18, kTexts);
    // The shadow: the Prince changes, slowly
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x0D), 0x1F, 9, false);
    drawShape(picture, nis.shape(kStorySet, 0x0E), 0x20, 0xA0, false);
    drawShape(picture, nis.shape(kStorySet, 0x10), 0x37, 0xC0, true);
    const Rect changed = nis.shapeRect(kStorySet, 0x10, 0x37, 0xC0);
    nis.waitVoice(27015);
    nis.waitMark(0x62);
    nis.voice(0xA4, 27016);
    nis.caption(19, kTexts);
    nis.dissolve(picture, unite(changed, prince), 300);
    nis.waitWhilePlaying(0);
    // The doors open: 16 steps, the first ones slower, as they creak
    nis.caption(0, 0);
    nis.playSound(kCreak);
    for (int step = 1; step < 0x11; ++step) {
        nis.setTimer(std::max(0, 0x0E - step));
        drawShape(picture, nis.shape(kStorySet, 0x11), 0x20, 0x27, false);
        drawShape(picture, nis.shape(kStorySet, 0x0D), 0x1F, 9 - step * 8, false);
        drawShape(picture, nis.shape(kStorySet, 0x0E), 0x20, (step + 0x14) * 8, false);
        drawShape(picture, nis.shape(kStorySet, 0x10), 0x37, 0xC0, true);
        nis.show(picture);
        nis.waitTimer();
    }
    nis.waitWhilePlaying(kCreak);
    // The throne room
    nis.setMark(0);
    nis.playSound(kThroneSong);
    nis.voice(0xF0, 27017);
    nis.caption(20, kTexts);
    for (const int index : {0x12, 0x13}) {
        if (index == 0x13)
            nis.caption(21, kTexts);
        fillRect(picture, kPictureArea, 0);
        drawShape(picture, nis.shape(kStorySet, index), 0x20, index == 0x12 ? 0x28 : 0x27, false);
        nis.dissolve(picture, kPictureArea, kSlowDissolve);
        nis.wait(0x2A);
    }
    nis.waitVoice(27017);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x14), 0x20, 0x28, false);
    nis.dissolve(picture, kPictureArea, kSlowDissolve);
    nis.wait(0x2A);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x15), 0x1F, 0x28, false);
    drawShape(picture, nis.shape(kStorySet, 0x18), 0x2C, 0x7E, true);
    drawShape(picture, nis.shape(kStorySet, 0x17), 0x4F, 0x41, true);
    drawShape(picture, nis.shape(kStorySet, 0x19), 0x32, 0xA7, true);
    nis.dissolve(picture, kPictureArea, kSlowDissolve);
    nis.caption(0, 0);
    nis.wait(0x2A);
    nis.say(0xB6, 27018, 22, kTexts);
    nis.wait(0x14);
    // "Princess, why do you look at me so strangely?"
    nis.caption(0, 0);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x21), 0x20, 0x27, false);
    drawShape(picture, nis.shape(kStorySet, 0x22), 0x20, 0x28, true);
    nis.waitMark(0x61);
    nis.cut(picture, sixth);
    nis.wait(0x30);
    nis.waitMark(0x62);
    nis.say(0x112, 27019, 23, kTexts);
    nis.wait(0x14);
    // The Sultan turns to him
    nis.caption(0, 0);
    const struct {
        int index, top, left, wait;
    } turns[] = {{0x1A, 0x33, 0x71, -1}, {0x1B, 0x32, 0x71, 0}, {0x1C, 0x32, 0x73, 6},
                 {0x1D, 0x30, 0x71, 6},  {0x1E, 0x30, 0x70, 6}, {0x1F, 0x2E, 0x70, 6},
                 {0x20, 0x2F, 0x59, 0x12}};
    for (const auto& turn : turns) {
        drawShape(picture, nis.shape(kStorySet, 0x15), 0x1F, 0x28, false);
        drawShape(picture, nis.shape(kStorySet, turn.index), turn.top, turn.left, true);
        drawShape(picture, nis.shape(kStorySet, 0x16), 0x4E, 0x3A, true);
        drawShape(picture, nis.shape(kStorySet, 0x19), 0x32, 0xA7, true);
        if (turn.wait < 0) {
            nis.waitMark(0x64);
            nis.cut(picture, fifth);
            continue;
        }
        nis.show(picture);
        if (turn.wait > 0)
            nis.wait(turn.wait);
    }
    nis.say(0x81, 27020, 24, kTexts);
    nis.wait(0x14);
    // "Guards! Seize him!"
    nis.caption(0, 0);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x23), 0x20, 0x28, false);
    nis.cut(picture, sixth);
    nis.setMark(0);
    nis.playSound(kGuardsSong);
    nis.say(0xAE, 27021, 25, kTexts);
    nis.caption(0, 0);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x21), 0x20, 0x27, false);
    drawShape(picture, nis.shape(kStorySet, 0x24), 0x27, 0x48, true);
    nis.cut(picture, sixth);
    nis.setTimer(0x0C);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x21), 0x20, 0x27, false);
    drawShape(picture, nis.shape(kStorySet, 0x25), 0x26, 0x2E, true);
    nis.waitTimer();
    nis.voice(0x3C, 27022);
    nis.caption(26, kTexts);
    nis.show(picture);
    nis.waitVoice(27022);
    nis.wait(0x1E);
    nis.caption(0, 0);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x26), 0x20, 0x29, false);
    nis.cut(picture, sixth);
    nis.wait(0x12);
    nis.say(0x62, 27023, 27, kTexts);
    nis.wait(0x14);
    nis.voice(0xEC, 27024);
    nis.caption(28, kTexts);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x21), 0x20, 0x27, false);
    drawShape(picture, nis.shape(kStorySet, 0x27), 0x20, 0x28, true);
    nis.cut(picture, sixth);
    nis.waitVoice(27024);
    // Jaffar and the Princess
    nis.caption(0, 0);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x2B), 0x20, 0x28, false);
    drawShape(picture, nis.shape(kStorySet, 0x28), 0x1F, 0x80, true);
    Rect before = nis.shapeRect(kStorySet, 0x28, 0x1F, 0x80);
    nis.cut(picture, sixth);
    nis.wait(0x12);
    nis.say(0x61, 27025, 29, kTexts);
    nis.wait(0x12);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x2B), 0x20, 0x28, false);
    drawShape(picture, nis.shape(kStorySet, 0x29), 0x1C, 0x7D, true);
    const Rect middle = nis.shapeRect(kStorySet, 0x29, 0x1C, 0x7D);
    nis.setMark(0);
    nis.playSound(kJaffarSong);
    nis.voice(0x5D, 27026);
    nis.caption(30, kTexts);
    nis.dissolve(picture, unite(middle, before), 0x4B);
    nis.waitVoice(27026);
    nis.wait(0x1E);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x2B), 0x20, 0x28, false);
    drawShape(picture, nis.shape(kStorySet, 0x2A), 0x20, 0x7D, true);
    before = nis.shapeRect(kStorySet, 0x2A, 0x20, 0x7D);
    nis.dissolve(picture, unite(middle, before), 0x4B);
    nis.wait(0x1E);
    // The window: Jaffar's spell
    nis.caption(0, 0);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kStorySet, 0x2D), 0x20, 0x28, false);
    nis.cut(picture, nis.paletteOf(27007));
    nis.wait(0x30);
    drawShape(picture, nis.shape(kStorySet, 0x2C), 0x26, 0x52, true);
    nis.stopSound(0);
    nis.playSound(kSpell);
    nis.dissolve(picture, nis.shapeRect(kStorySet, 0x2C, 0x26, 0x52), 0x5A);
    nis.wait(0x1E);
    nis.fade(0xFFFF, NisPlayer::Palette{}, 2);
}

// The scene 9 (ovl0 0371af), the ship: its set and texts (SHPL/STRL 28000), its
// palettes (28001-28006), voices (28001-28003, 28005), songs and sounds
constexpr int kShipSet = 28000;
constexpr int kShipTexts = 28000;
constexpr int kShipSong = 28100, kStormSong = 28101;
constexpr int kThunder = 30500, kCry = 10500, kWaves = 10262;

// 2129:79a3(1, white, 0xf0, 0x10): the lightning's flash, the colours
// 16-255 (all but the frame's) white
void flash(NisPlayer& nis)
{
    NisPlayer::Palette white = nis.palette();
    std::fill(white.begin() + 0x30, white.end(), uint8_t(0x3F));
    nis.setPalette(white);
}

void ship(NisPlayer& nis)
{
    Canvas picture = pictureArea();
    const NisPlayer::Palette black{};
    nis.playSound(kShipSong);
    nis.blackPalette();
    drawShape(nis.screen(), nis.shape(kFrameSet, 1), 0, 0, false);
    drawShape(nis.screen(), nis.shape(kShipSet, 2), 0x20, 0x28, false);
    nis.caption(0, 0);
    NisPlayer::Palette palette = nis.paletteOf(28001);
    nis.waitMark(0x61);
    nis.fade(0xFFFF, palette, 2);
    nis.waitMark(0x62);
    nis.dropCap(kFrameSet, 5, 0x9F, 0x58);
    nis.say(0xBA, 28001, 1, kShipTexts);
    nis.wait(0x14);
    // The stowaway in the hold; the Princess calls him in his dream
    palette = nis.paletteOf(28002);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kShipSet, 3), 0x1F, 0x26, false);
    drawShape(picture, nis.shape(kShipSet, 4), 0x66, 0x25, true);
    nis.waitMark(99);
    nis.caption(0, 0);
    nis.fadeThrough(picture, palette);
    nis.wait(0x12);
    nis.waitMark(100);
    nis.say(0x83, 28002, 2, kShipTexts);
    nis.wait(0x14);
    nis.waitMark(0x65);
    nis.say(200, 28003, 3, kShipTexts);
    nis.wait(0x14);
    nis.caption(0, 0);
    nis.wait(0x48);
    nis.waitMark(0x66);
    nis.voice(0xEE, 28005);
    nis.fade(0xFFFE, black, 5);
    nis.waitVoice(28005);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kShipSet, 5), 0x20, 0x28, false);
    nis.waitMark(0x67);
    nis.fadeThrough(picture, palette, 3);
    nis.waitMark(0x68);
    nis.voice(0x79, kCry);
    nis.caption(4, kShipTexts);
    nis.waitVoice(kCry);
    nis.waitMark(0x69);
    // Jaffar's storm: thunder
    nis.playSound(kThunder);
    nis.caption(0, 0);
    drawShape(picture, nis.shape(kShipSet, 6), 0x20, 0x29, true);
    nis.show(picture);
    nis.wait(6);
    nis.setPalette(nis.paletteOf(28004));
    nis.wait(0x0C);
    flash(nis);
    nis.wait(0x0C);
    palette = nis.paletteOf(28005);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kShipSet, 7), 0x20, 0x28, false);
    nis.playSound(kStormSong);
    nis.cut(picture, palette);
    nis.wait(0x12);
    palette = nis.paletteOf(28002);
    nis.setPalette(palette);
    nis.wait(6);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kShipSet, 3), 0x20, 0x27, false);
    drawShape(picture, nis.shape(kShipSet, 8), 0x56, 0x26, true);
    nis.show(picture);
    nis.wait(0x72);
    // The storm (pictures 9-0xd)
    palette = nis.paletteOf(28006);
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kShipSet, 9), 0x1B, 0x26, false);
    nis.waitMark(0x62);
    nis.cut(picture, palette);
    drawShape(picture, nis.shape(kShipSet, 10), 0x21, 0x28, true);
    nis.show(picture);
    nis.wait(6);
    nis.playSound(kThunder);
    for (const auto& step : {std::pair<int, int>{0x0B, 0x28}, std::pair<int, int>{0x0C, 0x27}}) {
        fillRect(picture, kPictureArea, 0);
        drawShape(picture, nis.shape(kShipSet, 9), 0x1B, 0x26, false);
        drawShape(picture, nis.shape(kShipSet, step.first), 0x20, step.second, true);
        nis.show(picture);
        nis.wait(6);
    }
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kShipSet, 0x0D), 0x1F, 0x27, false);
    nis.show(picture);
    nis.wait(6);
    flash(nis);
    nis.wait(0x0C);
    // The ship in the storm, then black
    fillRect(picture, kPictureArea, 0);
    drawShape(picture, nis.shape(kShipSet, 0x11), 0x1F, 0x28, false);
    NisPlayer::Palette dark = nis.palette();
    std::fill(dark.begin() + 0x30, dark.end(), uint8_t(0));
    nis.setPalette(dark);
    nis.fadeThrough(picture, palette);
    nis.wait(0x12);
    nis.waitMark(99);
    nis.playSound(kWaves);
    drawShape(picture, nis.shape(kShipSet, 0x0E), 0x2D, 0x43, true);
    nis.show(picture);
    nis.wait(6);
    for (const auto& step : {std::array<int, 4>{0x0F, 0x2C, 0x4E, 6}, std::array<int, 4>{0x10, 0x2E, 0x4D, 0x0C}}) {
        fillRect(picture, kPictureArea, 0);
        drawShape(picture, nis.shape(kShipSet, 0x11), 0x1F, 0x28, false);
        drawShape(picture, nis.shape(kShipSet, step[0]), step[1], step[2], true);
        nis.show(picture);
        nis.wait(step[3]);
    }
    nis.waitMark(100);
    nis.fade(0xFFFF, black, 4);
}

// A scene, then (2e0e:064a) the colours to black, which no key stops, and
// the screen cleared; Ended passed on if a key ended it
void playScene(NisPlayer& nis, void (*scene)(NisPlayer&))
{
    bool ended = false;
    try {
        scene(nis);
    } catch (const NisPlayer::Ended&) {
        ended = true;
    }
    nis.keysOff();
    nis.fade(0xFFFF, NisPlayer::Palette{});
    nis.screen().pixels.fill(0);
    nis.keysOn();
    // A key also stops the sounds (2129:3320); at the end the music goes on
    if (ended) {
        nis.stopSound(0);
        throw NisPlayer::Ended{};
    }
}
} // namespace

void playStory(NisPlayer& nis)
{
    playScene(nis, story);
}

void playThroneRoom(NisPlayer& nis)
{
    playScene(nis, throneRoom);
}

void playShip(NisPlayer& nis)
{
    playScene(nis, ship);
}

void drawPresents(NisPlayer& nis)
{
    drawFrame(nis);
    drawShape(nis.screen(), nis.shape(kStorySet, 4), kPresentsTop, kPresentsLeft, true);
}

} // namespace pop2dos
