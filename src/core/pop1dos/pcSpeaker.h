#pragma once

// The PC's internal speaker, as PRINCE.EXE plays the sounds of IBM_SND1-2.DAT
// on it (1cc8:6a6c starts one, 1cc8:6add plays it on the timer's
// interrupt): a square wave from the timer's channel 2, one note at a time.
// A sound is its type byte (0x80: it starts again at its end), a word with
// the interrupts a second, then notes of a word and a byte: a frequency in
// Hz and how many interrupts it lasts. Frequency 0 is a rest, 1 sets the
// vibrato of the next notes (the byte), 2 a marker (DS:3189), below 0x13
// the end. Emulated here as samples at the music's rate.

#include <cstdint>
#include <mutex>
#include <vector>

namespace pop1dos {

class PcSpeaker {
public:
    // The samples render() gives, a second
    explicit PcSpeaker(int rate) : rate_(rate) {}

    // Starts a sound (kept by the caller while it plays), in place of the
    // one playing, from `fromMs` milliseconds on.
    void play(const std::vector<uint8_t>* sound, double fromMs = 0);
    // Stops the sound (1cc8:6919).
    void stop();

    // Adds `frames` stereo samples (left, right) of the speaker at `volume`
    // (0 to 1) to `stereo`. Called by the sound output, from its own thread.
    void render(int16_t* stereo, int frames, float volume);

    // How many ticks (1/60 s) a sound lasts, once through; -1 if it is no
    // speaker sound.
    static int lengthTicks(const std::vector<uint8_t>& sound);
    // Whether a sound starts again at its end (its type byte's 0x80).
    static bool loops(const std::vector<uint8_t>& sound) { return !sound.empty() && (sound[0] & 0x80) != 0; }

private:
    void interrupt();       // 1cc8:6add
    void nextNote();        // 1cc8:6b45

    const int rate_;
    std::mutex mutex_;
    const std::vector<uint8_t>* sound_ = nullptr;
    int interruptsPerSecond_ = 0;
    double untilInterrupt_ = 0;     // samples to the next interrupt
    size_t next_ = 0;               // DS:3226: the next note
    int ticksLeft_ = 0;             // DS:3240
    int vibrato_ = 0;               // DS:3241
    int divisor_ = 0;               // DS:323a: the timer's divisor
    int vibratoCount_ = 0;          // DS:323c
    int vibratoStep_ = 0;           // DS:323e: 8.8 fixed point, signed
    int vibratoFraction_ = 0;       // DS:3242
    bool on_ = false;               // the speaker connected to the timer
    double phase_ = 0;              // of the square wave, 0 to 1
    float level_ = 0;               // the speaker's cone, smoothed
};

} // namespace pop1dos
