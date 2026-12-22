// Prince of Persia for the FM Towns: the game, a frame at a time (see game.h)

#include "core/pop1towns/game.h"

#include <algorithm>
#include <cstring>
#include <iterator>

#include "core/pop1towns/level.h"
#include "core/pop1towns/picture.h"
#include "core/pop1towns/playDraw.h"
#include "core/pop1towns/translation.h"

namespace pop1towns {

namespace {
// MAIN.COM is loaded at 1000:0100: its byte n is at file offset n - 0x100
constexpr size_t kLoadedAt = 0x100;
// The logo's 8 colours (1000:0237, set by 1000:01ef)
constexpr size_t kLogoPalette = 0x237 - kLoadedAt;
// The presentation's pictures (1000:9c94): a word for each name
constexpr size_t kPictureNames = 0x9c94 - kLoadedAt;
constexpr size_t kMoyouName = 0x92c5 - kLoadedAt;
enum Picture {
    kJaffer = 0, kBallTop = 1, kBallBottom = 2, kOpen1 = 3,
    kPool1 = 6, kPool2 = 7, kTower1 = 8, kTower2 = 9, kFace1 = 10, kEyes1 = 12
};
// The waits and the dissolves, in frames
constexpr int kLogoWait = 0x50;           // 1000:097f: before the logo shows
// The logo stays while the game loads its files (1000:0187 to 1000:0549):
// measured in an emulator, 49 frames from its dissolve's end
constexpr int kLogoShown = 49;
constexpr int kDissolveSteps = 16;        // 1000:ad8a, 1000:aca9
constexpr int kDissolveFrames = 3;        // each step waits for 3 frames
// SUBPROG.COM's songs (2810:59eb): a byte each, 0x80 a CD track (its number
// in the low 6 bits, 0x40 repeated), otherwise the FM chip's song
constexpr size_t kSongTable = 0x59eb;
constexpr int kSongs = 34;
constexpr int kTitleSong = 0x12;          // 2810:49c9: the title's
constexpr int kStoryTrack = 6;            // 1000:9e05: the story's, once
// The crystal ball (1000:9d9d): its halves at rows 0 and 200, then the
// wait for 0x78 frames from the title's last step, of which 5 are gone
constexpr int kBallBottomAt = 0x3e80;
constexpr int kBallWait = 0x78 - 5;
constexpr int kEndWait = 0x78;            // 1000:9e60
// The story's pictures (1000:9e6c): at row 40, column 160, after 0x3c frames
constexpr int kPictureAt = 0x0c94;
constexpr int kPictureWait = 0x3c;
// Jaffar (1000:9e8c): 0x50 frames, then 0x63 steps of a frame bringing
// him down two rows at a time from his row 196, then 0x14 frames
constexpr int kJaffarWait = 0x50;
constexpr int kJaffarSteps = 0x63;
constexpr int kJaffarFirstRow = 0x3d40 / kRowBytes;
constexpr int kJaffarAfter = 0x14;
// His face (1000:9f8f): the eyes (16 rows of 12 bytes at 0x25a3), then the
// face (100 rows at 0x1f66), 6 frames each
constexpr int kFaceSteps[] = {kEyes1 + 3, kEyes1, kEyes1 + 1, kEyes1 + 2, kEyes1 + 1, kEyes1, kEyes1 + 3,
                              kFace1, kFace1 + 1};
constexpr int kFaceFrames = 6;
constexpr int kFaceBytes = 12;
// The princess's scene (1000:a0c1): its song, then the words over her room
// (text 0), then the presentation's last song (an FM one, 1000:058d)
constexpr int kPrincessSong = 0x13;
constexpr int kCaptionText = 0;
constexpr int kLastSong = 4;
} // namespace

bool Game::start(const std::string& folder, const std::string& fontRom, std::string& error)
{
    if (!cd_.open(folder, error))
        return false;
    if (!cd_.cdFile("SUBPROG.COM", subprogram_) || subprogram_.size() < kSongTable + kSongs) {
        error = "SUBPROG.COM of the CD cannot be read";
        return false;
    }
    music_.setImage(&cd_.image());
    std::vector<uint8_t> logo;
    if (!cd_.cdFile("RHLOGO.DAT", logo) || !cd_.diskFile("TITLE.DAT", title_) ||
        !cd_.diskFile("PALET.DAT", palette_)) {
        error = "A file of the CD is missing (RHLOGO.DAT, TITLE.DAT or PALET.DAT)";
        return false;
    }
    // The presentation's pictures, by the names in MAIN.COM's list
    const std::vector<uint8_t>& main = cd_.mainProgram();
    for (size_t k = 0; k < pictures_.size(); ++k) {
        const size_t at = kPictureNames + k * 2;
        const size_t name = at + 1 < main.size() ? size_t(main[at] | main[at + 1] << 8) - kLoadedAt : main.size();
        std::string file;
        for (size_t c = name; c < main.size() && main[c] != 0; ++c)
            file += char(main[c]);
        if (file.empty() || !cd_.diskFile(file, pictures_[k])) {
            error = "A picture of the presentation is missing (" + file + ")";
            return false;
        }
    }
    // The game: MAIN.COM's memory, the kid's and the flames' pictures, the
    // demo's keys, the variables the program's start sets (1000:8c7e)
    ram_.loadProgram(cd_.mainProgram());
    if (!loadCommonTables(cd_, ram_, error))
        return false;
    if (!cd_.diskFile("DEMOPLAY.KEY", demoKeys_)) {
        error = "DEMOPLAY.KEY of the CD cannot be read";
        return false;
    }
    // The title's menu: its picture (by the name in MAIN.COM, 1000:92c5),
    // SUBPROG.COM's copy it may change
    std::string moyou;
    for (size_t c = kMoyouName; c < main.size() && main[c] != 0; ++c)
        moyou += char(main[c]);
    if (!cd_.diskFile(moyou, moyou_)) {
        error = "The title menu's picture is missing (" + moyou + ")";
        return false;
    }
    menuProgram_ = subprogram_;
    menuProgram_.resize(0x10000);
    menus_.onSong = [this](int number) { playSong(number); };
    menus_.onFade = [this](int speed) { fm_.fade(speed); };
    menus_.onLog = [this](const std::string& line) { log_.push_back(line); };
    menus_.prepareDisk();
    translateMenus(translation_, window_);
    menus_.prepareMenus(ownMenuTexts(translation_, fromLauncher_));
    menus_.onOptions = [this] {
        setOptions(menus_.options);
        optionsChanged_ = true;
    };
    menus_.onLeave = [this] { leaving_ = true; };
    translateSigns(translation_, ram_);
    play_.boot(palette_);
    // The CD's sound driver, started as 1000:02f9 does
    if (!fm_.load(cd_, error))
        return false;
    play_.onSong = [this](int track, bool cdTrack, bool repeat) { song(track, cdTrack, repeat); };
    // 1000:87c9: the FM chip's song stopped at once, and the CD's
    play_.onCdStop = [this] {
        fm_.fade(0);
        music_.stop();
    };
    // 1000:8706: the FM chip's song or the CD's still playing
    play_.cdPlaying = [this] { return fm_.playing() || music_.playing(); };
    play_.onSound = [this](int effect) { fm_.effect(effect); };
    princessScene_.onSound = [this](int effect) {
        if (ram_.w(0xcce4) == 0)
            fm_.effect(effect);
    };
    play_.anyKey = [this] { return keyPressed_; };
    // The end
    if (!ending_.load(cd_, subprogram_, error))
        return false;
    ending_.translateHeadings(endingHeadings(translation_));
    ending_.onCdTrack = [this](int track, bool repeat) { song(track, true, repeat); };
    ending_.onSong = [this](int number) { playSong(number); };
    ending_.onStop = [this] {
        fm_.fade(0);
        music_.stop();
    };
    texts_ = subprogram_;
    translatePages(translation_, texts_);
    if (!titleScene_.load(cd_, subprogram_, error) || !storyScene_.load(texts_, font_, error) ||
        !princessScene_.load(cd_, error) || !captionScene_.load(texts_, font_, error))
        return false;
    // The story's letters: ours, or for development the machine's ROM
    if (!fontRom.empty()) {
        if (font_.loadRom(fontRom))
            log_.push_back("Letters from the font ROM " + fontRom);
        else
            log_.push_back("The font ROM " + fontRom + " cannot be read: our own letters");
    }

    // The logo drawn on the page not shown (1000:01ef), the screen black
    screen_ = Screen();
    screen_.setPalette(cd_.mainProgram(), kLogoPalette);
    if (!drawPicture(logo, screen_.pages[1], 0)) {
        error = "RHLOGO.DAT cannot be drawn";
        return false;
    }
    enter(Step::LogoWait);
    log_.push_back("Riverhill Soft's logo");
    return true;
}

void Game::playSong(int song)
{
    if (song < 0 || song >= kSongs)
        return;
    const uint8_t entry = subprogram_[kSongTable + size_t(song)];
    this->song(entry & 0x3F, (entry & 0x80) != 0, (entry & 0x40) != 0);
}

void Game::song(int number, bool cdTrack, bool repeat)
{
    // 1000:8722: the FM chip's song stopped (87b1); then a CD track (bit 6
    // to repeat it), or a song of the FM chip with the CD stopped
    fm_.fade(0);
    if (cdTrack) {
        music_.play(number, repeat);
        log_.push_back("CD track " + std::to_string(number));
    } else {
        music_.stop();
        fm_.play(number);
        log_.push_back("The FM chip's song " + std::to_string(number));
    }
}

void Game::setOptions(const Menus::Options& options)
{
    menus_.options = options;
    cdVolume_ = float(options.musicVolume) / 100.0f;
    fm_.setVolumes(float(options.musicVolume) / 100.0f, float(options.effectsVolume) / 100.0f);
}

void Game::fillSound(int16_t* stereo, int frames)
{
    music_.fill(stereo, frames);
    // Not the original's: the CD's music at its volume
    if (const float volume = cdVolume_; volume < 1.0f)
        for (int k = 0; k < frames * 2; ++k)
            stereo[k] = int16_t(float(stereo[k]) * volume);
    fm_.mix(stereo, frames, util::kCdAudioRate);
}

void Game::enter(Step step)
{
    step_ = step;
    frames_ = 0;
}

void Game::startStory(int page)
{
    storyPage_ = page;
    static const std::vector<uint8_t> none;
    if (page == 1)
        storyScene_.start(screen_, page, picture(kPool1), picture(kPool2));
    else if (page == 3)
        storyScene_.start(screen_, page, picture(kTower1), picture(kTower2));
    else
        storyScene_.start(screen_, page, none, none);
    enter(Step::Story);
    log_.push_back("Story, page " + std::to_string(page + 1));
}

void Game::jaffarDown()
{
    // Rows 1-397 of page 0 two rows down; then rows 0-3 from page 1's
    // rows at Jaffar's row (2 of them those of the step before)
    for (size_t p = 0; p < 3; ++p) {
        uint8_t* plane = screen_.pages[0].planes[p].data();
        std::memmove(plane + 3 * kRowBytes, plane + kRowBytes, size_t(397) * kRowBytes);
        std::memcpy(plane, screen_.pages[1].planes[p].data() + jaffarRow_ * kRowBytes, size_t(4) * kRowBytes);
    }
    jaffarRow_ -= 2;
}

void Game::drawFace(int step)
{
    const bool eyes = step < 7;
    const int at = eyes ? 0x25a3 : 0x1f66;
    const int rows = eyes ? 0x10 : 0x64;
    drawPicture(picture(kFaceSteps[step]), screen_.pages[1], at);
    for (int p = 0; p < 3; ++p)
        for (int row = 0; row < rows; ++row)
            std::memcpy(screen_.pages[0].planes[size_t(p)].data() + at + row * kRowBytes,
                        screen_.pages[1].planes[size_t(p)].data() + at + row * kRowBytes, kFaceBytes);
}

void Game::tick()
{
    switch (step_) {
    case Step::LogoWait:
        if (++frames_ >= kLogoWait)
            enter(Step::LogoIn);
        break;
    case Step::LogoShown:
        if (++frames_ < kLogoShown)
            break;
        // 1000:9c34: the title's city drawn on the page not shown, and the
        // logo dissolved to black (1000:053e)
        screen_.pages[1].clear();
        drawPicture(title_, screen_.pages[1], 0);
        enter(Step::TitleOut);
        break;
    case Step::LogoIn:
    case Step::TitleOut:
    case Step::BallOut:
    case Step::BallIn:
    case Step::PictureIn:
    case Step::EndIn:
        // A step of the dissolve at the start of its frames
        if (frames_ % kDissolveFrames == 0) {
            if (step_ == Step::TitleOut || step_ == Step::BallOut)
                screen_.dissolveOut(frames_ / kDissolveFrames);
            else
                screen_.dissolveIn(frames_ / kDissolveFrames);
        }
        if (++frames_ < kDissolveSteps * kDissolveFrames)
            break;
        if (step_ == Step::LogoIn) {
            enter(Step::LogoShown);
        } else if (step_ == Step::TitleOut) {
            // The game's own colours (PALET.DAT: colours 1 to 7)
            screen_.palette.fill(0);
            screen_.setPalette(palette_, 0, 1, 7);
            // The title's scene (SUBPROG function 0xE, 2810:49bb) and its
            // song
            playSong(kTitleSong);
            titleScene_.start(screen_);
            enter(Step::Title);
            log_.push_back("Title");
        } else if (step_ == Step::BallOut) {
            enter(Step::BallIn);
        } else if (step_ == Step::BallIn) {
            log_.push_back("Crystal ball");
            startStory(0);
        } else if (step_ == Step::PictureIn) {
            // After the first picture, the story's own track (1000:9dfb)
            if (storyPage_ == 0) {
                music_.stop();
                music_.play(kStoryTrack, false);
                log_.push_back("CD track " + std::to_string(kStoryTrack));
            }
            startStory(storyPage_ + 1);
        } else {
            // 1000:9e8c: page 0 shown, Jaffar drawn on page 1
            screen_.shown = 0;
            drawPicture(picture(kJaffer), screen_.pages[1], 0);
            enter(Step::JaffarWait);
            log_.push_back("Jaffar");
        }
        break;
    case Step::Title: {
        const bool wasShown = titleScene_.nameShown();
        if (titleScene_.tick(screen_)) {
            if (!wasShown && titleScene_.nameShown())
                log_.push_back("Name of the game");
            break;
        }
        // 1000:9d9d: the crystal ball drawn on page 1
        drawPicture(picture(kBallTop), screen_.pages[1], 0);
        drawPicture(picture(kBallBottom), screen_.pages[1], kBallBottomAt);
        enter(Step::BallWait);
        break;
    }
    case Step::BallWait:
        if (++frames_ >= kBallWait)
            enter(Step::BallOut);
        break;
    case Step::Story:
        if (storyScene_.tick(screen_))
            break;
        if (storyPage_ < 3) {
            // 1000:9e6c: the page's picture in the ball, on page 1
            drawPicture(picture(kOpen1 + storyPage_), screen_.pages[1], kPictureAt);
            enter(Step::PictureWait);
        } else {
            // 1000:9e3d: the empty ball again
            drawPicture(picture(kBallTop), screen_.pages[1], 0);
            drawPicture(picture(kBallBottom), screen_.pages[1], kBallBottomAt);
            enter(Step::EndWait);
        }
        break;
    case Step::PictureWait:
        if (++frames_ >= kPictureWait)
            enter(Step::PictureIn);
        break;
    case Step::EndWait:
        if (++frames_ >= kEndWait)
            enter(Step::EndIn);
        break;
    case Step::JaffarWait:
        if (++frames_ >= kJaffarWait) {
            jaffarRow_ = kJaffarFirstRow;
            enter(Step::JaffarDown);
        }
        break;
    case Step::JaffarDown:
        jaffarDown();
        if (++frames_ >= kJaffarSteps)
            enter(Step::JaffarAfter);
        break;
    case Step::JaffarAfter:
        if (++frames_ >= kJaffarAfter) {
            faceStep_ = 0;
            enter(Step::Face);
        }
        break;
    case Step::Face:
        if (frames_ % kFaceFrames == 0)
            drawFace(faceStep_++);
        if (++frames_ < int(std::size(kFaceSteps)) * kFaceFrames)
            break;
        // 1000:a0c1: the princess's scene (the game's state cleared: its
        // second random numbers from 0x65)
        princessScene_.start(screen_, 0, 0, 0x65, kidTables(), true);
        playSong(kPrincessSong);
        enter(Step::Princess);
        log_.push_back("The princess's room");
        break;
    case Step::Princess:
        if (princessScene_.tick(screen_))
            break;
        // 2810:3fd0: the words over the room, starting at once
        captionScene_.start(kCaptionText);
        captionScene_.tick(screen_);
        enter(Step::Caption);
        log_.push_back("Words over the room");
        break;
    case Step::Caption:
        if (captionScene_.tick(screen_))
            break;
        // 1000:058d, 1000:ac73: the last song, page 1 cleared and page 0
        // dissolved to black
        playSong(kLastSong);
        screen_.pages[1].clear();
        enter(Step::RoomOut);
        [[fallthrough]];
    case Step::RoomOut:
        if (frames_ % kDissolveFrames == 0)
            screen_.dissolveOut(frames_ / kDissolveFrames);
        if (++frames_ < kDissolveSteps * kDissolveFrames)
            break;
        screen_.shown = 0;
        // 1000:0595: the demo
        startPlay(true);
        break;
    case Step::Menu:
        // The menu's code until it waits for the next frame
        play_.input(pad_, keys_);
        menuTask_.resume();
        if (!menuTask_.running())
            afterMenu();
        break;
    case Step::GameMenu:
        play_.input(pad_, keys_);
        menuTask_.resume();
        if (!menuTask_.running())
            afterGameMenu();
        break;
    case Step::Playing: {
        const Play::Step end = playTick();
        if (end == Play::Step::Going)
            break;
        endOfPass(end);
        break;
    }
    case Step::BestTime:
    case Step::NextReplay:
        play_.input(pad_, keys_);
        menuTask_.resume();
        if (menuTask_.running())
            break;
        if (step_ == Step::BestTime) {
            goToNextLevel();
        } else if (replayGoesOn_) {
            levelEnded();
        } else {
            // 1000:07be: no replay of the next level: the game over
            playSong(8);
            screen_.pages[1].clear();
            enter(Step::GameOut);
        }
        break;
    case Step::LevelScene:
        // 1000:a431: a key leaves the scenes between levels
        if (princessScene_.skippable() && keyPressed_) {
            log_.push_back("The scene left by a key");
            ram_.setW(0xf279, princessScene_.random());
            afterScene();
            break;
        }
        if (princessScene_.tick(screen_))
            break;
        ram_.setW(0xf279, princessScene_.random());
        afterScene();
        break;
    case Step::Ending:
        menuTask_.resume();
        if (!menuTask_.running())
            afterEndingPart();
        break;
    case Step::TimeOver:
    case Step::StartOut:
    case Step::LevelOut:
    case Step::GameOut:
        // 1000:ac73: page 0 dissolved to black
        if (frames_ % kDissolveFrames == 0)
            screen_.dissolveOut(frames_ / kDissolveFrames);
        if (++frames_ < kDissolveSteps * kDissolveFrames)
            break;
        if (step_ == Step::StartOut) {
            startPlay(false);
        } else if (step_ == Step::LevelOut) {
            // 1000:9b51: SUBPROG.COM's best time
            menuTask_.start([this] { menus_.bestTime(); });
            enter(Step::BestTime);
        } else if (step_ == Step::TimeOver) {
            // 1000:07b6: its scene (not in a replay), then the title's menu
            if (ram_.sw(0xcd24) <= 0)
                startScene(0x10);
            else
                startPlay(false);
        } else {
            // 1000:0199: the game again from its start: the title's menu
            startPlay(false);
        }
        break;
    case Step::Held:
        break;
    }
    // A key in the presentation (from the title on) starts the game
    // (1000:05a8): the music stopped, the screen dissolved to black
    if (keyPressed_ && step_ >= Step::Title && step_ <= Step::RoomOut) {
        log_.push_back("A key: the game");
        playSong(kLastSong);
        screen_.pages[1].clear();
        enter(Step::StartOut);
    }
    // (in the demo the key waits for the pass that reads it)
    if (step_ != Step::Playing)
        keyPressed_ = false;
}

void Game::presentationAgain()
{
    // 1000:053e: from the title
    ram_.setW(0xcd1c, 0);
    screenOff_ = false;
    screen_.pages[1].clear();
    drawPicture(title_, screen_.pages[1], 0);
    screen_.shown = 0;
    enter(Step::TitleOut);
}

void Game::endOfPass(Play::Step end)
{
    if (demo_) {
        // 1000:05a1: the demo over: by a key, the game (1000:05a8); at its
        // end, the presentation again
        if (ram_.w(0xcd1c) != 1) {
            log_.push_back("Demo left by a key: the game");
            playSong(kLastSong);
            screen_.pages[1].clear();
            enter(Step::StartOut);
        } else {
            log_.push_back("End of the demo: the presentation again");
            presentationAgain();
        }
        return;
    }
    // 1000:07be: in the end, its clip over (its keys used up, or the kid
    // out of the level)
    if (ram_.w(0xcd1e) != 0 && end != Play::Step::Restart && end != Play::Step::Menu) {
        clipEnded();
        return;
    }
    switch (end) {
    case Play::Step::Menu:
        openGameMenu();
        return;
    case Play::Step::Restart: {
        // 1000:07ce: the level again, with the time left
        log_.push_back("Level " + std::to_string(ram_.b(ram::kLevel)) + " again");
        for (Page& page : screen_.pages)
            page.clear();
        screenOff_ = false;
        if (play_.restartLevel()) {
            std::string error;
            if (!loadLevel(cd_, ram_, ram_.b(ram::kLevel), error))
                log_.push_back("The level cannot be read again: " + error);
        }
        play_.restartGoesOn();
        firstPass();
        break;
    }
    case Play::Step::LevelDone:
        // 1000:07e0: in a replay, the next level's keys (SUBPROG.COM's
        // function 5 reads them, but levels 13 and 14's)
        if (ram_.sw(0xcd24) > 0) {
            const uint8_t level = ram_.b(ram::kLevel);
            if (level != 0xc && level != 0xd) {
                menuTask_.start([this] { replayGoesOn_ = menus_.nextReplay(); });
                enter(Step::NextReplay);
                break;
            }
            play_.replayGoesOn();
        }
        levelEnded();
        break;
    case Play::Step::TimeOut:
        // 1000:07ac: no time left: to black, its scene (1000:a21c, level 16)
        log_.push_back("No time left");
        playSong(8);
        screen_.pages[1].clear();
        ram_.setB(ram::kLevel, 0x10);
        enter(Step::TimeOver);
        break;
    default:
        // 1000:07be: the game over: its song, to black
        log_.push_back("Game over");
        playSong(8);
        screen_.pages[1].clear();
        enter(Step::GameOut);
        break;
    }
}

void Game::levelEnded()
{
    // 1000:07fe, 1000:0c0c, then 1000:9b51: to black
    play_.levelEnded();
    screen_.pages[1].clear();
    enter(Step::LevelOut);
}

std::array<const SpriteTable*, 4> Game::kidTables() const
{
    std::array<const SpriteTable*, 4> tables{};
    for (size_t n = 0; n < tables.size(); ++n)
        tables[n] = ram_.table(ram_.w(ram::kKidTables) + int(n));
    return tables;
}

void Game::goToNextLevel()
{
    // 1000:0c29: the next level; its scene (not in a replay)
    const int level = play_.nextLevel();
    if (ram_.sw(0xcd24) <= 0 && PrincessScene::hasScene(level)) {
        startScene(level);
        return;
    }
    afterScene();
}

void Game::startScene(int level)
{
    // 1000:a226: the game's colours; the scene with its song
    ram_.setB(0xf21f, 0);
    ram_.setB(0xf222, 0);
    showPalette((ram_.w(0xcce0) & 0x7fff) != 0 ? 0xcd60 : 0xcd30);
    // (1000:8866: the characters' sounds not heard after a level's exit
    // nor in the end)
    const bool sounds = ram_.w(0xcd1e) == 0 && ram_.b(0xf26e) == 0 && level != 0xf;
    princessScene_.start(screen_, level, ram_.w(0xcd9c), ram_.w(0xf279), kidTables(), sounds);
    playSong(PrincessScene::songOf(level));
    log_.push_back("The princess's scene before level " + std::to_string(level));
    enter(Step::LevelScene);
}

void Game::afterScene()
{
    const int level = ram_.b(ram::kLevel);
    if (level == 0xf) {
        // 1000:0819: after the last scene, the end (its screen dissolved)
        startEnding();
        return;
    }
    for (Page& page : screen_.pages)
        page.clear();
    if (level == 0x10) {
        // 1000:07bb: after the time's scene, the title's menu
        startPlay(false);
        return;
    }
    play_.nextLevelGoesOn();
    std::string error;
    if (!loadLevel(cd_, ram_, level, error)) {
        log_.push_back("Level " + std::to_string(level) + " cannot be read: " + error);
        presentationAgain();
        return;
    }
    log_.push_back("Level " + std::to_string(level));
    showPalette(0xcd30);
    play_.startLevel();
    firstPass();
}

void Game::startEnding()
{
    // 1000:082b: 0xcd1e set (the characters' sounds not heard); its
    // pictures
    log_.push_back("The end");
    ram_.setW(0xcd1e, 0xffff);
    endingPart_ = 0;
    menuTask_.start([this] { ending_.pictures(); });
    enter(Step::Ending);
}

void Game::startClip(int clip)
{
    // 1000:08c8: 0xcd1c and 0xcd1e the clip's number; 1000:0608: the game's
    // colours, its variables (its level and lives, the pages as they are),
    // its keys (SUBPROG.COM's function 7, 4), the level
    ram_.setW(0xcd1c, uint16_t(clip));
    ram_.setW(0xcd1e, uint16_t(clip));
    demo_ = false;
    screenOff_ = false;
    showPalette(0xcd30);
    play_.newGame();
    ending_.clipKeys(clip, ram_.keys);
    play_.startGame();
    levelFiles(0);
}

void Game::clipEnded()
{
    // 1000:0958: its names (SUBPROG.COM's function 7, 3) on the page shown
    const int clip = ram_.w(0xcd1e);
    screen_.shown = ram_.b(ram::kShownPage) & 1;
    endingPart_ = clip;
    menuTask_.start([this, clip] { ending_.credits(clip); });
    enter(Step::Ending);
}

void Game::afterEndingPart()
{
    // Page 0 shown, page 1 drawn (1000:0865, 1000:096a)
    ram_.setB(ram::kShownPage, 0);
    ram_.setB(ram::kWritePage, 1);
    screen_.shown = 0;
    if (endingPart_ < 9) {
        startClip(endingPart_ + 1);
        return;
    }
    if (endingPart_ == 9) {
        // 1000:08da: the palace
        log_.push_back("The end: the palace");
        endingPart_ = 10;
        menuTask_.start([this] { ending_.finale(); });
        enter(Step::Ending);
        return;
    }
    // 1000:0190: the game from its start: the presentation again
    log_.push_back("The end over: the presentation again");
    ram_.setW(0xcd1e, 0);
    presentationAgain();
}

void Game::startAtLevel(int level, int room)
{
    startPlay(false, std::clamp(level, 1, 14), std::clamp(room, 0, 24));
}

void Game::startAtScene(int level, int minutes)
{
    // A game at that level (its lives and time kept for after the scene)
    demo_ = false;
    ram_.setW(0xcd1c, 0);
    play_.newGame();
    ram_.keys.resize(0x6000);
    ram_.setW(0xcd24, 0);
    ram_.setB(ram::kLevel, uint8_t(level));
    ram_.setW(0xcd9c, uint16_t(minutes));
    play_.startGame();
    ram_.setB(0xcd28, uint8_t(level));
    ram_.setB(0xcd29, ram_.b(uint16_t(ram::kKid + 0x24)));
    ram_.setW(0xcd2a, ram_.w(0xcd9c));
    ram_.setW(0xcd2c, ram_.w(0xcd9e));
    for (Page& page : screen_.pages)
        page.clear();
    screen_.shown = 0;
    startScene(std::clamp(level, 2, 16));
}

void Game::startPlay(bool demo, int level, int room)
{
    // 1000:0608: the palette, both pages cleared, the game's variables;
    // the demo (0xcd1c 1) with its recorded keys, or the title's menu
    demo_ = demo;
    ram_.setW(0xcd1c, demo ? 1 : 0);
    play_.newGame();
    for (Page& page : screen_.pages)
        page.clear();
    screenOff_ = false;
    showPalette(0xcd30);
    if (demo) {
        // 1000:05b7: DEMOPLAY.KEY read again (a game records over it)
        ram_.keys = demoKeys_;
        ram_.keys.resize(0x6000);
        play_.startGame();
        levelFiles(room);
        return;
    }
    ram_.keys.resize(0x6000);
    if (level > 0) {
        // (development: no menu, that level)
        ram_.setW(0xcd24, 0);
        ram_.setB(ram::kLevel, uint8_t(level));
        play_.startGame();
        levelFiles(room);
        return;
    }
    // 1000:067e: the menu's pad (B not up), MOYOU.DAT on the page shown
    // (1000:929e), the menu (SUBPROG.COM's function 1)
    ram_.setW(0xcd26, 0xffff);
    ram_.setB(0xf2cb, 0);
    screen_.shown = ram_.b(ram::kShownPage) & 1;
    drawPicture(moyou_, screen_.pages[size_t(screen_.shown)], 0);
    typed_.clear();
    menuTask_.start([this] { menus_.title(); });
    enter(Step::Menu);
    log_.push_back("The title's menu");
}

void Game::afterMenu()
{
    // 1000:068a: back to the demo (0xcd1e: the presentation again), or the
    // game at the level the menu left
    ram_.setW(0xcd26, 0);
    screen_.shown = ram_.b(ram::kShownPage) & 1;
    if (ram_.b(0xf2cb) != 0) {
        log_.push_back("Back to the demo");
        presentationAgain();
        return;
    }
    play_.startGame();
    levelFiles(0);
}

void Game::typed(uint8_t code)
{
    if (step_ == Step::Menu || step_ == Step::GameMenu)
        typed_.push_back(code);
    // In the game, the key that asks for its menu (the FM Towns keyboard's
    // 0x5c, 1000:9b94; ours Esc)
    else if (step_ == Step::Playing && !demo_ && code == menu::kKeyEscape)
        ram_.setB(0xf227, 1);
}

bool Game::escapeLeaves() const
{
    if (step_ == Step::Menu)
        return menus_.atTop();
    return step_ != Step::GameMenu && (step_ != Step::Playing || demo_ || ram_.w(0xcd1e) != 0);
}

void Game::openGameMenu()
{
    // 1000:9af9: on the page shown, the pad's B not up
    ram_.setB(ram::kWritePage, ram_.b(ram::kShownPage));
    ram_.setW(0xcd26, 0xffff);
    typed_.clear();
    menuTask_.start([this] { menus_.game(); });
    enter(Step::GameMenu);
}

void Game::afterGameMenu()
{
    // Then the pass goes on (1000:07a5): the game quit or its time over, or
    // the next pass
    const Play::Step end = play_.afterMenu();
    enter(Step::Playing);
    if (end != Play::Step::Going) {
        endOfPass(end);
        return;
    }
    const Play::Step next = play_.beforeDraw();
    if (next != Play::Step::Going) {
        endOfPass(next);
        return;
    }
    drawPass();
}

void Game::levelFiles(int room)
{
    ram_.frontMask.assign(kPageMemory, 0xff);
    std::string error;
    if (!loadLevel(cd_, ram_, ram_.b(ram::kLevel), error)) {
        log_.push_back("The level cannot start: " + error);
        presentationAgain();
        return;
    }
    // (development: the kid's room changed in the level's map)
    if (room > 0)
        ram_.map[levelMap::kStart] = uint8_t(room);
    showPalette(0xcd30);
    play_.startLevel();
    if (ram_.w(0xcd1e) != 0)
        log_.push_back("The end's clip " + std::to_string(ram_.w(0xcd1e)) + ": level " +
                       std::to_string(ram_.b(ram::kLevel)));
    else
        log_.push_back(demo_ ? "Demo" : "Level " + std::to_string(ram_.b(ram::kLevel)) +
                                            (ram_.sw(0xcd24) > 0 ? " (its best time replayed)" : ""));
    firstPass();
}

void Game::firstPass()
{
    // 1000:074c: the first pass up to its drawing
    showPage();
    enter(Step::Playing);
    const Play::Step end = play_.beforeDraw();
    if (end != Play::Step::Going) {
        endOfPass(end);
        return;
    }
    drawPass();
}

void Game::showPalette(uint16_t at)
{
    if (at != 0)
        screen_.setPalette(std::vector<uint8_t>(ram_.seg.begin() + at, ram_.seg.begin() + at + 16), 0);
}

void Game::showPage()
{
    screen_.shown = ram_.b(ram::kShownPage) & 1;
    showPalette(play_.takePalette());
}

void Game::drawPass()
{
    // 1000:078e: the flash's palette; 1000:5632 the drawing
    showPalette(play_.flashPalette());
    PlayDraw draw(ram_, screen_);
    drewTwice_ = play_.drawsTwice();
    if (drewTwice_) {
        screenOff_ = true;
        draw.frame();
        drawn_[ram_.b(ram::kWritePage) & 1].number = 0;
        play_.flip();
        showPage();
        play_.betweenDraws();
        showPalette(play_.backPalette());
    }
    // (what it draws kept for the smooth motion)
    DrawnFrame& kept = drawn_[ram_.b(ram::kWritePage) & 1];
    draw.frame(&kept);
    kept.number = ++drawnCount_;
    kept.newRoom = drewTwice_;
    play_.startWait();
}

Play::Step Game::playTick()
{
    // A vertical blank (1000:8d63): the count, the pad and the keys; the
    // pass's wait over, the page drawn shown
    play_.blank();
    play_.input(pad_, keys_);
    if (!play_.waitOver())
        return Play::Step::Going;
    showPage();
    screenOff_ = false;
    if (drewTwice_)
        play_.afterDraws();
    // 1000:0794: the rest of the pass, then the next one up to its drawing
    Play::Step end = play_.afterDraw();
    keyPressed_ = false;
    showPalette(play_.backPalette());
    if (end != Play::Step::Going)
        return end;
    end = play_.beforeDraw();
    if (end != Play::Step::Going)
        return end;
    drawPass();
    return Play::Step::Going;
}

const platform::RgbFrame& Game::frame()
{
    screen_.toFrame(frame_);
    if (screenOff_)
        std::fill(frame_.pixels.begin(), frame_.pixels.end(), 0);
    return frame_;
}

const platform::RgbFrame& Game::frameBetween(double fraction)
{
    // The page shown and the next one drawn, one after the other in the
    // same room
    const int shown = screen_.shown & 1;
    if (step_ == Step::Princess || step_ == Step::LevelScene) {
        // The princess's scenes: their characters between their steps
        const double progress = princessScene_.progress(fraction);
        if (screenOff_ || progress <= 0 || progress >= 1)
            return frame();
        princessScene_.between(screen_, progress, betweenPage_);
        std::swap(screen_.pages[size_t(shown)], betweenPage_);
        screen_.toFrame(frame_);
        std::swap(screen_.pages[size_t(shown)], betweenPage_);
        return frame_;
    }
    const DrawnFrame& from = drawn_[size_t(shown)];
    const DrawnFrame& to = drawn_[size_t(shown ^ 1)];
    const double progress = play_.waitProgress(fraction);
    if (step_ != Step::Playing || screenOff_ || from.number == 0 || to.number != from.number + 1 || to.newRoom ||
        to.room != from.room || (ram_.b(ram::kShownPage) & 1) != shown || progress <= 0 || progress >= 1)
        return frame();
    // Drawn with the game's memory and mask, put back after
    const std::array<uint8_t, 0x10000> seg = ram_.seg;
    const std::vector<uint8_t> mask = ram_.frontMask;
    PlayDraw draw(ram_, screen_);
    draw.between(from, to, progress, betweenPage_);
    ram_.seg = seg;
    ram_.frontMask = mask;
    std::swap(screen_.pages[size_t(shown)], betweenPage_);
    screen_.toFrame(frame_);
    std::swap(screen_.pages[size_t(shown)], betweenPage_);
    return frame_;
}

int Game::betweenSame()
{
    const int shown = screen_.shown & 1;
    if (step_ == Step::Princess || step_ == Step::LevelScene) {
        if (princessScene_.progress(0) < 0)
            return -1;
        princessScene_.between(screen_, 0, betweenPage_);
    } else {
        const DrawnFrame& from = drawn_[size_t(shown)];
        const DrawnFrame& to = drawn_[size_t(shown ^ 1)];
        if (step_ != Step::Playing || screenOff_ || from.number == 0 || to.number != from.number + 1 ||
            to.newRoom || to.room != from.room)
            return -1;
        const std::array<uint8_t, 0x10000> seg = ram_.seg;
        const std::vector<uint8_t> mask = ram_.frontMask;
        PlayDraw draw(ram_, screen_);
        draw.between(from, to, 0, betweenPage_);
        ram_.seg = seg;
        ram_.frontMask = mask;
    }
    for (size_t p = 0; p < 3; ++p)
        for (size_t k = 0; k < size_t(kPageBytes); ++k)
            if (betweenPage_.planes[p][k] != screen_.pages[size_t(shown)].planes[p][k])
                return 0;
    return 1;
}

std::vector<std::string> Game::takeLog()
{
    std::vector<std::string> lines;
    lines.swap(log_);
    return lines;
}

} // namespace pop1towns
