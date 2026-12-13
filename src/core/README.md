# core

The games themselves: their file formats and their logic, written the way
the original executables do it (checked in Ghidra), keeping their original
names where they are known.

Every game and every version has its own folder, so adding one never touches
the ones that already work:

| Folder | Game |
|---|---|
| `pop1dos/` | *Prince of Persia* (1989), DOS version 1.3 |

Pieces shared by several games go directly in `core/` only once a second
game really needs them.

Uses: `util/` and `platform/`. Never includes `app/` or `launcher/`.
