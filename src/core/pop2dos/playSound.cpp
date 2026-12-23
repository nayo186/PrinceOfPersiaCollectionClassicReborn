// The game's sounds (see play.h), as 1dee does it: during a frame each sound
// asked for (1dee:01c6) waits, the most important kept (its byte in the
// table DS:0d5c, 3 bytes a sound: how it may be cut, its rank, lower first);
// at the frame's end (1dee:04d0) it takes the place of the one playing if
// that one may be cut (1dee:0582). A second line (1dee:01a8) is for the
// songs (a death, a potion, the time). Sound n is the resource 10000 + n:
// digital in DIGISND.DAT, or else a song of MIDISND.DAT for the FM chip.
// The level's music (1dee:03cc) is a third line: short pieces of MIDISND.DAT
// one after the other, chosen by where the prince is and by the fights.

#include "core/pop2dos/play.h"

#include <cmath>

#include "platform/audio.h"
#include "util/midiFile.h"

namespace pop2dos {

namespace {

constexpr int kSoundTable = 0x0d5c;   // + n * 3: how it may be cut, its rank
constexpr int kDeathSongs = 0x0886;   // + kind * 2: the song of each death
constexpr int kMidiSong = 2;          // an SND resource's kind: a song (130: one that loops)
constexpr int kLoops = 0x80;          // the kind's bit for a sound that plays again from the start
constexpr int kMusicFirst = 0x091e;   // + area * 2: the area's first piece of each section (a word each)
constexpr int kMusicCount = 0x092c;   // + area * 2: how many more of each section
constexpr int kFightSection = 0x093a; // + area: its fights' section (-1: none)
constexpr int kMusicMap = 0x56d3;     // + room * 30 + row * 10 + column: the tile's section

} // namespace

Play::~Play()
{
    if (sources_.fm)
        sources_.fm->stop();
    if (sources_.speaker)
        sources_.speaker->stop();
}

void Play::stopSongOut()
{
    // The song line's device stops
    if (sources_.speaker)
        sources_.speaker->stop();
    else if (sources_.fm)
        sources_.fm->stop();
    else
        platform::stopMidi();
}

void Play::setSounds(const SoundSources& sources)
{
    const bool sameDevice = sources.digital == sources_.digital && sources.songs == sources_.songs &&
                            sources.fm == sources_.fm && sources.speaker == sources_.speaker;
    if (sameDevice) {
        sources_ = sources;
        if (sources_.speaker)
            sources_.speaker->setVolume(songIsMusic_ ? sources_.musicVolume : sources_.effectsVolume);
        return;
    }
    // Ours: another device. The song playing goes on, the new one's of the
    // same number, from where it was; what was read for the old one is not
    // used again
    const int n = songPlayingId_;
    double fromMs = double(soundTicks_ - songStarted_) * 1000.0 / 60.0;
    if (songPlaying_ && songLoops_ && songPlaying_->lengthMs > 0)
        fromMs = std::fmod(fromMs, songPlaying_->lengthMs);
    const bool goesOn = n >= 0 && songPlaying_ && fromMs < songPlaying_->lengthMs && lineOf(n) != nullptr &&
                        linePlaying(n, *lineOf(n));
    stopSongOut();
    if (sources_.digital != sources.digital)
        platform::stopSamples();
    songPlaying_ = nullptr;
    songPlayingId_ = -1;
    sources_ = sources;
    soundCache_.clear();
    if (goesOn) {
        int* end = lineOf(n);
        *end = startSound(n, fromMs);
    }
}

int* Play::lineOf(int n)
{
    if (n == playingMusic_)
        return &musicEnd_;
    if (n == playingSong_)
        return &songEnd_;
    if (n == playingSound_)
        return &soundEnd_;
    return nullptr;
}

int Play::soundRank(int n) const
{
    return n >= 0 && n < 0x200 ? program_->byte(kSoundTable + n * 3 + 1) : 0xff;
}

void Play::sound(int n)
{
    // 1dee:01c6: the most important of the frame waits (not the shadow's)
    if ((pendingSound_ == -1 || soundRank(n) <= soundRank(pendingSound_)) && featherFall_ == 0 &&
        char_.charid != 1)
        pendingSound_ = n;
}

void Play::song(int n)
{
    // 1dee:01a8: the first of the frame
    if (pendingSong_ == -1)
        pendingSong_ = n;
}

void Play::deathSong()
{
    // 1dee:0002: the song of his kind of death (DS:5cb8, 12dc:0794)
    song(program_->word(kDeathSongs + deathKind_ * 2));
}

bool Play::soundPlaying(int n) const
{
    // 2129:8426
    return n >= 0 && ((n == playingSound_ && linePlaying(n, soundEnd_)) || (n == playingSong_ && linePlaying(n, songEnd_)) ||
                      (n == playingMusic_ && linePlaying(n, musicEnd_)));
}

bool Play::linePlaying(int n, int end) const
{
    // a song until its sequence ends (2129:33ce, DS:209e, cleared by the
    // player at its end); a digital sound by its length
    const auto found = soundCache_.find(10000 + n);
    if (found != soundCache_.end() && found->second.song && found->second.song.get() == songPlaying_) {
        if (found->second.tune && sources_.speaker)
            return sources_.speaker->playing(found->second.tune.get());
        if (!found->second.tune && sources_.fm)
            return sources_.fm->playing(found->second.song.get());
    }
    return soundTicks_ < end;
}

bool Play::mayReplace(int playing, int wanted) const
{
    // 1dee:0582: kind 0 is not cut; 1 by another more important; 2 by
    // one as important
    if (wanted == -1)
        return false;
    if (soundPlaying(playing)) {
        const int kind = program_->byte(kSoundTable + playing * 3);
        if (((kind != 1 || playing == wanted) && kind != 2) || soundRank(playing) < soundRank(wanted))
            return false;
    }
    return true;
}

void Play::playSounds()
{
    // 1dee:04d0, at the frame's end
    if (mayReplace(playingSound_, pendingSound_)) {
        stopSound(playingSound_);
        playingSound_ = pendingSound_;
        soundEnd_ = startSound(pendingSound_);
    }
    pendingSound_ = -1;
    if (pendingSong_ != -1) {
        stopSound(playingSong_);
        playingSong_ = pendingSong_;
        songEnd_ = startSound(pendingSong_);
        // 1dee:0826: a song (kind 2) is the music's until it ends
        const auto found = soundCache_.find(10000 + pendingSong_);
        if (found != soundCache_.end() && found->second.song) {
            musicSong_ = pendingSong_;
            musicSection_ = -1;
        }
        pendingSong_ = -1;
    }
}

void Play::stopSounds()
{
    // 2129:83d2(0)
    stopSound(playingSound_);
    stopSound(playingSong_);
    stopSound(playingMusic_);
    playingSound_ = playingSong_ = pendingSound_ = pendingSong_ = playingMusic_ = -1;
}

void Play::stopSound(int n)
{
    if (n < 0 || !soundPlaying(n))
        return;
    if (sources_.digital && !sources_.digital->resource("\0SND", 10000 + n).empty()) {
        platform::stopSamples();
    } else {
        stopSongOut();
        songPlaying_ = nullptr;
        songPlayingId_ = -1;
    }
}

int Play::startSound(int n, double fromMs)
{
    // 1dee:053c: the tick it ends at (ours: from `fromMs` on)
    if (n < 0)
        return 0;
    const int id = 10000 + n;
    auto found = soundCache_.find(id);
    if (found == soundCache_.end()) {
        Sound loaded;
        std::vector<uint8_t> data;
        if (sources_.digital)
            data = sources_.digital->resource("\0SND", id);
        if (!data.empty()) {
            auto digital = std::make_unique<DigitalSound>();
            if (decodeDigitalSound(data, *digital))
                loaded.digital = std::move(digital);
        } else if (sources_.songs) {
            data = sources_.songs->resource("\0SND", id);
            auto midi = std::make_unique<util::MidiSong>();
            auto tune = std::make_unique<SpeakerTune>();
            std::string why;
            if (data.size() > 1 && (data[0] & 0x7f) == kMidiSong &&
                util::readMidiFile(data.data() + 1, data.size() - 1, *midi, why)) {
                loaded.song = std::move(midi);
                loaded.loops = (data[0] & kLoops) != 0;
            } else if (sources_.speaker && readSpeakerTune(data, *tune)) {
                // the speaker's (its time and marks as a song's)
                *midi = tune->timeline;
                loaded.song = std::move(midi);
                loaded.loops = tune->loops;
                loaded.tune = std::move(tune);
            }
        }
        found = soundCache_.emplace(id, std::move(loaded)).first;
    }
    const Sound& sound = found->second;
    soundLog_ += " sound " + std::to_string(n);
    double seconds = 0;
    if (sound.digital && sound.digital->rate > 0) {
        platform::playSamples(sound.digital->samples, sound.digital->rate);
        seconds = double(sound.digital->samples.size()) / sound.digital->rate;
    } else if (sound.song) {
        // (the speaker has one voice: a sound takes the song's place)
        songIsMusic_ = n != playingSound_;
        if (sound.tune && sources_.speaker)
            sources_.speaker->play(sound.tune.get(),
                                   songIsMusic_ ? sources_.musicVolume : sources_.effectsVolume, fromMs);
        else if (sources_.fm)
            sources_.fm->play(sound.song.get(), sound.loops, fromMs);
        else
            platform::playMidi(*sound.song, fromMs);
        songPlaying_ = sound.song.get();
        songPlayingId_ = n;
        songLoops_ = sound.loops;
        songStarted_ = soundTicks_ - int(fromMs * 60.0 / 1000.0);
        seconds = (sound.song->lengthMs - fromMs) / 1000.0;
    } else {
        return 0;
    }
    return soundTicks_ + int(seconds * 60.0) + 1;
}

void Play::levelMusic()
{
    // 1dee:03cc (the prince in a room)
    if (kid_.room == 0 || !musicWanted())
        return;
    const int area = int(view_.level().area());
    const int firsts = program_->word(kMusicFirst + area * 2);
    if (firsts == 0)
        return;
    const int fightSection = int8_t(program_->byte(kFightSection + area));
    const bool fight = fightSection != -1 && musicFight();
    int piece = specialMusic(fight);
    int section = -1;
    if (piece == -1) {
        if (fight) {
            section = fightSection;
        } else {
            // 12dc:07d4: the row's first tile
            const int row = kid_.currRow;
            const int tile = int8_t((row < 0 ? row * 10 + 9 : row * 10) + kid_.currCol);
            section = int8_t(view_.level().at(kMusicMap + kid_.room * 30 + tile));
        }
        const int first = program_->word(firsts + section * 2);
        const int count = program_->word(program_->word(kMusicCount + area * 2) + section * 2);
        piece = random(count) + first;
        // not the same twice (the last but one goes back to the first)
        if (musicSong_ == piece)
            piece = first + count == piece ? first : piece + 1;
    }
    // 1dee:053c
    stopSound(playingMusic_);
    playingMusic_ = piece;
    musicEnd_ = startSound(piece);
    musicSection_ = int8_t(section);
    musicSong_ = piece;
}

bool Play::musicWanted()
{
    // 1dee:0700 (the music on: always, for now)
    if (kid_.alive >= 0 || musicBlocked())
        return false;
    if (!soundPlaying(musicSong_))
        return true;
    // a song of its own: until it ends (in level 8 the one of 0xff too)
    if (musicSection_ == -1 && (number_ != 8 || !soundPlaying(0xff)))
        return false;
    const int fightSection = int8_t(program_->byte(kFightSection + int(view_.level().area())));
    const bool fight = fightSection != -1 && musicFight();
    if (fight)
        return musicSection_ < fightSection;
    // the fight's piece cut when it is over, if no more guards come
    if (fightSection == -1 || musicSection_ < fightSection)
        return false;
    if (pendingSpawn(kid_.currRow, kid_.room) != 0)
        return false;
    return number_ != 8 || !soundPlaying(0xff);
}

void Play::areaSong()
{
    // 1dee:001c: the area's own song (1dee:0284: 0x1e the temple, 0x1d the
    // ruins, 0x1c the others, none in the desert) on the second line
    const Area area = view_.level().area();
    if (area != Area::Desert)
        song(area == Area::Temple ? 0x1e : area == Area::Ruins ? 0x1d : 0x1c);
}

bool Play::musicBlocked()
{
    // 1dee:0696
    if (kid_.alive > 0)
        return true;
    // 1dee:02ce: the area's own song (1dee:0284; none in the desert)
    const Area area = view_.level().area();
    if (area != Area::Desert &&
        soundPlaying(area == Area::Temple ? 0x1e : area == Area::Ruins ? 0x1d : 0x1c))
        return true;
    const Character& first = slots_[0];
    if (view_.level().at(0x441e) == 2 && specialRoom(first.room) &&
        (first.seqStarted == 0x58 || first.seqStarted == 0x66 || first.seqStarted == 0xd8))
        return true;
    return (kid_.room == 0x10 && number_ == 9) || (kid_.room == 9 && number_ == 8 && kid_.currCol > 7);
}

bool Play::musicFight()
{
    // OVL1 039994 (Char the prince for 12dc:1ac2)
    if (kid_.special == 0xd || kid_.charid == 1 || kid_.action == 3 || kid_.action == 4)
        return false;
    const Character saved = char_;
    char_ = kid_;
    const bool dead = isDeadFrame(kid_.frame);
    char_ = saved;
    if (dead)
        return false;
    const int count = guardCount(kid_.room);
    for (int i = 0; i < count && i < int(slots_.size()); ++i) {
        const Character& guard = slots_[size_t(i)];
        if (guard.alive >= 0 || guard.kind23 <= 0 || guard.charid == 11)
            continue;
        if (guard.charid != 7 && guard.charid != 8)
            return true;
        // the flying ones only once they come (their record's +0x11)
        const int at = guardEntry(i, guard.room);
        const int state = at != 0 ? view_.level().at(at + 0x11) : 0;
        if (state == 1 || state == 3)
            return true;
    }
    return false;
}

int Play::specialMusic(bool fight) const
{
    // 1dee:0606
    if (fight && number_ == 5 && (drawnRoom_ == 10 || drawnRoom_ == 7 || drawnRoom_ == 12))
        return 0x40;
    if (fight && slots_[0].charid == 12)
        return 0xc6;
    if (fight && slots_[0].charid == 10)
        return 0xc7;
    if (kid_.charid == 1 && kid_.hitPoints > 2)
        return 0x3c;
    if (number_ == 13 && (drawnRoom_ == 4 || drawnRoom_ == 0x1d))
        return 0x3d;
    return -1;
}

void Play::seqSound(int n)
{
    // 12dc:0716: the sequences' sounds; 1 a step, the two steps one after
    // the other (none in the desert)
    if (n == 1) {
        ++footsteps_;
        if (view_.level().area() != Area(1))
            sound(footsteps_ % 2 + 0x17);
        // (the skeleton's own in its rooms: 3e49:11f8, with it)
    } else if (n != 0) {
        if (n > 0x111)
            return;
        if (n == 0x10f)
            song(0x10f);
        else
            sound(n);
        return;
    }
    if (char_.charid == 0)
        isLooseShaken_ = true;   // the guards hear him (DS:6140)
}

void Play::swordClash()
{
    // 1dee:0164: the swords meet (his or his opponent's frame 0xa7)
    const int opponent = kid_.opponent;
    if (opponent < 0 || opponent >= guardCount(drawnRoom_))
        return;
    const Character& guard = slots_[size_t(opponent)];
    if ((kid_.frame == 0xa7 || guard.frame == 0xa7) && guard.charid != 7 && guard.charid != 8)
        sound(0xc);
}

} // namespace pop2dos
