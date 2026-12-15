#include "core/pop1dos/gameMenu.h"

#include <algorithm>
#include <cstdint>

#include "core/pop1dos/textFont.h"
#include "core/pop1dos/translation.h"

namespace pop1dos {

namespace {
constexpr uint16_t kEgaColors = 0x2CBA;     // DS: 16 colours (r, g, b, 0-63)

// The menu's colours: the first 16 of the palette, as in the game's texts
constexpr int kBlack = 0;
constexpr int kGrey = 7;
constexpr int kRed = 12;
constexpr int kYellow = 14;
constexpr int kWhite = 15;
constexpr int kGold = 6;                    // set like the palace's walls (1000:02fe)

constexpr int kBoxWidth = 232;
constexpr int kRepeatDelay = 24;            // ticks held before a direction repeats
constexpr int kRepeatEvery = 6;
constexpr int kVolumeStep = 10;
constexpr int kDeviceCount = 5;             // Sound::Device
constexpr int kGraphicsCount = 5;           // GraphicsMode

// Keys as KeyPress gives them (SDL's codes)
constexpr int kEnter = '\r';
constexpr int kEscape = 0x1B;
constexpr int kBackspace = 8;
constexpr int kLeftShift = 0x400000E1;
constexpr int kRightShift = 0x400000E5;

int next(int value, int count, int step)
{
    return (value + step + count) % count;
}

void fillRect(platform::IndexedFrame& frame, int left, int top, int right, int bottom, int colour)
{
    for (int y = std::max(top, 0); y < std::min(bottom, platform::IndexedFrame::kHeight); ++y) {
        for (int x = std::max(left, 0); x < std::min(right, platform::IndexedFrame::kWidth); ++x)
            frame.pixels[size_t(y * platform::IndexedFrame::kWidth + x)] = uint8_t(colour);
    }
}

void frameRect(platform::IndexedFrame& frame, int left, int top, int right, int bottom, int colour)
{
    fillRect(frame, left, top, right, top + 1, colour);
    fillRect(frame, left, bottom - 1, right, bottom, colour);
    fillRect(frame, left, top, left + 1, bottom, colour);
    fillRect(frame, right - 1, top, right, bottom, colour);
}

int drawText(const PrinceExe& exe, platform::IndexedFrame& frame, const std::string& text, int x, int baseline,
             int colour)
{
    // The menu's lines have room over them for the capitals' accents
    return drawString(exe, frame, text, x, baseline, colour, true);
}

// A small triangle pointing right, like the ones of the hit points
void drawPointer(platform::IndexedFrame& frame, int x, int middle, int colour)
{
    for (int i = 0; i < 4; ++i)
        fillRect(frame, x + i, middle - 3 + i, x + i + 1, middle + 4 - i, colour);
}
} // namespace

void GameMenu::open(const Settings& settings)
{
    open_ = true;
    page_ = Page::Main;
    cursor_ = 0;
    settings_ = settings;
    heldTicks_.fill(0);
    waitRelease_ = true;
}

const std::vector<GameMenu::Item>& GameMenu::items() const
{
    static const std::vector<Item> main = { Item::Continue, Item::VideoPage, Item::SoundPage, Item::Quit };
    static const std::vector<Item> video = { Item::Screen, Item::ExactPixels, Item::Graphics, Item::Crt, Item::Back };
    static const std::vector<Item> sound = { Item::Device, Item::MusicVolume, Item::EffectsVolume, Item::Back };
    return page_ == Page::Main ? main : page_ == Page::Video ? video : sound;
}

std::string GameMenu::label(Item item) const
{
    switch (item) {
    case Item::Continue: return tr("menu.continue", "CONTINUE");
    case Item::VideoPage: return tr("menu.video", "VIDEO");
    case Item::SoundPage: return tr("menu.sound", "SOUND");
    case Item::Screen: return tr("menu.screen", "SCREEN");
    case Item::Graphics: return tr("menu.graphics", "GRAPHICS");
    case Item::ExactPixels: return tr("menu.exactPixels", "EXACT PIXELS");
    case Item::Crt: return tr("menu.crtFilter", "CRT FILTER");
    case Item::Quit: return tr("menu.quit", "QUIT GAME");
    case Item::Device: return tr("menu.device", "DEVICE");
    case Item::MusicVolume: return tr("menu.musicVolume", "MUSIC VOLUME");
    case Item::EffectsVolume: return tr("menu.effectsVolume", "EFFECTS VOLUME");
    case Item::Back: return tr("menu.back", "BACK");
    }
    return std::string();
}

std::string GameMenu::value(Item item) const
{
    switch (item) {
    case Item::Screen:
        return settings_.fullscreen ? tr("menu.fullScreen", "FULL SCREEN") : tr("menu.window", "WINDOW");
    case Item::Graphics:
        switch (settings_.graphics) {
        case GraphicsMode::Ega: return "EGA";
        case GraphicsMode::Cga: return "CGA";
        case GraphicsMode::Tandy: return "TANDY";
        case GraphicsMode::Hercules: return "HERCULES";
        default: return "VGA";
        }
    case Item::ExactPixels:
        return settings_.exactPixels ? tr("menu.on", "ON") : tr("menu.off", "OFF");
    case Item::Crt:
        return settings_.crtFilter ? tr("menu.on", "ON") : tr("menu.off", "OFF");
    case Item::Device:
        switch (settings_.sound) {
        case Sound::Device::SoundBlaster: return "SOUND BLASTER";
        case Sound::Device::GeneralMidi: return "GENERAL MIDI";
        case Sound::Device::Tandy: return "TANDY";
        case Sound::Device::GameBlaster: return "GAME BLASTER";
        case Sound::Device::Speaker: return "PC SPEAKER";
        }
        break;
    case Item::MusicVolume:
        return std::to_string(settings_.musicVolume) + "%";
    case Item::EffectsVolume:
        return std::to_string(settings_.effectsVolume) + "%";
    default:
        break;
    }
    return std::string();
}

GameMenu::Action GameMenu::change(Item item, int step)
{
    switch (item) {
    case Item::Screen:
        settings_.fullscreen = !settings_.fullscreen;
        return Action::Changed;
    case Item::Graphics:
        settings_.graphics = GraphicsMode(next(int(settings_.graphics), kGraphicsCount, step));
        return Action::Changed;
    case Item::ExactPixels:
        settings_.exactPixels = !settings_.exactPixels;
        return Action::Changed;
    case Item::Crt:
        settings_.crtFilter = !settings_.crtFilter;
        return Action::Changed;
    case Item::Device:
        settings_.sound = Sound::Device(next(int(settings_.sound), kDeviceCount, step));
        return Action::Changed;
    case Item::MusicVolume: {
        const int volume = std::clamp(settings_.musicVolume + step * kVolumeStep, 0, 100);
        if (volume == settings_.musicVolume)
            return Action::None;
        settings_.musicVolume = volume;
        return Action::Changed;
    }
    case Item::EffectsVolume: {
        const int volume = std::clamp(settings_.effectsVolume + step * kVolumeStep, 0, 100);
        if (volume == settings_.effectsVolume)
            return Action::None;
        settings_.effectsVolume = volume;
        return Action::Changed;
    }
    default:
        return Action::None;
    }
}

GameMenu::Action GameMenu::choose()
{
    const Item item = items()[size_t(cursor_)];
    switch (item) {
    case Item::Continue:
        open_ = false;
        return Action::Close;
    case Item::VideoPage:
        page_ = Page::Video;
        cursor_ = 0;
        return Action::None;
    case Item::SoundPage:
        page_ = Page::Sound;
        cursor_ = 0;
        return Action::None;
    case Item::Quit:
        return Action::Quit;
    case Item::Back:
        return back();
    case Item::MusicVolume:
    case Item::EffectsVolume:
        return Action::None;    // the volumes go with left and right
    default:
        return change(item, 1);
    }
}

GameMenu::Action GameMenu::back()
{
    if (page_ != Page::Main) {
        cursor_ = page_ == Page::Video ? 1 : 2;  // on the page it came from
        page_ = Page::Main;
        return Action::None;
    }
    open_ = false;
    return Action::Close;
}

GameMenu::Action GameMenu::key(int key, bool pad)
{
    if (!open_)
        return Action::None;
    if (pad && key == kEnter)
        return back();          // the pad's B
    if (key == kEnter || key == kLeftShift || key == kRightShift)
        return choose();
    if (key == kEscape || key == kBackspace)
        return back();
    return Action::None;
}

GameMenu::Action GameMenu::tick(const HeldControls& held)
{
    if (!open_)
        return Action::None;
    const std::array<bool, 4> now = { held.up || held.upLeft || held.upRight, held.down || held.center,
                                      held.left || held.upLeft, held.right || held.upRight };
    if (waitRelease_) {
        if (now[0] || now[1] || now[2] || now[3])
            return Action::None;
        waitRelease_ = false;
    }
    Action action = Action::None;
    const int count = int(items().size());
    for (size_t d = 0; d < 4; ++d) {
        if (!now[d]) {
            heldTicks_[d] = 0;
            continue;
        }
        const int ticks = heldTicks_[d]++;
        const bool fires = ticks == 0 || (ticks >= kRepeatDelay && (ticks - kRepeatDelay) % kRepeatEvery == 0);
        if (!fires)
            continue;
        switch (d) {
        case 0: cursor_ = next(cursor_, count, -1); break;
        case 1: cursor_ = next(cursor_, count, 1); break;
        default: {
            const Action changed = change(items()[size_t(cursor_)], d == 2 ? -1 : 1);
            if (changed != Action::None)
                action = changed;
            break;
        }
        }
    }
    return action;
}

void GameMenu::draw(const PrinceExe& exe, const platform::IndexedFrame& background, platform::IndexedFrame& out) const
{
    constexpr int kWidth = platform::IndexedFrame::kWidth;
    out = background;
    // The game behind, darker. Its pixels of the first 16 colours take the
    // nearest of the others, so that the menu can have those 16 as the
    // game's texts have them
    std::array<uint8_t, 16> nearest{};
    for (int c = 0; c < 16; ++c) {
        int best = 16;
        int bestDistance = 1 << 30;
        for (int o = 16; o < 256; ++o) {
            int distance = 0;
            for (int k = 0; k < 3; ++k) {
                const int d = int(background.palette[size_t(c * 3 + k)]) - background.palette[size_t(o * 3 + k)];
                distance += d * d;
            }
            if (distance < bestDistance) {
                bestDistance = distance;
                best = o;
            }
        }
        nearest[size_t(c)] = uint8_t(best);
    }
    for (uint8_t& pixel : out.pixels) {
        if (pixel < 16)
            pixel = nearest[pixel];
    }
    for (size_t i = 16 * 3; i < out.palette.size(); ++i)
        out.palette[i] = uint8_t(out.palette[i] * 2 / 5);
    for (size_t i = 0; i < 16 * 3; ++i) {
        const int value = exe.byte(uint16_t(kEgaColors + i));
        out.palette[i] = uint8_t((value << 2) | (value >> 4));
    }
    const uint8_t gold[3] = { 0x30, 0x26, 0x14 };
    for (int k = 0; k < 3; ++k)
        out.palette[size_t(kGold * 3 + k)] = uint8_t((gold[k] << 2) | (gold[k] >> 4));

    // The box: black, with a double golden frame
    const std::vector<Item>& list = items();
    const int above = fontAbove(exe);
    const int lineHeight = above + fontBelow(exe) + 5;
    const int height = 22 + lineHeight * (int(list.size()) + 1) + 6;
    const int left = (kWidth - kBoxWidth) / 2;
    const int top = (platform::IndexedFrame::kHeight - height) / 2;
    const int right = left + kBoxWidth;
    const int bottom = top + height;
    fillRect(out, left, top, right, bottom, kBlack);
    frameRect(out, left, top, right, bottom, kGold);
    frameRect(out, left + 3, top + 3, right - 3, bottom - 3, kGold);

    // The title, in the middle
    const std::string title = page_ == Page::Main  ? tr("menu.options", "OPTIONS")
                              : page_ == Page::Video ? tr("menu.video", "VIDEO")
                                                     : tr("menu.sound", "SOUND");
    int baseline = top + 10 + above;
    drawText(exe, out, title, left + (kBoxWidth - textWidth(exe, title)) / 2, baseline, kYellow);
    baseline += lineHeight + 4;

    for (size_t i = 0; i < list.size(); ++i) {
        const bool selected = int(i) == cursor_;
        const int colour = selected ? kWhite : kGrey;
        if (selected)
            drawPointer(out, left + 12, baseline - above / 2, kRed);
        drawText(exe, out, label(list[i]), left + 22, baseline, colour);
        const std::string shown = value(list[i]);
        if (!shown.empty()) {
            drawText(exe, out, shown, right - 14 - textWidth(exe, shown), baseline,
                     selected ? kYellow : colour);
        }
        baseline += lineHeight;
    }
}

} // namespace pop1dos
