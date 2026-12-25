#include "core/pop2dos/gameMenu.h"

#include <algorithm>
#include <cstdint>

#include "core/pop2dos/translation.h"
#include "platform/gamepad.h"
#include "platform/padPicture.h"
#include "util/pictureFilter.h"

namespace pop2dos {

namespace {
// The menu's colours: the first 16 of the palette are made its own (the
// game's pixels of those take the nearest of the others)
constexpr uint8_t kBlack = 0;
constexpr uint8_t kGrey = 1;
constexpr uint8_t kWhite = 2;
constexpr uint8_t kYellow = 3;
constexpr uint8_t kRed = 4;
constexpr uint8_t kGold = 5;
constexpr uint8_t kMenuColours[][3] = {
    {0, 0, 0}, {170, 170, 170}, {255, 255, 255}, {255, 255, 85}, {220, 40, 40}, {196, 152, 80},
};
constexpr int kOwnColours = 6;

constexpr int kBoxWidth = 220;
constexpr int kRepeatDelay = 24;            // ticks held before a direction repeats
constexpr int kRepeatEvery = 6;
constexpr int kVolumeStep = 10;

// Keys as KeyPress gives them (SDL's codes)
constexpr int kEnter = '\r';
constexpr int kEscape = 0x1B;
constexpr int kBackspace = 8;
constexpr int kLeftShift = 0x400000E1;
constexpr int kRightShift = 0x400000E5;

constexpr int kWaitTicks = 3 * 60;          // for a pad's new button
constexpr int kPadLines = 10;               // the pad's page: its buttons' lines
constexpr int kPadPictureScale = 4;         // the overlay's pixels in each of the game's

// A text of the menu, translated (the key's "menu." in the file)
std::string tr(const char* key, const char* english)
{
    return translatedText(std::string("menu.") + key, english);
}

int next(int value, int count, int step)
{
    return (value + step + count) % count;
}

void fill(Canvas& canvas, int left, int top, int right, int bottom, uint8_t colour)
{
    fillRect(canvas, {top, left, bottom, right}, colour);
}

void frame(Canvas& canvas, int left, int top, int right, int bottom, uint8_t colour)
{
    fill(canvas, left, top, right, top + 1, colour);
    fill(canvas, left, bottom - 1, right, bottom, colour);
    fill(canvas, left, top, left + 1, bottom, colour);
    fill(canvas, right - 1, top, right, bottom, colour);
}

// The text with its baseline at `baseline`
void text(const TextFont& font, Canvas& canvas, const std::string& line, int x, int baseline, uint8_t colour)
{
    font.draw(canvas, line, baseline - font.above(), x, colour);
}

// A small triangle pointing right
void pointer(Canvas& canvas, int x, int middle, uint8_t colour)
{
    for (int i = 0; i < 4; ++i)
        fill(canvas, x + i, middle - 3 + i, x + i + 1, middle + 4 - i, colour);
}

int lineHeight(const TextFont& font)
{
    return font.above() + font.below() + 6;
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

std::string GameMenu::padActionName(int action)
{
    switch (PadAction(action)) {
    case PadAction::Action: return tr("action", "ACTION");
    case PadAction::Sword: return tr("sword", "SWORD");
    case PadAction::Jump: return tr("jump", "JUMP");
    case PadAction::Crouch: return tr("crouch", "CROUCH");
    case PadAction::Time: return tr("time", "TIME");
    case PadAction::Menu: return tr("menu", "MENU");
    }
    return "-";
}

const std::vector<GameMenu::Item>& GameMenu::items() const
{
    static const std::vector<Item> main = {Item::Continue, Item::OptionsPage, Item::Quit};
    static const std::vector<Item> options = {Item::SoundPage, Item::VideoPage, Item::ControlsPage, Item::Back};
    // (our letters can be chosen in English: a translation always has them)
    static const std::vector<Item> video = {Item::Screen, Item::Crt, Item::Filter, Item::Fps, Item::Letters, Item::Back};
    static const std::vector<Item> videoTranslated = {Item::Screen, Item::Crt, Item::Filter, Item::Fps, Item::Back};
    static const std::vector<Item> sound = {Item::Device, Item::MusicVolume, Item::EffectsVolume, Item::Back};
    static const std::vector<Item> controls = {Item::KeyboardPage, Item::PadPage, Item::Back};
    static const std::vector<Item> keyboard = {Item::Back};
    static const std::vector<Item> pad = {Item::PadButton, Item::PadButton, Item::PadButton, Item::PadButton,
                                          Item::PadButton, Item::PadButton, Item::PadButton, Item::PadButton,
                                          Item::PadButton, Item::PadButton, Item::RestorePad, Item::Back};
    switch (page_) {
    case Page::Options: return options;
    case Page::Video: return translated() ? videoTranslated : video;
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
    case Item::Continue: return tr("continue", "CONTINUE");
    case Item::OptionsPage: return tr("options", "OPTIONS");
    case Item::Quit: return fromLauncher_ ? tr("launcher", "BACK TO LAUNCHER") : tr("quit", "QUIT GAME");
    case Item::SoundPage: return tr("sound", "SOUND");
    case Item::VideoPage: return tr("video", "VIDEO");
    case Item::ControlsPage: return tr("controls", "CONTROLS");
    case Item::Screen: return tr("screen", "SCREEN");
    case Item::Crt: return tr("crtFilter", "CRT FILTER");
    case Item::Filter: return tr("filter", "FILTER");
    case Item::Letters: return "LETTERS";
    case Item::Fps: return tr("fps", "FPS");
    case Item::Device: return tr("device", "DEVICE");
    case Item::MusicVolume: return tr("musicVolume", "MUSIC VOLUME");
    case Item::EffectsVolume: return tr("effectsVolume", "EFFECTS VOLUME");
    case Item::KeyboardPage: return tr("keyboard", "KEYBOARD");
    case Item::PadPage: return tr("pad", "PAD");
    case Item::RestorePad: return tr("restorePad", "RESTORE BUTTONS");
    case Item::PadButton: return std::string();
    case Item::Back: return tr("back", "BACK");
    }
    return std::string();
}

std::string GameMenu::value(Item item) const
{
    switch (item) {
    case Item::Screen:
        return settings_.fullscreen ? tr("fullScreen", "FULL SCREEN") : tr("window", "WINDOW");
    case Item::Crt:
        return settings_.crtFilter ? tr("on", "ON") : tr("off", "OFF");
    case Item::Filter:
        switch (settings_.pictureFilter) {
        case 1: return tr("soft", "SOFT");
        case 2: return "SCALE4X";
        case 3: return "XBRZ";
        default: return tr("off", "OFF");
        }
    case Item::Letters:
        return settings_.ownLetters ? "OURS" : "ORIGINAL";
    case Item::Fps:
        return settings_.fps == 0 ? tr("original", "ORIGINAL") : std::to_string(settings_.fps);
    case Item::Device:
        switch (settings_.sound) {
        case SoundDevice::SoundBlaster: return "SOUND BLASTER PRO";
        case SoundDevice::GeneralMidi: return "GENERAL MIDI";
        case SoundDevice::Speaker: return tr("speaker", "PC SPEAKER");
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
    case Item::Crt:
        settings_.crtFilter = !settings_.crtFilter;
        return Action::Changed;
    case Item::Filter:
        settings_.pictureFilter = next(settings_.pictureFilter, util::kPictureFilters, step);
        return Action::Changed;
    case Item::Letters:
        settings_.ownLetters = !settings_.ownLetters;
        return Action::Changed;
    case Item::Fps: {
        // ORIGINAL, 30, 60, 120
        static const int kChoices[] = {0, 30, 60, 120};
        int at = 0;
        while (at < 3 && kChoices[at] != settings_.fps)
            ++at;
        settings_.fps = kChoices[next(at, 4, step)];
        return Action::Changed;
    }
    case Item::Device: {
        // The next one that can be used
        int device = int(settings_.sound);
        for (int tries = 0; tries < kSoundDevices; ++tries) {
            device = next(device, kSoundDevices, step);
            if (usable_[size_t(device)])
                break;
        }
        if (device == int(settings_.sound))
            return Action::None;
        settings_.sound = SoundDevice(device);
        return Action::Changed;
    }
    case Item::PadButton: {
        // Its action: none, then each of them
        const int button = padButtonOf(cursor_);
        const int action = next(settings_.padActions[size_t(button)] + 1, kPadActions + 1, step) - 1;
        givePadAction(button, action);
        return Action::Changed;
    }
    case Item::MusicVolume:
    case Item::EffectsVolume: {
        int& volume = item == Item::MusicVolume ? settings_.musicVolume : settings_.effectsVolume;
        const int changed = std::clamp(volume + step * kVolumeStep, 0, 100);
        if (changed == volume)
            return Action::None;
        volume = changed;
        return Action::Changed;
    }
    default:
        return Action::None;
    }
}

void GameMenu::goTo(Page page)
{
    page_ = page;
    cursor_ = 0;
}

GameMenu::Action GameMenu::choose()
{
    const Item item = items()[size_t(cursor_)];
    switch (item) {
    case Item::Continue:
        open_ = false;
        return Action::Close;
    case Item::OptionsPage: goTo(Page::Options); return Action::None;
    case Item::SoundPage: goTo(Page::Sound); return Action::None;
    case Item::VideoPage: goTo(Page::Video); return Action::None;
    case Item::ControlsPage: goTo(Page::Controls); return Action::None;
    case Item::KeyboardPage: goTo(Page::Keyboard); return Action::None;
    case Item::PadPage: goTo(Page::Pad); return Action::None;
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
    case Page::Options:
        page_ = Page::Main;
        cursor_ = 1;
        return Action::None;
    case Page::Keyboard:
    case Page::Pad:
        cursor_ = page_ == Page::Keyboard ? 0 : 1;
        page_ = Page::Controls;
        return Action::None;
    default:
        cursor_ = page_ == Page::Sound ? 0 : page_ == Page::Video ? 1 : 2;
        page_ = Page::Options;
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
    const std::array<bool, 4> now = {held.up, held.down, held.left, held.right};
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
        if (ticks != 0 && (ticks < kRepeatDelay || (ticks - kRepeatDelay) % kRepeatEvery != 0))
            continue;
        if (d == 0) {
            cursor_ = next(cursor_, count, -1);
        } else if (d == 1) {
            cursor_ = next(cursor_, count, 1);
        } else {
            const Action changed = change(items()[size_t(cursor_)], d == 2 ? -1 : 1);
            if (changed != Action::None)
                action = changed;
        }
    }
    return action;
}

void GameMenu::draw(const TextFont& font, const platform::IndexedFrame& background, platform::IndexedFrame& out) const
{
    out = background;
    // The game behind, darker; its pixels of the menu's colours take the
    // nearest of the others
    std::array<uint8_t, kOwnColours> nearest{};
    for (int c = 0; c < kOwnColours; ++c) {
        int best = kOwnColours;
        int bestDistance = 1 << 30;
        for (int o = kOwnColours; o < 256; ++o) {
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
    Canvas canvas;
    for (size_t i = 0; i < canvas.pixels.size(); ++i) {
        const uint8_t pixel = out.pixels[i];
        canvas.pixels[i] = pixel < kOwnColours ? nearest[pixel] : pixel;
    }
    for (size_t i = kOwnColours * 3; i < out.palette.size(); ++i)
        out.palette[i] = uint8_t(out.palette[i] * 2 / 5);
    for (int c = 0; c < kOwnColours; ++c)
        for (int k = 0; k < 3; ++k)
            out.palette[size_t(c * 3 + k)] = kMenuColours[c][k];

    hits_.clear();
    switch (page_) {
    case Page::Keyboard: drawKeyboard(font, canvas); break;
    case Page::Pad: drawPad(font, canvas); break;
    default: drawList(font, canvas); break;
    }
    out.pixels = canvas.pixels;
}

void GameMenu::drawList(const TextFont& font, Canvas& canvas) const
{
    // The box: black, with a double golden frame
    const std::vector<Item>& list = items();
    const int above = font.above();
    const int height = 22 + lineHeight(font) * (int(list.size()) + 1) + 6;
    const int left = (Canvas::kWidth - kBoxWidth) / 2;
    const int top = (Canvas::kHeight - height) / 2;
    const int right = left + kBoxWidth;
    const int bottom = top + height;
    fill(canvas, left, top, right, bottom, kBlack);
    frame(canvas, left, top, right, bottom, kGold);
    frame(canvas, left + 3, top + 3, right - 3, bottom - 3, kGold);

    // The title, in the middle
    std::string title = "PRINCE OF PERSIA 2";
    switch (page_) {
    case Page::Options: title = tr("options", "OPTIONS"); break;
    case Page::Video: title = tr("video", "VIDEO"); break;
    case Page::Sound: title = tr("sound", "SOUND"); break;
    case Page::Controls: title = tr("controls", "CONTROLS"); break;
    default: break;
    }
    int baseline = top + 11 + above;
    text(font, canvas, title, left + (kBoxWidth - font.width(title)) / 2, baseline, kYellow);
    baseline += lineHeight(font) + 4;

    for (size_t i = 0; i < list.size(); ++i) {
        const bool selected = int(i) == cursor_;
        const uint8_t colour = selected ? kWhite : kGrey;
        if (selected)
            pointer(canvas, left + 12, baseline - above / 2, kRed);
        text(font, canvas, label(list[i]), left + 22, baseline, colour);
        const std::string shown = value(list[i]);
        if (!shown.empty())
            text(font, canvas, shown, right - 14 - font.width(shown), baseline, selected ? kYellow : colour);
        hits_.push_back({int(i), left + 6, baseline - above - 3, right - 6, baseline - above - 3 + lineHeight(font)});
        baseline += lineHeight(font);
    }
}

namespace {
// The whole screen's box, with its title; the baseline under the title
int pageBox(const TextFont& font, Canvas& canvas, const std::string& title)
{
    fill(canvas, 4, 4, Canvas::kWidth - 4, Canvas::kHeight - 4, kBlack);
    frame(canvas, 4, 4, Canvas::kWidth - 4, Canvas::kHeight - 4, kGold);
    frame(canvas, 7, 7, Canvas::kWidth - 7, Canvas::kHeight - 7, kGold);
    const int baseline = 15 + font.above();
    text(font, canvas, title, (Canvas::kWidth - font.width(title)) / 2, baseline, kYellow);
    return baseline;
}
} // namespace

void GameMenu::drawKeyboard(const TextFont& font, Canvas& canvas) const
{
    // The game's keys (1000:02be) and ours
    static const char* const kLines[][4] = {
        {"keyArrows", "ARROWS", "doArrows", "RUN, JUMP, CROUCH"},
        {"keyKeypad", "KEYPAD 7, 9", "doKeypad", "JUMP LEFT, RIGHT"},
        {"keyShift", "SHIFT", "doShift", "GRAB, PICK UP, DRINK"},
        {"keyShiftArrow", "SHIFT+ARROW", "doShiftArrow", "CAREFUL STEP"},
        {"keyCtrl", "CTRL", "doCtrl", "SWORD: DRAW, STRIKE"},
        {"keyUpDown", "UP, DOWN", "doUpDown", "WITH THE SWORD: PARRY, PUT AWAY"},
        {"keySpace", "SPACE", "doSpace", "TIME LEFT"},
        {"keyEsc", "ESC", "doEsc", "THIS MENU"},
        {"keyAltEnter", "ALT+ENTER", "fullScreen", "FULL SCREEN"},
    };
    const int above = font.above();
    const int step = above + font.below() + 4;
    int baseline = pageBox(font, canvas, tr("keyboard", "KEYBOARD")) + step + 6;
    int keyWidth = 0;
    for (const auto& line : kLines)
        keyWidth = std::max(keyWidth, font.width(tr(line[0], line[1])));
    for (const auto& line : kLines) {
        text(font, canvas, tr(line[0], line[1]), 20, baseline, kGold);
        text(font, canvas, tr(line[2], line[3]), 20 + keyWidth + 12, baseline, kGrey);
        baseline += step;
    }
    baseline += 6;
    const std::string back = tr("back", "BACK");
    pointer(canvas, 20, baseline - above / 2, kRed);
    text(font, canvas, back, 30, baseline, kWhite);
    hits_.push_back({0, 14, baseline - above - 3, 42 + font.width(back), baseline + 4});
}

void GameMenu::drawPad(const TextFont& font, Canvas& canvas) const
{
    using platform::PadButton;
    const int above = font.above();
    pageBox(font, canvas, tr("pad", "PAD"));

    // The picture, in the middle: drawn with its lines in the overlay, finer
    // than the game's pixels (made again when the line chosen changes)
    const int pictureWidth = platform::padPictureWidth() / kPadPictureScale;   // in the game's pixels
    const int pictureHeight = platform::padPictureHeight() / kPadPictureScale;
    const int pictureLeft = (Canvas::kWidth - pictureWidth) / 2;
    const int pictureTop = 30;
    const bool newOverlay = overlayCursor_ != cursor_ || overlay_.pixels.empty();
    if (newOverlay) {
        overlay_.width = Canvas::kWidth * kPadPictureScale;
        overlay_.height = Canvas::kHeight * kPadPictureScale;
        overlay_.pixels.assign(size_t(overlay_.width) * size_t(overlay_.height), 0);
        platform::drawPadPicture(overlay_, pictureLeft * kPadPictureScale, pictureTop * kPadPictureScale,
                                 platform::padPictureColours());
        overlayCursor_ = cursor_;
        ++overlayVersion_;
    }

    // A label on a side with a line to its button (or buttons)
    const bool blink = (waitTicks_ / 15) % 2 == 0;
    auto drawLabel = [&](int line, int index, int count, bool onRight, const std::vector<int>& points,
                         const std::string& name, const std::string& what) {
        const int middle = pictureTop + 2 + index * (pictureHeight + 2) / std::max(1, count - 1);
        const int baseline = middle + above / 2;
        const bool selected = line >= 0 && line == cursor_;
        const uint32_t lineColour = selected ? 0xFFFFFFFFu : 0xFF7A7A84u;
        const int end = onRight ? pictureLeft + pictureWidth + 4 : pictureLeft - 5;
        if (newOverlay) {
            constexpr float kScale = float(kPadPictureScale);
            for (int point : points) {
                float px = 0, py = 0;
                platform::padPicturePoint(point, px, py);
                px += float(pictureLeft) * kScale;
                py += float(pictureTop) * kScale;
                const float ex = (float(end) + 0.5f) * kScale;
                const float ey = (float(middle) + 0.5f) * kScale;
                platform::drawOverlayLine(overlay_, px, py, ex, ey, selected ? 2.4f : 1.8f, lineColour);
                platform::drawOverlayLine(overlay_, px, py, px, py, 7.0f, lineColour);   // a dot on the button
            }
        }
        // The button's name and what it does; only that if there is no room.
        // The chosen one with the pointer before it
        constexpr int kRoom = 76;
        std::string first = name.empty() ? std::string() : name + " ";
        if (font.width(first + what) > kRoom)
            first.clear();
        const int width = font.width(first + what);
        const int x = onRight ? end + 10 : end - 4 - width;
        if (selected)
            pointer(canvas, x - 7, middle, kRed);
        text(font, canvas, first, x, baseline, kGold);
        text(font, canvas, what, x + font.width(first), baseline, selected ? kWhite : kGrey);
        if (line >= 0)
            hits_.push_back({line, x - 2, middle - above / 2 - 3, x + width + 2, middle + above / 2 + 4});
    };
    static const char* const kNames[] = {"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "BACK", "START"};
    auto buttonLine = [&](int line, int index, int count, bool onRight) {
        const int button = padButtonOf(line);
        std::string what = padActionName(settings_.padActions[size_t(button)]);
        if (button == waitingButton_)
            what = blink ? "???  " + std::to_string((waitTicks_ + 59) / 60) : std::string();
        drawLabel(line, index, count, onRight, {button}, kNames[button], what);
    };
    // Left: LT, LB, Back and the moves (the left stick and the directional pad)
    for (int line = 0; line < 3; ++line)
        buttonLine(line, line, 4, false);
    drawLabel(-1, 3, 4, false, {int(PadButton::LeftStick), platform::kPadPictureDpad}, std::string(), tr("move", "MOVE"));
    // Right: RT, RB, Y, X, B, A, Start
    for (int line = 3; line < kPadLines; ++line)
        buttonLine(line, line - 3, 7, true);

    // Under it: restore, back; and what to do while a button waits
    int baseline = pictureTop + pictureHeight + 22 + above;
    for (int line = kPadLines; line < kPadLines + 2; ++line) {
        const std::string shown = line == kPadLines ? tr("restorePad", "RESTORE BUTTONS") : tr("back", "BACK");
        const bool selected = line == cursor_;
        const int x = (Canvas::kWidth - font.width(shown)) / 2;
        if (selected)
            pointer(canvas, x - 10, baseline - above / 2, kRed);
        text(font, canvas, shown, x, baseline, selected ? kWhite : kGrey);
        hits_.push_back({line, x - 12, baseline - above - 3, x + font.width(shown) + 4, baseline + 4});
        baseline += lineHeight(font);
    }
    if (waitingButton_ >= 0) {
        const std::string hint = tr("pressNewButton", "PRESS THE NEW BUTTON");
        text(font, canvas, hint, (Canvas::kWidth - font.width(hint)) / 2, baseline + 2, kYellow);
    }
}

} // namespace pop2dos
