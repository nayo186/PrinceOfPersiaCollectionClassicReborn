// Reading the image of a CD (see cdImage.h)

#include "util/cdImage.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace util {

namespace {
constexpr uint32_t kDataBytes = 2048;
constexpr uint32_t kVolumeSector = 16;   // ISO 9660: the primary volume descriptor
constexpr int kMostDepth = 8;            // folders inside folders, at most

std::string upper(std::string text)
{
    for (char& c : text)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

std::string lower(std::string text)
{
    for (char& c : text)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

// The bytes of a file (0 if it is not there)
uint64_t fileBytes(const std::filesystem::path& file)
{
    std::error_code error;
    const uint64_t bytes = std::filesystem::file_size(file, error);
    return error ? 0 : bytes;
}

// Where a .wav's sound starts and how many bytes it has, if it is CD sound
// (PCM, 2 channels of 16 bits at 44,100 Hz); false if it is not
bool waveSound(const std::filesystem::path& file, uint64_t& start, uint64_t& bytes)
{
    std::ifstream in(file, std::ios::binary);
    uint8_t head[12] = {};
    if (!in.read(reinterpret_cast<char*>(head), sizeof head) || std::string(head, head + 4) != "RIFF" ||
        std::string(head + 8, head + 12) != "WAVE")
        return false;
    bool cdSound = false;
    uint8_t chunk[8];
    while (in.read(reinterpret_cast<char*>(chunk), sizeof chunk)) {
        const std::string id(chunk, chunk + 4);
        const uint32_t size = uint32_t(chunk[4]) | uint32_t(chunk[5]) << 8 | uint32_t(chunk[6]) << 16 |
                              uint32_t(chunk[7]) << 24;
        const std::streamoff at = in.tellg();
        if (id == "fmt " && size >= 16) {
            uint8_t format[16];
            if (!in.read(reinterpret_cast<char*>(format), sizeof format))
                return false;
            const uint32_t rate = uint32_t(format[4]) | uint32_t(format[5]) << 8 | uint32_t(format[6]) << 16 |
                                  uint32_t(format[7]) << 24;
            cdSound = format[0] == 1 && format[1] == 0 && format[2] == 2 && format[3] == 0 &&
                      rate == uint32_t(kCdAudioRate) && format[14] == 16 && format[15] == 0;
        } else if (id == "data") {
            start = uint64_t(at);
            bytes = size;
            return cdSound;
        }
        in.seekg(at + std::streamoff(size) + std::streamoff(size & 1));
    }
    return false;
}

// Sets each track's count: up to the next track of the same file, or to its
// file's end (`ends`: that file's sectors, for each track)
void countSectors(std::vector<CdTrack>& tracks, const std::vector<uint32_t>& ends)
{
    for (size_t k = 0; k < tracks.size(); ++k) {
        const bool nextInFile = k + 1 < tracks.size() && tracks[k + 1].file == tracks[k].file;
        const uint32_t end = nextInFile ? tracks[k + 1].first : ends[k];
        tracks[k].count = end > tracks[k].first ? end - tracks[k].first : 0;
    }
}

// The tracks a .cue lists: FILE "name" BINARY (or WAVE), then its tracks
// (TRACK n AUDIO, INDEX 01 mm:ss:ff, also written INDEX 1), each counted from
// the start of its file. A file that cannot be played (missing, another kind
// of sound) leaves its audio tracks without sectors.
std::vector<CdTrack> tracksOfCue(const std::filesystem::path& sheet)
{
    std::vector<CdTrack> tracks;
    std::vector<uint32_t> ends;
    std::ifstream in(sheet);
    std::string line, file;
    uint64_t start = 0;
    uint32_t end = 0;   // the current file's sectors (0 if it cannot be played)
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const std::string word = upper(line);
        const size_t at = word.find_first_not_of(" \t");
        if (at == std::string::npos)
            continue;
        if (word.compare(at, 5, "FILE ") == 0) {
            const size_t open = line.find('"', at);
            const size_t close = open == std::string::npos ? open : line.find('"', open + 1);
            std::string name, kind;
            if (close != std::string::npos) {
                name = line.substr(open + 1, close - open - 1);
                kind = word.substr(close + 1);
            } else {
                // FILE name BINARY, without quotes
                std::string rest = line.substr(at + 5);
                rest.erase(0, rest.find_first_not_of(" \t"));
                const size_t space = rest.find_first_of(" \t");
                name = rest.substr(0, space);
                kind = space == std::string::npos ? std::string() : upper(rest.substr(space));
            }
            const std::filesystem::path path = sheet.parent_path() / std::filesystem::u8path(name);
            file = path.u8string();
            start = 0;
            end = 0;
            if (kind.find("WAVE") != std::string::npos) {
                uint64_t bytes = 0;
                if (waveSound(path, start, bytes))
                    end = uint32_t(bytes / kCdAudioSectorBytes);
            } else if (kind.find("BINARY") != std::string::npos) {
                end = uint32_t(fileBytes(path) / kCdAudioSectorBytes);
            }
        } else if (word.compare(at, 6, "TRACK ") == 0) {
            CdTrack track;
            track.number = std::atoi(word.c_str() + at + 6);
            track.audio = word.find("AUDIO") != std::string::npos;
            track.file = file;
            track.start = start;
            tracks.push_back(track);
            ends.push_back(end);
        } else if (word.compare(at, 6, "INDEX ") == 0 && !tracks.empty()) {
            int index = 0, minutes = 0, seconds = 0, frames = 0;
            if (std::sscanf(word.c_str() + at + 6, "%d %d:%d:%d", &index, &minutes, &seconds, &frames) == 4 &&
                index == 1)
                tracks.back().first = uint32_t((minutes * 60 + seconds) * 75 + frames);
        }
    }
    countSectors(tracks, ends);
    return tracks;
}

// A .ccd's table of contents ([Entry n] with Point 0x01-0x63, Control 4 for
// data, and PLBA), all in its .img
std::vector<CdTrack> tracksOfCcd(const std::filesystem::path& sheet, const std::filesystem::path& image)
{
    std::vector<CdTrack> tracks;
    std::ifstream in(sheet);
    std::string line;
    CdTrack entry;
    entry.file = image.u8string();
    bool entryIsTrack = false;
    auto valueOf = [](const std::string& text) {
        const size_t equals = text.find('=');
        return equals == std::string::npos ? std::string() : text.substr(equals + 1);
    };
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const std::string word = upper(line);
        if (word.compare(0, 6, "[ENTRY") == 0) {
            if (entryIsTrack)
                tracks.push_back(entry);
            entry = CdTrack();
            entry.file = image.u8string();
            entryIsTrack = false;
        } else if (word.compare(0, 6, "POINT=") == 0) {
            const long point = std::strtol(valueOf(word).c_str(), nullptr, 0);
            entryIsTrack = point >= 1 && point <= 99;
            entry.number = int(point);
        } else if (word.compare(0, 8, "CONTROL=") == 0) {
            entry.audio = (std::strtol(valueOf(word).c_str(), nullptr, 0) & 4) == 0;
        } else if (word.compare(0, 5, "PLBA=") == 0) {
            entry.first = uint32_t(std::max(0L, std::strtol(valueOf(word).c_str(), nullptr, 10)));
        } else if (word.compare(0, 1, "[") == 0 && entryIsTrack) {
            tracks.push_back(entry);
            entryIsTrack = false;
        }
    }
    if (entryIsTrack)
        tracks.push_back(entry);
    std::sort(tracks.begin(), tracks.end(), [](const CdTrack& a, const CdTrack& b) { return a.number < b.number; });
    countSectors(tracks, std::vector<uint32_t>(tracks.size(), uint32_t(fileBytes(image) / kCdAudioSectorBytes)));
    return tracks;
}

uint32_t word32(const uint8_t* at)
{
    return uint32_t(at[0]) | uint32_t(at[1]) << 8 | uint32_t(at[2]) << 16 | uint32_t(at[3]) << 24;
}
} // namespace

bool CdImage::open(const std::string& sheetPath, std::string& error)
{
    files_.clear();
    tracks_.clear();
    const std::filesystem::path sheet = std::filesystem::u8path(sheetPath);
    const std::string extension = lower(sheet.extension().u8string());
    if (extension == ".iso") {
        dataPath_ = sheetPath;
    } else if (extension == ".ccd") {
        std::filesystem::path image = sheet;
        image.replace_extension(".img");
        dataPath_ = image.u8string();
        tracks_ = tracksOfCcd(sheet, image);
    } else {
        tracks_ = tracksOfCue(sheet);
        std::sort(tracks_.begin(), tracks_.end(),
                  [](const CdTrack& a, const CdTrack& b) { return a.number < b.number; });
        if (tracks_.empty() || tracks_[0].audio) {
            error = sheetPath + " lists no data track first";
            return false;
        }
        dataPath_ = tracks_[0].file;
    }
    std::error_code fileError;
    if (dataPath_.empty() || !std::filesystem::is_regular_file(std::filesystem::u8path(dataPath_), fileError)) {
        error = "The CD's image named by " + sheetPath + " is missing";
        return false;
    }
    // Raw sectors start with the sync bytes 00 FF x10 00; plain ones, data
    std::ifstream in(std::filesystem::u8path(dataPath_), std::ios::binary);
    uint8_t sync[12] = {};
    in.read(reinterpret_cast<char*>(sync), sizeof sync);
    const bool raw = sync[0] == 0 && sync[11] == 0 &&
                     std::all_of(sync + 1, sync + 11, [](uint8_t b) { return b == 0xFF; });
    sectorSize_ = raw ? kCdAudioSectorBytes : int(kDataBytes);
    dataOffset_ = raw ? 16 : 0;
    // A file of plain data sectors holds no sound
    if (!raw) {
        for (CdTrack& track : tracks_)
            if (track.file == dataPath_)
                track.count = track.audio ? 0 : track.count;
    }
    std::vector<uint8_t> volume;
    if (!readSectors(kVolumeSector, kDataBytes, volume) || volume[0] != 1 ||
        std::string(volume.begin() + 1, volume.begin() + 6) != "CD001") {
        error = dataPath_ + " has no data track (ISO 9660) first";
        return false;
    }
    // The root folder's record, at byte 156
    const uint8_t* root = volume.data() + 156;
    if (!readFolder(word32(root + 2), word32(root + 10), "", 0)) {
        error = dataPath_ + ": its folders cannot be read";
        return false;
    }
    return true;
}

bool CdImage::hasAudio() const
{
    return std::any_of(tracks_.begin(), tracks_.end(), [](const CdTrack& t) { return t.audio && t.count > 0; });
}

bool CdImage::readSectors(uint32_t first, uint32_t size, std::vector<uint8_t>& data) const
{
    std::ifstream in(std::filesystem::u8path(dataPath_), std::ios::binary);
    if (!in)
        return false;
    data.assign(size, 0);
    for (uint32_t done = 0, sector = first; done < size; ++sector) {
        const uint32_t part = std::min(kDataBytes, size - done);
        in.seekg(std::streamoff(sector) * sectorSize_ + dataOffset_);
        if (!in.read(reinterpret_cast<char*>(data.data() + done), part))
            return false;
        done += part;
    }
    return true;
}

bool CdImage::readFolder(uint32_t sector, uint32_t size, const std::string& prefix, int depth)
{
    std::vector<uint8_t> folder;
    if (depth > kMostDepth || !readSectors(sector, size, folder))
        return false;
    for (size_t at = 0; at < folder.size();) {
        const uint8_t length = folder[at];
        if (length == 0) {
            // the rest of this sector holds no record
            at = (at / kDataBytes + 1) * kDataBytes;
            continue;
        }
        if (length < 34 || at + length > folder.size())
            return false;
        const uint8_t* record = folder.data() + at;
        at += length;
        const uint8_t nameLength = record[32];
        if (33u + nameLength > length)
            return false;
        std::string name(reinterpret_cast<const char*>(record + 33), nameLength);
        if (name == std::string(1, '\0') || name == "\x01")
            continue;   // the folder itself and its parent
        name = upper(name.substr(0, name.find(';')));
        if (record[25] & 2) {
            if (!readFolder(word32(record + 2), word32(record + 10), prefix + name + "/", depth + 1))
                return false;
        } else {
            files_.push_back({prefix + name, word32(record + 2), word32(record + 10)});
        }
    }
    return true;
}

bool CdImage::readFile(const std::string& path, std::vector<uint8_t>& data) const
{
    const std::string wanted = upper(path);
    for (const Entry& entry : files_)
        if (entry.path == wanted)
            return readSectors(entry.sector, entry.size, data);
    return false;
}

std::vector<std::string> findCdSheets(const std::string& folder)
{
    std::vector<std::string> found, isos;
    if (folder.empty())
        return found;
    std::error_code error;
    for (std::filesystem::directory_iterator it(std::filesystem::u8path(folder), error), end; !error && it != end;
         it.increment(error)) {
        const std::string extension = lower(it->path().extension().u8string());
        if (extension == ".cue" || extension == ".ccd")
            found.push_back(it->path().u8string());
        else if (extension == ".iso")
            isos.push_back(it->path().u8string());
    }
    std::sort(found.begin(), found.end());
    std::sort(isos.begin(), isos.end());
    found.insert(found.end(), isos.begin(), isos.end());
    return found;
}

} // namespace util
