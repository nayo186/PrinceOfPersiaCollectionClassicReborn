#pragma once

// The title (the game's scene 4, ovl0 255a:0708 with 4; second in the
// presentation, 1000:01ca): the sky with its clouds going by (the animation
// SCR 25012 in the lower part of the screen), and with the music's marks
// "Prince of Persia 2", then "The Shadow and the Flame", and the colours to
// black.

#include "core/pop2dos/nisPlayer.h"

namespace pop2dos {

// Plays the scene (in the player's task). Throws NisPlayer::Ended if a key
// ends it, after the colours have gone black as in the game
void playTitle(NisPlayer& nis);

} // namespace pop2dos
