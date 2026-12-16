#include "core/pop1snes/game.h"

#include "core/pop1snes/level.h"
#include "core/pop1snes/picture.h"
#include "core/pop1snes/room.h"
#include "core/pop1snes/text.h"
#include "platform/audio.h"

namespace pop1snes {

namespace {
// The pad word's Start: in the start, still to the menu's screen when the
// story's skip (ours) is on
constexpr uint16_t kStartButton = 0x1000;
} // namespace

bool Game::start(const std::string& folder, const std::string& translation, std::string& error,
                 std::string& warning)
{
    if (!rom_.load(folder, error))
        return false;
    if (rom_.edition() == RomEdition::Other) {
        error = "this ROM is not Prince of Persia for the Super Nintendo (USA or Japan)";
        return false;
    }
    if (!translation.empty())
        rom_.translate(translation, warning);
    console_ = std::make_unique<Console>(rom_);
    // 00:8028: the sound program and instruments sent at the start; the
    // samples it makes go to the sound's output
    console_->sound.start();
    Sound* sound = &console_->sound;
    platform::setMusicSource(32000, [sound](int16_t* stereo, int frames) { sound->fill(stereo, frames); });
    menus_ = std::make_unique<Menus>(*console_);
    menus_->powerOn();
    sprites_ = std::make_unique<Sprites>(*console_);
    intro_ = std::make_unique<Intro>(*console_, script_, *sprites_);
    story_ = std::make_unique<Story>(*console_, script_, *sprites_);
    ending_ = std::make_unique<Ending>(*console_, script_, *sprites_, [this](int level) {
        journeyLevel_ = true;
        startLevel(level);
    });
    return true;
}

Game::~Game()
{
    if (console_)
        platform::setMusicSource(0, nullptr);
}

void Game::tick()
{
    if (!console_)
        return;
    console_->sound.runFrame();
    // A menu's window: the rest waits
    if (menus_->active()) {
        menus_->tick(held_, pressed_);
        console_->frameInterrupt();
        return;
    }
    if (inLevel_) {
        if (play_)
            play_->tick();
        console_->frameInterrupt();
        // 00:804c: the levels left: Jaffar dead, the start again;
        // otherwise (the game lost or ended) the menu's screen
        if (play_ && play_->over() && journeyLevel_) {
            // 03:b00d: a level of the ending's journey played: its picture
            // stays, the ending goes on
            journeyLevel_ = false;
            play_.reset();
            inLevel_ = false;
            return;
        }
        if (play_ && play_->over() && play_->endingDue()) {
            // 01:f3d3: after the princess's last scene, the ending; then
            // (00:804c, Jaffar dead) the start again
            play_.reset();
            inLevel_ = false;
            startEnding();
            return;
        }
        if (play_ && play_->over()) {
            const bool won = *console_->ram(0x7e04b5) != 0;
            const bool demo = demo_;
            demo_ = false;
            play_.reset();
            inLevel_ = false;
            console_->sound.stopSongs();
            if (demo && *console_->ram(0x7e0579) != 0xfc) {
                // 03:8049: the demo's moves done: a wait, the title again
                afterDemo_ = true;
                script_.clear();
                script_.add([] {}, 0x3c);
            } else if (!won) {
                menuScreen();   // (a button in the demo: $0579 fc, 03:8053)
            }
        }
        return;
    }
    // 03:803c (03:93a9): after the hall, the princess's scene (02:c821)
    if (storyScene_) {
        if (pressed_ && skipScenes_ && !(pressed_ & kStartButton)) {
            // ours: the scene at its end at once (its last frame done), then
            // its text as below
            play_->sceneToEnd();
        } else if (pressed_) {
            // 02:cf51: a button ends it, and the start (03:93b3: the menu's screen)
            storyScene_ = false;
            play_.reset();
            console_->stopFade();
            console_->sound.stopSongs();
            menuScreen();
            return;
        } else {
            play_->tick();
            console_->frameInterrupt();
        }
        if (play_->sceneOver()) {
            storyScene_ = false;
            play_.reset();
            story_->princessText();
            startStep_ = 2;
        }
        return;
    }
    // 03:a298 (in the waits of the start, most of it): any button leaves
    // it (03:8053: the menu's screen)
    if (inEnding_ && script_.done())
        inEnding_ = false;
    if (inEnding_ && pressed_)
        ending_->press();
    if (pressed_ && !inMenuScreen_ && !inEnding_ && skipScenes_ && inStory_ && !(pressed_ & kStartButton)) {
        // ours: the start (logo, title, story) played on at once to its next
        // scene (or to its end), its frames not shown; then on as usual.
        // Start still goes to the menu's screen. Not in a scene's first
        // second (still black, unpacking): it would skip a scene not seen yet
        constexpr int kSceneJustBegun = 60;
        if (sinceMark_ >= kSceneJustBegun) {
            script_.clearMark();
            constexpr int kMostFrames = 60 * 60 * 5;
            // the music taken on with them, silently (the sound unit run
            // each frame, as tick() does)
            console_->sound.setDiscard(true);
            for (int frame = 0; frame < kMostFrames && !script_.marked() && !script_.done(); ++frame) {
                if (frame > 0)
                    console_->sound.runFrame();
                script_.run();
                console_->frameInterrupt();
            }
            console_->sound.setDiscard(false);
            script_.clearMark();
            sinceMark_ = 0;
            return;
        }
        pressed_ = 0;   // the scene just begun: the button does nothing
    }
    if (pressed_ && !inMenuScreen_ && !inEnding_) {
        inStory_ = false;
        script_.clear();
        console_->stopFade();
        console_->sound.stopSongs();
        menuScreen();
        return;
    }
    if (script_.done() && !inMenuScreen_) {
        if (startStep_ == 1) {
            startStep_ = 0;
            storyScene_ = true;
            play_ = std::make_unique<Play>(*console_, *sprites_, *menus_);
            // the buttons held already (a skip's, still down) are not new
            // presses for the scene
            play_->setPad(held_);
            play_->startScene(0, 0);
            return;
        }
        if (startStep_ == 2) {
            // 03:8056: songs stopped, a wait, then the demo's level (0x15,
            // its moves' place cleared: $0a75-$0b74) played by itself
            startStep_ = 0;
            inStory_ = false;
            console_->sound.stopSongs();
            script_.add([this] {
                for (uint32_t k = 0; k < 0x100; ++k)
                    *console_->ram(0x7e0a75 + k) = 0;
                *console_->ram(0x7e0456) = 0;
                demo_ = true;
                startLevel(0x15);
            }, 0);
            script_.addFirst([] {}, 0x3c);
            return;
        }
        if (afterDemo_)
            intro_->startTitle();
        else
            intro_->start();
        afterDemo_ = false;
        inStory_ = true;
        script_.mark();   // our skip: the story is the next scene
        story_->start();
        startStep_ = 1;
    }
    script_.run();
    if (script_.marked()) {
        script_.clearMark();
        sinceMark_ = 0;
    } else {
        ++sinceMark_;
    }
    console_->frameInterrupt();
}

void Game::startLevel(int level, int room)
{
    if (!console_)
        return;
    inLevel_ = true;
    inMenuScreen_ = false;
    startStep_ = 0;
    play_ = std::make_unique<Play>(*console_, *sprites_, *menus_);
    play_->startLevel(level, room);
}

// 03:9bf0: the menu's screen: the balcony (picture 8) and its song (0x10),
// faded in; the title's menu; then faded out and the level it chose
void Game::menuScreen()
{
    script_.clear();
    inMenuScreen_ = true;
    inStory_ = false;
    startStep_ = 0;
    script_.add([this] {
        Console& c = *console_;
        // 03:9c4b: BG3's map blank (tile 0x200 in front)
        for (uint32_t k = 0; k < 0x800; k += 2)
            c.setRamWord(0x7ee000 + k, 0x2200);
        c.clearVideo();             // 00:9b4e
        c.screenOff();
        c.screenPreset(1);          // 00:9b40
        loadBoxFont(c);             // 00:9b5c
        loadPicture(c, 8);          // 00:b519
        // 02:d131: the picture's last 4 rows empty, then to video memory
        for (uint32_t k = 0; k < 0x100; k += 2)
            c.setRamWord(0x7e2700 + k, 0x0380);
        c.copyListed(0x02d1d2);
        c.copyListed(0x02d1db);
        c.copyToVram(0x7ee000, 0x7c00, 0x800);
        c.paletteRow(4, 0x0c);      // 00:f69c (00:f7ce)
        c.sound.stopSongs();        // 00:f8d6
        c.sound.loadSong(c.rom().song(0x10));     // 00:f897, 00:f8c5
        c.sound.playLoadedSong();
    }, kMenuUnpackFrames);
    script_.add([this] {
        console_->fadeIn();          // 03:a2d3
        console_->screenOn();
    }, 0x2d);
    script_.add([this] {
        *console_->ram(0x7e0579) = 0;
        menus_->titleMenu();         // 00:9148
    }, 1);
    script_.add([this] { console_->fadeOut(2); }, 0x2d);   // 03:a2f4
    script_.add([this] { startChosenLevel(); });
}

// 00:8048 (01:ed23): the level from the menu: a new game (0), the training
// (0x16) or the password's (0xfd)
void Game::startChosenLevel()
{
    console_->stopFade();
    const int level = *console_->ram(0x7e0579);
    *console_->ram(0x7e0456) = 0;   // 03:800f: the buttons play
    inLevel_ = true;
    inMenuScreen_ = false;
    play_ = std::make_unique<Play>(*console_, *sprites_, *menus_);
    if (level == 0xfd) {
        play_->startFromPassword();
        play_->startLevel(*console_->ram(0x7e0e5d));
    } else {
        play_->startLevel(level);
    }
}

void Game::startEnding(bool creditsOnly)
{
    script_.clear();
    console_->stopFade();
    inEnding_ = true;
    startStep_ = 0;
    if (creditsOnly)
        ending_->startCredits();
    else
        ending_->start();
}

void Game::setKeptMemory(const std::vector<uint8_t>& bytes)
{
    if (!menus_)
        return;
    menus_->setKeptMemory(bytes);
    menus_->powerOn();
}

void Game::startScene(int scene)
{
    // The level each scene comes before (01:f79e)
    // (-1: the end's, after the last level, then the start)
    static const int kNext[] = {0, 0x01, 0x03, 0x06, 0x0d, 0x0f, -1, -1, 0x0c, 0x01};
    if (!console_ || scene < 0 || scene > 11)
        return;
    if (scene >= 10) {
        startEnding(scene == 11);
        return;
    }
    if (scene == 0) {
        // The story's: its pages after it, then the start
        storyScene_ = true;
        play_ = std::make_unique<Play>(*console_, *sprites_, *menus_);
        play_->startScene(0, 0);
        return;
    }
    const int next = kNext[scene];
    startLevel(next > 0 ? next - 1 : 0x13);
    play_->startScene(scene, next);
}

void Game::setPad(uint16_t buttons)
{
    pressed_ = uint16_t(buttons & ~held_);
    held_ = buttons;
    // (not while a menu waits: its buttons are its own)
    if (play_ && !menus_->active())
        play_->setPad(buttons);
}

void Game::showRoom(int level, int room)
{
    if (!console_)
        return;
    inLevel_ = true;
    loadLevel(*console_, level);
    drawRoom(*console_, room);
    console_->setBrightness(0x0f);
    console_->screenOn();
}

void Game::showNeighbour(int direction)
{
    if (!console_ || !inLevel_)
        return;
    const int room = *console_->ram(0x7e024f);
    const int next = *console_->ram(levelData::kLinks + uint32_t(room) * 4 + uint32_t(direction));
    if (next < 0x18)
        drawRoom(*console_, next);
}

const platform::RgbFrame& Game::frame()
{
    frame_.width = util::SnesPpu::kWidth;
    frame_.height = util::SnesPpu::kHeight;
    if (console_)
        console_->ppu.render(frame_.pixels);
    else
        frame_.pixels.assign(size_t(frame_.width) * size_t(frame_.height), 0);
    return frame_;
}

} // namespace pop1snes
