#include "platform/gamepad.h"

#include <SDL3/SDL.h>

namespace platform {

namespace {
SDL_Gamepad* pad = nullptr;
SDL_JoystickID padId = 0;

// The left stick counts as the directional pad when pushed past half way
// (a diagonal pushes two directions, like Home and Page Up on the keyboard)
constexpr float kHalfWay = 0.5f;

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
    openFirstPad();
    return true;
}

bool gamepadEvent(const SDL_Event& event, int& key)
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
        switch (event.gbutton.button) {
        case SDL_GAMEPAD_BUTTON_SOUTH: key = int(SDLK_LSHIFT); return true;  // A: Shift
        case SDL_GAMEPAD_BUTTON_EAST: key = int(SDLK_RETURN); return true;   // B: Enter
        case SDL_GAMEPAD_BUTTON_START: key = int(SDLK_ESCAPE); return true;  // Esc: pause
        case SDL_GAMEPAD_BUTTON_BACK: key = int(SDLK_SPACE); return true;    // Space: the time
        default: return false;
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
    keys.shift = button(SDL_GAMEPAD_BUTTON_SOUTH);
    return keys;
}

void closeGamepads()
{
    if (pad)
        SDL_CloseGamepad(pad);
    pad = nullptr;
    padId = 0;
}

} // namespace platform
