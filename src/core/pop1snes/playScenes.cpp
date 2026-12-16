// The princess's scenes (02:c821): between some levels, in the princess's
// room with its hourglass, the ROM shows her (and Jaffar, her mouse, the
// prince at the end) moving by the same sequences as the characters of the
// levels. Each scene is a short program of the ROM (table 02:c92d) that
// places characters, gives them sequences and waits turns; here it becomes
// a list of steps run one turn at a time. See docs/POP1_SNES.md, "Motor de
// escenas".

#include "core/pop1snes/picture.h"
#include "core/pop1snes/play.h"
#include "core/pop1snes/playRam.h"
#include "core/pop1snes/text.h"

namespace pop1snes {

using namespace playRam;

namespace {
constexpr uint32_t Scene = 0x7e0a84;
constexpr uint32_t FramesPerTurn = 0x7e0534;
constexpr uint32_t SceneRandom = 0x7e0524;
constexpr uint32_t GlassStage = 0x7e0628, GlassShown = 0x7e0629;
constexpr uint32_t SandStep = 0x7e0a76;       // ff: no sand falls
constexpr uint32_t TorchIndex = 0x7e0a75;
constexpr uint32_t Counters = 0x7e0a77;       // 4 counters set at random (02:cede)
constexpr uint32_t kShad = 0x7e0477, kThird = 0x7e04a3;
constexpr uint32_t MinutesLeft = 0x7e0527, SecondsLeft = 0x7e0529;
constexpr uint32_t kTorchX = 0x02c870;        // the room's 4 torches, ff at the end
constexpr uint32_t kGlassImages = 0x02cfd6;   // the hourglass by its stage
constexpr uint32_t kSandY = 0x02d003;
constexpr uint32_t kSetSeven = 0x02cea1;      // by scene: her images of set 5 taken from set 7
constexpr int kScenePreset = 1;
constexpr int kSceneLoadFrames = 24;
constexpr int kRoomBack = 0x47, kRoomFront = 0x48, kFlames = 0x49;

void copySlot(Console& console, uint32_t from, uint32_t to)
{
    for (uint32_t k = 0; k < 16; ++k)
        *console.ram(to + k) = *console.ram(from + k);
}
} // namespace

// 02:c90b: the scenes' own random numbers
int Play::sceneRandom()
{
    at(SceneRandom) = uint8_t(at(SceneRandom) * 5 + 0x17);
    return at(SceneRandom);
}

// 02:c821 (02:d0cc, 02:cce5): the room shown, its palettes, the music;
// then the scene's program
void Play::startScene(int scene, int next)
{
    scene_ = scene;
    sceneNext_ = next;
    sceneSteps_.clear();
    sceneWait_ = 0;
    paused_ = false;
    sceneEnding_ = false;
    sceneKeys_ = 0;
    at(Scene) = uint8_t(scene);
    // 02:d0cc: the screen's preset 1, its letters, the room's two pictures
    console_.screenOff();
    console_.clearVideo();                  // 00:9b4e
    console_.screenPreset(kScenePreset);
    if (scene == 0)
        loadFont(console_, kScenePreset);   // 00:9f60
    else
        loadBoxFont(console_);              // 00:9f3c
    // 02:d131: the pictures' last 4 rows empty (tile 0x380); the back one
    // at map 5c00, tiles at 2000; the front one in front, map 5800, tiles at 0
    for (int k = 0; k < 2; ++k) {
        loadPictureResource(console_, k ? kRoomFront : kRoomBack);
        for (uint32_t a = 0; a < 0x100; a += 2)
            console_.setRamWord(0x7e2700 + a, 0x0380);
        if (k)
            for (uint32_t a = 0; a < 0x800; a += 2)
                console_.setRamWord(0x7e2000 + a, uint16_t(console_.ramWord(0x7e2000 + a) | 0x2000));
        console_.copyToVram(0x7e2000, k ? 0x5800 : 0x5c00, 0x800);
        console_.copyToVram(0x7e2800, k ? 0x0000 : 0x2000, 0x4000);
    }
    // 00:f6d6: the backgrounds' rows 4-7; six sprite palettes taken in turn
    for (int k = 0; k < 4; ++k)
        console_.paletteRow(4 + k, 1 + k);
    for (uint32_t a = 0x7e025c; a < 0x7e0264; ++a)
        at(a) = 0;
    static const struct { int row; uint32_t slot; } kSlots[] = {
        {0x00, 0x7e0266}, {0x03, 0x7e0265}, {0x14, 0x7e0267}, {0x15, 0x7e026b}, {0x17, 0x7e0269}};
    for (int k = 0; k < 5; ++k) {
        at(0x7e025c + uint32_t(k)) = 0xff;
        console_.paletteRow(0x10 | (8 + k), kSlots[k].row);
        at(kSlots[k].slot) = uint8_t(k);
    }
    // 00:f803: the hourglass's colours, the backgrounds' row 5 as sprite palette 5
    at(0x7e0261) = 0xff;
    console_.paletteRow(8 + 5, 5);
    at(0x7e026d) = 5;
    // 00:f729: the torches' flames (resource 0x49) at video memory 7b00
    {
        const uint32_t from = console_.rom().resource(kFlames);
        for (uint32_t k = 0; k < 0x200; ++k)
            console_.ppu.vram[0x7b00 * 2 + k] = console_.rom().byte(from + k);
    }
    // 02:d110: the first scene, the letters' layer added to the others
    if (scene == 0) {
        console_.ppu.writeRegister(0x212c, 0x04);
        console_.ppu.writeRegister(0x212d, 0x13);
        console_.ppu.writeRegister(0x2130, 0x02);
        console_.ppu.writeRegister(0x2131, 0x24);
    }
    // 02:cce5 (after 02:d0cc's unpacking, measured in Mesen: 24 frames, the
    // screen black): from black, a step every 3 frames; the music (not in
    // the first scene, which keeps the story's)
    console_.setBrightness(0);
    sceneWait_ = kSceneLoadFrames - 1;
    sceneSteps_.push_back({[this, scene] {
        console_.screenOn();
        console_.fadeIn(3);
        if (scene != 0)
            console_.sound.playSong(console_.rom().song(scene == 6 ? 0x20 : 0x11));
    }, 0, false});
    at(0x7e0545) = 0x20;
    for (uint32_t a : {0x7e0540u, 0x7e0629u, 0x7e0467u, 0x7e0477u, 0x7e04a3u, 0x7e0a75u})
        at(a) = 0;
    for (uint32_t k = 0; k < 4; ++k)
        at(Counters + k) = 0;
    at(SandStep) = 0xff;
    at(FramesPerTurn) = 6;
    sceneProgram(scene);
}

// The programs of table 02:c92d, step by step
void Play::sceneProgram(int scene)
{
    auto act = [this](std::function<void()> f) { sceneSteps_.push_back({std::move(f), 0, false}); };
    auto turns = [this](int n) { sceneSteps_.push_back({nullptr, n, true}); };    // 02:cd5e
    auto still = [this](int n) { sceneSteps_.push_back({nullptr, n, false}); };   // 02:cd51 / cd55
    // 02:c961 / c96c / c977: a sequence for the princess, the other, the third
    auto seqIn = [this, act](uint32_t slot, int seq) {
        act([this, slot, seq] {
            copySlot(console_, slot, kChar);
            jumpSeq(seq);
            copySlot(console_, kChar, slot);
        });
    };
    // 02:ca29: the princess (ID 5) on her bed; then her place and sequence
    auto princess = [this](int x, int y, int face, int seq) {
        placeSceneChar(5, 0x7e, 0x97, 0xff, 0x5e);
        if (face >= 0)
            at(CharFace) = uint8_t(face);
        if (x >= 0)
            at(CharX) = uint8_t(x);
        if (y >= 0)
            at(CharY) = uint8_t(y);
        if (seq >= 0) {
            jumpSeq(seq);
            animChar();
        }
    };
    // 02:c994: the mouse (ID 0x18)
    auto mouse = [this] { placeSceneChar(0x18, 0xcd, 0x98, 0xff, 0x69); };
    // 02:cead + 02:ca83: the hourglass by the time left, its sand falling
    auto glass = [this, act] {
        act([this] {
            timeLeft();
            const int m = at(MinutesLeft);
            const int stage = m < 0x06 ? 7 : m < 0x16 ? 6 : m < 0x36 ? 5 : m < 0x76 ? 4 : 3;
            at(SandStep) = 0;
            at(GlassStage) = uint8_t(stage);
            at(GlassShown) = 2;
        });
    };
    // 02:ca88: the hourglass at a stage (the sand as it was)
    auto glassAt = [this, act](int stage) {
        act([this, stage] {
            at(GlassStage) = uint8_t(stage);
            at(GlassShown) = 2;
        });
    };
    auto set = [this, act](uint32_t address, int value) {
        act([this, address, value] { at(address) = uint8_t(value); });
    };
    switch (scene) {
    case 0:   // 02:cc0e: the story: Jaffar comes to the princess, turns the hourglass
        act([this, princess] {
            placeSceneChar(6, 0xd9, 0x97, 0xff, 0x5f);
            copySlot(console_, kChar, kKid);
            princess(-1, -1, -1, -1);
            copySlot(console_, kChar, kShad);
            sprites_.startFrame();
            sceneDraw();
            sprites_.endFrame();
        });
        turns(4);
        still(8);
        turns(5);
        seqIn(kShad, 0x62);
        turns(9);
        set(FramesPerTurn, 6);
        turns(5);
        seqIn(kKid, 0x60);
        turns(0x0e);
        seqIn(kKid, 0x61);
        turns(4);
        still(0x0c);
        turns(4);
        seqIn(kKid, 0x60);
        turns(0x1e);
        seqIn(kKid, 0x61);
        turns(4);
        still(0x19);
        seqIn(kKid, 0x66);
        turns(1);
        seqIn(kShad, 0x63);
        turns(0x0d);
        turns(6);
        glassAt(0);
        set(0x7e04c3, 5);   // the spell's flash
        set(0x7e04c4, 0x7f);
        set(FramesPerTurn, 4);
        turns(5);
        set(SandStep, 0);
        still(8);
        set(FramesPerTurn, 6);
        seqIn(kKid, 0x64);
        turns(0x17);
        glassAt(1);
        turns(0x0c);
        seqIn(kShad, 0x71);
        turns(0x1c);
        set(FramesPerTurn, 6);
        still(0x14);
        break;
    case 1:
    case 3:   // 02:cbf8: she waits, the sand falls
        glass();
        act([this, princess] {
            princess(-1, -1, 0, -1);
            copySlot(console_, kChar, kShad);
        });
        turns(2);
        still(0x32);
        break;
    case 2:   // 02:cbe2: she prays
        glass();
        act([this, princess] {
            princess(0x3c, 0x93, -1, 0x67);
            copySlot(console_, kChar, kShad);
        });
        turns(2);
        still(0x32);
        break;
    case 4:   // 02:cac6: the mouse comes
        glass();
        act([this, princess, mouse] {
            princess(0x94, 0x9a, 0, 0x5e);
            copySlot(console_, kChar, kShad);
            mouse();
            copySlot(console_, kChar, kThird);
        });
        turns(5);
        seqIn(kShad, 0x70);
        turns(9);
        seqIn(kThird, 0x72);
        turns(0x3a);
        break;
    case 5:   // 02:cbb3: little time left, she cries (else as scene 1)
        act([this] { timeLeft(); });
        act([this, princess] {
            const int m = at(MinutesLeft);
            const int stage = m < 0x06 ? 7 : m < 0x16 ? 6 : m < 0x36 ? 5 : m < 0x76 ? 4 : 3;
            if (stage < 7) {
                sceneSteps_.clear();
                sceneProgram(1);
                return;
            }
            at(SandStep) = 0;
            at(GlassStage) = uint8_t(stage);
            at(GlassShown) = 2;
            princess(0x96, -1, -1, -1);
            copySlot(console_, kChar, kShad);
        });
        turns(2);
        still(0x32);
        seqIn(kShad, 0x62);
        turns(0x0c);
        still(0x14);
        break;
    case 7:   // 02:caf1: the end: the prince comes to her
        set(FramesPerTurn, 6);
        set(0x7e0542, 1);
        act([this, princess] {
            princess(0x72, 0x95, -1, 0x6d);
            copySlot(console_, kChar, kShad);
        });
        turns(8);
        act([this] {
            placeSceneChar(0, 0xcc, 0x95, 0xff, 0x01);
            copySlot(console_, kChar, kKid);
        });
        turns(0x10);
        seqIn(kShad, 0x6c);
        turns(6);
        seqIn(kKid, 0x0d);
        turns(2);
        act([this] { at(0x7e0468) = at(0x7e0478); });
        seqIn(kKid, 0x9d);
        turns(9);
        act([this, mouse] {
            mouse();
            at(CharY) = 0x95;
            copySlot(console_, kChar, kThird);
        });
        turns(0x10);
        seqIn(kThird, 0x65);
        turns(0x28);
        break;
    case 8:   // 02:ca91: she plays with the mouse
        glass();
        act([this, princess, mouse] {
            princess(0x88, 0x9a, -1, 0x6e);
            copySlot(console_, kChar, kShad);
            mouse();
            at(CharX) = 0x96;
            jumpSeq(0x72);
            animChar();
            copySlot(console_, kChar, kThird);
        });
        turns(0x14);
        seqIn(kThird, 0x6b);
        turns(0x14);
        seqIn(kShad, 0x6f);
        turns(0x14);
        set(0x7e0467, 0);
        still(0x32);
        break;
    case 6:   // 02:cb4d: the time is up at the end: the prince comes too late
        set(FramesPerTurn, 6);
        glassAt(8);
        turns(2);
        act([this] {
            placeSceneChar(0, 0xcc, 0x95, 0xff, 0x01);
            copySlot(console_, kChar, kKid);
        });
        turns(0x12);
        seqIn(kKid, 0x0d);
        turns(0x14);
        // 02:cb71: a turn more while the song ($2143) plays
        sceneSteps_.push_back({nullptr, 1, true, true});
        turns(5);
        act([this] { gameOverBox(); });
        turns(0xc8);
        break;
    case 9:   // 02:cba4: the time is up: the hourglass empty
        set(FramesPerTurn, 6);
        glassAt(8);
        turns(0x64);
        break;
    default:
        break;
    }
}

// 02:ca29 and the like: a character placed in the slot of the one moving
void Play::placeSceneChar(int id, int x, int y, int face, int seq)
{
    at(CharID) = uint8_t(id);
    at(CharX) = uint8_t(x);
    at(CharY) = uint8_t(y);
    at(CharFace) = uint8_t(face);
    jumpSeq(seq);
    animChar();
}

void Play::sceneToEnd()
{
    // The button that asked for it is not the scene's (it would end it at
    // once, as 02:cf51 does)
    sceneKeys_ = 0;
    constexpr int kMostFrames = 60 * 60 * 5;
    console_.sound.setDiscard(true);
    for (int frame = 0; frame < kMostFrames && !sceneOver(); ++frame) {
        if (frame > 0)   // (this frame's run already, by the game's tick)
            console_.sound.runFrame();
        tick();
        console_.frameInterrupt();
    }
    console_.sound.setDiscard(false);
}

// One frame of a scene: its turns every $0534 frames (02:cd61, 02:cf25)
void Play::sceneTick()
{
    if (flashing_) {
        flashing_ = false;
        console_.ppu.writeRegister(0x212c, 0x1f);
        console_.ppu.cgram[0] = 0;
    }
    // 02:c844: the end: the song fades, to black (a step every 3 frames),
    // then the level (01:f7dd: the screen's preset 0 and the box letters)
    if (sceneEnding_) {
        if (console_.fadeLevel() == 0) {
            console_.stopFade();
            const int next = sceneNext_;
            // The end's scenes (01:f3d3): after scene 7, the ending
            // (03:aba8, the game's); after 6, the game over's menu (03:9bf0)
            endingDue_ = scene_ == 7;
            scene_ = -1;
            if (next < 0)
                over_ = true;
            else
                startLevel(next);
        }
        return;
    }
    if (sceneWait_ > 0) {
        --sceneWait_;
        return;
    }
    // 02:cf78: Start pauses (not in scenes 0, 6 and 7) until Start or Select
    const int scene = scene_;
    if (paused_) {
        if (sceneKeys_ & 0x3000) {
            paused_ = false;
            console_.sound.resume();
        }
        sceneKeys_ = 0;
        return;
    }
    if (scene != 0 && scene != 6 && scene != 7 && (sceneKeys_ & 0x1000)) {
        paused_ = true;
        console_.sound.pause();
        sceneKeys_ = 0;
        return;
    }
    // 02:cf51: any other button ends it (not the last; the game over only
    // once its song is over)
    if (scene != 7 && (sceneKeys_ & 0xfff0) && !(scene == 6 && console_.sound.shortSongPlaying()))
        sceneSteps_.clear();
    sceneKeys_ = 0;
    // The steps up to the next turn
    while (!sceneSteps_.empty()) {
        SceneStep& step = sceneSteps_.front();
        if (step.action) {
            auto action = std::move(step.action);
            sceneSteps_.pop_front();
            action();
            continue;
        }
        if (step.turns <= 0) {
            sceneSteps_.pop_front();
            continue;
        }
        const bool move = step.move;
        if (step.whileSong) {
            if (!console_.sound.shortSongPlaying()) {
                sceneSteps_.pop_front();
                continue;
            }
        } else if (--step.turns == 0) {
            sceneSteps_.pop_front();
        }
        sceneTurnStep(move);
        sceneWait_ = at(FramesPerTurn) - 1;
        return;
    }
    // 02:c955: a frame more; 02:c844: out (the first scene: to the story)
    sceneWait_ = 0;
    if (scene == 0) {
        scene_ = kSceneOver;
        return;
    }
    console_.sound.fadeSong();
    console_.fadeOut(3);
    sceneEnding_ = true;
}

// 02:cd67: one turn: the random numbers, the characters moved, the flash,
// all drawn
void Play::sceneTurnStep(bool move)
{
    sceneRandom();
    if (move) {
        // 02:cdae / cdc1 / cdd4: the prince's slot and the princess's leave
        // by sequence 0x9c at the room's sides; the third just moves
        static const uint32_t kSlots[] = {kKid, kShad, kThird};
        for (int k = 0; k < 3; ++k) {
            copySlot(console_, kSlots[k], kChar);
            if (at(CharPosn) == 0)
                continue;
            if (k < 2 && (at(CharX) < 0x10 || at(CharX) >= 0xf0))
                jumpSeq(0x9c);
            animChar();
            copySlot(console_, kChar, kSlots[k]);
        }
    }
    flashTurn();
    sprites_.startFrame();
    sceneDraw();
    sprites_.endFrame();
}

// 02:ce06: the hourglass, the three characters, the torches' flames, the sand
void Play::sceneDraw()
{
    // 02:cfb0: the hourglass at its stage
    if (at(GlassShown))
        sprites_.draw(0x449 + console_.rom().byte(kGlassImages + at(GlassStage)), 0x7e, 0x9f, 0, 2, at(0x7e026d));
    at(0x7e025a) = 2;
    at(0x7e0258) = 0;
    at(0x7e0259) = 0;
    static const struct { uint32_t slot, palette; } kSlots[] = {
        {kKid, 0x7e0267}, {kShad, 0x7e0265}, {kThird, 0x7e026b}};
    for (const auto& s : kSlots) {
        copySlot(console_, s.slot, kChar);
        if (at(CharPosn) == 0)
            continue;
        int palette = at(s.palette);
        if (s.slot == kKid && (at(CharID) == 0 || at(CharID) == 0xc9))
            palette = at(0x7e0266);
        at(0x7e025b) = uint8_t(palette);
        setupChar();
        // 02:ce87: in some scenes her images are set 7's
        if (console_.rom().byte(kSetSeven + at(Scene)) && at(0x7e04a1) == 5)
            at(0x7e04a1) = 7;
        drawCharBody(false);
    }
    // 02:cecb: the four flames, two 8x8 sprites each, at random
    for (int k = 0; k < 4; ++k) {
        int i = at(TorchIndex) + 1;
        if (console_.rom().byte(kTorchX + uint32_t(i)) == 0xff)
            i = 0;
        at(TorchIndex) = uint8_t(i);
        const int x = console_.rom().byte(kTorchX + uint32_t(i));
        const int tile = 0xb0 + (sceneRandom() & 7) * 2;
        const uint8_t attributes = uint8_t(((at(0x7e0269) << 1) + 1) | 0x20);
        sprites_.addTile(x, 0x50, tile, attributes, 4);
        sprites_.addTile(x, 0x58, tile + 1, attributes, 4);
    }
    // 02:cede: four counters set now and then (nothing else comes of them)
    for (int k = 3; k >= 0; --k)
        if (at(Counters + uint32_t(k)) && --at(Counters + uint32_t(k)) == 0) {
        }
    if (sceneRandom() < 0x0a) {
        const int value = (sceneRandom() & 3) + 5;
        sceneRandom();
        at(Counters + uint32_t(sceneRandom() & 3)) = uint8_t(value);
    }
    // 02:cf12: the sand falling, three pictures in turn
    if (!(at(SandStep) & 0x80)) {
        int s = at(SandStep) + 1;
        if (s >= 3)
            s = 0;
        at(SandStep) = uint8_t(s);
        sprites_.draw(0x452 + s, 0x87, console_.rom().byte(kSandY + uint32_t(s)), 0, 2, at(0x7e026d));
    }
}

// 02:cb82: the box "GAME OVER" (00:8a76: column 11, row 12, 11 by 3;
// 00:8c87: its text) in the letters' map (7e:e000, 00:8aa7), then sent
// (00:8c23), as the levels' banners are drawn (01:cb36)
void Play::gameOverBox()
{
    constexpr uint32_t kMap = 0x7ee000;
    const std::string text = romText(0x02cb9a);   // 02:cb8e: "GAME OVER"
    const int x = 0x0b, y = 0x0c, width = 0x0b;
    auto put = [&](int column, int row, uint16_t word) {
        console_.setRamWord(kMap + uint32_t(row * 0x40 + column * 2), word);
    };
    put(x, y, 0x3e18);
    put(x, y + 2, 0x3e1a);
    put(x, y + 1, 0x3e1e);
    for (int k = 1; k < width - 1; ++k) {
        put(x + k, y, 0x3e1c);
        put(x + k, y + 1, 0x3e20);
        put(x + k, y + 2, 0x3e1d);
    }
    put(x + width - 1, y, 0x3e19);
    put(x + width - 1, y + 1, 0x3e1f);
    put(x + width - 1, y + 2, 0x3e1b);
    for (size_t k = 0; k < text.size(); ++k)
        at(kMap + uint32_t((y + 1) * 0x40 + (x + 1 + k) * 2)) = uint8_t(text[k]);
    console_.copyToVram(kMap, 0x7c00, 0x800);
}

} // namespace pop1snes

