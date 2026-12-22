#pragma once

// The ending, as the ROM plays it after Jaffar's defeat and the princess's
// last scene (01:f3d3 calls 03:aba8): three pictures of the palace that
// melt into each other under the rising text (03:abcf); the journey again,
// the levels played by themselves and closed in a window (03:af64); the
// names over the sunset, an elephant walking, until a button (03:b3d5). Each part is added to the script as
// steps; the levels of the journey are played by the game (the hook).

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/pop1snes/console.h"
#include "core/pop1snes/script.h"
#include "core/pop1snes/sprites.h"

namespace pop1snes {

class Ending {
public:
    // `playLevel(level)`: the game plays that level (from 0) by itself
    // ($0456 = ff) until its moves end, the script waiting meanwhile
    Ending(Console& console, Script& script, Sprites& sprites, std::function<void(int)> playLevel)
        : console_(console), script_(script), sprites_(sprites), playLevel_(std::move(playLevel)) {}

    // Adds the ending's parts to the script
    void start();
    // Adds only its last part, the names over the sunset (to test it)
    void startCredits();
    // A button newly pressed this frame ($0280: the names' end waits for one)
    void press() { pressed_ = true; }

private:
    void add(std::function<void()> action, int frames = 0) { script_.add(std::move(action), frames); }
    void addFirst(std::function<void()> action, int frames = 0) { script_.addFirst(std::move(action), frames); }

    // --- The palace's pictures and the story's end (03:abcf)
    void palaceScene();
    void palaceSetUp();       // 03:abcf up to its pictures
    void sendPicture(bool first);    // 03:b78a
    void scrollIn(int value); // 03:ac7f: a step of BG1 and BG2 down
    void textTurn();          // 03:acaa: a frame, while lines are left
    void textScroll();        // 03:accf: the text a point up every 8 frames
    void writeLine(int row, uint32_t from);   // 03:c045 as 03:ad38 calls it
    void writeLine(int row, const std::vector<uint8_t>& letters);
    // Ours: the text's lines in the translation (each with a blank one
    // after it, as the ROM's, and as many blank ones at the end); empty
    // without it
    void translateText();
    std::vector<std::u32string> lines_;
    // Ours: the names' text (03:b862) with the translation's headings, in
    // the small letters (0x10 and a code: a letter of ours, core/pop1snes/
    // letters); empty without it
    void translateNames();
    std::vector<uint8_t> names_;
    uint8_t nameByte(uint32_t at) const;
    void japaneseLine(int queued);   // 03:ae87: the Japanese ROM's line (2 rows)
    void pictureFade();       // 03:ad6d: the pictures melted into each other
    void pictureLevels(int level);   // 03:aec5

    // --- The journey (03:af64)
    enum class Shape { Circle, Square, Kite, Hexagon };
    void journey();
    // 03:b027 / b0b0 / b166 / b24d: the level's picture closed into the
    // shape round (x, y), smaller every frame; `fade`: then to black
    void closeIn(Shape shape, int x, int y, bool fade);
    void drawShape(Shape shape, int size, int x, int y);   // 03:b0f9, b1b9, b296; 02:c67a
    void windowOn();          // 03:b357: window 2 a line each (HDMA 2), the layers' windows (HDMA 3)
    // 03:c4eb: the points turned by `angle` (256 a turn) round (x, y)
    void turnPoints(int angle, int x, int y);
    void fillPolygon();       // 03:c2d7: the points' shape, line by line, into the table
    // 03:c36a / 03:c3ef: one side of it, from the top point on, walking the
    // points forward (the left side) or back (the right)
    void polygonSide(int from, int bottom, bool left);
    void fillCircle(int radius, int x, int y);   // 02:c67a
    void sendTable(bool emptyWhereEqual);        // 03:b073 / 03:b343

    // --- The names over the sunset (03:b3d5)
    void credits();
    void creditsPass();       // 03:b461: 6 steps, then (the names over) a button?
    void creditsStep(int k);  // 03:b48f: a frame's wait, 03:b4ab, 03:b663
    void creditsScroll();     // 03:b4ab: the elephant's frame; the names a point up
    void creditsLine();       // 03:b4fe: the next line of names, on the row below the screen
    void bigLetter(int c, int rows, uint32_t& place);   // 03:b58e / 03:b5e2
    void creditsDraw();       // 03:b663: the elephant, the scrolls, the row sent, the wave
    void setWave(uint32_t table);   // 03:b71a / 03:b74e: BG1's scroll a line each (HDMA 7)

    Console& console_;
    Script& script_;
    Sprites& sprites_;
    bool pressed_ = false;
    // BG1's scroll of each line, from a table of bank 00 (twice 112 lines)
    std::array<uint16_t, 224> wave_{};
    // The shape's points ($0c7f: x and y words; $0c75 the count)
    std::vector<std::array<int16_t, 2>> points_;
    // The window's ends a line ($7f:f574, low byte left, high right), and
    // what the HDMA sends ($7f:f3b4: the console's lineWindow2)
    std::array<uint16_t, 224> table_{};
    std::array<uint16_t, 224> window2_{};
    std::function<void(int)> playLevel_;
    uint8_t& at(uint16_t address) { return *console_.ram(address); }
    uint16_t word(uint16_t address) { return console_.ramWord(0x7e0000 + address); }
    void setWord(uint16_t address, uint16_t v) { console_.setRamWord(0x7e0000 + address, v); }
};

} // namespace pop1snes
