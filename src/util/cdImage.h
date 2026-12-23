#pragma once

// Reading the image of a CD: the files of its data track (ISO 9660) and its
// audio tracks. The image may be described by a .cue (one file for the whole
// disc, or a file for each track: .bin, or .wav for the audio ones), a
// CloneCD .ccd (with its .img), or be an .iso alone (the data track only: no
// audio). The data track must be the first; its sectors raw (2352 bytes) or
// plain (2048). The image is only read, a sector at a time (it is hundreds
// of MB).

#include <cstdint>
#include <string>
#include <vector>

namespace util {

// A track of the disc: where its sectors are (from its index 1 to the
// next track's, or to its file's end)
struct CdTrack {
    int number = 0;
    bool audio = false;
    std::string file;      // the file that holds it (UTF-8)
    uint64_t start = 0;    // the byte of that file where its sector 0 is (a .wav's sound)
    uint32_t first = 0;    // its first sector, counted from `start`
    uint32_t count = 0;
};

// An audio sector: 588 stereo frames of 16 bits (little-endian) at 44,100 Hz
constexpr int kCdAudioSectorBytes = 2352;
constexpr int kCdAudioSectorFrames = 588;
constexpr int kCdAudioRate = 44100;

class CdImage {
public:
    // Opens the image described by that .cue or .ccd, or that .iso (UTF-8),
    // and reads the data track's folders. False, with a reason in `error`,
    // if it is not such an image.
    bool open(const std::string& sheetPath, std::string& error);

    // The data track's file at that path ("MAIN.COM", "FOLDER/FILE.DAT";
    // any case) into `data`. False if there is none or it cannot be read.
    bool readFile(const std::string& path, std::vector<uint8_t>& data) const;

    // The disc's tracks, by number (empty if the image has no list of them:
    // an .iso); the audio ones read at byte start + (first + n) * 2352 of
    // their file
    const std::vector<CdTrack>& tracks() const { return tracks_; }
    // It has at least one audio track to play
    bool hasAudio() const;

private:
    struct Entry {
        std::string path;   // in capitals, folders separated by '/'
        uint32_t sector = 0;
        uint32_t size = 0;
    };
    bool readSectors(uint32_t first, uint32_t size, std::vector<uint8_t>& data) const;
    bool readFolder(uint32_t sector, uint32_t size, const std::string& prefix, int depth);

    std::string dataPath_;    // the file of the data track
    int sectorSize_ = 2352;   // bytes of a sector in it
    int dataOffset_ = 16;     // where its 2048 bytes of data start
    std::vector<Entry> files_;
    std::vector<CdTrack> tracks_;
};

// The images of CDs in a folder (UTF-8 paths): the .cue and .ccd files, then
// the .iso ones, each by name
std::vector<std::string> findCdSheets(const std::string& folder);

} // namespace util
