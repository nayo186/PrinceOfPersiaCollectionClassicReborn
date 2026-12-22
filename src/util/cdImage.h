#pragma once

// Reading the image of a CD: the files of its data track (ISO 9660) and its
// audio tracks, from a .cue or a CloneCD .ccd and the image they describe
// (.img, .bin: one file for the whole disc). The data track must be the
// first; its sectors raw (2352 bytes) or plain (2048, then no audio). The
// image is only read, a sector at a time (it is hundreds of MB).

#include <cstdint>
#include <string>
#include <vector>

namespace util {

// A track of the disc: its sectors in the image (from its index 1 to the
// next track's)
struct CdTrack {
    int number = 0;
    bool audio = false;
    uint32_t first = 0;
    uint32_t count = 0;
};

// An audio sector: 588 stereo frames of 16 bits (little-endian) at 44,100 Hz
constexpr int kCdAudioSectorBytes = 2352;
constexpr int kCdAudioSectorFrames = 588;
constexpr int kCdAudioRate = 44100;

class CdImage {
public:
    // Opens the image described by that .cue or .ccd (UTF-8) and reads the
    // data track's folders. False, with a reason in `error`, if it is not
    // such an image.
    bool open(const std::string& sheetPath, std::string& error);

    // The data track's file at that path ("MAIN.COM", "FOLDER/FILE.DAT";
    // any case) into `data`. False if there is none or it cannot be read.
    bool readFile(const std::string& path, std::vector<uint8_t>& data) const;

    // The disc's tracks, by number (empty if the sheet lists none)
    const std::vector<CdTrack>& tracks() const { return tracks_; }
    // The image file (UTF-8), to read audio sectors from: sector n at byte
    // n * 2352 (only when sectorsRaw())
    const std::string& imagePath() const { return imagePath_; }
    bool sectorsRaw() const { return sectorSize_ == kCdAudioSectorBytes; }

private:
    struct Entry {
        std::string path;   // in capitals, folders separated by '/'
        uint32_t sector = 0;
        uint32_t size = 0;
    };
    bool readSectors(uint32_t first, uint32_t size, std::vector<uint8_t>& data) const;
    bool readFolder(uint32_t sector, uint32_t size, const std::string& prefix, int depth);

    std::string imagePath_;
    int sectorSize_ = 2352;   // bytes of a sector in the image
    int dataOffset_ = 16;     // where its 2048 bytes of data start
    std::vector<Entry> files_;
    std::vector<CdTrack> tracks_;
};

// The .cue and .ccd files of a folder (UTF-8 paths), by name
std::vector<std::string> findCdSheets(const std::string& folder);

} // namespace util
