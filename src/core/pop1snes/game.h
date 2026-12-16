#pragma once

// Prince of Persia for the Super Nintendo, as the ROM's main loop (00:8042)
// plays it: the start (03:8000: Konami's logo, the title, the story), until
// a button opens the menu's screen (03:9bf0); the game from the level the
// menu chose (01:ed23); lost or ended, the menu's screen again; won, the
// start again. One tick() a frame (1/60 s); frame() is the picture of the
// last one.

#include <memory>
#include <string>
#include <vector>

#include "core/pop1snes/console.h"
#include "core/pop1snes/ending.h"
#include "core/pop1snes/intro.h"
#include "core/pop1snes/menus.h"
#include "core/pop1snes/play.h"
#include "core/pop1snes/rom.h"
#include "core/pop1snes/script.h"
#include "core/pop1snes/sprites.h"
#include "core/pop1snes/story.h"
#include "platform/rgbFrame.h"

namespace pop1snes {

class Game {
public:
    ~Game();

    // Finds and reads the ROM in the folder (American or Japanese). False,
    // with the reason in `error`, if there is none or it is another game.
    // With a translation file (Rom::translate), its patch applied to the
    // copy in memory; if it cannot be, the game is in its own language and
    // the reason is in `warning`
    bool start(const std::string& folder, const std::string& translation, std::string& error,
               std::string& warning);

    // One frame of the game: the script's steps, then the frame interrupt's work
    void tick();

    // For the tests: level `level` (from 0) started, instead of the start
    // of the game; with `room` (from 0), the prince starts in that room
    void startLevel(int level, int room = -1);
    // For the tests: the princess's scene n (1-9), then the level after it;
    // 0, the story's, then its pages; 10, the ending (03:aba8) at once;
    // 11, only its last part, the names (03:b3d5)
    void startScene(int scene);
    // For the tests: a byte of the console's memory written (7e:xxxx)
    void poke(uint32_t address, uint8_t value) { if (console_) *console_->ram(address) = value; }
    // For the tests: a byte of the console's memory read (7e:xxxx)
    uint8_t peek(uint32_t address) { return console_ ? *console_->ram(address) : 0; }
    // For the tests: the menu's screen (03:9bf0) at once
    void showMenuScreen() { if (console_) menuScreen(); }

    // The memory the console keeps while on (options, best times, the last
    // password: Menus::keptMemory), for the program to keep between runs
    std::vector<uint8_t> keptMemory() { return menus_ ? menus_->keptMemory() : std::vector<uint8_t>{}; }
    void setKeptMemory(const std::vector<uint8_t>& bytes);

    // The log's lines of the level played since the last call (Play::takeLog)
    std::vector<std::string> takeLog() { return play_ ? play_->takeLog() : std::vector<std::string>{}; }

    // The pad held this frame (Play::setPad's word), while a level is played
    void setPad(uint16_t buttons);

    // For the tests: level `level` (from 0) loaded and its room `room`
    // (from 0) shown, instead of the start
    void showRoom(int level, int room);

    // For the tests, after showRoom: the room to the left (0), right (1),
    // up (2) or down (3) shown, if there is one
    void showNeighbour(int direction);

    // For the tests: the sound made, as the sound's thread takes it
    void fillSound(int16_t* stereo, int frames)
    {
        if (console_)
            console_->sound.fill(stereo, frames);
    }

    // The picture of the last frame, 256x224
    const platform::RgbFrame& frame();

    // Our options menu open: only the sound unit runs, one frame (the
    // song goes on, the game waits)
    void soundFrame()
    {
        if (console_)
            console_->sound.runFrame();
    }
    // The music's and the effects' volumes (0-100)
    // Our own (not the ROM's): a button in the start (the logo, the title
    // and the story) goes on to its next scene, not to the menu's screen;
    // Start and any button in the demo still go to the menu, as in the ROM
    void setSkipScenes(bool on) { skipScenes_ = on; }

    void setVolumes(int music, int effects)
    {
        if (console_)
            console_->sound.setVolumes(music, effects);
    }
    // The player's ROM (for our options menu's letters)
    const Rom& rom() const { return rom_; }

    // The console's memories (for the tests' comparisons with an emulator)
    const Console* console() const { return console_.get(); }

    // The title is fully shown (for the launcher's picture)
    bool titleShown() const { return intro_ && intro_->titleShown(); }

private:
    void menuScreen();       // 03:9bf0
    void startChosenLevel(); // 00:8048: the level the menu chose

    Rom rom_;
    std::unique_ptr<Console> console_;
    Script script_;
    std::unique_ptr<Sprites> sprites_;
    std::unique_ptr<Intro> intro_;
    std::unique_ptr<Story> story_;
    std::unique_ptr<Play> play_;
    std::unique_ptr<Menus> menus_;
    std::unique_ptr<Ending> ending_;
    platform::RgbFrame frame_;
    bool inLevel_ = false;   // showRoom: no start played
    bool storyScene_ = false;   // the story's princess scene (Play's) runs
    bool inStory_ = false;      // the start's scenes (from the logo to the story's last page)
    bool skipScenes_ = false;   // a button there: the next scene
    int sinceMark_ = 0;         // frames since a scene of the story began
    int startStep_ = 0;         // 1: the story added, its princess scene next; 2: its text, the demo next
    bool demo_ = false;         // the demo's level (0x15) plays
    bool afterDemo_ = false;    // the start again from the title (03:802d)
    bool inMenuScreen_ = false; // 03:9bf0 runs
    bool inEnding_ = false;     // 03:aba8 runs (no button leaves it)
    bool journeyLevel_ = false; // a level of the ending's journey plays (03:b00d)
    void startEnding(bool creditsOnly = false);   // 03:aba8 (or only 03:b3d5)
    // 03:9bf0: the frames from the button to the screen's fade (the
    // picture's unpacking; Mesen)
    static constexpr int kMenuUnpackFrames = 40;
    uint16_t held_ = 0, pressed_ = 0;   // the pad, and the buttons pressed this frame
};

} // namespace pop1snes
