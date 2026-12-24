#include "platform/window.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cmath>

#include "platform/gamepad.h"
#include "platform/touchControls.h"
#include "platform/windowIcon.h"
#include "util/pictureFilter.h"

namespace platform {

namespace {
SDL_Window* window = nullptr;
SDL_Renderer* renderer = nullptr;
SDL_Texture* frameTexture = nullptr;    // the frame's colours, frameWidth x frameHeight
int frameWidth = IndexedFrame::kWidth;
int frameHeight = IndexedFrame::kHeight;
SDL_Texture* sharpTexture = nullptr;    // the frame enlarged by a whole number
int sharpScale = 0;
int sharpWidth = 0;
int sharpHeight = 0;
SDL_Texture* scanlineTexture = nullptr; // 1 wide: the shade of each of the window's rows
int scanlineHeight = 0;
int scanlineFrameHeight = 0;  // the frame's height the shade was made for
bool crtFilter = false;
bool exactPixels = false;
std::array<int, kConsoleButtons> consoleKeys = defaultConsoleKeys();
SDL_FRect shownAt{};
const RgbFrame* overlay = nullptr;       // over the frame (setFrameOverlay)
int overlayVersion = 0;
SDL_Texture* overlayTexture = nullptr;
int overlayUploaded = -1;                // the version in the texture                     // where the frame was last shown, in the window's pixels
util::PictureFilter pictureFilter = util::PictureFilter::None;
std::vector<uint32_t> framePixels;       // the frame's colours, kept for the filters
std::vector<uint32_t> filteredPixels;
SDL_Texture* filteredTexture = nullptr;  // the frame enlarged by a filter
int filteredWidth = 0;
int filteredHeight = 0;
std::string capturePath;

// The CRT filter: how dark a line's edges get (0-1), and how much of the
// picture is added again to make up the brightness the shade takes
constexpr float kScanlineDepth = 0.6f;
constexpr float kBrightnessAdded = 0.25f;

// The shade over each row of a picture `height` rows high: black, clear in
// the middle of each of the game's lines and darkest at their edges
bool prepareScanlines(int height)
{
    if (scanlineTexture && height == scanlineHeight && frameHeight == scanlineFrameHeight)
        return true;
    if (scanlineTexture)
        SDL_DestroyTexture(scanlineTexture);
    scanlineTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 1, height);
    if (!scanlineTexture)
        return false;
    std::vector<Uint32> rows(static_cast<size_t>(height), 0);
    for (int y = 0; y < height; ++y) {
        const double line = (y + 0.5) * frameHeight / height;
        const double edge = std::abs(line - std::floor(line) - 0.5) * 2.0;    // 0 middle, 1 edge
        const Uint32 alpha = Uint32(std::lround(255.0 * kScanlineDepth * edge * edge));
        rows[size_t(y)] = alpha << 24;
    }
    SDL_UpdateTexture(scanlineTexture, nullptr, rows.data(), int(sizeof(Uint32)));
    SDL_SetTextureBlendMode(scanlineTexture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(scanlineTexture, SDL_SCALEMODE_NEAREST);
    scanlineHeight = height;
    scanlineFrameHeight = frameHeight;
    return true;
}

// How far from 4:3 the shape may be with exact pixels (5 %: a 1080-row
// screen gets 4 by 5, 4 % narrower)
constexpr double kShapeTolerance = 0.05;

// Exact pixels: the largest rectangle that fits where each pixel of the game
// is a whole number of the output's pixels wide and high (the same for all
// of them, so the dithered shadows do not shimmer) and the shape stays near
// 4:3; false when none does (a small window)
bool exactTarget(int outputWidth, int outputHeight, SDL_FRect& target)
{
    int bestWidth = 0;
    int bestHeight = 0;
    double bestShape = 1.0;
    for (int high = 1; high * frameHeight <= outputHeight; ++high) {
        for (int wide = 1; wide * frameWidth <= outputWidth; ++wide) {
            const int width = wide * frameWidth;
            const int height = high * frameHeight;
            const double shape = std::abs(width * 3.0 / (height * 4.0) - 1.0);
            if (shape > kShapeTolerance)
                continue;
            const bool larger = width * height > bestWidth * bestHeight;
            if (larger || (width * height == bestWidth * bestHeight && shape < bestShape)) {
                bestWidth = width;
                bestHeight = height;
                bestShape = shape;
            }
        }
    }
    if (bestWidth == 0)
        return false;
    target.w = float(bestWidth);
    target.h = float(bestHeight);
    target.x = float((outputWidth - bestWidth) / 2);
    target.y = float((outputHeight - bestHeight) / 2);
    return true;
}

// The frame is first enlarged by a whole number of times with hard edges,
// then smoothly to the window: every pixel of the game keeps the same size
// and its edges stay sharp, without the uneven rows of a direct enlargement.
bool prepareSharpTexture(int outputHeight)
{
    int scale = (outputHeight + frameHeight - 1) / frameHeight;
    if (scale < 1)
        scale = 1;
    if (scale > 8)
        scale = 8;
    if (sharpTexture && scale == sharpScale && sharpWidth == frameWidth && sharpHeight == frameHeight)
        return true;
    if (sharpTexture)
        SDL_DestroyTexture(sharpTexture);
    sharpTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET,
                                     frameWidth * scale, frameHeight * scale);
    if (!sharpTexture)
        return false;
    SDL_SetTextureScaleMode(sharpTexture, SDL_SCALEMODE_LINEAR);
    sharpScale = scale;
    sharpWidth = frameWidth;
    sharpHeight = frameHeight;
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
#if defined(__ANDROID__)
    // The whole screen; the back key as Esc (pumpWindowEvents)
    flags |= SDL_WINDOW_FULLSCREEN;
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#endif
    if (!SDL_CreateWindowAndRenderer(title, width, height, flags, &window, &renderer)) {
        SDL_Log("SDL_CreateWindowAndRenderer failed: %s", SDL_GetError());
        SDL_Quit();
        return false;
    }
    setWindowIcon(window);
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
// The frame's texture at this size (made again when the size changes)
bool prepareFrameTexture(int width, int height)
{
    if (frameTexture && width == frameWidth && height == frameHeight)
        return true;
    if (frameTexture)
        SDL_DestroyTexture(frameTexture);
    frameTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!frameTexture) {
        SDL_Log("SDL_CreateTexture failed: %s", SDL_GetError());
        return false;
    }
    SDL_SetTextureScaleMode(frameTexture, SDL_SCALEMODE_NEAREST);
    frameWidth = width;
    frameHeight = height;
    return true;
}

// The texture for the frame enlarged by a filter, at this size
bool prepareFilteredTexture(int width, int height)
{
    if (filteredTexture && width == filteredWidth && height == filteredHeight)
        return true;
    if (filteredTexture)
        SDL_DestroyTexture(filteredTexture);
    filteredTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!filteredTexture)
        return false;
    SDL_SetTextureScaleMode(filteredTexture, SDL_SCALEMODE_LINEAR);
    filteredWidth = width;
    filteredHeight = height;
    return true;
}

// Shows the frame (framePixels, already in its texture): 4:3 or exact
// pixels, sharp or through the picture filter, CRT filter
void presentFrameTexture();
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
        touchControlsEvent(event);
        if ((event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP) &&
            event.button.which == SDL_TOUCH_MOUSEID && renderer) {
            // A finger on the pad of the screen is not a click on the picture
            SDL_Event at = event;
            SDL_ConvertEventToRenderCoordinates(renderer, &at);
            if (touchControlsAt(at.button.x, at.button.y))
                continue;
        }
        int padKey = 0;
        int padButton = -1;
        if (gamepadEvent(event, padKey, padButton)) {
            // A pad's button, as the key it stands for
            KeyPress press;
            press.key = padKey;
            press.pad = true;
            press.padButton = padButton;
            keys.push_back(press);
            continue;
        }
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT && renderer &&
            shownAt.w > 0 && shownAt.h > 0) {
            // A click on the frame: at which of its pixels
            SDL_ConvertEventToRenderCoordinates(renderer, &event);
            const float fx = (event.button.x - shownAt.x) / shownAt.w;
            const float fy = (event.button.y - shownAt.y) / shownAt.h;
            if (fx >= 0 && fx < 1 && fy >= 0 && fy < 1) {
                KeyPress press;
                press.click = true;
                press.x = int(fx * float(frameWidth));
                press.y = int(fy * float(frameHeight));
                keys.push_back(press);
            }
            continue;
        }
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
            KeyPress press;
            press.key = int(event.key.key);
            press.scancode = int(event.key.scancode);
            // Android's back key as Esc
            if (event.key.key == SDLK_AC_BACK) {
                press.key = int(SDLK_ESCAPE);
                press.scancode = int(SDL_SCANCODE_ESCAPE);
            }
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
    held.ctrl = state[SDL_SCANCODE_LCTRL] || state[SDL_SCANCODE_RCTRL];
    // The pad's directional pad (or left stick) and its buttons for Up,
    // Down, Shift and Ctrl
    const PadKeys pad = padKeys();
    held.up = held.up || pad.up;
    held.down = held.down || pad.down;
    held.left = held.left || pad.left;
    held.right = held.right || pad.right;
    held.shift = held.shift || pad.shift;
    held.ctrl = held.ctrl || pad.ctrl;
    return held;
}

bool windowHasFocus()
{
    return window && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

std::array<int, kConsoleButtons> defaultConsoleKeys()
{
    return {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN,   SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
            SDL_SCANCODE_LSHIFT, SDL_SCANCODE_SPACE, SDL_SCANCODE_LCTRL, SDL_SCANCODE_T,
            SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_RETURN};
}

void setConsoleKeys(const std::array<int, kConsoleButtons>& keys)
{
    consoleKeys = keys;
}

std::string keyName(int scancode)
{
    std::string name = SDL_GetScancodeName(SDL_Scancode(scancode));
    for (char& c : name)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return name;
}

ConsoleButtons consoleButtons(bool asAtFirst)
{
    if (!window || (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) == 0)
        return {};
    ConsoleButtons held = padConsoleButtons(asAtFirst);
    const std::array<int, kConsoleButtons> first = defaultConsoleKeys();
    const std::array<int, kConsoleButtons>& keys = asAtFirst ? first : consoleKeys;
    const bool* state = SDL_GetKeyboardState(nullptr);
    const bool alt = state[SDL_SCANCODE_LALT] || state[SDL_SCANCODE_RALT];
    // A key held (Enter's not with Alt)
    auto down = [&](int code) {
        if (code <= 0 || code >= SDL_SCANCODE_COUNT)
            return false;
        if (alt && (code == SDL_SCANCODE_RETURN || code == SDL_SCANCODE_KP_ENTER))
            return false;
        return state[code];
    };
    // The twin of a key at first, unless another button took it
    static const std::pair<int, int> kTwins[] = {
        {SDL_SCANCODE_UP, SDL_SCANCODE_KP_8},       {SDL_SCANCODE_DOWN, SDL_SCANCODE_KP_2},
        {SDL_SCANCODE_LEFT, SDL_SCANCODE_KP_4},     {SDL_SCANCODE_RIGHT, SDL_SCANCODE_KP_6},
        {SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT}, {SDL_SCANCODE_LCTRL, SDL_SCANCODE_RCTRL},
        {SDL_SCANCODE_ESCAPE, SDL_SCANCODE_BACKSPACE}, {SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER}};
    for (size_t b = 0; b < keys.size(); ++b) {
        bool on = down(keys[b]);
        for (const auto& [key, twin] : kTwins) {
            if (keys[b] != key || first[b] != key)
                continue;
            if (std::find(keys.begin(), keys.end(), twin) == keys.end())
                on = on || down(twin);
        }
        held.held[b] = held.held[b] || on;
    }
    return held;
}

void setFullscreen(bool fullscreen)
{
    if (!window)
        return;
#if defined(__ANDROID__)
    fullscreen = true;   // a phone has no windows: always the whole screen
#endif
    // No display mode given: borderless, at the desktop's own size
    SDL_SetWindowFullscreenMode(window, nullptr);
    SDL_SetWindowFullscreen(window, fullscreen);
}

void presentFrame(const IndexedFrame& frame)
{
    if (!prepareFrameTexture(IndexedFrame::kWidth, IndexedFrame::kHeight))
        return;
    framePixels.resize(size_t(IndexedFrame::kWidth) * IndexedFrame::kHeight);
    for (size_t i = 0; i < framePixels.size(); ++i) {
        const uint8_t* rgb = &frame.palette[size_t(frame.pixels[i]) * 3];
        framePixels[i] = (uint32_t(rgb[0]) << 16) | (uint32_t(rgb[1]) << 8) | rgb[2];
    }
    SDL_UpdateTexture(frameTexture, nullptr, framePixels.data(), IndexedFrame::kWidth * 4);
    presentFrameTexture();
}

void presentFrame(const RgbFrame& frame)
{
    if (frame.width <= 0 || frame.height <= 0 || !prepareFrameTexture(frame.width, frame.height))
        return;
    framePixels.assign(frame.pixels.begin(), frame.pixels.begin() + std::ptrdiff_t(frame.width) * frame.height);
    for (uint32_t& pixel : framePixels)
        pixel &= 0xFFFFFF;
    SDL_UpdateTexture(frameTexture, nullptr, framePixels.data(), frame.width * 4);
    presentFrameTexture();
}

namespace {
void presentFrameTexture()
{

    int outputWidth = 0;
    int outputHeight = 0;
    SDL_GetCurrentRenderOutputSize(renderer, &outputWidth, &outputHeight);
    // With exact pixels, their rectangle; otherwise the largest 4:3 one that
    // fits. In the middle
    SDL_FRect target;
    const bool exact = exactPixels && exactTarget(outputWidth, outputHeight, target);
    if (!exact) {
        if (outputWidth * 3 > outputHeight * 4) {
            target.h = float(outputHeight);
            target.w = target.h * 4.0f / 3.0f;
        } else {
            target.w = float(outputWidth);
            target.h = target.w * 3.0f / 4.0f;
        }
        target.x = (float(outputWidth) - target.w) / 2.0f;
        target.y = (float(outputHeight) - target.h) / 2.0f;
    }

    shownAt = target;
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_Texture* picture = frameTexture;
    // A picture filter: enlarged here (smooth to the window), or the window's
    // own smooth enlarging (Soft)
    const int filterScale = util::pictureFilterScale(pictureFilter);
    SDL_SetTextureScaleMode(frameTexture,
                            pictureFilter == util::PictureFilter::Soft ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    if (filterScale > 1 && prepareFilteredTexture(frameWidth * filterScale, frameHeight * filterScale)) {
        util::applyPictureFilter(pictureFilter, framePixels, frameWidth, frameHeight, filteredPixels);
        SDL_UpdateTexture(filteredTexture, nullptr, filteredPixels.data(), frameWidth * filterScale * 4);
        picture = filteredTexture;
    } else if (pictureFilter == util::PictureFilter::None && !exact && prepareSharpTexture(int(target.h))) {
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
    if (crtFilter && lines >= frameHeight * 2 && prepareScanlines(lines)) {
        // The brightness the shade takes, added again, then the shade
        SDL_SetTextureBlendMode(picture, SDL_BLENDMODE_ADD);
        SDL_SetTextureAlphaModFloat(picture, kBrightnessAdded);
        SDL_RenderTexture(renderer, picture, nullptr, &target);
        SDL_SetTextureBlendMode(picture, SDL_BLENDMODE_NONE);
        SDL_SetTextureAlphaModFloat(picture, 1.0f);
        SDL_RenderTexture(renderer, scanlineTexture, nullptr, &target);
    }
    if (overlay && overlay->width > 0 && overlay->height > 0) {
        float width = 0;
        float height = 0;
        if (overlayTexture)
            SDL_GetTextureSize(overlayTexture, &width, &height);
        if (!overlayTexture || int(width) != overlay->width || int(height) != overlay->height) {
            if (overlayTexture)
                SDL_DestroyTexture(overlayTexture);
            overlayTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                               overlay->width, overlay->height);
            overlayUploaded = -1;
            if (overlayTexture) {
                SDL_SetTextureScaleMode(overlayTexture, SDL_SCALEMODE_LINEAR);
                SDL_SetTextureBlendMode(overlayTexture, SDL_BLENDMODE_BLEND);
            }
        }
        if (overlayTexture) {
            if (overlayUploaded != overlayVersion) {
                SDL_UpdateTexture(overlayTexture, nullptr, overlay->pixels.data(), overlay->width * 4);
                overlayUploaded = overlayVersion;
            }
            SDL_RenderTexture(renderer, overlayTexture, nullptr, &target);
        }
    }
    if (!capturePath.empty()) {
        if (SDL_Surface* shown = SDL_RenderReadPixels(renderer, nullptr)) {
            if (!SDL_SaveBMP(shown, capturePath.c_str()))
                SDL_Log("SDL_SaveBMP failed: %s", SDL_GetError());
            SDL_DestroySurface(shown);
        }
        capturePath.clear();
    }
    drawTouchControls(renderer);
    SDL_RenderPresent(renderer);
}
} // namespace

void setExactPixels(bool on)
{
    exactPixels = on;
}

void setCrtFilter(bool on)
{
    crtFilter = on;
}

void setPictureFilter(util::PictureFilter filter)
{
    pictureFilter = filter;
}

void setFrameOverlay(const RgbFrame* picture, int version)
{
    overlay = picture;
    overlayVersion = version;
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
    if (filteredTexture)
        SDL_DestroyTexture(filteredTexture);
    filteredTexture = nullptr;
    if (overlayTexture)
        SDL_DestroyTexture(overlayTexture);
    overlayTexture = nullptr;
    overlay = nullptr;
    filteredWidth = filteredHeight = 0;
    if (renderer)
        SDL_DestroyRenderer(renderer);
    if (window)
        SDL_DestroyWindow(window);
    sharpTexture = frameTexture = scanlineTexture = nullptr;
    scanlineHeight = 0;
    renderer = nullptr;
    window = nullptr;
    sharpScale = 0;
    closeGamepads();   // (Android starts the next program in this one: nothing left open)
    SDL_Quit();
}

} // namespace platform
