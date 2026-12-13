"""Exports the images of a .DAT file of Prince of Persia (DOS 1.3) to PNG.

Usage:
    python tools/pop1img.py <file.DAT> <palette id> <output folder> [image id...]

The palette is the resource that heads an image set (TITLE.DAT: 40 for the
images 41-45, 50 for 51-55). Images are decoded as PRINCE.EXE does
(docs/FORMATOS.md, docs/PRINCE_EXE.md): 6-byte header, then the data
compressed with one of five methods. Pixels of value 0 are written
transparent in images with a 1-bit depth (masks and texts).
"""

import struct
import sys
import zlib
from pathlib import Path

import pop1dat


def resource(path, wanted):
    """Returns the data of resource `wanted` of a .DAT file (without its checksum byte)."""
    data = path.read_bytes()
    for res_id, offset, size, ok in pop1dat.read_dat(path):
        if res_id == wanted:
            if not ok:
                raise ValueError(f"resource {wanted}: bad checksum")
            return data[offset + 1:offset + 1 + size]
    raise KeyError(f"resource {wanted} not in {path.name}")


def read_palette(data):
    """Image-set header: number of images and 16 colours (VGA, 0-63 each)."""
    n_images = data[0]
    rgb = [tuple(data[4 + i * 3:7 + i * 3]) for i in range(16)]
    return n_images, rgb


def decompress_rle(src, size):
    """RLE (1cc8:75ac): signed count; negative = repeat next byte, else copy count+1 bytes."""
    out = bytearray()
    i = 0
    while len(out) < size:
        count = struct.unpack_from("b", src, i)[0]
        i += 1
        if count < 0:
            out += bytes([src[i]]) * min(-count, size - len(out))
            i += 1
        else:
            n = min(count + 1, size - len(out))
            out += src[i:i + n]
            i += count + 1
    return out


def decompress_lzg(src, size):
    """LZG (1cc8:79c0): 1 KB window starting at 0x3BE; mask bits LSB first, 1 = literal."""
    window = bytearray(0x400)
    pos = 0x400 - 0x42
    out = bytearray()
    i = 0
    while len(out) < size:
        mask = src[i]
        i += 1
        for bit in range(8):
            if len(out) >= size:
                break
            if mask & (1 << bit):
                value = src[i]
                i += 1
                out.append(value)
                window[pos] = value
                pos = (pos + 1) & 0x3ff
            else:
                b0, b1 = src[i], src[i + 1]
                i += 2
                copy_from = ((b0 << 8) | b1) & 0x3ff
                for _ in range((b0 >> 2) + 3):
                    if len(out) >= size:
                        break
                    value = window[copy_from]
                    copy_from = (copy_from + 1) & 0x3ff
                    out.append(value)
                    window[pos] = value
                    pos = (pos + 1) & 0x3ff
    return out


def columns_to_rows(data, height, stride):
    """Methods 2 and 4 (up-down) write column by column: put the bytes in rows."""
    out = bytearray(len(data))
    for k, value in enumerate(data):
        out[(k % height) * stride + k // height] = value
    return out


def decode_image(data):
    """Returns (width, height, depth, pixels) with one pixel value per byte."""
    height, width, flags = struct.unpack_from("<HHH", data, 0)
    depth = ((flags >> 12) & 7) + 1 if flags & 0x8000 else 1
    stride = (depth * width + 7) // 8                       # 1cc8:83f6
    size = stride * height
    method = (flags >> 8) & 0xf
    body = data[6:]
    if method == 0:
        raw = bytearray(body[:size])
    elif method in (1, 2):
        raw = decompress_rle(body, size)
    elif method in (3, 4):
        raw = decompress_lzg(body, size)
    else:
        raise ValueError(f"unknown method {method}")
    if method in (2, 4):
        raw = columns_to_rows(raw, height, stride)
    pixels = bytearray()
    for y in range(height):
        row = raw[y * stride:(y + 1) * stride]
        for x in range(width):
            bit = x * depth
            value = (row[bit // 8] >> (8 - depth - bit % 8)) & ((1 << depth) - 1)
            pixels.append(value)
    return width, height, depth, pixels


def write_png(path, width, height, rgba):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    rows = b"".join(b"\0" + bytes(rgba[y * width * 4:(y + 1) * width * 4]) for y in range(height))
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")
    path.write_bytes(png)


def vga_to_8bit(value):
    """VGA colours have 6 bits (0-63): spread them over 0-255."""
    return (value << 2) | (value >> 4)


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        return 1
    dat = Path(sys.argv[1])
    palette_id = int(sys.argv[2])
    out_dir = Path(sys.argv[3])
    out_dir.mkdir(parents=True, exist_ok=True)
    n_images, rgb = read_palette(resource(dat, palette_id))
    ids = [int(a) for a in sys.argv[4:]] or list(range(palette_id + 1, palette_id + 1 + n_images))
    for image_id in ids:
        width, height, depth, pixels = decode_image(resource(dat, image_id))
        rgba = bytearray()
        for value in pixels:
            if depth == 1:
                rgba += bytes((255, 255, 255, 255)) if value else bytes(4)
            else:
                r, g, b = rgb[value]
                rgba += bytes((vga_to_8bit(r), vga_to_8bit(g), vga_to_8bit(b), 255))
        name = out_dir / f"{dat.stem}_{image_id}.png"
        write_png(name, width, height, rgba)
        print(f"{name.name}: {width}x{height}, {depth} bit")
    return 0


if __name__ == "__main__":
    sys.exit(main())
