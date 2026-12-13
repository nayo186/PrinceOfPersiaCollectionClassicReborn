#include "platform/wavFile.h"

#include <SDL3/SDL.h>

#include <cstdio>

namespace platform {

namespace {
void put32(std::FILE* file, uint32_t value)
{
    const uint8_t bytes[4] = { uint8_t(value), uint8_t(value >> 8), uint8_t(value >> 16), uint8_t(value >> 24) };
    std::fwrite(bytes, 1, 4, file);
}
void put16(std::FILE* file, uint16_t value)
{
    const uint8_t bytes[2] = { uint8_t(value), uint8_t(value >> 8) };
    std::fwrite(bytes, 1, 2, file);
}
} // namespace

bool saveWav(const std::vector<int16_t>& stereo, int rate, const std::string& path)
{
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) {
        SDL_Log("Cannot write %s", path.c_str());
        return false;
    }
    const uint32_t dataSize = uint32_t(stereo.size() * 2);
    std::fwrite("RIFF", 1, 4, file);
    put32(file, 36 + dataSize);
    std::fwrite("WAVEfmt ", 1, 8, file);
    put32(file, 16);
    put16(file, 1);                     // PCM
    put16(file, 2);                     // stereo
    put32(file, uint32_t(rate));
    put32(file, uint32_t(rate) * 4);
    put16(file, 4);
    put16(file, 16);
    std::fwrite("data", 1, 4, file);
    put32(file, dataSize);
    for (const int16_t sample : stereo)
        put16(file, uint16_t(sample));
    const bool ok = std::fclose(file) == 0;
    if (!ok)
        SDL_Log("Cannot write %s", path.c_str());
    return ok;
}

} // namespace platform
