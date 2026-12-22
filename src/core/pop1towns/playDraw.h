#pragma once

// A frame of the FM Towns game drawn as MAIN.COM draws it (1000:56a1): the
// room's tiles, the torches' flames, a list of what moves (the objects, the
// kid, the guard and their swords) in the order that puts each in front of
// or behind the others, each drawn through the mask of what stands in front
// of it, then the front parts of the spikes, the lives and a text. The list's
// entries are written in the game's memory where the original writes them.
// The original only draws again the tiles that changed on each page; here
// the whole room is drawn each time, which gives the same picture. See
// docs/POP1_FMTOWNS.md, "El dibujo de cada cuadro".

#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "core/pop1towns/playRam.h"
#include "core/pop1towns/screen.h"

namespace pop1towns {

// Not the original's: what a frame drew, kept for the smooth motion
// between two steps (the people slid from where they are on the page shown
// to where they are on the page drawn next)
struct DrawnFrame {
    // One entry of the list as it was drawn: its 0x1c bytes, whose it is
    // (ram::kKid, ram::kGuard, or 0 an object) and whether it is a sword
    struct Entry {
        std::array<uint8_t, 0x1c> bytes{};
        uint16_t owner = 0;
        bool sword = false;
    };
    unsigned number = 0;        // the frames drawn counted (0: none kept)
    bool newRoom = false;       // drawn into a room just entered
    uint8_t room = 0;
    Page background;            // the tiles and flames, before the list
    std::vector<Entry> entries; // the list, in its order
    Page after;                 // the page with what is drawn after the list
    std::vector<uint8_t> afterMask;  // its bits that list's drawing changed
};

class PlayDraw {
public:
    PlayDraw(PlayRam& ram, Screen& screen) : ram_(ram), screen_(screen) {}

    // Draws the frame on the page being written (ram::kWritePage); with
    // `kept`, what it drew kept there too
    void frame(DrawnFrame* kept = nullptr);
    // Not the original's: the frame `from` on `target` with its people
    // `fraction` (0 to 1) of the way to where `to` has them (MAIN.COM's
    // memory and the screen's mask are used for drawing: the caller keeps
    // them)
    void between(const DrawnFrame& from, const DrawnFrame& to, double fraction, Page& target);

private:
    Page& page();
    void drawTiles();                       // 1000:5087
    void drawFlames();                      // 1000:50ee
    void addObjects();                      // 1000:5cb9
    void addObject(uint16_t si);            // 1000:5cd9
    void addFloor(uint16_t si, int image);  // 1000:5d53 and on: plates and floors
    void addGate(uint16_t si);              // 1000:5e49
    void addSpikes(uint16_t si);            // 1000:5f11
    bool placeTrap(uint16_t si, int image); // a picture of TRAP.DAT placed by the object (1000:6690)
    void addFlask(uint16_t si, int image);  // 1000:5f6d
    void addSlicer(uint16_t si);            // 1000:5f96
    void addExit(uint16_t si);              // 1000:60ac
    void addMirror(uint16_t si);            // 1000:6018
    void addCharacter(uint16_t si);         // 1000:5753
    void addSword(uint16_t si, uint16_t& di);  // 1000:582c
    void addGlint(uint16_t si);             // 1000:590c
    void addEntry(uint16_t si);             // 1000:6196
    uint16_t insertPlace(uint16_t si);      // 1000:59d2
    bool sameKindAfter(uint16_t di);        // 1000:5a02
    bool otherKindAfter(uint16_t si, uint16_t di);  // 1000:5ac1
    bool placeObject(uint16_t si);          // 1000:6690: false if not seen
    bool objectSeen(uint16_t si, uint8_t room);  // 1000:66e0
    void drawList();                        // 1000:670a
    void drawEntry(uint16_t si);            // 1000:6735
    void maskEntry(uint16_t si);            // 1000:68af
    void maskCell(int column, int row);     // 1000:698b
    void drawPicture(uint16_t si, int pixels = 0);  // 1000:6b9b (ours: `pixels` more to the right)
    void drawSpikeFronts();                 // 1000:6246
    void drawLives();                       // 1000:52c5
    void drawIcons(int count, int byte, int step, uint16_t icon);  // 1000:5342
    void drawText();                        // 1000:540d: the text over the room
    void textBox();                         // 1000:5491
    void textLetters();                     // 1000:5586

    // Small helpers of the original
    bool placeCharacter(uint16_t si);       // 1000:5c13: false if not seen
    void setCorners(uint16_t si);           // 1000:5bda
    void lookTile(uint16_t si);             // 1000:621c: ax into look_
    void move(int dx, int dy);              // 1000:6234, 1000:623d
    void stos(uint16_t& di, uint16_t value);

    // The entry at `si` with `pixels` (0 to 3) more to the right (ours)
    void drawEntryMoved(uint16_t si, int pixels);
    // Where a person's entry is seen: the middle of its pixels and its
    // bottom row (false if it has no picture)
    bool anchor(const DrawnFrame::Entry& entry, double& x, double& y);

    PlayRam& ram_;
    Screen& screen_;
    Page* target_ = nullptr;      // drawn on in place of the page written
    DrawnFrame* kept_ = nullptr;
    // The list's entries of people: whose, and whether the entry is only
    // its sword
    std::map<uint16_t, std::pair<uint16_t, bool>> owners_;
    uint16_t look_ = 0;   // the last tile looked up: its kind and modifier (al, ah)
};

} // namespace pop1towns
