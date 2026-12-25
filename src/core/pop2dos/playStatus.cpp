// The bar at the bottom of the screen while playing (see play.h): the
// prince's hit points (1000:0f38 with 1790:24ea), the time left (1000:0d5a),
// the messages (1790:204c, shown for a while and wiped by 1e78:0ab8) and,
// when the prince has died, "PRESS BUTTON TO CONTINUE" blinking (12dc:1144).

#include "core/pop2dos/play.h"

#include "core/pop2dos/ownFont.h"
#include "core/pop2dos/translation.h"

#include <algorithm>
#include <cstdio>

namespace pop2dos {

namespace {
// The bar's flasks (1790:24ea draws them at row 0xc1; the bar's rows from
// Play::kBarTop) and the box of its messages (DS:098e: top, left, bottom,
// right); "press button" uses the whole width (1790:2104)
constexpr int kFlaskTop = 0xc1;
constexpr Rect kMessageBox = {193, 98, 202, 235};
// The prince's flasks in his set (KID.DAT): full and empty (1790:24ea)
constexpr int kFullFlask = 0xd8;
constexpr int kEmptyFlask = 0xd9;
constexpr int kOppFlask = 0x83;        // the opponent's (1790:25d4)
constexpr int kOppFlaskLeft = 0x134;
// The frames of a minute (DS:5cea starts at 0x2cf: 60 s at 12 frames a
// second) and the program's texts (DS)
constexpr int kMinuteFrames = 0x2cf;
constexpr int kOneSecondLeft = 0x99c;    // "1 SECOND LEFT"
constexpr int kSecondsLeft = 0x9aa;      // "%d SECONDS LEFT"
constexpr int kMinutesLeft = 0x9ba;      // "%d MINUTES LEFT"
constexpr int kTimeExpired = 0x9ca;      // "TIME HAS EXPIRED!"
constexpr int kPressButton = 0x9dc;      // "PRESS BUTTON TO CONTINUE"
// The kinds of message (DS:5cdc)
constexpr int kMessage = 0x18;
constexpr int kPressButtonKind = 600;
// The colour of the bar's letters: 15 of row 0 (PALS 10)
constexpr uint8_t kLetterColour = 0x0f;
} // namespace

void Play::countTime()
{
    // 1000:0d5a: while the prince lives, a minute less every 0x2cf frames;
    // the time is shown at every 5 minutes and in the last 5, and in the
    // last minute every 12 frames
    if (kid_.alive < 0 && remainingMinutes_ != 0) {
        if (--minuteTicks_ == 0) {
            minuteTicks_ = kMinuteFrames;
            --remainingMinutes_;
            if (remainingMinutes_ != 0 && (remainingMinutes_ < 5 || remainingMinutes_ % 5 == 0))
                showTime_ = true;
        } else if (remainingMinutes_ == 1 && minuteTicks_ % 12 == 0) {
            showTime_ = true;
            messageKind_ = 0;
            messageTimer_ = 0;
        }
    }
    if (messageTimer_ != 0 || !showTime_)
        return;
    std::string text;
    if (remainingMinutes_ < 1) {
        text = translatedText("timeExpired", program_->text(kTimeExpired));
    } else {
        char line[48];
        if (remainingMinutes_ == 1) {
            const int seconds = (minuteTicks_ + 1) / 12;
            if (seconds == 1)
                std::snprintf(line, sizeof line, "%s", translatedText("oneSecondLeft", program_->text(kOneSecondLeft)).c_str());
            else
                std::snprintf(line, sizeof line, translatedText("secondsLeft", program_->text(kSecondsLeft)).c_str(), seconds);
        } else {
            std::snprintf(line, sizeof line, translatedText("minutesLeft", program_->text(kMinutesLeft)).c_str(),
                          int(remainingMinutes_));
        }
        text = line;
    }
    showMessage(text);
    messageKind_ = kMessage;
    messageTimer_ = kMessage;
    showTime_ = false;
}

void Play::showMessage(const std::string& text)
{
    // 1790:204c: in capitals, in the bar's box (the timers are set by the
    // caller)
    message_ = text;
    for (char& c : message_)
        if (c >= 'a' && c <= 'z')
            c = char(c - 0x20);
    messageShown_ = true;
}

void Play::clearMessage()
{
    // 1790:2136(1): the box wiped and the message over
    messageShown_ = false;
    messageKind_ = 0;
    messageTimer_ = 0;
}

bool Play::messageFrame()
{
    // 1e78:0ab8: the message's frames; when "press button" runs out, the
    // level starts again. It blinks in its last 120 frames: shown 4 frames
    // of each 12
    if (messageTimer_ == 1) {
        if (messageKind_ == kPressButtonKind)
            return true;
        clearMessage();
        return false;
    }
    if (messageTimer_ != 0) {
        // (it waits while the shadow of level 13's blue flame walks; it
        // starts it when the prince dies there: 2fcd:0236)
        if (flameShadow_ != -1)
            --messageTimer_;
        if (messageKind_ == kPressButtonKind && inFlameRoom(drawnRoom_) && flameShadow_ == 0)
            flameShadow_ = 1;
        if (messageKind_ == kPressButtonKind && messageTimer_ < 0x78) {
            if (messageTimer_ % 12 > 3)
                messageShown_ = false;
            else if (messageTimer_ % 12 == 3)
                messageShown_ = true;
        }
    }
    return false;
}

void Play::checkDeath()
{
    // 12dc:1144 (the prince's part): 7 frames after he died, "press button"
    // (with no time left the game is over: that comes with the end of the
    // game); the original also waits for his death's sound to end
    if (kid_.alive != 7)
        return;
    showTime_ = false;
    if (remainingMinutes_ != 0 && messageKind_ != kPressButtonKind) {
        messageKind_ = kPressButtonKind;
        messageTimer_ = kPressButtonKind;
        message_ = translatedText("pressButton", program_->text(kPressButton));
        messageShown_ = true;
    }
}

void Play::drawHitPoints(Canvas& canvas, int max, int count)
{
    // 1790:24ea: a full flask for each hit point and an empty one for each
    // missing, 8 points apart from the left
    PictureSet& set = view_.pictures().sets[2];
    int left = 2;
    for (int k = 0; k < count; ++k, left += 8)
        if (const Shape* flask = set.picture(kFullFlask + 1, false))
            drawShape(canvas, *flask, kFlaskTop, left, true);
    for (int k = count; k < max; ++k, left += 8)
        if (const Shape* flask = set.picture(kEmptyFlask + 1, false))
            drawShape(canvas, *flask, kFlaskTop, left, true);
}

void Play::drawStatus(Canvas& canvas)
{
    // 1000:0f38: the prince's flasks (the last one blinks, 1790:24ea with
    // frame & 1) and the message
    const Rect saved = canvas.clip;
    canvas.clip = {kBarTop, 0, Canvas::kHeight, Canvas::kWidth};
    fillRect(canvas, canvas.clip, 0);
    drawHitPoints(canvas, kid_.maxHitPoints, kid_.hitPoints);
    if (kid_.hitPoints == 1) {
        const bool empty = (frameCount_ & 1) == 0;
        drawHitPoints(canvas, empty ? 1 : 0, empty ? 0 : 1);
    }
    // 1000:0f38, 1790:25d4: his opponent's, from the right (the last one
    // blinks too)
    const int opponent = kid_.opponent;
    if (opponent >= 0 && opponent < guardCount(drawnRoom_) && messageKind_ != kPressButtonKind) {
        const Character& guard = slots_[size_t(opponent)];
        if (guard.charid != 10 && guard.charid != 11 && guard.charid != 0) {
            int count = guard.hitPoints;
            if (count == 1 && (frameCount_ & 1) != 0)
                count = 0;
            PictureSet& set = view_.pictures().sets[2];
            int left = kOppFlaskLeft;
            for (int k = 0; k < count; ++k, left -= 10)
                if (const Shape* flask = set.picture(kOppFlask + 1, false))
                    drawShape(canvas, *flask, kFlaskTop, left, true);
        }
    }
    if (messageShown_ && !message_.empty()) {
        // 2129:64fe: centred in its box, the letters' top at the middle
        Rect box = kMessageBox;
        if (messageKind_ == kPressButtonKind) {
            box.left = 0;
            box.right = Canvas::kWidth;
        }
        // (ours: our letters with a translation, or if the player wants them)
        const TextFont& font = ownLetters() ? static_cast<const TextFont&>(barFont()) : statusFont_;
        const int height = font.above() + font.below();
        const int boxHeight = box.bottom - box.top;
        const int top = box.top + (boxHeight >> 1) + (boxHeight & 1) - (height >> 1) - (height & 1);
        const int boxWidth = box.right - box.left;
        const int left = box.left + (boxWidth >> 1) - (font.width(message_) >> 1);
        font.draw(canvas, message_, top, left, kLetterColour);
    }
    canvas.clip = saved;
}

void Play::itemEffect()
{
    // 12dc:1954: the sword is his; a potion: 1 a hit point back, 2 one more
    // and all back (1000:0f16), 3 he falls like a feather (1000:13c4), 4 the
    // screen upside down (1000:139c), 5 poison (a hit point less; upside
    // down it puts the screen right instead), 6 the one that opens (sequence
    // 0x6f). Each with its song or sound (12dc:19ae-1a06)
    if (pickedItem_ == 0)
        return;
    if (char_.charid != 0 && (char_.charid != 1 || pickedItem_ != 1))
        return;
    if (pickedItem_ == -1) {
        char_.sword = 0;
    } else {
        switch (--pickedItem_) {
        case 0:
            if (char_.hitPoints != char_.maxHitPoints)
                char_.deltaHitPoints = 1;
            song(0x65);
            break;
        case 1:
            char_.maxHitPoints = int8_t(std::min(char_.maxHitPoints + 1, 12));
            char_.deltaHitPoints = int8_t(char_.maxHitPoints - char_.hitPoints);
            song(0x65);
            break;
        case 2:
            // 1000:13c4: the feather's song, the sound playing stops
            featherFall_ = 0xe4;
            song(0x69);
            stopSound(playingSound_);
            pendingSound_ = -1;
            break;
        case 3:
            flipScreen();
            break;
        case 4:
            if (upsideDown_ != 0) {
                flipScreen();
            } else {
                if (takeHp(1))
                    seqtblOffsetChar(0x47);
                sound(0xe);
            }
            break;
        case 5:
            sound(0xe);
            seqtblOffsetChar(0x6f);
            break;
        default:
            break;
        }
    }
    pickedItem_ = 0;
}

void Play::flipScreen()
{
    // 1000:139c: upside down for 0x438 frames, or right again; its song
    upsideDown_ = upsideDown_ == 0 ? int16_t(0x438) : int16_t(0);
    song(upsideDown_ != 0 ? 0x99 : 0x9a);
}

} // namespace pop2dos
