# core

The games themselves: their file formats and their logic, written the way
the original executables do it (checked in Ghidra), keeping their original
names where they are known.

Every game and every version has its own folder, so adding one never touches
the ones that already work:

| Folder | Game |
|---|---|
| `pop1dos/` | *Prince of Persia* (1989), DOS versions 1.3 and 1.0 |
| `pop1snes/` | *Prince of Persia* for the Super Nintendo (1992), the American ROM |

Pieces shared by several games go directly in `core/` only once a second
game really needs them.

Uses: `util/` and `platform/`. Never includes `app/` or `launcher/`.
