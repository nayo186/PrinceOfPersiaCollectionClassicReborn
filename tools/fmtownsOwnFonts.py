"""Makes the FM Towns version's own letters for the translations, in the
style of the game's (its letters are not ours to copy, and lack most of
what other languages need), from two free fonts (SIL Open Font License,
in assets/fonts with their licences):

- src/core/pop1towns/townsSign.inc: the signs over the room ("LEVEL 1",
  the time left), from ParaType's PT Serif Bold: capitals in 16-pixel
  cells like FONT.DAT's, thin strokes, and 4 rows above them for the
  accents.
- src/core/pop1towns/townsHeading.inc: the end's headings over the names
  ("Original Game"...), from Kurale (The Kurale Project Authors): letters
  of 24 rows like EFONT.DAT's, each as wide as it is.

Both with the Latin letters of Western Europe and the Cyrillic ones.

    python tools/fmtownsOwnFonts.py
"""
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONTS = os.path.join(ROOT, "assets", "fonts")
OUT = os.path.join(ROOT, "src", "core", "pop1towns")
SCALE = 4   # drawn 4 times bigger, then each 4 x 4 square made one pixel

CYRILLIC = [0x401] + list(range(0x410, 0x450)) + [0x451]
LATIN1 = [c for c in range(0xA1, 0x100) if chr(c).isalpha() or c in (0xA1, 0xBF, 0xAB, 0xBB)]
CHARACTERS = list(range(0x21, 0x7F)) + LATIN1 + [0x152, 0x153] + CYRILLIC

# The signs: capitals, digits and some signs
SIGN_SIZE, SIGN_WIDEN, SIGN_INK, SIGN_WIDEST = 20, 1.05, 120, 14
SIGN_ROWS, SIGN_ABOVE = 20, 4
SIGNS = [c for c in CHARACTERS if not chr(c).islower() or c == 0xDF]

# The headings
HEADING_SIZE, HEADING_INK, HEADING_BASE, HEADING_GAP, HEADING_SPACE = 22, 120, 18, 2, 7
HEADING_ROWS = 24


def glyph(font, c, baseline, rows):
    """The character drawn big, its ink cropped across (the rows kept)."""
    big = Image.new("L", (font.size * 3, rows * SCALE), 0)
    ImageDraw.Draw(big).text((font.size, baseline * SCALE - font.getmetrics()[0]), chr(c), font=font, fill=255)
    box = big.getbbox()
    if box is None:
        return None
    return big.crop((box[0], 0, box[2], big.height))


def make_signs():
    font = ImageFont.truetype(os.path.join(FONTS, "PTSerif-Bold.ttf"), SIGN_SIZE * SCALE)
    lines = [
        "// The FM Towns version's letters of the signs over the room for the",
        "// translations, in the style of the game's (FONT.DAT): made by",
        "// tools/fmtownsOwnFonts.py from ParaType's PT Serif Bold (SIL Open Font",
        "// License, assets/fonts/PTSerif-OFL.txt). Do not edit. Each: its Unicode",
        "// code, then %d rows of a 16-pixel cell (the leftmost pixel in the" % SIGN_ROWS,
        "// highest bit), the first %d above the original letters' top." % SIGN_ABOVE,
        "",
    ]
    for c in SIGNS:
        big = glyph(font, c, SIGN_ROWS - 2, SIGN_ROWS)   # the baseline as the original letters'
        if big is None:
            continue
        width = min(SIGN_WIDEST, max(1, round(big.width * SIGN_WIDEN / SCALE)))
        small = big.resize((width, SIGN_ROWS), Image.BOX)
        left = (16 - width) // 2
        rows = []
        for y in range(SIGN_ROWS):
            value = 0
            for x in range(width):
                if small.getpixel((x, y)) >= SIGN_INK:
                    value |= 0x8000 >> (left + x)
            rows.append(value)
        lines.append("{0x%04X, {%s}}," % (c, ", ".join("0x%04X" % r for r in rows)))
    write(os.path.join(OUT, "townsSign.inc"), lines)


def make_headings():
    font = ImageFont.truetype(os.path.join(FONTS, "Kurale-Regular.ttf"), HEADING_SIZE * SCALE)
    lines = [
        "// The FM Towns version's letters of the end's headings for the",
        "// translations, in the style of the game's (EFONT.DAT): made by",
        "// tools/fmtownsOwnFonts.py from Kurale (SIL Open Font License,",
        "// assets/fonts/Kurale-OFL.txt). Do not edit. Each: its Unicode code,",
        "// how far the next letter goes, then %d rows of 24 pixels (the" % HEADING_ROWS,
        "// leftmost in the highest bit, 0x800000).",
        "",
        "{0x0020, %d, {%s}}," % (HEADING_SPACE, ", ".join(["0x000000"] * HEADING_ROWS)),
    ]
    for c in CHARACTERS:
        big = glyph(font, c, HEADING_BASE, HEADING_ROWS)
        if big is None:
            continue
        width = min(24, max(1, round(big.width / SCALE)))
        small = big.resize((width, HEADING_ROWS), Image.BOX)
        rows = []
        for y in range(HEADING_ROWS):
            value = 0
            for x in range(width):
                if small.getpixel((x, y)) >= HEADING_INK:
                    value |= 0x800000 >> x
            rows.append(value)
        lines.append("{0x%04X, %d, {%s}}," % (c, width + HEADING_GAP, ", ".join("0x%06X" % r for r in rows)))
    write(os.path.join(OUT, "townsHeading.inc"), lines)


def write(path, lines):
    with open(path, "w", encoding="utf-8", newline="\n") as out:
        out.write("\n".join(lines) + "\n")
    print("%s: %d letters" % (os.path.basename(path), sum(1 for l in lines if l.startswith("{"))))


if __name__ == "__main__":
    make_signs()
    make_headings()
