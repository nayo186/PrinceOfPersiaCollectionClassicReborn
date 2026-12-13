#pragma once

// The title sequence of Prince of Persia (DOS), as show_title (1000:19b8)
// plays it: the palace fades in, "Broderbund Software presents", "a game by
// Jordan Mechner", the game's name, the first page of the story, the
// princess scene (played by the caller: see wantsCutscene), the second page,
// the name again and the credits. Also the victory after the last scene
// (1000:333a). It advances in ticks of 1/60 s, the rate PRINCE.EXE sets the PC's
// timer to (1cc8:7376 with 60).

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/pop1dos/imageSet.h"
#include "core/pop1dos/princeExe.h"
#include "core/pop1dos/sound.h"
#include "platform/indexedFrame.h"

namespace pop1dos {

class TitleSequence {
public:
    // Loads TITLE.DAT from the game folder and starts from the beginning.
    // Returns false if it cannot be read; `error` says why.
    bool load(const std::string& gameFolder, std::string& error);

    // The sounds it plays (kept by the caller).
    void setSound(Sound* sound) { sound_ = sound; }
    // The program, for its font and the Hall of Fame's rectangles.
    void setExe(const PrinceExe* exe) { exe_ = exe; }

    // Starts again from the beginning.
    void restart();
    // Plays the victory instead (1000:333a, after the last scene): the
    // music, the last page of the story, the palace; then tick() ends.
    // remMin and remTick are the time left (DS:516e, 5172): if it is one of
    // the six best, the player writes a name for the Hall of Fame.
    void startVictory(int remMin, int remTick);
    // A key pressed during the victory: ends its waits (1cc8:0edd, 1cc8:0e31)
    // or is a character of the name (1cc8:0538): 8 deletes, 13 ends, 27 clears.
    void keyPressed(int key);
    // True while the sequence waits for the princess scene (1000:3638 with
    // 1000:2f3c) to be played; call cutsceneEnded() once it has been.
    bool wantsCutscene() const { return wantsScene_; }
    void cutsceneEnded() { sceneDone_ = true; }

    // Advances one tick. Returns false once the sequence has ended (the
    // original then plays the demo, not done yet).
    bool tick();

    // The picture on the screen now.
    const platform::IndexedFrame& screen() const { return screen_; }

    // The game's name over the palace, with its colours, as the title shows
    // it before the story (the launcher's picture of the version).
    platform::IndexedFrame namePicture() const;

    // The letters the translation needs that our fonts of the pictures lack
    // (left out of them; empty when nothing is missing)
    const std::string& missingLetters() const { return missingLetters_; }

private:
    std::string missingLetters_;
    // A step returns true when it has finished; it is called once per tick
    // until then (a step that does not wait finishes in the same tick)
    using Step = std::function<bool()>;

    // The Hall of Fame (PRINCE.HOF in UserData): 6 entries of 29 bytes, a
    // name of up to 24 characters, then the minutes and ticks left
    struct HofEntry {
        std::string name;
        int min = 0;
        int tick = 0;
    };
    void loadHof();
    void saveHof() const;
    void drawHofList(platform::IndexedFrame& frame) const;
    void drawHofText(platform::IndexedFrame& frame, const std::string& text, int entry, int horizontal) const;
    Step drawHofScreen();
    Step enterName();
    Step onlyIf(bool* condition, Step step);

    void buildSteps();
    void buildVictorySteps();
    void showPalette();
    // In EGA, the colour of the story pages' background (value 14 of
    // their set; load_title_images, 1000:22c6)
    void setEgaPageColour(int colour);

    // The steps of show_title
    Step drawOffscreen(const ImageSet& set, int image, int x, int y, int blit);
    Step copyToScreen();
    Step setTimer(int ticks);
    Step waitTimer();
    Step fadeIn(uint16_t rowBits);
    Step fadeOut(uint16_t rowBits);
    // A fade outside VGA, by blinds: one tick of it; true once it has ended
    bool blinds(bool in);
    Step wipeLeftToRight();
    // The princess scene, played outside
    Step princessScene();
    // Waits for the timer or a key (1cc8:0edd)
    Step waitTimerOrKey();
    // Waits for the music to end or a key (1cc8:0e31)
    Step waitMusicOrKey();
    // Starts sound `id` (-1: a song not played yet) and counts its ticks
    Step startMusic(int id);
    // Waits for the music to end (-1), or `ticks` since it started
    Step waitMusic(int ticks);

    ImageSet palace_;   // set 50, palette row 12
    ImageSet story_;    // set 40, palette row 11

    // The original draws into an off-screen picture and copies it
    platform::IndexedFrame offscreen_;
    platform::IndexedFrame screen_;
    // The palette as the sets give it and as shown now (VGA, 0-63)
    std::array<uint8_t, 768> palette_{};
    std::array<uint8_t, 768> shown_{};

    std::vector<Step> steps_;
    size_t current_ = 0;
    int timer_ = 0;         // timer 0 (DS:34c6), counted down every tick
    int stepTicks_ = 0;     // ticks the current step has been running
    int fadeLevel_ = 0;
    int wipeX_ = 0;
    int musicTicks_ = 0;    // ticks since the music started
    Sound* sound_ = nullptr;
    bool wantsScene_ = false;
    bool sceneDone_ = false;
    bool keyHit_ = false;
    uint8_t pageBackground_[3] = {};
    const PrinceExe* exe_ = nullptr;
    std::vector<HofEntry> hof_;     // DS:4258 entries at DS:5a8a
    bool hofShown_ = false;         // the title shows it if not empty
    bool newEntry_ = false;         // the victory's time goes into it
    int entry_ = 0;
    std::vector<int> nameKeys_;
    int nameX_ = 0;
    int cursorTimer_ = 0;
    bool cursorOn_ = false;
    std::vector<uint8_t> boxSaved_; // the pixels under the name's box (1cc8:3b81)  // colour 14 of the story row as TITLE.DAT has it
};

} // namespace pop1dos
