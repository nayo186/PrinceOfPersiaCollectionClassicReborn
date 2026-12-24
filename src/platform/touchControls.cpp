#include "platform/touchControls.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace platform {

#if defined(__ANDROID__)

namespace {

// The controls, laid out for the window's size each time
enum class Id { Pad, A, B, X, Y, LB, RB, Back, Start };
struct Control {
    Id id;
    bool round;           // a round button (else a pill)
    float x, y;           // its centre
    float width, height;  // a round one: its diameter; the pad: its cross
    const char* label;
};

SDL_JoystickID s_id = 0;
SDL_Joystick* s_joystick = nullptr;
float s_width = 0, s_height = 0;   // the window's size the layout is for

// Each finger and what it holds: a button, or the pad's arms (1 up, 2 down,
// 4 left, 8 right)
struct Finger {
    SDL_FingerID id;
    Id control;
    int arms;
    Uint64 since;     // when it touched (ms)
    Uint64 until;     // lifted: held until then, so a quick tap is seen (0: still down)
};
std::vector<Finger> s_fingers;

// A tap lasts at least this long for the games, which read the pad each frame
constexpr Uint64 kShortestPress = 80;

std::vector<Control> layout(float w, float h)
{
    const float u = h / 8;
    const float padX = 1.9f * u, padY = h - 2.1f * u;
    const float abX = w - 2.0f * u, abY = h - 2.1f * u;
    const float d = 1.0f * u, r = 0.95f * u;
    const float pillW = 1.6f * u, pillH = 0.6f * u;
    return {
        {Id::Pad, false, padX, padY, 3.4f * u, 3.4f * u, ""},
        {Id::A, true, abX, abY + d, r, r, "A"},
        {Id::B, true, abX + d, abY, r, r, "B"},
        {Id::X, true, abX - d, abY, r, r, "X"},
        {Id::Y, true, abX, abY - d, r, r, "Y"},
        {Id::LB, false, 1.1f * u, 0.55f * u, pillW, pillH, "LB"},
        {Id::RB, false, w - 1.1f * u, 0.55f * u, pillW, pillH, "RB"},
        {Id::Back, false, w / 2 - 1.1f * u, 0.5f * u, pillW, pillH, "BACK"},
        {Id::Start, false, w / 2 + 1.1f * u, 0.5f * u, pillW, pillH, "START"},
    };
}

// Shown: the virtual pad is on and no real pad is connected
bool shown()
{
    if (!s_joystick)
        return false;
    int count = 0;
    SDL_JoystickID* pads = SDL_GetGamepads(&count);
    bool real = false;
    for (int k = 0; pads && k < count; ++k)
        real = real || !SDL_IsJoystickVirtual(pads[k]);
    SDL_free(pads);
    return !real;
}

bool inside(const Control& c, float x, float y)
{
    // A little bigger than drawn, for fingers
    return std::fabs(x - c.x) <= c.width * 0.6f && std::fabs(y - c.y) <= c.height * 0.6f;
}

// The pad's arms for a point on it (a diagonal holds two)
int armsAt(const Control& pad, float x, float y)
{
    const float dx = x - pad.x, dy = y - pad.y;
    const float dead = pad.width * 0.12f;
    int arms = 0;
    if (dy < -dead && std::fabs(dx) < -dy * 2.2f)
        arms |= 1;
    if (dy > dead && std::fabs(dx) < dy * 2.2f)
        arms |= 2;
    if (dx < -dead && std::fabs(dy) < -dx * 2.2f)
        arms |= 4;
    if (dx > dead && std::fabs(dy) < dx * 2.2f)
        arms |= 8;
    return arms;
}

SDL_GamepadButton buttonOf(Id id)
{
    switch (id) {
    case Id::A: return SDL_GAMEPAD_BUTTON_SOUTH;
    case Id::B: return SDL_GAMEPAD_BUTTON_EAST;
    case Id::X: return SDL_GAMEPAD_BUTTON_WEST;
    case Id::Y: return SDL_GAMEPAD_BUTTON_NORTH;
    case Id::LB: return SDL_GAMEPAD_BUTTON_LEFT_SHOULDER;
    case Id::RB: return SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
    case Id::Back: return SDL_GAMEPAD_BUTTON_BACK;
    case Id::Start: return SDL_GAMEPAD_BUTTON_START;
    default: return SDL_GAMEPAD_BUTTON_INVALID;
    }
}

// What the fingers hold, to the virtual pad
void update()
{
    if (!s_joystick)
        return;
    // The taps whose time is over are let go
    const Uint64 now = SDL_GetTicks();
    s_fingers.erase(std::remove_if(s_fingers.begin(), s_fingers.end(),
                                   [now](const Finger& f) { return f.until != 0 && f.until <= now; }),
                    s_fingers.end());
    bool held[SDL_GAMEPAD_BUTTON_COUNT] = {};
    int arms = 0;
    for (const Finger& f : s_fingers) {
        if (f.control == Id::Pad)
            arms |= f.arms;
        else if (buttonOf(f.control) != SDL_GAMEPAD_BUTTON_INVALID)
            held[buttonOf(f.control)] = true;
    }
    held[SDL_GAMEPAD_BUTTON_DPAD_UP] = (arms & 1) != 0;
    held[SDL_GAMEPAD_BUTTON_DPAD_DOWN] = (arms & 2) != 0;
    held[SDL_GAMEPAD_BUTTON_DPAD_LEFT] = (arms & 4) != 0;
    held[SDL_GAMEPAD_BUTTON_DPAD_RIGHT] = (arms & 8) != 0;
    for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; ++b)
        SDL_SetJoystickVirtualButton(s_joystick, b, held[b]);
}

// A filled circle (a fan of triangles)
void circle(SDL_Renderer* renderer, float x, float y, float radius, SDL_FColor colour)
{
    constexpr int kSides = 32;
    std::vector<SDL_Vertex> v;
    std::vector<int> index;
    v.push_back({{x, y}, colour, {0, 0}});
    for (int k = 0; k <= kSides; ++k) {
        const float a = float(k) * 6.2831853f / kSides;
        v.push_back({{x + radius * std::cos(a), y + radius * std::sin(a)}, colour, {0, 0}});
        if (k > 0) {
            index.push_back(0);
            index.push_back(k);
            index.push_back(k + 1);
        }
    }
    SDL_RenderGeometry(renderer, nullptr, v.data(), int(v.size()), index.data(), int(index.size()));
}

// A label in SDL's own small letters, made bigger, centred there
void label(SDL_Renderer* renderer, const char* text, float x, float y, float size)
{
    const float scale = std::max(1.0f, std::floor(size / 8));
    float oldX = 1, oldY = 1;
    SDL_GetRenderScale(renderer, &oldX, &oldY);
    SDL_SetRenderScale(renderer, scale, scale);
    const float w = float(SDL_strlen(text)) * 8 * scale;
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 200);
    SDL_RenderDebugText(renderer, (x - w / 2) / scale, (y - 4 * scale) / scale, text);
    SDL_SetRenderScale(renderer, oldX, oldY);
}

} // namespace

void openTouchControls()
{
    if (s_joystick)
        return;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.button_mask = (1u << SDL_GAMEPAD_BUTTON_COUNT) - 1;
    desc.naxes = 0;
    desc.name = "Touch controls";
    s_id = SDL_AttachVirtualJoystick(&desc);
    if (s_id)
        s_joystick = SDL_OpenJoystick(s_id);
}

void touchControlsEvent(const SDL_Event& event)
{
    if (!s_joystick || s_width <= 0)
        return;
    if (event.type != SDL_EVENT_FINGER_DOWN && event.type != SDL_EVENT_FINGER_MOTION &&
        event.type != SDL_EVENT_FINGER_UP && event.type != SDL_EVENT_FINGER_CANCELED)
        return;
    const float x = event.tfinger.x * s_width, y = event.tfinger.y * s_height;
    const SDL_FingerID id = event.tfinger.fingerID;
    auto held = std::find_if(s_fingers.begin(), s_fingers.end(), [id](const Finger& f) { return f.id == id && f.until == 0; });
    if (event.type == SDL_EVENT_FINGER_UP || event.type == SDL_EVENT_FINGER_CANCELED) {
        if (held != s_fingers.end()) {
            held->until = std::max(SDL_GetTicks(), held->since + kShortestPress);
        }
        update();
        return;
    }
    if (!shown())
        return;
    const std::vector<Control> controls = layout(s_width, s_height);
    if (event.type == SDL_EVENT_FINGER_DOWN) {
        for (const Control& c : controls)
            if (inside(c, x, y)) {
                s_fingers.push_back({id, c.id, c.id == Id::Pad ? armsAt(c, x, y) : 0, SDL_GetTicks(), 0});
                break;
            }
    } else if (held != s_fingers.end() && held->control == Id::Pad) {
        held->arms = armsAt(controls[0], x, y);
    }
    update();
}

bool touchControlsAt(float x, float y)
{
    if (!shown() || s_width <= 0)
        return false;
    for (const Control& c : layout(s_width, s_height))
        if (inside(c, x, y))
            return true;
    return false;
}

void drawTouchControls(SDL_Renderer* renderer)
{
    int w = 0, h = 0;
    if (!renderer || !SDL_GetRenderOutputSize(renderer, &w, &h))
        return;
    s_width = float(w);
    s_height = float(h);
    update();   // (the quick taps let go in time)
    if (!shown())
        return;
    bool held[SDL_GAMEPAD_BUTTON_COUNT] = {};
    int arms = 0;
    for (const Finger& f : s_fingers) {
        if (f.control == Id::Pad)
            arms |= f.arms;
        else if (buttonOf(f.control) != SDL_GAMEPAD_BUTTON_INVALID)
            held[buttonOf(f.control)] = true;
    }
    SDL_BlendMode oldBlend = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &oldBlend);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    const SDL_FColor rest = {1, 1, 1, 0.16f}, pressed = {0.91f, 0.72f, 0.35f, 0.45f};
    for (const Control& c : layout(s_width, s_height)) {
        if (c.id == Id::Pad) {
            // A cross: its four arms, lit while held
            const float arm = c.width / 3;
            const SDL_FRect middle = {c.x - arm / 2, c.y - arm / 2, arm, arm};
            const SDL_FRect up = {c.x - arm / 2, c.y - arm * 1.5f, arm, arm};
            const SDL_FRect down = {c.x - arm / 2, c.y + arm / 2, arm, arm};
            const SDL_FRect left = {c.x - arm * 1.5f, c.y - arm / 2, arm, arm};
            const SDL_FRect right = {c.x + arm / 2, c.y - arm / 2, arm, arm};
            const SDL_FRect* parts[5] = {&middle, &up, &down, &left, &right};
            const int bit[5] = {0, 1, 2, 4, 8};
            for (int k = 0; k < 5; ++k) {
                const SDL_FColor colour = bit[k] && (arms & bit[k]) ? pressed : rest;
                SDL_SetRenderDrawColorFloat(renderer, colour.r, colour.g, colour.b, colour.a);
                SDL_RenderFillRect(renderer, parts[k]);
            }
            continue;
        }
        const bool down = held[buttonOf(c.id)];
        const SDL_FColor colour = down ? pressed : rest;
        if (c.round) {
            circle(renderer, c.x, c.y, c.width / 2, colour);
        } else {
            // A pill: a box between two half circles
            const float r = c.height / 2;
            circle(renderer, c.x - c.width / 2 + r, c.y, r, colour);
            circle(renderer, c.x + c.width / 2 - r, c.y, r, colour);
            const SDL_FRect box = {c.x - c.width / 2 + r, c.y - r, c.width - 2 * r, c.height};
            SDL_SetRenderDrawColorFloat(renderer, colour.r, colour.g, colour.b, colour.a);
            SDL_RenderFillRect(renderer, &box);
        }
        label(renderer, c.label, c.x, c.y, c.round ? c.height * 0.4f : c.height * 0.32f);
    }
    SDL_SetRenderDrawBlendMode(renderer, oldBlend);
}

void closeTouchControls()
{
    if (s_joystick)
        SDL_CloseJoystick(s_joystick);
    s_joystick = nullptr;
    if (s_id)
        SDL_DetachVirtualJoystick(s_id);
    s_id = 0;
    s_fingers.clear();
}

#else

void openTouchControls() {}
void touchControlsEvent(const SDL_Event&) {}
bool touchControlsAt(float, float) { return false; }
void drawTouchControls(SDL_Renderer*) {}
void closeTouchControls() {}

#endif

} // namespace platform
