#pragma once

// The FM Towns game's user disk (ユーザーディスク): the floppy where it keeps
// the player's name, the ten saved games, the best times and their replays
// (SUBPROG.COM through the BIOS's INT 93h, 2810:2907). Ours is a file in
// UserData: the floppy's first 36 tracks (18 cylinders of two sides, 8
// sectors of 1 KB each, as the game formats it, 2810:2999), always in the
// drive. No file yet: a user disk just made (the game's menu need not make
// it: the player only needs the game's own files); the file is written
// with the first thing kept.

#include <cstdint>
#include <string>
#include <vector>

namespace pop1towns {

class UserDisk {
public:
    static constexpr int kSectorBytes = 0x400;
    static constexpr int kSectors = 8;     // a track's
    static constexpr int kTracks = 0x24;   // as the game formats it
    // INT 93h's error for a sector that is not there (an unformatted disk)
    static constexpr uint8_t kNotFound = 0x10;

    // The disk's file (UserData\pop1towns\userdisk.img)
    void setPath(const std::string& path) { path_ = path; }
    // The first sector of a user disk just made (by the game's menu): what
    // a disk without a file holds there
    void setNewHeader(const std::vector<uint8_t>& sector) { newHeader_ = sector; }
    // INT 93h, AH 5: `count` sectors from cylinder `cylinder`, side `head`,
    // sector `sector` (from 1) into `out`, the next track's after a track's
    // last. 0, or the BIOS's error code
    uint8_t read(int cylinder, int head, int sector, int count, uint8_t* out) const;
    // INT 93h, AH 6: the same sectors written from `in`
    uint8_t write(int cylinder, int head, int sector, int count, const uint8_t* in);

private:
    // The sector's place in the file; -1 if it is past the formatted tracks
    static long place(int cylinder, int head, int sector);
    bool load(std::vector<uint8_t>& image) const;
    bool save(const std::vector<uint8_t>& image);

    std::string path_;
    std::vector<uint8_t> newHeader_;
};

} // namespace pop1towns
