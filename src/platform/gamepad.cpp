#include "platform/gamepad.h"

#include "platform/touchControls.h"

#include <SDL3/SDL.h>

namespace platform {

namespace {
SDL_Gamepad* pad = nullptr;
SDL_JoystickID padId = 0;

// The left stick counts as the directional pad when pushed past half way
// (a diagonal pushes two directions, like Home and Page Up on the keyboard)
constexpr float kHalfWay = 0.5f;

std::array<int, kPadButtons> padKeyOf = {
    int(SDLK_LSHIFT), int(SDLK_RETURN), 0, 0, 0, 0, 0, 0, int(SDLK_SPACE), int(SDLK_ESCAPE), int(SDLK_F1), 0};
bool triggerDown[2] = {false, false};   // LT and RT, past half way
std::array<int, kPadConsoleButtons> consoleButtonOf = defaultPadConsoleButtons();

constexpr SDL_GamepadButton kSdlButton[kPadButtons] = {
    SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
    SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_INVALID,
    SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_START,
    SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK};

// The first pad connected; a real one before a virtual one of SDL
void openFirstPad()
{
    int count = 0;
    SDL_JoystickID* pads = SDL_GetGamepads(&count);
    SDL_JoystickID chosen = 0;
    for (int k = 0; pads && k < count && !chosen; ++k) {
        if (!SDL_IsJoystickVirtual(pads[k]))
            chosen = pads[k];
    }
    if (!chosen && pads && count > 0)
        chosen = pads[0];
    SDL_free(pads);
    if (!chosen || (pad && chosen == padId))
        return;
    if (pad)
        SDL_CloseGamepad(pad);
    pad = SDL_OpenGamepad(chosen);
    padId = pad ? chosen : 0;
}

float axis(SDL_GamepadAxis which)
{
    return pad ? float(SDL_GetGamepadAxis(pad, which)) / 32767.0f : 0.0f;
}

bool button(SDL_GamepadButton which)
{
    return pad && SDL_GetGamepadButton(pad, which);
}
} // namespace

bool openGamepads()
{
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        return false;
    openTouchControls();   // (only on touch screens)
    openFirstPad();
    return true;
}

void setPadKeys(const std::array<int, kPadButtons>& keys)
{
    padKeyOf = keys;
}

bool gamepadEvent(const SDL_Event& event, int& key, int& button)
{
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        openFirstPad();
        return false;
    case SDL_EVENT_GAMEPAD_REMOVED:
        if (pad && event.gdevice.which == padId) {
            SDL_CloseGamepad(pad);
            pad = nullptr;
            padId = 0;
            openFirstPad();
        }
        return false;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (!pad || event.gbutton.which != padId)
            return false;
        for (int b = 0; b < kPadButtons; ++b) {
            if (kSdlButton[b] != SDL_GAMEPAD_BUTTON_INVALID && event.gbutton.button == kSdlButton[b]) {
                button = b;
                key = padKeyOf[size_t(b)];
                return true;
            }
        }
        return false;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        // The triggers: pressed when pushed past half way
        if (!pad || event.gaxis.which != padId)
            return false;
        const int t = event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER    ? 0
                      : event.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER ? 1
                                                                           : -1;
        if (t < 0)
            return false;
        const bool down = float(event.gaxis.value) / 32767.0f > kHalfWay;
        const bool pressed = down && !triggerDown[t];
        triggerDown[t] = down;
        if (!pressed)
            return false;
        button = int(t == 0 ? PadButton::LT : PadButton::RT);
        key = padKeyOf[size_t(button)];
        return true;
    }
    default:
        return false;
    }
}

PadKeys padKeys()
{
    PadKeys keys;
    if (!pad)
        return keys;
    const float x = axis(SDL_GAMEPAD_AXIS_LEFTX);
    const float y = axis(SDL_GAMEPAD_AXIS_LEFTY);
    keys.up = button(SDL_GAMEPAD_BUTTON_DPAD_UP) || y < -kHalfWay;
    keys.down = button(SDL_GAMEPAD_BUTTON_DPAD_DOWN) || y > kHalfWay;
    keys.left = button(SDL_GAMEPAD_BUTTON_DPAD_LEFT) || x < -kHalfWay;
    keys.right = button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || x > kHalfWay;
    // The buttons that stand for Up, Down, Shift and Ctrl
    for (int b = 0; b < kPadButtons; ++b) {
        const int key = padKeyOf[size_t(b)];
        if (key != int(SDLK_UP) && key != int(SDLK_DOWN) && key != int(SDLK_LSHIFT) && key != int(SDLK_LCTRL))
            continue;
        const bool held = b == int(PadButton::LT)   ? axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > kHalfWay
                          : b == int(PadButton::RT) ? axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > kHalfWay
                                                    : button(kSdlButton[b]);
        if (!held)
            continue;
        keys.up = keys.up || key == int(SDLK_UP);
        keys.down = keys.down || key == int(SDLK_DOWN);
        keys.shift = keys.shift || key == int(SDLK_LSHIFT);
        keys.ctrl = keys.ctrl || key == int(SDLK_LCTRL);
    }
    return keys;
}

std::array<int, kPadConsoleButtons> defaultPadConsoleButtons()
{
    using C = ConsoleButton;
    return {int(C::A), int(C::B), int(C::X), int(C::Y), int(C::L), int(C::R),
            int(C::L), int(C::R), int(C::Select), int(C::Start)};
}

void setPadConsoleButtons(const std::array<int, kPadConsoleButtons>& buttons)
{
    consoleButtonOf = buttons;
}

int padButtonByLetter(int which)
{
    if (!pad || which < int(PadButton::A) || which > int(PadButton::Y))
        return which;
    // The letter printed on it, so that A is A on any pad (on Xbox pads A
    // is below, on Nintendo's on the right); PlayStation pads have none:
    // as Xbox's (cross A, circle B, square X, triangle Y)
    switch (SDL_GetGamepadButtonLabel(pad, kSdlButton[which])) {
    case SDL_GAMEPAD_BUTTON_LABEL_A:
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return int(PadButton::A);
    case SDL_GAMEPAD_BUTTON_LABEL_B:
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return int(PadButton::B);
    case SDL_GAMEPAD_BUTTON_LABEL_X:
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return int(PadButton::X);
    case SDL_GAMEPAD_BUTTON_LABEL_Y:
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return int(PadButton::Y);
    default: return which;   // no label known: by place, as Xbox's
    }
}

ConsoleButtons padConsoleButtons(bool asAtFirst)
{
    static const std::array<int, kPadConsoleButtons> kFirst = defaultPadConsoleButtons();
    const std::array<int, kPadConsoleButtons>& given = asAtFirst ? kFirst : consoleButtonOf;
    ConsoleButtons held;
    if (!pad)
        return held;
    const PadKeys keys = padKeys();
    held[ConsoleButton::Up] = keys.up;
    held[ConsoleButton::Down] = keys.down;
    held[ConsoleButton::Left] = keys.left;
    held[ConsoleButton::Right] = keys.right;
    for (int b = 0; b < kPadConsoleButtons; ++b) {
        const bool down = b == int(PadButton::LT)   ? axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > kHalfWay
                          : b == int(PadButton::RT) ? axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > kHalfWay
                                                    : button(kSdlButton[b]);
        const int to = given[size_t(padButtonByLetter(b))];
        if (down && to >= 0 && to < kConsoleButtons)
            held.held[size_t(to)] = true;
    }
    return held;
}

void closeGamepads()
{
    if (pad)
        SDL_CloseGamepad(pad);
    pad = nullptr;
    padId = 0;
    closeTouchControls();
}

} // namespace platform
