#include "core/pop1snes/story.h"

#include "core/pop1snes/picture.h"
#include "core/pop1snes/text.h"

namespace pop1snes {

namespace {
constexpr int kSkyPicture = 4;            // resource 79: the city under the moon
constexpr int kWaterPicture = 5;          // resource 80: the moon's reflections
constexpr uint32_t kMap = 0x7e2000;       // a picture's map, unpacked
constexpr uint32_t kTiles = 0x7e2800;     // ... its tiles
constexpr uint32_t kSkyMapCopy = 0x7f0000;
constexpr uint32_t kWaterMap = 0x7e9800;
constexpr uint32_t kStars = 0x038329;     // 6 stars: column, row
constexpr uint32_t kWaterFrames = 0x038247;  // 8 words: where in the water picture
constexpr uint32_t kPages[] = {0x038257, 0x0382b5, 0x038327};
constexpr int kSkyPreset = 1;             // the title's, still set
// The frames the console takes to unpack the sky and the water pictures
// (the screen showing the last frame), measured in Mesen: 03:9671 at frame
// 1495, 03:96a9 at 1510, 03:96ca at 1522
constexpr int kSkyUnpackFrames = 13;
constexpr int kWaterUnpackFrames = 11;

void copyRam(Console& console, uint32_t from, uint32_t to, uint32_t bytes)
{
    for (uint32_t k = 0; k < bytes; ++k)
        *console.ram(to + k) = *console.ram(from + k);
}
} // namespace

void Story::start()
{
    prepare();
    skyScene();
    gardenScene(0);
    gardenScene(1);
    hallScene();
}

uint8_t Story::random()
{
    seed() = uint8_t(seed() * 5 + 0x17);
    return seed();
}

// --- 03:9671: the sky picture again, and the water's -------------------------------

void Story::prepare()
{
    add([this] {
        // No more lines of the title's wave ($023a = 0)
        console_.ppu.setLineScroll(0, nullptr);
        console_.ppu.setLineScroll(2, nullptr);
        // The sky, in front (03:c030 rows 28-31 blank, 03:c019 bit 13),
        // its map kept at 7f:0000 (03:971b); BG1 (03:96d9, 96e0)
        loadPicture(console_, kSkyPicture);
        for (uint32_t k = 0; k < 0x100; k += 2)
            console_.setRamWord(kMap + 0x700 + k, 0);
        for (uint32_t k = 0; k < 0x800; k += 2)
            console_.setRamWord(kMap + k, uint16_t(console_.ramWord(kMap + k) | 0x2000));
        copyRam(console_, kMap, kSkyMapCopy, 0x800);
        console_.copyToVram(kTiles, 0x0000, 0x4000);
        console_.copyToVram(kMap, 0x5800, 0x800);
    }, kSkyUnpackFrames + 1);
    // BG1 and BG2, BG3 added from below
    add([this] { console_.requestScreen(2); }, 1);
    add([this] {
        // The water's picture, its map kept at 7e:9800 (03:96f5); BG2 (03:96e7, 96ee)
        loadPicture(console_, kWaterPicture);
        for (uint32_t k = 0; k < 0x100; k += 2)
            console_.setRamWord(kMap + 0x700 + k, 0);
        copyRam(console_, kMap, kWaterMap, 0x800);
        console_.copyToVram(kTiles, 0x2000, 0x4000);
        console_.copyToVram(kMap, 0x5c00, 0x800);
    }, kWaterUnpackFrames + 1);
    add([this] {
        clearText(console_);
        sendText(console_, kSkyPreset);
    }, 1);
    // 03:9708: the sky's map back
    add([this] { copyRam(console_, kSkyMapCopy, kMap, 0x800); });
}

// --- 03:8083: the night sky and its two pages --------------------------------------

void Story::skyScene()
{
    sky(2, 16);
    sky(1, 60);
    page(0, true);
    page(1, false);
    add([this] { console_.fadeOut(2); });
    sky(2, 16);
}

void Story::sky(int turns, int frames)
{
    for (int k = 0; k < turns * frames; ++k)
        add([this] { skyFrame(); }, 1);
}

void Story::skyFrame()
{
    twinkle();
    water();
    // 03:820d: the sky's map to video memory, but its last 4 rows
    console_.copyToVram(kMap, 0x5800, 0x700);
}

void Story::twinkle()
{
    const int star = random() >> 2;
    if (star >= 6)
        return;
    const uint32_t column = console_.rom().byte(kStars + uint32_t(star) * 2);
    const uint32_t row = console_.rom().byte(kStars + uint32_t(star) * 2 + 1);
    const uint32_t at = kMap + row * 0x40 + column * 2;
    // Tile 0x200 or 0x201, the other one
    console_.setRamWord(at, uint16_t(((console_.ramWord(at) & 0xfc01) ^ 1) + 0x200));
}

void Story::water()
{
    if (++frames() != 4)
        return;
    frames() = 0;
    waterTurn() = uint8_t((waterTurn() + 1) & 7);
    // 6x6 tiles of the water's picture over the sky's, at row 19 column 22
    uint32_t from = console_.rom().word(kWaterFrames + uint32_t(waterTurn()) * 2);
    uint32_t to = 0x4ec;
    for (int row = 0; row < 6; ++row, from += 0x40, to += 0x40)
        for (uint32_t k = 0; k < 12; k += 2)
            console_.setRamWord(kMap + to + k, uint16_t(console_.ramWord(kWaterMap + from + k) + 0x200));
}

void Story::page(int n, bool fadeOut)
{
    // 03:80c2: the letters black, then the page written
    add([this] {
        clearText(console_);
        textColours(console_, 0x20);
    }, 1);
    add([this, n] {
        writePage(console_, kPages[n]);
        sendText(console_, kSkyPreset);
    });
    // 03:811c: from black to white, two frames a step
    for (int darker = 0x20; darker >= 0; --darker) {
        add([this, darker] { textColours(console_, darker); });
        sky(1, 2);
    }
    sky(2, 16);
    sky(7, 30);
    if (!fadeOut)
        return;
    // 03:8108: back to black
    for (int darker = 0; darker < 0x20; ++darker) {
        add([this, darker] { textColours(console_, darker); });
        sky(1, 2);
    }
}

// --- 03:8337 and 03:86b0: the garden ---------------------------------------------------
//
// Both parts show the same wide picture, three figures and a page of text
// on it, in turns of the same loop: a list of commands (one each `timer`
// turns: a page, the letters fading in or out, nothing; 0 ends) with the
// figures' drawings stepped every 5 turns.

namespace {
constexpr int kGardenPreset = 4;
constexpr int kGardenPicture = 3;          // a wide picture (two maps of 64x28)

// What differs between the two parts
struct GardenPart {
    uint32_t mapLeft;          // the map's first column shown (03:858a, 03:88ed)
    uint32_t copies[4];        // 03:a787's copy lists
    uint32_t commands;         // command, turns; 0 ends
    uint32_t page;             // the page's text
    int firstPaletteRows;      // sprite palette rows set (8-11 or 8-10)
};
constexpr GardenPart kParts[2] = {
    {0x7e2000, {0x0385c6, 0x0385cf, 0x0385d8, 0x0385e1}, 0x0386a4, 0x038658, 4},
    {0x7e2040, {0x038929, 0x038932, 0x03893b, 0x038944}, 0x038a21, 0x0389c8, 3},
};

// 03:83ea: the first part's figures
constexpr uint32_t kFigureADrawings = 0x0385fd;  // 41 steps of drawing 0x4b5 + n
constexpr uint32_t kFigureBDrawings = 0x0385ea;  // 19 steps of drawing 0x4b1 + n
constexpr int kFigureADrawing = 0x4b5;
constexpr int kFigureBDrawing = 0x4b1;
constexpr int kFigureCDrawing = 0x4db;           // both parts: 3 steps
// 03:8778: the second part's
constexpr uint32_t kSecondASteps = 0x038963;     // 7 steps of drawing 0x4d0 + n
constexpr uint32_t kSecondAMoves = 0x03896a;     // its x by drawing
constexpr uint32_t kSecondBSteps = 0x03894d;     // 11 steps of drawing 0x4c5 + n
constexpr uint32_t kSecondBMoves = 0x038958;     // its x by drawing
constexpr uint32_t kSecondBWalk = 0x03896f;      // how far it walks left each step
constexpr int kSecondADrawing = 0x4d0;
constexpr int kSecondBDrawing = 0x4c5;
constexpr uint16_t kSecondBStart = 0x60;         // $0b7f at the start

// 03:856a: the guards' places for 03:86b0, kept at $0c2c-$0c5b
constexpr uint32_t kGuardTables = 0x03856a;
// The frames the console takes to unpack the picture (03:8337 at frame
// 2329, 03:858a at 2349) and to copy its maps (03:84da at 2351); each turn
// of the loop takes 2 frames (its three figures unpacked every time), the
// one with a page and the next one 3 (measured in Mesen)
constexpr int kGardenUnpackFrames = 20;
constexpr int kGardenCopyFrames = 2;
constexpr int kTurnFrames = 2;
} // namespace

void Story::gardenScene(int part)
{
    add([this, part] {
        // 03:84bc, 03:886c
        part_ = part;
        console_.screenOff();
        clearText(console_);
        console_.screenPreset(kGardenPreset);
        loadFont(console_, kGardenPreset);
        loadWidePicture(console_, kGardenPicture);
    }, kGardenUnpackFrames);
    add([this] {
        // 03:858a, 03:88ed: the second map in front (03:a773), a screen of
        // each map (03:a368), to video memory
        const GardenPart& p = kParts[part_];
        for (uint32_t k = 0; k < 0xe00; k += 2)
            *console_.ram(0x7e2e01 + k) |= 0x20;
        copyMapRows(console_, p.mapLeft, 0x7e8c00);
        copyMapRows(console_, p.mapLeft + 0xe00, 0x7e7c00);
        for (uint32_t list : p.copies)
            console_.copyListed(list);
    }, kGardenCopyFrames);
    add([this] {
        // 03:a8fa: the backgrounds' rows 1-3, the sprites' 8-11
        for (int k = 0; k < 3; ++k)
            console_.paletteRow(1 + k, 0x16 + k);
        console_.paletteRow(0x18, 0);
        console_.paletteRow(0x19, 3);
        console_.paletteRow(0x0a, 0x19);
        if (kParts[part_].firstPaletteRows == 4)
            console_.paletteRow(0x0b, 0x16);
        figureA() = figureB() = figureC() = 0;
        timer() = 0;
        command() = 0;
        frames() = 0;
        if (part_ == 0) {
            seed() = 0;
            for (uint32_t k = 0; k < 8; ++k) {
                *console_.ram(0x7e0c2c + k) = console_.rom().byte(kGuardTables + k);
                *console_.ram(0x7e0c34 + k) = console_.rom().byte(kGuardTables + 8 + k);
                *console_.ram(0x7e0c4c + k) = console_.rom().byte(kGuardTables + 16 + k);
                *console_.ram(0x7e0c54 + k) = console_.rom().byte(kGuardTables + 24 + k);
                *console_.ram(0x7e0c3c + k) = 0;
                *console_.ram(0x7e0c44 + k) = 0;
            }
        } else
            console_.setRamWord(0x7e0b7f, kSecondBStart);
        // The letters (BG3) in front, the picture and the figures added from below
        console_.ppu.writeRegister(0x212c, 0x04);
        console_.ppu.writeRegister(0x212d, 0x13);
        console_.ppu.writeRegister(0x2130, 0x02);
        console_.ppu.writeRegister(0x2131, 0x24);
        loadTextColours(console_);
        for (int c = 0; c < 16; ++c)
            console_.ppu.cgram[size_t(c)] = 0;
        console_.fadeIn();
        console_.screenOn();
        slowTurn_ = false;
        groupTurn_ = 0;
        gardenTurn();
    });
}

uint8_t Story::gardenCommand()
{
    return console_.rom().byte(kParts[part_].commands + command());
}

void Story::gardenTurn()
{
    // 03:8353, 03:86cc: the end is looked at only every 5 turns
    if (groupTurn_ == 0 && gardenCommand() == 0) {
        // 03:8348, 03:86c1: to black slowly, then 32 frames (03:aa65)
        addFirst([] {}, 2 * 16);
        addFirst([this] { console_.fadeOut(2); });
        return;
    }
    groupTurn_ = (groupTurn_ + 1) % 5;
    gardenAnimate();
    // 03:83d6, 03:8764
    sprites_.startFrame();
    gardenDraw();
    // 03:8480, 03:8830: the command
    const uint8_t code = gardenCommand();
    const int frames = slowTurn_ ? kTurnFrames + 1 : kTurnFrames;
    slowTurn_ = false;
    if (code >= 1 && code <= 3) {
        // 03:8626, 03:8996: the page, the letters black; a frame; then written
        clearText(console_);
        textColours(console_, 0x20);
        addFirst([this] { gardenTurn(); });
        addFirst([this] {
            writePage(console_, kParts[part_].page);
            sendText(console_, kGardenPreset);
            sprites_.endFrame();
        }, kTurnFrames);
        addFirst([] {}, 1);
        slowTurn_ = true;
        return;
    }
    if (code == 0xff)
        textColours(console_, timer());
    else if (code == 0xfe)
        textColours(console_, 0x20 - timer());
    sprites_.endFrame();
    addFirst([this] { gardenTurn(); });
    addFirst([] {}, sprites_.slowFrame() ? frames + 1 : frames);
}

void Story::gardenAnimate()
{
    // 03:8382, 03:86fb
    if (++frames() >= 5) {
        const int a = part_ == 0 ? 0x29 : 7;
        const int b = part_ == 0 ? 0x13 : 0x0b;
        figureA() = uint8_t(figureA() + 1 < a ? figureA() + 1 : 0);
        figureB() = uint8_t(figureB() + 1 < b ? figureB() + 1 : 0);
        figureC() = uint8_t(figureC() + 1 < 3 ? figureC() + 1 : 0);
        frames() = 0;
        if (part_ == 1) {
            // The second figure walks to the left
            const uint16_t x = console_.ramWord(0x7e0b7f);
            console_.setRamWord(0x7e0b7f, uint16_t(x - console_.rom().byte(kSecondBWalk + figureB())));
        }
    }
    if (timer() != 0) {
        --timer();
        return;
    }
    if (gardenCommand() != 0)
        command() = uint8_t(command() + 2);
    timer() = console_.rom().byte(kParts[part_].commands + command() + 1);
}

void Story::gardenDraw()
{
    const Rom& rom = console_.rom();
    if (part_ == 0) {
        // 03:83ea
        sprites_.draw(kFigureADrawing + rom.byte(kFigureADrawings + figureA()), 0xa8, 0x9c, 0, 2, 1);
        sprites_.draw(kFigureBDrawing + rom.byte(kFigureBDrawings + figureB()), 0x88, 0xa0, 0, 2, 0);
        sprites_.draw(kFigureCDrawing + figureC(), 0xd0, 0x78, 0, 2, 3);
        return;
    }
    // 03:8778
    const int a = rom.byte(kSecondASteps + figureA());
    sprites_.draw(kSecondADrawing + a, 0x98 + rom.byte(kSecondAMoves + uint32_t(a)), 0xa4, 0, 2, 1);
    const int b = rom.byte(kSecondBSteps + figureB());
    sprites_.draw(kSecondBDrawing + b, (console_.ramWord(0x7e0b7f) + rom.byte(kSecondBMoves + uint32_t(b))) & 0xffff,
                  0xa4, 1, 2, 0);
    sprites_.draw(kFigureCDrawing + figureC(), 0xd0, 0x78, 0, 2, 2);
}

// --- 03:9096: the palace hall ------------------------------------------------------
//
// An endless hall: the back wall (BG1, 64 columns at video memory 4000)
// moves a point every turn, the floor and pillars (BG2, at 4800) every
// two, each from its own part of the wide picture repeated; a new column
// is copied in every 8 points. The torches go with the floor; the walker
// is walking left and, once both have stopped, walks out of sight.

namespace {
constexpr int kHallPreset = 2;
constexpr int kHallPicture = 9;
constexpr uint32_t kHallCopies[4] = {0x03a344, 0x03a34d, 0x03a356, 0x03a35f};
constexpr uint32_t kWalkerSteps = 0x039397;   // 6 steps of drawing 0x473 + n
constexpr uint32_t kWalkerMoves = 0x03939d;   // its x back by step
constexpr uint32_t kWalkerWalk = 0x0393a3;    // how far it walks each step
constexpr int kWalkerDrawing = 0x473;
constexpr int kTorchDrawing = 0x43f;          // the flames, kept at 7a00 (tiles 0x1a0)
constexpr uint16_t kTorchVram = 0x7a00;
constexpr uint16_t kTorches = 0x0b93;          // 3 words: their x (0x8000 none)
constexpr uint16_t kHidden = 0x8000;
// Measured in Mesen: the picture unpacks in 17 frames (03:90d2 at 3353,
// the torches placed at 3370), the first turn 2 frames on, each turn 1
constexpr int kHallUnpackFrames = 17;
constexpr int kHallStartFrames = 2;

// 03:a741: the back wall's column for a point (30 columns, then 30-59 over)
int backColumn(int x)
{
    int c = (x & 0xffff) >> 3;
    if (c >= 0x1e) {
        while (c >= 0x1e)
            c -= 0x1e;
        c += 0x1e;
    }
    return c;
}

// 03:a754: the floor's (18 columns, then 18-29 over)
int frontColumn(int x)
{
    int c = (x & 0xffff) >> 3;
    if (c >= 0x12) {
        c -= 0x12;
        while (c >= 0x0c)
            c -= 0x0c;
        c += 0x12;
    }
    return c;
}

// Where a column of either layer goes (two screens of 32 columns)
uint16_t mapColumn(uint16_t base, uint16_t x)
{
    uint16_t a = x & 0x1ff;
    if (a >= 0x100)
        a = uint16_t(a + 0x1f00);
    return uint16_t(base + (a >> 3));
}
} // namespace

void Story::hallScene()
{
    add([this] {
        setWord(0x0b88, 0xa0);
        setWord(0x0b86, 0x140);
        // 03:92c4
        setWord(0x0b7f, 0x80);
        for (uint16_t a = 0x0b81; a <= 0x0b84; ++a)
            at(a) = 0;
        // 03:90d2
        console_.screenOff();
        clearText(console_);
        console_.screenPreset(kHallPreset);
        loadFont(console_, kHallPreset);
        loadWidePicture(console_, kHallPicture);
    }, kHallUnpackFrames);
    add([this] {
        hallSetUp();
        console_.fadeIn();
        console_.screenOn();
    }, kHallStartFrames);
    add([this] { hallGroups(0x3c, 3); });
}

void Story::hallSetUp()
{
    // 03:a317: the tiles; the back wall in front; both layers' first screens
    console_.copyListed(kHallCopies[0]);
    for (uint32_t k = 0; k < 0xe00; k += 2)
        *console_.ram(0x7e2e01 + k) |= 0x20;
    hallFill(word(0x0b86), 0x7e2e00, false);
    hallFill(word(0x0b88), 0x7e2000, true);
    for (int k = 1; k < 4; ++k)
        console_.copyListed(kHallCopies[k]);
    hallTorchPlaces();
    // 00:f7a2: the backgrounds' rows 1-3; two sprite palettes taken
    // (00:9a22: $025c-$0263 the free ones)
    for (int k = 0; k < 3; ++k)
        console_.paletteRow(1 + k, 0x0d + k);
    for (uint16_t a = 0x025c; a < 0x0264; ++a)
        at(a) = 0;
    at(0x025c) = at(0x025d) = 0xff;
    console_.paletteRow(0x18, 0x14);
    at(0x0267) = 0;
    console_.paletteRow(0x19, 0x17);
    at(0x0269) = 1;
    // 00:eeee: the flames
    sprites_.loadFixed(kTorchDrawing, kTorchVram);
}

void Story::hallFill(uint16_t from, uint32_t source, bool front)
{
    // 64 columns from 8 points before: each to its place in the screens
    // at 7e:7c00 (back wall) or 7e:8c00 (floor)
    uint16_t x = uint16_t(from - 8);
    const uint32_t screens = front ? 0x7e8c00 : 0x7e7c00;
    for (int k = 0; k < 0x40; ++k, x = uint16_t(x + 8)) {
        const uint32_t to = screens + ((x & 0x100) ? 0x800 : 0) + ((x & 0xf8) >> 2);
        const int column = front ? frontColumn(x) : backColumn(x);
        // 03:a53e: 28 rows of a 64-column map into a 32-column one
        for (uint32_t row = 0; row < 28; ++row)
            console_.setRamWord(to + row * 0x40, console_.ramWord(source + uint32_t(column) * 2 + row * 0x80));
    }
}

void Story::hallTorchPlaces()
{
    // 03:90fe: a torch on each floor column 0x1a or 0x26 on screen
    for (int k = 0; k < 3; ++k)
        setWord(uint16_t(kTorches + k * 2), kHidden);
    const uint16_t x0 = word(0x0b88);
    uint16_t x = (x0 & 7) ? uint16_t(-(x0 & 7)) : 0;
    uint16_t a = x0;
    int y = 0;
    do {
        const int column = frontColumn(a);
        if ((column == 0x1a || column == 0x26) && y < 3)
            setWord(uint16_t(kTorches + 2 * y++), x);
        x = uint16_t(x + 8);
        a = uint16_t(a + 8);
    } while (x < 0x100);
}

void Story::hallGroups(int groups, int next)
{
    // 03:913d: out of sight, the hall ends
    if (at(0x0b80) & 0x80) {
        hallEnd();
        return;
    }
    hallTurn(6, groups == 0 ? 256 : groups, next);
}

void Story::hallTurn(int turnsLeft, int groupsLeft, int next)
{
    hallAnimate();
    hallDraw();
    if (--turnsLeft > 0) {
        addFirst([this, turnsLeft, groupsLeft, next] { hallTurn(turnsLeft, groupsLeft, next); }, 0);
        addFirst([] {}, 1);
        return;
    }
    if (--groupsLeft > 0) {
        addFirst([this, groupsLeft, next] {
            if (at(0x0b80) & 0x80) {
                hallEnd();
                return;
            }
            hallTurn(6, groupsLeft, next);
        });
        addFirst([] {}, 1);
        return;
    }
    // 03:9159: a frame more; then the next call (three of 60 groups, then of 256)
    addFirst([this, next] { hallGroups(next > 1 ? 0x3c : 0, next > 0 ? next - 1 : 0); });
    addFirst([] {}, 2);
}

void Story::hallAnimate()
{
    const Rom& rom = console_.rom();
    // 03:9161: the walker's step every 6 turns
    if (++frames() >= 6) {
        at(0x0b81) = uint8_t(at(0x0b81) + 1 < 6 ? at(0x0b81) + 1 : 0);
        setWord(0x0b7f, uint16_t(word(0x0b7f) - rom.byte(kWalkerWalk + at(0x0b81))));
        frames() = 0;
    }
    // The floor every two turns, the back wall every turn
    uint8_t half = uint8_t(at(0x0b83) + 3);
    if (half >= 6) {
        half = uint8_t(half - 6);
        hallFront();
    }
    at(0x0b83) = half;
    hallBack();
}

void Story::hallBack()
{
    uint16_t x = word(0x0b86);
    if (x == 0)
        return;
    setWord(0x0b86, --x);
    setWord(0x0229, x);
    if ((x & 7) != 7)
        return;
    // 03:a5f1: the column coming in, to 0bb9 and then to the map
    const int column = backColumn(x);
    for (uint32_t row = 0; row < 28; ++row)
        console_.setRamWord(0x7e0bb9 + row * 2, console_.ramWord(0x7e2e00 + uint32_t(column) * 2 + row * 0x80));
    console_.copyColumnToVram(0x7e0bb9, mapColumn(0x4000, x), 28);
}

void Story::hallFront()
{
    uint16_t x = word(0x0b88);
    if (x == 0)
        return;
    setWord(0x0b7f, uint16_t(word(0x0b7f) + 1));
    // 03:9255: the torches go with the floor, out of sight past 0x100
    for (int k = 0; k < 3; ++k) {
        uint16_t t = uint16_t(word(uint16_t(kTorches + k * 2)) + 1);
        if (t < 0xfff8 && t >= 0x100)
            t = kHidden;
        setWord(uint16_t(kTorches + k * 2), t);
    }
    setWord(0x0b88, --x);
    setWord(0x022d, x);
    if ((x & 7) != 7)
        return;
    const int column = frontColumn(x);
    for (uint32_t row = 0; row < 28; ++row)
        console_.setRamWord(0x7e0bf1 + row * 2, console_.ramWord(0x7e2000 + uint32_t(column) * 2 + row * 0x80));
    console_.copyColumnToVram(0x7e0bf1, mapColumn(0x4800, x), 28);
    // 03:9284: a torch's column coming in: a torch at the left edge
    const int c = frontColumn(x);
    if (c == 0x1a || c == 0x26)
        for (int k = 0; k < 3; ++k)
            if (word(uint16_t(kTorches + k * 2)) == kHidden) {
                setWord(uint16_t(kTorches + k * 2), 0xfff9);
                break;
            }
}

void Story::hallDraw()
{
    const Rom& rom = console_.rom();
    sprites_.startFrame();
    // 03:92e3: the walker
    const uint8_t step = at(0x0b81);
    sprites_.draw(kWalkerDrawing + rom.byte(kWalkerSteps + step),
                  (word(0x0b7f) - rom.byte(kWalkerMoves + step)) & 0xffff, 0x8f, 0, 2, 0);
    // 03:9323: each torch's flame, two 8x8 sprites
    const uint8_t attributes = uint8_t((at(0x0269) << 1) | 0x21);
    for (int k = 0; k < 3; ++k) {
        const uint16_t address = uint16_t(kTorches + k * 2);
        const uint8_t high = at(uint16_t(address + 1));
        if (high != 0 && high != 0xff)
            continue;
        const int tile = 0xa0 + (((address & 0xff) + step) & 7);
        const uint8_t order = uint8_t(((high & 1) << 6) | 4);
        sprites_.addTile(at(address), 0x48, tile, attributes, order);
        sprites_.addTile(at(address), 0x50, tile + 0x10, attributes, order);
    }
    sprites_.endFrame();
    // 03:92b9: the scrolls written at the next frame
    console_.requestScrolls();
}

void Story::hallEnd()
{
    // 03:90c7: to black slowly, then 32 frames
    addFirst([] {}, 2 * 16);
    addFirst([this] { console_.fadeOut(2); });
}

// --- 03:93bc: the princess's pages ---------------------------------------------------

namespace {
constexpr uint32_t kPrincessPages[] = {0x0394ab, 0x039510, 0x03958d};
constexpr int kRoomPreset = 1;   // 02:d0cc's
} // namespace

void Story::princessText()
{
    // 03:aa9b, aa78: the letters black; 03:944c: the room from its colours
    // down to 40/64 of them, a step every 2 frames (its 7 rows of colours
    // take the copy queue two frames: measured in Mesen)
    add([this] {
        loadTextColours(console_);
        textColours(console_, 0x20);
    }, 1);
    for (int level = 0x40; level >= 0x28; --level)
        add([this, level] { princessRoomLight(level); }, 2);
    add([this] { loadTextColours(console_); });
    princessPage(0, true);
    princessPage(1, true);
    princessPage(2, false);
    // 03:93de (03:a2f4): to black, a step every 2 frames, then 32 frames;
    // 03:8056: the song fades, 120 frames (the demo that follows is not done)
    add([this] { console_.fadeOut(2); }, 32);
    add([] {}, 32);
    add([this] { console_.sound.fadeSong(); }, 120);
}

void Story::princessPage(int n, bool fadeOut)
{
    // 03:9405: the letters black, the page written
    add([this] {
        clearText(console_);
        textColours(console_, 0x20);
    }, 1);
    add([this, n] {
        writePage(console_, kPrincessPages[n]);
        sendText(console_, kRoomPreset);
    });
    // 03:9c83: from black to white, two frames a step; then 32 and 210 frames
    for (int darker = 0x20; darker >= 0; --darker)
        add([this, darker] { textColours(console_, darker); }, 2);
    add([] {}, 32);
    add([] {}, 210);
    if (!fadeOut)
        return;
    // 03:9c95: back to black
    for (int darker = 0; darker < 0x20; ++darker)
        add([this, darker] { textColours(console_, darker); }, 2);
}

void Story::princessRoomLight(int level)
{
    // The backgrounds' rows 4-7, her palette, the flames', the hourglass's
    for (int k = 0; k < 4; ++k)
        console_.paletteRowScaled(4 + k, 1 + k, level);
    console_.paletteRowScaled(0x18 + at(0x0265), 3, level);
    console_.paletteRowScaled(0x18 + at(0x0269), 0x17, level);
    console_.paletteRowScaled(0x08 + at(0x026d), 5, level);
}

} // namespace pop1snes
