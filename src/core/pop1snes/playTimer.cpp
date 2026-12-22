// The 120 minutes of the game, as the ROM counts them,
// and the banners in a box over the background (BG3): the level's number
// at its start, the time left every 5 minutes (each minute at the end, or
// with the button that asks for it), "TIME UP", and "Press button to
// continue" while the prince lies dead.

#include "core/pop1snes/play.h"

#include "core/pop1snes/playRam.h"

#include <string>

namespace pop1snes {

using namespace playRam;

namespace {
constexpr uint32_t Time = 0x7e052d;           // 2 bytes: 425 a minute (01:e93b)
constexpr uint32_t TimeHalf = 0x7e052f;       // every second turn
constexpr uint32_t TimeStep = 0x7e0528;       // the next banner's place in 01:ea11
constexpr uint32_t MinutesLeft = 0x7e0527, SecondsLeft = 0x7e0529;   // in decimal digits (BCD)
constexpr uint32_t BannerAsked = 0x7e0547;    // 1-4: a time banner asked for
constexpr uint32_t Banner = 0x7e0518;         // turns the banner still lasts
constexpr uint32_t BannerKind = 0x7e0533;     // 1 the level, 2 continue, 3 the time
constexpr uint32_t BannerSend = 0x7e02ba;     // 01:c5f5: turns the box's map is still sent
constexpr uint32_t JaffarDead = 0x7e04b5;     // the time stops
constexpr uint32_t Level = 0x7e0579;
constexpr uint32_t kThresholds = 0x01ea11;
constexpr uint32_t kBoxRows = 0x01cb9d;       // the box's row by its line
constexpr uint32_t kBackMap = 0x7ee000, kBoxMap = 0x7ef800;
constexpr uint16_t kBackMapVram = 0x7c00;

// 01:e999: `most` less n (none below 0), in decimal digits
int leftDigits(int n, int most)
{
    int v = n < most ? most - n : 0;
    return (v / 10) << 4 | (v % 10);
}
}

// 01:e93b: the minutes and seconds left
void Play::timeLeft()
{
    const int t = at(Time) | at(Time + 1) << 8;
    if (t >= 0xc738) {
        at(MinutesLeft) = at(SecondsLeft) = 0;
        return;
    }
    const int minutes = t / 0x1a9, seconds = (t % 0x1a9) / 7;
    at(MinutesLeft) = uint8_t(leftDigits(minutes, 0x78));
    at(SecondsLeft) = uint8_t(leftDigits(seconds, 0x3c));
}

// 01:e9be: the time runs (every second turn, the prince alive, before the
// last level); past each mark of 01:ea11 a banner is asked for
void Play::timeTurn()
{
    if (at(Level) >= 0x13 || !(at(KidLife) & 0x80))
        return;
    at(TimeHalf) = uint8_t((at(TimeHalf) + 1) & 1);
    int t = at(Time) | at(Time + 1) << 8;
    if (at(TimeHalf) == 0) {
        t = (t + 1) & 0xffff;
        if (t == 0) {
            at(Time) = at(Time + 1) = 0xff;
            return;
        }
        at(Time) = uint8_t(t);
        at(Time + 1) = uint8_t(t >> 8);
    }
    int y = at(TimeStep);
    while (y < 0x3c) {
        if (t < console_.rom().word(kThresholds + uint32_t(y)))
            return;
        y += 2;
        if (t < console_.rom().word(kThresholds + uint32_t(y)))
            break;
        at(TimeStep) = uint8_t(y);
    }
    if (at(Banner))
        return;
    at(TimeStep) = uint8_t(y);
    at(BannerAsked) = 2;
}

// 01:e30c: the time's banner asked for, started
void Play::timeBanner()
{
    if (at(BannerAsked) == 0 || !(at(KidLife) & 0x80))
        return;
    timeLeft();
    bool start = false;
    if (at(MinutesLeft) >= 2) {
        start = true;
    } else if (at(SecondsLeft) != 0) {
        if (at(Level) >= 0x14) {
            start = true;
        } else {
            // 01:e353: the last minute
            if (at(SecondsLeft) < 2) {
                at(BannerAsked) = at(Banner) = 0;
                return;
            }
            if (at(BannerKind) != 3) {
                if (at(Banner))
                    return;
                at(BannerKind) = 3;
            }
            at(BannerAsked) = 1;
            at(Banner) = 1;
            return;
        }
    } else if (at(BannerAsked) >= 3) {
        start = true;
    }
    if (!start || at(Banner))
        return;
    at(BannerKind) = 3;
    at(Banner) = at(BannerAsked) >= 4 ? 0x19 : 0x14;
    at(BannerAsked) = 0;
}

// 01:f968: the time played (for the best time)
void Play::countPlayTime()
{
    at(0x7e054d) ^= 1;
    if (at(0x7e054d) & 1)
        return;
    int t = (at(0x7e054b) | at(0x7e054c) << 8) + 1;
    at(0x7e054b) = uint8_t(t);
    at(0x7e054c) = uint8_t(t >> 8);
    if ((t & 0xffff) != 0)
        return;
    const int v = 2 + at(0x7e054d);
    if (v > 0xff)
        at(0x7e054b) = at(0x7e054c) = 0xff;
    at(0x7e054d) = uint8_t(v > 0xff ? 0xff : v);
}

// 01:cb36 (00:8a27, 00:8aba, 00:8cb4): `text` in a box on line `line` (1, 2)
// of the background's map copy, sent for this turn and the next
void Play::drawBox(const std::string& text, int line)
{
    for (uint32_t k = 0; k < 0x800; k += 2)
        console_.setRamWord(kBoxMap + k, console_.ramWord(kBackMap + k));
    const int width = int(text.size()) + 2;
    const int x = (0x20 - width) >> 1;
    const int y = console_.rom().byte(kBoxRows + uint32_t(line));
    auto put = [&](int column, int row, uint16_t word) {
        console_.setRamWord(kBoxMap + uint32_t(row * 0x40 + column * 2), word);
    };
    // 00:8b40, 00:8b7b, 00:8bd2: the frame and the inside
    put(x, y, 0x3e18);
    put(x, y + 2, 0x3e1a);
    put(x, y + 1, 0x3e1e);
    for (int k = 1; k < width - 1; ++k) {
        put(x + k, y, 0x3e1c);
        put(x + k, y + 1, 0x3e20);
        put(x + k, y + 2, 0x3e1d);
    }
    put(x + width - 1, y, 0x3e19);
    put(x + width - 1, y + 1, 0x3e1f);
    put(x + width - 1, y + 2, 0x3e1b);
    // 00:8d2e: the letters, the tiles of their codes
    for (size_t k = 0; k < text.size(); ++k)
        at(kBoxMap + uint32_t((y + 1) * 0x40 + (x + 1 + int(k)) * 2)) = uint8_t(text[k]);
    at(BannerSend) = 2;
}

std::string Play::translatedSign(const char* key, const std::string& number)
{
    const std::string* text = console_.translation.find(key);
    if (!text)
        return {};
    std::string line = *text;
    const size_t at = line.find('%');
    if (at != std::string::npos)
        line.replace(at, 1, number);
    const std::vector<uint8_t> codes = console_.translation.encode(console_.ppu, line);
    return std::string(codes.begin(), codes.end());
}

// 01:cba0: the ROM's text at `address` (in bank 01), to its 0
std::string Play::romText(uint32_t address) const
{
    std::string text;
    for (uint8_t c; (c = console_.rom().byte(address)) != 0; address = Rom::next(address))
        text += char(c);
    return text;
}

namespace {
// 01:ca7f / 01:cad2: while the buffer's character at `at` is a space, the
// rest moved one to the left over it
void dropSpaces(std::string& buffer, size_t at)
{
    while (at < buffer.size() && buffer[at] == ' ')
        buffer.erase(at, 1);
}

// The buffer at $0856 with `digits` written over it from `at` (01:ca6a,
// 01:cabd: the ROM puts them at fixed places after the copied text)
std::string withDigits(std::string buffer, size_t at, const std::string& digits)
{
    if (buffer.size() < at + digits.size())
        buffer.resize(at + digits.size(), ' ');
    buffer.replace(at, digits.size(), digits);
    buffer.resize(at + digits.size());   // the 0 after them
    dropSpaces(buffer, at);
    return buffer;
}
} // namespace

// 01:c949: the time left (or "TIME UP"); 01:ca3b: the level; 01:cafd:
// "Press button to continue"; their texts at 01:ca0e-01:cb35
void Play::bannerTime()
{
    timeLeft();
    int line = 1;
    if (at(Level) >= 0x16 && at(Level) < 0x1b) {
        drawBox(signOr("sign.training", romText(0x01ca2f)), 1);   // "TRAINING !!"
        return;
    }
    if (at(0x7e046d) != 3 && at(0x7e046d) != 4 && at(KidBlockY) == 1)
        line = 2;
    if ((at(MinutesLeft) | at(SecondsLeft)) == 0) {
        drawBox(signOr("sign.timeUp", romText(0x01ca27)), line);   // "TIME UP"
        return;
    }
    const bool minutes = at(MinutesLeft) >= 2;
    const int n = minutes ? at(MinutesLeft) : at(SecondsLeft);
    std::string text;
    const int tens = n >> 4;
    if (tens >= 0x0a) {
        text += '1';
        text += char('0' + tens - 0x0a);
    } else if (tens) {
        text += char('0' + tens);
    }
    text += char('0' + (n & 0x0f));
    // Ours: the translation's, '%' the number
    const std::string translated = translatedSign(minutes ? "sign.minutes" : "sign.seconds", text);
    if (!translated.empty())
        return drawBox(translated, line);
    // 01:ca0e / 01:ca1a: "MINUTES LEFT" and "SECONDS LEFT" in tiles of their own
    text += romText(minutes ? 0x01ca0e : 0x01ca1a);
    drawBox(text, line);
}

void Play::bannerLevel()
{
    // the number in two places, the first a space under 10
    auto digits = [](int n) {
        std::string d(1, n >= 10 ? char('0' + n / 10) : ' ');
        return d + char('0' + n % 10);
    };
    const bool training = at(Level) >= 0x16 && at(Level) < 0x1b;
    const int number = training ? at(Level) - 0x15 : at(Level) + 1;
    // Ours: the translation's, '%' the number
    const std::string translated = translatedSign(training ? "sign.trainingLevel" : "sign.level", std::to_string(number));
    if (!translated.empty())
        return drawBox(translated, 1);
    if (training) {
        // 01:ca96: "TRAINING " and the number at $085f
        drawBox(withDigits(romText(0x01caef), 9, digits(number)), 1);
        return;
    }
    // 01:ca4a: "LEVEL " and the number at $085c
    drawBox(withDigits(romText(0x01cae8), 6, digits(number)), 1);
}

// 01:f61a: the banner each turn while it lasts
void Play::bannerTurn()
{
    if (at(Banner) == 0)
        return;
    --at(Banner);
    if (at(0x7e0456) == 0xff)   // the demo
        return;
    const int left = at(Banner);
    if (at(KidLife) & 0x80) {
        if (left >= 0x12)
            return;
        if (at(BannerKind) == 1)
            bannerLevel();
        else if (at(BannerKind) == 3)
            bannerTime();
        return;
    }
    if (left < 0x0f)
        return;
    if (left < 0x5f) {
        if ((left & 7) >= 3)
            return;
        if ((left & 7) == 2)
            sound(0x26);
    }
    drawBox(signOr("sign.continue", romText(0x01cb1d)), at(KidBlockY) & 1 ? 2 : 1);   // "Press button to continue"
}

// 01:c5f5: the box's map sent this turn, the plain one the next
void Play::sendBanner()
{
    if (at(BannerSend) == 0)
        return;
    --at(BannerSend);
    console_.copyToVram(at(BannerSend) ? kBoxMap : kBackMap, kBackMapVram, 0x800);
}

} // namespace pop1snes
