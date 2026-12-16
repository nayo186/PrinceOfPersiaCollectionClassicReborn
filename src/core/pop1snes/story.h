#pragma once

// The story after the title, as the ROM plays it (03:8000 calls 03:9671,
// then the scenes in turn): the night sky over the city with its two pages
// of text (03:8083); the garden, the adventurer and the princess
// (03:8337); ... Each scene is added to the script as steps.

#include <cstdint>
#include <functional>

#include "core/pop1snes/console.h"
#include "core/pop1snes/script.h"
#include "core/pop1snes/sprites.h"

namespace pop1snes {

class Story {
public:
    Story(Console& console, Script& script, Sprites& sprites)
        : console_(console), script_(script), sprites_(sprites) {}

    // Adds the story's scenes to the script
    void start();

    // 03:93bc, after the princess's scene (02:c821, scene 0, which Play
    // shows): her room darker, its three pages of text; then to black
    // (03:93de, 03:8056)
    void princessText();

private:
    void add(std::function<void()> action, int frames = 0) { script_.add(std::move(action), frames); }
    void addFirst(std::function<void()> action, int frames = 0) { script_.addFirst(std::move(action), frames); }

    // --- The night sky
    void prepare();        // 03:9671: the sky again and its water
    void princessPage(int n, bool fadeOut);   // 03:93f0 / 03:93e9
    void princessRoomLight(int level);        // 03:945e
    void skyScene();       // 03:8083
    // 03:812e: `turns` x `frames` frames of the sky (stars, water)
    void sky(int turns, int frames);
    void skyFrame();       // 03:8149, 8183, 820d
    void twinkle();        // 03:8149: a star on or off, at random
    void water();          // 03:8183: the moon's reflection, every 4 frames
    // 03:80ad: a page of text, faded in, then shown; 03:80a6 also fades it
    // out (03:8108)
    void page(int n, bool fadeOut);

    // --- The garden
    // 03:8337 (part 0, the two together) and 03:86b0 (part 1, the arrest)
    void gardenScene(int part);
    void gardenTurn();     // 03:8353: a turn of the loop (2 frames)
    void gardenAnimate();  // 03:8382: the figures' next drawings, the commands' timer
    void gardenDraw();     // 03:83ea: the three figures
    uint8_t gardenCommand();         // 03:86a4 at $0c5d

    // --- The palace hall
    // The Japanese ROM's two dungeon scenes, after the gardens
    void dungeonScene();   // 03:8a63: the guards and the prisoner in chains
    void dungeonTurn(int turnsLeft);   // 03:8a7d: a turn (2 frames)
    void cellScene();      // 03:8dcd: the prince in his cell, a page
    void cellTurn(int turnsLeft);      // 03:8de9: a turn (2 frames)
    void cellSetUp(int scene);         // 03:8bcf, 03:8f66 (after the picture)
    int cellCommand(uint32_t list, uint32_t page);   // 03:8ac6/8c8f, 03:8e49/9024
    void cellTorches(uint16_t first);  // 03:8b61, 03:8ef8: two flames
    void hallScene();      // 03:9096
    void hallSetUp();      // 03:90d2 (after the picture)
    void hallFill(uint16_t from, uint32_t base, bool front);   // 03:a4b2, 03:a4e3
    void hallTorchPlaces(); // 03:90fe
    // 03:913d: groups of 6 turns (0 = 256), then a frame; false once the
    // walker is out of sight
    void hallGroups(int groups, int next);
    void hallTurn(int turnsLeft, int groupsLeft, int next);
    void hallAnimate();    // 03:9161
    void hallBack();       // 03:91c6: the back wall one point on
    void hallFront();      // 03:9208: the floor and pillars one point on
    void hallDraw();       // 03:92a6
    void hallEnd();        // 03:90c7

    uint8_t random();      // 03:ab98

    Console& console_;
    Script& script_;
    Sprites& sprites_;
    // The program's variables, kept in the console's work RAM where it keeps them
    uint8_t& at(uint16_t address) { return *console_.ram(address); }
    uint8_t& waterTurn() { return at(0x0b81); }
    uint8_t& frames() { return at(0x0b82); }
    uint8_t& seed() { return at(0x0524); }
    uint8_t& figureA() { return at(0x0c29); }   // the first figure's step (drawing 0x4b5 + 03:85fd)
    uint8_t& figureB() { return at(0x0c2a); }   // the second's (0x4b1 + 03:85ea)
    uint8_t& figureC() { return at(0x0c2b); }   // the third's (0x4db + n)
    uint8_t& command() { return at(0x0c5d); }   // the commands' place (2 bytes each)
    uint8_t& timer() { return at(0x0c5e); }     // frames left of the command
    // The hall's ($0b7f the walker's x, $0b81 its step, $0b86 and $0b88 the
    // two layers' scroll, $0b93-$0b98 the torches' x)
    uint16_t word(uint16_t address) { return console_.ramWord(0x7e0000 + address); }
    void setWord(uint16_t address, uint16_t v) { console_.setRamWord(0x7e0000 + address, v); }
    int part_ = 0;              // the garden's part
    int groupTurn_ = 0;         // 03:8364: the turn in its group of 5
    bool slowTurn_ = false;     // the turn after a page takes a frame more (measured)
};

} // namespace pop1snes
