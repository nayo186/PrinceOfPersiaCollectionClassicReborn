#pragma once

// The game as PRINCE.EXE runs it, as far as it is done: the title sequence,
// then the levels, played. What the keys do comes from process_key
// (1000:05a1); how it starts, from start_game (1000:0417).

#include <string>

#include "core/pop1dos/gameMenu.h"
#include "core/pop1dos/levelView.h"
#include "core/pop1dos/play.h"
#include "core/pop1dos/princeExe.h"
#include "core/pop1dos/settings.h"
#include "core/pop1dos/sound.h"
#include "core/pop1dos/titleSequence.h"
#include "platform/indexedFrame.h"
#include "platform/window.h"

namespace pop1dos {

class Game {
public:
    // Starts as start_game does: the title screen if `startLevel` is 0, the
    // demo if it is negative,
    // otherwise that level. `cheats` is the original's "improved" word.
    // Returns false if something cannot be read; `error` says why.
    bool start(const std::string& gameFolder, bool cheats, int startLevel, std::string& error);

    // For tests: start() puts the prince at this tile (0-29) of this room.
    void setStartOverride(int room, int tilepos) { play_.setStartOverride(room, tilepos); }

    // Shows room `room` of the current level instead of the start room
    // (for tests). Returns false if the room does not exist.
    bool showRoom(int room);

    // A key pressed. Returns false if something cannot be read; `error` says why.
    bool processKey(const platform::KeyPress& press, std::string& error);

    // Advances the game by one tick (1/60 s, the original's timer) with the
    // keys held down. Returns false if something cannot be read; `error` says why.
    bool tick(const HeldControls& held, std::string& error);

    // True once Ctrl+Q has asked to leave (1cc8:0e31 calls 1cc8:0c76), or
    // the menu's last line.
    bool wantsQuit() const { return quit_; }
    // Not the original's: started by the launcher, the menu's last line
    // goes back to it (backToLauncher()); Ctrl+Q still leaves.
    void setFromLauncher(bool on) { menu_.setFromLauncher(on); fromLauncher_ = on; }
    // True when the game ends to go back to the launcher.
    bool backToLauncher() const { return backToLauncher_; }

    // The sounds (for tests).
    const Sound& sound() const { return sound_; }

    // The picture to show (with the menu over it while it is open).
    const platform::IndexedFrame& frame() const;
    // Ours: what frame() has to show over it, finer than its pixels (the
    // menu's pad), or nullptr; its version changes with its pixels.
    const platform::RgbFrame* frameOverlay() const { return menu_.overlay(); }
    int frameOverlayVersion() const { return menu_.overlayVersion(); }
    // Not the original's (the smooth motion option): how far the time is
    // into the tick after the last one run (0-1), for the picture between
    // two frames of play.
    void setTickFraction(double fraction) { tickFraction_ = fraction; }

    // The player's options: the sound's are used at once.
    const Settings& settings() const { return settings_; }
    void setSettings(const Settings& settings);
    // True once after the menu has changed the options.
    bool takeSettingsChanged();

    // What happened in the last frame of play, for the game log (empty if
    // nothing changed or no frame was played).
    std::string takeLogLine();

private:
    // What is on: the title sequence, the princess scene within it, a level,
    // a scene between levels (or at the end), the victory
    enum class Mode { Title, TitleScene, Play, Scene, Victory, Demo };
    // After a scene: a level, the title, the victory
    enum class AfterScene { Level, Title, Victory };

    bool startLevel(int number, bool newGame, std::string& error);
    bool startTitle(std::string& error);
    bool startScene(uint16_t scene, bool princessInCutscenes, AfterScene after, std::string& error);
    // The next level, after its scene if it has one (play_level, 1000:4ccc)
    bool nextLevel(int number, std::string& error);
    // Draws for the graphics mode of the options from now on (the level's
    // scenery loaded again); kept as it was if its files are missing
    void applyGraphicsMode();
    void openMenu();
    void closeMenu();
    // What the menu asked for
    void menuAction(GameMenu::Action action);

    std::string gameFolder_;
    bool cheats_ = false;
    Mode mode_ = Mode::Title;
    bool titleLoaded_ = false;
    LevelGraphics sceneGraphics_;
    AfterScene afterScene_ = AfterScene::Level;
    int sceneLevel_ = 0;        // the level after the scene
    bool sceneKey_ = false;     // a key pressed during a scene
    bool quit_ = false;
    bool fromLauncher_ = false;
    bool backToLauncher_ = false;
    PrinceExe exe_;             // for the sound tables
    Sound sound_;
    TitleSequence title_;
    LevelView view_;
    Play play_;
    int ticksInFrame_ = 0;      // ticks since the last frame of play
    bool framePlayed_ = false;
    double tickFraction_ = 0;   // setTickFraction
    int framesDrawnSeen_ = 0;   // Play::framesDrawn() after the last frame of play
    bool frameDrawnNew_ = false; // the last frame of play drew a picture
    mutable platform::IndexedFrame smoothFrame_;
    Settings settings_;
    bool settingsChanged_ = false;
    GameMenu menu_;
    mutable platform::IndexedFrame menuFrame_;
    mutable platform::IndexedFrame shownFrame_;     // with the card's colours
};

} // namespace pop1dos
