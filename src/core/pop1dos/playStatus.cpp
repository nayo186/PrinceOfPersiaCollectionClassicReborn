// The bottom bar: the prince's life, the texts ("LEVEL 1", "60 MINUTES
// LEFT", "Press Button to Continue") and the hour of the game, as PRINCE.EXE
// does them. The original draws them on the screen when they change; here
// the bar is drawn again each frame from the same state.

#include "core/pop1dos/play.h"
#include "core/pop1dos/textFont.h"
#include "core/pop1dos/translation.h"


namespace pop1dos {

namespace {
// Data segment of PRINCE.EXE
constexpr uint16_t kTextOneSecond = 0x0A5A; // "1 SECOND LEFT"
constexpr uint16_t kTextSeconds = 0x0A68;   // "%d SECONDS LEFT"
constexpr uint16_t kTextMinutes = 0x0A78;   // "%d MINUTES LEFT"
constexpr uint16_t kTextExpired = 0x0A88;   // "TIME HAS EXPIRED!"
constexpr uint16_t kTextLevel = 0x0A9A;     // "LEVEL %d"
constexpr uint16_t kTextContinue = 0x0AA4;  // "Press Button to Continue"
constexpr uint16_t kTextRect = 0x10A8;      // the bottom text's rectangle: top, left, bottom, right
constexpr int kTextColour = 15;             // the text state's colour (DS:3150)
constexpr int kSetKid = 2;
constexpr int kImageHpFull = 216;           // the kid's set: a life triangle, full and empty
constexpr int kImageHpEmpty = 217;
constexpr int kSoundBeep = 38;              // with the blinking "Press Button to Continue"

// What a format of the exe gives with one number: its %d replaced (the
// only one used; a translation's text is never given to printf)
std::string formatNumber(const std::string& format, int value)
{
    std::string text = format;
    const size_t at = text.find("%d");
    if (at != std::string::npos)
        text.replace(at, 2, std::to_string(value));
    return text;
}

// The texts of the exe a translation can change, with their key in the
// translation file (the others, such as the version, stay as they are)
struct TranslatedText {
    uint16_t offset;
    const char* key;
};
constexpr TranslatedText kTranslatedTexts[] = {
    {kTextOneSecond, "oneSecondLeft"}, {kTextSeconds, "secondsLeft"},  {kTextMinutes, "minutesLeft"},
    {kTextExpired, "timeExpired"},     {kTextLevel, "level"},          {kTextContinue, "pressButton"},
    {0x0B78, "gamePaused"},            {0x0B1E, "soundOn"},            {0x0B28, "soundOff"},
    {0x0B56, "joystickNotFound"},      {0x0B6A, "keyboardMode"},       {0x0BA2, "gameSaved"},
    {0x0BAE, "unableToSave"},
};
} // namespace

std::string Play::exeText(uint16_t offset) const
{
    const std::string english = exe_->cString(offset);
    for (const TranslatedText& text : kTranslatedTexts) {
        if (text.offset == offset)
            return tr(text.key, english);
    }
    return english;
}

// display_text_bottom (1000:c758)
void Play::display_text_bottom(const std::string& text)
{
    bottomText_ = text;
}

// erase_bottom_text (1000:c781)
void Play::erase_bottom_text(bool resetTimes)
{
    bottomText_.clear();
    if (resetTimes)
        textTimeTotal_ = textTimeRemaining_ = 0;
}

// show_level (1000:c6bc): "LEVEL n" at the start of levels 1 to 13 (13 says 12)
void Play::show_level()
{
    int number = currentLevel_;
    if (number != 0 && number < 14 && !seamless_) {
        if (number == 13)
            number = 12;
        textTimeRemaining_ = textTimeTotal_ = 24;
        display_text_bottom(formatNumber(exeText(kTextLevel), number));
        isShowTime_ = 1;
    }
    seamless_ = false;
}

// show_time (1000:c5bc): the hour runs while he lives, until level 13's
// door opens; then the minutes left, every 5 minutes and in the last 5, and
// the seconds in the last minute
void Play::show_time()
{
    if (kid_.alive < 0 && remMin_ != 0 &&
        (currentLevel_ < 13 || (currentLevel_ == 13 && leveldoorOpen_ == 0)) && currentLevel_ < 15) {
        if (--remTick_ == 0) {
            remTick_ = 719;
            --remMin_;
            if (remMin_ != 0 && (remMin_ < 5 || remMin_ % 5 == 0))
                isShowTime_ = 1;
        } else if (remMin_ == 1 && remTick_ % 12 == 0) {
            isShowTime_ = 1;
            textTimeRemaining_ = 0;
        }
    }
    if (isShowTime_ == 0 || textTimeRemaining_ != 0)
        return;
    textTimeRemaining_ = textTimeTotal_ = 24;
    if (remMin_ > 0) {
        if (remMin_ == 1) {
            const int seconds = (remTick_ + 1) / 12;
            if (seconds == 1) {
                display_text_bottom(exeText(kTextOneSecond));
                textTimeRemaining_ = textTimeTotal_ = 12;
            } else {
                display_text_bottom(formatNumber(exeText(kTextSeconds), seconds));
            }
        } else {
            display_text_bottom(formatNumber(exeText(kTextMinutes), remMin_));
        }
    } else {
        display_text_bottom(exeText(kTextExpired));
    }
    isShowTime_ = 0;
}

// The bottom text's time, at the end of draw_game_frame (1000:0b74): when it
// ends the text goes (after "Press Button to Continue", or a death in the
// demo, the game starts again from the title); "Press Button to Continue"
// blinks with a beep in its last 6 seconds
void Play::update_bottom_text()
{
    if (textTimeRemaining_ == 1) {
        if (textTimeTotal_ == 36 || textTimeTotal_ == 288) {
            next_ = Next::Title;
            return;
        }
        erase_bottom_text(true);
        return;
    }
    if (textTimeRemaining_ == 0 || textTimeTotal_ == 1188)
        return;
    --textTimeRemaining_;
    if (textTimeTotal_ == 288 && textTimeRemaining_ < 72) {
        const int phase = textTimeRemaining_ % 12;
        if (phase > 3) {
            erase_bottom_text(false);
        } else if (phase == 3) {
            display_text_bottom(exeText(kTextContinue));
            if (sound_)
                sound_->play_now(kSoundBeep);
        }
    }
}

// After the death music (1000:7dd5): "Press Button to Continue" for 288
// frames (in the demo and the last level only a wait of 36)
void Play::show_press_button()
{
    if (currentLevel_ != 0 && currentLevel_ != 15) {
        textTimeRemaining_ = textTimeTotal_ = 288;
        display_text_bottom(exeText(kTextContinue));
    } else {
        textTimeRemaining_ = textTimeTotal_ = 36;
    }
}

// draw_kid_hp (1000:12a5): the empty triangles from `curr` to `max`, then
// the full ones, 7 pixels apart at the bottom left
void Play::draw_kid_hp(int curr, int max)
{
    const ImageSet& set = graphics_->sets[kSetKid];
    for (int i = curr; i < max; ++i)
        drawImage(set, kImageHpEmpty, 7 * i, 194, 0, frame_);
    for (int i = 0; i < curr; ++i)
        drawImage(set, kImageHpFull, 7 * i, 194, 0, frame_);
}

// The bottom bar of a frame: the life (1000:13c6, blinking when one is left)
// and the text
void Play::draw_bottom_bar()
{
    for (int y = 192; y < platform::IndexedFrame::kHeight; ++y) {
        for (int x = 0; x < platform::IndexedFrame::kWidth; ++x)
            frame_.pixels[size_t(y * platform::IndexedFrame::kWidth + x)] = 0;
    }
    draw_kid_hp(hitpCurr_, hitpMax_);
    if (hitpCurr_ == 1 && currentLevel_ != 15) {
        if (remTick_ & 1)
            draw_kid_hp(1, 0);
        else
            draw_kid_hp(0, 1);
    }
    // The guard's hit points (1000:13c6), at the bottom right: image 0 of his
    // set; with one left it blinks
    if (guardhpDelta_ != 0)
        draw_guard_hp(guardhpMax_, guardhpCurr_);
    if (guardhpCurr_ == 1) {
        if (remTick_ & 1)
            draw_guard_hp(0, 1);
        else
            draw_guard_hp(1, 0);
    }
    const ImageSet& guardSet = graphics_->sets[5];
    for (size_t i = 0; i < guardTriangles_.size(); ++i) {
        if (guardTriangles_[i] && !guardSet.images.empty())
            drawImage(guardSet, 0, 314 - int(i) * 7, 194, 0, frame_);
    }
    if (!bottomText_.empty())
        draw_text_in_rect(bottomText_);
}

// display_text_bottom's drawing (1cc8:3de7): one line, centred across the
// bottom text's rectangle and at its bottom
void Play::draw_text_in_rect(const std::string& text)
{
    drawTextInRect(*exe_, frame_, text, exeRect(*exe_, kTextRect), 1, 0, kTextColour);
}

} // namespace pop1dos
