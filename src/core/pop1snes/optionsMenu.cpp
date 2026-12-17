#include "core/pop1snes/optionsMenu.h"

#include <algorithm>
#include <string>
#include <vector>

#include "platform/padPicture.h"
#include "util/snesPpu.h"
#include "util/pictureFilter.h"

namespace pop1snes {

namespace {
constexpr int kFpsChoices[4] = {0, 30, 60, 120};
// The window: 25 tiles wide, in the middle; the values from this column
constexpr int kWidth = 0x19, kValueColumn = 12;
constexpr int kWaitFrames = 3 * 60;     // for a new key or pad's button

// The pad's page: its window (in tiles), the screen's width and almost its
// height, from the second row (the third in a level, whose first two rows
// of pixels are hidden); the picture over it, 4 of the overlay's pixels in each of the
// screen's, 3 rows under the window's top
constexpr int kPadX = 0, kPadWidth = 32, kPadHeight = 24;
constexpr int kScale = 4, kPictureBelow = 24;
// Its lines: the pad's buttons, on the left LT, LB and Back (and the moves,
// not chosen), on the right RT, RB, Y, X, B, A and Start (as the DOS
// version's); then RESTORE and BACK
constexpr int kPadLines = 10;
using platform::PadButton;
constexpr PadButton kPadOrder[kPadLines] = {PadButton::LT, PadButton::LB, PadButton::Back, PadButton::RT,
                                            PadButton::RB, PadButton::Y,  PadButton::X,    PadButton::B,
                                            PadButton::A,  PadButton::Start};
constexpr int kLeftLines = 3;
// The sides' first row; the right's every other row, the left's every fourth
constexpr int kFirstRow = 2;
constexpr int kRestoreRow = 17, kHintRow = 20;
// The menus' letters for the arrows (in the ROM's font)
constexpr char kUpArrow = 0x14, kDownArrow = 0x15, kLeftArrow = 0x16, kRightArrow = 0x17;

// The pad's colours as the menus' windows: its gold outline white, its
// inside a navy lighter than the windows', what is around it see-through.
// Each of its colours is taken as a mix of the outline and the inside over
// black, and made again of the new ones
std::array<uint32_t, 16> padColours()
{
    constexpr float kGold[3] = {187, 155, 108}, kInside[3] = {24, 31, 41};
    constexpr float kOutline[3] = {232, 240, 255}, kFill[3] = {24, 40, 128};
    std::array<uint32_t, 16> colours = platform::padPictureColours();
    for (uint32_t& colour : colours) {
        const float c[3] = {float(colour >> 16 & 0xff), float(colour >> 8 & 0xff), float(colour & 0xff)};
        // The least squares: c = a gold + f inside
        float gg = 0, gi = 0, ii = 0, cg = 0, ci = 0;
        for (int k = 0; k < 3; ++k) {
            gg += kGold[k] * kGold[k];
            gi += kGold[k] * kInside[k];
            ii += kInside[k] * kInside[k];
            cg += c[k] * kGold[k];
            ci += c[k] * kInside[k];
        }
        const float det = gg * ii - gi * gi;
        const float a = std::max(0.0f, (cg * ii - ci * gi) / det);
        const float f = std::max(0.0f, (ci * gg - cg * gi) / det);
        const float alpha = std::min(1.0f, a + f);
        if (alpha < 0.02f) {
            colour = 0;
            continue;
        }
        uint32_t made = uint32_t(alpha * 255 + 0.5f) << 24;
        for (int k = 0; k < 3; ++k) {
            const float v = (a * kOutline[k] + f * kFill[k]) / (a + f);
            made |= uint32_t(std::min(255.0f, v) + 0.5f) << (16 - 8 * k);
        }
        colour = made;
    }
    return colours;
}

int next(int value, int count, int step)
{
    return (value + step + count) % count;
}

struct OptionsMenuScreen : Menus::Screen {
    using Screen::Screen;

    enum class Page { Main, Video, Sound, Controls, Keyboard, Pad };
    enum class Item { VideoPage, SoundPage, ControlsPage, KeyboardPage, PadPage, Screen, Crt, Filter, Fps,
                      Music, Effects, Key, PadKey, Restore, Back };

    Page page = Page::Main;
    int line = 0;
    int saved = 0;   // the menu's own cursor, given back
    int waitLeft = 0;    // frames left for the new key or button

    void open() override
    {
        m.oursOpen = true;
        saved = m.cursor;
        m.soundOpen();
        show();
    }

    const std::vector<Item>& items() const
    {
        static const std::vector<Item> main = {Item::VideoPage, Item::SoundPage, Item::ControlsPage};
        static const std::vector<Item> video = {Item::Screen, Item::Crt, Item::Filter, Item::Fps, Item::Back};
        static const std::vector<Item> sound = {Item::Music, Item::Effects, Item::Back};
        static const std::vector<Item> controls = {Item::KeyboardPage, Item::PadPage, Item::Back};
        static const std::vector<Item> keyboard = [] {
            std::vector<Item> list(platform::kConsoleButtons, Item::Key);
            list.push_back(Item::Restore);
            list.push_back(Item::Back);
            return list;
        }();
        static const std::vector<Item> pad = [] {
            std::vector<Item> list(kPadLines, Item::PadKey);
            list.push_back(Item::Restore);
            list.push_back(Item::Back);
            return list;
        }();
        switch (page) {
        case Page::Video: return video;
        case Page::Sound: return sound;
        case Page::Controls: return controls;
        case Page::Keyboard: return keyboard;
        case Page::Pad: return pad;
        default: return main;
        }
    }

    // The words: English, or Spanish with the Spanish translation (the
    // ROM's letters have no accents)
    const char* word(const char* english, const char* spanish) const { return m.spanish ? spanish : english; }

    // A console's button: its name (in the keyboard's page), or short (in
    // the pad's: the directions as arrows); -1 none
    std::string buttonName(int button, bool shortName) const
    {
        using C = platform::ConsoleButton;
        switch (C(button)) {
        case C::Up: return shortName ? std::string(1, kUpArrow) : word("UP", "ARRIBA");
        case C::Down: return shortName ? std::string(1, kDownArrow) : word("DOWN", "ABAJO");
        case C::Left: return shortName ? std::string(1, kLeftArrow) : word("LEFT", "IZQUIERDA");
        case C::Right: return shortName ? std::string(1, kRightArrow) : word("RIGHT", "DERECHA");
        case C::A: return "A";
        case C::B: return "B";
        case C::X: return "X";
        case C::Y: return "Y";
        case C::L: return "L";
        case C::R: return "R";
        case C::Select: return "SELECT";
        case C::Start: return "START";
        }
        return "-";
    }

    // While a key or button is waited for, on its line: "???" and the
    // seconds left, blinking
    std::string waiting() const { return (waitLeft / 15) % 2 == 0 ? "??? " + std::to_string((waitLeft + 59) / 60) : ""; }

    const char* label(Item item) const
    {
        switch (item) {
        case Item::VideoPage: return word("VIDEO", "VIDEO");
        case Item::SoundPage: return word("SOUND", "SONIDO");
        case Item::ControlsPage: return word("CONTROLS", "CONTROLES");
        case Item::KeyboardPage: return word("KEYBOARD", "TECLADO");
        case Item::PadPage: return word("PAD", "MANDO");
        case Item::Restore: return word("RESTORE", "RESTAURAR");
        case Item::Screen: return word("SCREEN", "PANTALLA");
        case Item::Crt: return word("CRT FILTER", "FILTRO CRT");
        case Item::Filter: return word("FILTER", "FILTRO");
        case Item::Fps: return "FPS";
        case Item::Music: return word("MUSIC", "MUSICA");
        case Item::Effects: return word("EFFECTS", "EFECTOS");
        case Item::Back: return word("BACK", "ATRAS");
        default: return "";
        }
    }

    std::string value(Item item) const
    {
        const MenuSettings& s = m.ours;
        switch (item) {
        case Item::Screen: return s.fullscreen ? word("FULL SCREEN", "COMPLETA") : word("WINDOW", "VENTANA");
        case Item::Crt: return s.crtFilter ? word("ON", "SI") : word("OFF", "NO");
        case Item::Filter: {
            static const char* const kEnglish[util::kPictureFilters] = {"OFF", "SOFT", "SCALE4X", "XBRZ"};
            static const char* const kSpanish[util::kPictureFilters] = {"NO", "SUAVE", "SCALE4X", "XBRZ"};
            return word(kEnglish[s.pictureFilter], kSpanish[s.pictureFilter]);
        }
        case Item::Fps: return s.fps == 0 ? "ORIGINAL" : std::to_string(s.fps);
        case Item::Music: return std::to_string(s.music) + "%";
        case Item::Effects: return std::to_string(s.effects) + "%";
        case Item::Key: {
            if (m.waitingControl && line == keyLine)
                return waiting();
            std::string name = platform::keyName(s.keys[size_t(keyLine)]);
            name.resize(std::min(name.size(), size_t(kWidth - 3 - kValueColumn)));
            return name;
        }
        default: return std::string();
        }
    }

    // A page: its window (the map under it kept), its lines, the cursor
    void show()
    {
        if (page == Page::Pad) {
            m.openWindow(kPadX, padY(), kPadWidth, kPadHeight, true);
            drawPad();
            return;
        }
        m.overlayShown = false;
        const int height = int(items().size()) + 3;
        m.openWindow((32 - kWidth) / 2, (28 - height) / 2, kWidth, height, true);
        draw();
    }

    // The page's name on the first row, in the middle (as the menu's MENU)
    std::string title() const
    {
        switch (page) {
        case Page::Video: return "VIDEO";
        case Page::Sound: return word("SOUND", "SONIDO");
        case Page::Controls: return word("CONTROLS", "CONTROLES");
        case Page::Keyboard: return word("KEYBOARD", "TECLADO");
        case Page::Pad: return word("PAD", "MANDO");
        default: return word("OPTION", "OPCIONES");
        }
    }

    // Text at a column and row of the window
    void text(int column, int row, const std::string& letters)
    {
        std::vector<uint8_t> bytes = {1, uint8_t(column), uint8_t(row)};
        bytes.insert(bytes.end(), letters.begin(), letters.end());
        bytes.push_back(0);
        m.print(bytes);
    }

    void drawTitle(int width)
    {
        const std::string name = title();
        text((width - 2 - int(name.size())) / 2, 0, name);
    }

    int keyLine = 0;   // the line whose value is being made (value())

    void draw()
    {
        drawTitle(kWidth);
        const std::vector<Item>& list = items();
        for (size_t k = 0; k < list.size(); ++k) {
            std::vector<uint8_t> text = {1, 1, uint8_t(k + 1)};
            std::string line = label(list[k]);
            keyLine = int(k);
            if (list[k] == Item::Key)
                line = buttonName(int(k), false);
            const std::string v = value(list[k]);
            if (!v.empty()) {
                line.resize(size_t(kValueColumn - 1), ' ');
                line += v;
            }
            line.resize(size_t(kWidth - 3), ' ');   // the old value's letters cleared
            text.insert(text.end(), line.begin(), line.end());
            text.push_back(0);
            m.print(text);
        }
        cursor(0x7f);
        m.sendMap();
    }

    void cursor(int letter)
    {
        if (page == Page::Pad) {
            if (letter != 0x20)   // (the whole page drawn again, the cursor moved)
                drawPad();
            return;
        }
        m.mark(0, line + 1, letter);
    }

    // --- The pad's page ---------------------------------------------------------

    // Where a line's label is: its row, its first column, and the cursor's
    // column (left of it); on the left side the label ends at column 6, on
    // the right it starts at column 24
    struct Place {
        int row, column, cursor;
        bool right;
    };
    Place place(int at, const std::string& label) const
    {
        if (at < kLeftLines || at == -1) {
            const int index = at < 0 ? kLeftLines : at;
            const int column = 7 - int(label.size());
            return {kFirstRow + index * 4, column, column - 1, false};
        }
        if (at < kPadLines)
            return {kFirstRow + (at - kLeftLines) * 2, 24, 23, true};
        const int column = (kPadWidth - 2 - int(label.size())) / 2;
        return {kRestoreRow + at - kPadLines, column, column - 1, false};
    }

    // (in a level: the screen's preset 0, level.cpp's kPlayPreset)
    int padY() { return m.at(0x7e020a) == 0 ? 2 : 1; }

    std::string padLabel(int at) const
    {
        if (at < 0)
            return word("MOVE", "MOVER");
        if (at >= kPadLines)
            return label(at == kPadLines ? Item::Restore : Item::Back);
        if (m.waitingControl && at == line)
            return waiting();
        return buttonName(m.ours.pad[size_t(kPadOrder[at])], true);
    }

    void drawPad()
    {
        // The letters: every row cleared, then the title, the labels, the
        // cursor and what to do while a button is waited for
        for (int row = 0; row < kPadHeight - 2; ++row)
            text(0, row, std::string(size_t(kPadWidth - 2), ' '));
        drawTitle(kPadWidth);
        for (int at = -1; at < kPadLines + 2; ++at) {
            const std::string label = padLabel(at);
            const Place p = place(at, label.empty() ? std::string("???") : label);
            text(p.column, p.row, label);
            if (at == line)
                m.mark(p.cursor, p.row, 0x7f);
        }
        if (m.waitingControl) {
            const std::string hint = word("PRESS THE NEW BUTTON", "PULSA EL BOTON NUEVO");
            text((kPadWidth - 2 - int(hint.size())) / 2, kHintRow, hint);
        }
        m.sendMap();
        drawPadOverlay();
    }

    // The picture and the lines from each label to its buttons, finer than
    // the screen's pixels (made again when the cursor moves)
    void drawPadOverlay()
    {
        platform::RgbFrame& o = m.overlay;
        o.width = util::SnesPpu::kWidth * kScale;
        o.height = util::SnesPpu::kHeight * kScale;
        o.pixels.assign(size_t(o.width) * size_t(o.height), 0);
        const int left = (o.width - platform::padPictureWidth()) / 2;
        const int top = (padY() * 8 + kPictureBelow) * kScale;
        platform::drawPadPicture(o, left, top, padColours());
        const int textLeft = (kPadX + 1) * 8, textTop = (padY() + 1) * 8;
        for (int at = -1; at < kPadLines; ++at) {
            const Place p = place(at, padLabel(at).empty() ? std::string("???") : padLabel(at));
            const bool selected = at == line;
            const uint32_t colour = selected ? 0xFFFFFFFFu : 0xFF8890C0u;
            const float endX = float(p.right ? textLeft + p.cursor * 8 - 2 : textLeft + (p.column + int(padLabel(at).size())) * 8 + 2);
            const float endY = float(textTop + p.row * 8) + 4.0f;
            std::vector<int> buttons = {at < 0 ? int(PadButton::LeftStick) : int(kPadOrder[at])};
            if (at < 0)
                buttons.push_back(platform::kPadPictureDpad);
            for (int button : buttons) {
                float x = 0, y = 0;
                platform::padPicturePoint(button, x, y);
                x += float(left);
                y += float(top);
                platform::drawOverlayLine(o, x, y, endX * kScale, endY * kScale, selected ? 3.0f : 2.2f, colour);
                platform::drawOverlayLine(o, x, y, x, y, 8.0f, colour);   // a dot on the button
            }
        }
        // 00:8acc: the screen upside down: the window too (its rows from
        // below), so the picture as well
        if (m.at(0x7e04db) != 0) {
            const int mirror = 208 * kScale;   // tile row t shown at 25 - t
            for (int y = 0; y < mirror / 2; ++y)
                std::swap_ranges(o.pixels.begin() + y * o.width, o.pixels.begin() + (y + 1) * o.width,
                                 o.pixels.begin() + (mirror - 1 - y) * o.width);
        }
        m.overlayShown = true;
        ++m.overlayVersion;
    }

    // Each frame: the time left for a new key or button, blinking
    void frame() override
    {
        if (!m.waitingControl)
            return;
        const std::string before = waiting();
        if (--waitLeft <= 0) {
            m.waitingControl = 0;   // none came: as it was
            redraw();
            return;
        }
        if (waiting() != before)
            redraw();
    }

    void redraw()
    {
        if (page == Page::Pad)
            drawPad();
        else
            draw();
    }

    // Ours: a click on a line chooses it (as A on it); on the pad's page,
    // on a label
    void click(int column, int row) override
    {
        int at = -1;
        if (page == Page::Pad) {
            const int r = row - (padY() + 1), c = column - (kPadX + 1);
            for (int k = 0; k < kPadLines + 2 && at < 0; ++k) {
                const std::string text = padLabel(k);
                const Place p = place(k, text.empty() ? std::string("???") : text);
                if (r == p.row && c >= p.cursor && c < p.column + std::max<int>(3, int(text.size())))
                    at = k;
            }
        } else {
            const int height = int(items().size()) + 3;
            const int top = (28 - height) / 2 + 1, left = (32 - kWidth) / 2;
            const int k = row - top - 1;
            if (column > left && column < left + kWidth - 1 && k >= 0 && k < int(items().size()))
                at = k;
        }
        if (at < 0)
            return;
        cursor(0x20);
        line = at;
        cursor(0x7f);
        key(9);
    }

    // The key or button waited for: it takes the line's place (the line's
    // goes to the one that had it, so that none is lost); -1, none
    void control(bool pad, int code) override
    {
        MenuSettings& s = m.ours;
        if (code >= 0 && page == Page::Keyboard && !pad) {
            for (int& key : s.keys)
                if (key == code)
                    key = s.keys[size_t(line)];
            s.keys[size_t(line)] = code;
        } else if (code >= 0 && page == Page::Pad && pad && code < platform::kPadConsoleButtons) {
            std::swap(s.pad[size_t(kPadOrder[line])], s.pad[size_t(code)]);
        } else if (code >= 0) {
            return;   // not what is waited for
        }
        m.waitingControl = 0;
        if (code >= 0) {
            m.oursChanged = true;
            m.soundMove();
        }
        m.waitRelease();
        redraw();
    }

    bool change(Item item, int step)
    {
        MenuSettings& s = m.ours;
        switch (item) {
        case Item::Screen: s.fullscreen = !s.fullscreen; return true;
        case Item::Crt: s.crtFilter = !s.crtFilter; return true;
        case Item::Filter: s.pictureFilter = next(s.pictureFilter, util::kPictureFilters, step); return true;
        case Item::Fps: {
            int at = 0;
            while (at < 3 && kFpsChoices[at] != s.fps)
                ++at;
            s.fps = kFpsChoices[next(at, 4, step)];
            return true;
        }
        case Item::PadKey: {
            // The console's buttons in turn, and none
            int& given = s.pad[size_t(kPadOrder[line])];
            given = next(given + 1, platform::kConsoleButtons + 1, step) - 1;
            return true;
        }
        case Item::Restore:
            if (page == Page::Keyboard)
                s.keys = platform::defaultConsoleKeys();
            else
                s.pad = platform::defaultPadConsoleButtons();
            return true;
        case Item::Music:
        case Item::Effects: {
            int& volume = item == Item::Music ? s.music : s.effects;
            const int changed = volume + step * 10 > 100 ? 100 : volume + step * 10 < 0 ? 0 : volume + step * 10;
            if (changed == volume)
                return false;
            volume = changed;
            return true;
        }
        default: return false;
        }
    }

    void turnTo(Page to, int at)
    {
        m.closeWindow();
        page = to;
        line = at;
        show();
    }

    // keyOf's codes: 1 right, 2 left, 3 down, 4 up, 5 Start, 6 Select, 8 B, 9 A
    void key(int code) override
    {
        const std::vector<Item>& list = items();
        const Item item = list[size_t(line)];
        // Back: to the page it came from, on its line; from the first page,
        // to the menu
        if (code == 8 || code == 5 || code == 6 || (code == 9 && item == Item::Back)) {
            if (page == Page::Main)
                return leave();
            m.soundClose();
            if (page == Page::Keyboard || page == Page::Pad)
                return turnTo(Page::Controls, page == Page::Keyboard ? 0 : 1);
            return turnTo(Page::Main, page == Page::Video ? 0 : page == Page::Sound ? 1 : 2);
        }
        if (code == 9 && (item == Item::VideoPage || item == Item::SoundPage || item == Item::ControlsPage ||
                          item == Item::KeyboardPage || item == Item::PadPage)) {
            m.soundOpen();
            const Page to = item == Item::VideoPage      ? Page::Video
                            : item == Item::SoundPage    ? Page::Sound
                            : item == Item::ControlsPage ? Page::Controls
                            : item == Item::KeyboardPage ? Page::Keyboard
                                                         : Page::Pad;
            return turnTo(to, 0);
        }
        if (code == 9 && (item == Item::Key || item == Item::PadKey)) {
            // A new key or button: the next pressed, within 3 seconds
            m.waitingControl = item == Item::Key ? 1 : 2;
            waitLeft = kWaitFrames;
            m.soundOpen();
            return redraw();
        }
        if (code == 3 || code == 4) {
            cursor(0x20);
            line = next(line, int(list.size()), code == 3 ? 1 : -1);
            m.soundMove();
            cursor(0x7f);
            m.sendMap();
            return;
        }
        const int step = code == 1 || code == 9 ? 1 : code == 2 ? -1 : 0;
        if (item == Item::Restore && code != 9)
            return;
        if (step && change(item, step)) {
            m.oursChanged = true;
            m.soundMove();
            redraw();
        }
    }

    // As the ROM's options leave (02:de70)
    void leave()
    {
        m.oursOpen = false;
        m.overlayShown = false;
        m.soundClose();
        m.closeWindow();
        m.waitRelease();
        m.cursor = saved;
        m.finish();
    }
};
} // namespace

std::unique_ptr<Menus::Screen> makeOptionsMenu(Menus& menus)
{
    return std::make_unique<OptionsMenuScreen>(menus);
}

} // namespace pop1snes
