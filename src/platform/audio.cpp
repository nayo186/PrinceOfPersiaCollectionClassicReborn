#include "platform/audio.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#endif

namespace platform {

namespace {
SDL_AudioStream* samplesStream = nullptr;
float samplesVolume = 1.0f;
bool muted = false;

// ---- MIDI: a thread sends the song's messages at their times ----

class MidiOut {
public:
    bool open()
    {
#ifdef _WIN32
        if (midiOutOpen(&handle_, MIDI_MAPPER, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
            handle_ = nullptr;
            return false;
        }
        midiOutSetVolume(handle_, 0xFFFFFFFF);  // full volume, both sides
        worker_ = std::thread([this] { run(); });
        return true;
#else
        return false;  // other systems: a synthesizer of ours, later
#endif
    }
    void close()
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            quit_ = true;
            ++generation_;
        }
        wake_.notify_all();
        if (worker_.joinable())
            worker_.join();
#ifdef _WIN32
        if (handle_) {
            silence();
            midiOutClose(handle_);
            handle_ = nullptr;
        }
#endif
    }
    void play(const util::MidiSong& song, double fromMs)
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            song_ = song;
            fromMs_ = fromMs;
            ++generation_;
            playing_ = true;
        }
        wake_.notify_all();
    }
    void stop()
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ++generation_;
            playing_ = false;
        }
        wake_.notify_all();
    }
    void setPaused(bool paused)
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            paused_ = paused;
        }
        wake_.notify_all();
    }
    void setVolume(float volume)
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            volume_ = std::clamp(volume, 0.0f, 1.0f);
            ++volumeEpoch_;
        }
        wake_.notify_all();
    }

private:
    void send(uint8_t status, uint8_t data1, uint8_t data2)
    {
#ifdef _WIN32
        if (handle_)
            midiOutShortMsg(handle_, DWORD(status) | (DWORD(data1) << 8) | (DWORD(data2) << 16));
#endif
    }
    // All notes off and the controllers back to their start, on every channel
    void silence()
    {
        for (uint8_t channel = 0; channel < 16; ++channel) {
            send(uint8_t(0xB0 | channel), 120, 0);  // all sound off
            send(uint8_t(0xB0 | channel), 123, 0);  // all notes off
            send(uint8_t(0xB0 | channel), 121, 0);  // reset controllers
        }
    }
    // A message of the song, keeping the notes held and the channels' volume
    // (the song's own, scaled by the music volume)
    void sendTracked(const util::MidiMessage& message, bool notes)
    {
        const int channel = message.status & 0x0F;
        const int kind = message.status & 0xF0;
        if (kind == 0x90 || kind == 0x80) {
            if (!notes)
                return;
            const bool on = kind == 0x90 && message.data2 != 0;
            held_[size_t(channel)][message.data1 & 0x7F] = on ? message.data2 : 0;
            const bool quiet = muted && on;
            send(message.status, message.data1, quiet ? 0 : message.data2);
            return;
        }
        if (kind == 0xB0 && message.data1 == 7) {
            channelVolume_[size_t(channel)] = message.data2;
            send(message.status, 7, scaledVolume(channel));
            return;
        }
        send(message.status, message.data1, message.data2);
    }
    uint8_t scaledVolume(int channel) const
    {
        return uint8_t(std::lround(channelVolume_[size_t(channel)] * sentVolume_));
    }
    void sendVolumes()
    {
        for (int channel = 0; channel < 16; ++channel)
            send(uint8_t(0xB0 | channel), 7, scaledVolume(channel));
    }
    void notesOff()
    {
        for (uint8_t channel = 0; channel < 16; ++channel) {
            send(uint8_t(0xB0 | channel), 120, 0);
            send(uint8_t(0xB0 | channel), 123, 0);
        }
    }
    void notesAgain()
    {
        for (int channel = 0; channel < 16; ++channel) {
            for (int note = 0; note < 128; ++note) {
                const uint8_t velocity = held_[size_t(channel)][size_t(note)];
                if (velocity != 0 && !muted)
                    send(uint8_t(0x90 | channel), uint8_t(note), velocity);
            }
        }
    }
    void run()
    {
        using Clock = std::chrono::steady_clock;
        std::unique_lock<std::mutex> lock(mutex_);
        unsigned heard = generation_;
        while (!quit_) {
            wake_.wait(lock, [&] { return quit_ || generation_ != heard; });
            if (quit_)
                break;
            heard = generation_;
            lock.unlock();
            silence();
            lock.lock();
            if (!playing_ || generation_ != heard)
                continue;
            const util::MidiSong song = song_;
            const double fromMs = fromMs_;
            for (auto& channel : held_)
                channel.fill(0);
            channelVolume_.fill(100);
            sentVolume_ = volume_;
            unsigned volumeSeen = volumeEpoch_;
            lock.unlock();
            sendVolumes();
            // From the middle of the song: what was set before that point,
            // without its notes
            size_t next = 0;
            while (next < song.messages.size() && song.messages[next].timeMs < fromMs) {
                if (song.messages[next].status < 0xF0)
                    sendTracked(song.messages[next], false);
                ++next;
            }
            lock.lock();
            auto start = Clock::now() - std::chrono::microseconds(int64_t(fromMs * 1000.0));
            while (next < song.messages.size()) {
                const util::MidiMessage& message = song.messages[next];
                const auto when = start + std::chrono::microseconds(int64_t(message.timeMs * 1000.0));
                const bool woken = wake_.wait_until(lock, when, [&] {
                    return quit_ || generation_ != heard || paused_ || volumeEpoch_ != volumeSeen;
                });
                if (quit_ || generation_ != heard)
                    break;
                if (woken && volumeEpoch_ != volumeSeen) {
                    volumeSeen = volumeEpoch_;
                    sentVolume_ = volume_;
                    lock.unlock();
                    sendVolumes();
                    lock.lock();
                    continue;
                }
                if (woken && paused_) {
                    // Paused: the notes stop, the song's time with them; they
                    // sound again where they were
                    const auto pausedAt = Clock::now();
                    lock.unlock();
                    notesOff();
                    lock.lock();
                    wake_.wait(lock, [&] { return quit_ || generation_ != heard || !paused_; });
                    if (quit_ || generation_ != heard)
                        break;
                    start += Clock::now() - pausedAt;
                    lock.unlock();
                    notesAgain();
                    lock.lock();
                    continue;
                }
                lock.unlock();
                // System exclusive: the AdLib driver's, not for a synthesizer
                if (message.status < 0xF0)
                    sendTracked(message, true);
                lock.lock();
                ++next;
            }
        }
    }

#ifdef _WIN32
    HMIDIOUT handle_ = nullptr;
#endif
    std::thread worker_;
    std::mutex mutex_;
    std::condition_variable wake_;
    util::MidiSong song_;
    double fromMs_ = 0;
    unsigned generation_ = 0;
    bool playing_ = false;
    bool paused_ = false;
    bool quit_ = false;
    float volume_ = 1.0f;
    unsigned volumeEpoch_ = 0;
    // Used by the thread only
    float sentVolume_ = 1.0f;
    std::array<std::array<uint8_t, 128>, 16> held_{};
    std::array<int, 16> channelVolume_{};
};

MidiOut midi;
bool midiOpen = false;

// ---- Music made by the game: a stream that asks for it as it plays ----
SDL_AudioStream* musicStream = nullptr;
int musicRate = 0;
MusicSource musicSource;
std::vector<int16_t> musicBuffer;

void SDLCALL feedMusic(void*, SDL_AudioStream* stream, int additional, int)
{
    if (additional <= 0 || !musicSource)
        return;
    const int frames = additional / 4 + 1;
    musicBuffer.resize(size_t(frames) * 2);
    musicSource(musicBuffer.data(), frames);
    if (muted)
        std::fill(musicBuffer.begin(), musicBuffer.end(), int16_t(0));
    SDL_PutAudioStreamData(stream, musicBuffer.data(), frames * 4);
}

bool audioPaused = false;   // pauseAudio(true): nothing goes on

void openMusicStream()
{
    if (musicStream || !musicSource || musicRate <= 0 || !SDL_WasInit(SDL_INIT_AUDIO))
        return;
    SDL_AudioSpec spec{ SDL_AUDIO_S16, 2, musicRate };
    musicStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feedMusic, nullptr);
    // (while everything is paused it waits, as the others)
    if (musicStream && !audioPaused)
        SDL_ResumeAudioStreamDevice(musicStream);
    else
        SDL_Log("No music output: %s", SDL_GetError());
}
} // namespace

void setMusicSource(int rate, MusicSource source)
{
    if (musicStream) {
        SDL_DestroyAudioStream(musicStream);
        musicStream = nullptr;
    }
    musicRate = rate;
    musicSource = std::move(source);
    openMusicStream();
}

bool startAudio()
{
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        SDL_Log("SDL audio failed: %s", SDL_GetError());
    } else {
        SDL_AudioSpec spec{ SDL_AUDIO_U8, 1, 11025 };
        samplesStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
        if (samplesStream) {
            SDL_SetAudioStreamGain(samplesStream, samplesVolume);
            SDL_ResumeAudioStreamDevice(samplesStream);
        } else
            SDL_Log("No sound output: %s", SDL_GetError());
    }
    midiOpen = midi.open();
    openMusicStream();
    return samplesStream != nullptr || midiOpen;
}

void stopAudio()
{
    if (midiOpen)
        midi.close();
    midiOpen = false;
    if (musicStream)
        SDL_DestroyAudioStream(musicStream);
    musicStream = nullptr;
    musicSource = nullptr;
    if (samplesStream)
        SDL_DestroyAudioStream(samplesStream);
    samplesStream = nullptr;
}

void playSamples(const std::vector<uint8_t>& samples, int rate)
{
    if (!samplesStream || muted || samples.empty() || rate <= 0)
        return;
    SDL_ClearAudioStream(samplesStream);
    SDL_AudioSpec spec{ SDL_AUDIO_U8, 1, rate };
    SDL_SetAudioStreamFormat(samplesStream, &spec, nullptr);
    SDL_PutAudioStreamData(samplesStream, samples.data(), int(samples.size()));
}

void playMidi(const util::MidiSong& song, double fromMs)
{
    if (midiOpen && !muted)
        midi.play(song, fromMs);
}

void stopSamples()
{
    if (samplesStream)
        SDL_ClearAudioStream(samplesStream);
}

void stopMidi()
{
    if (midiOpen)
        midi.stop();
}

void pauseAudio(bool paused)
{
    audioPaused = paused;
    for (SDL_AudioStream* stream : { samplesStream, musicStream }) {
        if (!stream)
            continue;
        if (paused)
            SDL_PauseAudioStreamDevice(stream);
        else
            SDL_ResumeAudioStreamDevice(stream);
    }
    if (midiOpen)
        midi.setPaused(paused);
}

void setSamplesVolume(float volume)
{
    samplesVolume = std::clamp(volume, 0.0f, 1.0f);
    if (samplesStream)
        SDL_SetAudioStreamGain(samplesStream, samplesVolume);
}

void setMidiVolume(float volume)
{
    midi.setVolume(volume);
}

void muteAudio(bool value)
{
    muted = value;
    if (muted) {
        stopSamples();
        stopMidi();
    }
}

} // namespace platform
