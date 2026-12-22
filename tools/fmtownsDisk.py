"""Lists or extracts the files of PRI1.DAT, the FM Towns version's "GAME
DISK": the image of a 1.2 MB floppy (1232 sectors of 1024 bytes) with a
file system of its own (see docs/POP1_FMTOWNS.md):

    sector 0      the boot code ("GAME DISK")
    sectors 1-3   the chain table: a 16-bit word per sector, the next sector
                  of its file; 0xfc00 + n ends the file, with n bytes used in
                  that last sector
    sectors 4-5   the directory: 16 bytes per file (name 8, extension 3,
                  3 bytes of date or time, first sector 2); 0xff: free

    python tools/fmtownsDisk.py <PRI1.DAT>                 list the files
    python tools/fmtownsDisk.py <PRI1.DAT> <out folder>    extract them
"""
import os
import struct
import sys

SECTOR = 1024
END = 0xfc00


def files(disk):
    """(name, first sector, size, data) of every file, in the directory's order"""
    table = disk[SECTOR:4 * SECTOR]

    def next_of(n):
        return struct.unpack_from('<H', table, 2 * n)[0]

    out = []
    for at in range(4 * SECTOR, 6 * SECTOR, 16):
        entry = disk[at:at + 16]
        if entry[0] in (0x00, 0xff):
            continue
        name = entry[:8].decode('ascii').strip() + '.' + entry[8:11].decode('ascii').strip()
        first = struct.unpack_from('<H', entry, 14)[0]
        chain = [first]
        while next_of(chain[-1]) < END:
            chain.append(next_of(chain[-1]))
            if len(chain) > len(disk) // SECTOR:
                sys.exit('%s: the chain does not end' % name)
        used = next_of(chain[-1]) - END
        data = b''.join(disk[n * SECTOR:(n + 1) * SECTOR] for n in chain)
        data = data[:(len(chain) - 1) * SECTOR + used]
        out.append((name, first, len(data), data))
    return out


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    disk = open(sys.argv[1], 'rb').read()
    listing = files(disk)
    if len(sys.argv) == 2:
        for name, first, size, _ in listing:
            print('%8d  %-13s sector %d' % (size, name, first))
        return
    os.makedirs(sys.argv[2], exist_ok=True)
    for name, _, _, data in listing:
        with open(os.path.join(sys.argv[2], name), 'wb') as f:
            f.write(data)
    print(len(listing), 'files in', sys.argv[2])


if __name__ == '__main__':
    main()
