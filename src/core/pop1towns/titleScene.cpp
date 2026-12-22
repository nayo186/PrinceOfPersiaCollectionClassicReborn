// The title's scene (see titleScene.h)

#include "core/pop1towns/titleScene.h"

#include "core/pop1towns/picture.h"

namespace pop1towns {

namespace {
// SUBPROG.COM's tables (it is loaded at 2810:0000: an address is its offset)
constexpr size_t kRowOrder = 0x6144;
constexpr size_t kBitOrder = 0x616c;
constexpr size_t kWaterMasks = 0x61cc;
// Where the pictures go (2810:49eb-4a06), as offsets in a plane
constexpr int kNameAt = 0x966;
constexpr int kCreditsAt = 0x6425;
constexpr int kByAt = 0x321d;
// TITLE4's place, kept and put back (2810:4bef, 2810:4c11): 54 rows of 22
// bytes; its dissolve takes the rows before 0x4290 (2810:4b36)
constexpr int kByRows = 0x36;
constexpr int kByBytes = 0x16;
constexpr int kByEnd = 0x4290;
// The lake's water (2810:4c5e): three parts, rows of so many bytes; one
// mask for each of their 79 rows (2810:4cdf)
struct WaterPart {
    int at;
    int rows;
    int bytes;
};
constexpr WaterPart kWater[] = {{0x5832, 0x27, 0x2d}, {0x646c, 0x1e, 0x17}, {0x6dd1, 0x0a, 0x0b}};
constexpr int kWaterRows = 0x4f;
// The steps, and the frames each one waits
constexpr int kDissolveSteps = 0x40;
constexpr int kCityFrames = 3;        // 2810:4ecd
constexpr int kStepFrames = 5;        // the others' (2810:4ad1, 4b46, 4a26, 4a53)
constexpr int kBeforeBy = 0x50;       // 2810:4a09
constexpr int kByHeld = 0x16;         // 2810:4a16, steps of 5 frames
constexpr int kNameHeld = 0x46;       // 2810:4a43
} // namespace

bool TitleScene::load(const GameCd& cd, const std::vector<uint8_t>& subprogram, std::string& error)
{
    if (!cd.diskFile("TITLE2.DAT", name_) || !cd.cdFile("TITLE3.DAT", credits_) ||
        !cd.diskFile("TITLE4.DAT", by_)) {
        error = "A picture of the title is missing (TITLE2.DAT, TITLE3.DAT or TITLE4.DAT)";
        return false;
    }
    if (subprogram.size() < kWaterMasks + 16) {
        error = "SUBPROG.COM of the CD is too short";
        return false;
    }
    for (size_t k = 0; k < rowOrder_.size(); ++k)
        rowOrder_[k] = subprogram[kRowOrder + k];
    for (size_t k = 0; k < bitOrder_.size(); ++k)
        bitOrder_[k] = subprogram[kBitOrder + k];
    for (size_t k = 0; k < waterMasks_.size(); ++k)
        waterMasks_[k] = uint16_t(subprogram[kWaterMasks + k * 2] | subprogram[kWaterMasks + k * 2 + 1] << 8);
    return true;
}

void TitleScene::enter(Step step)
{
    step_ = step;
    frames_ = 0;
}

void TitleScene::start(Screen& screen)
{
    // 2810:49bb: the water kept and moved once on page 1, then the city
    // dissolved in
    keepWater(screen.pages[1]);
    shimmer(screen.pages[1]);
    enter(Step::CityIn);
}

void TitleScene::dissolve(Screen& screen, int step, int first, int end, int bytes) const
{
    const uint8_t mask = bitOrder_[size_t(step)];
    for (int at = first + rowOrder_[size_t(step & 7)] * kRowBytes; at < end; at += 8 * kRowBytes) {
        for (int p = 0; p < 3; ++p) {
            const uint8_t* from = screen.pages[1].planes[size_t(p)].data() + at;
            uint8_t* to = screen.pages[0].planes[size_t(p)].data() + at;
            for (int k = 0; k < bytes; ++k)
                to[k] = uint8_t((from[k] & mask) | (to[k] & ~mask));
        }
    }
}

void TitleScene::keepWater(const Page& page)
{
    water_.clear();
    for (const WaterPart& part : kWater)
        for (int row = 0; row < part.rows; ++row)
            for (int p = 0; p < 3; ++p) {
                const uint8_t* from = page.planes[size_t(p)].data() + part.at + row * kRowBytes;
                water_.insert(water_.end(), from, from + part.bytes);
            }
}

void TitleScene::shimmer(Page& page)
{
    // A mask for each row, from the 8 that turn: every second time, the
    // even ones a bit to the left and the odd ones a bit to the right
    std::array<uint16_t, kWaterRows> masks{};
    for (int row = 0; row < kWaterRows; ++row)
        masks[size_t(row)] = waterMasks_[size_t(row & 7)];
    if ((++waterTurns_ & 1) == 0)
        for (size_t k = 0; k < waterMasks_.size(); k += 2) {
            waterMasks_[k] = uint16_t(waterMasks_[k] << 1 | waterMasks_[k] >> 15);
            waterMasks_[k + 1] = uint16_t(waterMasks_[k + 1] >> 1 | waterMasks_[k + 1] << 15);
        }
    // The water kept, through them (a word's low byte for the even bytes)
    size_t from = 0;
    int line = 0;
    for (const WaterPart& part : kWater)
        for (int row = 0; row < part.rows; ++row, ++line) {
            const uint16_t mask = masks[size_t(line)];
            for (int p = 0; p < 3; ++p) {
                uint8_t* to = page.planes[size_t(p)].data() + part.at + row * kRowBytes;
                for (int k = 0; k < part.bytes; ++k)
                    to[k] = uint8_t(water_[from++] & ((k & 1) ? mask >> 8 : mask & 0xFF));
            }
        }
}

bool TitleScene::tick(Screen& screen)
{
    // Each step's work at the start of its frames (the counter set to 0,
    // the work, then the wait for its frames)
    const int frames = step_ == Step::CityIn ? kCityFrames : kStepFrames;
    const bool stepStarts = frames_ % frames == 0;
    const int index = frames_ / frames;
    Page& page = screen.pages[1];
    switch (step_) {
    case Step::CityIn:
        if (stepStarts)
            dissolve(screen, index, 0, kPageBytes, kRowBytes);
        if (++frames_ < kDissolveSteps * kCityFrames)
            break;
        // 2810:49d7: the city behind TITLE4 kept, the three pictures drawn
        // on page 1
        behindBy_.clear();
        for (int row = 0; row < kByRows; ++row)
            for (int p = 0; p < 3; ++p) {
                const uint8_t* from = page.planes[size_t(p)].data() + kByAt + row * kRowBytes;
                behindBy_.insert(behindBy_.end(), from, from + kByBytes);
            }
        drawPicture(name_, page, kNameAt);
        drawPicture(credits_, page, kCreditsAt);
        drawPicture(by_, page, kByAt);
        enter(Step::Wait);
        break;
    case Step::Wait:
        if (++frames_ >= kBeforeBy)
            enter(Step::ByIn);
        break;
    case Step::ByIn:
    case Step::ByOut:
    case Step::NameIn:
        if (stepStarts) {
            if (step_ == Step::NameIn)
                dissolve(screen, index, 0, kPageBytes, kRowBytes);
            else
                dissolve(screen, index, kByAt, kByEnd, kByBytes);
            shimmer(screen.pages[0]);
        }
        if (++frames_ < kDissolveSteps * kStepFrames)
            break;
        if (step_ == Step::ByIn) {
            enter(Step::ByHeld);
        } else if (step_ == Step::ByOut) {
            enter(Step::NameIn);
        } else {
            enter(Step::NameHeld);
        }
        break;
    case Step::ByHeld:
    case Step::NameHeld:
        if (stepStarts)
            shimmer(screen.pages[0]);
        if (++frames_ < (step_ == Step::ByHeld ? kByHeld : kNameHeld) * kStepFrames)
            break;
        if (step_ == Step::NameHeld) {
            enter(Step::Done);
            break;
        }
        // 2810:4a31: the city put back behind TITLE4 on page 1, to dissolve
        // it away
        {
            size_t from = 0;
            for (int row = 0; row < kByRows; ++row)
                for (int p = 0; p < 3; ++p) {
                    uint8_t* to = page.planes[size_t(p)].data() + kByAt + row * kRowBytes;
                    for (int k = 0; k < kByBytes; ++k)
                        to[k] = behindBy_[from++];
                }
        }
        enter(Step::ByOut);
        break;
    case Step::Done:
        return false;
    }
    return step_ != Step::Done;
}

} // namespace pop1towns
