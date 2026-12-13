#include "platform/window.h"

#include <SDL3/SDL.h>

#include <cmath>

#include "platform/gamepad.h"

namespace platform {

namespace {
SDL_Window* window = nullptr;
SDL_Renderer* renderer = nullptr;
SDL_Texture* frameTexture = nullptr;    // 320x200, the frame's colours
SDL_Texture* sharpTexture = nullptr;    // the frame enlarged by a whole number
int sharpScale = 0;
SDL_Texture* scanlineTexture = nullptr; // 1 wide: the shade of each of the window's rows
int scanlineHeight = 0;
bool crtFilter = false;
std::string capturePath;

// The CRT filter: how dark a line's edges get (0-1), and how much of the
// picture is added again to make up the brightness the shade takes
constexpr float kScanlineDepth = 0.6f;
constexpr float kBrightnessAdded = 0.25f;

// The shade over each row of a picture `height` rows high: black, clear in
// the middle of each of the game's lines and darkest at their edges
bool prepareScanlines(int height)
{
    if (scanlineTexture && height == scanlineHeight)
        return true;
    if (scanlineTexture)
        SDL_DestroyTexture(scanlineTexture);
    scanlineTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 1, height);
    if (!scanlineTexture)
        return false;
    std::vector<Uint32> rows(static_cast<size_t>(height), 0);
    for (int y = 0; y < height; ++y) {
        const double line = (y + 0.5) * IndexedFrame::kHeight / height;
        const double edge = std::abs(line - std::floor(line) - 0.5) * 2.0;    // 0 middle, 1 edge
        const Uint32 alpha = Uint32(std::lround(255.0 * kScanlineDepth * edge * edge));
        rows[size_t(y)] = alpha << 24;
    }
    SDL_UpdateTexture(scanlineTexture, nullptr, rows.data(), int(sizeof(Uint32)));
    SDL_SetTextureBlendMode(scanlineTexture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(scanlineTexture, SDL_SCALEMODE_NEAREST);
    scanlineHeight = height;
    return true;
}

// The frame is first enlarged by a whole number of times with hard edges,
// then smoothly to the window: every pixel of the game keeps the same size
// and its edges stay sharp, without the uneven rows of a direct enlargement.
bool prepareSharpTexture(int outputHeight)
{
    int scale = (outputHeight + IndexedFrame::kHeight - 1) / IndexedFrame::kHeight;
    if (scale < 1)
        scale = 1;
    if (scale > 8)
        scale = 8;
    if (sharpTexture && scale == sharpScale)
        return true;
    if (sharpTexture)
        SDL_DestroyTexture(sharpTexture);
    sharpTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET,
                                     IndexedFrame::kWidth * scale, IndexedFrame::kHeight * scale);
    if (!sharpTexture)
        return false;
    SDL_SetTextureScaleMode(sharpTexture, SDL_SCALEMODE_LINEAR);
    sharpScale = scale;
    return true;
}
} // namespace

bool openWindow(const char* title, int width, int height, bool hidden)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
    if (hidden)
        flags |= SDL_WINDOW_HIDDEN;
    if (!SDL_CreateWindowAndRenderer(title, width, height, flags, &window, &renderer)) {
        SDL_Log("SDL_CreateWindowAndRenderer failed: %s", SDL_GetError());
        SDL_Quit();
        return false;
    }
    SDL_SetRenderVSync(renderer, 1);
    frameTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING,
                                     IndexedFrame::kWidth, IndexedFrame::kHeight);
    if (!frameTexture) {
        SDL_Log("SDL_CreateTexture failed: %s", SDL_GetError());
        closeWindow();
        return false;
    }
    SDL_SetTextureScaleMode(frameTexture, SDL_SCALEMODE_NEAREST);
    return true;
}

namespace {
// The mouse's pointer hides while the pad is played (a button, a stick or a
// trigger pushed past a third) and shows again when the mouse moves or is
// clicked, or a key is pressed (as in the other Classic Reborn games)
void cursorFollowsInput(const SDL_Event& event)
{
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        SDL_HideCursor();
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (event.gaxis.value > 32767 / 3 || event.gaxis.value < -32767 / 3)
            SDL_HideCursor();
        break;
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_WHEEL:
    case SDL_EVENT_KEY_DOWN:
        SDL_ShowCursor();
        break;
    default:
        break;
    }
}
} // namespace

bool pumpWindowEvents(std::vector<KeyPress>& keys)
{
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT)
            return false;
        cursorFollowsInput(event);
        int padKey = 0;
        if (gamepadEvent(event, padKey)) {
            // A pad's button, as the key it stands for
            KeyPress press;
            press.key = padKey;
            press.pad = true;
            keys.push_back(press);
            continue;
        }
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
            KeyPress press;
            press.key = int(event.key.key);
            // The keypad's +, - and Enter as the main ones
            if (event.key.key == SDLK_KP_PLUS)
                press.key = '+';
            else if (event.key.key == SDLK_KP_MINUS)
                press.key = '-';
            else if (event.key.key == SDLK_KP_ENTER)
                press.key = '\r';
            press.shift = (event.key.mod & SDL_KMOD_SHIFT) != 0;
            press.ctrl = (event.key.mod & SDL_KMOD_CTRL) != 0;
            press.alt = (event.key.mod & SDL_KMOD_ALT) != 0;
            keys.push_back(press);
        }
    }
    return true;
}

HeldKeys heldKeys()
{
    HeldKeys held;
    if (!window || (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) == 0)
        return held;
    const bool* state = SDL_GetKeyboardState(nullptr);
    held.up = state[SDL_SCANCODE_UP] || state[SDL_SCANCODE_KP_8];
    held.down = state[SDL_SCANCODE_DOWN] || state[SDL_SCANCODE_KP_2];
    held.left = state[SDL_SCANCODE_LEFT] || state[SDL_SCANCODE_KP_4];
    held.right = state[SDL_SCANCODE_RIGHT] || state[SDL_SCANCODE_KP_6];
    held.upLeft = state[SDL_SCANCODE_HOME] || state[SDL_SCANCODE_KP_7];
    held.upRight = state[SDL_SCANCODE_PAGEUP] || state[SDL_SCANCODE_KP_9];
    held.center = state[SDL_SCANCODE_KP_5];
    held.shift = state[SDL_SCANCODE_LSHIFT] || state[SDL_SCANCODE_RSHIFT];
    // The pad's directional pad (or left stick) and button A
    const PadKeys pad = padKeys();
    held.up = held.up || pad.up;
    held.down = held.down || pad.down;
    held.left = held.left || pad.left;
    held.right = held.right || pad.right;
    held.shift = held.shift || pad.shift;
    return held;
}

void setFullscreen(bool fullscreen)
{
    if (!window)
        return;
    // No display mode given: borderless, at the desktop's own size
    SDL_SetWindowFullscreenMode(window, nullptr);
    SDL_SetWindowFullscreen(window, fullscreen);
}

void presentFrame(const IndexedFrame& frame)
{
    void* pixels = nullptr;
    int pitch = 0;
    if (SDL_LockTexture(frameTexture, nullptr, &pixels, &pitch)) {
        for (int y = 0; y < IndexedFrame::kHeight; ++y) {
            Uint32* row = reinterpret_cast<Uint32*>(static_cast<Uint8*>(pixels) + y * pitch);
            for (int x = 0; x < IndexedFrame::kWidth; ++x) {
                const uint8_t* rgb = &frame.palette[frame.pixels[y * IndexedFrame::kWidth + x] * 3];
                row[x] = (Uint32(rgb[0]) << 16) | (Uint32(rgb[1]) << 8) | rgb[2];
            }
        }
        SDL_UnlockTexture(frameTexture);
    }

    int outputWidth = 0;
    int outputHeight = 0;
    SDL_GetCurrentRenderOutputSize(renderer, &outputWidth, &outputHeight);
    // The largest 4:3 rectangle that fits, in the middle
    SDL_FRect target;
    if (outputWidth * 3 > outputHeight * 4) {
        target.h = float(outputHeight);
        target.w = target.h * 4.0f / 3.0f;
    } else {
        target.w = float(outputWidth);
        target.h = target.w * 3.0f / 4.0f;
    }
    target.x = (float(outputWidth) - target.w) / 2.0f;
    target.y = (float(outputHeight) - target.h) / 2.0f;

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_Texture* picture = frameTexture;
    if (prepareSharpTexture(int(target.h))) {
        SDL_SetRenderTarget(renderer, sharpTexture);
        SDL_RenderTexture(renderer, frameTexture, nullptr, nullptr);
        SDL_SetRenderTarget(renderer, nullptr);
        picture = sharpTexture;
    }
    SDL_RenderClear(renderer);
    SDL_SetTextureBlendMode(picture, SDL_BLENDMODE_NONE);
    SDL_SetTextureAlphaModFloat(picture, 1.0f);
    SDL_RenderTexture(renderer, picture, nullptr, &target);
    const int lines = int(std::lround(target.h));
    if (crtFilter && lines >= IndexedFrame::kHeight * 2 && prepareScanlines(lines)) {
        // The brightness the shade takes, added again, then the shade
        SDL_SetTextureBlendMode(picture, SDL_BLENDMODE_ADD);
        SDL_SetTextureAlphaModFloat(picture, kBrightnessAdded);
        SDL_RenderTexture(renderer, picture, nullptr, &target);
        SDL_SetTextureBlendMode(picture, SDL_BLENDMODE_NONE);
        SDL_SetTextureAlphaModFloat(picture, 1.0f);
        SDL_RenderTexture(renderer, scanlineTexture, nullptr, &target);
    }
    if (!capturePath.empty()) {
        if (SDL_Surface* shown = SDL_RenderReadPixels(renderer, nullptr)) {
            if (!SDL_SaveBMP(shown, capturePath.c_str()))
                SDL_Log("SDL_SaveBMP failed: %s", SDL_GetError());
            SDL_DestroySurface(shown);
        }
        capturePath.clear();
    }
    SDL_RenderPresent(renderer);
}

void setCrtFilter(bool on)
{
    crtFilter = on;
}

void captureNextPresent(const std::string& path)
{
    capturePath = path;
}

void showError(const char* title, const char* message, bool quiet)
{
    SDL_Log("%s: %s", title, message);
    if (!quiet)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, message, window);
}

void closeWindow()
{
    closeGamepads();
    if (sharpTexture)
        SDL_DestroyTexture(sharpTexture);
    if (scanlineTexture)
        SDL_DestroyTexture(scanlineTexture);
    if (frameTexture)
        SDL_DestroyTexture(frameTexture);
    if (renderer)
        SDL_DestroyRenderer(renderer);
    if (window)
        SDL_DestroyWindow(window);
    sharpTexture = frameTexture = scanlineTexture = nullptr;
    scanlineHeight = 0;
    renderer = nullptr;
    window = nullptr;
    sharpScale = 0;
    SDL_Quit();
}

} // namespace platform
