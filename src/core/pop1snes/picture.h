#pragma once

// The screens' pictures (title, story, logos): a compressed map of the
// screen and its tiles of 16 colours, unpacked into work RAM where the ROM
// unpacks them, for the screen's code to send to video memory. See
// docs/POP1_SNES.md, "Dibujos de pantalla".

#include "core/pop1snes/console.h"

namespace pop1snes {

// 00:afee: `count` tiles of 16 colours (32 bytes each) into work RAM from
// `start`, each after its command byte (table 00:b00f). Also the levels'
// graphics use it (level.cpp)
void unpackTiles(Console& console, RomReader& source, uint32_t start, int count);

// 00:b519: picture n (resource n + 0x4b): a map of 32x28 at 7e:2000, the
// tiles at 7e:2800
void loadPicture(Console& console, int n);

// 00:b52b: resource `resource` as a picture (map at 7e:2000, tiles at 7e:2800)
void loadPictureResource(Console& console, int resource);

// 00:b5c7: picture n, two maps of 64x28 (7e:2000, 7e:2e00), tiles at 7e:3c00
void loadWidePicture(Console& console, int n);

// 03:a046 run 28 times (03:9fec), or 03:a368: the 28 rows of a screen,
// 64 bytes each, from a wide map (128 bytes a row) to a map of one screen
void copyMapRows(Console& console, uint32_t from, uint32_t to);

} // namespace pop1snes
