"""Lists the resources of Prince of Persia 2's .DAT files (DOS 1.1), checks
their sums, and exports their pictures (SHAP) to PNG.

Usage:
    python tools/pop2dat.py <game folder or .DAT file>             list
    python tools/pop2dat.py <file.DAT> --export <folder> [--palette <PALT or SHPL id>]

Format (docs/FORMATOS.md, "Prince of Persia 2"):
    header    u32 offset of the table, u16 size of the table
    table     u16 count of kinds, then for each: 4 letters (written backwards:
              "TLAP" is PALT) and u16 where its list starts (from the table)
    list      u16 count, then 11 bytes each: u16 id, u32 offset, u16 size,
              3 bytes of flags
    resource  at its offset: 1 checksum byte, then `size` bytes; all of them
              add up to 0xFF (mod 256), as in the first game
Pictures (SHAP): u16 height, u16 width, u16 flags, then the data; see
decode_shape. Nothing is written but the PNG files.
"""

import argparse
import struct
import sys
import zlib
from pathlib import Path


def read_dat(path):
    """{kind: [(id, size, flags, checksum_ok, data)]} of a .DAT file."""
    data = path.read_bytes()
    kinds = {}
    if len(data) < 6:
        return kinds
    table_offset, table_size = struct.unpack_from("<IH", data, 0)
    if table_offset + table_size != len(data):
        return kinds   # not an archive (CONFIG.DAT, SETUP.DAT: the setup's choices)
    table = data[table_offset:table_offset + table_size]
    for k in range(struct.unpack_from("<H", table, 0)[0]):
        kind = table[2 + k * 6:6 + k * 6][::-1].decode("latin-1")
        at = struct.unpack_from("<H", table, 6 + k * 6)[0]
        entries = []
        for n in range(struct.unpack_from("<H", table, at)[0]):
            e = at + 2 + n * 11
            res_id, offset, size = struct.unpack_from("<HIH", table, e)
            ok = sum(data[offset:offset + 1 + size]) & 0xFF == 0xFF
            entries.append((res_id, size, table[e + 8:e + 11].hex(), ok, data[offset + 1:offset + 1 + size]))
        kinds[kind] = entries
    return kinds


def lzg(src, i, size):
    """LZG (2129:77ce): 1 KB window from 0x3BE, mask bits lowest first, 1 a
    byte as it is, 0 two bytes copying 3-66 bytes. The bytes and where the
    source ends."""
    window = bytearray(0x400)
    pos = 0x400 - 0x42
    out = bytearray()
    while len(out) < size:
        mask = src[i]
        i += 1
        for bit in range(8):
            if len(out) >= size:
                break
            if mask >> bit & 1:
                out.append(src[i])
                window[pos] = src[i]
                pos = (pos + 1) & 0x3FF
                i += 1
            else:
                b0, b1 = src[i], src[i + 1]
                i += 2
                start = ((b0 << 8) | b1) & 0x3FF
                for _ in range((b0 >> 2) + 3):
                    if len(out) >= size:
                        break
                    value = window[start]
                    start = (start + 1) & 0x3FF
                    out.append(value)
                    window[pos] = value
                    pos = (pos + 1) & 0x3FF
    return out, i


def rle(src, i, size):
    """RLE (2129:7620): a signed count; negative, the next byte that many
    times; else count+1 bytes as they are."""
    out = bytearray()
    while len(out) < size:
        count = struct.unpack_from("b", src, i)[0]
        i += 1
        if count < 0:
            out += bytes([src[i]]) * -count
            i += 1
        else:
            # At `size` it stops even inside a run: the next band starts there
            take = min(count + 1, size - len(out))
            out += src[i:i + take]
            i += take
    return out[:size], i


def unpack(method, src, i, rows, stride):
    """A band of `rows` rows (methods 2 and 4: column by column)."""
    size = rows * stride
    if method == 0:
        return bytearray(src[i:i + size]), i + size
    out, end = (rle if method in (1, 2) else lzg)(src, i, size)
    if method in (2, 4):
        rows_first = bytearray(size)
        for k in range(size):
            rows_first[(k % rows) * stride + k // rows] = out[k]
        out = rows_first
    return out, end


def decode_shape(data):
    """(width, height, depth, pixels: one value a pixel; 8 bits: 0 is
    transparent) of a SHAP, as 2129:0b28 and 2129:0ed4 unpack it."""
    height, width, flags = struct.unpack_from("<HHH", data, 0)
    depth = ((flags >> 12) & 7) + 1 if flags & 0x8000 else 1
    method = (flags >> 8) & 0xF
    stride = (depth * width + 7) // 8
    pixels = bytearray()
    if flags & 0x7F == 0:
        # Bands of rows unpacked one after the other
        limit = 0xFA64 if width * height < 0xFA65 else 0xE380
        per_band = max(1, min(height, limit // max(1, width)))
        i, left, raw = 6, height, bytearray()
        while left > 0:
            rows = min(per_band, left)
            band, i = unpack(method, data, i, rows, stride)
            raw += band
            left -= rows
        for y in range(height):
            row = raw[y * stride:(y + 1) * stride]
            for x in range(width):
                bit = x * depth
                pixels.append((row[bit // 8] >> (8 - depth - bit % 8)) & ((1 << depth) - 1))
        return width, height, depth, pixels
    # 256 colours: bands, each a u16 size and its bytes packed; once
    # unpacked, each row a u16 and runs (2129:122c)
    if depth != 8:
        raise ValueError(f"flags {flags:04x}: not 256 colours")
    per_band = max(1, min(height, 0xE37E // ((width + 1) * 2)))
    i, left, rows_data = 6, height, bytearray()
    while left > 0:
        size = struct.unpack_from("<H", data, i)[0]
        band, i = unpack(method, data, i + 2, 1, size)
        rows_data += band
        left -= per_band
    i = 0
    for _ in range(height):
        i += 2
        row = bytearray()
        while len(row) < width:
            code = rows_data[i]
            count = (code & 0x7F) + 1
            if code & 0x80:
                row += bytes([rows_data[i + 1]]) * count
                i += 2
            else:
                row += rows_data[i + 1:i + 1 + count]
                i += 1 + count
        pixels += row[:width]
    return width, height, depth, pixels


def write_png(path, width, height, rgba):
    rows = b"".join(b"\0" + bytes(rgba[y * width * 4:(y + 1) * width * 4]) for y in range(height))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")
    path.write_bytes(png)


def palette_of(kinds, wanted):
    """256 colours (0-255) from a PALT, or a SHPL's (its colours from 1)."""
    colours = [(0, 0, 0)] * 256
    for res_id, _, _, _, data in kinds.get("PALT", []):
        if wanted is None or res_id == wanted:
            for k in range(len(data) // 3):
                colours[k] = tuple(min(255, c * 255 // 63) for c in data[k * 3:k * 3 + 3])
            return colours
    for res_id, _, _, _, data in kinds.get("SHPL", []):
        if wanted is None or res_id == wanted:
            for k in range((len(data) - 10) // 3):
                colours[k + 1] = tuple(min(255, c * 255 // 63) for c in data[10 + k * 3:13 + k * 3])
            return colours
    return [(v, v, v) for v in range(256)]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("path")
    parser.add_argument("--export")
    parser.add_argument("--palette", type=int)
    args = parser.parse_args()
    path = Path(args.path)
    files = sorted(path.glob("*.DAT")) if path.is_dir() else [path]
    bad = 0
    for file in files:
        kinds = read_dat(file)
        if not kinds:
            continue
        if not args.export:
            print(file.name)
            for kind, entries in kinds.items():
                ids = [e[0] for e in entries]
                wrong = sum(1 for e in entries if not e[3])
                bad += wrong
                print(f"  {kind!r:8} {len(entries):4}  ids {min(ids)}-{max(ids)}"
                      f"{f'  {wrong} with a wrong sum' if wrong else ''}")
            continue
        out = Path(args.export)
        out.mkdir(parents=True, exist_ok=True)
        colours = palette_of(kinds, args.palette)
        for res_id, _, _, _, data in kinds.get("SHAP", []):
            if len(data) < 6:
                continue   # an empty picture (2 bytes)
            width, height, depth, pixels = decode_shape(data)
            rgba = bytearray()
            for value in pixels:
                rgba += bytes(colours[value]) + (b"\0" if value == 0 else b"\xff")
            write_png(out / f"{file.stem}_{res_id}.png", width, height, rgba)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
