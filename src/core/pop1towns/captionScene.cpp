// Words over a picture (see captionScene.h)

#include "core/pop1towns/captionScene.h"

#include "core/pop1towns/textLine.h"

namespace pop1towns {

namespace {
// SUBPROG.COM (at 2810:0000: an address is its offset)
constexpr size_t kPlaces = 0x5a0c;       // where a text's first line goes, by its number
constexpr size_t kLineSteps = 0x5a0e;    // from a line to the next
constexpr size_t kTexts = 0x5a18;        // the texts
constexpr size_t kRowOrder = 0x6144;     // the dissolves' order of rows (8)
constexpr size_t kLineMasks = 0x614c;    // a line's dissolve: a mask a step (16)
constexpr size_t kDarkMasks = 0x615c;    // the darkening: the pixels cleared at each step (16)
constexpr size_t kColours = 0x6118;      // a line's colours: blue's pattern a row
constexpr size_t kLast = 0x616c;
// The work memory: the line at 0, its outline after it
constexpr size_t kLine = 0;
constexpr size_t kOutline = kTextLineSize;
// The waits, in frames
constexpr int kSteps = 16;
constexpr int kDarkFrames = 3;
constexpr int kPause = 0x1e;
constexpr int kEndWait = 0x188;
} // namespace

bool CaptionScene::load(const std::vector<uint8_t>& subprogram, const KanjiFont& font, std::string& error)
{
    if (subprogram.size() < kLast) {
        error = "SUBPROG.COM of the CD is too short";
        return false;
    }
    subprogram_ = &subprogram;
    font_ = &font;
    return true;
}

uint16_t CaptionScene::word(size_t at) const
{
    const std::vector<uint8_t>& sub = *subprogram_;
    return at + 1 < sub.size() ? uint16_t(sub[at] | sub[at + 1] << 8) : 0;
}

void CaptionScene::start(int text)
{
    work_.assign(0x10000, 0);
    text_ = word(kTexts + size_t(text) * 2);
    at_ = word(kPlaces + size_t(text) * 2);
    lineStep_ = word(kLineSteps + size_t(text) * 2);
    phase_ = Phase::Darken;
    frames_ = 0;
}

void CaptionScene::darken(Screen& screen, int step) const
{
    // One row of every 8, a mask of its pixels cleared in the 3 planes
    const std::vector<uint8_t>& sub = *subprogram_;
    const uint8_t mask = sub[kDarkMasks + size_t(step)];
    for (int row = sub[kRowOrder + size_t(step & 7)]; row < kScreenHeight; row += 8)
        for (auto& plane : screen.pages[0].planes)
            for (int x = 0; x < kRowBytes; ++x)
                plane[size_t(row * kRowBytes + x)] &= uint8_t(~mask);
}

void CaptionScene::drawLine(Screen& screen, int step) const
{
    // One row of every 8 of the line through a mask: first its outline
    // cleared, then its letters: red and green, and blue as the row's
    // colour says (yellow to white)
    const std::vector<uint8_t>& sub = *subprogram_;
    const uint8_t mask = sub[kLineMasks + size_t(step)];
    const int first = sub[kRowOrder + size_t(step & 7)];
    size_t colour = kColours + size_t(first);
    Page& page = screen.pages[0];
    for (int row = first; row < kTextLineRows; row += 8, colour += 8) {
        const uint8_t blue = sub[colour];
        for (int x = 0; x < kTextLineBytes; ++x) {
            const size_t to = size_t(at_ + row * kRowBytes + x) & (kPageMemory - 1);
            const uint8_t outline = work_[kOutline + size_t(row * kTextLineBytes + x)] & mask;
            const uint8_t letters = work_[kLine + size_t(row * kTextLineBytes + x)] & mask;
            for (auto& plane : page.planes)
                plane[to] &= uint8_t(~outline);
            page.planes[0][to] |= uint8_t(letters & blue);
            page.planes[1][to] |= letters;
            page.planes[2][to] |= letters;
        }
    }
}

void CaptionScene::beginLine(Screen& screen)
{
    // 2810:40a4: the next line made, its dissolve's first step drawn at once
    text_ = drawTextLine(work_, kLine, kOutline, *subprogram_, text_, *font_);
    drawLine(screen, 0);
    phase_ = Phase::Line;
    frames_ = 1;
}

bool CaptionScene::tick(Screen& screen)
{
    switch (phase_) {
    case Phase::Darken:
        if (frames_ % kDarkFrames == 0)
            darken(screen, frames_ / kDarkFrames);
        if (++frames_ < kSteps * kDarkFrames)
            return true;
        beginLine(screen);
        return true;
    case Phase::Line:
        if (frames_ < kSteps) {
            drawLine(screen, frames_++);
            return true;
        }
        at_ += lineStep_;
        phase_ = Phase::Pause;
        frames_ = 0;
        return true;
    case Phase::Pause:
        if (++frames_ < kPause)
            return true;
        frames_ = 0;
        if (word(text_) != 0) {
            beginLine(screen);
            return true;
        }
        phase_ = Phase::End;
        return true;
    case Phase::End:
        if (++frames_ < kEndWait)
            return true;
        phase_ = Phase::Done;
        return false;
    case Phase::Done:
        break;
    }
    return false;
}

} // namespace pop1towns
