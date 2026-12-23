"""Unpacks the overlays of Prince of Persia 2's PRINCE.EXE (DOS 1.1), for
Ghidra: writes a copy of the .EXE where every overlay is stored as plain
bytes, so that tools/ghidra/DosOverlays.java can load them.

Usage:
    python tools/pop2exe.py <PRINCE.EXE> <output .EXE> [--table 220e:0b17]

The program keeps 16 overlays after its image (docs/POP2_EXE.md); the ones
with flag 0x20 (byte 7 of their entry) are compressed. They are unpacked by
running the game's own unpacker (32f2:1296 of the image) in an x86 emulator
(the Python package unicorn), with the file read through INT 21h as the game
does: so the result is exactly what the game puts in memory. Only for study:
the engine never runs code of the game.

Nothing of the game's folder is written: give an output outside it.
"""
import argparse
import struct
import sys

from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_INTR, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_AH, UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_CS,
                               UC_X86_REG_DS, UC_X86_REG_DX, UC_X86_REG_ES, UC_X86_REG_FLAGS, UC_X86_REG_IP,
                               UC_X86_REG_SP, UC_X86_REG_SS)

IMAGE = 0x1000            # where the image is put (segment)
UNPACKER = (0x22F2, 0x1296)   # the unpacker, from the image's start
DEST = 0x8000             # where an overlay is unpacked (segment)
STACK = 0x9000
STOP = (0x0F00, 0x0000)   # return address of the call: the end


def word(data, at):
    return struct.unpack_from("<H", data, at)[0]


def load_image(exe):
    """The program's image with its relocations applied for segment IMAGE."""
    pages, last = word(exe, 4), word(exe, 2)
    size = (pages - 1) * 512 + last if last else pages * 512
    header = word(exe, 8) * 16
    image = bytearray(exe[header:size])
    count, table = word(exe, 6), word(exe, 24)
    for k in range(count):
        offset, segment = struct.unpack_from("<HH", exe, table + k * 4)
        at = segment * 16 + offset
        struct.pack_into("<H", image, at, (word(image, at) + IMAGE) & 0xFFFF)
    return bytes(image)


def unpack(exe, image, file_at, paragraphs):
    """The bytes of a compressed overlay that starts at file_at, as the game
    unpacks them into `paragraphs` paragraphs of memory."""
    emu = Uc(UC_ARCH_X86, UC_MODE_16)
    emu.mem_map(0, 0x100000)
    emu.mem_write(IMAGE * 16, image)
    position = [file_at]

    def interrupt(uc, number, _):
        if number != 0x21:
            return
        ah = uc.reg_read(UC_X86_REG_AH)
        if ah == 0x3F:   # read CX bytes into DS:DX
            count = uc.reg_read(UC_X86_REG_CX)
            data = exe[position[0]:position[0] + count]
            position[0] += len(data)
            uc.mem_write(uc.reg_read(UC_X86_REG_DS) * 16 + uc.reg_read(UC_X86_REG_DX), data)
            uc.reg_write(UC_X86_REG_AX, len(data))
        elif ah == 0x42:  # seek: not expected while unpacking
            raise RuntimeError("seek while unpacking")
        uc.reg_write(UC_X86_REG_FLAGS, uc.reg_read(UC_X86_REG_FLAGS) & ~1)   # no error

    emu.hook_add(UC_HOOK_INTR, interrupt)
    # far call UNPACKER(destination segment, its paragraphs, file handle)
    sp = 0xFFF0
    for value in (5, paragraphs, DEST, STOP[0], STOP[1]):
        sp -= 2
        emu.mem_write(STACK * 16 + sp, struct.pack("<H", value))
    emu.reg_write(UC_X86_REG_SS, STACK)
    emu.reg_write(UC_X86_REG_SP, sp)
    emu.reg_write(UC_X86_REG_DS, STACK)
    emu.reg_write(UC_X86_REG_ES, STACK)
    start = (IMAGE + UNPACKER[0]) * 16 + UNPACKER[1]
    emu.reg_write(UC_X86_REG_CS, IMAGE + UNPACKER[0])
    emu.reg_write(UC_X86_REG_IP, UNPACKER[1])
    emu.emu_start(start, STOP[0] * 16 + STOP[1], count=200_000_000)
    if emu.reg_read(UC_X86_REG_AX) != 0:
        raise RuntimeError(f"the unpacker failed: {emu.reg_read(UC_X86_REG_AX):04x}")
    return bytes(emu.mem_read(DEST * 16, paragraphs * 16))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("exe")
    parser.add_argument("output")
    parser.add_argument("--table", default="220e:0b17", help="the overlay table's count, from the image's start")
    args = parser.parse_args()
    exe = open(args.exe, "rb").read()
    image = load_image(exe)
    header = word(exe, 8) * 16
    segment, offset = (int(part, 16) for part in args.table.split(":"))
    table = header + segment * 16 + offset
    count = word(exe, table)
    tail = bytearray()
    pages, last = word(exe, 4), word(exe, 2)
    end = (pages - 1) * 512 + last if last else pages * 512
    place = (end + 15) // 16 * 16
    out_entries = []
    for n in range(count):
        e = table + 4 + n * 18
        load, _, file_paras, flags, memory, relocations, _, _, file_size = struct.unpack_from("<9H", exe, e)
        at = file_paras * 16
        relocation_bytes = (relocations * 4 + 15) // 16 * 16
        data = exe[at + relocation_bytes:at + file_size * 16 + relocation_bytes]
        if flags & 0x2000:
            data = unpack(exe, image, at + relocation_bytes, memory)
            flags &= ~0x2000
        piece = exe[at:at + relocation_bytes] + data
        piece += bytes(-len(piece) % 16)
        out_entries.append((n, place // 16, flags, (len(data) + 15) // 16))
        tail += piece
        place += len(piece)
        print(f"overlay {n:2}: segment {load:04x}, {len(data):6} bytes{' (unpacked)' if len(data) != file_size * 16 else ''}")
    out = bytearray(exe[:end]) + bytes(-end % 16) + tail
    for n, paras, flags, size in out_entries:
        e = table + 4 + n * 18
        struct.pack_into("<H", out, e + 4, paras)
        struct.pack_into("<H", out, e + 6, flags)
        struct.pack_into("<H", out, e + 16, size)
    open(args.output, "wb").write(out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
