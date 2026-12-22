// The FM Towns game's texts in another language (see translation.h)

#include "core/pop1towns/translation.h"

#include <array>
#include <string>

#include "core/pop1towns/latinText.h"
#include "core/pop1towns/ownFonts.h"
#include "util/utf8.h"

namespace pop1towns {

namespace {

// Our windows' texts in Japanese (Shift-JIS, a line's first byte its
// indent, as the original's)
// オプション
constexpr char kJapaneseOptions[] = " \x83\x49\x83\x76\x83\x56\x83\x87\x83\x93";
// ランチャーに戻る
constexpr char kJapaneseLauncher[] = " \x83\x89\x83\x93\x83\x60\x83\x83\x81\x5b\x82\xc9\x96\xdf\x82\xe9";
// プログラム終了
constexpr char kJapaneseExit[] = " \x83\x76\x83\x8d\x83\x4f\x83\x89\x83\x80\x8f\x49\x97\xb9";
// サウンド|ビデオ|コントロール
constexpr char kJapaneseOptionList[] = " \x83\x54\x83\x45\x83\x93\x83\x68\x0d \x83\x72\x83\x66\x83\x49\x0d \x83\x52\x83\x93\x83\x67\x83\x8d\x81\x5b\x83\x8b";
// 音楽の音量| 効果音の音量
constexpr char kJapaneseSound[] = " \x89\xb9\x8a\x79\x82\xcc\x89\xb9\x97\xca\x0d \x8c\xf8\x89\xca\x89\xb9\x82\xcc\x89\xb9\x97\xca";
// フルスクリーン|スムーズフィルター|ＦＰＳ
constexpr char kJapaneseVideo[] = " \x83\x74\x83\x8b\x83\x58\x83\x4e\x83\x8a\x81\x5b\x83\x93\x0d \x83\x58\x83\x80\x81\x5b\x83\x59\x83\x74\x83\x42\x83\x8b\x83\x5e\x81\x5b\x0d \x82\x65\x82\x6f\x82\x72";
// キーボード|パッド
constexpr char kJapaneseControls[] = " \x83\x4c\x81\x5b\x83\x7b\x81\x5b\x83\x68\x0d \x83\x70\x83\x62\x83\x68";
// 上|下|左|右|アクション|元に戻す
constexpr char kJapaneseKeys[] = " \x8f\xe3\x0d \x89\xba\x0d \x8d\xb6\x0d \x89\x45\x0d \x83\x41\x83\x4e\x83\x56\x83\x87\x83\x93\x0d \x8c\xb3\x82\xc9\x96\xdf\x82\xb7";
// アクション|ジャンプ|メニュー|元に戻す
constexpr char kJapanesePad[] = " \x83\x41\x83\x4e\x83\x56\x83\x87\x83\x93\x0d \x83\x57\x83\x83\x83\x93\x83\x76\x0d \x83\x81\x83\x6a\x83\x85\x81\x5b\x0d \x8c\xb3\x82\xc9\x96\xdf\x82\xb7";

struct Place {
    const char* key;
    uint16_t text;     // in SUBPROG.COM
    int variant;
};
constexpr Place kMenuTexts[] = {
    {"menu.title", 0x1711, 0},          // start, load, name, replay, demo (not "make the disk": ours)
    {"menu.game", 0x048d, 0},           // save, best times, name, speeds, screen, quit, go on
    {"menu.moveSpeed", 0x055c, 0},
    {"menu.fightSpeed", 0x05de, 0},
    {"menu.screenBlank", 0x0c7e, 0},    // its "O" then "N" or "FF" at byte 17 of the second line
    {"menu.quit", 0x1024, 0},
    {"menu.name", 0x0e37, 0},           // the name written in the brackets at bytes 9 to 24
    {"menu.confirm", 0x0bda, 0},
    {"menu.noSave", 0x0a75, 0},         // no saving in a replay
    {"saves.save", 0x0b31, 0},          // the ten places' heading
    {"saves.load", 0x0b31, 1},
    {"bestTimes", 0x0fb1, 0},
    {"replay.none", 0x1772, 0},
    {"replay.readError", 0x178c, 0},
    {"replay.otherDisk", 0x18a1, 0},
    {"disk.insert", 0x0a95, 0},
    {"disk.writeError", 0x0acf, 0},
    {"disk.readError", 0x0b00, 0},
    {"disk.makeFirst", 0x1a6f, 0},     // the user disk is not one (ours: its file damaged)
    {"disk.other", 0x1da6, 0},
};
constexpr size_t kPageTable = 0x5a10;   // the story's 4 pages, then the words over the room
constexpr int kPages = 5;
constexpr size_t kPagesAt = 0x8000;     // where ours go
constexpr int kPageWidth = 32 * 16;     // the original's lines: 32 letters
struct SignPlace {
    const char* key;
    uint16_t text;     // in MAIN.COM
};
constexpr SignPlace kSigns[] = {
    {"sign.pushSpace", 0x0e33},   // PUSH SPACE BAR
    {"sign.level", 0x0e7e},       // LEVEL n
    {"sign.minutes", 0x0ee9},     // n MINUTES LEFT
    {"sign.seconds", 0x0ef9},     // n SECONDS LEFT
};
} // namespace

void translateSigns(const util::Translation& translation, PlayRam& ram)
{
    for (const SignPlace& place : kSigns) {
        const std::string* text = translation.find(place.key);
        if (text == nullptr)
            continue;
        // In capitals; only what our letters have
        std::u32string sign;
        std::array<uint16_t, kSignRows> rows{};
        for (const char32_t c : util::decodeUtf8(*text)) {
            const char32_t upper = util::upperCase(c);
            if (upper == U' ' || upper == U'%' || signGlyph(upper, rows))
                sign.push_back(upper);
        }
        ram.signs[place.text] = sign;
    }
}

std::vector<std::u32string> endingHeadings(const util::Translation& translation)
{
    std::vector<std::u32string> headings(9);
    for (size_t k = 0; k < headings.size(); ++k)
        if (const std::string* text = translation.find("ending." + std::to_string(k + 1)))
            for (const char32_t c : util::decodeUtf8(*text))
                if (headingGlyph(c) != nullptr)
                    headings[k].push_back(c);
    return headings;
}

OwnMenuTexts ownMenuTexts(const util::Translation& translation, bool fromLauncher)
{
    const auto text = [&](const char* key, const char* japanese) {
        if (const std::string* found = translation.find(key))
            return encodeText(*found);
        std::vector<uint8_t> bytes(japanese, japanese + std::char_traits<char>::length(japanese));
        bytes.push_back(0);
        return bytes;
    };
    OwnMenuTexts texts;
    texts.options = text("menu.options", kJapaneseOptions);
    texts.leave = fromLauncher ? text("menu.launcher", kJapaneseLauncher) : text("menu.exit", kJapaneseExit);
    texts.optionList = text("menu.optionList", kJapaneseOptionList);
    texts.sound = text("menu.sound", kJapaneseSound);
    texts.video = text("menu.video", kJapaneseVideo);
    texts.controls = text("menu.controls", kJapaneseControls);
    texts.keys = text("menu.keys", kJapaneseKeys);
    texts.pad = text("menu.pad", kJapanesePad);
    return texts;
}

void translateMenus(const util::Translation& translation, MenuWindow& window)
{
    for (const Place& place : kMenuTexts)
        if (const std::string* text = translation.find(place.key))
            window.translate(place.text, encodeText(*text), place.variant);
}

void translatePages(const util::Translation& translation, std::vector<uint8_t>& texts)
{
    static const char* const kKeys[kPages] = {"story1", "story2", "story3", "story4", "caption"};
    texts.resize(0x10000);
    size_t at = kPagesAt;
    for (int page = 0; page < kPages; ++page) {
        const std::string* text = translation.find(kKeys[page]);
        if (text == nullptr)
            continue;
        const std::vector<uint8_t> bytes = encodePage(*text, kPageWidth);
        if (at + bytes.size() > texts.size())
            break;
        std::copy(bytes.begin(), bytes.end(), texts.begin() + std::ptrdiff_t(at));
        texts[kPageTable + size_t(page) * 2] = uint8_t(at);
        texts[kPageTable + size_t(page) * 2 + 1] = uint8_t(at >> 8);
        at += bytes.size();
    }
}

} // namespace pop1towns
