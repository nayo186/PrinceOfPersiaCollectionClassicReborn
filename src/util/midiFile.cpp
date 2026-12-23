#include "util/midiFile.h"

#include <algorithm>

namespace util {

namespace {
struct Reader {
    const uint8_t* data;
    size_t size;
    size_t at = 0;

    bool has(size_t count) const { return at + count <= size; }
    uint32_t big(int bytes)
    {
        uint32_t value = 0;
        for (int i = 0; i < bytes; ++i)
            value = (value << 8) | data[at++];
        return value;
    }
    bool variable(uint32_t& value)
    {
        value = 0;
        for (int i = 0; i < 4; ++i) {
            if (!has(1))
                return false;
            const uint8_t byte = data[at++];
            value = (value << 7) | (byte & 0x7F);
            if (!(byte & 0x80))
                return true;
        }
        return false;
    }
};

// An event in MIDI ticks, before the tempo is applied
struct TickEvent {
    uint64_t tick = 0;
    int order = 0;          // keeps the file's order for events at the same tick
    bool tempo = false;
    uint32_t microsPerQuarter = 0;
    bool cuePoint = false;
    MidiMessage message;
};

bool readTrack(Reader& file, size_t end, int& order, std::vector<TickEvent>& events, uint64_t& lastTick)
{
    Reader track{ file.data, end, file.at };
    uint64_t tick = 0;
    uint8_t running = 0;
    while (track.at < end) {
        uint32_t delta = 0;
        if (!track.variable(delta))
            return false;
        tick += delta;
        if (!track.has(1))
            return false;
        uint8_t status = track.data[track.at];
        if (status & 0x80)
            ++track.at;
        else if (running)
            status = running;
        else
            return false;
        if (status == 0xFF) {
            if (!track.has(1))
                return false;
            const uint8_t type = track.data[track.at++];
            uint32_t length = 0;
            if (!track.variable(length) || !track.has(length))
                return false;
            if (type == 0x51 && length == 3) {
                TickEvent event;
                event.tick = tick;
                event.order = order++;
                event.tempo = true;
                event.microsPerQuarter = Reader{ track.data, end, track.at }.big(3);
                events.push_back(event);
            } else if (type == 0x07) {
                TickEvent event;
                event.tick = tick;
                event.order = order++;
                event.cuePoint = true;
                event.message.sysex.assign(track.data + track.at, track.data + track.at + length);
                events.push_back(event);
            }
            track.at += length;
            lastTick = std::max(lastTick, tick);
            if (type == 0x2F)
                break;
            continue;
        }
        if (status == 0xF0 || status == 0xF7) {
            uint32_t length = 0;
            if (!track.variable(length) || !track.has(length))
                return false;
            TickEvent event;
            event.tick = tick;
            event.order = order++;
            event.message.status = status;
            event.message.sysex.assign(track.data + track.at, track.data + track.at + length);
            events.push_back(event);
            track.at += length;
            lastTick = std::max(lastTick, tick);
            continue;
        }
        running = status;
        const int kind = status & 0xF0;
        const int dataBytes = (kind == 0xC0 || kind == 0xD0) ? 1 : 2;
        if (!track.has(size_t(dataBytes)))
            return false;
        TickEvent event;
        event.tick = tick;
        event.order = order++;
        event.message.status = status;
        event.message.data1 = track.data[track.at++] & 0x7F;
        if (dataBytes == 2)
            event.message.data2 = track.data[track.at++] & 0x7F;
        events.push_back(event);
        lastTick = std::max(lastTick, tick);
    }
    file.at = end;
    return true;
}
} // namespace

bool readMidiFile(const uint8_t* data, size_t size, MidiSong& song, std::string& error,
                  bool endWithFirstTrack)
{
    song = MidiSong();
    Reader file{ data, size };
    if (!file.has(14) || file.big(4) != 0x4D546864 /* MThd */) {
        error = "not a MIDI file";
        return false;
    }
    const uint32_t headerLength = file.big(4);
    const uint32_t format = file.big(2);
    const uint32_t tracks = file.big(2);
    const uint32_t division = file.big(2);
    file.at = 8 + headerLength;
    if (format > 1 || (division & 0x8000) || division == 0) {
        error = "MIDI format or time division not supported";
        return false;
    }
    std::vector<TickEvent> events;
    uint64_t lastTick = 0;
    uint64_t firstTrackEnd = 0;
    bool firstTrackRead = false;
    int order = 0;
    for (uint32_t t = 0; t < tracks; ++t) {
        if (!file.has(8)) {
            error = "MIDI file cut short";
            return false;
        }
        const uint32_t id = file.big(4);
        const uint32_t length = file.big(4);
        if (!file.has(length)) {
            error = "MIDI track cut short";
            return false;
        }
        const size_t end = file.at + length;
        if (id != 0x4D54726B /* MTrk */) {
            file.at = end;
            continue;
        }
        uint64_t trackEnd = 0;
        if (!readTrack(file, end, order, events, trackEnd)) {
            error = "bad MIDI track";
            return false;
        }
        lastTick = std::max(lastTick, trackEnd);
        if (!firstTrackRead) {
            firstTrackRead = true;
            firstTrackEnd = trackEnd;
        }
    }
    if (endWithFirstTrack && firstTrackRead) {
        lastTick = firstTrackEnd;
        events.erase(std::remove_if(events.begin(), events.end(),
                                    [&](const TickEvent& e) { return e.tick >= firstTrackEnd; }),
                     events.end());
    }
    std::stable_sort(events.begin(), events.end(), [](const TickEvent& a, const TickEvent& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
    });
    // Ticks to milliseconds, tempo by tempo (120 beats a minute until the first)
    double microsPerTick = 500000.0 / division;
    uint64_t tempoTick = 0;
    double tempoMs = 0;
    auto toMs = [&](uint64_t tick) { return tempoMs + double(tick - tempoTick) * microsPerTick / 1000.0; };
    for (const TickEvent& event : events) {
        if (event.tempo) {
            tempoMs = toMs(event.tick);
            tempoTick = event.tick;
            microsPerTick = double(event.microsPerQuarter) / division;
            continue;
        }
        if (event.cuePoint) {
            song.cuePoints.push_back({toMs(event.tick), event.message.sysex});
            continue;
        }
        MidiMessage message = event.message;
        message.timeMs = toMs(event.tick);
        song.messages.push_back(message);
    }
    song.lengthMs = toMs(lastTick);
    return true;
}

} // namespace util
