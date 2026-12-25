#pragma once

// Prince of Persia 2: The Shadow and the Flame (DOS, 1993): the game as the
// program shows it. It opens the player's copy, plays the presentation
// (storyScene.h, titleScene.h) with its music and, when a key ends it, the
// game from level 1, as 1000:00b2 does (play.h); the rest of the game comes
// step by step (docs/ROADMAP.md).

#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include "core/pop2dos/datFile.h"
#include "core/pop2dos/font.h"
#include "core/pop2dos/gameFiles.h"
#include "core/pop2dos/gameMenu.h"
#include "core/pop2dos/hallOfFame.h"
#include "core/pop2dos/levelScenes.h"
#include "core/pop2dos/levelView.h"
#include "core/pop2dos/nisPlayer.h"
#include "core/pop2dos/play.h"
#include "core/pop2dos/programData.h"
#include "core/pop2dos/settings.h"
#include "platform/indexedFrame.h"
#include "platform/window.h"
#include "util/blockingTask.h"

namespace pop2dos {

class Game {
public:
    ~Game();

    // Opens the copy in that folder and its files. False, with a reason in
    // `error`, if it cannot.
    bool start(const std::string& folder, std::string& error);
    // After start(): the picture for the launcher (the frame with
    // "Broderbund Software presents") in frame(). False, with a reason, if a
    // file lacks it
    bool drawTitlePicture(std::string& error);

    // For the developers and the tests, after start(): instead of the
    // presentation, room `room` of level `level` (0: where the prince
    // starts), to look at. False, with a reason, if it cannot be shown
    bool viewLevel(int level, int room, std::string& error);
    // In that view: to the room's neighbour on the left (0), right (1), up
    // (2) or down (3)
    void viewNeighbour(int side);
    // For the developers and the tests, after start(): instead of the
    // presentation, level `level` played from its start, or from room
    // `room` (with `tile`, 0-29). False, with a reason, if it cannot
    // (with `minutes` 0 or more: that many minutes left)
    // (with `hitPoints` above 0: the prince with that many)
    bool playLevel(int level, int room, int tile, std::string& error, int minutes = -1, int hitPoints = 0);
    // For the developers: level `level` over at once, its scene shown (the
    // ship after level 1), then the next level; with `minutes` (above 0)
    // that many minutes left and the Princess's first scene seen
    bool sceneAfterLevel(int level, int minutes, std::string& error);

    // The keys that move the prince, held down now
    void setHeld(const HeldControls& held) { held_ = held; }

    // One tick of the game's clock (1/60 s)
    void tick();
    // For the silent tests: the FM chip's music goes on by one tick, its
    // samples thrown away (with a sound output, that output pulls them)
    void tickSilentMusic();
    // A key or a button was pressed: the presentation, its demonstration
    // or a scene between levels ends; while playing, the space bar shows
    // the time left
    void keyPressed(bool space = false);

    // The hall of fame asks a name (after the end): the keys are typed
    // into it with typedKey(), not given to keyPressed()
    bool typing() const { return typing_; }
    void typedKey(const platform::KeyPress& press);

    // The player's options: the sound's device (the song playing goes on by
    // it) and the volumes
    void setSettings(const Settings& settings);
    const Settings& settings() const { return settings_; }
    // Started by the launcher: the menu's last line goes back to it
    void setFromLauncher(bool on) { menu_.setFromLauncher(on); }

    // Our menu (gameMenu.h): opens it, everything stopped and silent until
    // it closes
    void openMenu();
    bool menuOpen() const { return menu_.isOpen(); }
    // A key, a pad's button or a click while it is open
    void menuKey(const platform::KeyPress& press);
    // True once, after the menu changed an option (to keep them)
    bool takeSettingsChanged();
    // The menu's last line was chosen: the program ends (or goes back to
    // the launcher)
    bool wantsQuit() const { return wantsQuit_; }
    // What the menu draws finer than the game's pixels (the pad's
    // picture), or nullptr; and its version
    const platform::RgbFrame* frameOverlay() const { return menu_.overlay(); }
    int frameOverlayVersion() const { return menu_.overlayVersion(); }

    // The picture shown (with the menu over it while it is open)
    const platform::IndexedFrame& frame();
    // Ours (the FPS option): how far the time is into the next tick (0-1),
    // for the smooth motion between the game's frames
    void setTickFraction(double fraction) { tickFraction_ = fraction; }
    // For the tests: the song `id` (SND) of the scenes' music, or else of the game's (MIDISND.DAT), played through
    // by the Sound Blaster Pro's chip, as stereo samples at FmMusic::kRate
    // (empty without its files or that song)
    std::vector<int16_t> renderSong(int id) const;
    // For the tests: the speaker's sound `id` (of NISIBM.DAT, or else of
    // IBMSND.DAT) played through, as stereo samples at SpeakerSound::kRate
    std::vector<int16_t> renderSpeaker(int id) const;
    // The copy that was opened
    const GameFiles& files() const { return files_; }
    // What happened since the last call, for the program's log
    std::vector<std::string> takeLog();

private:
    void run();
    // The picture of the game, without the menu
    const platform::IndexedFrame& gameFrame();
    // The sound's devices that can play (their files read)
    std::array<bool, kSoundDevices> usableDevices() const;
    // The game's sounds, by the device playing
    SoundSources soundSources();
    // The music by the device chosen (or the one that can), and the volumes
    void applySound();
    void applyVolumes();
    void menuAction(GameMenu::Action action);
    // The scene to show when level `finished` is over and `next` begins
    // (1289:0120; 0: none). It counts the Princess's scenes shown
    int levelScene(int finished, int next);
    // That scene, before the next level (1289:0274; in the scenes' task)
    void playLevelScene(int scene);
    // The scene 6 in level 8 (OVL14 2fcd:007c; in the scenes' task)
    void playVisionScene(const VisionPrince& prince);
    // The hall of fame's screen loaded (false if PRINCE.DAT lacks it)
    bool hallScreenReady();
    // The game's songs by the device playing (MIDISND.DAT, or IBMSND.DAT
    // for the speaker), or none
    const DatFile* gameSongs() const;
    // After the end, with that many minutes left (153b:1684; in the scenes'
    // task): the place in the hall of fame, the name typed, kept
    void enterHallOfFame(int minutes);
    // In the presentation (153b:1bea with 0; in the scenes' task): the hall
    // of fame for 15 seconds, if it has names. True if a key ended it
    bool showHallOfFame();
    // After it (or with none): the next level begins
    void beginNextLevel();
    bool beginPlay(int level, std::string& error);
    // After the presentation: the next demonstration (1db8:0316), the
    // scene's song going on. False if it cannot be played
    bool beginDemo();

    GameFiles files_;
    DatFile nis_;
    DatFile trans_;
    DatFile nisMidi_;  // the scenes' music for the Sound Blaster Pro: NISMIDI.DAT
    DatFile nis3vc_;   // for General MIDI: NIS3VC.DAT
    const DatFile* music_ = nullptr;   // the one played
    FmMusic fm_;       // the Sound Blaster Pro's FM chip
    bool fmReady_ = false;    // its driver, instruments and songs read
    bool midiReady_ = false;  // NIS3VC.DAT read, and a synthesizer
    bool fmOn_ = false;       // the music played by it
    DatFile nisIbm_;          // the PC speaker's: NISIBM.DAT, the scenes' songs
    DatFile ibmSnd_;          // IBMSND.DAT, the game's sounds and songs
    SpeakerSound speaker_;
    bool speakerReady_ = false;
    bool speakerOn_ = false;  // the sounds played by it
    bool soundApplied_ = false;
    Settings settings_;
    std::atomic<int> musicVolume_{100};   // read by the sound's thread
    GameMenu menu_;
    Font menuFont_;           // FONT 100 of PRINCE.DAT
    platform::IndexedFrame menuFrame_;
    bool settingsChanged_ = false;
    bool wantsQuit_ = false;
    DatFile voices_;   // NISDIGI.DAT: their voices and sounds
    DatFile sounds_;   // DIGISND.DAT: the game's sounds
    DatFile songs_;    // MIDISND.DAT: the game's songs
    bool soundsOn_ = false;
    bool songsOn_ = false;
    DatFile prince_;
    ProgramData program_;   // PRINCE.EXE's tables
    std::unique_ptr<NisPlayer> player_;
    // After the player: it ends first
    util::BlockingTask task_;
    bool stopped_ = false;
    std::unique_ptr<LevelView> view_;
    std::unique_ptr<Play> play_;
    bool startPlay_ = false;   // a key ended the presentation: the game begins
    bool keepSong_ = false;    // the scene before the level ended by itself: its song goes on
    bool inScene_ = false;     // a scene between two levels is shown
    int8_t princessSeen_ = -1; // DS:016a the last scene of the Princess shown (-1: none yet)
    bool gameOver_ = false;    // after the scene, the presentation again (the end, or no time left)
    bool inVision_ = false;    // the scene 6 is shown (level 8), the level goes on after it
    bool inFlight_ = false;    // the scene 5 is shown (level 14), the level goes on after it
    // The files whose pictures the scenes between levels also use, and
    // those of them read
    DatFile kidFile_, caverns_, ruins_, final_;
    std::vector<const DatFile*> sceneFiles_;
    bool demoNext_ = false;    // the presentation ended by itself: a demonstration
    // A demonstration ended by itself: the next presentation begins with the
    // hall of fame (1000:01ca: not the first one, DS:00ec, nor after a key
    // in a demonstration, DS:2baa)
    bool hallNext_ = false;
    HallOfFameScreen hallScreen_;
    int hallScreenState_ = 0;  // 0 not loaded yet, 1 ready, -1 missing
    bool typing_ = false;      // a name is typed in the hall of fame
    std::vector<platform::KeyPress> typed_;   // the keys typed, not yet taken
    bool demoKey_ = false;     // a key in the demonstration: the game begins
    int demoNumber_ = 0;       // DS:2ad8 the last recording played (25-27)
    HeldControls held_;
    int frameTicks_ = 0;       // ticks of the frame shown so far
    double tickFraction_ = 0;  // setTickFraction
    Canvas smoothCanvas_;      // the picture between two frames (FPS)
    platform::IndexedFrame frame_;
    std::vector<std::string> log_;
};

} // namespace pop2dos
