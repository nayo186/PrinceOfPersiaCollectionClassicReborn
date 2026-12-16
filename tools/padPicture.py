"""Makes src/core/pop1dos/padPicture.inc, the pad's picture of the
controls' menu, from our drawing assets/padPicture.png: cropped and shrunk
to 4 times the size it takes in the game's 320x200 (the menu draws it finer
than the game's pixels), in 16 colours, packed in runs; with the place of
each button in it.

    python tools/padPicture.py
"""
import os

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCE = os.path.join(ROOT, "assets", "padPicture.png")
TARGET = os.path.join(ROOT, "src", "core", "pop1dos", "padPicture.inc")

WIDTH = 124     # in the game's pixels
SCALE = 4       # the picture's pixels in each of them

# Each button's middle in the drawing (its own pixels), by PadButton: A, B,
# X, Y, LB, RB, LT, RT, Back, Start, the left stick, the right stick; and
# the directional pad
BUTTONS = [
    ("A", 1543, 792), ("B", 1647, 686), ("X", 1438, 686), ("Y", 1543, 580),
    ("LB", 700, 466), ("RB", 1602, 466), ("LT", 709, 367), ("RT", 1593, 367),
    ("BACK", 1042, 686), ("START", 1262, 686), ("LS", 758, 684), ("RS", 1348, 918),
    ("DPAD", 954, 922),
]


def main():
    drawing = Image.open(SOURCE).convert("RGB")
    box = drawing.convert("L").point(lambda v: 255 if v > 14 else 0).getbbox()
    crop = drawing.crop(box)
    height = round(crop.size[1] * WIDTH / crop.size[0])
    size = (WIDTH * SCALE, height * SCALE)
    fine = crop.resize(size, Image.LANCZOS).quantize(colors=16, method=Image.Quantize.MEDIANCUT,
                                                       dither=Image.Dither.NONE)
    palette = fine.getpalette()[:48]
    pixels = list(fine.tobytes())
    runs = []
    at = 0
    while at < len(pixels):
        colour = pixels[at]
        count = 1
        while at + count < len(pixels) and pixels[at + count] == colour and count < 255:
            count += 1
        runs += [count, colour]
        at += count
    scale = size[0] / crop.size[0]
    with open(TARGET, "w", encoding="utf-8", newline="\n") as out:
        out.write("// Made by tools/padPicture.py from assets/padPicture.png (our own drawing):\n")
        out.write("// the pad of the controls' menu, 4 times finer than the game's pixels.\n")
        out.write(f"constexpr int kPadPictureWidth = {WIDTH};    // in the game's pixels\n")
        out.write(f"constexpr int kPadPictureHeight = {height};\n")
        out.write(f"constexpr int kPadPictureScale = {SCALE};     // the picture's pixels in each\n")
        out.write("// Its 16 colours (r, g, b)\n")
        out.write("constexpr uint8_t kPadPicturePalette[48] = {\n")
        for i in range(0, 48, 12):
            out.write("    " + ", ".join(str(v) for v in palette[i:i + 12]) + ",\n")
        out.write("};\n")
        out.write("// Its pixels, row by row: runs of (how many, colour)\n")
        out.write(f"constexpr uint8_t kPadPictureRuns[{len(runs)}] = {{\n")
        for i in range(0, len(runs), 24):
            out.write("    " + ",".join(str(v) for v in runs[i:i + 24]) + ",\n")
        out.write("};\n")
        out.write("// Each button's middle in it (x, y, in its own pixels), by PadButton; then\n")
        out.write("// the directional pad\n")
        out.write(f"constexpr int kPadPicturePoints[{len(BUTTONS)}][2] = {{\n")
        for name, bx, by in BUTTONS:
            out.write(f"    {{{round((bx - box[0]) * scale)}, {round((by - box[1]) * scale)}}},  // {name}\n")
        out.write("};\n")
    print(f"{TARGET}: {size[0]}x{size[1]}, {len(runs) // 2} runs")


if __name__ == "__main__":
    main()
