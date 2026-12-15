#include "platform/frameFile.h"

#include <SDL3/SDL.h>

namespace platform {

bool saveFrameBmp(const IndexedFrame& frame, const std::string& path)
{
    SDL_Surface* surface = SDL_CreateSurface(IndexedFrame::kWidth, IndexedFrame::kHeight, SDL_PIXELFORMAT_RGB24);
    if (!surface) {
        SDL_Log("SDL_CreateSurface failed: %s", SDL_GetError());
        return false;
    }
    for (int y = 0; y < IndexedFrame::kHeight; ++y) {
        Uint8* row = static_cast<Uint8*>(surface->pixels) + y * surface->pitch;
        for (int x = 0; x < IndexedFrame::kWidth; ++x) {
            const uint8_t* rgb = &frame.palette[frame.pixels[y * IndexedFrame::kWidth + x] * 3];
            row[x * 3 + 0] = rgb[0];
            row[x * 3 + 1] = rgb[1];
            row[x * 3 + 2] = rgb[2];
        }
    }
    const bool saved = SDL_SaveBMP(surface, path.c_str());
    if (!saved)
        SDL_Log("SDL_SaveBMP failed: %s", SDL_GetError());
    SDL_DestroySurface(surface);
    return saved;
}

bool saveFrameBmp(const RgbFrame& frame, const std::string& path)
{
    SDL_Surface* surface = SDL_CreateSurface(frame.width, frame.height, SDL_PIXELFORMAT_RGB24);
    if (!surface) {
        SDL_Log("SDL_CreateSurface failed: %s", SDL_GetError());
        return false;
    }
    for (int y = 0; y < frame.height; ++y) {
        Uint8* row = static_cast<Uint8*>(surface->pixels) + y * surface->pitch;
        for (int x = 0; x < frame.width; ++x) {
            const uint32_t rgb = frame.pixels[size_t(y) * size_t(frame.width) + size_t(x)];
            row[x * 3 + 0] = Uint8(rgb >> 16);
            row[x * 3 + 1] = Uint8(rgb >> 8);
            row[x * 3 + 2] = Uint8(rgb);
        }
    }
    const bool saved = SDL_SaveBMP(surface, path.c_str());
    if (!saved)
        SDL_Log("SDL_SaveBMP failed: %s", SDL_GetError());
    SDL_DestroySurface(surface);
    return saved;
}

} // namespace platform
