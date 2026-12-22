// The FM Towns game's end (see ending.h)

#include "core/pop1towns/ending.h"

#include <algorithm>
#include <utility>

#include "core/pop1towns/picture.h"

namespace pop1towns {

namespace {
// SUBPROG.COM's tables (it is loaded at 0: its addresses are its offsets)
constexpr size_t kClipKeys = 0x56d5;     // 2810:56d5: each clip's keys (a word count, the words)
constexpr size_t kWindows = 0x61dc;      // 2810:61dc: where each clip's black frame stops
constexpr size_t kPauses = 0x6236;       // 2810:6236: the pause after it (count, a word unused here)
constexpr size_t kNames = 0x62e7;        // 2810:62e7: each clip's names
constexpr size_t kGlyphOf = 0x625a;      // 2810:625a: a character's letter of EFONT.DAT (from 1)
constexpr size_t kWidths = 0x62ba;       // 2810:62ba: each letter's width
constexpr size_t kShades = 0x612a;       // 2810:612a: the names' dither, a row each
constexpr size_t kTablesEnd = 0x6400;
constexpr int kClips = 9;
constexpr int kGlyphBytes = 0x48;        // 24 rows of 3 bytes
constexpr int kGlyphRows = 24;
constexpr int kLineRows = 24;            // a line of names rises in 24 rows
constexpr int kRight = kScreenWidth - 1;
constexpr int kBottom = kScreenHeight - 1;
constexpr int kMaskBytes = 0x3e80 * 2;   // 2810:51d9: the names' mask
// 1000:0883: the three pictures, where they go (row * 80 + byte) and how
// long they stay after their dissolve
struct Shot {
    int number;
    int at;
    int frames;
};
constexpr Shot kShots[] = {{1, 0, 0x310}, {2, 0xc93, 0x310}, {3, 0xc93, 0x4b0}};
constexpr int kShotWait = 0x50;          // 1000:097f: before each dissolve
constexpr int kDissolveSteps = 16;       // 1000:ad8a, 1000:aca9: 3 frames a step
constexpr int kDissolveFrames = 3;
constexpr int kFineSteps = 64;           // 1000:ad03, 2810:5804
constexpr int kEndTrack = 11;            // 1000:085e: the CD's track, again and again
constexpr int kPalaceWait = 0x230;       // 1000:0909: the last names, the palace drawn behind
constexpr int kTheEndSong = 0x17;        // 1000:091f
constexpr int kTheEndAt = 0x2a43;        // 2810:57bb: ENDING5.DAT
constexpr int kSkyAt = 0xc9d;            // 2810:589e
constexpr int kOtherAt = 0xcb2;          // 2810:58bc
constexpr int kStillFrames = 7;          // 2810:587a: the first dissolve's steps
constexpr int kMovingFrames = 5;         // 2810:57e1: the moving pictures' steps
constexpr int kFirstMoves = 0x15b;       // 2810:57d4
constexpr int kLastMoves = 0xd2;         // 2810:57ed
constexpr int kMovingPictures = 6;       // ENDING6.DAT: two sets of 6
} // namespace

bool Ending::load(const GameCd& cd, const std::vector<uint8_t>& subprogram, std::string& error)
{
    if (subprogram.size() < kTablesEnd) {
        error = "SUBPROG.COM is too short for the end's tables";
        return false;
    }
    subprogram_ = subprogram;
    pictures_.assign(6, {});
    for (int n = 0; n < 6; ++n) {
        const std::string name = "ENDING" + std::to_string(n + 1) + ".DAT";
        if (!cd.diskFile(name, pictures_[size_t(n)])) {
            error = name + " of the CD cannot be read";
            return false;
        }
    }
    if (!cd.diskFile("EFONT.DAT", font_)) {
        error = "EFONT.DAT of the CD cannot be read";
        return false;
    }
    // ENDING6.DAT: a word for where each of its 12 pictures starts
    const std::vector<uint8_t>& set = pictures_[5];
    moving_.clear();
    for (int k = 0; k < 2 * kMovingPictures; ++k) {
        const size_t at = size_t(k) * 2;
        const size_t from = at + 1 < set.size() ? size_t(set[at] | set[at + 1] << 8) : set.size();
        if (from >= set.size()) {
            error = "ENDING6.DAT is too short";
            return false;
        }
        moving_.emplace_back(set.begin() + std::ptrdiff_t(from), set.end());
    }
    return true;
}

uint16_t Ending::word(size_t at) const
{
    return at + 1 < subprogram_.size() ? uint16_t(subprogram_[at] | subprogram_[at + 1] << 8) : 0;
}

void Ending::frames(int count)
{
    for (int k = 0; k < count; ++k)
        task_.wait();
}

void Ending::toBlack()
{
    // 1000:ac73: page 1 shown copied to page 0 first; page 0 dissolved;
    // both pages cleared (1000:6f21), page 0 shown
    if (screen_.shown != 0) {
        screen_.pages[0] = screen_.pages[1];
        screen_.shown = 0;
    }
    for (int step = 0; step < kDissolveSteps; ++step) {
        screen_.dissolveOut(step);
        frames(kDissolveFrames);
    }
    for (Page& page : screen_.pages)
        page.clear();
}

void Ending::draw(int number, int page, int at)
{
    drawPicture(pictures_[size_t(number - 1)], screen_.pages[size_t(page)], at);
}

void Ending::pictures()
{
    // 1000:0852: to black; the CD's track 11 (1000:0855); page 0 shown, 1
    // drawn
    toBlack();
    if (onCdTrack)
        onCdTrack(kEndTrack, true);
    screen_.shown = 0;
    // 1000:097b: each picture on page 1, dissolved onto page 0
    for (const Shot& shot : kShots) {
        draw(shot.number, 1, shot.at);
        frames(kShotWait);
        for (int step = 0; step < kDissolveSteps; ++step) {
            screen_.dissolveIn(step);
            frames(kDissolveFrames);
        }
        frames(shot.frames);
    }
}

void Ending::clipKeys(int clip, std::vector<uint8_t>& keys) const
{
    // 2810:56bb: copied to the keys' first segment
    keys.assign(0x6000, 0);
    const size_t from = word(kClipKeys + 2 * size_t(clip - 1));
    const size_t count = word(from);
    for (size_t k = 0; k < 2 * count && k < 0x2000 && from + 2 + k < subprogram_.size(); ++k)
        keys[k] = subprogram_[from + 2 + k];
}

void Ending::clearBox(int left, int top, int right, int bottom)
{
    // 2810:55b3: corners in any order, kept on the screen; its pixels
    // (both corners' too) cleared on the 3 planes
    if (left > right)
        std::swap(left, right);
    if (top > bottom)
        std::swap(top, bottom);
    left = std::max(left, 0);
    right = std::min(right, kRight);
    top = std::max(top, 0);
    bottom = std::min(bottom, kBottom);
    if (left > kRight || right < 0 || top > kBottom || bottom < 0)
        return;
    Page& page = screen_.pages[size_t(screen_.shown & 1)];
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x) {
            const size_t at = size_t(y * kRowBytes + x / 8);
            const uint8_t bit = uint8_t(0x80 >> (x & 7));
            for (auto& plane : page.planes)
                plane[at] = uint8_t(plane[at] & ~bit);
        }
}

void Ending::closeIn(int clip)
{
    // 2810:50db: 16 steps from the whole screen to the clip's window; each
    // clears the bands between the frame of this step and the next one's
    // (1 pixel bigger)
    const size_t window = word(kWindows + 2 * size_t(clip));
    int target[4];
    for (int k = 0; k < 4; ++k)
        target[k] = int16_t(word(window + 2 * size_t(k)));
    const int whole[4] = {0, 0, kRight, kBottom};
    for (int cx = 16; cx >= 1; --cx) {
        // 2810:515d
        int now[4], next[4];
        for (int k = 0; k < 4; ++k) {
            now[k] = (whole[k] - target[k]) * cx / 16 + target[k];
            next[k] = target[k] + (whole[k] - target[k]) * (cx - 1) / 16;
        }
        const int outerLeft = now[0], outerTop = now[1], outerRight = now[2], outerBottom = now[3];
        const int innerLeft = next[0] - 1, innerTop = next[1] - 1;
        const int innerRight = next[2] + 1, innerBottom = next[3] + 1;
        // 2810:5518
        clearBox(outerLeft, outerTop, outerRight, innerTop);
        clearBox(outerLeft, innerTop, innerLeft, innerBottom);
        clearBox(innerRight, innerTop, outerRight, innerBottom);
        clearBox(outerLeft, innerBottom, outerRight, outerBottom);
        frames(2);
    }
}

void Ending::letter(int glyph, int x, int row)
{
    // 2810:52a4: or'ed in, shifted to its pixel
    const size_t from = size_t(glyph) * kGlyphBytes;
    const int shift = x & 7;
    size_t at = size_t(row) * kRowBytes + size_t(x >> 3);
    for (int r = 0; r < kGlyphRows; ++r) {
        for (int k = 0; k < 3; ++k) {
            const uint8_t bits = from + size_t(r * 3 + k) < font_.size() ? font_[from + size_t(r * 3 + k)] : 0;
            if (at + 1 < mask_.size()) {
                mask_[at] = uint8_t(mask_[at] | bits >> shift);
                mask_[at + 1] = uint8_t(mask_[at + 1] | (bits << (8 - shift) & 0xff));
            }
            ++at;
        }
        at += kRowBytes - 3;
    }
}

int Ending::letterWidth(uint8_t c) const
{
    if (c == ' ')
        return 16;
    const int glyph = (subprogram_[kGlyphOf + size_t(c - 0x20) % 0x60] - 1) & 0xff;
    return subprogram_[kWidths + size_t(glyph)];
}

void Ending::ownLetter(const HeadingGlyph& glyph, int x, int row)
{
    for (int r = 0; r < kGlyphRows; ++r) {
        const uint32_t bits = glyph.rows[size_t(r)] << 8 >> (x & 7);
        const size_t at = size_t(row + r) * kRowBytes + size_t(x >> 3);
        for (size_t k = 0; k < 4; ++k)
            if (at + k < mask_.size())
                mask_[at + k] = uint8_t(mask_[at + k] | bits >> (24 - 8 * k));
    }
}

void Ending::translateHeadings(const std::vector<std::u32string>& headings)
{
    headings_ = headings;
}

void Ending::names(int clip, int offset)
{
    // 2810:51d3: the mask cleared; the names' place, then lines of (left,
    // rows down from the last line, the text: 0x0d the next line, 0 the end)
    mask_.assign(kMaskBytes + kRowBytes, 0);
    size_t p = word(kNames + 2 * size_t(clip));
    column_ = word(p);
    row_ = word(p + 2);
    p += 4;
    lines_.clear();
    left_ = kRight;
    right_ = 0;
    int y = 0;
    bool more = true;
    while (more && p + 4 <= subprogram_.size()) {
        int x = word(p);
        y = uint16_t(y + word(p + 2));
        p += 4;
        // Not the original's: a translated heading (the first line) in our
        // letters, its middle where the original's was
        const std::u32string* heading = lines_.empty() && size_t(clip) < headings_.size() && !headings_[size_t(clip)].empty()
                                            ? &headings_[size_t(clip)]
                                            : nullptr;
        if (heading != nullptr) {
            int oldWidth = 0;
            size_t end = p;
            for (; end < subprogram_.size() && subprogram_[end] != 0 && subprogram_[end] != 0x0d; ++end)
                oldWidth += letterWidth(subprogram_[end]);
            int newWidth = 0;
            for (const char32_t c : *heading)
                if (const HeadingGlyph* glyph = headingGlyph(c))
                    newWidth += glyph->advance;
            x = std::max(0, x + (oldWidth - newWidth) / 2);
            left_ = std::min(left_, x);
            lines_.push_back({x, y});
            for (const char32_t c : *heading)
                if (const HeadingGlyph* glyph = headingGlyph(c)) {
                    ownLetter(*glyph, x, y);
                    x += glyph->advance;
                }
            right_ = std::max(right_, x);
            more = end < subprogram_.size() && subprogram_[end] == 0x0d;
            p = end + 1;
            continue;
        }
        left_ = std::min(left_, x);
        lines_.push_back({x, y});
        for (;;) {
            const uint8_t c = p < subprogram_.size() ? subprogram_[p++] : 0;
            if (c == 0 || c == 0x0d) {
                right_ = std::max(right_, x);
                more = c != 0;
                break;
            }
            if (c == ' ') {
                x += 16;
                continue;
            }
            const int glyph = (subprogram_[kGlyphOf + size_t(c - 0x20) % 0x60] - 1) & 0xff;
            letter(glyph, x, y);
            x += letterWidth(c);
        }
    }
    // 2810:52fd: risen a row each 2 frames
    for (int step = 0; step < kLineRows; ++step) {
        riseStep(step, offset);
        frames(2);
    }
}

void Ending::riseStep(int step, int offset)
{
    // 2810:5328: each line's 24 rows a row up (the top one lost), its
    // bottom row cleared and drawn with the mask's next row: the dither of
    // this row on two planes, the third set (the first line in other
    // colours)
    Page& page = screen_.pages[size_t(screen_.shown & 1)];
    const int words = (((right_ | 0xf) - left_) & 0xffff) / 16 + 1;
    const int bytes = 2 * words;
    const int base = (row_ * kRowBytes + column_ + offset * 2) & (kPageMemory - 1);
    const uint8_t shade = subprogram_[kShades + size_t(step)];
    const auto wrap = [](int at) { return size_t(at & (kPageMemory - 1)); };
    for (size_t k = 0; k < lines_.size(); ++k) {
        const int top = base + lines_[k].row * kRowBytes;
        for (int r = 0; r < kLineRows - 1; ++r)
            for (auto& plane : page.planes)
                for (int b = 0; b < bytes; ++b)
                    plane[wrap(top + r * kRowBytes + b)] = plane[wrap(top + (r + 1) * kRowBytes + b)];
        const int bottom = top + (kLineRows - 1) * kRowBytes;
        const uint8_t tiles[3] = {k == 0 ? uint8_t(0xff) : shade, k == 0 ? shade : uint8_t(0xff), 0xff};
        const size_t from = size_t(lines_[k].row + step) * kRowBytes;
        for (int b = 0; b < bytes; ++b) {
            const uint8_t bits = from + size_t(b) < mask_.size() ? mask_[from + size_t(b)] : 0;
            for (size_t p = 0; p < 3; ++p)
                page.planes[p][wrap(bottom + b)] = uint8_t(tiles[p] & bits);
        }
    }
}

void Ending::credits(int clip)
{
    // 2810:50ca with the clip's number less 1
    const int c = std::clamp(clip, 1, kClips) - 1;
    closeIn(c);
    // 2810:5186: a pause of 2 frames a step; each step but the last moved
    // the screen's start once (its write to the screen's chip is not in
    // MAIN.COM's vertical blank, 1000:a1c6: the screen stays), and the names
    // go where it would have moved them
    int count = int16_t(word(kPauses + 4 * size_t(c)));
    const int move = int16_t(word(kPauses + 4 * size_t(c) + 2));
    int offset = 0;
    for (;;) {
        frames(2);
        if (count == 1)
            break;
        offset = (offset + move) & 0x3fff;
        if (--count == 0)
            break;
    }
    names(c, offset);
    // 1000:095e: the page shown copied to the other one; page 0 shown
    const int shown = screen_.shown & 1;
    screen_.pages[size_t(shown ^ 1)] = screen_.pages[size_t(shown)];
    screen_.shown = 0;
}

void Ending::animate()
{
    // 2810:5880: the next of each set on page 0 (each counts 0 to 5)
    drawPicture(moving_[size_t(sky_)], screen_.pages[0], kSkyAt);
    sky_ = sky_ == kMovingPictures - 1 ? 0 : sky_ + 1;
    drawPicture(moving_[size_t(other_ + kMovingPictures)], screen_.pages[0], kOtherAt);
    other_ = other_ == kMovingPictures - 1 ? 0 : other_ + 1;
}

void Ending::fineIn(bool still)
{
    // 2810:5804
    for (int step = 0; step < kFineSteps; ++step) {
        screen_.fineDissolveIn(step);
        if (!still)
            animate();
        frames(still ? kStillFrames : kMovingFrames);
    }
}

void Ending::finale()
{
    // 1000:08da: the palace on page 1, behind the last names
    draw(4, 1, 0);
    frames(kPalaceWait);
    // 1000:0914: page 0 to black, in finer steps
    for (int step = 0; step < kFineSteps; ++step) {
        screen_.fineDissolveOut(step);
        frames(kDissolveFrames);
    }
    // 1000:0917: the music stopped, its own song
    if (onStop)
        onStop();
    if (onSong)
        onSong(kTheEndSong);
    // 2810:579f: the palace dissolved in; "The End" on page 1; the moving
    // pictures, then the palace with "The End" dissolved in under them
    fineIn(true);
    draw(5, 1, kTheEndAt);
    sky_ = 2;
    other_ = 0;
    for (int k = 0; k < kFirstMoves; ++k) {
        animate();
        frames(kMovingFrames);
    }
    fineIn(false);
    for (int k = 0; k < kLastMoves; ++k) {
        animate();
        frames(kMovingFrames);
    }
    // 1000:092b: the music stopped; (1000:0935 would wait for the FM chip's
    // song, but tests the flags the call before left: it goes on at once);
    // to black (1000:094f)
    if (onStop)
        onStop();
    toBlack();
}

} // namespace pop1towns
