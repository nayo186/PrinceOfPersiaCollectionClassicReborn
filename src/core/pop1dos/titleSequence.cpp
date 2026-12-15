#include "core/pop1dos/titleSequence.h"

#include <algorithm>

#include "core/pop1dos/datFile.h"
#include "core/pop1dos/storyText.h"
#include "core/pop1dos/textFont.h"
#include "platform/userData.h"

#include <cstdio>

namespace pop1dos {

namespace {
// TITLE.DAT, as load_title_images (1000:22c6) loads it
constexpr uint16_t kStorySet = 40;          // palette row 11 (0x800)
constexpr uint16_t kStoryRowBits = 0x800;
constexpr uint16_t kPalaceSet = 50;         // palette row 12 (0x1000)
constexpr uint16_t kPalaceRowBits = 0x1000;
constexpr int kStoryRow = 11;

// Images of the palace set
constexpr int kPalace = 0;
constexpr int kPresents = 1;                // "Broderbund Software presents"
constexpr int kGameBy = 2;                  // "a game by Jordan Mechner"
constexpr int kGameName = 3;
constexpr int kCopyright = 4;
// Images of the story set
constexpr int kStoryFrame = 0;
constexpr int kStoryPage1 = 1;
constexpr int kStoryPage2 = 2;
constexpr int kStoryVictory = 3;
constexpr int kCredits = 4;

// The texts are one-colour images drawn in colour 15 of the story row
// (1cc8:8532 with 0x800, 15)
constexpr int kTextColour = kStoryRow * 16 + 15;

// The Hall of Fame (1000:3803, 1000:3932, 1000:333a)
constexpr int kHofEntries = 6;
constexpr int kHofEntrySize = 0x1D;
constexpr int kHofNameSize = 0x19;
constexpr int kHofMaxName = 0x18;
constexpr uint16_t kHofRects = 0x0EA4;      // a rectangle per entry
constexpr uint16_t kHofTimeFormat = 0x0F2F; // "%d:%02d"
// The Hall of Fame's texts: 0xb7 and 0xbe in VGA; white and black in the
// other modes (1000:333a, 1000:3932)
int hofColour()
{
    return graphicsMode() == GraphicsMode::Vga ? kStoryRow * 16 + 7 : 15;
}
int nameColour()
{
    return graphicsMode() == GraphicsMode::Vga ? kStoryRow * 16 + 14 : 0;
}
constexpr int kCursorTicks = 6;

// Fades (1cc8:1a47, 1cc8:1d1e): one step every 2 ticks
constexpr int kFadeStepTicks = 2;
// The left-to-right wipe (1000:1d99) copies 2 columns at a time without
// waiting for the timer: its speed depends on the PC. Measured on a video
// of the original: the whole screen in 10 ticks
constexpr int kWipeColumnsPerTick = 32;
} // namespace

bool TitleSequence::load(const std::string& gameFolder, std::string& error)
{
    std::string path = gameFolder;
    if (!path.empty() && path.back() != '/' && path.back() != '\\')
        path += '/';
    DatFile dat;
    if (!dat.open(path + "TITLE.DAT")) {
        error = dat.error();
        return false;
    }
    if (!loadImageSet(dat, kStorySet, kStoryRowBits, story_, error) ||
        !loadImageSet(dat, kPalaceSet, kPalaceRowBits, palace_, error))
        return false;
    // The pages and signs in the translation's language, if there is one
    missingLetters_ = translateTitleImages(story_, palace_, exe_ != nullptr && exe_->isV10());

    palette_.fill(0);
    for (const ImageSet* set : {&story_, &palace_})
        std::copy(set->colors.begin(), set->colors.end(), palette_.begin() + set->paletteRow * 48);
    // load_title_images(1) changes colour 14 of the story row, the
    // background of the pages: red 4, green 0, blue 24 (1cc8:7ba5)
    const int background = (kStoryRow * 16 + 14) * 3;
    for (int i = 0; i < 3; ++i)
        pageBackground_[i] = palette_[size_t(background + i)];
    palette_[background] = 4;
    palette_[background + 1] = 0;
    palette_[background + 2] = 24;
    // In EGA, the pages' value 14 as colour 1, blue (load_title_images)
    setEgaPageColour(1);

    loadHof();
    buildSteps();
    restart();
    return true;
}

// 1000:38db: the count, then the 6 entries
void TitleSequence::loadHof()
{
    hof_.clear();
    const std::string folder = platform::userDataFolder("");
    if (folder.empty())
        return;
    std::FILE* file = std::fopen((folder + "PRINCE.HOF").c_str(), "rb");
    if (!file)
        return;
    uint8_t bytes[2 + kHofEntries * kHofEntrySize] = {};
    const bool read = std::fread(bytes, 1, sizeof(bytes), file) == sizeof(bytes);
    std::fclose(file);
    if (!read)
        return;
    const int count = std::min(int(bytes[0] | (bytes[1] << 8)), kHofEntries);
    for (int i = 0; i < count; ++i) {
        const uint8_t* entry = bytes + 2 + i * kHofEntrySize;
        HofEntry e;
        for (int k = 0; k < kHofNameSize && entry[k] != 0; ++k)
            e.name += char(entry[k]);
        e.min = int16_t(entry[kHofNameSize] | (entry[kHofNameSize + 1] << 8));
        e.tick = entry[kHofNameSize + 2] | (entry[kHofNameSize + 3] << 8);
        hof_.push_back(e);
    }
}

// 1000:3886
void TitleSequence::saveHof() const
{
    const std::string folder = platform::userDataFolder("");
    if (folder.empty())
        return;
    uint8_t bytes[2 + kHofEntries * kHofEntrySize] = {};
    bytes[0] = uint8_t(hof_.size());
    for (size_t i = 0; i < hof_.size(); ++i) {
        uint8_t* entry = bytes + 2 + i * kHofEntrySize;
        for (size_t k = 0; k < hof_[i].name.size() && k < size_t(kHofMaxName); ++k)
            entry[k] = uint8_t(hof_[i].name[k]);
        entry[kHofNameSize] = uint8_t(hof_[i].min & 0xFF);
        entry[kHofNameSize + 1] = uint8_t((hof_[i].min >> 8) & 0xFF);
        entry[kHofNameSize + 2] = uint8_t(hof_[i].tick & 0xFF);
        entry[kHofNameSize + 3] = uint8_t((hof_[i].tick >> 8) & 0xFF);
    }
    if (std::FILE* file = std::fopen((folder + "PRINCE.HOF").c_str(), "wb")) {
        std::fwrite(bytes, 1, sizeof(bytes), file);
        std::fclose(file);
    }
}

// 1000:3932: black one pixel down and right, then the text
void TitleSequence::drawHofText(platform::IndexedFrame& frame, const std::string& text, int entry,
                                int horizontal) const
{
    TextRect rect = exeRect(*exe_, uint16_t(kHofRects + entry * 8));
    TextRect shadow{rect.top + 1, rect.left + 1, rect.bottom + 1, rect.right + 1};
    drawTextInRect(*exe_, frame, text, shadow, 0, horizontal, 0);
    drawTextInRect(*exe_, frame, text, rect, 0, horizontal, hofColour());
}

// 1000:3803: each name on the left, its time on the right
void TitleSequence::drawHofList(platform::IndexedFrame& frame) const
{
    if (!exe_)
        return;
    for (size_t i = 0; i < hof_.size(); ++i) {
        char time[16];
        std::snprintf(time, sizeof(time), exe_->cString(kHofTimeFormat).c_str(), hof_[i].min - 1,
                      hof_[i].tick / 12);
        drawHofText(frame, hof_[i].name, int(i), -1);
        drawHofText(frame, time, int(i), 1);
    }
}

TitleSequence::Step TitleSequence::drawHofScreen()
{
    return [this] {
        drawImage(story_, kStoryFrame, 0, 0, 0x00, offscreen_);
        drawImage(palace_, kGameName, 0x18, 0x18, 0x10, offscreen_);
        drawHofList(offscreen_);
        return true;
    };
}

TitleSequence::Step TitleSequence::onlyIf(bool* condition, Step step)
{
    return [condition, step] { return !*condition || step(); };
}

// 1cc8:0538: the name is written in a box over its line, with a blinking
// "_" every 6 ticks; Enter ends it (not empty), Esc clears it
TitleSequence::Step TitleSequence::enterName()
{
    return [this] {
        const TextRect line = exeRect(*exe_, uint16_t(kHofRects + entry_ * 8));
        const TextRect box{line.top - 1, line.left - 4, line.bottom - 1, line.right - 40};
        const int above = fontAbove(*exe_);
        const int rest = (box.bottom - above - fontBelow(*exe_)) - box.top;
        const int baseline = box.top + above + rest / 2 + rest % 2;
        auto fillBox = [&] {
            for (int y = std::max(box.top, 0); y < std::min(box.bottom, platform::IndexedFrame::kHeight); ++y)
                for (int x = std::max(box.left, 0); x < std::min(box.right, platform::IndexedFrame::kWidth); ++x)
                    screen_.pixels[size_t(y * platform::IndexedFrame::kWidth + x)] = uint8_t(hofColour());
        };
        auto cursor = [&](bool on) {
            drawChar(*exe_, screen_, '_', nameX_, baseline, on ? nameColour() : hofColour());
        };
        std::string& name = hof_[size_t(entry_)].name;
        if (stepTicks_ == 0) {
            name.clear();
            nameKeys_.clear();
            nameX_ = box.left + 4;
            cursorTimer_ = 0;
            cursorOn_ = true;
        }
        for (const int key : nameKeys_) {
            cursor(false);
            if (key == 13) {
                if (!name.empty()) {
                    nameKeys_.clear();
                    // The box goes and the name is drawn as in the list
                    for (int y = std::max(box.top, 0); y < std::min(box.bottom, platform::IndexedFrame::kHeight); ++y)
                        for (int x = std::max(box.left, 0); x < std::min(box.right, platform::IndexedFrame::kWidth); ++x)
                            screen_.pixels[size_t(y * platform::IndexedFrame::kWidth + x)] =
                                boxSaved_[size_t(y * platform::IndexedFrame::kWidth + x)];
                    drawHofText(screen_, name, entry_, -1);
                    saveHof();
                    return true;
                }
            } else if (key == 27) {
                fillBox();
                name.clear();
                nameX_ = box.left + 4;
            } else if (key == 8) {
                if (!name.empty()) {
                    const unsigned char c = static_cast<unsigned char>(name.back());
                    name.pop_back();
                    nameX_ -= textWidth(*exe_, std::string(1, char(c)));
                    drawChar(*exe_, screen_, c, nameX_, baseline, hofColour());
                }
            } else if (key > 0x1F && key < 0x7F && int(name.size()) < kHofMaxName) {
                const std::string text(1, char(key));
                if (textWidth(*exe_, "_") + textWidth(*exe_, text) + nameX_ < box.right) {
                    name += char(key);
                    nameX_ += drawChar(*exe_, screen_, static_cast<unsigned char>(key), nameX_, baseline,
                                       nameColour());
                }
            }
            cursorOn_ = true;
            cursorTimer_ = 0;
        }
        nameKeys_.clear();
        if (cursorTimer_ == 0) {
            cursor(cursorOn_);
            cursorOn_ = !cursorOn_;
            cursorTimer_ = kCursorTicks;
        }
        --cursorTimer_;
        return false;
    };
}

void TitleSequence::restart()
{
    offscreen_.pixels.fill(0);
    screen_.pixels.fill(0);
    shown_.fill(0);
    showPalette();
    current_ = 0;
    timer_ = 0;
    stepTicks_ = 0;
    musicTicks_ = 0;
    wantsScene_ = false;
    sceneDone_ = false;
    keyHit_ = false;
}

void TitleSequence::keyPressed(int key)
{
    keyHit_ = true;
    nameKeys_.push_back(key);
}

void TitleSequence::startVictory(int remMin, int remTick)
{
    // 1000:333a: the place of this time in the list (the most time left first)
    size_t at = 0;
    while (at < hof_.size()) {
        const HofEntry& e = hof_[at];
        if (e.min < remMin || (e.min == remMin && unsigned(e.tick) < unsigned(remTick)))
            break;
        ++at;
    }
    newEntry_ = exe_ != nullptr && at < size_t(kHofEntries);
    if (newEntry_) {
        hof_.insert(hof_.begin() + std::ptrdiff_t(at), HofEntry{std::string(), remMin, remTick});
        if (hof_.size() > size_t(kHofEntries))
            hof_.resize(size_t(kHofEntries));
        entry_ = int(at);
    }
    buildVictorySteps();
    restart();
    // load_title_images(0): the pages keep their own background colour
    const int background = (kStoryRow * 16 + 14) * 3;
    for (int i = 0; i < 3; ++i)
        palette_[size_t(background + i)] = pageBackground_[i];
    setEgaPageColour(4);
}

platform::IndexedFrame TitleSequence::namePicture() const
{
    // As show_title draws it (buildSteps): the palace, the name, the copyright
    platform::IndexedFrame frame;
    frame.pixels.fill(0);
    drawImage(palace_, kPalace, 0, 0, 0x00, frame);
    drawImage(palace_, kGameName, 0x18, 0x6B, 0x10, frame);
    drawImage(palace_, kCopyright, 0x30, 0xB8, 0x00, frame);
    for (size_t i = 0; i < palette_.size(); ++i)
        frame.palette[i] = uint8_t((palette_[i] << 2) | (palette_[i] >> 4));
    return frame;
}

void TitleSequence::setEgaPageColour(int colour)
{
    for (size_t table = 0; table < 4; ++table)
        story_.egaColors[table * 16 + 14] = uint8_t(colour);
}

void TitleSequence::showPalette()
{
    for (size_t i = 0; i < shown_.size(); ++i)
        screen_.palette[i] = uint8_t((shown_[i] << 2) | (shown_[i] >> 4));
}

bool TitleSequence::tick()
{
    // Steps that do not wait run one after another in the same tick
    while (current_ < steps_.size()) {
        if (!steps_[current_]())
            break;
        ++current_;
        stepTicks_ = 0;
    }
    if (timer_ > 0)
        --timer_;
    ++musicTicks_;
    ++stepTicks_;
    return current_ < steps_.size();
}

TitleSequence::Step TitleSequence::drawOffscreen(const ImageSet& set, int image, int x, int y, int blit)
{
    return [this, &set, image, x, y, blit] {
        drawImage(set, size_t(image), x, y, blit, offscreen_);
        return true;
    };
}

TitleSequence::Step TitleSequence::copyToScreen()
{
    return [this] {
        screen_.pixels = offscreen_.pixels;
        return true;
    };
}

TitleSequence::Step TitleSequence::setTimer(int ticks)
{
    return [this, ticks] {
        timer_ = ticks;
        return true;
    };
}

TitleSequence::Step TitleSequence::waitTimer()
{
    return [this] { return timer_ == 0; };
}

TitleSequence::Step TitleSequence::fadeIn(uint16_t rowBits)
{
    // 1cc8:1a47: the rows start black, the picture is copied, then 64
    // steps: at step s (63 down to 0) every colour value above s goes up by one
    return [this, rowBits] {
        if (graphicsMode() != GraphicsMode::Vga)
            return blinds(true);
        if (stepTicks_ == 0) {
            for (int row = 0; row < 16; ++row) {
                if (rowBits & (1 << row))
                    std::fill(shown_.begin() + row * 48, shown_.begin() + row * 48 + 48, uint8_t(0));
            }
            screen_.pixels = offscreen_.pixels;
            fadeLevel_ = 64;
        }
        if (stepTicks_ % kFadeStepTicks != 0)
            return false;
        if (fadeLevel_ == 0)
            return true;
        --fadeLevel_;
        for (int row = 0; row < 16; ++row) {
            if (!(rowBits & (1 << row)))
                continue;
            for (int i = row * 48; i < row * 48 + 48; ++i) {
                if (fadeLevel_ < palette_[i])
                    ++shown_[i];
            }
        }
        showPalette();
        return false;
    };
}

bool TitleSequence::blinds(bool in)
{
    // 1cc8:18af (the fades outside VGA): 5 passes 4 ticks apart; pass p
    // copies the rows p, p + 5, p + 10... of the hidden picture to the
    // screen (in) or blacks them out
    constexpr int kPasses = 5;
    constexpr int kPassTicks = 4;
    if (stepTicks_ % kPassTicks != 0)
        return false;
    const int pass = stepTicks_ / kPassTicks;
    if (pass >= kPasses) {
        if (!in)
            screen_.pixels.fill(0);
        return true;
    }
    if (pass == 0)
        showPalette();
    constexpr int width = platform::IndexedFrame::kWidth;
    for (int y = pass; y < platform::IndexedFrame::kHeight; y += kPasses) {
        auto row = screen_.pixels.begin() + y * width;
        if (in)
            std::copy(offscreen_.pixels.begin() + y * width, offscreen_.pixels.begin() + (y + 1) * width, row);
        else
            std::fill(row, row + width, uint8_t(0));
    }
    return false;
}

TitleSequence::Step TitleSequence::fadeOut(uint16_t rowBits)
{
    // 1cc8:1d1e: every 2 ticks every colour value above 0 goes down by one;
    // once all are black the screen is cleared and the palette restored
    return [this, rowBits] {
        if (graphicsMode() != GraphicsMode::Vga)
            return blinds(false);
        if (stepTicks_ % kFadeStepTicks != 0)
            return false;
        bool changed = false;
        for (int row = 0; row < 16; ++row) {
            if (!(rowBits & (1 << row)))
                continue;
            for (int i = row * 48; i < row * 48 + 48; ++i) {
                if (shown_[i] != 0) {
                    --shown_[i];
                    changed = true;
                }
            }
        }
        showPalette();
        if (changed)
            return false;
        screen_.pixels.fill(0);
        shown_ = palette_;
        showPalette();
        return true;
    };
}

TitleSequence::Step TitleSequence::wipeLeftToRight()
{
    // 1000:1d99: the off-screen picture is copied 2 columns at a time
    return [this] {
        if (stepTicks_ == 0)
            wipeX_ = 0;
        const int end = std::min(wipeX_ + kWipeColumnsPerTick, platform::IndexedFrame::kWidth);
        for (int y = 0; y < platform::IndexedFrame::kHeight; ++y) {
            const size_t row = size_t(y) * platform::IndexedFrame::kWidth;
            std::copy(offscreen_.pixels.begin() + row + wipeX_, offscreen_.pixels.begin() + row + end,
                      screen_.pixels.begin() + row + wipeX_);
        }
        wipeX_ = end;
        return wipeX_ >= platform::IndexedFrame::kWidth;
    };
}

TitleSequence::Step TitleSequence::princessScene()
{
    return [this] {
        if (stepTicks_ == 0) {
            wantsScene_ = true;
            sceneDone_ = false;
        }
        if (!sceneDone_)
            return false;
        wantsScene_ = false;
        return true;
    };
}

TitleSequence::Step TitleSequence::waitTimerOrKey()
{
    return [this] {
        if (stepTicks_ == 0)
            keyHit_ = false;
        return timer_ == 0 || keyHit_;
    };
}

TitleSequence::Step TitleSequence::waitMusicOrKey()
{
    return [this] {
        if (stepTicks_ == 0)
            keyHit_ = false;
        return keyHit_ || !sound_ || !sound_->check_sound_playing();
    };
}

TitleSequence::Step TitleSequence::startMusic(int id)
{
    return [this, id] {
        musicTicks_ = 0;
        if (sound_ && id >= 0)
            sound_->play_now(id);
        return true;
    };
}

TitleSequence::Step TitleSequence::waitMusic(int ticks)
{
    return [this, ticks] {
        if (ticks < 0)
            return !sound_ || !sound_->check_sound_playing();
        return musicTicks_ >= ticks;
    };
}

void TitleSequence::buildSteps()
{
    // show_title (1000:19b8), step by step; draw_title_image's arguments are
    // (blitter, y, x, ..., image)
    steps_ = {
        drawOffscreen(palace_, kPalace, 0, 0, 0x00),
        [this] { shown_ = palette_; showPalette(); return true; },
        fadeIn(kPalaceRowBits),
        startMusic(54),     // 1cc8:6698
        setTimer(0x82),
        drawOffscreen(palace_, kPresents, 0x60, 0x6A, 0x00),
        waitTimer(),
        setTimer(0xCD),
        copyToScreen(),
        drawOffscreen(palace_, kPalace, 0, 0, 0x00),
        waitTimer(),
        setTimer(0x41),
        copyToScreen(),
        drawOffscreen(palace_, kPalace, 0, 0, 0x00),
        drawOffscreen(palace_, kGameBy, 0x60, 0x7A, 0x00),
        waitTimer(),
        setTimer(0x10E),
        copyToScreen(),
        drawOffscreen(palace_, kPalace, 0, 0, 0x00),
        waitTimer(),
        setTimer(0xEB),
        copyToScreen(),
        drawOffscreen(palace_, kPalace, 0, 0, 0x00),
        drawOffscreen(palace_, kGameName, 0x18, 0x6B, 0x10),
        drawOffscreen(palace_, kCopyright, 0x30, 0xB8, 0x00),
        waitTimer(),
        copyToScreen(),
        // The first page of the story, shown when the music ends
        drawOffscreen(story_, kStoryFrame, 0, 0, 0x00),
        drawOffscreen(story_, kStoryPage1, 0x18, 0x19, kTextColour),
        waitMusic(-1),
        wipeLeftToRight(),
        startMusic(55),
        setTimer(600),
        waitTimer(),
        fadeOut(kStoryRowBits),
        princessScene(),
        drawOffscreen(story_, kStoryFrame, 0, 0, 0x00),
        drawOffscreen(story_, kStoryPage2, 0x18, 0x19, kTextColour),
        fadeIn(kStoryRowBits),
        drawOffscreen(palace_, kPalace, 0, 0, 0x00),
        drawOffscreen(palace_, kGameName, 0x18, 0x6B, 0x10),
        drawOffscreen(palace_, kCopyright, 0x30, 0xB8, 0x00),
        // The music the princess scene left playing
        waitMusic(-1),
        wipeLeftToRight(),
        setTimer(0x78),
        waitTimer(),
        drawOffscreen(story_, kStoryFrame, 0, 0, 0x00),
        // the 1.0's page is wider and starts at 0x1a (1000:17e6)
        drawOffscreen(story_, kCredits, 0x18, exe_ != nullptr && exe_->isV10() ? 0x1A : 0x17, kTextColour),
        wipeLeftToRight(),
        setTimer(0x168),
        waitTimer(),
        // The Hall of Fame, if anybody is in it
        [this] { hofShown_ = !hof_.empty() && exe_ != nullptr; return true; },
        onlyIf(&hofShown_, drawHofScreen()),
        onlyIf(&hofShown_, wipeLeftToRight()),
        onlyIf(&hofShown_, setTimer(0xF0)),
        onlyIf(&hofShown_, waitTimer()),
        waitMusic(-1),
        fadeOut(kStoryRowBits | kPalaceRowBits),
    };
}

void TitleSequence::buildVictorySteps()
{
    // 1000:333a after the last scene: the music (56), the last page of the
    // story, 900 ticks (or a key), then the palace with a wipe and 240 ticks
    // more; the music to its end (or a key) and a fade out
    steps_ = {
        startMusic(56),     // 1cc8:6698
        drawOffscreen(story_, kStoryFrame, 0, 0, 0x00),
        drawOffscreen(story_, kStoryVictory, 0x18, 0x19, kTextColour),
        // The palace's colours are set as its images are loaded
        [this] { shown_ = palette_; showPalette(); return true; },
        fadeIn(kStoryRowBits),
        setTimer(900),
        waitTimerOrKey(),
        setTimer(0xF0),
        drawOffscreen(palace_, kPalace, 0, 0, 0x00),
        wipeLeftToRight(),
        waitTimer(),
        // A time for the Hall of Fame: the list with an empty name, which
        // the player writes; then the palace again
        onlyIf(&newEntry_, fadeOut(kPalaceRowBits)),
        onlyIf(&newEntry_, drawHofScreen()),
        onlyIf(&newEntry_, [this] {
            const TextRect line = exeRect(*exe_, uint16_t(kHofRects + entry_ * 8));
            const TextRect box{line.top - 1, line.left - 4, line.bottom - 1, line.right - 40};
            boxSaved_.assign(offscreen_.pixels.begin(), offscreen_.pixels.end());
            for (int y = std::max(box.top, 0); y < std::min(box.bottom, platform::IndexedFrame::kHeight); ++y)
                for (int x = std::max(box.left, 0); x < std::min(box.right, platform::IndexedFrame::kWidth); ++x)
                    offscreen_.pixels[size_t(y * platform::IndexedFrame::kWidth + x)] = uint8_t(hofColour());
            return true;
        }),
        onlyIf(&newEntry_, fadeIn(kStoryRowBits | kPalaceRowBits)),
        onlyIf(&newEntry_, enterName()),
        onlyIf(&newEntry_, setTimer(0x78)),
        onlyIf(&newEntry_, waitTimerOrKey()),
        onlyIf(&newEntry_, drawOffscreen(palace_, kPalace, 0, 0, 0x00)),
        onlyIf(&newEntry_, wipeLeftToRight()),
        waitMusicOrKey(),
        fadeOut(kPalaceRowBits),
    };
}

} // namespace pop1dos
