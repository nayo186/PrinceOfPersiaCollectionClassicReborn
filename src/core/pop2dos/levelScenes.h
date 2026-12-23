#pragma once

// The scenes between levels, as the scenes' player (1289:0274) plays them:
// - 1, 2, 3 (ovl0 255a:0708), after levels 5, 9 and 13: animations of
//   TRANS.DAT (SCR 25001-25011) over pictures of its sets 25000 and 3500,
//   two of them over a room of the game;
// - 5 (ovl0 03671a), in level 14 at the tower's edge: the palace and the
//   prince flying to it (FINAL.DAT's SCR 25000 and 25001);
// - 10 (ovl0 03a035), after level 3: pictures of NIS.DAT's set 29000 in the
//   frame, with their texts (STRL 29000) and voices, then two animations;
// - 11 (ovl0 039751), after level 14: the palace (FINAL.DAT), then the
//   Prince and the Princess (NIS.DAT's set 30000);
// - 20 to 28 (ovl0 255a:04f9 with 1-9): the Princess in her room as the
//   time goes by (SCR 26001-26009, its song 26011-26019); the 28 when the
//   time is over.
// The scene 100 after level 2 is the copy protection (153b:1288, a word of
// the manual): not played.

#include <functional>

#include "core/pop2dos/nisPlayer.h"

namespace pop2dos {

// Draws room `room` of level `level` of the game (1289:0376) on `screen`
// (its top 192 rows): for the scenes played over a room
using RoomPainter = std::function<void(int level, int room, Canvas& screen)>;

// Where the prince is when the scene 6 begins (Char DS:5b36: x +2, y +4,
// direction +1)
struct VisionPrince {
    int x = 0, y = 0;
    bool facingRight = true;
};

// The scene 6 (ovl0 03687d), in level 8's room 9 when the prince takes the
// sword: over the screen and colours of the game, which the player must
// have; the room changes, a vision speaks (STRL 31000 at the top). Throws
// NisPlayer::Ended if a key ends it (the sounds stopped)
void playVision(NisPlayer& nis, const VisionPrince& prince);

// Plays the scene `number` (1, 2, 3, 5, 10, 11 or 20-28) in the player's
// task (for the 5 and the 11, with FINAL.DAT's files first:
// setExtraSources(..., true)).
// False if it is not one of them. Throws NisPlayer::Ended if a key ends it
// (the colours black, the sounds stopped), NisPlayer::Missing if a resource
// is missing
bool playLevelScene(NisPlayer& nis, int number, const RoomPainter& room);

} // namespace pop2dos
