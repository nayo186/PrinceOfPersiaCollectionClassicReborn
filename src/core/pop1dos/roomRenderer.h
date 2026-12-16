#pragma once

// Drawing a room of a level, as draw_room (1000:a1f1) and the draw_tile_*
// functions of PRINCE.EXE do it: every part of every tile goes into the back
// or the front table, and the tables are then drawn in the original's order
// (draw_tables, 1000:bcb7). Each frame of the game, the tiles marked for
// redrawing are drawn again over the room, with the people among them in the
// middle table (draw_game_frame, 1000:0aa3).

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/pop1dos/level.h"
#include "core/pop1dos/levelGraphics.h"
#include "core/pop1dos/princeExe.h"
#include "platform/indexedFrame.h"

namespace pop1dos {

// Where the prince is: a gate's front is drawn over him when he stands
// under it (draw_tile_fore, 1000:ade1). Room 0: nowhere.
struct PrinceTile {
    int room = 0;
    int row = 0;
    int col = 0;
};

// Draws room `room` (1-24) of `level` into `frame`, with the graphics
// already loaded. The frame's pixels are cleared first.
void drawRoom(const PrinceExe& exe, const Level& level, int room, const LevelGraphics& graphics,
              platform::IndexedFrame& frame, const PrinceTile& prince = PrinceTile());

// Which parts of each tile (0-29) of the drawn room to draw again, and for
// how many more frames (the original's redraw_frames_* arrays).
struct RedrawMarks {
    std::array<uint8_t, 30> full{};         // the whole tile (DS:4260)
    std::array<uint8_t, 30> anim{};         // its moving parts (DS:36a8)
    std::array<uint8_t, 30> other{};        // its parts over someone behind it (DS:45de)
    std::array<uint8_t, 30> floorOverlay{}; // the floor's edge over someone climbing (DS:4e18)
    std::array<uint8_t, 30> fore{};         // its front parts (DS:60ee)
    std::array<uint8_t, 30> objects{};      // the objects at it (DS:3680; 0xFF: also those of the tile before)
    std::array<uint8_t, 10> above{};        // the bottom row of the room above (DS:4e62)
};

// Someone or something drawn among the tiles (an entry of objtable, DS:5d9c).
struct SceneObject {
    // An image for the middle table, as draw_objtable_item (1000:c196) gives it
    struct Part {
        int set = 0;
        int id = 0;            // 1 = the set's first image
        int xh = 0;
        int xl = 0;
        int ybottom = 0;
        int blit = 0x10;
        int direction = -1;    // 0: looking right (the people's images are mirrored)
        ClipRect clip;
    };
    int tilepos = 30;          // drawn with this tile (30: before the tiles)
    int type = 0;              // 0 the prince, 1 his shadow, 2 a guard...
    int y = 0;                 // to sort the objects of a tile
    // Not the original's (the smooth motion): who it belongs to, to find it
    // again in the next frame (1 the prince, 2 the guard, 3 the mirror
    // image, 100 + n the falling floor n; 0 none)
    int owner = 0;
    std::vector<Part> parts;
};

// Draws over `frame` (a room already drawn) the marked tiles of `room` and the
// objects, then clears the marks used. `kidFrame` is the prince's frame (the
// floor's edge while he climbs depends on it).
void redrawRoom(const PrinceExe& exe, const Level& level, int room, const LevelGraphics& graphics,
                RedrawMarks& marks, const std::vector<SceneObject>& objects, int kidFrame,
                platform::IndexedFrame& frame, const PrinceTile& prince = PrinceTile());

// An image a cutscene puts in one of the tables (add_backtable 1000:b0e3,
// add_midtable 1000:b206, add_foretable 1000:b174)
struct TableImage {
    enum class Table { Back, Mid, Fore };
    Table table = Table::Back;
    int set = 0;
    int id = 0;            // 1 = the set's first image
    int xh = 0;
    int xl = 0;
    int ybottom = 0;
    int blit = 0x10;
};

// Draws over `frame` what a frame of a cutscene draws (1000:2a9e): the
// people (objects at tile 30), then `images`, through the three tables.
void drawCutscene(const PrinceExe& exe, const LevelGraphics& graphics, const std::vector<SceneObject>& objects,
                  const std::vector<TableImage>& images, platform::IndexedFrame& frame);

} // namespace pop1dos
