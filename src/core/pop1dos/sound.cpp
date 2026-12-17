#include "core/pop1dos/sound.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "core/pop1dos/datFile.h"
#include "platform/audio.h"

namespace pop1dos {

namespace {
// Data segment of PRINCE.EXE
constexpr uint16_t kSoundPriority = 0x2626;     // a byte a sound: the lower, the more it counts
constexpr uint16_t kSoundInterruptible = 0x25EC; // a byte a sound: 1 another can cut it

constexpr int kSoundCount = 58;
// A song counts as playing this long after its last event: what the original
// waits for more than the song lasts, measured in a recording of the game
// (title music 54: 1513 ticks for a song of 1458; level 1's 25: 200 for 148)
constexpr int kSongTailTicks = 53;
constexpr uint16_t kFirstResource = 10000;
constexpr uint16_t kAdlibInstruments = 1;       // in PRINCE.DAT, also the Game Blaster's
constexpr uint16_t kTandyInstruments = 2;
// A speaker sound that starts again plays until another one comes
constexpr int kLoopTicks = 0x3FFFFFFF;

std::string withSeparator(const std::string& folder)
{
    if (!folder.empty() && folder.back() != '/' && folder.back() != '\\')
        return folder + '/';
    return folder;
}
} // namespace

bool Sound::load(const std::string& gameFolder, const PrinceExe& exe, std::string& error)
{
    exe_ = &exe;
    sounds_.assign(kSoundCount, Entry());
    interruptible_.assign(kSoundCount, 0);
    for (int id = 0; id < kSoundCount; ++id)
        interruptible_[size_t(id)] = exe.byte(uint16_t(kSoundInterruptible + id));
    nextSound_ = -1;
    currentSound_ = 0;
    digiTicksLeft_ = songTicksLeft_ = 0;
    const std::string folder = withSeparator(gameFolder);
    for (const char* name : { "MIDISND1.DAT", "MIDISND2.DAT", "DIGISND1.DAT", "DIGISND2.DAT", "DIGISND3.DAT" }) {
        if (!loadFile(folder + name, error))
            return false;
    }
    // The music drivers' instruments: PRINCE.DAT resource 1 or 2 (1000:2797)
    DatFile prince;
    instruments_.clear();
    tandyInstruments_.clear();
    if (prince.open(folder + "PRINCE.DAT")) {
        prince.resource(kAdlibInstruments, instruments_);
        prince.resource(kTandyInstruments, tandyInstruments_);
    }
    adlib_.load(exe, instruments_);
    tandy_.load(exe, tandyInstruments_);
    gameBlaster_.load(exe, instruments_);
    playing_ = driver(device_);
    // The speaker's sounds (the setup's "Standard PC Internal Speaker")
    // One more at the end for play_speaker_data
    speakerSounds_.assign(kSoundCount + 1, std::vector<uint8_t>());
    for (const char* name : { "IBM_SND1.DAT", "IBM_SND2.DAT" })
        loadSpeakerFile(folder + name);
    platform::setMusicSource(MusicDriver::kRate, [this](int16_t* stereo, int frames) { renderMusic(stereo, frames); });
    return true;
}

void Sound::loadSpeakerFile(const std::string& path)
{
    DatFile dat;
    if (!dat.open(path))
        return;  // not there: the speaker is silent
    std::vector<uint8_t> data;
    for (int id = 0; id < kSoundCount; ++id) {
        // A speaker sound has neither the digitized (1) nor the MIDI (2) bit
        if (dat.resource(uint16_t(kFirstResource + id), data) && data.size() >= 3 && (data[0] & 3) == 0)
            speakerSounds_[size_t(id)] = data;
    }
}

void Sound::renderMusic(int16_t* stereo, int frames)
{
    MusicDriver* playing = playing_.load();
    if (playing)
        playing->render(stereo, frames);
    else
        std::fill(stereo, stereo + frames * 2, int16_t(0));
    const float music = musicVolume_.load();
    if (music < 1.0f) {
        for (int i = 0; i < frames * 2; ++i)
            stereo[i] = int16_t(stereo[i] * music);
    }
    speaker_.render(stereo, frames, speakerSong_ ? music : effectsVolume_.load());
}

bool Sound::isSong(int id) const
{
    // As the Sound Blaster's files tell it; a sound only the speaker has is
    // an effect
    return sounds_[size_t(id)].type == 2;
}

int Sound::startSpeaker(int id, int fromTicks, bool song)
{
    const std::vector<uint8_t>& data = speakerSounds_[size_t(id)];
    const int length = PcSpeaker::lengthTicks(data);
    if (length < 0) {
        // No such sound on the speaker: the one of its kind there stops
        if (song == speakerSong_)
            speaker_.stop();
        return 0;
    }
    const bool loops = PcSpeaker::loops(data);
    if (!loops && fromTicks >= length)
        return 0;
    // The speaker is one: the sound of the other kind on it stops
    if (song != speakerSong_) {
        if (speakerSong_ && device_ == Device::Speaker)
            songTicksLeft_ = 0;
        if (!speakerSong_ && effectsOnSpeaker(device_))
            digiTicksLeft_ = 0;
    }
    speakerSong_ = song;
    speaker_.play(&data, fromTicks * 1000.0 / 60.0);
    // A sound that starts again plays until another one comes
    return loops ? kLoopTicks : length - fromTicks % length;
}

MusicDriver* Sound::driver(Device device)
{
    switch (device) {
    case Device::SoundBlaster: return &adlib_;
    case Device::Tandy: return &tandy_;
    case Device::GameBlaster: return &gameBlaster_;
    default: return nullptr;
    }
}

bool Sound::effectsOnSpeaker(Device device)
{
    return device == Device::GameBlaster || device == Device::Speaker;
}

int Sound::startSong(int id, int fromTicks)
{
    if (device_ == Device::Speaker)
        return startSpeaker(id, fromTicks, true);
    const Entry& entry = sounds_[size_t(id)];
    if (entry.type != 2 || fromTicks >= entry.ticks)
        return 0;
    const double fromMs = fromTicks * 1000.0 / 60.0;
    if (MusicDriver* music = driver(device_))
        music->play(&entry.song, fromMs);
    else
        platform::playMidi(entry.song, fromMs);
    return entry.ticks - fromTicks;
}

Sound::~Sound()
{
    platform::setMusicSource(0, nullptr);
}

std::vector<int16_t> Sound::renderSong(int id) const
{
    std::vector<int16_t> stereo;
    if (!exe_ || id < 0 || id >= kSoundCount)
        return stereo;
    if (device_ == Device::Speaker) {
        // The speaker's sound once through (or a minute, if it loops)
        const std::vector<uint8_t>& data = speakerSounds_[size_t(id)];
        const int ticks = PcSpeaker::lengthTicks(data);
        if (ticks < 0)
            return stereo;
        const int seconds = PcSpeaker::loops(data) ? 60 : 1;
        const int frames = int((ticks / 60.0 + seconds) * MusicDriver::kRate);
        stereo.assign(size_t(frames) * 2, 0);
        PcSpeaker speaker(MusicDriver::kRate);
        speaker.play(&data);
        speaker.render(stereo.data(), frames, 1.0f);
        return stereo;
    }
    if (sounds_[size_t(id)].type != 2)
        return stereo;
    // A driver of its own, as the game starts it
    std::unique_ptr<MusicDriver> music;
    if (device_ == Device::SoundBlaster) {
        auto adlib = std::make_unique<AdlibMusic>();
        adlib->load(*exe_, instruments_);
        music = std::move(adlib);
    } else if (device_ == Device::Tandy) {
        auto tandy = std::make_unique<TandyMusic>();
        tandy->load(*exe_, tandyInstruments_);
        music = std::move(tandy);
    } else if (device_ == Device::GameBlaster) {
        auto gameBlaster = std::make_unique<GameBlasterMusic>();
        gameBlaster->load(*exe_, instruments_);
        music = std::move(gameBlaster);
    } else {
        return stereo;
    }
    music->play(&sounds_[size_t(id)].song);
    const int frames = int((sounds_[size_t(id)].song.lengthMs / 1000.0 + 1.0) * MusicDriver::kRate);
    stereo.resize(size_t(frames) * 2);
    music->render(stereo.data(), frames);
    return stereo;
}

void Sound::setDevice(Device device)
{
    if (device == device_)
        return;
    // The song stops where it is
    if (MusicDriver* music = driver(device_))
        music->stop();
    platform::stopMidi();
    if (speakerSong_)
        speaker_.stop();
    // The effect playing is cut if it moves (they are short); its time
    // still counts
    if (effectsOnSpeaker(device) != effectsOnSpeaker(device_)) {
        platform::stopSamples();
        if (!speakerSong_)
            speaker_.stop();
    }
    device_ = device;
    playing_ = driver(device_);
    // The song playing goes on, on the new device, from where it was
    if (songTicksLeft_ > 0 && songId_ >= 0 && enabled_)
        songTicksLeft_ = startSong(songId_, songTicks_);
}

void Sound::setVolumes(int music, int effects)
{
    musicVolume_ = std::clamp(music, 0, 100) / 100.0f;
    effectsVolume_ = std::clamp(effects, 0, 100) / 100.0f;
    platform::setSamplesVolume(effectsVolume_);
    platform::setMidiVolume(musicVolume_);
}

void Sound::pause(bool paused)
{
    platform::pauseAudio(paused);
}

bool Sound::loadFile(const std::string& path, std::string& error)
{
    DatFile dat;
    if (!dat.open(path))
        return true;  // not there: those sounds are silent
    std::vector<uint8_t> data;
    for (int id = 0; id < kSoundCount; ++id) {
        if (!dat.resource(uint16_t(kFirstResource + id), data) || data.empty())
            continue;
        Entry entry;
        // The type is told by its low bits only (play_sound_from_buffer,
        // 1cc8:6698): the exit door's sound (15) is 0x81
        const bool v10 = exe_ != nullptr && exe_->isV10();
        if ((data[0] & 1) != 0 && data.size() > (v10 ? 8u : 10u)) {
            // Digitized: type, rate (word), bits, sample count (word), 4 bytes
            // more; then the samples, unsigned 8-bit. The 1.0's header is
            // shorter: type, rate, sample count (word), 2 bytes, bits; it
            // plays only 8 bits (1c79:74f0)
            entry.type = 1;
            entry.rate = data[1] | (data[2] << 8);
            if (v10 && data[7] != 8)
                continue;
            const size_t count = v10 ? size_t(data[3] | (data[4] << 8)) : size_t(data[4] | (data[5] << 8));
            const size_t first = v10 ? 8 : 10;
            const size_t last = std::min(data.size(), first + count);
            entry.samples.assign(data.begin() + first, data.begin() + last);
            if (entry.rate > 0)
                entry.ticks = int(std::ceil(double(entry.samples.size()) * 60.0 / entry.rate));
        } else if ((data[0] & 2) != 0) {
            // A standard MIDI file after the type
            entry.type = 2;
            std::string why;
            // The 1.0's songs have several tracks; its sequencer ends the
            // song when the first one ends (1c79:87c6)
            if (!util::readMidiFile(data.data() + 1, data.size() - 1, entry.song, why, v10)) {
                error = path + ", sound " + std::to_string(id) + ": " + why;
                return false;
            }
            entry.ticks = int(std::ceil(entry.song.lengthMs * 60.0 / 1000.0)) + kSongTailTicks;
        } else {
            continue;
        }
        sounds_[size_t(id)] = std::move(entry);
    }
    return true;
}

void Sound::play_sound(int id)
{
    if (id < 0 || id >= kSoundCount || !exe_)
        return;
    if (nextSound_ >= 0 && exe_->byte(uint16_t(kSoundPriority + id)) > exe_->byte(uint16_t(kSoundPriority + nextSound_)))
        return;
    // The original also checks the sound is loaded (and not one of the PC
    // speaker's, for some): without it nothing is asked for
    if (sounds_[size_t(id)].type < 0)
        return;
    nextSound_ = id;
}

void Sound::play_speaker_data(const std::vector<uint8_t>& data)
{
    if (!enabled_ || speakerSounds_.empty())
        return;
    const int id = int(speakerSounds_.size()) - 1;
    speakerSounds_[size_t(id)] = data;
    const int ticks = startSpeaker(id, 0, false);
    if (effectsOnSpeaker(device_))
        digiTicksLeft_ = ticks;
}

void Sound::setEnabled(bool enabled)
{
    if (enabled == enabled_)
        return;
    enabled_ = enabled;
    if (!enabled)
        stop_sounds();
}

void Sound::setInterruptible(int id, bool interruptible)
{
    if (id >= 0 && size_t(id) < interruptible_.size())
        interruptible_[size_t(id)] = interruptible ? 1 : 0;
}

void Sound::play_next_sound()
{
    if (nextSound_ >= 0) {
        bool start = true;
        if (check_sound_playing()) {
            if (interruptible_[size_t(currentSound_)] == 0 ||
                exe_->byte(uint16_t(kSoundPriority + nextSound_)) > exe_->byte(uint16_t(kSoundPriority + currentSound_)))
                start = false;
        }
        if (start)
            play_now(nextSound_);
    }
    nextSound_ = -1;
}

void Sound::play_now(int id)
{
    if (id < 0 || id >= kSoundCount)
        return;
    const Entry& entry = sounds_[size_t(id)];
    const bool onSpeaker = PcSpeaker::lengthTicks(speakerSounds_[size_t(id)]) >= 0;
    if (entry.type < 0 && !onSpeaker)
        return;
    currentSound_ = id;
    if (!enabled_)
        return;
    if (isSong(id)) {
        // 1cc8:69d7: only the song playing stops
        songId_ = id;
        songTicks_ = 0;
        // On the original's one speaker a song cuts the effect there; an
        // effect that starts again (the exit door) would otherwise never end
        if (effectsOnSpeaker(device_) && !speakerSong_ && digiTicksLeft_ > kLoopTicks / 2) {
            speaker_.stop();
            digiTicksLeft_ = 0;
        }
        songTicksLeft_ = startSong(id, 0);
        return;
    }
    // 1cc8:6954: only the effect playing stops
    if (effectsOnSpeaker(device_)) {
        digiTicksLeft_ = startSpeaker(id, 0, false);
        return;
    }
    if (entry.type != 1)
        return;
    digiTicksLeft_ = entry.ticks;
    platform::playSamples(entry.samples, entry.rate);
}

void Sound::stop_sounds()
{
    platform::stopSamples();
    platform::stopMidi();
    adlib_.stop();
    tandy_.stop();
    gameBlaster_.stop();
    speaker_.stop();
    digiTicksLeft_ = songTicksLeft_ = 0;
}

void Sound::tick()
{
    if (digiTicksLeft_ > 0)
        --digiTicksLeft_;
    if (songTicksLeft_ > 0) {
        --songTicksLeft_;
        ++songTicks_;
    }
}

} // namespace pop1dos
