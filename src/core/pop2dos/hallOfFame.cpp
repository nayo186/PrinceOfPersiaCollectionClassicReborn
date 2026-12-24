#include "core/pop2dos/hallOfFame.h"

#include <algorithm>
#include <cstdio>

#include "core/pop2dos/ownFont.h"
#include "core/pop2dos/translation.h"
#include "platform/userData.h"

namespace pop2dos {

namespace {

constexpr int kSet = 8000;          // its pictures: the frame of the saved games' windows (153b:0534)
constexpr int kTitleText = 8009;    // "Hall Of Fame"
constexpr int kNameText = 8010;     // "Name"
constexpr int kTimeText = 8012;     // "Time"
constexpr int kLettersTable = 0x2500;   // DS: the TXT4 texts' commonest letters (2129:8652)

// The colours (153b:00b4, 0816, 03dc)
constexpr uint8_t kBackground = 0x0C;
constexpr uint8_t kBand = 0x0B;        // under "Name" and "Time"
constexpr uint8_t kBandFrame = 0x06;
constexpr uint8_t kBox = 0x0E;         // where the name is typed
constexpr uint8_t kBoxFrame = 0x03;
constexpr uint8_t kCursor = 0x04;      // (the pen's colour after the text, 2d9c:00a0)

// A text of PRINCE.DAT (TXT4, 2f2e:0050 and 2129:8652): a word, how many
// letters, then bits from the third bit of the next byte: 4 at a time, a
// letter of the table; 0 (4 bits), then (the byte's top 2 bits + 5) bits: a
// letter of the table by that number, or with 8 the letter itself. Up to the
// first 0
std::string decodeText(const std::vector<uint8_t>& data, const ProgramData& program)
{
    if (data.size() < 3)
        return {};
    const size_t count = data[0] | (data[1] << 8);
    const uint8_t* bits = data.data() + 2;
    const size_t bitCount = (data.size() - 2) * 8;
    const int wide = (bits[0] >> 6) + 5;
    std::string text;
    size_t at = 2;
    int width = 4;
    while (text.size() < count) {
        int value = 0;
        for (int k = 0; k < width; ++k, ++at) {
            if (at >= bitCount)
                return text;
            value = value << 1 | ((bits[at >> 3] >> (7 - (at & 7))) & 1);
        }
        if (value == 0 && width == 4) {
            width = wide;
            continue;
        }
        text += width == 8 ? char(value) : char(program.byte(kLettersTable + value));
        width = 4;
    }
    return text.substr(0, text.find('\0'));
}

// A frame of one point round the rectangle in that colour (2129:4d8e)
void frame(Canvas& canvas, const Rect& r, uint8_t colour)
{
    fillRect(canvas, {r.top, r.left, r.top + 1, r.right}, colour);
    fillRect(canvas, {r.bottom - 1, r.left, r.bottom, r.right}, colour);
    fillRect(canvas, {r.top + 1, r.left, r.bottom - 1, r.left + 1}, colour);
    fillRect(canvas, {r.top + 1, r.right - 1, r.bottom - 1, r.right}, colour);
}

std::string hallPath()
{
    const std::string folder = platform::userDataFolder("pop2dos");
    return folder.empty() ? std::string() : folder + "PRINCE.HOF";
}

} // namespace

bool HallOfFame::parse(const std::vector<uint8_t>& bytes)
{
    // (153b:1b1c: the whole file read, its count at most 5 and matching its size)
    entries.clear();
    if (bytes.size() < 2)
        return false;
    const int count = int16_t(bytes[0] | (bytes[1] << 8));
    if (count < 0 || count > kEntries || bytes.size() != size_t(2 + count * kEntrySize))
        return false;
    for (int i = 0; i < count; ++i) {
        const uint8_t* entry = bytes.data() + 2 + i * kEntrySize;
        Entry e;
        for (int k = 0; k < kNameSize && entry[k] != 0; ++k)
            e.name += char(entry[k]);
        e.minutes = int16_t(entry[kNameSize] | (entry[kNameSize + 1] << 8));
        entries.push_back(e);
    }
    return true;
}

std::vector<uint8_t> HallOfFame::bytes() const
{
    // (153b:1cc2: the count and the entries, nothing more)
    std::vector<uint8_t> out(2 + entries.size() * kEntrySize, 0);
    out[0] = uint8_t(entries.size());
    for (size_t i = 0; i < entries.size(); ++i) {
        uint8_t* entry = out.data() + 2 + i * kEntrySize;
        for (size_t k = 0; k < entries[i].name.size() && k < size_t(kNameSize - 1); ++k)
            entry[k] = uint8_t(entries[i].name[k]);
        entry[kNameSize] = uint8_t(entries[i].minutes & 0xFF);
        entry[kNameSize + 1] = uint8_t((entries[i].minutes >> 8) & 0xFF);
    }
    return out;
}

int HallOfFame::insert(int minutes)
{
    int place = 0;
    while (place < int(entries.size()) && entries[size_t(place)].minutes > minutes)
        ++place;
    if (place == kEntries)
        place = kEntries - 1;
    entries.insert(entries.begin() + place, Entry{std::string(), minutes});
    if (int(entries.size()) > kEntries)
        entries.resize(kEntries);
    return place;
}

HallOfFame loadHallOfFame(const GameFiles& files)
{
    HallOfFame hall;
    std::vector<uint8_t> bytes;
    const std::string path = hallPath();
    if (std::FILE* file = path.empty() ? nullptr : std::fopen(path.c_str(), "rb")) {
        uint8_t buffer[512];
        size_t read;
        while ((read = std::fread(buffer, 1, sizeof(buffer), file)) > 0)
            bytes.insert(bytes.end(), buffer, buffer + read);
        std::fclose(file);
        hall.parse(bytes);
        return hall;
    }
    if (files.read("PRINCE.HOF", bytes))
        hall.parse(bytes);
    return hall;
}

bool saveHallOfFame(const HallOfFame& hall)
{
    const std::string path = hallPath();
    std::FILE* file = path.empty() ? nullptr : std::fopen(path.c_str(), "wb");
    if (file == nullptr)
        return false;
    const std::vector<uint8_t> bytes = hall.bytes();
    const bool written = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    return std::fclose(file) == 0 && written;
}

bool HallOfFameScreen::load(const DatFile& prince, const ProgramData& program)
{
    if (!set_.load(prince, kSet, 1) || set_.count() < 3)
        return false;
    if (!body_.load(prince.resource("FONT", 10)) || !highlight_.load(prince.resource("FONT", 11)) ||
        !bigBody_.load(prince.resource("FONT", 12)) || !bigHighlight_.load(prince.resource("FONT", 13)))
        return false;
    title_ = decodeText(prince.resource("TXT4", kTitleText), program);
    name_ = decodeText(prince.resource("TXT4", kNameText), program);
    time_ = decodeText(prince.resource("TXT4", kTimeText), program);
    return !title_.empty();
}

Rect HallOfFameScreen::nameRect(int row)
{
    return {row * 24 + 0x3b, 0x19, row * 24 + 0x4f, 0x9b};
}

Rect HallOfFameScreen::boxRect(int row)
{
    // (2129:500c with 0, -2: two points wider on each side)
    const Rect r = nameRect(row);
    return {r.top, r.left - 2, r.bottom, r.right + 2};
}

bool HallOfFameScreen::fits(const std::string& name, char c) const
{
    const TextFont& font = ownLetters() ? static_cast<const TextFont&>(sceneFont()) : body_;
    const Rect r = nameRect(0);
    return int(name.size()) < HallOfFame::kMaxName && font.width(name + c) <= r.right - r.left;
}

void HallOfFameScreen::write(Canvas& canvas, const std::string& text, const Rect& rect, int vertical,
                             int horizontal, bool big, bool selected) const
{
    const bool own = ownLetters();
    const TextFont& font = own ? static_cast<const TextFont&>(sceneFont()) : big ? bigBody_ : body_;
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    const int total = font.above() + font.below();
    int top = rect.top;
    if (vertical == 0)
        top += (height >> 1) + (height & 1) - (total >> 1) - (total & 1);
    else if (vertical > 0)
        top += height - total;
    const int textWidth = font.width(text);
    int left = rect.left;
    if (horizontal == 0)
        left += (width >> 1) - (textWidth >> 1);
    else if (horizontal > 0)
        left += width - textWidth;
    const uint8_t shadow = selected ? 0x02 : 0x00;
    const uint8_t letters = selected ? 0x0D : 0x0E;
    const uint8_t light = selected ? 0x04 : 0x0F;
    font.draw(canvas, text, top, left + 1, shadow);
    font.draw(canvas, text, top, left, letters);
    if (own)
        sceneFont().drawHighlight(canvas, text, top, left, light);
    else
        (big ? bigHighlight_ : highlight_).draw(canvas, text, top, left, light);
}

void HallOfFameScreen::writeAt(Canvas& canvas, const std::string& text, int baseline, int left) const
{
    const bool own = ownLetters();
    const TextFont& font = own ? static_cast<const TextFont&>(sceneFont()) : body_;
    const int top = baseline - font.above();
    font.draw(canvas, text, top, left + 1, 0x00);
    font.draw(canvas, text, top, left, 0x0E);
    if (own)
        sceneFont().drawHighlight(canvas, text, top, left, 0x0F);
    else
        highlight_.draw(canvas, text, top, left, 0x0F);
}

void HallOfFameScreen::draw(Canvas& canvas, const HallOfFame& hall) const
{
    // 153b:03dc: the frame (its top, its bottom, its sides, the right one
    // turned round) and the inside
    canvas.clip = {0, 0, Canvas::kHeight, Canvas::kWidth};
    PictureSet& set = set_;
    if (const Shape* top = set.picture(1, false))
        drawShape(canvas, *top, 0, 0, false);
    if (const Shape* bottom = set.picture(2, false))
        drawShape(canvas, *bottom, 0xc0, 0, false);
    if (const Shape* side = set.picture(3, false))
        drawShape(canvas, *side, 8, 0, false);
    if (const Shape* side = set.picture(3, true))
        drawShape(canvas, *side, 8, 0x138, false);
    fillRect(canvas, {9, 9, Canvas::kHeight - 9, Canvas::kWidth - 9}, kBackground);
    // 153b:17f2: the title, the band with "Name" and "Time", the names and
    // their minutes
    write(canvas, translatedText("hof.title", title_), {0x0e, 0x10, 0x25, 0x130}, 0, 0, true, false);
    const Rect band = {0x26, 0x14, 0x39, 0x12c};
    fillRect(canvas, band, kBand);
    frame(canvas, band, kBandFrame);
    writeAt(canvas, translatedText("hof.name", name_), 0x35, 0x19);
    // (ours: a longer translation ends inside the band, before its frame)
    const std::string time = translatedText("hof.time", time_);
    const TextFont& font = ownLetters() ? static_cast<const TextFont&>(sceneFont()) : body_;
    writeAt(canvas, time, 0x35, std::min(0x104, band.right - 4 - font.width(time)));
    for (size_t i = 0; i < hall.entries.size(); ++i) {
        const Rect r = nameRect(int(i));
        write(canvas, hall.entries[i].name, r, 0, -1, false, false);
        write(canvas, std::to_string(hall.entries[i].minutes), {r.top, 0xb9 + 0x4b, r.bottom, 0xdc + 0x4b}, 0, 0,
              false, false);
    }
}

void HallOfFameScreen::drawEditing(Canvas& canvas, int row, const std::string& name, int cursor,
                                   bool cursorShown) const
{
    // 153b:18fc: the box (153b:0816 with 1), the text two points inside it;
    // the line editor writes it as the chosen line (153b:000c: the screen's
    // background is not 0x0C), its cursor a line after the letters before it
    const Rect box = boxRect(row);
    fillRect(canvas, box, kBox);
    frame(canvas, box, kBoxFrame);
    const Rect text = {box.top + 2, box.left + 2, box.bottom - 2, box.right - 2};
    const Rect clip = canvas.clip;
    canvas.clip = text;
    write(canvas, name, text, 0, -1, false, true);
    if (cursorShown) {
        const TextFont& font = ownLetters() ? static_cast<const TextFont&>(sceneFont()) : body_;
        const int x = text.left + font.width(name.substr(0, size_t(cursor)));
        fillRect(canvas, {text.top, x, text.bottom + 1, x + 1}, kCursor);
    }
    canvas.clip = clip;
}

void HallOfFameScreen::drawName(Canvas& canvas, int row, const std::string& name) const
{
    fillRect(canvas, boxRect(row), kBackground);
    write(canvas, name, nameRect(row), 0, -1, false, false);
}

} // namespace pop2dos
