#include "core/pop1dos/roomRenderer.h"

#include "core/pop1dos/imageSet.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace pop1dos {

namespace {

// ---- Tables of PRINCE.EXE (data segment) --------------------------------
constexpr uint16_t kTblLine = 0x2386;           // 3 words: first tile of each row (0, 10, 20)
constexpr uint16_t kXBump = 0x25D6;             // words: x of each column in 8-pixel units, from column -1
constexpr uint16_t kTileTable = 0x26AE;         // 31 tiles x 12 bytes (fields below)
constexpr uint16_t kLooseFramBase = 0x2822;     // loose floor frames: base, left, bottom (12 each)
constexpr uint16_t kLooseFramLeft = 0x282E;
constexpr uint16_t kLooseFramBottom = 0x283A;
constexpr uint16_t kChomperFrame = 0x2852;      // chomper: frame number from its modifier
constexpr uint16_t kChomperBottom = 0x285A;
constexpr uint16_t kChomperBack = 0x2860;
constexpr uint16_t kChomperBottomY = 0x2866;
constexpr uint16_t kChomperFore = 0x286C;
constexpr uint16_t kSpikesBase = 0x2872;        // spikes: base, right, fore (10 each)
constexpr uint16_t kSpikesRight = 0x287C;
constexpr uint16_t kSpikesFore = 0x2886;
constexpr uint16_t kGateTopFrames = 0x2890;     // 8
constexpr uint16_t kGateBottomFrames = 0x2898;  // 8
constexpr uint16_t kDoortopFramBottom = 0x28A0; // 4
constexpr uint16_t kDoortopFramTop = 0x28A4;    // 4
constexpr uint16_t kBlueline = 0x28A8;          // 4
constexpr uint16_t kBluelineY = 0x28AC;         // 4, signed
constexpr uint16_t kFloorRightPalace = 0x28B0;  // 4
constexpr uint16_t kWallBottom = 0x28B4;        // 4
constexpr uint16_t kWallFore = 0x28B8;          // 4
constexpr uint16_t kPotionBubbles = 0x28BC;     // 16
constexpr uint16_t kRightMarkY = 0x28FE;        // words
constexpr uint16_t kLeftMarkY = 0x2908;         // words
constexpr uint16_t kFloorLeftOverlay = 0x286A;  // words, by the prince's frame (climbing)
constexpr uint16_t kChtabFlipClip = 0x269A;     // 10 bytes: the set's images are people (flip, clip, x * 320 / 280)

// Fields of the tile table
enum TileField {
    kBaseId = 0, kFloorLeft = 1, kBaseY = 2, kRightId = 3, kFloorRight = 4, kRightY = 5,
    kStripeId = 6, kToprightId = 7, kBottomId = 8, kForeId = 9, kForeX = 10, kForeY = 11,
};

constexpr int kSetFlames = 1;
constexpr int kSetEnvironment = 6;
constexpr int kSetWall = 7;

// Blitters
constexpr int kBlitCopy = 0x00;
constexpr int kBlitOr = 0x02;
constexpr int kBlitBlack = 0x09;
constexpr int kBlitTransparent = 0x10;
constexpr int kBlitMono = 0x40;

// An entry of the middle table (16 bytes in the original, DS:3f34)
struct MidEntry {
    int xh;
    int xl;
    int y;          // top of the image
    int set;
    int image;      // index in the set
    int blit;       // with 0x80 when the image is mirrored
    ClipRect clip;
};

// An entry of the back or front table (7 bytes in the original)
struct TableEntry {
    int xh;
    int xl;
    int y;          // top of the image
    int set;
    int image;      // index in the set (the original keeps id - 1)
    int blit;
};

// An entry of the wipe table (add_wipetable, 1000:b320): a rectangle of
// one colour, drawn before the back table (layer 0) or the front one (1)
struct WipeEntry {
    int xh;
    int bottom;     // the row below it
    int height;
    int width;      // in bytes of 8 pixels
    int colour;
    int layer;
};

struct TileAndModifier {
    uint8_t tile = 0;
    uint8_t modifier = 0;
};

class RoomDrawer {
public:
    RoomDrawer(const PrinceExe& exe, const Level& level, const LevelGraphics& graphics, const PrinceTile& prince)
        : exe_(exe), level_(level), graphics_(graphics), prince_(prince)
    {
    }

    void draw(int room, platform::IndexedFrame& frame)
    {
        drawnRoom_ = room;
        make_wall_colours(room);
        load_room_links();
        draw_room();
        frame.pixels.fill(0);
        draw_tables(frame);
    }

    // What draw_game_frame (1000:0aa3) draws over the room each frame: the
    // tiles marked for redrawing (redraw_needed_tiles, 1000:bbd2) with the
    // people and objects among them, then the three tables
    void redraw(int room, RedrawMarks& marks, const std::vector<SceneObject>& objects, int kidFrame,
                platform::IndexedFrame& frame)
    {
        marks_ = &marks;
        objects_ = &objects;
        kidFrame_ = kidFrame;
        drawnRoom_ = room;
        make_wall_colours(room);
        load_room_links();
        load_leftroom();
        draw_objtable_items_at_tile(30);
        for (drawnRow_ = 2; drawnRow_ >= 0; --drawnRow_) {
            load_rowbelow();
            drawMainY_ = drawnRow_ * 63 + 62;
            drawBottomY_ = drawnRow_ * 63 + 65;
            for (drawnCol_ = 0; drawnCol_ < 10; ++drawnCol_) {
                load_curr_and_left_tile();
                redraw_needed(exe_.word(uint16_t(kTblLine + drawnRow_ * 2)) + drawnCol_);
            }
        }
        // The bottom row of the room above
        const int roomHere = drawnRoom_;
        drawnRoom_ = roomA_;
        load_room_links();
        load_leftroom();
        drawnRow_ = 2;
        load_rowbelow();
        for (drawnCol_ = 0; drawnCol_ < 10; ++drawnCol_) {
            load_curr_and_left_tile();
            drawMainY_ = -1;
            drawBottomY_ = 2;
            redraw_needed_above(drawnCol_);
        }
        drawnRoom_ = roomHere;
        load_room_links();
        draw_objtable_items_at_tile(-1);
        draw_tables(frame);
        marks_ = nullptr;
        objects_ = nullptr;
    }

    // A frame of a cutscene (1000:2a9e): no room, only the people and the
    // images given
    void cutscene(const std::vector<SceneObject>& objects, const std::vector<TableImage>& images,
                  platform::IndexedFrame& frame)
    {
        objects_ = &objects;
        draw_objtable_items_at_tile(30);
        for (const TableImage& image : images) {
            switch (image.table) {
            case TableImage::Table::Back:
                add_backtable(image.set, image.id, image.xh, image.xl, image.ybottom, image.blit);
                break;
            case TableImage::Table::Mid:
                add_midtable(image.set, image.id, image.xh, image.xl, image.ybottom, image.blit, -1, ClipRect{});
                break;
            case TableImage::Table::Fore:
                add_foretable(image.set, image.id, image.xh, image.xl, image.ybottom, image.blit);
                break;
            }
        }
        draw_tables(frame);
        objects_ = nullptr;
    }

private:
    // ---- Reading the tables of PRINCE.EXE ----
    int tileField(int tile, TileField field) const
    {
        const uint16_t at = uint16_t(kTileTable + tile * 12 + field);
        // The positions are signed; the image numbers are not
        if (field == kBaseY || field == kRightY || field == kForeX || field == kForeY)
            return exe_.signedByte(at);
        return exe_.byte(at);
    }
    int tableByte(uint16_t table, int index) const { return exe_.byte(uint16_t(table + index)); }
    int tableSignedByte(uint16_t table, int index) const { return exe_.signedByte(uint16_t(table + index)); }
    bool isPalace() const { return graphics_.levelType != 0; }
    // How a wall joins the walls beside it (set by alter_tile, 1000:ba5a);
    // in CGA and Hercules alter_tile gives every wall 3, the only piece its files have
    int wallVariant() const { return cgaLike(graphicsMode()) ? 3 : currModifier_ & 0x7F; }

    // ---- The tables of things to draw ----
    // add_backtable (1000:b0e3) / add_foretable (1000:b174): nothing for image 0;
    // the y given is the bottom of the image
    bool addTable(std::vector<TableEntry>& table, int set, int id, int xh, int xl, int ybottom, int blit)
    {
        if (id == 0)
            return false;
        const std::vector<Image>& images = graphics_.sets[set].images;
        // An image the set does not have has height 0 (the original reads it
        // from a null pointer, where the data segment holds zeros)
        const int height = size_t(id - 1) < images.size() ? images[id - 1].height : 0;
        table.push_back(TableEntry{xh, xl, ybottom - height + 1, set, id - 1, blit});
        return true;
    }
    bool add_backtable(int set, int id, int xh, int xl, int ybottom, int blit)
    {
        return addTable(backTable_, set, id, xh, xl, ybottom, blit);
    }
    bool add_foretable(int set, int id, int xh, int xl, int ybottom, int blit)
    {
        return addTable(foreTable_, set, id, xh, xl, ybottom, blit);
    }
    // add_midtable (1000:b206): the images of the people's sets are mirrored
    // when they look right (direction 0)
    bool add_midtable(int set, int id, int xh, int xl, int ybottom, int blit, int direction, const ClipRect& clip)
    {
        if (id == 0)
            return false;
        const std::vector<Image>& images = graphics_.sets[set].images;
        const int height = size_t(id - 1) < images.size() ? images[id - 1].height : 0;
        if (direction == 0 && exe_.byte(uint16_t(kChtabFlipClip + set)) != 0)
            blit = (blit - 0x80) & 0xFF;
        midTable_.push_back(MidEntry{xh, xl, ybottom - height + 1, set, id - 1, blit, clip});
        return true;
    }
    // ptr_add_table (DS:28f2): the table the parts of a tile go to; usually
    // the back one
    enum class Table { Back, Mid, Fore };
    bool ptr_add_table(int set, int id, int xh, int xl, int ybottom, int blit)
    {
        switch (ptrTable_) {
        case Table::Mid:
            // The scenery's sets are not people's: no mirror, no clip
            return add_midtable(set, id, xh, xl, ybottom, blit, -1, ClipRect{});
        case Table::Fore:
            return addTable(foreTable_, set, id, xh, xl, ybottom, blit);
        case Table::Back:
            break;
        }
        return addTable(backTable_, set, id, xh, xl, ybottom, blit);
    }

    void drawEntry(const TableEntry& entry, platform::IndexedFrame& frame) const
    {
        drawImage(graphics_.sets[entry.set], size_t(entry.image), entry.xh * 8 + entry.xl, entry.y, entry.blit, frame);
    }

    // draw_mid (1000:b4d8): x in the people's units (280 to the screen's
    // 320) for their sets, which also keep to their clip rectangle
    void drawMidEntry(const MidEntry& entry, platform::IndexedFrame& frame) const
    {
        const ImageSet& set = graphics_.sets[entry.set];
        int x = entry.xh * 8 + entry.xl;
        ClipRect clip;
        if (exe_.byte(uint16_t(kChtabFlipClip + entry.set)) != 0) {
            clip = entry.clip;
            if (entry.set != 0)
                x = int(int32_t(x) * 320 / 280);
        }
        const bool flipped = (entry.blit & 0x80) != 0;
        if (flipped && size_t(entry.image) < set.images.size())
            x -= set.images[size_t(entry.image)].width;
        drawImage(set, size_t(entry.image), x, entry.y, entry.blit & 0x7F, flipped, clip, frame);
    }

    // add_wipetable (1000:b320)
    void add_wipetable(int colour, int width, int height, int ybottom, int xh, int layer)
    {
        wipeTable_.push_back(WipeEntry{xh, ybottom + 1, height, width, colour, layer});
    }

    // 1000:b7fc: a wipe's rectangle filled with its colour
    void drawWipes(int layer, platform::IndexedFrame& frame) const
    {
        for (const WipeEntry& wipe : wipeTable_) {
            if (wipe.layer != layer)
                continue;
            const int left = std::max(0, wipe.xh * 8);
            const int right = std::min(platform::IndexedFrame::kWidth, (wipe.xh + wipe.width) * 8);
            const int top = std::max(0, wipe.bottom - wipe.height);
            const int bottom = std::min(platform::IndexedFrame::kHeight, wipe.bottom);
            for (int y = top; y < bottom; ++y)
                for (int x = left; x < right; ++x)
                    frame.pixels[size_t(y * platform::IndexedFrame::kWidth + x)] = uint8_t(wipe.colour);
        }
    }

    // draw_tables (1000:bcb7): the wipes behind, back table, middle table,
    // the wipes in front, front table
    void draw_tables(platform::IndexedFrame& frame) const
    {
        drawWipes(0, frame);
        for (const TableEntry& entry : backTable_)
            drawEntry(entry, frame);
        for (const MidEntry& entry : midTable_)
            drawMidEntry(entry, frame);
        drawWipes(1, frame);
        for (const TableEntry& entry : foreTable_)
            drawEntry(entry, frame);
    }

    // 1000:18fe: the colours of the palace's wall stones in this room, random
    // but always the same (the seed is the room): 3 rows of tiles, 4 lines
    // of stones, 11 stones; colours 0x66-0x69 and 0x61-0x64 by turns, never
    // the same twice running
    void make_wall_colours(int room)
    {
        if (!isPalace())
            return;
        const uint32_t savedSeed = randomSeed_;
        randomSeed_ = uint32_t(int32_t(room));
        prandom(1);
        for (int row = 0; row < 3; ++row) {
            for (int line = 0; line < 4; ++line) {
                const int base = line % 2 == 0 ? 0x66 : 0x61;
                int last = -1;
                for (int stone = 0; stone < 11; ++stone) {
                    int colour;
                    do {
                        colour = base + prandom(3);
                    } while (colour == last);
                    wallColours_[size_t(row)][size_t(line)][size_t(stone)] = uint8_t(colour);
                    last = colour;
                }
            }
        }
        randomSeed_ = savedSeed;
    }

    // ---- Redrawing (draw_game_frame) ----
    // redraw_needed (1000:a2dd): what is marked of this tile; each mark
    // counts the frames still to redraw
    void redraw_needed(int tilepos)
    {
        RedrawMarks& marks = *marks_;
        if (marks.full[tilepos] != 0) {
            --marks.full[tilepos];
            draw_tile();
        } else if (marks.anim[tilepos] != 0) {
            --marks.anim[tilepos];
            draw_tile_anim_topright();
            draw_tile_anim_right();
            draw_tile_anim();
        }
        if (marks.other[tilepos] != 0) {
            --marks.other[tilepos];
            draw_other_overlay();
        } else if (marks.floorOverlay[tilepos] != 0) {
            --marks.floorOverlay[tilepos];
            draw_floor_overlay();
        }
        if (marks.objects[tilepos] != 0) {
            if (marks.objects[tilepos] == 0xFF)
                draw_objtable_items_at_tile(tilepos - 1);
            draw_objtable_items_at_tile(tilepos);
            marks.objects[tilepos] = 0;
        }
        if (marks.fore[tilepos] != 0) {
            --marks.fore[tilepos];
            draw_tile_fore();
        }
    }

    // redraw_needed_above (1000:a38d): a tile of the bottom row of the room above
    void redraw_needed_above(int col)
    {
        RedrawMarks& marks = *marks_;
        if (marks.above[col] == 0)
            return;
        --marks.above[col];
        draw_tile_floorright();
        draw_tile_anim_topright();
        draw_tile_right();
        draw_tile_bottom(true);
        draw_loose(true);
        draw_tile_fore();
    }

    // draw_floor_overlay (1000:bf06): while the prince climbs, the floor's
    // edge in front of him
    void draw_floor_overlay()
    {
        if (tileLeft_ != kEmpty)
            return;
        if (currTile_ == kFloor || currTile_ == kPillar || currTile_ == kStuck || currTile_ == kTorch) {
            add_midtable(kSetEnvironment, exe_.word(uint16_t(kFloorLeftOverlay + kidFrame_ * 2)), drawXh_, 0,
                         (currTile_ == kStuck ? 1 : 0) + drawMainY_, kBlitTransparent, -1, ClipRect{});
            ptrTable_ = Table::Mid;
            draw_tile_bottom(false);
            ptrTable_ = Table::Back;
        } else {
            draw_other_overlay();
        }
    }

    // draw_other_overlay (1000:bf81): the tile's parts over the people behind it
    void draw_other_overlay()
    {
        if (tileLeft_ == kEmpty) {
            ptrTable_ = Table::Mid;
            draw_tile2_overlay();
        } else if (currTile_ != kEmpty && drawnCol_ > 0) {
            get_room_address(drawnRoom_);
            if (get_tile_to_draw(drawnRoom_, drawnCol_ - 2, drawnRow_, kEmpty).tile == kEmpty) {
                ptrTable_ = Table::Mid;
                draw_tile2_overlay();
                ptrTable_ = Table::Back;
                draw_tile2_overlay();
                marks_->objects[exe_.word(uint16_t(kTblLine + drawnRow_ * 2)) + drawnCol_] = 0xFF;
            }
        }
        ptrTable_ = Table::Back;
    }

    // 1000:c014
    void draw_tile2_overlay()
    {
        draw_tile_right();
        draw_tile_anim_right();
        draw_tile_base();
        draw_tile_anim();
        draw_tile_bottom(false);
        draw_loose(false);
    }

    // draw_objtable_items_at_tile (1000:c033): the objects at this place,
    // sorted (1000:c0aa, 1000:c108), into the middle table
    void draw_objtable_items_at_tile(int tilepos)
    {
        std::vector<const SceneObject*> list;
        for (size_t i = objects_->size(); i-- > 0;) {
            if (int8_t((*objects_)[i].tilepos) == int8_t(tilepos))
                list.push_back(&(*objects_)[i]);
        }
        if (list.empty())
            return;
        bool swapped;
        do {
            swapped = false;
            for (size_t i = 0; i + 1 < list.size(); ++i) {
                if (compare_draw_order(*list[i], *list[i + 1])) {
                    std::swap(list[i], list[i + 1]);
                    swapped = true;
                }
            }
        } while (swapped);
        for (const SceneObject* object : list) {
            for (const SceneObject::Part& part : object->parts)
                add_midtable(part.set, part.id, part.xh, part.xl, part.ybottom, part.blit, part.direction, part.clip);
        }
    }
    // 1000:c108: true if `first` must be drawn after `second`
    static bool compare_draw_order(const SceneObject& first, const SceneObject& second)
    {
        if (first.type == 1)
            return true;
        if (second.type == 1)
            return false;
        if (first.type == 0x80 && second.type == 0x80)
            return first.y < second.y;
        return second.y < first.y;
    }

    // ---- The level ----
    // get_room_address (1000:bed8): the room whose tiles get_tile_to_draw
    // reads; room 0 leaves the previous one
    void get_room_address(int room)
    {
        if (room != 0)
            loadedRoom_ = room;
    }

    // load_room_links (1000:a101): the rooms around the drawn one
    void load_room_links()
    {
        roomL_ = roomR_ = roomA_ = roomB_ = roomBL_ = 0;
        if (drawnRoom_ == 0)
            return;
        get_room_address(drawnRoom_);
        const auto& links = level_.roomlinks[drawnRoom_ - 1];
        roomL_ = links[0];
        roomR_ = links[1];
        roomA_ = links[2];
        roomB_ = links[3];
        // The room below on the left
        if (roomB_ != 0)
            roomBL_ = level_.roomlinks[roomB_ - 1][0];
        else if (roomL_ != 0)
            roomBL_ = level_.roomlinks[roomL_ - 1][3];
    }

    // get_tile_to_draw (1000:a3ca): tile and modifier at (col, row) of the
    // loaded room; column -1 is the left room's, already in leftroom_; with
    // no room, `fallback` and modifier 0
    TileAndModifier get_tile_to_draw(int room, int col, int row, uint8_t fallback)
    {
        TileAndModifier result;
        if (col == -1) {
            result = leftroom_[row];
        } else if (room == 0) {
            result.tile = fallback;
            result.modifier = 0;
        } else {
            const int at = (loadedRoom_ - 1) * 30 + exe_.word(uint16_t(kTblLine + row * 2)) + col;
            result.tile = level_.fg[at] & 0x1F;
            result.modifier = level_.bg[at];
        }
        // A closer or an opener that is being pressed (get_doorlink_timer)
        if (result.tile == kCloser) {
            if ((level_.doorlinks2[result.modifier] & 0x1F) > 1)
                result.tile = kStuck;
        } else if (result.tile == kOpener) {
            if ((level_.doorlinks2[result.modifier] & 0x1F) > 1) {
                result.modifier = 0;
                result.tile = kFloor;
            }
        }
        return result;
    }

    // load_leftroom (1000:a4e6)
    void load_leftroom()
    {
        get_room_address(roomL_);
        for (int row = 0; row < 3; ++row)
            leftroom_[row] = get_tile_to_draw(roomL_, 9, row, kWall);
    }

    // load_rowbelow (1000:a52c): the row under the drawn one, one column to the left
    void load_rowbelow()
    {
        int room;
        int leftRoom;
        int row;
        if (drawnRow_ == 2) {
            room = roomB_;
            leftRoom = roomBL_;
            row = 0;
        } else {
            room = drawnRoom_;
            leftRoom = roomL_;
            row = drawnRow_ + 1;
        }
        get_room_address(room);
        for (int col = 1; col < 10; ++col)
            rowBelowLeft_[col] = get_tile_to_draw(room, col - 1, row, kEmpty);
        get_room_address(leftRoom);
        rowBelowLeft_[0] = get_tile_to_draw(leftRoom, 9, row, kWall);
        get_room_address(drawnRoom_);
    }

    // load_curr_and_left_tile (1000:a487)
    void load_curr_and_left_tile()
    {
        const uint8_t fallback = drawnRow_ == 2 ? kFloor : kWall;
        const TileAndModifier current = get_tile_to_draw(drawnRoom_, drawnCol_, drawnRow_, fallback);
        currTile_ = current.tile;
        currModifier_ = current.modifier;
        const TileAndModifier left = get_tile_to_draw(drawnRoom_, drawnCol_ - 1, drawnRow_, fallback);
        tileLeft_ = left.tile;
        modifierLeft_ = left.modifier;
        drawXh_ = exe_.signedWord(uint16_t(kXBump + (drawnCol_ + 1) * 2));
    }

    // draw_room (1000:a1f1): the rows from the bottom up, each from left to
    // right; then the bottom row of the room above, at the top
    void draw_room()
    {
        load_leftroom();
        for (drawnRow_ = 2; drawnRow_ >= 0; --drawnRow_) {
            load_rowbelow();
            drawBottomY_ = drawnRow_ * 63 + 65;
            drawMainY_ = drawnRow_ * 63 + 62;
            for (drawnCol_ = 0; drawnCol_ < 10; ++drawnCol_) {
                load_curr_and_left_tile();
                draw_tile();
            }
        }
        const int roomHere = drawnRoom_;
        drawnRoom_ = roomA_;
        load_room_links();
        load_leftroom();
        drawnRow_ = 2;
        load_rowbelow();
        for (drawnCol_ = 0; drawnCol_ < 10; ++drawnCol_) {
            load_curr_and_left_tile();
            drawMainY_ = -1;
            drawBottomY_ = 2;
            draw_tile2();
        }
        drawnRoom_ = roomHere;
        load_room_links();
    }

    // draw_tile (1000:a293)
    void draw_tile()
    {
        draw_tile_floorright();
        draw_tile_anim_topright();
        draw_tile_right();
        draw_tile_anim_right();
        draw_tile_bottom(false);
        draw_loose(false);
        draw_tile_base();
        draw_tile_anim();
        draw_tile_fore();
    }

    // draw_tile2 (1000:a2be): the parts that show from the room above
    void draw_tile2()
    {
        draw_tile_floorright();
        draw_tile_anim_topright();
        draw_tile_right();
        draw_tile_bottom(false);
        draw_loose(false);
        draw_tile_fore();
    }

    // can_see_bottomleft (1000:a606)
    bool can_see_bottomleft() const
    {
        return currTile_ == kEmpty || currTile_ == kBigpillarTop || currTile_ == kDoortop ||
               currTile_ == kLatticeDown;
    }

    // draw_tile_floorright (1000:a5c6): the dark edge of the floor on the left
    void draw_tile_floorright()
    {
        if (!can_see_bottomleft())
            return;
        draw_tile_topright();
        if (tileField(tileLeft_, kFloorRight) != 0)
            add_backtable(kSetEnvironment, 42, drawXh_, 0, tileField(kFloor, kRightY) + drawMainY_, kBlitBlack);
    }

    // draw_tile_topright (1000:a626)
    void draw_tile_topright()
    {
        const TileAndModifier below = rowBelowLeft_[drawnCol_];
        int set = kSetEnvironment;
        int id;
        if (below.tile == kDoortopWithFloor || below.tile == kDoortop) {
            if (!isPalace())
                return;
            id = tableByte(kDoortopFramTop, below.modifier);
        } else if (below.tile == kWall) {
            set = kSetWall;
            id = 2;
        } else {
            id = tileField(below.tile, kToprightId);
        }
        add_backtable(set, id, drawXh_, 0, drawBottomY_, kBlitOr);
    }

    // draw_tile_anim_topright (1000:a69d): the top of a gate below on the left
    void draw_tile_anim_topright()
    {
        if ((currTile_ == kEmpty || currTile_ == kBigpillarTop || currTile_ == kDoortop) &&
            rowBelowLeft_[drawnCol_].tile == kGate) {
            add_backtable(kSetEnvironment, 68, drawXh_, 0, drawBottomY_, kBlitMono);
            int modifier = rowBelowLeft_[drawnCol_].modifier;
            if (modifier > 188)
                modifier = 188;
            add_backtable(kSetEnvironment, tableByte(kGateTopFrames, (modifier >> 2) % 8), drawXh_, 0, drawBottomY_, kBlitOr);
        }
    }

    // draw_tile_right (1000:a736): the right side of the tile on the left
    void draw_tile_right()
    {
        if (currTile_ == kWall)
            return;
        switch (tileLeft_) {
        case kEmpty:
            if (modifierLeft_ > 3)
                return;
            add_backtable(kSetEnvironment, tableByte(kBlueline, modifierLeft_), drawXh_, 0,
                          tableSignedByte(kBluelineY, modifierLeft_) + drawMainY_, kBlitOr);
            return;
        case kFloor: {
            ptr_add_table(kSetEnvironment, 42, drawXh_, 0, tileField(tileLeft_, kRightY) + drawMainY_, kBlitTransparent);
            int variant = modifierLeft_;
            if (variant > 3)
                variant = 0;
            if (!isPalace() ? variant == 0 : variant == 1)
                return;
            add_backtable(kSetEnvironment, tableByte(kFloorRightPalace, variant), drawXh_, 0, drawMainY_ - 20, kBlitCopy);
            return;
        }
        case kDoortopWithFloor:
        case kDoortop:
            if (!isPalace())
                return;
            add_backtable(kSetEnvironment, tableByte(kDoortopFramBottom, modifierLeft_), drawXh_, 0,
                          tileField(tileLeft_, kRightY) + drawMainY_, kBlitOr);
            return;
        case kWall:
            if (isPalace() && (modifierLeft_ & 0x80) == 0)
                add_backtable(kSetEnvironment, 84, drawXh_ + 3, 0, drawMainY_ - 27, kBlitCopy);
            add_backtable(kSetWall, 1, drawXh_, 0, tileField(tileLeft_, kRightY) + drawMainY_, kBlitOr);
            return;
        default: {
            int id = tileField(tileLeft_, kRightId);
            if (id != 0) {
                int blit = kBlitOr;
                if (tileLeft_ == kStuck) {
                    blit = kBlitTransparent;
                    if (currTile_ == kEmpty || currTile_ == kStuck)
                        id = 42;
                }
                add_backtable(kSetEnvironment, id, drawXh_, 0, tileField(tileLeft_, kRightY) + drawMainY_, blit);
            }
            if (isPalace())
                add_backtable(kSetEnvironment, tileField(tileLeft_, kStripeId), drawXh_, 0, drawMainY_ - 27, kBlitOr);
            if (tileLeft_ == kTorch || tileLeft_ == kTorchWithDebris)
                add_backtable(kSetEnvironment, 146, drawXh_, 0, drawBottomY_ - 28, kBlitCopy);
            return;
        }
        }
    }

    // get_spike_frame (1000:a96c) / get_loose_frame (1000:b0c2)
    static int get_spike_frame(int modifier) { return (modifier & 0x80) ? 5 : modifier; }
    static int get_loose_frame(int modifier)
    {
        if (modifier & 0x80) {
            modifier &= 0x7F;
            if (modifier > 10)
                modifier = 1;
        }
        return modifier;
    }

    // draw_tile_anim_right (1000:a981)
    void draw_tile_anim_right()
    {
        switch (tileLeft_) {
        case kSpike:
            add_backtable(kSetEnvironment, tableByte(kSpikesRight, get_spike_frame(modifierLeft_)), drawXh_, 0,
                          drawMainY_ - 7, kBlitTransparent);
            break;
        case kGate:
            draw_gate_back();
            break;
        case kLoose:
            add_backtable(kSetEnvironment, tableByte(kLooseFramLeft, get_loose_frame(modifierLeft_)), drawXh_, 0,
                          drawBottomY_ - 1, kBlitOr);
            break;
        case kLeveldoorLeft:
            draw_leveldoor();
            break;
        case kTorch:
        case kTorchWithDebris:
            // The flame: frame = modifier (it moves while playing)
            if (modifierLeft_ < 9)
                add_backtable(kSetFlames, modifierLeft_ + 1, drawXh_ + 1, 0, drawMainY_ - 40, kBlitCopy);
            break;
        default:
            break;
        }
    }

    // draw_tile_bottom (1000:aa3d)
    void draw_tile_bottom(bool redraw)
    {
        int set = kSetEnvironment;
        int id = 0;
        int blit = kBlitCopy;
        if (currTile_ == kWall) {
            if (!isPalace() || graphicsMode() != GraphicsMode::Vga)
                id = tableByte(kWallBottom, wallVariant());
            set = kSetWall;
        } else {
            if (currTile_ == kDoortop)
                blit = kBlitOr;
            id = tileField(currTile_, kBottomId);
        }
        if (ptr_add_table(set, id, drawXh_, 0, drawBottomY_, blit) && redraw)
            add_foretable(set, id, drawXh_, 0, drawBottomY_, blit);
        // Not in CGA nor Hercules (1000:aaeb)
        if (set == kSetWall && !cgaLike(graphicsMode()))
            wall_pattern(false, false);
    }

    // draw_loose (1000:ab04)
    void draw_loose(bool)
    {
        if (currTile_ != kLoose)
            return;
        const int id = tableByte(kLooseFramBottom, get_loose_frame(currModifier_));
        add_backtable(kSetEnvironment, id, drawXh_, 0, drawBottomY_, kBlitCopy);
        add_foretable(kSetEnvironment, id, drawXh_, 0, drawBottomY_, kBlitCopy);
    }

    // draw_tile_base (1000:ab5a)
    void draw_tile_base()
    {
        int ybottom = drawMainY_;
        int id;
        if (tileLeft_ == kLatticeDown && currTile_ == kDoortop) {
            id = 6;
            ybottom += 3;
        } else if (currTile_ == kLoose) {
            id = tableByte(kLooseFramBase, get_loose_frame(currModifier_));
        } else if (currTile_ == kOpener && tileLeft_ == kEmpty && !isPalace()) {
            id = 148;
        } else {
            id = tileField(currTile_, kBaseId);
        }
        ptr_add_table(kSetEnvironment, id, drawXh_, 0, tileField(currTile_, kBaseY) + ybottom, kBlitTransparent);
    }

    // draw_tile_anim (1000:abf7)
    void draw_tile_anim()
    {
        switch (currTile_) {
        case kSpike:
            ptr_add_table(kSetEnvironment, tableByte(kSpikesBase, get_spike_frame(currModifier_)), drawXh_, 0,
                          drawMainY_ - 2, kBlitTransparent);
            break;
        case kPotion: {
            int potSize = 0;
            int colour = 12;
            switch (currModifier_ & 0xE0) {
            case 0x00:
                return;
            case 0x40:
                potSize = 1;
                break;
            case 0x60:
            case 0x80:
                colour = 10;
                potSize = 1;
                break;
            case 0xA0:
            case 0xC0:
                colour = 9;
                break;
            default:
                break;
            }
            const int ybottom = drawMainY_ - potSize * 4 - 15;
            add_backtable(kSetFlames, 23, drawXh_ + 3, 1, ybottom, kBlitMono);
            add_foretable(kSetFlames, tableByte(kPotionBubbles, currModifier_ & 0x0F), drawXh_ + 3, 1, ybottom,
                          kBlitMono + colour);
            break;
        }
        case kChomper: {
            int modifier = currModifier_ & 0x7F;
            if (modifier > 6)
                modifier = 6;
            const int frame = tableSignedByte(kChomperFrame, modifier);
            add_backtable(kSetEnvironment, tableByte(kChomperBack, frame), drawXh_, 0, drawMainY_, kBlitTransparent);
            if (currModifier_ & 0x80)
                add_backtable(kSetEnvironment, frame + 114, drawXh_ + 1, 4, drawMainY_ - 6, 0x4C);
            add_backtable(kSetEnvironment, tableByte(kChomperBottom, frame), drawXh_, 0,
                          drawMainY_ - tableSignedByte(kChomperBottomY, frame), kBlitTransparent);
            break;
        }
        case kSword:
            // In the middle table, with the people (modifier 1: it shines)
            add_midtable(kSetFlames, (currModifier_ == 1 ? 1 : 0) + 10, drawXh_, 0, drawMainY_ - 3,
                         kBlitTransparent, -1, ClipRect{});
            break;
        default:
            break;
        }
    }

    // draw_tile_fore (1000:ade1)
    void draw_tile_fore()
    {
        // The front of a gate over the prince standing under it
        if (tileLeft_ == kGate && prince_.room != 0 && prince_.row == drawnRow_ && prince_.col == drawnCol_ - 1 &&
            prince_.room != roomR_)
            draw_gate_fore();
        switch (currTile_) {
        case kSpike:
            add_foretable(kSetEnvironment, tableByte(kSpikesFore, get_spike_frame(currModifier_)), drawXh_, 0,
                          drawMainY_ - 2, kBlitTransparent);
            return;
        case kChomper: {
            int modifier = currModifier_ & 0x7F;
            if (modifier > 6)
                modifier = 6;
            const int frame = tableSignedByte(kChomperFrame, modifier);
            add_foretable(kSetEnvironment, tableByte(kChomperFore, frame), drawXh_, 0, drawMainY_, kBlitTransparent);
            if (currModifier_ & 0x80)
                add_foretable(kSetEnvironment, frame + 119, drawXh_ + 1, 4, drawMainY_ - 6, 0x4C);
            return;
        }
        case kWall:
            if (!isPalace() || graphicsMode() != GraphicsMode::Vga)
                add_foretable(kSetWall, tableByte(kWallFore, wallVariant()), drawXh_, 0, drawMainY_, kBlitCopy);
            if (!cgaLike(graphicsMode()))
                wall_pattern(true, true);
            return;
        default:
            break;
        }
        int id = tileField(currTile_, kForeId);
        if (id == 0)
            return;
        if (currTile_ == kPotion && (currModifier_ & 0xE0) < 0xA0 && (currModifier_ & 0xE0) > 0x3F)
            id = 13;
        const int xh = tileField(currTile_, kForeX) + drawXh_;
        const int ybottom = tileField(currTile_, kForeY) + drawMainY_;
        int set = kSetEnvironment;
        int xl = 0;
        int blit = kBlitTransparent;
        if (currTile_ == kPotion) {
            if (isPalace())
                id += 2;
            set = kSetFlames;
            xl = 6;
        } else if ((currTile_ == kPillar && !isPalace()) ||
                   (currTile_ >= kLatticeSmall && currTile_ <= kLatticeRight)) {
            blit = kBlitCopy;
        }
        add_foretable(set, id, xh, xl, ybottom, blit);
    }

    // calc_gate_pos (1000:b85a)
    void calc_gate_pos()
    {
        gateTopY_ = drawBottomY_ - 62;
        int openness = modifierLeft_;
        if (openness > 188)
            openness = 188;
        gateOpenness_ = (openness >> 2) + 1;
        gateBottomY_ = drawMainY_ - gateOpenness_;
    }

    // draw_gate_back (1000:b883)
    void draw_gate_back()
    {
        calc_gate_pos();
        if (gateBottomY_ + 12 < drawMainY_) {
            add_backtable(kSetEnvironment, 50, drawXh_, 0, gateBottomY_, kBlitCopy);
        } else {
            add_backtable(kSetEnvironment, tileField(kGate, kRightId), drawXh_, 0,
                          tileField(kGate, kRightY) + drawMainY_, kBlitCopy);
            if (can_see_bottomleft())
                draw_tile_topright();
            draw_tile_bottom(false);
            draw_loose(false);
            draw_tile_base();
            add_backtable(kSetEnvironment, 51, drawXh_, 0, gateBottomY_ - 2, kBlitTransparent);
        }
        int ybottom = gateBottomY_ - 12;
        if (ybottom < 192) {
            for (; ybottom >= 0 && ybottom >= 8 && ybottom - 7 > gateTopY_; ybottom -= 8)
                add_backtable(kSetEnvironment, 52, drawXh_, 0, ybottom, kBlitCopy);
            const int gateFrame = ybottom - gateTopY_ + 1;
            if (gateFrame > 0 && gateFrame < 9)
                add_backtable(kSetEnvironment, tableByte(kGateBottomFrames, gateFrame - 1), drawXh_, 0, ybottom, kBlitCopy);
        }
    }

    // draw_gate_fore (1000:b98a)
    void draw_gate_fore()
    {
        calc_gate_pos();
        add_foretable(kSetEnvironment, 51, drawXh_, 0, gateBottomY_ - 2, kBlitTransparent);
        int ybottom = gateBottomY_ - 12;
        if (ybottom < 192) {
            for (; ybottom >= 0 && ybottom >= 8 && ybottom - 7 > gateTopY_; ybottom -= 8)
                add_foretable(kSetEnvironment, 52, drawXh_, 0, ybottom, kBlitTransparent);
        }
    }

    // draw_leveldoor (1000:bdf5)
    void draw_leveldoor()
    {
        const int ybottom = drawMainY_ - 13;
        add_backtable(kSetEnvironment, 99, drawXh_ + 1, 0, ybottom, kBlitCopy);
        if (level_.startRoom != drawnRoom_ && modifierLeft_ != 0)
            add_backtable(kSetEnvironment, 144, drawXh_ + 1, 0, drawMainY_ - 17, kBlitCopy);
        int doorY = ybottom - (modifierLeft_ & 3) - 48;
        for (;;) {
            add_backtable(kSetEnvironment, 33, drawXh_ + 1, 0, doorY, kBlitCopy);
            if (ybottom - modifierLeft_ <= doorY)
                break;
            doorY += 4;
        }
        add_backtable(kSetEnvironment, 34, drawXh_ + 1, 0, drawMainY_ - 64, kBlitCopy);
    }

    // prandom (1cc8:0406): the random numbers of Microsoft C
    int prandom(int max)
    {
        randomSeed_ = randomSeed_ * 0x343FDu + 0x269EC3u;
        return int(((randomSeed_ >> 16) & 0xFFFF) % uint32_t(max + 1));
    }

    // draw_left_mark (1000:b05a) / draw_right_mark (1000:afde): marks on the
    // dungeon walls
    void draw_left_mark(int xlBase, int which)
    {
        const int id = (which % 2) ? 17 : 16;
        const int xl = which < 2 ? 24 : xlBase - 3;
        ptr_add_table(kSetWall, id, drawXh_ + (which > 1 ? 1 : 0), xl,
                      drawBottomY_ - exe_.signedWord(uint16_t(kLeftMarkY + which * 2)), kBlitTransparent);
    }
    void draw_right_mark(int xlFar, int xlNear, int which)
    {
        const int id = (which % 2) ? 15 : 14;
        int xl = 0;
        if (which > 3)
            xl = xlFar + 6;
        else if (which > 1)
            xl = xlNear + 6;
        ptr_add_table(kSetWall, id, drawXh_ + ((which == 2 || which == 3) ? 1 : 0), xl,
                      drawBottomY_ - exe_.signedWord(uint16_t(kRightMarkY + which * 2)), kBlitTransparent);
    }

    // wall_pattern (1000:c7a3): the marks of a wall, random but always the
    // same for the same tile (the seed is the tile's place). The palace in
    // VGA has its own: coloured stones (wipes) with painted edges
    void wall_pattern(bool toForeTable, bool frontParts)
    {
        const Table savedPtr = ptrTable_;
        const uint32_t savedSeed = randomSeed_;
        ptrTable_ = toForeTable ? Table::Fore : Table::Back;
        randomSeed_ = uint32_t(int32_t(exe_.word(uint16_t(kTblLine + drawnRow_ * 2)) + drawnRoom_ + drawnCol_));
        prandom(1);
        if (isPalace() && graphicsMode() == GraphicsMode::Vga) {
            // The palace in VGA: stones of the room's colours with their
            // edges painted over them in colour 6 (blitter 0x46)
            const int layer = toForeTable ? 1 : 0;
            const auto& colours = wallColours_[size_t(drawnRow_ < 0 ? 0 : drawnRow_ % 3)];
            const size_t col = size_t(drawnCol_);
            if (frontParts) {
                add_wipetable(colours[0][col], 4, 20, drawMainY_ - 40, drawXh_, layer);
                add_wipetable(colours[1][col], 2, 21, drawMainY_ - 19, drawXh_, layer);
                add_wipetable(colours[1][col + 1], 2, 21, drawMainY_ - 19, drawXh_ + 2, layer);
                add_wipetable(colours[2][col], 1, 19, drawMainY_, drawXh_, layer);
                add_wipetable(colours[2][col + 1], 3, 19, drawMainY_, drawXh_ + 1, layer);
                ptr_add_table(kSetWall, prandom(2) + 3, drawXh_ + 3, 0, drawMainY_ - 53, 0x46);
                ptr_add_table(kSetWall, prandom(2) + 6, drawXh_, 0, drawMainY_ - 34, 0x46);
                ptr_add_table(kSetWall, prandom(2) + 9, drawXh_, 0, drawMainY_ - 13, 0x46);
                ptr_add_table(kSetWall, prandom(2) + 12, drawXh_, 0, drawMainY_, 0x46);
            }
            add_wipetable(colours[3][col], 4, 3, drawBottomY_, drawXh_, layer);
            ptr_add_table(kSetWall, prandom(2) + 15, drawXh_, 0, drawBottomY_, 0x46);
        } else {
            // The dungeon; in EGA the palace too, with the dungeon's bricks
            // and without the marks
            const int v1 = prandom(1);
            const int v2 = prandom(4);
            const int v3 = prandom(1);
            const int v4 = prandom(4);
            int rightMarkMax = -1;  // -1: no right mark
            switch (currModifier_ & 0x7F) {
            case 0:
                if (!isPalace() && frontParts && prandom(6) == 0)
                    rightMarkMax = 1;
                break;
            case 1:
                if (!frontParts)
                    break;
                if (prandom(4) == 0)
                    ptr_add_table(kSetWall, 13, drawXh_, 0, drawBottomY_ - 42, kBlitCopy);
                ptr_add_table(kSetWall, v1 + 11, drawXh_ + 1, v2, drawBottomY_ - 21, kBlitTransparent);
                if (isPalace())
                    break;
                if (prandom(4) == 0)
                    draw_left_mark(v2, prandom(3));
                if (prandom(4) == 0)
                    rightMarkMax = 3;
                break;
            case 2:
                if (frontParts)
                    ptr_add_table(kSetWall, v1 + 11, drawXh_ + 1, v2, drawBottomY_ - 21, kBlitTransparent);
                ptr_add_table(kSetWall, v3 + 11, drawXh_, v4, drawBottomY_, kBlitTransparent);
                if (!frontParts || isPalace())
                    break;
                if (prandom(4) == 0)
                    draw_left_mark(v2, prandom(1) + 2);
                if (prandom(4) == 0)
                    rightMarkMax = 4;
                break;
            case 3:
                if (frontParts) {
                    if (prandom(4) == 0)
                        ptr_add_table(kSetWall, 13, drawXh_, 0, drawBottomY_ - 42, kBlitCopy);
                    ptr_add_table(kSetWall, v1 + 11, drawXh_ + 1, v2, drawBottomY_ - 21, kBlitTransparent);
                }
                ptr_add_table(kSetWall, v3 + 11, drawXh_, v4, drawBottomY_, kBlitTransparent);
                if (!frontParts || isPalace())
                    break;
                if (prandom(4) == 0)
                    draw_left_mark(v2, prandom(3));
                if (prandom(4) == 0)
                    rightMarkMax = 4;
                break;
            default:
                break;
            }
            if (rightMarkMax >= 0)
                draw_right_mark(v4 - v3, v2 - v1, prandom(rightMarkMax));
        }
        randomSeed_ = savedSeed;
        ptrTable_ = savedPtr;
    }

    const PrinceExe& exe_;
    const Level& level_;
    const LevelGraphics& graphics_;

    std::vector<TableEntry> backTable_;
    std::vector<TableEntry> foreTable_;
    std::vector<WipeEntry> wipeTable_;
    std::array<std::array<std::array<uint8_t, 11>, 4>, 3> wallColours_{};
    std::vector<MidEntry> midTable_;
    Table ptrTable_ = Table::Back;
    RedrawMarks* marks_ = nullptr;
    const std::vector<SceneObject>* objects_ = nullptr;
    int kidFrame_ = 0;
    uint32_t randomSeed_ = 0;

    int drawnRoom_ = 0;
    int loadedRoom_ = 0;
    int roomL_ = 0, roomR_ = 0, roomA_ = 0, roomB_ = 0, roomBL_ = 0;
    int drawnRow_ = 0;
    int drawnCol_ = 0;
    int drawXh_ = 0;
    int drawMainY_ = 0;
    int drawBottomY_ = 0;
    uint8_t currTile_ = 0, currModifier_ = 0, tileLeft_ = 0, modifierLeft_ = 0;
    TileAndModifier leftroom_[3];
    TileAndModifier rowBelowLeft_[10];
    int gateTopY_ = 0, gateBottomY_ = 0, gateOpenness_ = 0;
    PrinceTile prince_;
};

} // namespace

void drawRoom(const PrinceExe& exe, const Level& level, int room, const LevelGraphics& graphics,
              platform::IndexedFrame& frame, const PrinceTile& prince)
{
    RoomDrawer drawer(exe, level, graphics, prince);
    drawer.draw(room, frame);
}

void redrawRoom(const PrinceExe& exe, const Level& level, int room, const LevelGraphics& graphics,
                RedrawMarks& marks, const std::vector<SceneObject>& objects, int kidFrame,
                platform::IndexedFrame& frame, const PrinceTile& prince)
{
    RoomDrawer drawer(exe, level, graphics, prince);
    drawer.redraw(room, marks, objects, kidFrame, frame);
}

void drawCutscene(const PrinceExe& exe, const LevelGraphics& graphics, const std::vector<SceneObject>& objects,
                  const std::vector<TableImage>& images, platform::IndexedFrame& frame)
{
    static const Level noLevel;
    RoomDrawer drawer(exe, noLevel, graphics, PrinceTile());
    drawer.cutscene(objects, images, frame);
}

} // namespace pop1dos
