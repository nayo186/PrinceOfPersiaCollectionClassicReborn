// Prince of Persia 2 (DOS): the heads of the ruins (levels 6-9), from the
// ruins' overlay (3e49, OVL9).
#include "play.h"

namespace pop2dos {

int Play::startHead(int at)
{
    // 3e49:041a (03e8aa): a head from its record. Those of kind 8 (charid
    // 11) wake with their sword; the others wait at their column looking
    // left (0x82)
    Level& level = view_.level();
    if (level.at(at + 0xf) == 0) {
        level.at(at + 0xf) = 5;
        char_.charid = program_->signedByte(0x9b);
        setCharY();
    }
    int seq;
    if (char_.charid == 11) {
        seq = int16_t(level.at(at + 5) | level.at(at + 6) << 8);
        char_.sword = 0;
        if (char_.alive < 0) {
            if (int8_t(level.at(at + 0x11)) < 1) {
                seq = 0xaa;
                level.at(at + 0x11) = 0xff;
            } else {
                seq = 0xaf;
                char_.special = 6;
            }
            char_.sword = 1;
            sound(0x47);
        }
    } else {
        char_.x = int16_t(program_->word(0xd06 + char_.currCol * 2) + 0x1e);
        char_.direction = -1;
        seq = 0x82;
        char_.sword = 0;
        level.at(at + 0x11) = 0;
    }
    return seq;
}

}
