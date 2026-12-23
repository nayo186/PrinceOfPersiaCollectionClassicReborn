// Prince of Persia 2 (see game.h)

#include "core/pop2dos/game.h"

#include "core/pop2dos/storyScene.h"
#include "core/pop2dos/titleScene.h"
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
    if (fmOn_)
        platform::setMusicSource(0, nullptr);
    task_.cancel();
}

bool Game::start(const std::string& folder, std::string& error)
{
    if (!files_.open(folder, error) || !loadDat(files_, "NIS.DAT", nis_, error) ||
        !loadDat(files_, "TRANS.DAT", trans_, error) || !loadDat(files_, "PRINCE.DAT", prince_, error))
        return false;
    std::vector<uint8_t> program;
    if (!files_.read("PRINCE.EXE", program) || !program_.load(std::move(program), error)) {
        if (error.empty())
            error = "PRINCE.EXE is missing in " + files_.place();
        return false;
    }
    // The music: with a Sound Blaster Pro (as the game's setup chooses it):
    // its driver, its instruments and the songs made for it; without them,
    // the General MIDI songs by the system's synthesizer; with neither, the
    // scenes go as with no sound card
    std::string why;
    std::vector<uint8_t> driver, presets;
    bool music = false;
    if (files_.read("SNDDRVRS/MSB_PRO.DRV", driver) && files_.read("PRESETS.DEF", presets) &&
        fm_.load(driver, presets) && loadDat(files_, "NISMIDI.DAT", music_, why)) {
        music = fmOn_ = true;
        platform::setMusicSource(FmMusic::kRate, [this](int16_t* stereo, int frames) { fm_.render(stereo, frames); });
    } else {
        log_.push_back("No Sound Blaster music: MSB_PRO.DRV, PRESETS.DEF or NISMIDI.DAT missing or damaged");
        music = loadDat(files_, "NIS3VC.DAT", music_, why);
        if (!music)
            log_.push_back("No music: " + why);
    }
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
            std::vector<NisPlayer::Source>{{"NIS.DAT", &nis_}, {"TRANS.DAT", &trans_}}, music ? &music_ : nullptr,
            fmOn_ ? &fm_ : nullptr, std::move(sounds), prince_, task_);
    } catch (const NisPlayer::Missing& missing) {
        error = missing.what + " is missing or damaged";
        return false;
    }
    return true;
}

std::vector<int16_t> Game::renderSong(int id) const
{
    std::vector<int16_t> stereo;
    if (!fmOn_)
        return stereo;
    // A chip of its own, started as the game starts it
    std::vector<uint8_t> driver, presets;
    FmMusic fm;
    if (!files_.read("SNDDRVRS/MSB_PRO.DRV", driver) || !files_.read("PRESETS.DEF", presets) ||
        !fm.load(driver, presets))
        return stereo;
    // SND: its kind (2, a song; 130, one that loops), then a standard MIDI
    // file; a scene's, or else one of the game's (MIDISND.DAT)
    std::vector<uint8_t> data = music_.resource("\0SND", id);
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

bool Game::playLevel(int level, int room, int tile, std::string& error)
{
    play_ = std::make_unique<Play>();
    play_->setStartOverride(room, tile);
    return beginPlay(level, error);
}

bool Game::sceneAfterLevel(int level, std::string& error)
{
    if (!playLevel(level, 0, 0, error))
        return false;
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
    play_->setSounds(soundsOn_ ? &sounds_ : nullptr, songsOn_ ? &songs_ : nullptr,
                     fmOn_ ? &fm_ : nullptr);
    if (!play_->start(files_, prince_, program_, level, error)) {
        play_.reset();
        return false;
    }
    frameTicks_ = 0;
    log_.push_back("Level " + std::to_string(level) + " begins");
    return true;
}

void Game::run()
{
    // The presentation (1000:01ca: scenes 7, 4 and 8): a key ends it and
    // the game begins (1000:00b2); at its end, a demonstration (1db8:0316),
    // then again (the credits between them, 153b:225c and 1bea: later)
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

void Game::playLevelScene(int finished)
{
    // 1289:0120: the scene of the level that is over (1: the scene 9, the
    // ship; the others' come later). Its song goes on into the next level
    // if no key ends it
    if (finished != 1)
        return;
    try {
        pop2dos::playShip(*player_);
        log_.push_back("Scene 9 played to its end");
        keepSong_ = true;
    } catch (const NisPlayer::Ended&) {
        log_.push_back("Scene 9 ended by a key");
    } catch (const NisPlayer::Missing& missing) {
        log_.push_back("Scene 9 stopped: " + missing.what + " is missing or damaged");
    }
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
    if (!fmOn_)
        return;
    std::vector<int16_t> samples(size_t(FmMusic::kRate / 60) * 2);
    fm_.render(samples.data(), FmMusic::kRate / 60);
}

void Game::tick()
{
    if (play_) {
        if (inScene_) {
            task_.resume();
            if (!task_.running())
                beginNextLevel();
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
            // The level is over: its scene, then the next
            if (play_->nextLevel() != 0) {
                const int finished = play_->number();
                log_.push_back("Level " + std::to_string(finished) + " is over");
                play_->stopSounds();
                if (player_) {
                    inScene_ = true;
                    task_.start([this, finished] { playLevelScene(finished); });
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
    if (play_ && !inScene_) {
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
    if (play_ && !inScene_) {
        frame_.pixels = play_->screen().pixels;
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
