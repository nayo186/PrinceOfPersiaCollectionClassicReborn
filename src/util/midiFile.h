#pragma once

// A standard MIDI file (format 0 or 1) read into the messages to send, each
// at its time in milliseconds from the start, with the tempo changes applied.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace util {

struct MidiMessage {
    double timeMs = 0;
    // A channel message: status byte and its data (1 or 2 bytes, the second
    // 0 when there is only one)
    uint8_t status = 0;
    uint8_t data1 = 0;
    uint8_t data2 = 0;
    // System exclusive (status 0xF0 or 0xF7): its bytes after the length
    std::vector<uint8_t> sysex;
};

// A cue point (meta event 07): what a game reads to follow its song
struct MidiCuePoint {
    double timeMs = 0;
    std::vector<uint8_t> text;
};

struct MidiSong {
    std::vector<MidiMessage> messages;  // in time order
    std::vector<MidiCuePoint> cuePoints;  // in time order
    double lengthMs = 0;                // to the last event (end of track included)
};

// Reads a MIDI file from memory. Returns false if it is not one; `error` says
// why. Meta events other than the tempo and the cue points are skipped. With endWithFirstTrack
// the song ends where the first track does (its end-of-track event): the
// events of the other tracks after it are left out.
bool readMidiFile(const uint8_t* data, size_t size, MidiSong& song, std::string& error,
                  bool endWithFirstTrack = false);

} // namespace util
