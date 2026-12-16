// The level's sounds as the ROM asks for them: the effects (01:c93a, kept by
// priority and sent each turn), the short songs over the level's (01:ea4d,
// played and waited for by 01:f6f4), the level's song (02:9429) and the
// fight's (02:9361). The sound itself is Console::sound (sound.cpp).

#include "core/pop1snes/play.h"
#include "core/pop1snes/playRam.h"

namespace pop1snes {

namespace {
constexpr uint32_t Demo = 0x7e0456;          // ff: the demo (no sounds)
constexpr uint32_t ShortSong = 0x7e0541;     // bit 7: a short song asked for; its number
constexpr uint32_t ShortKind = 0x7e0530;     // its kind (bit 7: not played yet)
constexpr uint32_t Frozen = 0x7e0574;        // ff: no controls while it plays
constexpr uint32_t FightSong = 0x7e09ec, LevelSong = 0x7e09ed;
constexpr uint32_t Level = 0x7e0579;
constexpr uint32_t kLevelSongs = 0x02945c;   // the song of each level
} // namespace

// 01:c93a (02:9263): an effect asked for
void Play::sound(int id)
{
    if (at(Demo) == 0xff)
        return;
    console_.sound.queueEffect(id & 0xff);
}

// 01:ea4d: a short song asked for, of a kind (0-5: what is done while and
// after it plays, 01:f6f4)
void Play::music(int id, int kind)
{
    if (at(Demo) == 0xff)
        return;
    if (!(at(ShortSong) & 0x80)) {
        const int now = at(ShortKind);
        if (now == 5 || now == 0x85)
            return;
        if (kind == 1 && (now == 0 || now == 0x80))
            return;
    }
    at(ShortSong) = uint8_t(id | 0x80);
    at(ShortKind) = uint8_t(kind | 0x80);
}

// 01:f6f4: the short song asked for played; when it ends, the level's song again
void Play::shortSongTurn()
{
    if (!(at(ShortSong) & 0x80))
        return;
    const int kind = at(ShortKind);
    if (kind == 0x84) {
        console_.sound.fadeSong();
        at(ShortKind) = 0x7f;
    } else if (kind >= 0x80) {
        console_.sound.playShortSong(at(ShortSong) & 0x7f);
        at(ShortKind) = uint8_t(kind & 0x7f);
        const int k = at(ShortKind);
        if (k == 0 || k == 3 || k == 5)
            at(Frozen) = 0xff;   // 01:d204
    }
    if (at(ShortKind) == 0x7f) {   // 01:f72f: after the fade, the song
        if (console_.sound.shortSongPlaying())
            return;
        console_.sound.playShortSong(at(ShortSong) & 0x7f);
        at(ShortKind) = 4;
    }
    if (console_.sound.shortSongPlaying())
        return;
    at(ShortSong) = 0;
    const int k = at(ShortKind);
    if (k == 2 || k == 5)
        return;
    if (k == 0 || k == 3)
        at(Frozen) = 0;   // 01:d20a
    // 02:9410: the level's song again, if the prince lives
    if ((at(playRam::KidLife) & 0x80) && at(Demo) != 0xff) {
        console_.sound.stopSongs();
        console_.sound.playLoadedSong();
    }
}

// 02:9429: the level's song at its start
void Play::levelSong()
{
    at(FightSong) = 0;
    at(LevelSong) = 0xff;
    if (at(Demo) != 0xff) {
        at(LevelSong) = console_.rom().byte(kLevelSongs + at(Level));
        console_.sound.playSong(at(LevelSong));
    } else if (at(Level) == 0) {
        console_.sound.playSong(console_.rom().song(0x13));
    }
}

// 02:9361: the fight's song while a guard is met, the level's after
void Play::fightSong()
{
    if (at(Demo) == 0xff || at(Level) == 0x14)
        return;
    int song;
    if (at(Level) == 0x12 && at(0x7e0472) == 7)
        song = 2;
    else
        song = (at(playRam::KidLife) & 0x80) ? at(0x7e0475) : 0;
    if (song == at(FightSong))
        return;
    at(FightSong) = uint8_t(song);
    if (song != 2) {
        // 02:93e5: on level 0x10, against the shadow, no song change
        bool change = true;
        if (at(Level) == 0x10 && at(0x7e050b) && (at(0x7e0486) & 0x80) && at(0x7e050e) == 2) {
            const int p = at(0x7e0477);
            change = !(p != 0 && (p < 0x36 || p >= 0x4d));
        }
        if (!change) {
            at(FightSong) = 0xff;
            return;
        }
        song = at(LevelSong);
    } else {
        if (at(0x7e0484) == 2 && at(0x7e062b) != 5)
            song = console_.rom().song(0x0c);
        else if (at(0x7e0484) != 2 && at(Level) == 0x10)
            return;
        else
            song = console_.rom().song(0x0d);
    }
    if (at(ShortSong) & 0x80) {
        console_.sound.loadSong(song);
        return;
    }
    console_.sound.stopSongs();
    console_.sound.loadSong(song);
    if (!(at(Level) & 0x80) && at(Level) != 0x15)
        console_.sound.playLoadedSong();
}

} // namespace pop1snes
