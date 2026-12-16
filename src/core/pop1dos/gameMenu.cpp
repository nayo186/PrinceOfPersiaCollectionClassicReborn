#include "core/pop1dos/gameMenu.h"

#include "util/pictureFilter.h"

#include <algorithm>
#include <cstdint>
#include <cmath>
#include <cstdlib>

#include "core/pop1dos/textFont.h"
#include "core/pop1dos/translation.h"
#include "platform/gamepad.h"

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

constexpr int kWaitTicks = 3 * 60;          // for a pad's new button
constexpr int kPadLines = 10;               // the pad's page: its buttons' lines

#include "core/pop1dos/padPicture.inc"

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

// A line of this width (in the picture's pixels) on a picture with
// transparency, its edges smooth; from a point to itself, a round dot
void overlayLine(platform::RgbFrame& picture, float x0, float y0, float x1, float y1, float width, uint32_t colour)
{
    const float half = width / 2;
    const int left = std::max(0, int(std::min(x0, x1) - half - 1));
    const int right = std::min(picture.width - 1, int(std::max(x0, x1) + half + 1));
    const int top = std::max(0, int(std::min(y0, y1) - half - 1));
    const int bottom = std::min(picture.height - 1, int(std::max(y0, y1) + half + 1));
    const float dx = x1 - x0, dy = y1 - y0;
    const float length2 = dx * dx + dy * dy;
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right; ++x) {
            const float cx = float(x) + 0.5f, cy = float(y) + 0.5f;
            float t = length2 > 0 ? ((cx - x0) * dx + (cy - y0) * dy) / length2 : 0;
            t = std::clamp(t, 0.0f, 1.0f);
            const float ox = x0 + t * dx - cx, oy = y0 + t * dy - cy;
            const float cover = std::clamp(half + 0.5f - std::sqrt(ox * ox + oy * oy), 0.0f, 1.0f);
            if (cover <= 0)
                continue;
            // Over what is there
            uint32_t& pixel = picture.pixels[size_t(y) * size_t(picture.width) + size_t(x)];
            const float under = float(pixel >> 24) / 255.0f;
            const float alpha = cover + under * (1 - cover);
            uint32_t mixed = uint32_t(std::lround(alpha * 255)) << 24;
            for (int shift = 0; shift < 24; shift += 8) {
                const float a = float((colour >> shift) & 0xFF);
                const float b = float((pixel >> shift) & 0xFF);
                const float c = alpha > 0 ? (a * cover + b * under * (1 - cover)) / alpha : 0;
                mixed |= uint32_t(std::lround(c)) << shift;
            }
            pixel = mixed;
        }
    }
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
    waitingButton_ = -1;
}

int GameMenu::padButtonOf(int line)
{
    using platform::PadButton;
    static const PadButton kOrder[kPadLines] = {PadButton::LT, PadButton::LB, PadButton::Back,  PadButton::RT,
                                                PadButton::RB, PadButton::Y,  PadButton::X,     PadButton::B,
                                                PadButton::A,  PadButton::Start};
    return line >= 0 && line < kPadLines ? int(kOrder[line]) : -1;
}

void GameMenu::givePadAction(int button, int action)
{
    for (int& other : settings_.padActions) {
        if (action >= 0 && other == action)
            other = settings_.padActions[size_t(button)];
    }
    settings_.padActions[size_t(button)] = action;
}

std::string GameMenu::padActionName(int action) const
{
    switch (PadAction(action)) {
    case PadAction::Action: return tr("pad.action", "ACTION");
    case PadAction::Jump: return tr("pad.jump", "JUMP");
    case PadAction::Crouch: return tr("pad.crouch", "CROUCH");
    case PadAction::Time: return tr("pad.time", "TIME");
    case PadAction::Menu: return tr("pad.menu", "MENU");
    }
    return "-";
}

const std::vector<GameMenu::Item>& GameMenu::items() const
{
    static const std::vector<Item> main = { Item::Continue, Item::VideoPage, Item::SoundPage, Item::ControlsPage, Item::Quit };
    static const std::vector<Item> video = { Item::Screen, Item::ExactPixels, Item::Graphics, Item::Crt, Item::Filter, Item::Fps, Item::Back };
    static const std::vector<Item> sound = { Item::Device, Item::MusicVolume, Item::EffectsVolume, Item::Back };
    static const std::vector<Item> controls = { Item::KeyboardPage, Item::PadPage, Item::Back };
    static const std::vector<Item> keyboard = { Item::Back };
    static const std::vector<Item> pad = { Item::PadButton, Item::PadButton, Item::PadButton, Item::PadButton,
                                           Item::PadButton, Item::PadButton, Item::PadButton, Item::PadButton,
                                           Item::PadButton, Item::PadButton, Item::RestorePad, Item::Back };
    switch (page_) {
    case Page::Video: return video;
    case Page::Sound: return sound;
    case Page::Controls: return controls;
    case Page::Keyboard: return keyboard;
    case Page::Pad: return pad;
    default: return main;
    }
}

std::string GameMenu::label(Item item) const
{
    switch (item) {
    case Item::Continue: return tr("menu.continue", "CONTINUE");
    case Item::VideoPage: return tr("menu.video", "VIDEO");
    case Item::SoundPage: return tr("menu.sound", "SOUND");
    case Item::ControlsPage: return tr("menu.controls", "CONTROLS");
    case Item::KeyboardPage: return tr("menu.keyboard", "KEYBOARD");
    case Item::PadPage: return tr("menu.pad", "PAD");
    case Item::RestorePad: return tr("menu.restorePad", "RESTORE BUTTONS");
    case Item::PadButton: return std::string();
    case Item::Screen: return tr("menu.screen", "SCREEN");
    case Item::Graphics: return tr("menu.graphics", "GRAPHICS");
    case Item::ExactPixels: return tr("menu.exactPixels", "EXACT PIXELS");
    case Item::Crt: return tr("menu.crtFilter", "CRT FILTER");
    case Item::Fps: return tr("menu.fps", "FPS");
    case Item::Filter: return tr("menu.filter", "FILTER");
    case Item::Quit: return fromLauncher_ ? tr("menu.launcher", "BACK TO LAUNCHER") : tr("menu.quit", "QUIT GAME");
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
    case Item::Filter:
        switch (settings_.pictureFilter) {
        case 1: return tr("menu.soft", "SOFT");
        case 2: return "SCALE4X";
        case 3: return "XBRZ";
        default: return tr("menu.off", "OFF");
        }
    case Item::Fps:
        return settings_.fps == 0 ? tr("menu.original", "ORIGINAL") : std::to_string(settings_.fps);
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
    case Item::Filter:
        settings_.pictureFilter = next(settings_.pictureFilter, util::kPictureFilters, step);
        return Action::Changed;
    case Item::Fps: {
        static const int kChoices[] = {0, 30, 60, 120};
        int at = 0;
        while (at < 3 && kChoices[at] != settings_.fps)
            ++at;
        settings_.fps = kChoices[next(at, 4, step)];
        return Action::Changed;
    }
    case Item::Device:
        settings_.sound = Sound::Device(next(int(settings_.sound), kDeviceCount, step));
        return Action::Changed;
    case Item::PadButton: {
        // Its action: none, then each of them
        const int button = padButtonOf(cursor_);
        const int action = next(settings_.padActions[size_t(button)] + 1, kPadActions + 1, step) - 1;
        givePadAction(button, action);
        return Action::Changed;
    }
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
    case Item::ControlsPage:
        page_ = Page::Controls;
        cursor_ = 0;
        return Action::None;
    case Item::KeyboardPage:
        page_ = Page::Keyboard;
        cursor_ = 0;
        return Action::None;
    case Item::PadPage:
        page_ = Page::Pad;
        cursor_ = 0;
        return Action::None;
    case Item::PadButton:
        // The next of the pad's buttons pressed takes this one's action
        waitingButton_ = padButtonOf(cursor_);
        waitTicks_ = kWaitTicks;
        return Action::None;
    case Item::RestorePad:
        settings_.padActions = kDefaultPadActions;
        return Action::Changed;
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
    waitingButton_ = -1;
    // To the page it came from, on its line
    switch (page_) {
    case Page::Main:
        open_ = false;
        return Action::Close;
    case Page::Keyboard:
    case Page::Pad:
        cursor_ = page_ == Page::Keyboard ? 0 : 1;
        page_ = Page::Controls;
        return Action::None;
    default:
        cursor_ = page_ == Page::Video ? 1 : page_ == Page::Sound ? 2 : 3;
        page_ = Page::Main;
        return Action::None;
    }
}

GameMenu::Action GameMenu::key(const platform::KeyPress& press)
{
    using platform::PadButton;
    if (!open_)
        return Action::None;
    if (waitingButton_ >= 0) {
        // The new button: the two swap their actions. Esc leaves it as it was
        if (press.pad && press.padButton >= 0 && press.padButton < kPadMapped) {
            std::swap(settings_.padActions[size_t(waitingButton_)], settings_.padActions[size_t(press.padButton)]);
            waitingButton_ = -1;
            waitRelease_ = true;    // the button may also stand for Up or Down
            return Action::Changed;
        }
        if (!press.pad && (press.key == kEscape || press.key == kBackspace))
            waitingButton_ = -1;
        return Action::None;
    }
    if (press.click) {
        for (const Hit& hit : hits_) {
            if (press.x >= hit.left && press.x < hit.right && press.y >= hit.top && press.y < hit.bottom) {
                cursor_ = hit.line;
                return choose();
            }
        }
        return Action::None;
    }
    if (press.pad) {
        // As on the pads of today, whatever the buttons do in the game
        if (press.padButton == int(PadButton::A))
            return choose();
        if (press.padButton == int(PadButton::B) || press.padButton == int(PadButton::Start))
            return back();
        return Action::None;
    }
    if (press.key == kEnter || press.key == kLeftShift || press.key == kRightShift)
        return choose();
    if (press.key == kEscape || press.key == kBackspace)
        return back();
    return Action::None;
}

GameMenu::Action GameMenu::tick(const HeldControls& held)
{
    if (!open_)
        return Action::None;
    if (waitingButton_ >= 0) {
        if (--waitTicks_ <= 0)
            waitingButton_ = -1;    // no button: as it was
        return Action::None;
    }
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

    hits_.clear();
    switch (page_) {
    case Page::Keyboard: drawKeyboard(exe, out); break;
    case Page::Pad: drawPad(exe, out); break;
    default: drawList(exe, out); break;
    }
}

void GameMenu::drawList(const PrinceExe& exe, platform::IndexedFrame& out) const
{
    constexpr int kWidth = platform::IndexedFrame::kWidth;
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
    std::string title = tr("menu.options", "OPTIONS");
    switch (page_) {
    case Page::Video: title = tr("menu.video", "VIDEO"); break;
    case Page::Sound: title = tr("menu.sound", "SOUND"); break;
    case Page::Controls: title = tr("menu.controls", "CONTROLS"); break;
    default: break;
    }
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
        hits_.push_back({ int(i), left + 6, baseline - above - 2, right - 6, baseline - above - 2 + lineHeight });
        baseline += lineHeight;
    }
}

// The whole screen's box, with its title; the baseline under the title
namespace {
int drawPageBox(const PrinceExe& exe, platform::IndexedFrame& out, const std::string& title)
{
    constexpr int kWidth = platform::IndexedFrame::kWidth;
    constexpr int kHeight = platform::IndexedFrame::kHeight;
    fillRect(out, 4, 4, kWidth - 4, kHeight - 4, kBlack);
    frameRect(out, 4, 4, kWidth - 4, kHeight - 4, kGold);
    frameRect(out, 7, 7, kWidth - 7, kHeight - 7, kGold);
    const int baseline = 14 + fontAbove(exe);
    drawText(exe, out, title, (kWidth - textWidth(exe, title)) / 2, baseline, kYellow);
    return baseline;
}
} // namespace

void GameMenu::drawKeyboard(const PrinceExe& exe, platform::IndexedFrame& out) const
{
    // The keys of the original (process_key, 1000:05a1) and ours
    struct Line {
        const char* keyId;
        const char* key;
        const char* whatId;
        const char* what;
    };
    static const Line kLines[] = {
        { "keys.arrows", "ARROWS", "keys.move", "RUN, JUMP, CROUCH" },
        { "keys.shift", "SHIFT", "keys.action", "GRAB, PICK UP, STRIKE" },
        { "keys.shiftArrow", "SHIFT+ARROW", "keys.step", "CAREFUL STEP" },
        { "keys.space", "SPACE", "keys.time", "TIME LEFT" },
        { "", "ESC", "keys.menu", "THIS MENU" },
        { "", "P", "keys.pause", "PAUSE" },
        { "", "CTRL+A", "keys.restart", "RESTART THE LEVEL" },
        { "", "CTRL+G", "keys.save", "SAVE THE GAME" },
        { "", "CTRL+L", "keys.load", "LOAD IT (IN THE TITLE)" },
        { "", "CTRL+R", "keys.title", "BACK TO THE TITLE" },
        { "", "CTRL+S", "keys.sound", "SOUND ON / OFF" },
        { "", "CTRL+Q", "keys.quit", "QUIT" },
        { "", "ALT+ENTER", "keys.fullScreen", "FULL SCREEN" },
    };
    const int above = fontAbove(exe);
    const int lineHeight = above + fontBelow(exe) + 2;
    int baseline = drawPageBox(exe, out, tr("menu.keyboard", "KEYBOARD")) + lineHeight + 4;
    int keyWidth = 0;
    for (const Line& line : kLines)
        keyWidth = std::max(keyWidth, textWidth(exe, *line.keyId ? tr(line.keyId, line.key) : line.key));
    for (const Line& line : kLines) {
        drawText(exe, out, *line.keyId ? tr(line.keyId, line.key) : line.key, 18, baseline, kGold);
        drawText(exe, out, tr(line.whatId, line.what), 18 + keyWidth + 12, baseline, kGrey);
        baseline += lineHeight;
    }
    baseline += 4;
    const std::string back = tr("menu.back", "BACK");
    drawPointer(out, 18, baseline - above / 2, kRed);
    drawText(exe, out, back, 28, baseline, kWhite);
    hits_.push_back({ 0, 12, baseline - above - 2, 40 + textWidth(exe, back), baseline + 4 });
}

void GameMenu::drawPad(const PrinceExe& exe, platform::IndexedFrame& out) const
{
    using platform::PadButton;
    constexpr int kWidth = platform::IndexedFrame::kWidth;
    const int above = fontAbove(exe);
    drawPageBox(exe, out, tr("menu.pad", "PAD"));

    // The picture, in the middle: drawn with its lines in the overlay, finer
    // than the game's pixels (made again when the line chosen changes)
    const int pictureLeft = (kWidth - kPadPictureWidth) / 2;
    const int pictureTop = 30;
    const bool newOverlay = overlayCursor_ != cursor_ || overlay_.pixels.empty();
    if (newOverlay) {
        overlay_.width = kWidth * kPadPictureScale;
        overlay_.height = platform::IndexedFrame::kHeight * kPadPictureScale;
        overlay_.pixels.assign(size_t(overlay_.width) * size_t(overlay_.height), 0);
        size_t at = 0;
        const int pictureWidth = kPadPictureWidth * kPadPictureScale;
        const size_t pixels = size_t(pictureWidth) * size_t(kPadPictureHeight * kPadPictureScale);
        for (size_t r = 0; r + 1 < sizeof(kPadPictureRuns) && at < pixels; r += 2) {
            const uint8_t* rgb = &kPadPicturePalette[kPadPictureRuns[r + 1] * 3];
            const uint32_t colour = 0xFF000000u | (uint32_t(rgb[0]) << 16) | (uint32_t(rgb[1]) << 8) | rgb[2];
            for (int k = 0; k < kPadPictureRuns[r] && at < pixels; ++k, ++at) {
                const int x = pictureLeft * kPadPictureScale + int(at % size_t(pictureWidth));
                const int y = pictureTop * kPadPictureScale + int(at / size_t(pictureWidth));
                overlay_.pixels[size_t(y) * size_t(overlay_.width) + size_t(x)] = colour;
            }
        }
        overlayCursor_ = cursor_;
        ++overlayVersion_;
    }

    // A label on a side with a line to its button (or buttons)
    const bool blink = (waitTicks_ / 15) % 2 == 0;
    auto drawLabel = [&](int line, int index, int count, bool onRight, const std::vector<int>& points,
                         const std::string& name, const std::string& what) {
        const int middle = pictureTop + 2 + index * (kPadPictureHeight + 2) / std::max(1, count - 1);
        const int baseline = middle + above / 2;
        const bool selected = line >= 0 && line == cursor_;
        const uint32_t lineColour = selected ? 0xFFFFFFFFu : 0xFF7A7A84u;
        const int end = onRight ? pictureLeft + kPadPictureWidth + 4 : pictureLeft - 5;
        if (newOverlay) {
            constexpr float kScale = float(kPadPictureScale);
            for (int point : points) {
                const float px = float(pictureLeft) * kScale + float(kPadPicturePoints[point][0]);
                const float py = float(pictureTop) * kScale + float(kPadPicturePoints[point][1]);
                const float ex = (float(end) + 0.5f) * kScale;
                const float ey = (float(middle) + 0.5f) * kScale;
                overlayLine(overlay_, px, py, ex, ey, selected ? 2.4f : 1.8f, lineColour);
                overlayLine(overlay_, px, py, px, py, 7.0f, lineColour);   // a dot on the button
            }
        }
        // The button's name and what it does; only that if there is no room.
        // The chosen one with the pointer before it
        constexpr int kRoom = 76;
        std::string first = name.empty() ? std::string() : name + " ";
        if (textWidth(exe, first + what) > kRoom)
            first.clear();
        const int width = textWidth(exe, first + what);
        const int x = onRight ? end + 10 : end - 4 - width;
        if (selected)
            drawPointer(out, x - 7, middle, kRed);
        drawText(exe, out, first, x, baseline, kGold);
        drawText(exe, out, what, x + textWidth(exe, first), baseline, selected ? kWhite : kGrey);
        if (line >= 0)
            hits_.push_back({ line, x - 2, middle - above / 2 - 3, x + width + 2, middle + above / 2 + 4 });
    };
    static const char* const kNames[] = { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "BACK", "START" };
    auto buttonLine = [&](int line, int index, int count, bool onRight) {
        const int button = padButtonOf(line);
        std::string what = padActionName(settings_.padActions[size_t(button)]);
        if (button == waitingButton_)
            what = blink ? "???  " + std::to_string((waitTicks_ + 59) / 60) : std::string();
        drawLabel(line, index, count, onRight, { button }, kNames[button], what);
    };
    // Left: LT, LB, Back and the moves (the left stick and the directional pad)
    for (int line = 0; line < 3; ++line)
        buttonLine(line, line, 4, false);
    drawLabel(-1, 3, 4, false, { int(PadButton::LeftStick), 12 }, std::string(), tr("pad.move", "MOVE"));
    // Right: RT, RB, Y, X, B, A, Start
    for (int line = 3; line < kPadLines; ++line)
        buttonLine(line, line - 3, 7, true);

    // Under it: restore, back; and what to do while a button waits
    int baseline = pictureTop + kPadPictureHeight + 22 + above;
    for (int line = kPadLines; line < kPadLines + 2; ++line) {
        const std::string text = line == kPadLines ? tr("menu.restorePad", "RESTORE BUTTONS") : tr("menu.back", "BACK");
        const bool selected = line == cursor_;
        const int x = (kWidth - textWidth(exe, text)) / 2;
        if (selected)
            drawPointer(out, x - 10, baseline - above / 2, kRed);
        drawText(exe, out, text, x, baseline, selected ? kWhite : kGrey);
        hits_.push_back({ line, x - 12, baseline - above - 2, x + textWidth(exe, text) + 4, baseline + 4 });
        baseline += above + fontBelow(exe) + 5;
    }
    if (waitingButton_ >= 0) {
        const std::string hint = tr("menu.pressButton", "PRESS THE NEW BUTTON");
        drawText(exe, out, hint, (kWidth - textWidth(exe, hint)) / 2, baseline + 4, kYellow);
    }
}

} // namespace pop1dos
