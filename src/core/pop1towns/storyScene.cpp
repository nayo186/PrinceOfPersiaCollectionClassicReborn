// A page of the story (see storyScene.h)

#include "core/pop1towns/storyScene.h"

#include <algorithm>
#include <cstring>

#include "core/pop1towns/picture.h"
#include "core/pop1towns/textLine.h"

namespace pop1towns {

namespace {
// SUBPROG.COM (at 2810:0000: an address is its offset)
constexpr size_t kTexts = 0x5a10;        // the 4 pages' texts (Shift-JIS words)
constexpr size_t kFadeMasks = 0x6110;    // the rows that fade: 8 masks
constexpr uint16_t kColours = 0x6118;    // a line's colours, a byte a row
// The work memory ([f2cd]): the screen kept under the text (a plane each
// 0x2000 bytes, 128 rows of 64), the lines (8 slots of 20 rows of 64 from
// 0x6000), their outlines (0x2800 further) and the text's rows (0xb000: a
// line's row and its colour, 4 bytes each)
constexpr size_t kWorkBytes = 0x10000;
constexpr size_t kKeptPlane = 0x2000;
constexpr uint16_t kLines = 0x6000;
constexpr uint16_t kSlotBytes = 0x500;
constexpr uint16_t kOutline = 0x2800;
constexpr size_t kRows = 0xb000;
constexpr int kTextRows = 0x80;
constexpr int kTextBytes = 0x40;
constexpr uint16_t kBlank = 0xffff;      // a row put back whole
constexpr uint16_t kUnderPicture = 0xfffe;  // only the moving picture's columns
// Where the text goes on the screen (0x1188 + 0x3e80: row 256, column 64)
constexpr int kTextAt = 0x5008;
// The pictures that move: the pool (OPEN11-12) and the tower (OPEN32-33)
constexpr int kPoolAt = 0x0f20 + 0x3e80;
constexpr int kPoolRows = 0x55;
constexpr int kPoolBytes = 25;
constexpr int kPoolFrame = kPoolRows * kPoolBytes * 3;   // 0x18e7
constexpr int kPoolUnder = 0x4d;                          // its rows under the text's top
constexpr int kPoolAbove = 8;                             // its rows above it
constexpr int kTowerAt = 0x5529 - 0x3e80;
constexpr int kTowerRows = 0x6c;
constexpr int kTowerBytes = 14;
constexpr int kTowerFrame = kTowerRows * kTowerBytes * 3; // 0x11b8
// The waits, in frames
constexpr int kFirstWait = 0x0f;
constexpr int kStepFrames = 4;
constexpr uint16_t kLastRow = 0x94;      // the page ends when the line's row gets here
} // namespace

bool StoryScene::load(const std::vector<uint8_t>& subprogram, const KanjiFont& font, std::string& error)
{
    if (subprogram.size() < kFadeMasks + 0x20) {
        error = "SUBPROG.COM of the CD is too short";
        return false;
    }
    subprogram_ = &subprogram;
    font_ = &font;
    return true;
}

uint16_t StoryScene::word(size_t at) const
{
    return uint16_t(work_[at & 0xffff] | work_[(at + 1) & 0xffff] << 8);
}

void StoryScene::setWord(size_t at, uint16_t value)
{
    work_[at & 0xffff] = uint8_t(value);
    work_[(at + 1) & 0xffff] = uint8_t(value >> 8);
}

namespace {
// Rows of `bytes` from a page to a buffer (plane by plane, as 2810:3947)
void keep(const Page& page, int at, int rows, int bytes, uint8_t* to)
{
    for (int p = 0; p < 3; ++p)
        for (int row = 0; row < rows; ++row) {
            std::memcpy(to, page.planes[size_t(p)].data() + at + row * kRowBytes, size_t(bytes));
            to += bytes;
        }
}

// The same rows back to a page
void put(Page& page, int at, int rows, int bytes, const uint8_t* from)
{
    for (int p = 0; p < 3; ++p)
        for (int row = 0; row < rows; ++row) {
            std::memcpy(page.planes[size_t(p)].data() + at + row * kRowBytes, from, size_t(bytes));
            from += bytes;
        }
}
} // namespace

void StoryScene::start(Screen& screen, int page, const std::vector<uint8_t>& first,
                       const std::vector<uint8_t>& second)
{
    page_ = page;
    // 2810:37ab: page 0 written; what it shows under the text kept, the
    // rest of the work memory cleared
    writePage_ = 0;
    work_.assign(kWorkBytes, 0);
    for (int p = 0; p < 3; ++p)
        for (int row = 0; row < kTextRows; ++row)
            std::memcpy(work_.data() + size_t(p) * kKeptPlane + size_t(row) * kTextBytes,
                        screen.pages[0].planes[size_t(p)].data() + kTextAt + row * kRowBytes, kTextBytes);
    // 2810:386c: the frames of the picture that moves, from page 1
    Page& hidden = screen.pages[1];
    if (page == 1) {
        frames_.assign(size_t(kPoolFrame) * 3, 0);
        keep(hidden, kPoolAt, kPoolRows, kPoolBytes, frames_.data());
        drawPicture(first, hidden, kPoolAt);
        keep(hidden, kPoolAt, kPoolRows, kPoolBytes, frames_.data() + kPoolFrame);
        drawPicture(second, hidden, kPoolAt);
        keep(hidden, kPoolAt, kPoolRows, kPoolBytes, frames_.data() + kPoolFrame * 2);
        drawPicture(first, hidden, kPoolAt);
    } else if (page == 3) {
        frames_.assign(size_t(kTowerFrame) * 3, 0);
        keep(hidden, kTowerAt, kTowerRows, kTowerBytes, frames_.data());
        drawPicture(first, hidden, kTowerAt);
        keep(hidden, kTowerAt, kTowerRows, kTowerBytes, frames_.data() + kTowerFrame);
        drawPicture(second, hidden, kTowerAt);
        keep(hidden, kTowerAt, kTowerRows, kTowerBytes, frames_.data() + kTowerFrame * 2);
    }
    const std::vector<uint8_t>& sub = *subprogram_;
    text_ = uint16_t(sub[kTexts + size_t(page) * 2] | sub[kTexts + size_t(page) * 2 + 1] << 8);
    lineRow_ = 0x17;
    slot_ = 0xffff;
    animations_ = 0;
    started_ = false;
    frame_ = 0;
}

void StoryScene::animate(Screen& screen)
{
    Page& page = screen.pages[size_t(writePage_)];
    const uint16_t count = animations_++;
    if (page_ == 1) {
        if (count % 5 >= 2)
            return;
        const uint8_t* frame = frames_.data() + size_t((count / 5) % 3) * kPoolFrame;
        // The text's empty rows put back under it, and the frame's rows
        // that are under the text's top kept as what is under the text
        for (int row = 0; row < kPoolUnder; ++row)
            if (word(kRows + size_t(row) * 4) == 0)
                setWord(kRows + size_t(row) * 4, kUnderPicture);
        const int column = (kPoolAt + kPoolAbove * kRowBytes - kTextAt) % kRowBytes;
        for (int p = 0; p < 3; ++p)
            for (int row = 0; row < kPoolUnder; ++row)
                std::memcpy(work_.data() + size_t(p) * kKeptPlane + size_t(row) * kTextBytes + size_t(column),
                            frame + size_t(p) * kPoolRows * kPoolBytes + size_t(kPoolAbove + row) * kPoolBytes,
                            kPoolBytes);
        for (int p = 0; p < 3; ++p)
            for (int row = 0; row < kPoolAbove; ++row)
                std::memcpy(page.planes[size_t(p)].data() + kPoolAt + row * kRowBytes,
                            frame + size_t(p) * kPoolRows * kPoolBytes + size_t(row) * kPoolBytes, kPoolBytes);
    } else if (page_ == 3) {
        int which = count % 4;
        if (which == 3)
            which = 1;
        put(page, kTowerAt, kTowerRows, kTowerBytes, frames_.data() + size_t(which) * kTowerFrame);
    }
}

void StoryScene::drawText(Screen& screen)
{
    Page& page = screen.pages[size_t(writePage_)];
    const std::vector<uint8_t>& sub = *subprogram_;
    const int pictureColumn = (kPoolAt + kPoolAbove * kRowBytes - kTextAt) % kRowBytes;
    for (int row = 0; row < kTextRows; ++row) {
        const size_t entry = kRows + size_t(row) * 4;
        const uint16_t line = word(entry);
        if (line == 0)
            continue;
        const int screenAt = kTextAt + row * kRowBytes;
        const size_t keptAt = size_t(row) * kTextBytes;
        if (line == kUnderPicture) {
            setWord(entry, 0);
            for (int p = 0; p < 3; ++p)
                std::memcpy(page.planes[size_t(p)].data() + screenAt + pictureColumn,
                            work_.data() + size_t(p) * kKeptPlane + keptAt + size_t(pictureColumn), kPoolBytes);
            continue;
        }
        for (int p = 0; p < 3; ++p)
            std::memcpy(page.planes[size_t(p)].data() + screenAt, work_.data() + size_t(p) * kKeptPlane + keptAt,
                        kTextBytes);
        if (line == kBlank)
            continue;
        // The outline in black, then the letters: blue only where the
        // row's colour has it, red and green everywhere (yellow to white);
        // the top and bottom 8 rows through a mask that fades them
        uint8_t mask = 0xff;
        if (row < 8)
            mask = sub[kFadeMasks + size_t(row & 7)];
        else if (row >= kTextRows - 8)
            mask = sub[kFadeMasks + size_t(kTextRows - 1 - row)];
        const uint8_t colour = sub[word(entry + 2)];
        for (int k = 0; k < kTextBytes; ++k) {
            const uint8_t outline = work_[(line + kOutline + k) & 0xffff] & mask;
            const uint8_t letters = work_[(line + k) & 0xffff] & mask;
            for (int p = 0; p < 3; ++p) {
                uint8_t& at = page.planes[size_t(p)][size_t(screenAt + k)];
                at = uint8_t((at & ~outline) | (p == 0 ? letters & colour : letters));
            }
        }
    }
}

void StoryScene::renderLine(int slot)
{
    const size_t base = kLines + size_t(slot) * kSlotBytes;
    text_ = drawTextLine(work_, base, (base + kOutline) & 0xffff, *subprogram_, text_, *font_);
}

void StoryScene::scroll()
{
    const std::vector<uint8_t>& sub = *subprogram_;
    std::memmove(work_.data() + kRows, work_.data() + kRows + 4, size_t(kTextRows - 1) * 4);
    const size_t last = kRows + size_t(kTextRows - 1) * 4;
    ++lineRow_;
    if (lineRow_ < 0x18) {
        uint16_t line = 0;
        uint16_t colour = 0;
        if (lineRow_ < 0x12) {
            // A row of the line, a colour further
            line = uint16_t((((slot_ & 0xff) * 0x14 + lineRow_) << 6) + kLines);
            colour = uint16_t(word(last + 2) + 1);
        } else if (lineRow_ < 0x14) {
            line = kBlank;
        }
        setWord(last, line);
        setWord(last + 2, colour);
        return;
    }
    setWord(last, 0);
    if (sub[text_] == 0 && sub[size_t(text_) + 1] == 0)
        return;
    // The next line, in the next of the 8 slots
    lineRow_ = 0;
    slot_ = uint16_t((slot_ + 1) & 7);
    setWord(last, uint16_t(kLines + slot_ * kSlotBytes));
    setWord(last + 2, kColours);
    renderLine(slot_);
}

bool StoryScene::tick(Screen& screen)
{
    if (!started_) {
        if (++frame_ >= kFirstWait) {
            started_ = true;
            frame_ = 0;
        }
        return true;
    }
    if (frame_ % kStepFrames == 0) {
        // 2810:3812: the page drawn last shown, the other one drawn
        screen.shown = writePage_;
        writePage_ ^= 1;
        animate(screen);
        drawText(screen);
        scroll();
    }
    ++frame_;
    return !(frame_ % kStepFrames == 0 && lineRow_ >= kLastRow);
}

} // namespace pop1towns
