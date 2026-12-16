#pragma once

// The sound: the console's sound unit (util::SnesApu) running the ROM's own
// sound program, and the main processor's side of it, as the ROM's sound
// library does it (bank 02's 02:9219 functions and 00:f84b-f9c5): the
// program and the instruments sent at the start, a song loaded and played
// (two places: the level's song and a short one over it), the effects
// queued by priority and sent on two channels. The talk is through the four
// ports, each side waiting for the other; the sound unit runs while waiting.
// The samples it makes are kept for the sound's thread (fill()).

#include <cstdint>
#include <deque>
#include <mutex>
#include <vector>

#include "core/pop1snes/rom.h"
#include "util/snesApu.h"

namespace pop1snes {

class Sound {
public:
    explicit Sound(const Rom& rom) : rom_(rom) {}

    // 00:f84b and 02:91f4: the sound program sent and started, the
    // instruments of the music and of the effects sent
    void start();

    // 00:f993: the song stopped, song n loaded (0-0x21; 0-0x20 in the
    // Japanese ROM) and played
    void playSong(int n);
    // 00:f8d6: the songs stopped
    void stopSongs();
    // 00:f897: song n loaded in the first place (not played)
    void loadSong(int n);
    // 00:f8c5: the first place's song played (if one was loaded)
    void playLoadedSong();
    // 00:f9a0: song n loaded in the second place and played (the short
    // songs over the level's: a potion, the sword, death)
    void playShortSong(int n);
    // 00:f8df: the song fades out
    void fadeSong();
    // 00:f98c (02:959d): what the sound program answers to command 0x13
    // (not 0: the song asked for still plays)
    int songState();
    // Port 3 of the sound unit: not 0 while the short song plays
    bool shortSongPlaying() const { return failed_ ? false : apu_.readPort(3) != 0; }
    // 00:f919 / 00:f93e: everything paused (with the pause's sound), or on again
    void pause();
    void resume();

    // 02:9263 (01:c93a): effect n asked for; the two of highest priority
    // asked in a turn are kept (n 0xff: none)
    void queueEffect(int n);
    // 02:92f3: the effects kept sent, on channels 6 and 7
    void sendEffects();

    // 02:9320: effect n played now on channel 6 or 7 (the menus' sounds)
    void effect(int n, int channel)
    {
        if (started_)
            sendEffect(n, channel);
    }
    // 00:f9ad (02:9219 command 0x0e, 02:935d): the sound in stereo (0) or
    // in mono (not 0), the option of the menu
    void setMono(int value);
    // Not the ROM's: the music's and the effects' volumes (0-100). The
    // effects' samples are numbered from 0x40 (02:95ff sends their numbers
    // + 0x40), the music's below, whatever voice plays them
    void setVolumes(int music, int effects) { apu_.setGroupVolumes(0x40, music, effects); }

    // The sound unit run for one frame of the console (60 a second)
    void runFrame();

    // Not the ROM's (our skip of the start's scenes): while on, the samples
    // made are thrown away, so that frames run at once take the music
    // silently to where they end; turning it on drops those not heard yet
    void setDiscard(bool on);

    // The sound's thread: `frames` stereo samples at 32000 a second
    void fill(int16_t* stereo, int frames);

    // The sound unit (for the tests)
    const util::SnesApu& apu() const { return apu_; }

private:
    int songs() const;   // how many songs the ROM has (00:f8a5)
    // The ports: wait for the sound unit, and the talks of 02:98ac-9929
    void waitPort(int port, uint8_t value);
    void waitPortChange(int port, uint8_t value);
    void command(uint8_t value);                   // 02:98ac
    void send(uint8_t value);                      // 02:98ca
    uint8_t receive();                             // 02:98e8
    void sendSize(uint16_t value);                 // 02:9906
    void stream(uint32_t& source, uint32_t bytes); // 02:9929 (from the ROM)
    void streamBytes(const std::vector<uint8_t>& bytes);
    uint8_t next(uint32_t& address) const;         // 02:97f4
    uint32_t resource(int n) const;                // 00:99a1 (the table at 1d:8000)

    void sendInstruments(uint32_t& source, uint16_t base);  // 02:9490 / 02:9669
    void loadSongIn(int place, int n);             // 02:9516 / 02:9540
    void refreshChannels();                        // 02:95a6
    void clearChannels();                          // 02:95cd
    void stopChannel(int channel, uint8_t value);  // 02:975c
    uint32_t effectEntry(int n) const;             // 02:96e6
    void sendEffect(int n, int channel);           // 02:9320 / 02:97ab
    void produce(int cycles);

    const Rom& rom_;
    util::SnesApu apu_;
    bool started_ = false, failed_ = false;
    uint8_t channels_[8] = {};      // $09a6: what each channel plays
    int song_ = 0xff, shortSong_ = 0xff;   // $0d75, $0d77
    uint8_t queued_[2] = {0xff, 0xff}, queuedPriority_[2] = {};  // $0897/$0898, $0899/$089a
    uint8_t volume_ = 5;            // $09b2

    // The samples made, for the sound's thread
    std::mutex mutex_;
    std::deque<int16_t> buffer_;
    bool discard_ = false;   // setDiscard
    int16_t last_[2] = {};
    double frameSamples_ = 0;       // the samples a frame still owes
};

} // namespace pop1snes
