#pragma once

// The princess's scenes, as MAIN.COM plays them (1000:a21c): her room
// (PROOM.DAT) with what stands in front (VCLIP.DAT), the princess
// (CHTAB6.DAT), Jaffar (CHTAB7.DAT), the mouse and the kid (his own tables)
// moving by their sequences, the two torches' flames, the hourglass and its
// sand, the white flashes of Jaffar's spell. The presentation's (1000:a860,
// after Jaffar's face; the words over the room follow, CaptionScene), the
// ones before levels 2, 4, 6, 8, 9 and 12, the end's (after level 14) and
// the one when the time is over. Each step is drawn on the page not shown
// (the background under each picture kept to put it back two steps later)
// and the pages change at its end. Its song is the caller's to start
// (songOf).

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/pop1towns/gameCd.h"
#include "core/pop1towns/screen.h"
#include "core/pop1towns/sprites.h"

namespace pop1towns {

class PrincessScene {
public:
    // Reads its files from the game disk and MAIN.COM's tables (the
    // sequences, the frames, the flames, the hourglass). False, with a
    // reason in `error`, if one is missing.
    bool load(const GameCd& cd, std::string& error);

    // 1000:a241: true if there is a scene before level `level` (0 the
    // presentation's, 15 the end's, 16 the time over)
    static bool hasScene(int level);
    // 1000:a2d4: its song
    static int songOf(int level);
    // Starts the scene before level `level` (1000:a268): the room drawn on
    // page 1 and dissolved onto page 0. The presentation's (level 0) comes
    // over Jaffar's face: page 1 shown, the dissolve unseen. `minutes` are
    // the time left (the hourglass), `random` the game's second random
    // numbers (0xf279), `kidTables` the kid's four picture tables (for the
    // kid and the mouse), `sounds` if the characters' sounds are heard
    void start(Screen& screen, int level, int minutes, uint16_t random,
               const std::array<const SpriteTable*, 4>& kidTables, bool sounds);
    // A frame of it; false when it has ended (the presentation's: page 0
    // then shown and the one written)
    bool tick(Screen& screen);
    // 1000:a431: true if a key leaves it (not the end's, nor the time's)
    bool skippable() const { return level_ < 0xf; }
    // The game's second random numbers as the scene leaves them
    uint16_t random() const { return random_; }
    // Not the original's, for the smooth motion: how far the step shown is
    // towards the next one, already drawn on the other page (`fraction`
    // of a frame more), from 0 to 1; -1 if the next one is not drawn
    double progress(double fraction) const;
    // Not the original's: the page shown drawn again into `target` with
    // the characters `progress` of the way towards where they are on the
    // other page (not when they turn or jump far)
    void between(const Screen& screen, double progress, Page& target) const;
    // An effect of the characters' sequences (the princess's steps...)
    std::function<void(int)> onSound;

private:
    // A character's record (1000:e6c6 Jaffar, 1000:e706 the princess)
    struct Actor {
        int kind = 0;         // [0]: 0 the kid, 5 the princess, 6 Jaffar, 0x18 the mouse
        int frame = 0;        // [2]: 0 none
        uint8_t direction = 0;  // [3]: 0x80 facing right (its pictures turned)
        int x = 0;            // [4]: in 4 pixels, from 40
        int y = 0;            // [6]: in 2 rows, its feet
        size_t sequence = 0;  // [8]: where it goes on in MAIN.COM
    };
    // A picture to draw this step (1000:cdb8, 12 bytes each)
    struct Drawn {
        int kind = 0;         // which background buffer: 0-1 flames, 2 sand,
                              // 3 hourglass, 4 princess, 5 Jaffar
        int x = 0;            // in 4 pixels from 40
        int y = 0;            // its top row, from 8
        SpriteSize size;
        int image = 0;        // from 0
        bool mirrored = false;
        const SpriteTable* table = nullptr;
    };
    // The background kept under a picture (1000:f1a8 and 1000:f1da, 8 bytes
    // each, and the buffers of 1000:b035 and 1000:b041)
    struct Kept {
        int at = 0;           // its first byte on the page
        int words = 0;        // of each row
        int rows = 0;
        std::vector<uint8_t> bytes;  // plane by plane
    };
    enum class Phase { In, Waiting, AfterFlash, Done };

    // 1000:4f2e: a sequence from MAIN.COM's table (its number from 1)
    void setSequence(Actor& actor, int sequence) const;
    // 1000:4f58: the sequence's commands up to its next frame
    void advance(Actor& actor);
    // A command of a scene's script
    enum class Op { Steps, Princess, Other, Speed, Hourglass, HourglassSand, Flash, Sand,
                    EvenPage, Hide, Forward, Kid, Mouse };
    struct Command {
        Op op;
        int value;
        int other;
    };
    // The scene's characters as it starts, and its script
    void setUp(int minutes);
    // 1000:a832: the hourglass by the minutes left (3 full to 7 nearly empty)
    static int hourglassOf(int minutes);
    // 1000:aafa: the princess standing; 1000:aabf: the mouse; 1000:ab9d:
    // the kid coming in; then the sequence's first frame
    void placePrincess();
    void placeMouse();
    void placeKid();
    // 1000:4f2e and 1000:4f58: a sequence and its first frame
    void startSequence(Actor& actor, int sequence);
    // 1000:a496: the pictures of this step
    void buildList();
    void addFlames();
    void addPicture(int kind, int x, int y, int image);   // 1000:a745
    void addActor(int kind, const Actor& actor);           // 1000:a79a
    // 1000:a512: the background under each picture kept, for `page`
    void keep(const Page& from, int page);
    // 1000:a4ab: the background kept for `page` put back on it
    void putBack(Page& to, int page);
    // 1000:a548: the pictures drawn
    void drawList(Page& to) const;
    // Not the original's: where a picture stands: the middle of its
    // pixels across, its bottom row
    static void anchor(const Drawn& d, double& x, double& y);
    // 1000:5250: the next frame of a flame, at random
    uint8_t flameFrame(uint8_t last);
    // The script (1000:a860) up to its next step, and that step (1000:a431)
    bool nextStep(Screen& screen);
    void step(Screen& screen);

    std::vector<uint8_t> main_;       // MAIN.COM (its tables and sequences)
    std::vector<uint8_t> room_;       // PROOM.DAT
    std::vector<uint8_t> front_;      // VCLIP.DAT: what stands in front of the characters
    std::array<SpriteTable, 2> tables_;  // CHTAB6.DAT, CHTAB7.DAT
    std::array<const SpriteTable*, 4> kidTables_{};
    std::vector<Command> script_;
    std::array<uint8_t, 3> flameState_{};  // 1000:b05b, as MAIN.COM leaves it
    std::vector<uint8_t> screenMask_;  // the stack segment [cc02]: 1 where the characters show
    std::array<uint16_t, 8> palette_{};    // the colours to come back to after a flash

    Actor jaffar_, princess_;   // 1000:e6c6 (Jaffar, the mouse or the kid), 1000:e706
    std::vector<int> sounds_;   // the step's effects, heard as the pages change
    bool soundsOn_ = false;
    int level_ = 0;
    std::vector<Drawn> list_;
    std::array<std::vector<Kept>, 2> kept_;   // for each page
    size_t next_ = 0;            // the script's next command
    int stepsLeft_ = 0;          // of the script's present command
    int speed_ = 0;              // [f1a0]: a step lasts speed / 4 + 4 frames
    int sand_ = -1;              // [f1a2]: the sand's frame (0-2), -1 none
    bool hourglass_ = false;     // [f1a3]
    int hourglassTime_ = 0;      // [f1a4]
    int flashes_ = 0;            // [f21e]
    int flashColour_ = 0;        // [f21d]
    int flame_ = 0;              // [f210]: the flame drawn last
    uint16_t random_ = 0;        // [f279]
    int writePage_ = 0;          // [cda3]
    Phase phase_ = Phase::Done;
    int frames_ = 0;
    int stepFrames_ = 0;
    // Not the original's, for the smooth motion: each page's pictures and
    // its step's number
    std::array<std::vector<Drawn>, 2> drawn_;
    std::array<unsigned, 2> drawnNumber_{};
    unsigned drawnCount_ = 0;
};

} // namespace pop1towns
