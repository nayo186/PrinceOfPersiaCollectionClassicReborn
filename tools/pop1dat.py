"""Lists the resources inside the .DAT files of Prince of Persia (DOS 1.3).

Usage:
    python tools/pop1dat.py <game folder or .DAT file> [--verbose]

Format (docs/FORMATOS.md):
    header   u32 offset of the table, u16 size of the table
    table    u16 count, then count entries of (u16 id, u32 offset, u16 size)
    resource at its offset: 1 checksum byte, then `size` bytes of data;
             all bytes of data plus the checksum byte add up to 0xFF (mod 256)
All numbers are little-endian. Nothing is written: the tool only reads.
"""

import struct
import sys
from pathlib import Path


def read_dat(path):
    """Returns the list of (id, offset, size, checksum_ok) of a .DAT file."""
    data = path.read_bytes()
    table_offset, table_size = struct.unpack_from("<IH", data, 0)
    count = struct.unpack_from("<H", data, table_offset)[0]
    if 2 + count * 8 != table_size:
        raise ValueError(f"{path.name}: table of {count} entries does not fill {table_size} bytes")
    entries = []
    for i in range(count):
        res_id, offset, size = struct.unpack_from("<HIH", data, table_offset + 2 + i * 8)
        total = sum(data[offset:offset + 1 + size]) & 0xFF
        entries.append((res_id, offset, size, total == 0xFF))
    return entries


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 1
    target = Path(sys.argv[1])
    verbose = "--verbose" in sys.argv
    files = sorted(target.glob("*.DAT")) if target.is_dir() else [target]
    for path in files:
        try:
            entries = read_dat(path)
        except (ValueError, struct.error) as error:
            print(f"{path.name:14} not in the usual format ({error})")
            continue
        bad = sum(1 for e in entries if not e[3])
        ids = [e[0] for e in entries]
        id_range = f"{min(ids)}-{max(ids)}" if ids else "-"
        print(f"{path.name:14} {len(entries):4} resources, ids {id_range:11} bad checksums: {bad}")
        if verbose:
            for res_id, offset, size, ok in entries:
                print(f"    id {res_id:5}  offset {offset:6}  size {size:6}  {'ok' if ok else 'BAD'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
