#pragma once

// The drawing of a room of Prince of Persia 2, as 1790:0002 does it when the
// whole room is drawn (DS:610e = 1): its tiles row by row from the bottom
// (1790:0122), each in layers (1790:03dc, 1790:0858) by the function of its
// kind in its area (DS:045e: a table an area, in the overlays); those put
// pieces (PIEC: a picture and where) in a list behind and one in front
// (1170:0008), drawn one after the other (1790:13c2).

#include <array>
#include <cstdint>
#include <vector>

#include "core/pop2dos/canvas.h"
#include "core/pop2dos/custRoom.h"
#include "core/pop2dos/level.h"
#include "core/pop2dos/pictureSet.h"
#include "core/pop2dos/programData.h"

namespace pop2dos {

// The pictures of the rooms: the game's sets (DS:60e6). 0: the prince
// (SHPL 1000, row 15), 1: the things (SHPL 3000, row 14), 4: the area's
// (SHPL 3500 of its .DAT, rows 4-13; the rooftops' 4-14, the final 4-15).
struct RoomPictures {
    PictureSet sets[5];
    std::vector<uint8_t> pieces;   // the area's PIEC 3500: 19 bytes a piece (DS:1090)
    const DatFile* area = nullptr; // the area's .DAT (its rooms' CUST)
};

// What the desert's room 1 shows of the game's state (overlay 3): the spot
// with the mark (DS:2b6a, 1-5: column 2 more), the carving of the door and
// the mark (DS:14a0, 0-2: CUST pictures 15 + it and 18 + it; 2 those of the
// file)
struct DesertSand {
    int target = 0;
    int variant = 2;
};

// A pit of the caverns (tiles 0x17 and 0x18 side by side, overlay 4) as
// the game keeps it while its room shows (DS:2b6c: up to 4, 0x65 bytes
// each): byte 0 its step (bits 0-5), 0x80 someone fell in, 0x40 the
// prince's other way of sinking; then 10 bubbles of 10 bytes (a word: in
// use, its step, its kind, the words y, x and whether it is behind)
struct CavernPool {
    int room = 0;
    int tilepos = -1;   // of its tile 0x17; -1 a free place
    std::array<uint8_t, 0x65> bytes{};
};
using CavernPools = std::array<CavernPool, 4>;

class RoomDrawer {
public:
    RoomDrawer(const Level& level, RoomPictures& pictures, const ProgramData& program);

    // The desert's state the next rooms are drawn with
    void setDesertSand(const DesertSand& sand) { sand_ = sand; }
    // The caverns' pits the next rooms are drawn with (null: none)
    void setCavernPools(const CavernPools* pools) { pools_ = pools; }
    // The prince's rectangle of the last frame when he is in the air
    // (empty: he is not): on the rooftops some of the rooms' own pictures
    // in front go behind him then (3bda:0000)
    void setKidInAir(const Rect& rect) { kidInAir_ = rect; }
    // The prince's rectangle while he holds a gate of the caverns up
    // (frames 0x108-0x10a; empty: he does not): over him, only the gate's
    // bars are drawn again (1790:0984, 3c9e:0774)
    void setKidHoldsGate(const Rect& rect) { kidHoldsGate_ = rect; }

    // Draws room `room` (1 to the level's rooms) on the canvas (its top 192
    // rows)
    void draw(int room, Canvas& canvas);
    // Over the people of the room drawn last: the pieces in front of its
    // tile (`row`, `col`) drawn again inside `rect` (1790:01e4 with
    // 1790:0858, a tile whose front is to be drawn again, DS:6248; during
    // the game only the tiles marked are drawn, over the screen as it was)
    void drawFrontAgain(int row, int col, const Rect& rect, Canvas& canvas);
    // Which of the area's rooms with their own pictures the last room drawn
    // is (its CUST header byte 1), or −1 if it has none
    int custId() const { return hasCust_ ? cust_.id : -1; }
    // The picture of the room's own picture `index` (its SHAP of set 4), or
    // null if it has none
    const Shape* custShape(int index) const;
    // The palette rows of CUST picture `picture` (0: the area's)
    uint16_t custRows(int picture) const;

private:
    // A tile as the area's functions get it (1790:03dc): the layer drawn,
    // where (row -1: the one above the room) and the tile
    struct Tile {
        int8_t layer = 0;
        int8_t col = 0;
        int8_t row = 0;
        uint8_t type = 0;
        Modifier mod;
        uint8_t byte4() const { return uint8_t(mod.low); }
        uint8_t byte5() const { return uint8_t(mod.low >> 8); }
    };
    struct Cell {
        uint8_t type = 0;
        Modifier mod;
    };
    // A piece to draw (the 20 bytes of 1170:0008)
    struct Item {
        uint8_t set = 0;
        int image = 0;
        int resource = 0;     // a CUST room's picture: its SHAP (1790:0bfc)
        uint16_t rows = 0;    // its own palette rows (0: the set's)
        int x = 0, y = 0;
        Rect rect;
        uint8_t op = 0;       // 0 all its pixels, 10 not those of 0
        bool mirrored = false;
        uint8_t order = 0;    // +1: the piece's first byte, a picture's kind (0 first: 1790:1ece)
    };
    enum class List { Back, Front };

    // The clipping rectangle cut to `rect`: false if nothing is left
    bool clipTo(const Rect& rect) { return intersect(rect, clip_, clip_); }

    // The room's neighbours (1790:0026)
    void neighbours();
    // The tile (row, col) of room `room`, `missing` if there is no room
    // (1f9e:03a8)
    Cell cellAt(uint8_t missing, int row, int col, int room);
    // The tile's kind at an index of a room, as the game reads it (also
    // before the room, as it does)
    uint8_t typeAt(int room, int index) const;
    // The tiles around the one drawn (1f9e:08b6, 01ba, 02fe, 07d4)
    void sideColumns();
    void rowAbove();
    void rowBelow();
    void cells();
    // The tile (6b6e, 6b6f) and those around in their layers (1790:01ca)
    void drawTile();
    void drawLayer(int8_t layer);
    void drawFront();
    // The function of the tile's kind in the area
    void drawKind(const Tile& tile);
    // Kinds of tiles next to one (1f9e:04f6, 0584, 06ba, 0738)
    uint8_t typeUp(int row, int col) const;
    uint8_t typeUpRight(int row, int col) const;
    uint8_t typeLeft(int row, int col) const;
    uint8_t typeRight(int row, int col) const;
    uint8_t typeDown(int row, int col) const;

    // A piece in a list (1170:0008): part `part` (0-2) of piece `piece`,
    // with picture `image` (−2: the piece's own), in the set the adder
    // chooses. False if it is outside the clipping rectangle
    bool add(List list, uint8_t set, int part, uint8_t mirrored, uint8_t op, int row, int col, int image, int piece);
    // The game's adders: 1170:0124 (behind, part 0), 019c (behind, part 1,
    // not with picture 0), 0220 (in front, part 1), 0330 (in front, part 2;
    // the things' set for pieces 10 and 60, the prince's for 22)
    bool addBack(uint8_t mirrored, uint8_t op, int row, int col, int image, int piece);
    bool addBack2(uint8_t mirrored, uint8_t op, int row, int col, int image, int piece);
    bool addFront(uint8_t mirrored, uint8_t op, int row, int col, int image, int piece);
    bool addFront3(uint8_t mirrored, uint8_t op, int row, int col, int image, int piece);
    // As the piece 0x3b the caverns' pits fill in before adding it (part 1:
    // their picture and where), behind (019c) or in front (0220)
    bool addPlaced(List list, uint8_t op, int row, int col, int image, int dx, int dy);
    // Where a column's left side and a row's floor are (DS:0d26, 0d40; −1
    // the one before)
    int columnX(int col) const { return program_.word(0x0d26 + col * 2); }
    int rowFloor(int row) const { return program_.word(0x0d40 + row * 2); }
    // A rectangle of the program's data (DS:offset: top, left, bottom, right)
    Rect rectAt(int offset) const;
    // Whether the clipping rectangle is wholly inside a torch's flame (the
    // rectangle at DS:`flame` moved to the tile): then only the flame is
    // drawn again
    bool insideFlame(const Tile& tile, int flame) const;
    // A piece's word (offset in its 19 bytes), which some functions change
    void setPieceWord(int piece, int offset, int value);
    int pieceWord(int piece, int offset) const;
    // Picture `image` of the area's set: its height (0 if none)
    int pictureHeight(int image);

    // Draws a list's pieces, each inside its rectangle (2129:4c34)
    void paint(const std::vector<Item>& list, Canvas& canvas);
    // Whether a tile is drawn in this layer (behind: 0, 5 or 11; in front:
    // 1) when the room has its own pictures: the modifier's bits 14-15
    // (1790:03dc, 0858)
    bool custLayer(const Modifier& mod, int layer) const;
    // The room's own pictures of a layer (1790:0624): behind those of 0, 5
    // and 11, in front the others
    void addCust(int layer);
    // One of them, if it is of this layer (1790:0712), inside its part shown
    // and the place drawn
    void addCustPicture(const CustPicture& picture, int layer);
    // Picture `index` of the room's own, or null if it has not so many
    CustPicture* custPicture(int index);
    // 14b3:007a: a picture moved to a tile's place (14b3:0108), in the
    // tile's layer
    void addCustAtTile(const Tile& tile, CustPicture picture);
    // 2129:50ec on a picture: moves it with its part shown
    static void moveCust(CustPicture& picture, int dy, int dx);
    // Its part shown: all of its picture where it is now (2129:13b3)
    void custWhole(CustPicture& picture);

    // The tiles that place the room's own pictures (custTiles.cpp): the
    // desert's (overlay 3), the rooftops' (2) and the final level's (8)
    // tables, and some of the caverns' and the temple's
    void desertKind(const Tile& tile);
    void rooftopKind(const Tile& tile);
    void finalKind(const Tile& tile);
    void desertKind4(const Tile& tile);                  // 2bda:05c2
    void rooftopKind37(Tile tile);                       // 2bda:073c
    void rooftopKind38(const Tile& tile);                // 2bda:0976
    void finalKind31(const Tile& tile);                  // 2bda:15e8
    void finalPiece(const Tile& tile, int pictures, int add, int places, int layers);   // 2bda:1898, 1aca
    void cavernKind18(const Tile& tile);                 // 2fcd:012a (overlay 11)
    void cavernKind27(const Tile& tile);                 // 2fcd:06ee (overlay 11)
    void cavernKind44(const Tile& tile);                 // 2fcd:0610 (overlay 12)
    void templeKind43(const Tile& tile);                 // 2fcd:0486 (overlay 13)

    // The kinds of tiles the game groups (1790:290a, 28d4)
    static bool isWallLike(uint8_t type);
    static bool isOpen(uint8_t type);

    // The kinds every area has: the loose floor (1790:2394) and kind 22
    // (1790:2788)
    void drawLooseFloor(const Tile& tile);
    void drawKind22(const Tile& tile);
    // The gates (kinds 12 and 13) of the ruins and the temple (overlay 5,
    // segment 2c20; ruinTiles.cpp)
    void gateKind(const Tile& tile, int piece);

    // The caverns' functions (overlay 4, segment 2c9e; cavernTiles.cpp),
    // by kind of tile, and those they share
    void cavernKind(const Tile& tile);
    void cavernEmpty(Tile tile);                    // 0: 2c9e:105e
    void cavernFloor(const Tile& tile);             // 1: 04c6
    void cavernKind2(const Tile& tile);             // 2: 11a4
    void cavernKind3(const Tile& tile);             // 3: 0e18
    void cavernKind4(const Tile& tile);             // 4: 05b4
    void cavernKind8(const Tile& tile);             // 8: 0da0
    void cavernKind9(Tile tile);                    // 9: 0dd2
    void cavernKind11(const Tile& tile);            // 11: 0c10
    void cavernKind14(const Tile& tile);            // 14: 0fbc
    void cavernKind16(const Tile& tile, int piece); // 16, 17: 01e2, 023c
    void cavernKind19(const Tile& tile);            // 19: 12a8
    void cavernWall(const Tile& tile);              // 20: 0002
    void cavernKind23(const Tile& tile, int side);  // 23, 24: 080e, 090c
    const uint8_t* cavernPool(int row, int col) const;   // 2bda:0844
    void cavernPoolParts(const Tile& tile, int side, const uint8_t* pool);   // 2c9e:0a04
    void cavernKind33(const Tile& tile, int image, int piece);   // 33, 35: 029c, 033e
    void cavernKind34(const Tile& tile);            // 34: 0eb4
    void cavernKind36(const Tile& tile);            // 36: 018a
    void cavernMarks(const Tile& tile);             // 2c9e:0136
    void cavernTopThing(const Tile& tile);          // 2c9e:1216
    void cavernHanging(const Tile& tile);           // 2c9e:03e0
    void cavernBars(const Tile& tile);              // 2c9e:0686
    void cavernLayerPiece(const Tile& tile, int piece);   // 2c9e:0fe2

    // The ruins' functions (overlay 6, segment 2c80; ruinTiles.cpp), by
    // kind of tile, and those they share
    void ruinKind(const Tile& tile);
    void ruinEmpty(const Tile& tile);                         // 0: 2c80:0f42
    void ruinFloor(const Tile& tile);                         // 1, 15: 086e
    void ruinPiece(const Tile& tile, int piece, int frontImage, int image);   // 3, 21: 0db2, 0266
    void ruinKind4(const Tile& tile);                         // 4: 0900
    void ruinKind5(const Tile& tile, int frontImage, int image);   // 5, 6: 0d06, 0c5a
    void ruinKind7(const Tile& tile);                         // 7: 02e6
    void ruinBehind(const Tile& tile, int piece);             // 8, 9: 0b8c, 0bf4
    void ruinKind11(const Tile& tile);                        // 11: 0a72
    void ruinKind14(const Tile& tile);                        // 14: 0e44
    void ruinKind16(const Tile& tile);                        // 16: 03f4
    void ruinKind17(const Tile& tile);                        // 17: 04a6
    void ruinWall(const Tile& tile);                          // 20: 01cc
    void ruinBackground(const Tile& tile);                    // 2c80:0002
    void ruinMarks(const Tile& tile);                         // 2c80:06e4
    void ruinHanging(const Tile& tile);                       // 2c80:0986
    void ruinKind17Hanging(const Tile& tile);                 // 2c80:05a0
    void ruinPieceE(const Tile& tile);                        // 2c80:0ec0
    bool ruinOpenAbove(int row, int col) const;               // 1790:2cbc

    // The temple's functions (overlay 7, segment 2d56; templeTiles.cpp), by
    // kind of tile, and those they share
    void templeKind(const Tile& tile);
    void templeEmpty(const Tile& tile);                  // 0: 2d56:0d24
    void templeFloor(const Tile& tile);                  // 1: 05b2
    void templeKind2(const Tile& tile);                  // 2: 0d8a
    void templeKind3(const Tile& tile);                  // 3: 0b6e
    void templeKind4(const Tile& tile);                  // 4: 06de
    void templeKind5(const Tile& tile);                  // 5: 0ace
    void templeKind6(const Tile& tile);                  // 6: 0a16
    void templeBehind(const Tile& tile, int piece);      // 8, 9: 0932, 09a4
    void templeKind11(const Tile& tile);                 // 11: 082a
    void templeKind14(const Tile& tile);                 // 14: 0c8a
    void templeKind16(const Tile& tile, int piece);      // 16, 17: 0350, 03e0
    void templeTorch(const Tile& tile);                  // 19 (and 32): 0e1a
    void templeWall(const Tile& tile);                   // 20, 25: 01dc
    void templeKind26(const Tile& tile);                 // 26: 0ee6
    void templeBackground(const Tile& tile);             // 2d56:000a
    void templeFloorEdge(const Tile& tile);              // 2d56:0656
    void templePieceE(const Tile& tile);                 // 2d56:0cc0
    void templeHanging(const Tile& tile);                // 2d56:047e

    const Level& level_;
    RoomPictures& pictures_;
    const ProgramData& program_;
    Rect roomRect_;                 // the room's part of the screen (DS:097e)
    std::vector<uint8_t> pieces_;   // the game changes some pieces as it draws

    // What the game keeps while it draws (DS)
    int8_t row_ = 0;             // 6b6e
    int8_t col_ = 0;             // 6b6f
    uint8_t room_ = 0;           // 5cde
    uint8_t left_ = 0, right_ = 0, up_ = 0, down_ = 0;            // 5cdf-5ce2
    uint8_t upLeft_ = 0, upRight_ = 0, downLeft_ = 0, downRight_ = 0;   // 5ce3-5ce6
    uint8_t pointed_ = 0;        // the room of DS:613c (1f9e:0008)
    Cell cell_, leftCell_, rightCell_;     // 6b72/5cf0, 618e, 6194
    Cell leftColumn_[3], rightColumn_[3];  // 5cf4, 619a
    Cell above_[11], below_[11];           // 6148, 61aa
    Rect clip_;                  // 60de
    bool whole_ = true;                     // DS:610e the whole room is being drawn
    bool hasCust_ = false;       // the room's own pictures (DS:1ac)
    CustRoom cust_;
    std::vector<Item> back_, front_;
    DesertSand sand_;
    const CavernPools* pools_ = nullptr;
    Rect kidInAir_;
    Rect kidHoldsGate_;
};

} // namespace pop2dos
