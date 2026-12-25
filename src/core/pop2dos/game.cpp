// Prince of Persia 2 (see game.h)

#include "core/pop2dos/game.h"

#include <algorithm>

#include "core/pop2dos/ownFont.h"
#include "core/pop2dos/storyScene.h"
#include "core/pop2dos/titleScene.h"
#include "core/pop2dos/translation.h"
#include "platform/audio.h"

namespace pop2dos {

namespace {
// A .DAT file of the copy, loaded and checked
bool loadDat(const GameFiles& files, const char* name, DatFile& dat, std::string& error)
{
    std::vector<uint8_t> bytes;
    if (!files.read(name, bytes)) {
        error = std::string(name) + " is missing in " + files.place();
        return false;
    }
    return dat.load(name, std::move(bytes), error);
}
} // namespace

Game::~Game()
{
    if (fmOn_ || speakerOn_)
        platform::setMusicSource(0, nullptr);
    task_.cancel();
}

bool Game::start(const std::string& folder, std::string& error)
{
    if (!files_.open(folder, error) || !loadDat(files_, "NIS.DAT", nis_, error) ||
        !loadDat(files_, "TRANS.DAT", trans_, error) || !loadDat(files_, "PRINCE.DAT", prince_, error))
        return false;
    if (!menuFont_.load(prince_.resource("FONT", 100))) {
        error = "PRINCE.DAT: its FONT 100 is missing or damaged";
        return false;
    }
    std::vector<uint8_t> program;
    if (!files_.read("PRINCE.EXE", program) || !program_.load(std::move(program), error)) {
        if (error.empty())
            error = "PRINCE.EXE is missing in " + files_.place();
        return false;
    }
    // The music: with a Sound Blaster Pro (as the game's setup chooses it):
    // its driver, its instruments and the songs made for it; with General
    // MIDI, its songs by the system's synthesizer (2f74:0260: NIS3VC.DAT for
    // the types 32 and 41). Both are read, so that the player can change it
    std::string why;
    std::vector<uint8_t> driver, presets;
    fmReady_ = files_.read("SNDDRVRS/MSB_PRO.DRV", driver) && files_.read("PRESETS.DEF", presets) &&
               fm_.load(driver, presets) && loadDat(files_, "NISMIDI.DAT", nisMidi_, why);
    if (!fmReady_)
        log_.push_back("No Sound Blaster music: MSB_PRO.DRV, PRESETS.DEF or NISMIDI.DAT missing or damaged");
    midiReady_ = platform::kHasMidiSynthesizer && loadDat(files_, "NIS3VC.DAT", nis3vc_, why);
    // The PC's speaker: the scenes' songs and the game's sounds for it
    speakerReady_ = loadDat(files_, "NISIBM.DAT", nisIbm_, why) && loadDat(files_, "IBMSND.DAT", ibmSnd_, why);
    if (!speakerReady_)
        log_.push_back("No PC speaker: " + why);
    if (!fmReady_ && !midiReady_ && !speakerReady_)
        log_.push_back("No music");
    // The voices and sounds (digital): those of the scenes and the game's
    std::vector<NisPlayer::Source> sounds;
    for (const auto& [name, dat] : {std::pair<const char*, DatFile*>{"NISDIGI.DAT", &voices_},
                                    std::pair<const char*, DatFile*>{"DIGISND.DAT", &sounds_}}) {
        if (loadDat(files_, name, *dat, why)) {
            sounds.push_back({name, dat});
            soundsOn_ = soundsOn_ || dat == &sounds_;
        }
        else
            log_.push_back("No digital sounds: " + why);
    }
    songsOn_ = loadDat(files_, "MIDISND.DAT", songs_, why);
    if (!songsOn_)
        log_.push_back("No songs in the game: " + why);
    try {
        player_ = std::make_unique<NisPlayer>(
            std::vector<NisPlayer::Source>{{"NIS.DAT", &nis_}, {"TRANS.DAT", &trans_}}, nullptr, nullptr,
            std::move(sounds), prince_, task_);
    } catch (const NisPlayer::Missing& missing) {
        error = missing.what + " is missing or damaged";
        return false;
    }
    applySound();
    return true;
}

std::array<bool, kSoundDevices> Game::usableDevices() const
{
    return {fmReady_, midiReady_, speakerReady_};
}

void Game::setSettings(const Settings& settings)
{
    const bool deviceChanged = settings.sound != settings_.sound || !soundApplied_;
    settings_ = settings;
    setOwnLettersInEnglish(settings_.ownLetters);
    if (deviceChanged)
        applySound();
    else
        applyVolumes();
}

SoundSources Game::soundSources()
{
    SoundSources sources;
    sources.digital = !speakerOn_ && soundsOn_ ? &sounds_ : nullptr;
    sources.songs = speakerOn_ ? &ibmSnd_ : songsOn_ ? &songs_ : nullptr;
    sources.fm = fmOn_ ? &fm_ : nullptr;
    sources.speaker = speakerOn_ ? &speaker_ : nullptr;
    sources.musicVolume = float(settings_.musicVolume) / 100.0f;
    sources.effectsVolume = float(settings_.effectsVolume) / 100.0f;
    return sources;
}

void Game::applyVolumes()
{
    musicVolume_ = settings_.musicVolume;
    const float music = float(settings_.musicVolume) / 100.0f;
    platform::setMidiVolume(music);
    platform::setSamplesVolume(float(settings_.effectsVolume) / 100.0f);
    if (player_)
        player_->setMusic(music_, fmOn_ ? &fm_ : nullptr, speakerOn_ ? &speaker_ : nullptr, !speakerOn_, music);
    if (play_)
        play_->setSounds(soundSources());
}

void Game::applySound()
{
    // The device chosen, or the first that can play (its files missing, no
    // synthesizer)
    const std::array<bool, kSoundDevices> usable = usableDevices();
    SoundDevice device = settings_.sound;
    if (!usable[size_t(device)]) {
        for (int d = 0; d < kSoundDevices; ++d)
            if (usable[size_t(d)]) {
                device = SoundDevice(d);
                break;
            }
    }
    fmOn_ = usable[size_t(device)] && device == SoundDevice::SoundBlaster;
    speakerOn_ = usable[size_t(device)] && device == SoundDevice::Speaker;
    const bool midi = usable[size_t(device)] && device == SoundDevice::GeneralMidi;
    music_ = fmOn_ ? &nisMidi_ : midi ? &nis3vc_ : speakerOn_ ? &nisIbm_ : nullptr;
    // (the song playing goes on by the new one, from where it was: the
    // scenes' player and the game's move it)
    if (fmOn_)
        platform::setMusicSource(FmMusic::kRate, [this](int16_t* stereo, int frames) {
            fm_.render(stereo, frames);
            const int volume = musicVolume_;
            if (volume < 100)
                for (int i = 0; i < frames * 2; ++i)
                    stereo[i] = int16_t(stereo[i] * volume / 100);
        });
    else if (speakerOn_)
        platform::setMusicSource(SpeakerSound::kRate,
                                 [this](int16_t* stereo, int frames) { speaker_.render(stereo, frames); });
    else
        platform::setMusicSource(0, nullptr);
    soundApplied_ = true;
    applyVolumes();
}

void Game::openMenu()
{
    if (menu_.isOpen())
        return;
    menu_.setSoundDevices(usableDevices());
    menu_.open(settings_);
    platform::pauseAudio(true);
}

void Game::menuKey(const platform::KeyPress& press)
{
    menuAction(menu_.key(press));
}

void Game::menuAction(GameMenu::Action action)
{
    switch (action) {
    case GameMenu::Action::Changed:
        setSettings(menu_.settings());
        settingsChanged_ = true;
        break;
    case GameMenu::Action::Close:
        platform::pauseAudio(false);
        break;
    case GameMenu::Action::Quit:
        wantsQuit_ = true;
        break;
    default:
        break;
    }
}

bool Game::takeSettingsChanged()
{
    const bool changed = settingsChanged_;
    settingsChanged_ = false;
    return changed;
}

std::vector<int16_t> Game::renderSpeaker(int id) const
{
    std::vector<int16_t> stereo;
    if (!speakerReady_)
        return stereo;
    std::vector<uint8_t> data = nisIbm_.resource("\0SND", id);
    if (data.empty())
        data = ibmSnd_.resource("\0SND", id);
    SpeakerTune tune;
    if (!readSpeakerTune(data, tune))
        return stereo;
    tune.loops = false;
    SpeakerSound speaker;
    speaker.play(&tune, 1);
    const int frames = int((tune.timeline.lengthMs / 1000.0 + 0.5) * SpeakerSound::kRate);
    stereo.assign(size_t(frames) * 2, 0);
    speaker.render(stereo.data(), frames);
    return stereo;
}

std::vector<int16_t> Game::renderSong(int id) const
{
    std::vector<int16_t> stereo;
    if (!fmReady_)
        return stereo;
    // A chip of its own, started as the game starts it
    std::vector<uint8_t> driver, presets;
    FmMusic fm;
    if (!files_.read("SNDDRVRS/MSB_PRO.DRV", driver) || !files_.read("PRESETS.DEF", presets) ||
        !fm.load(driver, presets))
        return stereo;
    // SND: its kind (2, a song; 130, one that loops), then a standard MIDI
    // file; a scene's, or else one of the game's (MIDISND.DAT)
    std::vector<uint8_t> data = nisMidi_.resource("\0SND", id);
    if (data.empty() && songsOn_)
        data = songs_.resource("\0SND", id);
    util::MidiSong song;
    std::string why;
    if (data.size() < 2 || (data[0] & 0x7f) != 2 ||
        !util::readMidiFile(data.data() + 1, data.size() - 1, song, why))
        return stereo;
    fm.play(&song);
    const int frames = int((song.lengthMs / 1000.0 + 1.0) * FmMusic::kRate);
    stereo.assign(size_t(frames) * 2, 0);
    fm.render(stereo.data(), frames);
    return stereo;
}

bool Game::drawTitlePicture(std::string& error)
{
    try {
        player_->setPalette(player_->paletteOf(27001));
        drawPresents(*player_);
    } catch (const NisPlayer::Missing& missing) {
        error = missing.what + " is missing or damaged";
        return false;
    }
    return true;
}

bool Game::viewLevel(int level, int room, std::string& error)
{
    view_ = std::make_unique<LevelView>();
    if (!view_->open(files_, prince_, program_, level, room, error)) {
        view_.reset();
        return false;
    }
    log_.push_back(view_->describe());
    return true;
}

void Game::viewNeighbour(int side)
{
    if (!view_)
        return;
    const int before = view_->room();
    view_->move(side);
    if (view_->room() != before)
        log_.push_back(view_->describe());
}

bool Game::playLevel(int level, int room, int tile, std::string& error, int minutes, int hitPoints)
{
    play_ = std::make_unique<Play>();
    play_->setStartOverride(room, tile);
    if (!beginPlay(level, error))
        return false;
    if (minutes >= 0)
        play_->setRemainingMinutes(minutes);
    if (hitPoints > 0)
        play_->setHitPoints(hitPoints);
    return true;
}

bool Game::sceneAfterLevel(int level, int minutes, std::string& error)
{
    if (!playLevel(level, 0, 0, error))
        return false;
    if (minutes > 0) {
        play_->setRemainingMinutes(minutes);
        princessSeen_ = 0;
    }
    play_->finishLevel();
    return true;
}

bool Game::beginPlay(int level, std::string& error)
{
    if (!play_)
        play_ = std::make_unique<Play>();
    // The presentation's sounds stop (but the song of a level's scene that
    // went to its end); the game's
    if (player_ && !keepSong_)
        player_->stopSound(0);
    keepSong_ = false;
    play_->setSounds(soundSources());
    if (!play_->start(files_, prince_, program_, level, error)) {
        play_.reset();
        return false;
    }
    frameTicks_ = 0;
    princessSeen_ = -1;   // (a new game: DS:016a as the program starts)
    log_.push_back("Level " + std::to_string(level) + " begins");
    return true;
}

void Game::run()
{
    // The presentation (1000:01ca: scenes 7, 4 and 8): a key ends it and
    // the game begins (1000:00b2); at its end, a demonstration (1db8:0316),
    // then again, after the demonstration the hall of fame first (153b:1bea;
    // the credits before it, 153b:225c: later)
    if (hallNext_) {
        hallNext_ = false;
        if (showHallOfFame()) {
            startPlay_ = true;
            return;
        }
    }
    const struct {
        int number;
        void (*play)(NisPlayer&);
    } scenes[] = {{7, playStory}, {4, playTitle}, {8, playThroneRoom}};
    for (const auto& scene : scenes) {
        const std::string name = "Presentation: scene " + std::to_string(scene.number);
        try {
            scene.play(*player_);
            log_.push_back(name + " played to its end");
        } catch (const NisPlayer::Ended&) {
            log_.push_back(name + " ended by a key");
            startPlay_ = true;
            return;
        } catch (const NisPlayer::Missing& missing) {
            log_.push_back(name + " stopped: " + missing.what + " is missing or damaged");
            stopped_ = true;
            return;
        }
    }
    demoNext_ = true;
}

bool Game::beginDemo()
{
    // 1db8:0316: the recordings 25, 26 and 27 in turn (PRINCE.DAT, kind 0),
    // the first byte its level
    demoNumber_ = demoNumber_ == 0 || demoNumber_ >= 0x1b ? 0x19 : demoNumber_ + 1;
    std::vector<uint8_t> recording = prince_.resource("\0\0\0\0", demoNumber_);
    const int level = Play::demoLevel(recording);
    if (level < 1 || level > 14) {
        log_.push_back("Demonstration " + std::to_string(demoNumber_) + " missing in PRINCE.DAT");
        return false;
    }
    play_ = std::make_unique<Play>();
    play_->setDemo(std::move(recording));
    keepSong_ = true;
    std::string error;
    if (!beginPlay(level, error)) {
        log_.push_back("The demonstration cannot begin: " + error);
        return false;
    }
    log_.push_back("Demonstration " + std::to_string(demoNumber_) + " (level " + std::to_string(level) + ")");
    return true;
}

int Game::levelScene(int finished, int next)
{
    // 1289:0120 with the level over and the next one. After level 2 the
    // game asks a word of the manual (the scene 100, 153b:1288): not here
    static constexpr int kScenes[13] = {9, 0, 10, 0, 1, 0, 0, 0, 2, 0, 0, 0, 3};
    // 1000:00b2: past level 14, the end (the scene 11), then the presentation
    if (next > 14) {
        gameOver_ = true;
        return 11;
    }
    int scene = 0;
    if (finished >= 1 && finished <= 13 && next != finished && next != -1)
        scene = kScenes[finished - 1];
    if (scene == 0 && finished > 3) {
        // The Princess, as the time goes by: the first time, then each
        // ninth of the minutes (with C's division of a negative number)
        if (princessSeen_ == -1) {
            scene = 20;
            princessSeen_ = 0;
        } else {
            const int8_t stage = int8_t((1 - play_->remainingMinutes()) / 9 + 7);
            if (princessSeen_ < stage) {
                scene = stage + 20;
                princessSeen_ = stage;
            }
        }
    }
    return scene;
}

void Game::playLevelScene(int scene)
{
    // 1289:0274: the scene; its song goes on into the next level if no key
    // ends it (only the ship's has one)
    const std::string name = "Scene " + std::to_string(scene);
    // 1000:00b2: after the end, the hall of fame with the minutes left
    struct HallAfter {
        Game& game;
        int minutes;
        void run() const
        {
            if (minutes >= 0)
                game.enterHallOfFame(minutes);
        }
    } const hallAfter{*this, scene == 11 && play_ ? play_->remainingMinutes() : -1};
    try {
        if (scene == 9) {
            pop2dos::playShip(*player_);
            keepSong_ = true;
        } else {
            // Their animations also use pictures of the files the game has
            // open: the prince's (KID.DAT), PRINCE.DAT's, the caverns' (the
            // scene 1 opens CAVERNS.DAT, 2f74:01d4 with DS:137c) and the
            // ruins' (the set 3500 of the scenes 1 and 2)
            std::vector<NisPlayer::Source> extra;
            // (level 14's and the end: FINAL.DAT, the level's, first)
            const bool end = scene == 11 || scene == 5;
            for (const auto& [name, dat] : {std::pair<const char*, DatFile*>{end ? "FINAL.DAT" : "", &final_},
                                            std::pair<const char*, DatFile*>{"KID.DAT", &kidFile_},
                                            std::pair<const char*, DatFile*>{"RUINS.DAT", &ruins_},
                                            std::pair<const char*, DatFile*>{"CAVERNS.DAT", &caverns_}}) {
                if (*name == 0)
                    continue;
                std::vector<uint8_t> bytes;
                std::string error;
                if (std::find(sceneFiles_.begin(), sceneFiles_.end(), dat) == sceneFiles_.end() &&
                    files_.read(name, bytes) && dat->load(name, std::move(bytes), error))
                    sceneFiles_.push_back(dat);
                if (std::find(sceneFiles_.begin(), sceneFiles_.end(), dat) != sceneFiles_.end())
                    extra.push_back({name, dat});
            }
            extra.push_back({"PRINCE.DAT", &prince_});
            player_->setExtraSources(std::move(extra), end);
            // 1289:0376: a room of a level drawn as the game draws it
            auto room = [this](int level, int number, Canvas& screen) {
                LevelView view;
                std::string error;
                if (!view.open(files_, prince_, program_, level, number, error)) {
                    log_.push_back(error);
                    return;
                }
                copyRect(view.screen(), screen, {0, 0, 192, 320});
            };
            pop2dos::playLevelScene(*player_, scene, room);
            player_->setExtraSources({});
        }
        log_.push_back(name + " played to its end");
    } catch (const NisPlayer::Ended&) {
        player_->setExtraSources({});
        log_.push_back(name + " ended by a key");
    } catch (const NisPlayer::Missing& missing) {
        player_->setExtraSources({});
        log_.push_back(name + " stopped: " + missing.what + " is missing or damaged");
    }
    hallAfter.run();
}

bool Game::hallScreenReady()
{
    if (hallScreenState_ == 0) {
        hallScreenState_ = hallScreen_.load(prince_, program_) ? 1 : -1;
        if (hallScreenState_ < 0)
            log_.push_back("Hall of fame: PRINCE.DAT lacks its pictures or texts");
    }
    return hallScreenState_ > 0;
}

const DatFile* Game::gameSongs() const
{
    return speakerOn_ ? &ibmSnd_ : songsOn_ ? &songs_ : nullptr;
}

namespace {

// Keys as KeyPress gives them (SDL's codes)
constexpr int kKeypadEnter = 0x40000058;
constexpr int kDelete = 0x7F;
constexpr int kRight = 0x4000004F;
constexpr int kLeft = 0x40000050;
constexpr int kDown = 0x40000051;
constexpr int kUp = 0x40000052;
constexpr int kHome = 0x4000004A;
constexpr int kPageUp = 0x4000004B;
constexpr int kEnd = 0x4000004D;
constexpr int kPageDown = 0x4000004E;

// The first two rows of colours black (2129:79a3 with 32 colours, 153b:022e)
NisPlayer::Palette firstRowsBlack(NisPlayer::Palette palette)
{
    std::fill(palette.begin(), palette.begin() + 32 * 3, uint8_t(0));
    return palette;
}

// The letter a key types: with Shift, the capitals and the symbols above
// the digits and the others of an American keyboard (the game's own
// keyboard table)
char typedCharacter(const platform::KeyPress& press)
{
    const int key = press.key;
    if (!press.shift)
        return char(key);
    if (key >= 'a' && key <= 'z')
        return char(key - 'a' + 'A');
    static const char kPlain[] = "1234567890-=[];',./`\\";
    static const char kShifted[] = "!@#$%^&*()_+{}:\"<>?~|";
    for (int k = 0; kPlain[k] != 0; ++k)
        if (key == kPlain[k])
            return kShifted[k];
    return char(key);
}

} // namespace

void Game::enterHallOfFame(int minutes)
{
    // 153b:1684 (153b:1b1c inserts the game only with a minute or more)
    if (minutes < 1 || !player_ || !hallScreenReady())
        return;
    HallOfFame hall = loadHallOfFame(files_);
    const int row = hall.insert(minutes);
    log_.push_back("Hall of fame: place " + std::to_string(row + 1) + " with " + std::to_string(minutes) +
                   " minutes left");
    // The screen with the new line empty, faded in (153b:022e: the first 32
    // colours from black; a key does not stop it here)
    Canvas& screen = player_->screen();
    hallScreen_.draw(screen, hall);
    NisPlayer::Palette target = player_->palette();
    hallScreen_.putColours(target);
    player_->keysOff();
    player_->setPalette(firstRowsBlack(target));
    player_->fade(0x0003, target);
    // 153b:18fc: the name typed in its box, the cursor blinking every half
    // second, until Enter with a name
    std::string name;
    int cursor = 0;
    bool shown = true;
    uint32_t blinked = player_->now();
    typed_.clear();
    typing_ = true;
    bool done = false;
    while (!done) {
        hallScreen_.drawEditing(screen, row, name, cursor, shown);
        player_->tick();
        if (player_->now() - blinked > 30) {
            shown = !shown;
            blinked = player_->now();
        }
        std::vector<platform::KeyPress> keys;
        keys.swap(typed_);
        for (const platform::KeyPress& press : keys) {
            // (2d9c:0236 and its keys; '<' and '>' are not taken: they are
            // the font's quotes, 153b:18fc)
            const int key = press.key;
            shown = true;
            blinked = player_->now();
            if (key == '\r' || key == kKeypadEnter) {
                done = !name.empty();
                if (done)
                    break;
            } else if (key == '\b') {
                if (cursor > 0)
                    name.erase(size_t(--cursor), 1);
            } else if (key == kDelete) {
                if (cursor < int(name.size()))
                    name.erase(size_t(cursor), 1);
            } else if (key == kLeft) {
                cursor = std::max(cursor - 1, 0);
            } else if (key == kRight) {
                cursor = std::min(cursor + 1, int(name.size()));
            } else if (key == kHome || key == kUp || key == kPageUp) {
                cursor = 0;
            } else if (key == kEnd || key == kDown || key == kPageDown) {
                cursor = int(name.size());
            } else if (key >= ' ' && key < 0x7F && !press.ctrl && !press.alt) {
                const char c = typedCharacter(press);
                if (c != '<' && c != '>' && hallScreen_.fits(name, c))
                    name.insert(size_t(cursor++), 1, c);
            }
        }
    }
    typing_ = false;
    // The box gone, the name in its line, the hall of fame kept; then 15
    // seconds (a key ends them) and the colours to black (153b:02b4)
    hall.entries[size_t(row)].name = name;
    hallScreen_.drawName(screen, row, name);
    if (saveHallOfFame(hall))
        log_.push_back("Hall of fame: \"" + name + "\" kept");
    else
        log_.push_back("Hall of fame: UserData/pop2dos/PRINCE.HOF cannot be written");
    player_->keysOn();
    try {
        player_->wait(900);
    } catch (const NisPlayer::Ended&) {
    }
    player_->keysOff();
    player_->fade(0x0003, firstRowsBlack(player_->palette()));
    player_->keysOn();
}

bool Game::showHallOfFame()
{
    // 153b:1bea with 0: only with names; its song (piece 0xfd), the screen
    // faded in, 15 seconds, faded out; a key ends it (the screen black at
    // once) and the game begins
    if (!player_)
        return false;
    const HallOfFame hall = loadHallOfFame(files_);
    if (hall.entries.empty() || !hallScreenReady())
        return false;
    log_.push_back("Presentation: the hall of fame");
    player_->playGameSong(gameSongs(), 0xfd);
    Canvas& screen = player_->screen();
    hallScreen_.draw(screen, hall);
    NisPlayer::Palette target = player_->palette();
    hallScreen_.putColours(target);
    player_->setPalette(firstRowsBlack(target));
    bool key = false;
    player_->keysOn();
    try {
        player_->fade(0x0003, target);
        player_->wait(900);
        player_->fade(0x0003, firstRowsBlack(target));
    } catch (const NisPlayer::Ended&) {
        key = true;
        fillRect(screen, {0, 0, Canvas::kHeight, Canvas::kWidth}, 0);
        log_.push_back("Presentation: the hall of fame ended by a key");
    }
    player_->stopSound(10000 + 0xfd);
    player_->keysOn();
    return key;
}

void Game::typedKey(const platform::KeyPress& press)
{
    if (typing_)
        typed_.push_back(press);
}

void Game::playVisionScene(const VisionPrince& prince)
{
    // OVL14 2fcd:007c: TRANS.DAT's pictures with the ruins' and the
    // prince's
    std::vector<NisPlayer::Source> extra;
    for (const auto& [name, dat] : {std::pair<const char*, DatFile*>{"RUINS.DAT", &ruins_},
                                    std::pair<const char*, DatFile*>{"KID.DAT", &kidFile_}}) {
        std::vector<uint8_t> bytes;
        std::string error;
        if (std::find(sceneFiles_.begin(), sceneFiles_.end(), dat) == sceneFiles_.end() &&
            files_.read(name, bytes) && dat->load(name, std::move(bytes), error))
            sceneFiles_.push_back(dat);
        if (std::find(sceneFiles_.begin(), sceneFiles_.end(), dat) != sceneFiles_.end())
            extra.push_back({name, dat});
    }
    extra.push_back({"PRINCE.DAT", &prince_});
    player_->setExtraSources(std::move(extra));
    try {
        pop2dos::playVision(*player_, prince);
        log_.push_back("Scene 6 played to its end");
    } catch (const NisPlayer::Ended&) {
        log_.push_back("Scene 6 ended by a key");
    } catch (const NisPlayer::Missing& missing) {
        log_.push_back("Scene 6 stopped: " + missing.what + " is missing or damaged");
    }
    player_->setExtraSources({});
}

void Game::beginNextLevel()
{
    inScene_ = false;
    if (player_ && !keepSong_)
        player_->stopSound(0);
    keepSong_ = false;
    std::string error;
    const int next = play_->nextLevel();
    if (play_->beginNextLevel(error))
        log_.push_back("Level " + std::to_string(next) + " begins");
    else
        log_.push_back("Level " + std::to_string(next) + " cannot begin: " + error);
}

void Game::tickSilentMusic()
{
    if (fmOn_) {
        std::vector<int16_t> samples(size_t(FmMusic::kRate / 60) * 2);
        fm_.render(samples.data(), FmMusic::kRate / 60);
    } else if (speakerOn_) {
        std::vector<int16_t> samples(size_t(SpeakerSound::kRate / 60) * 2);
        speaker_.render(samples.data(), SpeakerSound::kRate / 60);
    }
}

void Game::tick()
{
    if (menu_.isOpen()) {
        // Everything stops while the menu is open
        menuAction(menu_.tick(held_));
        return;
    }
    if (play_) {
        if (inVision_) {
            task_.resume();
            if (!task_.running()) {
                inVision_ = false;
                play_->afterVision();
            }
            return;
        }
        if (inFlight_) {
            task_.resume();
            if (!task_.running()) {
                inFlight_ = false;
                play_->afterFlight();
            }
            return;
        }
        if (inScene_) {
            task_.resume();
            if (task_.running())
                return;
            if (gameOver_) {
                // The game is over: the presentation again (1000:00b2 with
                // DS:6b6c 0)
                gameOver_ = false;
                inScene_ = false;
                play_.reset();
                if (player_ && !keepSong_)
                    player_->stopSound(0);
                keepSong_ = false;
                log_.push_back("The game is over");
            } else {
                beginNextLevel();
            }
            return;
        }
        if (play_->inDemo() && (demoKey_ || play_->demoOver())) {
            // A key: the game from level 1 (1000:01ca, DS:2baa), the song
            // going on; its end: the presentation again
            play_.reset();
            if (demoKey_) {
                demoKey_ = false;
                log_.push_back("Demonstration ended by a key");
                keepSong_ = true;
                std::string error;
                if (!beginPlay(1, error)) {
                    log_.push_back("The game cannot begin: " + error);
                    stopped_ = true;
                }
            } else {
                log_.push_back("Demonstration over");
                if (player_)
                    player_->stopSound(0);
                hallNext_ = true;
            }
            return;
        }
        // 1e78:0ba6: a frame every 5 ticks (6 with the sword drawn)
        if (++frameTicks_ >= play_->ticksPerFrame()) {
            frameTicks_ = 0;
            play_->playFrame(held_);
            const std::string line = play_->logLine();
            if (!line.empty())
                log_.push_back(line);
            // Level 8's room 9: the scene 6 over the game's screen
            if (play_->visionDue() && player_) {
                log_.push_back("Scene 6 begins");
                play_->stopSounds();
                player_->screen().pixels = play_->screen().pixels;
                player_->setPalette(play_->palette());
                inVision_ = true;
                const VisionPrince prince{play_->kidX(), play_->kidY(), play_->kidFacingRight()};
                task_.start([this, prince] { playVisionScene(prince); });
                return;
            }
            // Level 14's room 2, at the tower's edge: the scene 5 (2bda:045c,
            // 255a:0708 with 5), then the level goes on
            if (play_->flightDue() && player_) {
                log_.push_back("Scene 5 begins");
                play_->stopSounds();
                inFlight_ = true;
                task_.start([this] { playLevelScene(5); });
                return;
            }
            // Dead with no time left (12dc:10e8 -> 1e78:123e): the Princess
            // dies (the scene 28), then the presentation
            if (play_->timeUp() && player_ && !play_->inDemo()) {
                log_.push_back("The time is over");
                play_->stopSounds();
                princessSeen_ = 8;
                gameOver_ = true;
                inScene_ = true;
                task_.start([this] { playLevelScene(28); });
                return;
            }
            // The level is over: its scene, then the next
            if (play_->nextLevel() != 0) {
                const int finished = play_->number();
                log_.push_back("Level " + std::to_string(finished) + " is over");
                play_->stopSounds();
                const int scene = player_ ? levelScene(finished, play_->nextLevel()) : 0;
                if (scene != 0) {
                    inScene_ = true;
                    task_.start([this, scene] { playLevelScene(scene); });
                } else {
                    beginNextLevel();
                }
            }
        }
        return;
    }
    if (stopped_ || view_)
        return;
    if (!task_.running())
        task_.start([this] { run(); });
    task_.resume();
    if (!task_.running() && demoNext_) {
        // (none to play: the presentation again)
        demoNext_ = false;
        beginDemo();
        return;
    }
    if (!task_.running() && startPlay_) {
        // The game begins (the scene's song goes on if it ended by itself)
        startPlay_ = false;
        std::string error;
        if (!beginPlay(1, error)) {
            log_.push_back("The game cannot begin: " + error);
            stopped_ = true;
        }
        return;
    }
    stopped_ = !task_.running();
}

void Game::keyPressed(bool space)
{
    if (play_ && !inScene_ && !inVision_ && !inFlight_) {
        if (play_->inDemo())
            demoKey_ = true;
        else if (space)
            play_->showTime();
    } else if (!view_ && player_) {
        player_->keyPressed();
    }
}

const platform::IndexedFrame& Game::frame()
{
    const platform::IndexedFrame& shown = gameFrame();
    if (!menu_.isOpen())
        return shown;
    if (ownLetters())
        menu_.draw(barFont(), shown, menuFrame_);
    else
        menu_.draw(menuFont_, shown, menuFrame_);
    return menuFrame_;
}

const platform::IndexedFrame& Game::gameFrame()
{
    if (play_ && !inScene_ && !inVision_ && !inFlight_) {
        frame_.pixels = play_->screen().pixels;
        // The smooth motion (ours): between the last two frames
        if (settings_.fps > 0 && !menu_.isOpen() && play_->frameDrawn()) {
            const double t = (frameTicks_ + tickFraction_) / play_->ticksPerFrame();
            if (t < 1 && play_->drawBetweenFrames(t, smoothCanvas_))
                frame_.pixels = smoothCanvas_.pixels;
        }
        const Play::Palette& palette = play_->palette();
        for (size_t k = 0; k < palette.size(); ++k)
            frame_.palette[k] = uint8_t(palette[k] * 255 / 63);
        return frame_;
    }
    if (view_) {
        frame_.pixels = view_->screen().pixels;
        const LevelView::Palette& palette = view_->palette();
        for (size_t k = 0; k < palette.size(); ++k)
            frame_.palette[k] = uint8_t(palette[k] * 255 / 63);
        return frame_;
    }
    frame_.pixels = player_->screen().pixels;
    const NisPlayer::Palette& palette = player_->palette();
    for (size_t k = 0; k < palette.size(); ++k)
        frame_.palette[k] = uint8_t(palette[k] * 255 / 63);
    return frame_;
}

std::vector<std::string> Game::takeLog()
{
    std::vector<std::string> taken;
    taken.swap(log_);
    return taken;
}

} // namespace pop2dos
