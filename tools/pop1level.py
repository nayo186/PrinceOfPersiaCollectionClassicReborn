"""Shows a level of Prince of Persia (DOS 1.3) as text: its rooms with their
tiles, how they link, where the prince starts and where the guards are.

Usage:
    python tools/pop1level.py <LEVELS.DAT> <level 0-15> [room]

Layout of the 2305 bytes (docs/FORMATOS.md; PRINCE.EXE keeps it at DS:5174):
fg[720] bg[720] doorlinks1[256] doorlinks2[256] roomlinks[24*4]
used_rooms roomxs[24] roomys[24] fill[15] start_room start_pos start_dir
fill[4] guards: tile, dir, x, seq_lo, skill, seq_hi, color [24 each] fill[18]
"""

import sys
from pathlib import Path

import pop1img

# Short names of the 31 tile types (fg & 0x1F), as SDLPoP names them
TILE_NAMES = [
    "empty", "floor", "spike", "pillar", "gate", "stuck", "closer", "doortop_fl",
    "bigpil_bot", "bigpil_top", "potion", "loose", "doortop", "mirror", "debris",
    "opener", "level_door_l", "pillar_bot", "chomper", "torch", "wall", "skeleton",
    "sword", "balcony_l", "balcony_r", "lattice_pil", "lattice_dn", "lattice_s",
    "lattice_l", "lattice_r", "torch_debr",
]
# One letter each, to draw a room
TILE_LETTERS = " _^|G=c/IiP~d!x+E.MtWSsbBLlnlrT"


def parse(data):
    level = {
        "fg": data[0:720], "bg": data[720:1440],
        "doorlinks1": data[1440:1696], "doorlinks2": data[1696:1952],
        "roomlinks": [tuple(data[1952 + r * 4:1956 + r * 4]) for r in range(24)],
        "used_rooms": data[2048],
        "start_room": data[2112], "start_pos": data[2113], "start_dir": data[2114] - 256 if data[2114] > 127 else data[2114],
    }
    g = 2119
    names = ["tile", "dir", "x", "seq_lo", "skill", "seq_hi", "color"]
    level["guards"] = {n: data[g + i * 24:g + (i + 1) * 24] for i, n in enumerate(names)}
    return level


def show_room(level, room):
    left, right, up, down = level["roomlinks"][room - 1]
    print(f"room {room}: left {left}, right {right}, up {up}, down {down}")
    for row in range(3):
        line = ""
        for col in range(10):
            i = (room - 1) * 30 + row * 10 + col
            line += TILE_LETTERS[level["fg"][i] & 0x1F]
        print("  |" + line + "|")
    for row in range(3):
        cells = []
        for col in range(10):
            i = (room - 1) * 30 + row * 10 + col
            fg = level["fg"][i]
            cells.append(f"{TILE_NAMES[fg & 0x1F]}{'*' if fg & 0x20 else ''}:{level['bg'][i]}")
        print(f"  row {row}: " + ", ".join(cells))
    guard_tile = level["guards"]["tile"][room - 1]
    if guard_tile < 30:
        print(f"  guard at tile {guard_tile}, skill {level['guards']['skill'][room - 1]}")


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1
    number = int(sys.argv[2])
    data = pop1img.resource(Path(sys.argv[1]), 2000 + number)
    level = parse(data)
    print(f"level {number}: {level['used_rooms']} rooms; the prince starts in room "
          f"{level['start_room']}, tile {level['start_pos']}, start_dir {level["start_dir"]}")
    rooms = [int(sys.argv[3])] if len(sys.argv) > 3 else range(1, min(level["used_rooms"], 24) + 1)
    for room in rooms:
        show_room(level, room)
    return 0


if __name__ == "__main__":
    sys.exit(main())
