// A room of a level, to look at (see levelView.h)

#include "core/pop2dos/levelView.h"

#include <algorithm>
#include <cstring>

namespace pop2dos {

namespace {
// The area's file of pictures and the palette rows of its set (1a63:00a2)
struct AreaFile {
    const char* name;
    uint16_t rows;
};
AreaFile areaFile(Area area)
{
    switch (area) {
    case Area::Desert: return {"DESERT.DAT", 0x3ff0};
    case Area::Temple: return {"TEMPLE.DAT", 0x3ff0};
    case Area::Caverns: return {"CAVERNS.DAT", 0x3ff0};
    case Area::Ruins: return {"RUINS.DAT", 0x3ff0};
    case Area::Rooftops: return {"ROOFTOPS.DAT", 0x7ff0};
    case Area::Final: return {"FINAL.DAT", 0xfff0};
    default: return {nullptr, 0};
    }
}
} // namespace

bool LevelView::open(const GameFiles& files, const DatFile& prince, const ProgramData& program, int number, int room,
                     std::string& error)
{
    files_ = &files;
    program_ = &program;
    peopleKind_ = -1;
    peopleFrames_.clear();
    facePoints_.clear();
    if (!loadLevel(prince, number, level_)) {
        error = "PRINCE.DAT lacks level " + std::to_string(number);
        return false;
    }
    const AreaFile file = areaFile(level_.area());
    std::vector<uint8_t> bytes;
    if (!file.name || !files.read(file.name, bytes)) {
        error = std::string(file.name ? file.name : "The level's area") + " is missing in " + files.place();
        return false;
    }
    if (!area_.load(file.name, std::move(bytes), error))
        return false;
    // The sets (1a63:0454, 017c, 00a2): the prince's, the things' and the
    // area's; and the area's pieces (1a63:043a)
    if (!pictures_.sets[0].load(prince, 1000, 0x8000) || !pictures_.sets[1].load(prince, 3000, 0x4000) ||
        !pictures_.sets[4].load(area_, 3500, file.rows)) {
        error = std::string(file.name) + " or PRINCE.DAT lacks a set of pictures";
        return false;
    }
    // 1a63:066a: the prince's (KID.DAT, palette row 1); in the last level
    // FINAL.DAT opened again first (2f74:01d4 with DS:05a8), whose set has
    // more pictures (the fire, 0x130-0x139) and some of its own
    if (!files.read("KID.DAT", bytes) || !kid_.load("KID.DAT", std::move(bytes), error) ||
        !pictures_.sets[2].load(kid_, 25001, 0x0002, level_.area() == Area::Final ? &area_ : nullptr)) {
        if (error.empty())
            error = "KID.DAT is missing or lacks the prince's pictures in " + files.place();
        return false;
    }
    // 1a63:0122: the groups of other pictures the level uses (DS:06ec the
    // first picture of each, 06fc the last), from SHAP 3700 + i
    for (int group = 0; group < 8; ++group)
        if (level_.usesPictures(group))
            pictures_.sets[4].replace(program.word(0x06ec + group * 2), program.word(0x06fc + group * 2), 3700);
    // 1a63:06f0: the prince's pictures the level uses (KID.DAT leaves them
    // empty: DS:070c the first of each group, 0722 the last, from 0), from
    // SHAP 24601 + i
    for (int group = 0; group < 11; ++group)
        if (princeUsesPictures(group))
            pictures_.sets[2].replace(program.word(0x070c + group * 2) + 1, program.word(0x0722 + group * 2) + 1,
                                      24601);
    swordFrames_ = prince.resource("FRAM", 1000);
    pictures_.pieces = area_.resource("PIEC", 3500);
    pictures_.area = &area_;
    palette_.fill(0);
    // Row 0: the program's own 16 colours (PRINCE.DAT PALS 10), which the
    // levels leave alone; the bar's letters are its colour 15
    putPalette(prince, 10, 0, 0x10, 0x00);
    for (const int set : {0, 1, 2, 4})
        pictures_.sets[set].putColours(palette_);
    // 1a63:00a2: the area's first palette when the level begins
    prince_ = &prince;
    putPalette(area_, 3500, 0, 0xa0, 0x40);
    // 153b:02d4 -> 1a63:07ce: the prince's colours of the area (KID.DAT PALS
    // 25001, one palette an area) in row 1
    putPalette(kid_, 25001, int(level_.area()) - 1, 0x10, 0x10);
    roofPalette_ = 0;
    custId_ = -1;
    drawer_ = std::make_unique<RoomDrawer>(level_, pictures_, program);
    room_ = room >= 1 && room <= level_.roomCount() ? room : level_.startRoom();
    drawRoom();
    return true;
}

void LevelView::move(int side)
{
    if (!drawer_)
        return;
    const int next = level_.link(room_, side);
    if (next >= 1 && next <= level_.roomCount()) {
        room_ = next;
        drawRoom();
    }
}

void LevelView::show(int room, const std::function<void(Canvas&)>& people)
{
    if (!drawer_ || room < 1 || room > level_.roomCount())
        return;
    room_ = room;
    drawRoom();
    if (people)
        people(screen_);
}

void LevelView::drawFrontAgain(int row, int col, const Rect& rect)
{
    if (drawer_)
        drawer_->drawFrontAgain(row, col, rect, screen_);
}

bool LevelView::princeUsesPictures(int group) const
{
    // 1a63:0746: by the level's groups of pictures, its area, its kind of
    // people or its number
    const Area area = level_.area();
    const int kind = level_.at(0x441e);
    const int number = level_.number();
    switch (group) {
    case 0: return level_.usesPictures(0);
    case 1: return area == Area::Ruins || area == Area::Temple;
    case 2: return area == Area::Caverns || kind == 5 || kind == 6;
    case 3: return level_.usesPictures(3);
    case 5: return kind == 5 || kind == 6;
    case 6: return number == 5;                         // the flying carpet
    case 8: return number == 13;
    case 9: return number == 13 || area == Area::Final;
    default: return area == Area::Final;                // 4, 7, 10
    }
}

void LevelView::putPalette(const DatFile& dat, int id, int index, int count, int first)
{
    // PALC: how many palettes (a word); PALS: one after the other
    const std::vector<uint8_t> counts = dat.resource("PALC", id);
    const std::vector<uint8_t> colours = dat.resource("PALS", id);
    if (counts.size() < 2 || index >= (counts[0] | counts[1] << 8))
        return;
    const size_t from = size_t(index) * count * 3;
    const size_t to = size_t(first) * 3;
    for (size_t i = 0; i < size_t(count) * 3 && from + i < colours.size() && to + i < palette_.size(); ++i)
        palette_[to + i] = colours[from + i];
}

void LevelView::putColours(int id, int index, int count, int first)
{
    if (area_.has("PALS", id))
        putPalette(area_, id, index, count, first);
    else if (prince_ && prince_->has("PALS", id))
        putPalette(*prince_, id, index, count, first);
    else
        putPalette(kid_, id, index, count, first);
}

void LevelView::leaveCust(int id)
{
    // The second function of each (the others do not change colours)
    switch (id) {
    case 0x00: putPalette(*prince_, 750, 0, 0x10, 0x20); break;       // 2fcd:0012 (overlay 11)
    case 0x20: putPalette(*prince_, 3000, 0, 0x10, 0xe0); break;      // 2fcd:06e0 (13)
    case 0x21: putPalette(area_, 3500, 0, 0xa0, 0x40); break;         // 2fcd:0574 (12)
    case 0x22: putPalette(area_, 3500, 0, 0xa0, 0x40); break;         // 2fcd:0060 (14)
    case 0x16:                                                        // OVL6 03c792 (6)
        if (kidAlive_)
            putPalette(area_, 3500, 0, 0xa0, 0x40);
        break;
    default: break;
    }
}

void LevelView::enterCust(int id)
{
    // The first function of each (the others do not change colours)
    const int number = level_.number();
    switch (id) {
    case 0x00: putPalette(area_, 25303, 0, 0x10, 0x20); break;        // 2fcd:0436 (11): the carpet's
    case 0x16: putPalette(area_, 3500, 1, 0xa0, 0x40); break;         // 2c80:01ee (overlay 6)
    case 0x17: putPalette(area_, 3500, 0, 0xc0, 0x40); break;         // 2bda:145e (8)
    case 0x19: case 0x1a: case 0x1b:                                  // 2bda:1494 (8)
        putPalette(area_, 3500, 1, 0xc0, 0x40);
        putPalette(*prince_, 1000, 0, 0x10, 0xf0);
        if (room_ == 3 && level_.area() == Area::Final)
            putPalette(*prince_, 3000, 0, 0x10, 0xe0);
        break;
    case 0x1c: case 0x1d: case 0x1e:                                  // 2bda:1708 (8)
        putPalette(area_, 3500, 2, 0xc0, 0x40);
        putPalette(*prince_, 1000, 0, 0x10, 0xf0);
        putPalette(kid_, 25001, 7, 0x10, 0x20);
        if (room_ == 7 || room_ == 8)
            putPalette(*prince_, 3000, 0, 0x10, 0xe0);
        break;
    case 0x20: {                                                      // 2fcd:0510 (13)
        CustRoom cust;
        if (loadCustRoom(area_, room_, cust))
            putPalette(area_, cust.first, 0, 0x10, 0xe0);
        putPalette(*prince_, 2000, 0, 0x10, 0x30);
        break;
    }
    case 0x21:                                                        // 2fcd:0426 (12)
        if (number == 5 && room_ == 10)
            putPalette(area_, 3500, 1, 0xa0, 0x40);
        break;
    case 0x22: putPalette(area_, 3500, 2, 0xa0, 0x40); break;         // 2fcd:001c (14)
    default: break;
    }
}

void LevelView::putCustColours(int first)
{
    CustRoom cust;
    if (loadCustRoom(area_, room_, cust))
        putPalette(area_, cust.first, 0, 0x10, first);
}

void LevelView::drawRoom()
{
    // OVL2 2bda:0128 (14b3:003a): on the rooftops, the harbour's palette in
    // rooms 15, 16 and 19, the city's in the others (176 colours)
    if (level_.area() == Area::Rooftops) {
        const int wanted = room_ == 0x13 || room_ == 0x10 || room_ == 0x0f ? 1 : 0;
        if (wanted != roofPalette_) {
            roofPalette_ = wanted;
            putPalette(area_, 3500, wanted, 0xb0, 0x40);
        }
    }
    screen_.pixels.fill(0);
    screen_.clip = {0, 0, Canvas::kHeight, Canvas::kWidth};
    drawer_->draw(room_, screen_);
    // 14b3:02be, 073a: leaving the last room with its own pictures, entering
    // this one
    const int id = drawer_->custId();
    if (id != custId_) {
        leaveCust(custId_);
        enterCust(id);
        custId_ = id;
    }
}

std::string LevelView::describe() const
{
    return "Level " + std::to_string(level_.number()) + ", room " + std::to_string(room_) + " (neighbours " +
           std::to_string(level_.link(room_, 0)) + " " + std::to_string(level_.link(room_, 1)) + " " +
           std::to_string(level_.link(room_, 2)) + " " + std::to_string(level_.link(room_, 3)) + ")";
}

void LevelView::turnScreen()
{
    for (int top = 0, bottom = Canvas::kHeight - 1; top < bottom; ++top, --bottom)
        std::swap_ranges(screen_.pixels.begin() + top * Canvas::kWidth,
                         screen_.pixels.begin() + (top + 1) * Canvas::kWidth,
                         screen_.pixels.begin() + bottom * Canvas::kWidth);
}

bool LevelView::loadPeople(int kind)
{
    if (kind == peopleKind_)
        return true;
    if (!files_ || !program_ || !prince_ || kind < 0 || kind > 10)
        return false;
    const std::string name = program_->text(program_->word(0x672 + kind * 2));
    std::vector<uint8_t> bytes;
    std::string error;
    if (name.empty() || !files_->read(name.c_str(), bytes) || !people_.load(name.c_str(), std::move(bytes), error) ||
        !pictures_.sets[3].load(people_, 750, 0x0004))
        return false;
    peopleFrames_ = people_.resource("FRAM", 750);
    facePoints_.clear();
    if (kind == 5 || kind == 6)
        facePoints_ = people_.resource("\0\0\0\0", 755);
    // 1a63:09e4: the groups of other pictures of its kind (DS:06bc the
    // first of each, 06d2 the last; -1 ends), from SHAP 850 + i, if the
    // level uses them (its words DS:4410-4414; the fourth only for kind 7
    // and the final level). Kinds 5 and 6: none
    const int firsts = program_->word(0x6bc + kind * 2);
    const int lasts = program_->word(0x6d2 + kind * 2);
    if (firsts != 0 && kind != 5 && kind != 6) {
        for (int group = 0; program_->word(firsts + group * 2) != -1 && group < 16; ++group) {
            bool used;
            if (group < 3)
                used = (level_.bytes[size_t(0x4410 - 0x2bb8 + group * 2)] |
                        level_.bytes[size_t(0x4411 - 0x2bb8 + group * 2)]) != 0;
            else
                used = kind == 7 || level_.area() == Area::Final;
            if (used)
                pictures_.sets[3].replace(program_->word(firsts + group * 2), program_->word(lasts + group * 2), 850);
        }
    }
    pictures_.sets[3].putColours(palette_);
    putPalette(*prince_, 750, 0, 0x10, 0x20);
    peopleKind_ = kind;
    return true;
}

void LevelView::loadSword(int kind)
{
    if (!prince_)
        return;
    const int id = kind == 2 ? 1200 : 1000;
    pictures_.sets[0].load(*prince_, id, 0x8000);
    pictures_.sets[0].putColours(palette_);
    swordFrames_ = prince_->resource("FRAM", id);
}

void LevelView::rotateColours(int first, int count)
{
    if (count < 2 || first < 0 || first + count > 256)
        return;
    uint8_t* colours = palette_.data() + first * 3;
    uint8_t keep[3] = {colours[0], colours[1], colours[2]};
    std::memmove(colours, colours + 3, size_t(count - 1) * 3);
    std::memcpy(colours + (count - 1) * 3, keep, 3);
}

} // namespace pop2dos
