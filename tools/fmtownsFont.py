"""Makes src/core/pop1towns/townsFont.inc, the 16 x 16 Japanese letters of
the FM Towns version (in place of the machine's font ROM, which is not the
game's), from the free Shinonome font (public domain, assets/fonts/
shnmk16.pcf.gz): only the characters the game's texts use, found in the
player's SUBPROG.COM and MAIN.COM (taken from the CD: tools/fmtownsCd.py).
Also src/core/pop1towns/townsLatin.inc, the letters of the translations:
the font's full-width Latin ones (ASCII 0x21-0x7E, French quotes) and
Cyrillic ones, and our own ß, moved to the left of their cell with their
width (written with each letter as wide as it is; the accented ones are
these with their marks drawn by the game).

    python tools/fmtownsFont.py <folder with SUBPROG.COM and MAIN.COM>
    python tools/fmtownsFont.py <folder> --compare <FMT_FNT.ROM> <out.png>
        (also our letters next to the ROM's, to look at)
"""
import gzip
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT = os.path.join(ROOT, "assets", "fonts", "shnmk16.pcf.gz")
TARGET = os.path.join(ROOT, "src", "core", "pop1towns", "townsFont.inc")
LATIN = os.path.join(ROOT, "src", "core", "pop1towns", "townsLatin.inc")

# ASCII's punctuation in JIS X 0208 (its full-width letters and digits are
# 0x2300 + the ASCII code)
PUNCTUATION = {
    "!": 0x212A, '"': 0x2149, "#": 0x2174, "$": 0x2170, "%": 0x2173, "&": 0x2175, "'": 0x2147,
    "(": 0x214A, ")": 0x214B, "*": 0x2176, "+": 0x215C, ",": 0x2124, "-": 0x213E, ".": 0x2125,
    "/": 0x213F, ":": 0x2127, ";": 0x2128, "<": 0x2163, "=": 0x2161, ">": 0x2164, "?": 0x2129,
    "@": 0x2177, "[": 0x214E, "\\": 0x2140, "]": 0x214F, "^": 0x2130, "_": 0x2132, "`": 0x212E,
    "{": 0x2150, "|": 0x2143, "}": 0x2151, "~": 0x2141,
}


# The Cyrillic letters in JIS X 0208's row 0x27, in its order (capitals from
# 0x2721, small ones from 0x2751)
CYRILLIC = "АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ"

# Ours: the ß (not in JIS X 0208), as tall as the font's b
SHARP_S = [
    ".###....",
    "#...#...",
    "#...#...",
    "#..#....",
    "#.#.....",
    "#..#....",
    "#...#...",
    "#....#..",
    "#....#..",
    "#....#..",
    "#....#..",
    "#...#...",
    "#.##....",
]


def write_latin(glyphs):
    lines = [
        "// The FM Towns version's letters for the translations: the Shinonome",
        "// font's full-width Latin and Cyrillic ones (public domain, (c) Yasuyuki",
        "// Furukawa and the /efont/ project; assets/fonts) and our ß, each moved",
        "// to the left of its cell. Made by tools/fmtownsFont.py: do not edit.",
        "// Each: its Unicode code, its width in pixels, then 16 rows (the",
        "// leftmost pixel in the highest bit).",
        "",
    ]
    letters = []
    for code in range(0x21, 0x7F):
        letters.append((code, glyphs[PUNCTUATION.get(chr(code), 0x2300 + code)]))
    letters.append((0xAB, glyphs[0x2263]))   # « as ≪
    letters.append((0xBB, glyphs[0x2264]))   # » as ≫
    for k, c in enumerate(CYRILLIC):
        letters.append((ord(c), glyphs[0x2721 + k]))
        letters.append((ord(c.lower()), glyphs[0x2751 + k]))
    top = next(r for r, row in enumerate(glyphs[0x2362]) if row)   # the b's top
    sharp = [0] * 16
    for r, art in enumerate(SHARP_S):
        sharp[top + r] = sum(0x8000 >> x for x, ch in enumerate(art) if ch == "#")
    letters.append((0xDF, sharp))
    for code, rows in sorted(letters):
        columns = [x for x in range(16) if any(r & (0x8000 >> x) for r in rows)]
        left, width = (min(columns), max(columns) - min(columns) + 1) if columns else (0, 0)
        moved = [(r << left) & 0xFFFF for r in rows]
        lines.append("{0x%04X, %d, {%s}}," % (code, width, ", ".join("0x%04X" % r for r in moved)))
    with open(LATIN, "w", encoding="utf-8", newline="\n") as out:
        out.write("\n".join(lines) + "\n")

# Where the game's Japanese texts are (docs/POP1_FMTOWNS.md, "Los textos"):
# file, first and last offset in the file
TEXTS = [
    ("SUBPROG.COM", 0x0490, 0x1E40),   # menus and disk messages
    ("SUBPROG.COM", 0x5A1A, 0x6110),   # the story and the words over the princess's room
    ("MAIN.COM", 0x9961 - 0x100, 0x9AC0 - 0x100),  # disk errors
]


def read_pcf(path):
    """The glyphs of a PCF font by their encoding (JIS: row << 8 | cell):
    16 words each, the leftmost pixel in the highest bit."""
    data = gzip.open(path, "rb").read()
    assert data[:4] == b"\x01fcp", "not a PCF font"
    count = struct.unpack_from("<I", data, 4)[0]
    tables = {}
    for k in range(count):
        kind, fmt, size, offset = struct.unpack_from("<IIII", data, 8 + k * 16)
        tables[kind] = (fmt, offset)

    def header(kind):
        fmt, offset = tables[kind]
        fmt = struct.unpack_from("<I", data, offset)[0]
        return fmt, offset + 4, ">" if fmt & 4 else "<"

    # Metrics (to place each glyph in its 16 x 16 cell)
    fmt, at, end = header(1 << 2)
    metrics = []
    if fmt & 0x100:   # compressed
        n = struct.unpack_from(end + "H", data, at)[0]
        for i in range(n):
            l, r, w, a, d = (b - 0x80 for b in data[at + 2 + i * 5: at + 7 + i * 5])
            metrics.append((l, r, a, d))
    else:
        n = struct.unpack_from(end + "I", data, at)[0]
        for i in range(n):
            l, r, w, a, d, _ = struct.unpack_from(end + "hhhhhH", data, at + 4 + i * 12)
            metrics.append((l, r, a, d))
    # Bitmaps
    fmt, at, end = header(1 << 3)
    n = struct.unpack_from(end + "I", data, at)[0]
    offsets = struct.unpack_from(end + "%dI" % n, data, at + 4)
    sizes_at = at + 4 + n * 4
    pad = 1 << (fmt & 3)
    msb_bit = bool(fmt & 8)
    bits_start = sizes_at + 16
    # Encodings
    fmt, at, end = header(1 << 5)
    min2, max2, min1, max1, default = struct.unpack_from(end + "HHHHH", data, at)
    cols = max2 - min2 + 1
    glyphs = {}
    for row in range(min1, max1 + 1):
        for cell in range(min2, max2 + 1):
            index = struct.unpack_from(end + "H", data, at + 10 + ((row - min1) * cols + (cell - min2)) * 2)[0]
            if index == 0xFFFF:
                continue
            l, r, a, d = metrics[index]
            width = r - l
            stride = ((width + 7) // 8 + pad - 1) // pad * pad
            rows = [0] * 16
            for y in range(a + d):
                line = data[bits_start + offsets[index] + y * stride: bits_start + offsets[index] + (y + 1) * stride]
                value = 0
                for x in range(width):
                    byte = line[x // 8]
                    bit = (byte >> (7 - x % 8)) & 1 if msb_bit else (byte >> (x % 8)) & 1
                    if bit:
                        value |= 0x8000 >> (x + l)
                top = 14 - a + y          # the baseline 2 rows above the cell's bottom
                if 0 <= top < 16:
                    rows[top] = value & 0xFFFF
            glyphs[row << 8 | cell] = rows
    return glyphs


def jis_of(lead, trail):
    """Shift-JIS to JIS, as the game does it (SUBPROG.COM 2810:2230)."""
    row = ((lead << 1) & 0x7F) + 0x1F
    if trail >= 0x9F:
        both = ((row << 8) | trail) + 0x82
        return both & 0xFFFF
    return row << 8 | ((trail - 0x7F + 0x5F + (1 if trail < 0x7F else 0)) & 0xFF)


# The Japanese of our own windows (src/core/pop1towns/translation.cpp)
OWN_TEXTS = "オプション ランチャーに戻る プログラム終了 サウンド ビデオ 音楽の音量 効果音の音量 フルスクリーン スムーズフィルター ＦＰＳ コントロール キーボード パッド 上 下 左 右 アクション 元に戻す ジャンプ メニュー"


def used_characters(folder):
    """The Shift-JIS characters of the game's texts, and of ours."""
    found = set()
    for c in OWN_TEXTS.replace(" ", ""):
        code = c.encode("cp932")
        found.add(code[0] << 8 | code[1])
    for name, first, last in TEXTS:
        data = open(os.path.join(folder, name), "rb").read()
        k = first
        while k < last:
            b = data[k]
            if (0x81 <= b <= 0x9F or 0xE0 <= b <= 0xEF) and 0x40 <= data[k + 1] <= 0xFC and data[k + 1] != 0x7F:
                found.add(b << 8 | data[k + 1])
                k += 2
            else:
                k += 1
    return sorted(found)


def main():
    folder = sys.argv[1]
    glyphs = read_pcf(FONT)
    characters = used_characters(folder)
    missing = []
    lines = [
        "// The FM Towns version's Japanese letters, 16 x 16: those its texts",
        "// use, from the Shinonome font (public domain, (c) Yasuyuki Furukawa and",
        "// the /efont/ project; assets/fonts). Made by tools/fmtownsFont.py: do",
        "// not edit. Each: its Shift-JIS code, then 16 rows (the leftmost pixel",
        "// in the highest bit). In order of the code.",
        "",
    ]
    for code in characters:
        jis = jis_of(code >> 8, code & 0xFF)
        rows = glyphs.get(jis)
        if rows is None:
            missing.append(code)
            continue
        lines.append("{0x%04X, {%s}}," % (code, ", ".join("0x%04X" % r for r in rows)))
    with open(TARGET, "w", encoding="utf-8", newline="\n") as out:
        out.write("\n".join(lines) + "\n")
    write_latin(glyphs)
    print("%d characters, %d not in the font: %s" % (
        len(characters) - len(missing), len(missing), " ".join("%04X" % c for c in missing)))

    if "--compare" in sys.argv:
        from PIL import Image
        rom = open(sys.argv[sys.argv.index("--compare") + 1], "rb").read()
        out = sys.argv[sys.argv.index("--compare") + 2]
        sample = [c for c in characters if c not in missing][:60]
        image = Image.new("L", (len(sample) * 17, 34), 0)
        for i, code in enumerate(sample):
            jis = jis_of(code >> 8, code & 0xFF)
            row, cell = jis >> 8, jis & 0xFF
            if row < 0x30:
                word = ((cell & 0x1F) << 4) | (((cell - 0x20) & 0x20) << 8) | (((cell - 0x20) & 0x40) << 6) | ((row & 7) << 9)
            else:
                word = 0x4000 + ((row - 0x30) >> 4) * 0x6000 + (((cell - 0x20) & 0x60) << 8) + ((row & 0xF) << 9) + ((cell & 0x1F) << 4)
            for y in range(16):
                mine = glyphs[jis][y]
                theirs = rom[word * 2 + y * 2] << 8 | rom[word * 2 + y * 2 + 1]
                for x in range(16):
                    if mine & (0x8000 >> x):
                        image.putpixel((i * 17 + x, y), 255)
                    if theirs & (0x8000 >> x):
                        image.putpixel((i * 17 + x, 17 + y), 255)
        image.resize((image.width * 2, image.height * 2)).save(out)


if __name__ == "__main__":
    main()
