#include "core/pop1dos/game.h"

namespace pop1dos {

bool Game::start(const std::string& gameFolder, bool cheats, int startLevel, std::string& error)
{
    gameFolder_ = gameFolder;
    cheats_ = cheats;
    play_.setCheats(cheats);
    std::string folder = gameFolder;
    if (!folder.empty() && folder.back() != '/' && folder.back() != '\\')
        folder += '/';
    if (!exe_.open(folder + "PRINCE.EXE")) {
        error = exe_.error();
        return false;
    }
    if (!sound_.load(gameFolder, exe_, error))
        return false;
    play_.setSound(&sound_);
    title_.setSound(&sound_);
    title_.setExe(&exe_);
    if (startLevel == 0)
        return startTitle(error);
    if (startLevel < 0) {
        // The demo (level 0)
        if (!this->startLevel(0, true, error))
            return false;
        mode_ = Mode::Demo;
        return true;
    }
    return this->startLevel(startLevel, true, error);
}

bool Game::startTitle(std::string& error)
{
    // start_game (1000:0417): the game starts again from the title
    sound_.stop_sounds();
    mode_ = Mode::Title;
    if (!titleLoaded_) {
        if (!title_.load(gameFolder_, error))
            return false;
        titleLoaded_ = true;
    } else {
        title_.restart();
    }
    return true;
}

bool Game::startLevel(int number, bool newGame, std::string& error)
{
    if (view_.number() != number && !view_.load(gameFolder_, number, error))
        return false;
    mode_ = Mode::Play;
    if (number == 0)
        sound_.stop_sounds();
    play_.start(view_.exe(), view_.level(), view_.graphics(), number, newGame);
    ticksInFrame_ = 0;
    return true;
}

bool Game::startScene(uint16_t scene, bool princessInCutscenes, AfterScene after, std::string& error)
{
    if (!loadCutsceneGraphics(gameFolder_, princessInCutscenes, sceneGraphics_, error))
        return false;
    play_.startCutscene(exe_, sceneGraphics_, scene);
    afterScene_ = after;
    sceneKey_ = false;
    mode_ = Mode::Scene;
    return true;
}

bool Game::nextLevel(int number, std::string& error)
{
    // play_level (1000:4ccc): a new level may have its scene first, with the
    // princess's other images after level 2
    const uint16_t scene = Play::cutsceneBeforeLevel(exe_, number);
    if (scene != 0 && number != play_.levelNumber()) {
        sceneLevel_ = number;
        return startScene(scene, number > 2, AfterScene::Level, error);
    }
    return startLevel(number, false, error);
}

const platform::IndexedFrame& Game::frame() const
{
    const bool title = mode_ == Mode::Title || mode_ == Mode::Victory;
    const platform::IndexedFrame* shown = title ? &title_.screen() : &play_.frame();
    // The smooth motion (ours): in play and in the scenes, between their
    // last two frames
    if (settings_.fps > 0 && !menu_.isOpen()) {
        double t = -1;
        if ((mode_ == Mode::Play || mode_ == Mode::Demo) && frameDrawnNew_)
            t = (ticksInFrame_ + tickFraction_) / play_.ticksPerFrame();
        else if (mode_ == Mode::Scene || mode_ == Mode::TitleScene)
            t = play_.sceneProgress(tickFraction_);
        if (t >= 0 && t < 1) {
            play_.drawBetweenFrames(t, smoothFrame_);
            shown = &smoothFrame_;
        }
    }
    // EGA and CGA: the colours of the card the frame was drawn for
    const GraphicsMode drawn = title ? graphicsMode() : play_.frameMode();
    if (drawn != GraphicsMode::Vga) {
        shownFrame_ = *shown;
        applyModePalette(exe_, drawn, shownFrame_);
        shown = &shownFrame_;
    }
    if (!menu_.isOpen())
        return *shown;
    menu_.draw(exe_, *shown, menuFrame_);
    return menuFrame_;
}

void Game::applyGraphicsMode()
{
    const GraphicsMode before = graphicsMode();
    if (settings_.graphics == before)
        return;
    if (!gameFolder_.empty() && !hasSceneryFiles(gameFolder_, settings_.graphics)) {
        settings_.graphics = before;
        return;
    }
    setGraphicsMode(settings_.graphics);
    std::string error;
    if (!view_.reloadGraphics(gameFolder_, error)) {
        setGraphicsMode(before);
        settings_.graphics = before;
        view_.reloadGraphics(gameFolder_, error);
    }
}

void Game::setSettings(const Settings& settings)
{
    settings_ = settings;
    applyGraphicsMode();
    sound_.setDevice(settings.sound);
    sound_.setVolumes(settings.musicVolume, settings.effectsVolume);
}

bool Game::takeSettingsChanged()
{
    const bool changed = settingsChanged_;
    settingsChanged_ = false;
    return changed;
}

void Game::openMenu()
{
    menu_.open(settings_);
    sound_.pause(true);
}

void Game::closeMenu()
{
    sound_.pause(false);
}

void Game::menuAction(GameMenu::Action action)
{
    switch (action) {
    case GameMenu::Action::None:
        break;
    case GameMenu::Action::Close:
        closeMenu();
        break;
    case GameMenu::Action::Quit:
        quit_ = true;
        backToLauncher_ = fromLauncher_;
        break;
    case GameMenu::Action::Changed:
        setSettings(menu_.settings());
        // A graphics mode without its files stays as it was
        if (settings_.graphics != menu_.settings().graphics)
            menu_.keepGraphics(settings_.graphics);
        settingsChanged_ = true;
        break;
    }
}

bool Game::tick(const HeldControls& held, std::string& error)
{
    // The menu stops everything: the game, its time and its sound
    if (menu_.isOpen()) {
        menuAction(menu_.tick(held));
        return true;
    }
    sound_.tick();
    switch (mode_) {
    case Mode::Title:
        // After the title sequence the demo: level 0 played by itself
        // (show_title ends with start_level(0), 1000:4c70)
        if (!title_.tick()) {
            if (!startLevel(0, true, error))
                return false;
            mode_ = Mode::Demo;
            return true;
        }
        if (title_.wantsCutscene()) {
            // The princess scene (1000:3638 with 1000:2f3c), with the vizier
            if (!loadCutsceneGraphics(gameFolder_, false, sceneGraphics_, error))
                return false;
            play_.startCutscene(exe_, sceneGraphics_, 0x2F3C);
            mode_ = Mode::TitleScene;
        }
        return true;
    case Mode::TitleScene:
        if (!play_.cutsceneTick(false)) {
            title_.cutsceneEnded();
            mode_ = Mode::Title;
        }
        return true;
    case Mode::Scene: {
        const bool key = sceneKey_;
        sceneKey_ = false;
        if (play_.cutsceneTick(key))
            return true;
        switch (afterScene_) {
        case AfterScene::Level:
            return startLevel(sceneLevel_, false, error);
        case AfterScene::Title:
            return startTitle(error);
        case AfterScene::Victory:
            if (!titleLoaded_) {
                if (!title_.load(gameFolder_, error))
                    return false;
                titleLoaded_ = true;
            }
            title_.startVictory(play_.remainingMinutes(), play_.remainingTicks());
            mode_ = Mode::Victory;
            return true;
        }
        return true;
    }
    case Mode::Victory:
        if (!title_.tick())
            return startTitle(error);
        return true;
    case Mode::Play:
    case Mode::Demo:
        break;
    }
    // A frame of play every 5 ticks (6 with the sword drawn)
    if (++ticksInFrame_ < play_.ticksPerFrame())
        return true;
    ticksInFrame_ = 0;
    framePlayed_ = true;
    const Play::Next next = play_.playFrame(held);
    // (paused, the same picture stays: nothing to draw between)
    frameDrawnNew_ = play_.framesDrawn() != framesDrawnSeen_;
    framesDrawnSeen_ = play_.framesDrawn();
    switch (next) {
    case Play::Next::Play:
        break;
    case Play::Next::RestartLevel:
        return startLevel(play_.levelNumber(), false, error);
    case Play::Next::NextLevel:
        return nextLevel(play_.nextLevel(), error);
    case Play::Next::Title:
        return startTitle(error);
    case Play::Next::TimeExpired:
        // 1000:35ff: the hourglass is empty
        return startScene(0x2E1F, true, AfterScene::Title, error);
    case Play::Next::TheEnd:
        // 1000:333a: the prince comes to the princess
        return startScene(0x2D64, true, AfterScene::Victory, error);
    }
    return true;
}

bool Game::showRoom(int room)
{
    return mode_ == Mode::Play && play_.showRoom(room);
}

bool Game::processKey(const platform::KeyPress& press, std::string& error)
{
    // Ctrl+Q leaves the game, wherever it is
    if (press.ctrl && press.key == 'q') {
        quit_ = true;
        return true;
    }
    if (menu_.isOpen()) {
        menuAction(menu_.key(press));
        return true;
    }
    // Clicks are only for the menu; a pad's button that stands for no key
    // only goes on where any key does
    if (press.click || (press.key == 0 && (mode_ == Mode::Play || mode_ == Mode::Victory)))
        return true;
    // Esc (the pad's Start) opens the menu, but where the original uses it
    // (the name in the Hall of Fame)
    if (press.key == 0x1B && !press.ctrl && mode_ != Mode::Victory) {
        openMenu();
        return true;
    }
    switch (mode_) {
    case Mode::Title:
    case Mode::TitleScene:
    case Mode::Demo: {
        // process_key (1000:05a1) in the title: Ctrl+L loads the saved game
        // (nothing happens if there is none); any other key starts level 1
        int level = 1;
        if (press.ctrl && press.key == 'l') {
            Play::SavedGame saved;
            if (!Play::readSavedGame(saved))
                return true;
            play_.useSavedGame(saved);
            level = saved.level;
        }
        sound_.stop_sounds();
        return startLevel(level, true, error);
    }
    case Mode::Scene:
        sceneKey_ = true;
        return true;
    case Mode::Victory: {
        // The character as the keyboard gives it: capitals with Shift
        int key = press.key;
        if (key >= 'a' && key <= 'z' && press.shift)
            key = key - 'a' + 'A';
        else if (key == 0x7F)
            key = 8;    // Delete, as Backspace
        title_.keyPressed(key);
        return true;
    }
    case Mode::Play:
        break;
    }
    // P: the original's pause (its Esc, 1000:05a1); paused, P goes on as
    // any other key does
    if (press.key == 'p' && !press.ctrl && !press.shift && !play_.isPaused()) {
        play_.pressKey(0x1B, false, false);
        return true;
    }
    play_.pressKey(press.key, press.shift, press.ctrl);
    return true;
}

std::string Game::takeLogLine()
{
    if (!framePlayed_)
        return std::string();
    framePlayed_ = false;
    return play_.logLine();
}

} // namespace pop1dos
