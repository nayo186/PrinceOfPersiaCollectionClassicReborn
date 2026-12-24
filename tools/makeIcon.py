"""Draws the collection's icon: a pointed Persian arch in gold, a smaller one
inside it, on a dark blue rounded square (the launcher's colours). Drawn at
2048 and scaled down; the smallest sizes keep only the outer arch, thicker,
so that they still read at 16 pixels.

    python tools/makeIcon.py

writes
    assets/icon.ico                 every Windows size (16 to 256), put in
                                    the three programs by src/icon.rc
    src/platform/windowIcon.inc     the 64x64 picture for the window's icon
                                    where the program has to set it itself
                                    (Linux, macOS)
    android/app/src/main/res/mipmap-*/ic_launcher.png and
    ic_launcher_foreground.png      the app's icon on Android (the arches
                                    alone in the foreground of the adaptive
                                    icon, its background the dark blue)
"""
import io
import math
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
N = 2048
C = N // 2
GOLD = (232, 184, 90)       # the launcher's gold
GOLD_DARK = (187, 140, 60)
TOP = (28, 40, 86)          # the square: blue at the top, darker below
BOTTOM = (14, 20, 38)
ICO_SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]
SMALL = 24                  # this size and below: only the outer arch


def arch(cx, base, half, h, r, inset):
    """A pointed arch's outline: straight sides `h` tall from `base`, then two
    arcs of radius r centred on the far side, meeting at the apex. `inset`
    moves it inwards (the inner edge of a stroke), keeping the same centres"""
    spring = base - h
    pts = [(cx - half + inset, base)]
    centre = cx - half + r                   # the left arc's centre
    radius = r - inset
    top = math.acos((cx - centre) / radius)  # the angle where it reaches the middle
    for k in range(241):
        a = math.pi - (math.pi - top) * k / 240
        pts.append((centre + radius * math.cos(a), spring - radius * math.sin(a)))
    right = [(2 * cx - x, y) for x, y in reversed(pts)]
    return pts + right


def stroke(draw_mask, cx, base, half, h, r, width):
    """A gold arch of the given width, as a filled ring (an even stroke)"""
    draw_mask.polygon(arch(cx, base, half, h, r, 0), fill=255)
    draw_mask.polygon(arch(cx, base, half, h, r, width), fill=0)


def arches():
    """The two arches alone, on nothing"""
    img = Image.new('RGBA', (N, N), (0, 0, 0, 0))
    outer = Image.new('L', (N, N), 0)
    stroke(ImageDraw.Draw(outer), C, 1720, 555, 600, 888, 140)
    img.paste(GOLD, (0, 0), outer)
    inner = Image.new('L', (N, N), 0)
    stroke(ImageDraw.Draw(inner), C, 1720, 320, 460, 512, 80)
    img.paste(GOLD_DARK, (0, 0), inner)
    return img


# Android's densities: the icon (48 dp) and the adaptive icon's layer (108 dp)
ANDROID_DENSITIES = [('mdpi', 1), ('hdpi', 1.5), ('xhdpi', 2), ('xxhdpi', 3), ('xxxhdpi', 4)]


def picture(small):
    yy = np.linspace(0, 1, N)[:, None, None]
    rgb = (np.array(TOP) * (1 - yy) + np.array(BOTTOM) * yy) * np.ones((N, N, 3))
    square = Image.fromarray(rgb.astype(np.uint8), 'RGB')
    shape = Image.new('L', (N, N), 0)
    ImageDraw.Draw(shape).rounded_rectangle([48, 48, N - 48, N - 48], 360, fill=255)
    img = Image.new('RGBA', (N, N), (0, 0, 0, 0))
    img.paste(square, (0, 0), shape)

    base = 1720
    outer = Image.new('L', (N, N), 0)
    if small:   # one arch, bigger and thicker
        stroke(ImageDraw.Draw(outer), C, base + 60, 600, 640, 960, 230)
    else:
        stroke(ImageDraw.Draw(outer), C, base, 555, 600, 888, 140)
    img.paste(GOLD, (0, 0), outer)
    if not small:
        inner = Image.new('L', (N, N), 0)
        stroke(ImageDraw.Draw(inner), C, base, 320, 460, 512, 80)
        img.paste(GOLD_DARK, (0, 0), inner)
    return img


def scaled(img, size):
    out = img.resize((size, size), Image.LANCZOS)
    if size <= 48:   # a little sharper where it is small
        out = out.filter(ImageFilter.UnsharpMask(radius=1, percent=60, threshold=0))
    return out


def main():
    big, small = picture(False), picture(True)
    images = [scaled(small if s <= SMALL else big, s) for s in ICO_SIZES]
    os.makedirs(os.path.join(ROOT, 'assets'), exist_ok=True)
    ico = os.path.join(ROOT, 'assets', 'icon.ico')
    images[-1].save(ico, format='ICO', sizes=[(s, s) for s in ICO_SIZES], append_images=images[:-1])

    window = scaled(big, 64)
    data = window.tobytes()   # RGBA, row by row
    lines = []
    for k in range(0, len(data), 24):
        lines.append('    ' + ', '.join('0x%02x' % b for b in data[k:k + 24]) + ',')
    inc = os.path.join(ROOT, 'src', 'platform', 'windowIcon.inc')
    with open(inc, 'w', newline='\n') as f:
        f.write('// The collection\'s icon for the window (64x64, RGBA, row by row).\n')
        f.write('// Made by tools/makeIcon.py: do not change it by hand.\n')
        f.write('constexpr int kWindowIconSize = 64;\n')
        f.write('constexpr unsigned char kWindowIcon[] = {\n')
        f.write('\n'.join(lines) + '\n};\n')
    # Android: the whole icon, and the arches in the middle 66 of the 108 dp
    # of the adaptive icon (what every launcher's mask keeps)
    layer = arches()
    for name, density in ANDROID_DENSITIES:
        folder = os.path.join(ROOT, 'android', 'app', 'src', 'main', 'res', 'mipmap-' + name)
        os.makedirs(folder, exist_ok=True)
        scaled(big, int(48 * density)).save(os.path.join(folder, 'ic_launcher.png'))
        side = int(108 * density)
        inside = int(66 * density)
        foreground = Image.new('RGBA', (side, side), (0, 0, 0, 0))
        foreground.paste(scaled(layer, inside), ((side - inside) // 2, (side - inside) // 2))
        foreground.save(os.path.join(folder, 'ic_launcher_foreground.png'))
    print(ico, os.path.getsize(ico), 'bytes;', inc)


if __name__ == '__main__':
    main()
