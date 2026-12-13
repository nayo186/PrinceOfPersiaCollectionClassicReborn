#include "util/fileData.h"

#include <filesystem>
#include <fstream>

namespace util {

bool readWholeFile(const std::string& path, std::vector<uint8_t>& data)
{
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file)
        return false;
    file.seekg(0, std::ios::end);
    const std::streamoff size = file.tellg();
    if (size < 0)
        return false;
    file.seekg(0, std::ios::beg);
    data.resize(static_cast<size_t>(size));
    return size == 0 || static_cast<bool>(file.read(reinterpret_cast<char*>(data.data()), size));
}

} // namespace util
