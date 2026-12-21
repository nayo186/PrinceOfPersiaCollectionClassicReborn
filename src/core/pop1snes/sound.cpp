#include "core/pop1snes/sound.h"

#include <algorithm>
#include <cstdio>

namespace pop1snes {

namespace {
constexpr uint32_t kProgram = 0x0299a1;      // the sound program (02:9826 sends it)
constexpr uint32_t kProgramSize = 0x10ae;
constexpr uint16_t kProgramStart = 0x0460;   // where it goes and starts
constexpr uint32_t kResources = 0x1d8000;    // the sound's resources (00:99a1), 3 bytes each
constexpr int kEffects = 0x2e;               // effects 0x2e on: a channel stopped
constexpr double kSampleRate = 32000;
constexpr double kFrameRate = 60;           // the program's frames (the console: 60.1)
// The reserve kept before the sound plays (and again when it ran out): twice
// what the output asks for at once lately, so that it never comes short (on
// Linux it asks for much more at a time than on Windows); at least 2 frames,
// at most 1/4 second. Never more than twice the reserve is kept waiting: the
// rest is thrown away, so that a sound is heard when it happens
constexpr int kLeastReserve = 32000 / 30, kMostReserve = 32000 / 4;

// The next address of the ROM (bank 00-3f, the upper halves)
uint32_t advance(uint32_t address, uint32_t bytes)
{
    uint32_t offset = ((address >> 16) & 0x7f) * 0x8000 + (address & 0x7fff) + bytes;
    return ((offset / 0x8000) << 16) | 0x8000 | (offset % 0x8000);
}
} // namespace

uint32_t Sound::resource(int n) const
{
    const uint32_t entry = kResources + uint32_t(n) * 3;
    return uint32_t(rom_.word(entry)) | uint32_t(rom_.byte(entry + 2)) << 16;
}

uint8_t Sound::next(uint32_t& address) const
{
    const uint8_t value = rom_.byte(address);
    address = advance(address, 1);
    return value;
}

// ---------------------------------------------------------------- the ports

void Sound::produce(int cycles)
{
    apu_.run(cycles);
    std::vector<int16_t> made = apu_.takeSamples();
    frameSamples_ -= double(made.size() / 2);
    std::lock_guard<std::mutex> lock(mutex_);
    buffer_.insert(buffer_.end(), made.begin(), made.end());
    const size_t mostKept = size_t(reserve_) * 2 * 2;   // left and right
    if (buffer_.size() > mostKept)
        buffer_.erase(buffer_.begin(), buffer_.begin() + std::ptrdiff_t(buffer_.size() - mostKept));
}

void Sound::waitPort(int port, uint8_t value)
{
    // the main processor spins on the port; the sound unit runs meanwhile
    for (int guard = 0; !failed_ && apu_.readPort(port) != value; ++guard) {
        produce(32);
        if (guard > 100000) {   // about 3 seconds of the sound unit: it does not answer
            std::fprintf(stderr, "sound: the sound unit does not answer (port %d)\n", port);
            failed_ = true;
        }
    }
}

void Sound::command(uint8_t value)
{
    waitPort(1, 0);
    apu_.writePort(0, value);
    apu_.writePort(1, 1);
    waitPort(1, 2);
    apu_.writePort(1, 0);
}

void Sound::send(uint8_t value)
{
    apu_.writePort(0, value);
    waitPort(1, 1);
    apu_.writePort(1, 1);
    waitPort(1, 2);
    apu_.writePort(1, 0);
}

int Sound::songState()
{
    if (failed_ || !started_)
        return 0;
    command(0x13);
    return receive();
}

uint8_t Sound::receive()
{
    waitPort(1, 1);
    apu_.writePort(1, 1);
    const uint8_t value = apu_.readPort(0);
    waitPort(1, 2);
    apu_.writePort(1, 0);
    return value;
}

void Sound::sendSize(uint16_t value)
{
    waitPort(1, 3);
    apu_.writePort(2, uint8_t(value));
    apu_.writePort(3, uint8_t(value >> 8));
    apu_.writePort(1, 1);
    waitPort(1, 2);
    apu_.writePort(1, 0);
}

// 02:9929: up to three bytes each time (ports 0, 2 and 3), counted on port 1
void Sound::streamBytes(const std::vector<uint8_t>& bytes)
{
    waitPort(1, 0);
    uint8_t count = 1;
    size_t i = 0;
    while (i < bytes.size() && !failed_) {
        apu_.writePort(0, bytes[i++]);
        if (i < bytes.size())
            apu_.writePort(2, bytes[i++]);
        if (i < bytes.size())
            apu_.writePort(3, bytes[i++]);
        apu_.writePort(1, count);
        waitPort(1, count);
        ++count;
    }
    apu_.writePort(1, 1);
    waitPort(1, 2);
    apu_.writePort(1, 0);
}

void Sound::stream(uint32_t& source, uint32_t bytes)
{
    std::vector<uint8_t> data(bytes);
    for (uint8_t& b : data)
        b = next(source);
    streamBytes(data);
}

// ---------------------------------------------------------------- the library

// 02:9490 (music, after command 2, at 3f00) and 02:9669 (effects, at 0):
// the list of the instruments' samples (each two words: their sizes made
// addresses) and the samples
void Sound::sendInstruments(uint32_t& source, uint16_t base)
{
    const int count = next(source);
    if (count == 0)
        return;
    std::vector<uint16_t> words(size_t(count) * 2);
    for (uint16_t& w : words) {
        const uint8_t lo = next(source);
        w = uint16_t(lo | next(source) << 8);
    }
    std::vector<uint8_t> list;
    uint16_t address = base;
    for (uint16_t w : words) {
        list.push_back(uint8_t(address));
        list.push_back(uint8_t(address >> 8));
        address = uint16_t(address + w);
    }
    sendSize(uint16_t(count * 4));
    streamBytes(list);
    const uint16_t size = uint16_t(address - base);
    sendSize(size);
    stream(source, size);
}

void Sound::clearChannels()
{
    for (uint8_t& c : channels_)
        c = 0;
    command(0x12);
    send(0);
    int busy = apu_.readPort(2);
    for (int c = 0; c < 8; ++c) {
        const bool on = busy & 1;
        busy >>= 1;
        if (on)
            stopChannel(c, uint8_t(busy));
    }
}

void Sound::refreshChannels()
{
    command(0x12);
    send(0);
    const int busy = apu_.readPort(2);
    for (int c = 0; c < 8; ++c)
        if (!(busy & (1 << c)))
            channels_[c] = 0;
}

void Sound::stopChannel(int channel, uint8_t value)
{
    channels_[channel] = value;
    command(0x0e);
    send(uint8_t(channel));
}

void Sound::start()
{
    apu_.reset();
    failed_ = false;
    // 02:9826: the program through the boot code of the sound unit (here
    // straight into its memory), then started at 0460
    for (uint32_t k = 0; k < kProgramSize; ++k)
        apu_.ram()[kProgramStart + k] = rom_.byte(kProgram + k);
    const uint8_t last = uint8_t(kProgramSize & 0xff) + 1;   // the count the boot code saw last
    apu_.writePort(0, last);
    apu_.writePort(1, 0);
    apu_.writePort(2, uint8_t(kProgramStart));
    apu_.writePort(3, uint8_t(kProgramStart >> 8));
    apu_.setOutPort(0, last);
    apu_.setOutPort(1, 0xbb);
    apu_.start(kProgramStart);
    produce(1400);
    waitPortChange(0, last);
    clearChannels();
    refreshChannels();

    // 02:91f4: 00:f910 (no music instruments), 00:f8d6, 00:f87c, 00:f8f1
    command(2);
    sendSize(0);
    stopSongs();
    command(2);
    uint32_t music = resource(2);
    sendInstruments(music, 0x3f00);

    // 02:95ff: the effects' 0x2e settings (resource 1) and instruments (0)
    clearChannels();
    command(0x0c);
    uint32_t bank = resource(1);
    next(bank);
    next(bank);
    const uint8_t lo = next(bank);
    const uint16_t offset = uint16_t(lo | next(bank) << 8);
    uint32_t settings = advance(resource(1), offset);
    next(settings);
    next(settings);
    send(kEffects);
    for (int e = 0; e < kEffects; ++e) {
        send(uint8_t(next(settings) + 0x40));
        for (int k = 0; k < 10; ++k)
            send(next(settings));
    }
    uint32_t effects = resource(0);
    sendInstruments(effects, 0);
    started_ = !failed_;
}

void Sound::waitPortChange(int port, uint8_t value)
{
    for (int guard = 0; !failed_ && apu_.readPort(port) == value; ++guard) {
        produce(32);
        if (guard > 100000) {
            std::fprintf(stderr, "sound: the sound program does not start\n");
            failed_ = true;
        }
    }
}

void Sound::loadSongIn(int place, int n)
{
    uint32_t source = resource(n + 3);
    const uint8_t lo = next(source);
    const uint16_t size = uint16_t(lo | next(source) << 8);
    command(3);
    send(uint8_t(place));
    sendSize(size);
    stream(source, size);
}

void Sound::stopSongs()
{
    if (!started_) return;
    command(0);
}

// 00:f8a5 (and f8ca, f95b, f980): the songs there are, as the ROM's code
// has them (0x22 in the American ROM, 0x21 in the Japanese)
int Sound::songs() const
{
    return rom_.byte(0x00f8a6);
}

void Sound::loadSong(int n)
{
    if (!started_) return;
    song_ = n;
    if (n < songs())
        loadSongIn(0, n);
}

void Sound::playLoadedSong()
{
    if (!started_) return;
    if (song_ < songs()) {
        command(1);
        send(0);
    }
}

void Sound::playSong(int n)
{
    stopSongs();
    loadSong(n);
    playLoadedSong();
}

void Sound::playShortSong(int n)
{
    if (!started_) return;
    stopSongs();
    shortSong_ = n;
    if (n < songs()) {
        loadSongIn(1, n);
        command(1);
        send(1);
    }
}

void Sound::fadeSong()
{
    if (!started_) return;
    volume_ = 5;
    command(4);
    send(volume_);
}

void Sound::pause()
{
    if (!started_) return;
    command(0x10);
    sendEffect(0xff, 6);
    sendEffect(0x1d, 7);
}

void Sound::resume()
{
    if (!started_) return;
    command(0x11);
}

uint32_t Sound::effectEntry(int n) const
{
    const uint32_t bank = resource(1);
    const uint16_t offset = rom_.word(bank + 0x13);
    return advance(advance(bank, offset), uint32_t(n) * 3 + 2);
}

void Sound::queueEffect(int n)
{
    if (n == 0xff) {
        queuedPriority_[0] = queuedPriority_[1] = 0;
        queued_[0] = queued_[1] = 0xff;
        return;
    }
    if (!started_ || n >= kEffects)
        return;
    const uint8_t priority = rom_.byte(effectEntry(n));
    int slot = -1;
    if (queued_[0] == 0xff) slot = 0;
    else if (queued_[1] == 0xff) slot = 1;
    else if (priority >= queuedPriority_[0]) slot = 0;
    else if (priority >= queuedPriority_[1]) slot = 1;
    if (slot < 0)
        return;
    queuedPriority_[slot] = priority;
    queued_[slot] = uint8_t(n);
}

void Sound::sendEffects()
{
    if (!started_) return;
    if (queued_[0] != 0xff)
        sendEffect(queued_[0], 6);
    if (queued_[1] != 0xff)
        sendEffect(queued_[1], 7);
}

void Sound::setMono(int value)
{
    if (!started_)
        return;
    // 02:9592: command 0x14 and its value
    command(0x14);
    send(uint8_t(value));
}

// 02:9320 and 02:97ab: the effect's bytes (to the 0 that ends them) sent
// for the channel
void Sound::sendEffect(int n, int channel)
{
    if (n >= kEffects) {
        stopChannel(channel, uint8_t(n));
        return;
    }
    channels_[0] = uint8_t(n);
    refreshChannels();
    uint32_t entry = effectEntry(n);
    const uint8_t priority = next(entry);
    stopChannel(channel, priority);
    const uint8_t lo = next(entry);
    const uint16_t offset = uint16_t(lo | rom_.byte(entry) << 8);
    uint32_t data = advance(resource(1), offset);
    next(data);
    next(data);
    std::vector<uint8_t> bytes;
    for (;;) {
        const uint8_t b = next(data);
        bytes.push_back(b);
        if (b == 0 || bytes.size() > 0x4000)
            break;
    }
    command(0x0d);
    send(uint8_t(channel));
    sendSize(uint16_t(bytes.size()));
    streamBytes(bytes);
    command(0x12);
    send(0);
}

// ---------------------------------------------------------------- output

void Sound::runFrame()
{
    if (!started_)
        return;
    frameSamples_ += kSampleRate / kFrameRate;
    frameSamples_ = std::max(frameSamples_, -kSampleRate / 16);
    if (frameSamples_ >= 1)
        produce(int(frameSamples_) * 32);
}

void Sound::fill(int16_t* stereo, int frames)
{
    std::lock_guard<std::mutex> lock(mutex_);
    // the most asked lately: an old large request is forgotten little by little
    largestAsked_ = std::max(frames, largestAsked_ - largestAsked_ / 64);
    reserve_ = std::clamp(largestAsked_ * 2, kLeastReserve, kMostReserve);
    if (waiting_ && buffer_.size() >= size_t(reserve_) * 2)
        waiting_ = false;
    for (int f = 0; f < frames; ++f) {
        if (buffer_.size() < 2)
            waiting_ = true;   // ran out: the reserve made again first
        if (!waiting_) {
            last_[0] = buffer_.front();
            buffer_.pop_front();
            last_[1] = buffer_.front();
            buffer_.pop_front();
        } else {   // nothing made yet: the last sample, fading
            last_[0] = int16_t(last_[0] * 7 / 8);
            last_[1] = int16_t(last_[1] * 7 / 8);
        }
        stereo[f * 2] = last_[0];
        stereo[f * 2 + 1] = last_[1];
    }
}

} // namespace pop1snes
