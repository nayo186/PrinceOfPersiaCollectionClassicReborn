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

#include "core/pop1towns/playRam.h"
#include "core/pop1towns/screen.h"

namespace pop1towns {

class PlayDraw {
public:
    PlayDraw(PlayRam& ram, Screen& screen) : ram_(ram), screen_(screen) {}

    // Draws the frame on the page being written (ram::kWritePage)
    void frame();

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
    void drawPicture(uint16_t si);          // 1000:6b9b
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

    PlayRam& ram_;
    Screen& screen_;
    uint16_t look_ = 0;   // the last tile looked up: its kind and modifier (al, ah)
};

} // namespace pop1towns
