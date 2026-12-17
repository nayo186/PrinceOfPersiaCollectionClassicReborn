#include "util/fileData.h"

#include <cctype>
#include <filesystem>
#include <fstream>

namespace util {

namespace {
// The same name in any case (PRINCE.EXE, prince.exe, Prince.exe)
bool sameName(const std::string& a, const std::string& b)
{
    if (a.size() != b.size())
        return false;
    for (size_t k = 0; k < a.size(); ++k)
        if (std::tolower(static_cast<unsigned char>(a[k])) != std::tolower(static_cast<unsigned char>(b[k])))
            return false;
    return true;
}
} // namespace

std::string findFileAnyCase(const std::string& path)
{
    namespace fs = std::filesystem;
    const fs::path wanted = fs::u8path(path);
    std::error_code error;
    if (fs::exists(wanted, error))
        return path;
    const std::string name = wanted.filename().u8string();
    const fs::path folder = wanted.has_parent_path() ? wanted.parent_path() : fs::path(".");
    for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
        if (sameName(it->path().filename().u8string(), name))
            return it->path().u8string();
    return path;
}

bool readWholeFile(const std::string& path, std::vector<uint8_t>& data)
{
    std::ifstream file(std::filesystem::u8path(findFileAnyCase(path)), std::ios::binary);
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
