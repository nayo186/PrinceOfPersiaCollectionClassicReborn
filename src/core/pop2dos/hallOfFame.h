#pragma once

// Prince of Persia 2: the hall of fame (153b:1684, 153b:1bea): the five best
// games, by the minutes left at the end, in PRINCE.HOF; and its screen, as
// the game draws it (153b:17f2) on the frame of its saved games' windows
// (PRINCE.DAT, set 8000).

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/pop2dos/canvas.h"
#include "core/pop2dos/datFile.h"
#include "core/pop2dos/font.h"
#include "core/pop2dos/gameFiles.h"
#include "core/pop2dos/pictureSet.h"
#include "core/pop2dos/programData.h"

namespace pop2dos {

// PRINCE.HOF: a word, how many (up to 5), then 29 bytes each: the name (27
// bytes, ending in 0) and a word, the minutes left; the best first
struct HallOfFame {
    static constexpr int kEntries = 5;
    static constexpr int kEntrySize = 0x1d;
    static constexpr int kNameSize = 0x1b;
    static constexpr int kMaxName = 24;   // the letters one can type (2d9c:0588)

    struct Entry {
        std::string name;
        int minutes = 0;
    };
    std::vector<Entry> entries;

    // From the file's bytes (153b:1b1c); false if they are not a hall of fame
    bool parse(const std::vector<uint8_t>& bytes);
    std::vector<uint8_t> bytes() const;
    // A new game with that many minutes left (153b:19f4), its name empty:
    // before the first one with as many or fewer; with five already, the
    // last one goes (also when the new one is worse than all of them). Its
    // place
    int insert(int minutes);
};

// Ours: the hall of fame kept in UserData/pop2dos/PRINCE.HOF (the engine
// never writes into the game's folder); until there is one, the copy's own
// PRINCE.HOF is read, if it has one
HallOfFame loadHallOfFame(const GameFiles& files);
// False if it cannot be written
bool saveHallOfFame(const HallOfFame& hall);

// The screen of the hall of fame
class HallOfFameScreen {
public:
    using Palette = PictureSet::Palette;

    // Its pictures (the set 8000), fonts (10 to 13) and texts (TXT4 8009,
    // 8010, 8012) from PRINCE.DAT, the texts' letters from PRINCE.EXE's
    // table (DS:2500). False if something is missing
    bool load(const DatFile& prince, const ProgramData& program);
    // Its colours in the first row of the palette (2e99:0034 with the set)
    void putColours(Palette& palette) const { set_.putColours(palette); }

    // The whole screen with these names (153b:03dc, 153b:17f2)
    void draw(Canvas& canvas, const HallOfFame& hall) const;
    // The box where the name of row `row` is typed, with the letters typed
    // so far and the cursor after the first `cursor` of them, shown or not
    // (153b:18fc, 2d9c:00a0, 153b:000c)
    void drawEditing(Canvas& canvas, int row, const std::string& name, int cursor, bool cursorShown) const;
    // The box gone, the name written in its row (153b:1684)
    void drawName(Canvas& canvas, int row, const std::string& name) const;
    // The place of row `row`'s name (153b:17ba), and of its box
    static Rect nameRect(int row);
    static Rect boxRect(int row);
    // True if `name` with the letter `c` added still fits in the box
    // (2d9c:0236: its width and the letters one can type)
    bool fits(const std::string& name, char c) const;

private:
    // A text in a rectangle as 153b:00b4 writes it: its shadow, the letters,
    // their highlight; `vertical` and `horizontal` -1 top or left, 0 the
    // middle, 1 bottom or right (2129:64fe); `big` the fonts 12 and 13;
    // `selected` the colours of the chosen line
    void write(Canvas& canvas, const std::string& text, const Rect& rect, int vertical, int horizontal, bool big,
               bool selected) const;
    // At a point: the baseline's row and the left (2129:50d8, 4cb4)
    void writeAt(Canvas& canvas, const std::string& text, int baseline, int left) const;

    mutable PictureSet set_;   // (its pictures are read when first used)
    Font body_, highlight_, bigBody_, bigHighlight_;
    std::string title_, name_, time_;
};

} // namespace pop2dos
