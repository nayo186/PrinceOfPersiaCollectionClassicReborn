// The FM Towns game's user disk (see userDisk.h)

#include "core/pop1towns/userDisk.h"

#include <algorithm>
#include <fstream>
#include <iterator>

namespace pop1towns {

namespace {
constexpr size_t kImageBytes = size_t(UserDisk::kTracks) * UserDisk::kSectors * UserDisk::kSectorBytes;
constexpr uint8_t kWriteError = 0x20;  // (any not 0: the game shows its message)
} // namespace

long UserDisk::place(int cylinder, int head, int sector)
{
    const long at = ((long(cylinder) * 2 + head) * kSectors + sector - 1) * kSectorBytes;
    return sector >= 1 && at >= 0 && size_t(at) < kImageBytes ? at : -1;
}

bool UserDisk::load(std::vector<uint8_t>& image) const
{
    std::ifstream file(path_, std::ios::binary);
    if (!file) {
        // No file: a user disk just made (formatted, its first sector)
        if (newHeader_.empty())
            return false;
        image.assign(kImageBytes, 0xe5);
        std::copy_n(newHeader_.begin(), std::min(newHeader_.size(), size_t(kSectorBytes)), image.begin());
        return true;
    }
    image.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    image.resize(kImageBytes, 0xe5);
    return true;
}

bool UserDisk::save(const std::vector<uint8_t>& image)
{
    std::ofstream file(path_, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(image.data()), std::streamsize(image.size()));
    return bool(file);
}

uint8_t UserDisk::read(int cylinder, int head, int sector, int count, uint8_t* out) const
{
    std::vector<uint8_t> image;
    const long at = place(cylinder, head, sector);
    if (!load(image) || at < 0 || size_t(at) + size_t(count) * kSectorBytes > image.size())
        return kNotFound;
    std::copy_n(image.begin() + at, size_t(count) * kSectorBytes, out);
    return 0;
}

uint8_t UserDisk::write(int cylinder, int head, int sector, int count, const uint8_t* in)
{
    std::vector<uint8_t> image;
    const long at = place(cylinder, head, sector);
    if (!load(image) || at < 0 || size_t(at) + size_t(count) * kSectorBytes > image.size())
        return kNotFound;
    std::copy_n(in, size_t(count) * kSectorBytes, image.begin() + at);
    return save(image) ? 0 : kWriteError;
}

} // namespace pop1towns
