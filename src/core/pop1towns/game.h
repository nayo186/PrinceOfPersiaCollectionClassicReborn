#pragma once

// Prince of Persia for the FM Towns: the game as MAIN.COM plays it, a frame
// (1/60 s) at a time. For now its start: Riverhill's logo (1000:01ef) and
// the presentation (1000:053e): the title's scene with its music, the story
// in the crystal ball (four pages and their pictures, CD track 6), Jaffar
// coming down, his eyes and his face, the princess's scene (1000:a0c1) and
// the words over her room; then the demo (1000:0608): level 0 played by
// its recorded keys (core/pop1towns/play), and the presentation again. A
// key brings the title's menu (core/pop1towns/menus) and the game: level 1
// or a saved one (the user disk: core/pop1towns/userDisk), a level again
// after a death, the next one at its exit (its best time kept, its replay
// going on), the princess's scenes between levels, the time over and the
// end (core/pop1towns/ending).

#include <array>
#include <atomic>
#include <deque>
#include <string>
#include <vector>

#include "core/pop1towns/captionScene.h"
#include "core/pop1towns/cdMusic.h"
#include "core/pop1towns/ending.h"
#include "core/pop1towns/fmMusic.h"
#include "core/pop1towns/gameCd.h"
#include "core/pop1towns/kanjiFont.h"
#include "core/pop1towns/menus.h"
#include "core/pop1towns/menuWindow.h"
#include "core/pop1towns/play.h"
#include "core/pop1towns/playDraw.h"
#include "core/pop1towns/playRam.h"
#include "core/pop1towns/princessScene.h"
#include "core/pop1towns/screen.h"
#include "core/pop1towns/storyScene.h"
#include "core/pop1towns/titleScene.h"
#include "core/pop1towns/userDisk.h"
#include "platform/rgbFrame.h"
#include "util/blockingTask.h"
#include "util/translation.h"

namespace pop1towns {

class Game {
public:
    // Opens the player's CD in that folder and starts at the logo. The
    // letters are ours; for development, `fontRom` names the FM Towns' font
    // ROM to use instead (empty: none). False, with a reason in `error`,
    // if the CD or a file of it cannot be read.
    bool start(const std::string& folder, const std::string& fontRom, std::string& error);
    // The texts in another language (before start(); none: the original's
    // Japanese)
    void setTranslation(const util::Translation& translation) { translation_ = translation; }
    // Started by the launcher (before start()): the game's menu's last item
    // goes back to it, else it ends the program
    void setFromLauncher(bool fromLauncher) { fromLauncher_ = fromLauncher; }
    // Not the original's: our options (the volumes heard at once)
    void setOptions(const Menus::Options& options);
    const Menus::Options& options() const { return menus_.options; }
    // Not the original's: a new key (1) or pad's button (2) waited for in
    // the controls' windows, 0 none; control() gives it (its scancode, or
    // its PadButton; -1 to give up)
    int waitingControl() const { return inMenus() ? menus_.waitingControl() : 0; }
    void control(int code) { menus_.control(code); }
    // Not the original's: the pad's picture over the screen in its window
    // (nullptr when it is not open), and its version
    const platform::RgbFrame* overlay() { return inMenus() ? menus_.overlay() : nullptr; }
    int overlayVersion() const { return menus_.overlayVersion(); }
    // The title's or the game's menu is open
    bool inMenus() const { return step_ == Step::Menu || step_ == Step::GameMenu; }
    // True once after the player changed an option in the game's menu
    bool takeOptionsChanged()
    {
        const bool changed = optionsChanged_;
        optionsChanged_ = false;
        return changed;
    }
    // The player chose to go back to the launcher (or to end the program)
    bool leaving() const { return leaving_; }
    // For development: the game started at once at that level (1-14),
    // the kid in room `room` (1-24; 0 the level's own)
    void startAtLevel(int level, int room = 0);
    // For development: the game started with the princess's scene before
    // level `level` (2, 4, 6, 8, 9, 12; 15 the end, 16 the time over),
    // `minutes` left
    void startAtScene(int level, int minutes);
    // For development: a word of MAIN.COM's memory changed
    void poke(uint16_t at, uint16_t value) { ram_.setW(at, value); }
    // A frame of the game
    void tick();
    // The screen as it is now
    const platform::RgbFrame& frame();
    // Not the original's (the smooth motion): the screen in the game with
    // its people slid towards where the next step has them, `fraction` of
    // a frame after the last tick; elsewhere as frame()
    const platform::RgbFrame& frameBetween(double fraction);
    // For development: the page shown drawn again from what was kept, its
    // people not moved (in the game, or the princess's scenes): 1 if it is
    // the same, 0 if not, -1 if there is nothing to draw between now
    int betweenSame();
    // A key was pressed (it ends the presentation and the demo)
    void keyPressed() { keyPressed_ = true; }
    // A key of the FM Towns keyboard typed (its code, menu::kKey...): the
    // menus read them (Esc gives up, letters for the player's name)
    void typed(uint8_t code);
    // The file that is the user disk (in UserData)
    void setUserDisk(const std::string& path) { userDisk_.setPath(path); }
    // True if Esc leaves the program now (the presentation, the title's
    // menu waiting for its item); else it is typed (in the game it opens
    // the game's menu)
    bool escapeLeaves() const;
    // What the pad (its 6 bits: up, down, left, right, A, B) and the
    // keyboard (the same directions, 0x10 Space) hold now
    void input(uint8_t pad, uint8_t keys)
    {
        pad_ = pad;
        keys_ = keys;
    }
    // The title is on the screen (the launcher's picture)
    bool titleShown() const { return step_ == Step::Title && titleScene_.nameShown(); }
    // The lines for the play log since the last call
    std::vector<std::string> takeLog();

    // The sound of the next `frames` stereo frames at util::kCdAudioRate
    // (the CD's music, the FM chip's songs and effects over it), from the
    // sound's thread
    void fillSound(int16_t* stereo, int frames);

private:
    enum class Step {
        LogoWait, LogoIn, LogoShown, TitleOut, Title,  // the logo and the title
        BallWait, BallOut, BallIn,          // 1000:9d9d: the crystal ball
        Story, PictureWait, PictureIn,      // 1000:9de5: the story's pages and their pictures
        EndWait, EndIn,                     // 1000:9e3d: the ball again
        JaffarWait, JaffarDown, JaffarAfter, Face,  // 1000:9e8c, 1000:9f8f
        Princess, Caption, RoomOut,         // 1000:a0c1, 2810:3fd0, 1000:ac73
        Menu,                               // 2810:146a: the title's menu
        GameMenu,                           // 2810:03f5: the game's menu
        Playing,                            // 1000:074c: the demo or the game
        StartOut, LevelOut, GameOut,        // 1000:ac73: to black before the game, a level, after it
        TimeOver,                           // 1000:07ac: to black, no time left
        BestTime, NextReplay,               // 2810:1ac3, 2810:1820: after a level
        LevelScene,                         // 1000:a21c: the princess's scene before a level
        Ending,                             // 1000:082b: the end's pictures, names, palace
        Held
    };
    void enter(Step step);
    // A song of the game's table (SUBPROG.COM 2810:591d): a CD track or a
    // song of the FM chip
    void playSong(int song);
    // A CD track or a song of the FM chip, as MAIN.COM starts them
    void song(int number, bool cdTrack, bool repeat);
    // A picture of the presentation's list (1000:9c94), by its number
    const std::vector<uint8_t>& picture(int number) const { return pictures_[size_t(number)]; }
    // The story's page `page` (its moving pictures on pages 1 and 3)
    void startStory(int page);
    // 1000:9f0a: page 0 two rows down, and Jaffar's next rows on top
    void jaffarDown();
    // 1000:9ff8, 1000:a01a: a part of Jaffar's face drawn on page 1 and
    // copied to page 0
    void drawFace(int step);
    // 1000:0608: the demo (`demo`, 1000:0595) or the game started: the
    // title's menu first (`level` 0), or for development at that level
    void startPlay(bool demo, int level = 0, int room = 0);
    // 1000:068a: after the title's menu: back to the demo or the game
    void afterMenu();
    // 1000:9af4: the game's menu over the level
    void openGameMenu();
    // 1000:9b0e: after it, the game goes on (or is quit)
    void afterGameMenu();
    // 1000:069e: the level's files, the level started (the kid in room
    // `room` for development, 0 his own)
    void levelFiles(int room);
    // The first pass of a level started
    void firstPass();
    // A frame (a vertical blank) of the level; Going while it goes on
    Play::Step playTick();
    // The pass's frame drawn (twice into a new room) and its wait started
    void drawPass();
    // What follows a pass that ended the demo, the level or the game
    void endOfPass(Play::Step end);
    // 1000:07fe: the level's exit taken: to black (then its best time)
    void levelEnded();
    // 1000:0c29: the next level, after its scene (1000:a21c) if it has one
    void goToNextLevel();
    // 1000:a21c: the princess's scene before level `level` (16: the time
    // over)
    void startScene(int level);
    // 1000:0c36: after it, the level's files; or the end
    void afterScene();
    // 1000:082b: the end: its pictures first
    void startEnding();
    // 1000:0952: the end's clip `clip` (1-9): its level played by its keys
    void startClip(int clip);
    // 1000:07cd: a clip over: its names
    void clipEnded();
    // After a part of the end: the next clip, the palace, or the start
    void afterEndingPart();
    // The kid's four picture tables (for the scenes)
    std::array<const SpriteTable*, 4> kidTables() const;
    // 1000:053e: the presentation again, from the title
    void presentationAgain();
    // A palette of MAIN.COM's memory (8 words at `at`) put on the screen
    void showPalette(uint16_t at);
    // The page shown and the palette after a flip
    void showPage();

    GameCd cd_;
    CdMusic music_;
    FmMusic fm_;
    KanjiFont font_;
    std::vector<uint8_t> subprogram_;   // SUBPROG.COM, the graphics module (its tables)
    util::Translation translation_;
    bool fromLauncher_ = false;
    // Ours, the smooth motion: what each page's last frame drew
    std::array<DrawnFrame, 2> drawn_;
    unsigned drawnCount_ = 0;
    Page betweenPage_;
    bool optionsChanged_ = false;
    bool leaving_ = false;
    std::atomic<float> cdVolume_{1.0f};   // the CD's music (the sound's thread reads it)
    std::vector<uint8_t> texts_;        // its copy for the story and the words over the room (translated)
    Screen screen_;
    TitleScene titleScene_;
    StoryScene storyScene_;
    PrincessScene princessScene_;
    CaptionScene captionScene_;
    std::vector<uint8_t> title_;     // TITLE.DAT
    std::vector<uint8_t> moyou_;     // MOYOU.DAT: under the title's menu
    std::vector<uint8_t> demoKeys_;  // DEMOPLAY.KEY
    std::vector<uint8_t> palette_;   // PALET.DAT: the game's colours 1-7
    std::array<std::vector<uint8_t>, 16> pictures_;  // JAFFER1.DAT to JAF_E4.DAT
    PlayRam ram_;                    // MAIN.COM's memory for the game
    Play play_{ram_};
    bool screenOff_ = false;         // 1000:5691: off while a new room is drawn twice
    bool drewTwice_ = false;         // the pass drew a new room twice
    bool keyPressed_ = false;        // a key pressed since the last frame
    bool demo_ = false;              // the level played is the demo
    uint8_t pad_ = 0;                // the pad's bits held now
    uint8_t keys_ = 0;               // the keyboard's
    Step step_ = Step::LogoWait;
    int frames_ = 0;                 // frames of this step
    int storyPage_ = 0;
    int jaffarRow_ = 0;              // cs:[9f08], in rows
    int faceStep_ = 0;
    bool replayGoesOn_ = false;      // SUBPROG.COM's function 5 found the next level's replay
    int endingPart_ = 0;             // the end: 0 its pictures, 1-9 a clip's names, 10 the palace
    platform::RgbFrame frame_;
    std::vector<std::string> log_;
    // The menus: SUBPROG.COM's copy they may change, the keyboard's codes
    // typed, the user disk; their code runs as menuTask_ (the last member:
    // it ends first)
    std::vector<uint8_t> menuProgram_;
    std::deque<uint8_t> typed_;
    UserDisk userDisk_;
    MenuWindow window_{ram_, screen_, menuProgram_, font_, menuTask_, typed_};
    Menus menus_{ram_, window_, userDisk_};
    Ending ending_{screen_, menuTask_};  // runs as menuTask_ too
    util::BlockingTask menuTask_;
};

} // namespace pop1towns
