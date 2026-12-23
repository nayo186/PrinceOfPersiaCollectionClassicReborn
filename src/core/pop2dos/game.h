#pragma once

// Prince of Persia 2: The Shadow and the Flame (DOS, 1993): the game as the
// program shows it. It opens the player's copy, plays the presentation
// (storyScene.h, titleScene.h) with its music and, when a key ends it, the
// game from level 1, as 1000:00b2 does (play.h); the rest of the game comes
// step by step (docs/ROADMAP.md).

#include <memory>
#include <string>
#include <vector>

#include "core/pop2dos/datFile.h"
#include "core/pop2dos/gameFiles.h"
#include "core/pop2dos/levelView.h"
#include "core/pop2dos/nisPlayer.h"
#include "core/pop2dos/play.h"
#include "core/pop2dos/programData.h"
#include "platform/indexedFrame.h"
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
    bool playLevel(int level, int room, int tile, std::string& error);
    // For the developers: level `level` over at once, its scene shown (the
    // ship after level 1), then the next level
    bool sceneAfterLevel(int level, std::string& error);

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

    // The picture shown
    const platform::IndexedFrame& frame();
    // For the tests: the song `id` (SND) of the scenes' music, or else of the game's (MIDISND.DAT), played through
    // by the Sound Blaster Pro's chip, as stereo samples at FmMusic::kRate
    // (empty without its files or that song)
    std::vector<int16_t> renderSong(int id) const;
    // The copy that was opened
    const GameFiles& files() const { return files_; }
    // What happened since the last call, for the program's log
    std::vector<std::string> takeLog();

private:
    void run();
    // The scene shown when level `finished` is over, before the next one
    // (1289:000e; in the scenes' task)
    void playLevelScene(int finished);
    // After it (or with none): the next level begins
    void beginNextLevel();
    bool beginPlay(int level, std::string& error);
    // After the presentation: the next demonstration (1db8:0316), the
    // scene's song going on. False if it cannot be played
    bool beginDemo();

    GameFiles files_;
    DatFile nis_;
    DatFile trans_;
    DatFile music_;    // the scenes' music: NISMIDI.DAT (Sound Blaster) or NIS3VC.DAT (General MIDI)
    FmMusic fm_;       // the Sound Blaster Pro's FM chip
    bool fmOn_ = false;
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
    bool demoNext_ = false;    // the presentation ended by itself: a demonstration
    bool demoKey_ = false;     // a key in the demonstration: the game begins
    int demoNumber_ = 0;       // DS:2ad8 the last recording played (25-27)
    HeldControls held_;
    int frameTicks_ = 0;       // ticks of the frame shown so far
    platform::IndexedFrame frame_;
    std::vector<std::string> log_;
};

} // namespace pop2dos
