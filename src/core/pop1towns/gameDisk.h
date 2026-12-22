#pragma once

// PRI1.DAT, the "GAME DISK" inside the FM Towns CD: the image of a 1.2 MB
// floppy (1232 sectors of 1024 bytes) with a file system of its own (see
// docs/POP1_FMTOWNS.md):
//   sector 0      the boot code
//   sectors 1-3   the chain table: a 16-bit word a sector, the next sector of
//                 its file; 0xfc00 + n ends the file, n bytes used in that one
//   sectors 4-5   the folder: 16 bytes a file (name 8, extension 3, 3 bytes of
//                 date, first sector 2); 0x00 or 0xff, a free entry

#include <cstdint>
#include <string>
#include <vector>

namespace pop1towns {

class GameDisk {
public:
    // Keeps the disk's bytes. False if they are not such a disk.
    bool load(std::vector<uint8_t> image);

    // The file of that name ("TITLE.DAT", any case) into `data`. False if
    // there is none or its chain is broken.
    bool readFile(const std::string& name, std::vector<uint8_t>& data) const;

private:
    std::vector<uint8_t> image_;
};

} // namespace pop1towns
