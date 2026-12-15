// The files of the DOS versions (see knownFilesDos.h)

#include "knownFilesDos.h"

#include "util/crc32.h"

#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace {

struct KnownFile {
    const char* name;
    uint32_t size;
    uint32_t crc;
};

// Prince of Persia 1.3 for DOS, English
const KnownFile kDos13[] = {
    {"CDUNGEON.DAT", 9407, 0x8DFD8A32},  {"CPALACE.DAT", 12889, 0xD99B4D4D}, {"DIGISND1.DAT", 50101, 0x6B313CEC},
    {"DIGISND2.DAT", 32426, 0x027C8347}, {"DIGISND3.DAT", 31008, 0xBDC949B3}, {"EDUNGEON.DAT", 10165, 0xD0001FC6},
    {"EPALACE.DAT", 13876, 0x2D059E03},  {"FAT.DAT", 6521, 0x955CE8C6},      {"GUARD.DAT", 6950, 0x594674D6},
    {"GUARD1.DAT", 117, 0x4C32B5A2},     {"GUARD2.DAT", 117, 0xA5B5DE91},    {"IBM_SND1.DAT", 3684, 0xA5BCB241},
    {"IBM_SND2.DAT", 3784, 0x79DE3DCB},  {"KID.DAT", 37149, 0x90E5EDB6},     {"LEVELS.DAT", 37031, 0xDD46EEFC},
    {"MIDISND1.DAT", 7096, 0x5ABC54F4},  {"MIDISND2.DAT", 18958, 0xF393FE9F}, {"MT32SND1.DAT", 3833, 0xDB7893BA},
    {"MT32SND2.DAT", 1129, 0xD1CD19E7},  {"PRINCE.DAT", 25600, 0x42F548D8},  {"PRINCE.EXE", 129472, 0x8134704B},
    {"PV.DAT", 25829, 0x772E7706},       {"SHADOW.DAT", 4715, 0xD886B145},   {"SKEL.DAT", 3868, 0xD348A9AC},
    {"TITLE.DAT", 36799, 0x50168E4F},    {"VDUNGEON.DAT", 10933, 0x3F2A9627}, {"VIZIER.DAT", 6111, 0x6010D5CA},
    {"VPALACE.DAT", 14212, 0x1C712CE9},
};

// Prince of Persia 1.0 for DOS, English (no MT-32 music)
const KnownFile kDos10[] = {
    {"CDUNGEON.DAT", 9407, 0x8DFD8A32},  {"CPALACE.DAT", 12889, 0xD99B4D4D}, {"DIGISND1.DAT", 48545, 0xBF4D0F41},
    {"DIGISND2.DAT", 29143, 0x1F7A6563}, {"DIGISND3.DAT", 31000, 0x61875378}, {"EDUNGEON.DAT", 10165, 0xD0001FC6},
    {"EPALACE.DAT", 13876, 0x2D059E03},  {"FAT.DAT", 6521, 0x955CE8C6},      {"GUARD.DAT", 6950, 0x594674D6},
    {"GUARD1.DAT", 117, 0x4C32B5A2},     {"GUARD2.DAT", 117, 0xA5B5DE91},    {"IBM_SND1.DAT", 3684, 0xA5BCB241},
    {"IBM_SND2.DAT", 3784, 0x79DE3DCB},  {"KID.DAT", 37149, 0x90E5EDB6},     {"LEVELS.DAT", 37031, 0xDD46EEFC},
    {"MIDISND1.DAT", 9368, 0x258D38A5},  {"MIDISND2.DAT", 18408, 0x7B6CED71}, {"PRINCE.DAT", 3278, 0x31793851},
    {"PRINCE.EXE", 129504, 0x2EA59CC1},  {"PV.DAT", 25829, 0x772E7706},      {"SHADOW.DAT", 4715, 0xD886B145},
    {"SKEL.DAT", 3864, 0x12DF3C20},      {"TITLE.DAT", 36725, 0xA9A01505},   {"VDUNGEON.DAT", 14220, 0x80A8CABA},
    {"VIZIER.DAT", 6111, 0x6010D5CA},    {"VPALACE.DAT", 14226, 0xE0A66994},
};

// The 1.0 translated to Spanish: the same files but PRINCE.EXE (its texts,
// packed with EXEPACK) and TITLE.DAT (its pictures)
const KnownFile kDos10Es[] = {
    {"CDUNGEON.DAT", 9407, 0x8DFD8A32},  {"CPALACE.DAT", 12889, 0xD99B4D4D}, {"DIGISND1.DAT", 48545, 0xBF4D0F41},
    {"DIGISND2.DAT", 29143, 0x1F7A6563}, {"DIGISND3.DAT", 31000, 0x61875378}, {"EDUNGEON.DAT", 10165, 0xD0001FC6},
    {"EPALACE.DAT", 13876, 0x2D059E03},  {"FAT.DAT", 6521, 0x955CE8C6},      {"GUARD.DAT", 6950, 0x594674D6},
    {"GUARD1.DAT", 117, 0x4C32B5A2},     {"GUARD2.DAT", 117, 0xA5B5DE91},    {"IBM_SND1.DAT", 3684, 0xA5BCB241},
    {"IBM_SND2.DAT", 3784, 0x79DE3DCB},  {"KID.DAT", 37149, 0x90E5EDB6},     {"LEVELS.DAT", 37031, 0xDD46EEFC},
    {"MIDISND1.DAT", 9368, 0x258D38A5},  {"MIDISND2.DAT", 18408, 0x7B6CED71}, {"PRINCE.DAT", 3278, 0x31793851},
    {"PRINCE.EXE", 123335, 0x15F474BB},  {"PV.DAT", 25829, 0x772E7706},      {"SHADOW.DAT", 4715, 0xD886B145},
    {"SKEL.DAT", 3864, 0x12DF3C20},      {"TITLE.DAT", 51924, 0xC20F5020},   {"VDUNGEON.DAT", 14220, 0x80A8CABA},
    {"VIZIER.DAT", 6111, 0x6010D5CA},    {"VPALACE.DAT", 14226, 0xE0A66994},
};

// The file of the folder with that name, whatever its letter case (the DOS
// names are capitals; a copy may have them in small letters); empty if none
std::filesystem::path findFile(const std::filesystem::path& folder, const char* name)
{
    std::error_code error;
    const std::filesystem::path exact = folder / name;
    if (std::filesystem::is_regular_file(exact, error))
        return exact;
    std::string wanted = name;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        std::string found = it->path().filename().u8string();
        if (found.size() != wanted.size())
            continue;
        bool same = true;
        for (size_t i = 0; i < found.size() && same; ++i)
            same = std::toupper(static_cast<unsigned char>(found[i])) == static_cast<unsigned char>(wanted[i]);
        if (same)
            return it->path();
    }
    return {};
}

bool readFile(const std::filesystem::path& path, std::string& bytes)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
        return false;
    bytes.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return true;
}

bool matches(const std::string& bytes, const KnownFile& known)
{
    return bytes.size() == known.size &&
           util::crc32(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()) == known.crc;
}

// The entry of PRINCE.EXE in a table
template <size_t N>
const KnownFile& exeOf(const KnownFile (&table)[N])
{
    for (const KnownFile& file : table)
        if (std::string(file.name) == "PRINCE.EXE")
            return file;
    return table[0];
}

} // namespace

FolderCheck checkDosFolder(const std::string& folder)
{
    FolderCheck check;
    const std::filesystem::path base = std::filesystem::u8path(folder);
    std::string bytes;
    const std::filesystem::path exe = findFile(base, "PRINCE.EXE");
    if (folder.empty() || exe.empty() || !readFile(exe, bytes))
        return check;
    const KnownFile* table = nullptr;
    size_t count = 0;
    if (matches(bytes, exeOf(kDos13))) {
        check.edition = Edition::Dos13;
        table = kDos13;
        count = std::size(kDos13);
    } else if (matches(bytes, exeOf(kDos10))) {
        check.edition = Edition::Dos10;
        table = kDos10;
        count = std::size(kDos10);
    } else if (matches(bytes, exeOf(kDos10Es))) {
        check.edition = Edition::Dos10Es;
        table = kDos10Es;
        count = std::size(kDos10Es);
    } else {
        // Another PRINCE.EXE: its other files compared with the 1.3's
        check.edition = Edition::Unknown;
        table = kDos13;
        count = std::size(kDos13);
    }
    for (size_t i = 0; i < count; ++i) {
        const std::filesystem::path path = findFile(base, table[i].name);
        if (path.empty() || !readFile(path, bytes))
            check.missing.push_back(table[i].name);
        else if (!matches(bytes, table[i]))
            check.different.push_back(table[i].name);
    }
    return check;
}
