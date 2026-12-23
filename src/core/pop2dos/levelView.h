#pragma once

// For the developers and the tests: a room of a level drawn as the game
// draws it when the prince enters it (room.h), with the level's pictures and
// colours, to look at the levels before the game plays them.

#include <functional>
#include <memory>
#include <string>

#include "core/pop2dos/canvas.h"
#include "core/pop2dos/datFile.h"
#include "core/pop2dos/gameFiles.h"
#include "core/pop2dos/level.h"
#include "core/pop2dos/programData.h"
#include "core/pop2dos/room.h"

namespace pop2dos {

class LevelView {
public:
    using Palette = PictureSet::Palette;

    // Opens level `number` (1-14) of the copy and draws room `room` (0: the
    // one where the prince starts). False, with a reason, if it cannot
    bool open(const GameFiles& files, const DatFile& prince, const ProgramData& program, int number, int room,
              std::string& error);
    // Goes to the room's neighbour on the left (0), right (1), up (2) or
    // down (3), if it has one
    void move(int side);
    // The game: draws room `room` again, with its colours (when it
    // changes); then `people` draws the people over it
    void show(int room, const std::function<void(Canvas&)>& people);
    // Over the people: the pieces in front of a tile of the room shown,
    // inside `rect` (RoomDrawer::drawFrontAgain)
    void drawFrontAgain(int row, int col, const Rect& rect);
    // The CUST room of the room shown (RoomDrawer::custId) and the picture
    // of its own picture `index` (null if none)
    int custId() const { return drawer_ ? drawer_->custId() : -1; }
    const Shape* custShape(int index) const { return drawer_ ? drawer_->custShape(index) : nullptr; }

    // The level as it is now (playing changes it) and its pictures (set 2:
    // the prince's, KID.DAT SHPL 25001, palette row 1: 1a63:066a)
    Level& level() { return level_; }
    const Level& level() const { return level_; }
    RoomPictures& pictures() { return pictures_; }

    // The room drawn and its colours
    const Canvas& screen() const { return screen_; }
    // 1a63:087e: the pictures of the people of kind `kind` (their file in
    // DS:0672: GUARD.DAT, SKELETON.DAT...): set 3 (SHPL 750, palette row 2,
    // then the colours PALS 750 of PRINCE.DAT there) and their frames (FRAM
    // 750, 7 bytes each from frame 0x95). False if the kind has no file
    bool loadPeople(int kind);
    int peopleKind() const { return peopleKind_; }
    // Colours `index` of PALS 750 of PRINCE.DAT in palette row `row` (the
    // guards' own colours, OVL1 036100)
    void putPeopleColours(int index, int row) { if (prince_) putPalette(*prince_, 750, index, 0x10, row * 0x10); }
    // 1790:2b1c(0, 0x10, first, CUST first): the first 16 colours of the
    // room shown's own pictures from colour `first`
    void putCustColours(int first);
    // The desert's state its rooms are drawn with (room.h)
    void setDesertSand(const DesertSand& sand) { if (drawer_) drawer_->setDesertSand(sand); }
    // The caverns' pits the rooms are drawn with
    void setCavernPools(const CavernPools* pools) { if (drawer_) drawer_->setCavernPools(pools); }
    // The prince's rectangle while he is in the air (room.h)
    void setKidInAir(const Rect& rect) { if (drawer_) drawer_->setKidInAir(rect); }
    // The prince's rectangle while he holds a gate up (room.h)
    void setKidHoldsGate(const Rect& rect) { if (drawer_) drawer_->setKidHoldsGate(rect); }
    // 1790:2b1c(index, 0x10, first, id): palette `index` of the area's
    // PALS `id` from colour `first`
    void putAreaColours(int id, int index, int first) { putPalette(area_, id, index, 0x10, first); }
    // 1790:2b1c(index, count, first, id): palette `index` of PALS `id`,
    // from the file that has it (the area's, PRINCE.DAT or KID.DAT), its
    // `count` colours from colour `first`
    void putColours(int id, int index, int count, int first);
    const std::vector<uint8_t>& peopleFrames() const { return peopleFrames_; }
    // The heads' file (kinds 5 and 6): for each of the prince's pictures,
    // where his face is (dy, dx; the nameless resource 755, DS:1bb4)
    const std::vector<uint8_t>& facePoints() const { return facePoints_; }
    // The swords of the frames (FRAM 1000 of PRINCE.DAT, 4 bytes each: the
    // picture of set 0, its x and y; 1a63:0544)
    const std::vector<uint8_t>& swordFrames() const { return swordFrames_; }
    // Kind 2 (the levels 7 and 8): set 0 and the swords' frames from 1200
    // (1a63:0ec6's caller, 1a63:0544)
    void loadSword(int kind);
    // The screen upside down (the potion's, 2e76:01a6)
    void turnScreen();
    // Whether the prince lives: leaving some rooms gives back the colours
    // only then
    void setKidAlive(bool alive) { kidAlive_ = alive; }
    const Palette& palette() const { return palette_; }
    // 2e76:0048: colours `first` to `first + count - 1` each take the next
    // one's, the first going to the end (the water of the harbour)
    void rotateColours(int first, int count);
    // Which room it shows, and what was drawn, for the log
    int room() const { return room_; }
    std::string describe() const;

private:
    void drawRoom();
    // 1a63:0746: whether the level uses group `group` of the prince's own
    // pictures (DS:070c)
    bool princeUsesPictures(int group) const;
    // 1790:2b1c: palette `index` of PALS `id` (`count` colours each) of
    // `dat`, from colour `first`
    void putPalette(const DatFile& dat, int id, int index, int count, int first);
    // The colours the game changes when the prince leaves or enters a room
    // with its own pictures (DS:344, by its CUST number: 14b3:0714)
    void leaveCust(int id);
    void enterCust(int id);

    Level level_;
    DatFile area_;          // the area's pictures (CAVERNS.DAT...)
    DatFile kid_;           // KID.DAT: the prince's pictures
    RoomPictures pictures_;
    std::unique_ptr<RoomDrawer> drawer_;
    int room_ = 0;
    Canvas screen_;
    Palette palette_{};
    int roofPalette_ = 0;   // the rooftops' palette now (DS:2b68)
    bool kidAlive_ = true;  // (DS:5b47 < 0)
    int custId_ = -1;       // the CUST room drawn last (DS:1ac)
    const DatFile* prince_ = nullptr;
    const GameFiles* files_ = nullptr;
    const ProgramData* program_ = nullptr;
    DatFile people_;        // the people's file (DS:0670 its kind)
    int peopleKind_ = -1;
    std::vector<uint8_t> peopleFrames_;
    std::vector<uint8_t> facePoints_;
    std::vector<uint8_t> swordFrames_;
};

} // namespace pop2dos
