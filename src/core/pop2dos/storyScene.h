#pragma once

// The story told by the presentation (1000:01ca), pictures in the frame with
// the texts of STRL 27000 in the bar below: the game's scene 7 (ovl0 037b3c:
// "Broderbund Software presents", "a game by Jordan Mechner", the Sultan's
// daughter and the young man who married her) and its scene 8 (ovl0 0383c7:
// one morning, Jaffar has taken the Prince's place, and the Prince flees),
// and the scene 9 that comes before level 1.

#include "core/pop2dos/nisPlayer.h"

namespace pop2dos {

// Plays the scene 7 or 8 (in the player's task). Throws NisPlayer::Ended if
// a key ends it, after the colours have gone black as in the game
void playStory(NisPlayer& nis);
void playThroneRoom(NisPlayer& nis);
// The scene 9 (ovl0 0371af), when level 1 is over: the Prince leaves Persia
// as a stowaway on a ship, the Princess calls him, Jaffar's storm; at its end
// its song goes on into the next level. Throws NisPlayer::Ended if a key ends
// it (the sounds stopped)
void playShip(NisPlayer& nis);

// The frame with "Broderbund Software presents" as the scene shows it after
// its first dissolve, drawn at once (the launcher's picture)
void drawPresents(NisPlayer& nis);

} // namespace pop2dos
