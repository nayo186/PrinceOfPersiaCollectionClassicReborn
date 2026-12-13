"""Reads the initialized data of PRINCE.EXE (DOS 1.3) by its offset in the
data segment (DS:xxxx, as Ghidra and docs/PRINCE_EXE.md give it).

Usage:
    python tools/princeExe.py <PRINCE.EXE> <DS offset> <count> [b|sb|w|sw]
b = bytes (default), sb = signed bytes, w = 16-bit words, sw = signed 16-bit words.
"""

import struct
import sys
from pathlib import Path

# DGROUP is segment 2ba3 as Ghidra loads the program (at 1000): 1ba3 paragraphs
# into the program's image, which starts after the 0x940-byte header
DGROUP_FILE_OFFSET = 0x1BA3 * 16 + 0x940
# From DS:3650 on the data are not in the file (uninitialized, set at run time)
INITIALIZED_END = 0x3650


def ds_bytes(exe_path, offset, count):
    """Returns `count` bytes of the data segment from DS:`offset`."""
    if offset + count > INITIALIZED_END:
        raise ValueError(f"DS:{offset:x}+{count} is not initialized in the file")
    data = Path(exe_path).read_bytes()
    start = DGROUP_FILE_OFFSET + offset
    return data[start:start + count]


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        return 1
    offset = int(sys.argv[2], 16)
    count = int(sys.argv[3], 0)
    kind = sys.argv[4] if len(sys.argv) > 4 else "b"
    size = {"b": 1, "sb": 1, "w": 2, "sw": 2}[kind]
    raw = ds_bytes(sys.argv[1], offset, count * size)
    fmt = {"b": "B", "sb": "b", "w": "H", "sw": "h"}[kind]
    values = struct.unpack(f"<{count}{fmt}", raw)
    print(" ".join(str(v) for v in values))
    return 0


if __name__ == "__main__":
    sys.exit(main())
