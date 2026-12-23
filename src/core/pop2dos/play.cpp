// A level being played: the level, the frame, the keys, the rooms and the
// drawing (see play.h)

#include "core/pop2dos/play.h"

#include <cstdio>
#include <cstring>
#include <ctime>

namespace pop2dos {

bool Play::start(const GameFiles& files, const DatFile& prince, const ProgramData& program, int number,
                 std::string& error)
{
    program_ = &program;
    files_ = &files;
    prince_ = &prince;
    std::vector<uint8_t> bytes;
    if (!files.read("SEQUENCE.DAT", bytes) || !sequences_.load("SEQUENCE.DAT", std::move(bytes), error)) {
        if (error.empty())
            error = "SEQUENCE.DAT is missing in " + files.place();
        return false;
    }
    // The bar's letters (FONT 100)
    if (!statusFont_.load(prince.resource("FONT", 100))) {
        error = "PRINCE.DAT lacks FONT 100";
        return false;
    }
    // 2f2e:00d6: the random numbers from the clock
    seed_ = uint32_t(std::time(nullptr));
    // 1e78:0006: a new game (75 minutes, 3 hit points)
    remainingMinutes_ = 0x4b;
    minuteTicks_ = 0x2cf;
    hitPoints_ = 3;
    return openLevel(number, error);
}

bool Play::openLevel(int number, std::string& error)
{
    // 1e78:0070: the level from its start (the scene before it, 1289:000e,
    // comes later)
    if (!view_.open(*files_, *prince_, *program_, number, 0, error))
        return false;
    if (number_ == 0)
        overrideLevel_ = number;   // the tests' place: only in the first level
    number_ = number;
    nextLevel_ = int16_t(number);
    levelBegins_ = frameCount_ != 0;   // (the game logs the first)
    // 1db8:0278: a demonstration from its first keys
    demoFrame_ = demoAt_ = demoIndex_ = 0;
    demoHeld_.fill(0);
    trobs_.clear();
    mobs_.clear();
    clearMessage();
    // 1a63:0d06: his sword (none in level 6, the other one in 7 and 8)
    swordKind_ = int8_t(number == 6 ? -1 : number == 7 || number == 8 ? 2 : 1);
    view_.loadSword(swordKind_);
    // 1a63:01f2 (1a63:087e): the pictures of the level's people (the
    // heads' levels load none on entering a room)
    const int levelKind = int8_t(view_.level().at(0x441e));
    if (levelKind >= 0 && levelKind <= 10)
        view_.loadPeople(levelKind);
    strikeTimer_ = advanceTimer_ = refractTimer_ = 0;
    showTime_ = false;
    startLevel();
    enterRoom(kid_.room);
    shutStartDoor();
    drawFrame();
    return true;
}

bool Play::beginNextLevel(std::string& error)
{
    levelOver_ = false;
    hitPoints_ = kid_.maxHitPoints;
    if (openLevel(nextLevel_, error))
        return true;
    nextLevel_ = int16_t(number_);
    return false;
}

void Play::startLevel()
{
    // 1e78:01a4: the prince at the level's start (DS:4418 room, 4419 tile,
    // 441a direction; the tests may choose another) with the sequence the
    // level begins with
    const Level& level = view_.level();
    const std::vector<uint8_t>& bytes = level.bytes;
    char_ = Character{};
    char_.charid = 0;
    int room = bytes[0x4418 - 0x2bb8];
    int tile = bytes[0x4419 - 0x2bb8];
    if (startRoom_ >= 1 && startRoom_ <= level.roomCount() && startTile_ >= 0 && startTile_ < 30) {
        room = startRoom_;
        tile = startTile_;
        if (number_ != overrideLevel_)
            room = bytes[0x4418 - 0x2bb8], tile = bytes[0x4419 - 0x2bb8];
    }
    char_.room = uint8_t(room);
    char_.currCol = int8_t(tile % 10);
    char_.currRow = int8_t(tile / 10);
    char_.direction = int8_t(~bytes[0x441a - 0x2bb8]);
    char_.x = int16_t(columnLeft(char_.currCol) + 0xe);
    char_.hitPoints = hitPoints_;
    char_.maxHitPoints = hitPoints_;
    nextRoom_ = char_.room;
    int seq = 5;
    int steps = 0;
    const Area area = level.area();
    if (area == Area::Rooftops && room == 4) {
        seq = 4;
        steps = 9;
    } else if (area == Area::Desert) {
        seq = 0x7c;
    } else if (room == 0x1b && level.number() == 6) {
        seq = 2;
        char_.x = 0xf0;
    } else if (room == 0x16 && level.number() == 10) {
        seq = 2;
        char_.x = 0x136;
    } else if (room == 1 && level.number() == 14) {
        seq = 2;
        char_.x = 0x132;
    }
    seqtblOffsetChar(seq);
    for (; steps > 0; --steps)
        playSeq();
    initKid();
    autoTurn_ = true;
}

void Play::initKid()
{
    // 1e78:02b8
    char_.slot = 10;
    char_.charid = 0;
    char_.kind23 = 3;
    char_.special = 0;
    char_.picturePalette = 0;
    char_.alive = -1;
    char_.opponent = -1;
    setCharY();
    clearFall();
    knock_ = 0;
    featherFall_ = 0;
    pickedItem_ = 0;
    isScreaming_ = 0;
    bumpedInFight_ = false;
    char_.sword = int8_t(swordKind_ == -1 ? -1 : 0);
    playSeq();
    kid_ = char_;
}

void Play::playFrame(const HeldControls& held)
{
    if (levelOver_)
        return;
    // 1e78:0ba6: the timers
    if (featherFall_ != 0)
        --featherFall_;
    // (and the others' hit points taken, DS:5aca: none yet this frame)
    for (int i = 0, count = guardCount(drawnRoom_); i < count; ++i)
        slots_[size_t(i)].deltaHitPoints = 0;
    // Dead, with "press button" shown: a key starts the level again
    const bool pressed = held.up || held.down || held.left || held.right || held.shift;
    if (kid_.alive >= 8 && pressed && !pressedBefore_ && demo_.empty()) {
        std::string error;
        hitPoints_ = kid_.maxHitPoints;
        openLevel(number_, error);
        pressedBefore_ = pressed;
        return;
    }
    pressedBefore_ = pressed;
    // 1e78:05e0 (the others come later): the falling floors (1b52:1a52),
    // the tiles that move (1b52:0006), the prince, his hit points
    // (1000:1008), leaving the room (03623a) and entering the next
    // (1000:0e72)
    moveMobs();
    animateTiles();
    // (3e49:0f60: in the caverns, or with a flame, those lying get up)
    if (view_.level().at(0x441e) == 2 || flameInRoom())
        wakeSpecials();
    // (OVL1 035bfa: more come in)
    spawnGuards(drawnRoom_);
    guardsSeeKid();
    playKidFrame(held);
    playGuards();
    if (drawnRoom_ != 0) {
        checkStrikes();
        checkHits();
    }
    swordClash();
    areaFrame();
    applyHitPoints();
    checkDeath();
    countTime();
    exitRoom();
    if (nextRoom_ != 0 && nextRoom_ != drawnRoom_)
        enterRoom(nextRoom_);
    ++frameCount_;
    soundTicks_ += ticksPerFrame();
    ++demoFrame_;
    // 1e78:0ab8: the bar's message; "press button" over: the level again
    if (messageFrame()) {
        std::string error;
        hitPoints_ = kid_.maxHitPoints;
        openLevel(number_, error);
        return;
    }
    // 1e78:0504: the next level when a sequence asked for it (DS:5cec)
    if (nextLevel_ != number_ && nextLevel_ >= 1 && nextLevel_ <= 14) {
        levelOver_ = true;
        return;
    }
    drawFrame();
    // 1e78:0ba6: the sounds of the frame, then the level's music
    playSounds();
    levelMusic();
}

void Play::applyHitPoints()
{
    // 1000:1008: what the prince lost or won this frame
    if (kid_.deltaHitPoints != 0) {
        int hp = kid_.hitPoints + kid_.deltaHitPoints;
        if (hp < 0)
            hp = 0;
        if (hp > kid_.maxHitPoints)
            hp = kid_.maxHitPoints;
        kid_.hitPoints = int8_t(hp);
        kid_.deltaHitPoints = 0;
    }
    // and the others of the room (theirs is cleared at the next frame)
    for (int i = 0, count = guardCount(drawnRoom_); i < count; ++i) {
        Character& guard = slots_[size_t(i)];
        if (guard.deltaHitPoints == 0)
            continue;
        int hp = guard.hitPoints + guard.deltaHitPoints;
        if (hp < 0)
            hp = 0;
        if (hp > guard.maxHitPoints)
            hp = guard.maxHitPoints;
        guard.hitPoints = int8_t(hp);
    }
}

bool Play::isDeadFrame(int frame) const
{
    // 12dc:1ac2: the frames of a dead one, by Char's kind (the prince's
    // also on the level 5 bridge: with its tiles)
    if (frame == 0xb9)
        return true;
    switch (char_.charid) {
    case 0:
        return frame == 0xf2 || frame == 0xf3 || frame == 0x10f || frame == 0x10a;
    case 2:
        if (view_.level().bytes[0x441e - 0x2bb8] == 0)
            return frame == 0xe4;
        return frame == 0xf5 || frame == 0xf8 || (frame >= 0xfb && frame <= 0xff);
    case 4:
        return frame == 0xce || frame == 0xcf;
    case 10:
        return frame == 0xd5;
    case 11:
        return frame == 0x111;
    default:
        return false;
    }
}

void Play::playKidFrame(const HeldControls& held)
{
    // 1e78:0692 (the parts of the guards, the things and the areas come
    // with them)
    char_ = kid_;
    if (char_.room == 0) {
        // out of the rooms (12dc:0df6): only his keys and his death
        playKid(held);
        kid_ = char_;
        return;
    }
    loadFramDetCol();
    playKid(held);
    playSeq();
    if (char_.frame != 0) {
        fallAccel();
        fallSpeed();
        loadFrameToObj();
        loadFramDetCol();
    }
    // (bumping into the guard 1e78:0e94, the gates 03ac48 and the areas'
    // traps come with them)
    setCharCollision();
    checkCollisions();
    checkBumped();
    checkAction();
    checkPress();
    knockFloors();
    kid_ = char_;
}

void Play::playKid(const HeldControls& held)
{
    // 12dc:10e8: the keys; dead, the frames after: at 6 the song of his
    // death, at 7 waiting for the sounds to end (the message comes then)
    controlKid(held);
    if (char_.alive >= 0 && isDeadFrame(char_.frame) && (char_.charid == 0 || char_.charid == 1) &&
        char_.alive < 8) {
        if (soundPlaying(playingSound_) && playingSound_ != 4 && playingSound_ != 7 && playingSound_ != 0x36)
            return;
        if (char_.alive == 6)
            deathSong();
        if (char_.alive == 7 && (soundPlaying(playingSound_) || soundPlaying(playingSong_)))
            return;
        ++char_.alive;
    }
}

void Play::controlKid(const HeldControls& held)
{
    // 12dc:11f8
    if (char_.alive < 0 && char_.hitPoints == 0)
        char_.alive = 0;
    if (grabTimer_ != 0)
        --grabTimer_;
    // 12dc:1398: the keys of the frame before
    ctrlForward_ = savedForward_;
    ctrlBackward_ = savedBackward_;
    ctrlUp_ = savedUp_;
    ctrlDown_ = savedDown_;
    ctrlShift_ = savedShift_;
    readUserControl(held);
    userControl();
    // 12dc:1388
    savedForward_ = ctrlForward_;
    savedBackward_ = ctrlBackward_;
    savedUp_ = ctrlUp_;
    savedDown_ = ctrlDown_;
    savedShift_ = ctrlShift_;
}

void Play::readUserControl(const HeldControls& held)
{
    // 1000:1178: the keys held (-1 left or up, 1 right or down; Shift -1)
    controlX_ = held.left ? -1 : held.right ? 1 : 0;
    controlY_ = held.up ? -1 : held.down ? 1 : 0;
    controlShift_ = int8_t(held.shift ? -1 : held.sword ? -2 : 0);
    if (nextLevel_ != number_ || char_.room == 0 || char_.seqStarted == 0x3b)
        controlX_ = controlY_ = 0;
    // 12dc:13b8: held (-1) when pressed; 1 once used, until released
    auto read = [](int8_t& control, bool pressed) {
        if (control >= 0) {
            if (pressed) {
                if (control == 0)
                    control = -1;
            } else {
                control = 0;
            }
        }
    };
    read(ctrlForward_, controlX_ == -1);
    read(ctrlBackward_, controlX_ == 1);
    read(ctrlUp_, controlY_ == -1);
    read(ctrlDown_, controlY_ == 1);
    if (controlShift_ == -1) {
        if (ctrlShift_ != 1)
            ctrlShift_ = -1;
    } else if (controlShift_ == -2) {
        if (ctrlShift_ != 2)
            ctrlShift_ = -2;
    } else {
        ctrlShift_ = 0;
    }
}

void Play::userControl()
{
    // 12dc:12ca: the keys as for someone looking left (forward is left);
    // looking right, turned round
    const bool right = char_.direction == 0;
    if (right)
        flipControlX();
    if (!demo_.empty())
        demoKeys();
    control();
    if (right)
        flipControlX();
}

void Play::flipControlX()
{
    // 12dc:1336
    controlX_ = int8_t(-controlX_);
    std::swap(ctrlForward_, ctrlBackward_);
}

int Play::releaseArrows()
{
    // 12dc:1376
    ctrlForward_ = ctrlBackward_ = ctrlUp_ = ctrlDown_ = 0;
    return 1;
}

void Play::areaFrame()
{
    // 1e78:11e2: the area's own step (DS:0654 + area * 4); the rooftops'
    // (2bda:0232): in the harbour (rooms 15, 16 and 19) the water's colours
    // turn every 3 frames (2bda:01ce); the prince hanging from the ship, or
    // climbing onto it (sequence 0x3b), goes with it a pixel a frame, and
    // its song (1dee:001c) when he is up (2bda:03c8; the splashes of those
    // falling in the water come later)
    if (view_.level().area() != Area::Rooftops)
        return;
    if ((drawnRoom_ == 0x13 || drawnRoom_ == 0x10 || drawnRoom_ == 0xf) && frameCount_ % 3 == 0) {
        view_.rotateColours(0xe6, 3);
        view_.rotateColours(0xe9, 3);
        view_.rotateColours(0xec, 2);
    }
    if (kid_.room != 0x13)
        return;
    char_ = kid_;
    if (hangsOnShip() || char_.seqStarted == 0x3b) {
        --char_.x;
        if (char_.seqStarted == 0x3b && char_.frame == 0x95)
            areaSong();
    }
    kid_ = char_;
}

void Play::exitRoom()
{
    // OVL1 03623a: the prince leaves the room by a side (03668e); the room
    // the game shows next (DS:6b6d)
    char_ = kid_;
    if (char_.room == 0)
        return;
    loadFrame();
    loadFrameToObj();
    setCharCollision();
    const int side = leaveRoom();
    if (side != -1 && char_.room != 0) {
        kid_ = char_;
        nextRoom_ = char_.room;
        // 036302: the others of the room back in its records, or with him
        saveRoomGuards(side);
        return;
    }
    if (char_.room == 0 && char_.alive < 0) {
        // out of the level, below: a scream (1dee:0030) and dead (on the
        // rooftops, out on the left: 3c110, with them)
        if (!(view_.level().area() == Area::Rooftops && side == 0)) {
            // (1dee:0030: not on the rooftops when the harbour is shown)
            if (view_.level().area() != Area::Rooftops ||
                (drawnRoom_ != 0x13 && drawnRoom_ != 0x10 && drawnRoom_ != 0xf))
                sound(1);
            takeHp(100);
            char_.frame = 0xb9;
            kid_ = char_;
            applyHitPoints();
            return;
        }
    }
    kid_ = char_;
}

int Play::leaveRoom()
{
    // OVL1 03668e: by which side (0 left, 1 right, 2 up, 3 down) Char
    // leaves the room, or -1 (the special rooms of some levels come later)
    const Level& level = view_.level();
    const int y = char_.y;
    const int action = char_.action;
    const int frame = char_.frame;
    int side = -1;
    if (nextLevel_ == level.number() && char_.seqStarted != 0x46) {
        if (action == 5 || action == 4 || action == 3 || y > 9 || y < -0x10) {
            if (y < 0xe7 || (level.link(char_.room, 3) == 0 && y < objHeight_ + 0xe7)) {
                const bool climbing = (frame >= 0x87 && frame <= 0x95) || (frame >= 0x6e && frame <= 0x77) ||
                                      (frame >= 0x96 && frame <= 0xa2) || (frame >= 0xa6 && frame <= 0xa8) ||
                                      action == 7;
                if (!climbing) {
                    if (char_.direction == -1) {
                        if (charLeft_ < 0x7e && (level.link(char_.room, 0) != 0 || charLeft_ <= 0x7d - charWidth_))
                            side = 0;
                        else if (charLeft_ > 0x1c1 &&
                                 (level.link(char_.room, 1) != 0 || charWidth_ + 0x1c1 <= charLeft_) &&
                                 !(level.area() == Area::Desert && char_.room == 3))
                            side = 1;
                    } else {
                        getTile(char_.room, 9, char_.currRow);
                        if (charRight_ < 0x1c6 ||
                            (level.link(char_.room, 1) == 0 && charRight_ < charWidth_ + 0x1c6) ||
                            (level.area() == Area::Desert && char_.room == 3)) {
                            if (charRight_ < 0x82 &&
                                (level.link(char_.room, 0) != 0 || charRight_ <= 0x82 - charWidth_))
                                side = 0;
                        } else {
                            side = 1;
                        }
                    }
                }
            } else {
                side = 3;
            }
        } else if (level.number() != 5 || char_.room != 3) {
            side = 2;
        }
    }
    if (side == 0 && char_.room == 1 && level.number() == 2)
        side = -1;
    if (side == 1 && ((level.area() == Area::Rooftops && char_.room == 0xf) ||
                      (level.area() == Area::Final && char_.room == 3)))
        side = -1;
    if (side != -1)
        goToRoom(side);
    return side;
}

void Play::goToRoom(int side)
{
    // OVL1 036604: into the neighbour, the place moved by a room
    const Level& level = view_.level();
    char_.room = uint8_t(level.link(char_.room, side));
    switch (side) {
    case 0:
        char_.x = int16_t(char_.x + 0x140);
        char_.currCol = int8_t(xToCol(char_.x));
        break;
    case 1:
        char_.x = int16_t(char_.x - 0x140);
        char_.currCol = int8_t(xToCol(char_.x));
        break;
    case 2:
        char_.y = int16_t(char_.y + 0xbd);
        char_.currRow = int8_t(yToRow(char_.y));
        break;
    default:
        char_.y = int16_t(char_.y - 0xbd);
        char_.currRow = int8_t(yToRow(char_.y));
        break;
    }
}

void Play::enterRoom(int room)
{
    // 1000:0e72, 1790:0026: the room shown and its neighbours
    drawnRoom_ = uint8_t(room);
    const Level& level = view_.level();
    auto link = [&](int r, int side) { return r != 0 ? uint8_t(level.link(r, side)) : uint8_t(0); };
    roomL_ = link(room, 0);
    roomR_ = link(room, 1);
    roomA_ = link(room, 2);
    roomB_ = link(room, 3);
    roomAL_ = roomAR_ = roomBL_ = roomBR_ = 0;
    if (roomA_ != 0) {
        roomAL_ = link(roomA_, 0);
        roomAR_ = link(roomA_, 1);
    } else {
        roomAL_ = link(roomL_, 2);
        roomAR_ = link(roomR_, 2);
    }
    if (roomB_ != 0) {
        roomBL_ = link(roomB_, 0);
        roomBR_ = link(roomB_, 1);
    } else {
        roomBL_ = link(roomL_, 3);
        roomBR_ = link(roomR_, 3);
    }
    addRoomTrobs();
    // 1000:08xx: its others (035214) and their colours (036100)
    guardColours_ = {};
    loadRoomGuards();
    putGuardColours();
}

void Play::loadFrameToObj()
{
    // 1170:09b6: the picture of Char's frame and where: set 2 for the
    // prince, his shadow and charid 6, set 3 for the others (charid 4's
    // frames 0xce-0xd1 in set 4; charid 10's and the hanging ones' own
    // pictures come with them)
    objImage_ = frameImage_;
    objSet_ = char_.charid == 0 || char_.charid == 1 || char_.charid == 6 ? 2 : 3;
    if (char_.charid == 4 && char_.frame > 0xcd && char_.frame < 0xd2) {
        objSet_ = 4;
        objImage_ = int16_t(objImage_ + 0x68);
    }
    objDirection_ = char_.direction;
    objY_ = int16_t(frameDy_ + char_.y);
    objX_ = int16_t(charDxForward(frameDx_) - 0x82);
}

void Play::setCharCollision()
{
    // OVL1 03a8ae: the sides of Char's picture (DS:6112-611e) and its
    // rectangle (+1b). With the sword drawn, its picture widens him
    // (03aa06: with the guards)
    const Shape* shape = view_.pictures().sets[objSet_].picture(objImage_ + 1, false);
    if (!shape)
        return;
    objHeight_ = int16_t(shape->height);
    charWidth_ = int16_t(shape->width);
    charLeft_ = int16_t(objX_ + 0x82 - (char_.direction == 0 ? charWidth_ : 0));
    collLeft_ = charLeft_;
    charRight_ = int16_t(charLeft_ + charWidth_);
    collRight_ = charRight_;
    charTop_ = int16_t(objY_ - objHeight_ + 1);
    if (charTop_ > 0xbf)
        charTop_ = 0;
    char_.rect[0] = charTop_;
    char_.rect[1] = int16_t(char_.direction == -1 ? objX_ : objX_ - (charWidth_ - 1));
    char_.rect[2] = int16_t(objY_ + 1);
    char_.rect[3] = int16_t(char_.direction == -1 ? objX_ + charWidth_ - 1 : objX_);
    // its rows and columns (DS:6135-6138)
    const int left = xToCol(charLeft_ + 0xe);
    leftCol_ = int8_t(left < 0 ? 0 : left);
    const int right = xToCol(charRight_ + 0xe);
    rightCol_ = int8_t(right > 9 ? 9 : right);
    topRow_ = int8_t(yToRow(charTop_));
    bottomRow_ = int8_t(yToRow(objY_));
    if (bottomRow_ == -1)
        bottomRow_ = 3;
    if ((frameFlags_ & 0x20) != 0) {
        collLeft_ = int16_t(collLeft_ + 9);
        collRight_ = int16_t(collRight_ - 9);
    }
}

void Play::drawFrame()
{
    // 1e78:0a30: the room again, with the people
    view_.setKidAlive(kid_.alive < 0);
    view_.show(drawnRoom_, [this](Canvas& canvas) {
        drawPeople(canvas);
        drawStatus(canvas);
    });
    // 1e78:0a30: shown upside down while the potion lasts (DS:5d38)
    if (upsideDown_ != 0) {
        view_.turnScreen();
        if (upsideDown_ == 1)
            flipScreen();
        else if (kid_.alive < 0)
            --upsideDown_;
    }
}

void Play::drawPeople(Canvas& canvas)
{
    // 1790:0ee0: the others of the room, then the prince where he is, if in
    // the room shown
    drawMobs(canvas);
    drawGuards(canvas);
    if (kid_.room != drawnRoom_ || kid_.frame == 0)
        return;
    char_ = kid_;
    drawChar(canvas);
}

void Play::drawChar(Canvas& canvas)
{
    // 1790:0ee0: Char's picture turned round when he looks right, its right
    // side at his place
    if (char_.frame == 0)
        return;
    loadFrame();
    loadFrameToObj();
    const bool mirrored = objDirection_ == 0;
    const Shape* shape = view_.pictures().sets[objSet_].picture(objImage_ + 1, mirrored);
    if (!shape)
        return;
    const int left = mirrored ? objX_ - shape->width : objX_;
    const int top = objY_ - shape->height + 1;
    // 12dc:1846, 12dc:15ae: his rectangle, cut at the top by the floor
    // above him; none (DS:1f12, all 0) for those not seen (12dc:1a64): the
    // dead on the rooftops out of the harbour are not drawn, only their
    // swords
    setCharCollision();
    Rect rect = {top, left, objY_ + 1, left + shape->width};
    const bool unseen = notSeen();
    if (unseen)
        rect = {0, 0, 0, 0};
    else
        clipCharTop(rect);
    const Rect canvasClip = canvas.clip;
    Rect clip;
    if (!unseen && intersect(rect, canvasClip, clip)) {
        canvas.clip = clip;
        drawShape(canvas, *shape, top, left, true);
    }
    canvas.clip = canvasClip;
    // 1170:0c04: over him, the pieces in front of the tiles he covers
    // (1170:108a, the others: not while climbing, nor some special ones,
    // nor the dead on the rooftops out of the harbour: 12dc:1a64); the
    // star of a hit (1170:0a8e); then his sword (1170:0c3a)
    const bool noFront = char_.slot != 10 && (char_.action == 9 || unseen);
    if (!noFront)
        drawFrontOver(rect);
    if ((char_.action == 99 || char_.special == 8 ||
         (char_.charid != 0 && char_.action == 9 && char_.frame == 0xd5)) &&
        char_.charid != 7 && char_.charid != 8)
        drawHitStar(canvas);
    drawSwordPicture(canvas);
}

bool Play::notSeen() const
{
    // 12dc:1a64: some special states, and the dead on the rooftops out of
    // the harbour (rooms 15, 16 and 19)
    const int special = char_.special;
    if (special == 4 || special == 5 || special == 6 || special == 7 || special == 10 || special == 12)
        return true;
    return view_.level().area() == Area::Rooftops && char_.room != 0x13 && char_.room != 0x10 &&
           char_.room != 0xf && isDeadFrame(char_.frame);
}

void Play::drawFrontOver(const Rect& rect)
{
    // 1b52:0f5a with 1b52:0f16: inside the rectangle, the pieces in front
    // of every tile it covers (1790:01e4 draws them in the list in front,
    // after the people's)
    const int firstRow = rect.top < 3 ? -1 : (rect.top - 3) / 63;
    const int lastRow = rect.bottom < 3 ? -1 : (rect.bottom - 3) / 63;
    const int firstCol = rect.left < 0 ? -(-rect.left >> 5) : rect.left >> 5;
    const int lastCol = rect.right < 0 ? -(-rect.right >> 5) : rect.right >> 5;
    for (int row = firstRow; row <= lastRow; ++row)
        for (int col = firstCol; col <= lastCol; ++col)
            if (row <= 2 && col >= 0 && col <= 9)
                view_.drawFrontAgain(row, col, rect);
}

void Play::clipCharTop(Rect& rect)
{
    // 12dc:15ae: unless the tiles above his top are open, his picture does
    // not go above the top of his row (his hands under a floor). (Not yet:
    // the stairs of the level's door, frames 0xd9-0xe2, and the hooks of
    // the desert, ruins, rooftops and final level)
    if (char_.action == 9)
        return;
    const bool climbing = char_.charid == 7 || char_.charid == 8;
    bool clip = true;
    const Area area = view_.level().area();
    auto open = [](uint8_t type) {
        // 1790:28d4
        return type == 0 || type == 9 || type == 0x21 || type == 0x23 || type == 0x1b || type == 0x25;
    };
    auto special = [&]() {
        return (tileRoom_ == 1 && number_ == 14) ||
               ((tileRoom_ == 7 || tileRoom_ == 8) && area == Area::Final && char_.seqStarted != 0xe);
    };
    if (open(getTile(char_.room, leftCol_, topRow_)) || special()) {
        clip = false;
    } else if (char_.action != 0 || (char_.frame != 0x4f && char_.frame != 0x51)) {
        if (open(getTile(char_.room, rightCol_, topRow_)) || special())
            clip = false;
    }
    if (!clip || area == Area::Rooftops || area == Area::Desert)
        return;
    if ((char_.room == 0x10 && number_ == 9) || (char_.room == 0x1b && number_ == 6) ||
        ((char_.room == 3 || char_.room == 6) && area == Area::Final))
        return;
    const int line = (char_.currRow + 1) * 0x3f - 0x3c;
    if (char_.currRow != 0 && (objY_ <= line || charTop_ <= (char_.currRow + 1) * 0x3f - 0x4b))
        return;
    if (!climbing && rect.top < line) {
        charTop_ = int16_t(line);
        rect.top = line;
    }
}

std::string Play::logLine()
{
    if (levelBegins_) {
        levelBegins_ = false;
        return "Level " + std::to_string(number_) + " begins";
    }
    char line[160];
    std::snprintf(line, sizeof line, "room %d x %d y %d frame %d seq %d action %d col %d row %d dir %d", kid_.room,
                  kid_.x, kid_.y, kid_.frame, kid_.seqStarted, kid_.action, kid_.currCol, kid_.currRow,
                  kid_.direction);
    if (!trobs_.empty() || !mobs_.empty()) {
        char more[48];
        std::snprintf(more, sizeof more, " moving %d falling %d", int(trobs_.size()), int(mobs_.size()));
        std::strncat(line, more, sizeof line - std::strlen(line) - 1);
    }
    std::string text = line;
    text += soundLog_;
    soundLog_.clear();
    if (kid_.sword == 1 || kid_.hitPoints != kid_.maxHitPoints) {
        std::snprintf(line, sizeof line, " sword %d hp %d", kid_.sword, kid_.hitPoints);
        text += line;
    }
    // the others of the room
    const int count = guardCount(drawnRoom_);
    for (int i = 0; i < count; ++i) {
        const Character& guard = slots_[size_t(i)];
        std::snprintf(line, sizeof line, " | guard %d kind %d x %d frame %d seq %d sword %d hp %d sees %d", i, guard.charid, guard.x,
                      guard.frame, guard.seqStarted, guard.sword, guard.hitPoints, guard.kind23);
        text += line;
    }
    if (lastLog_ == text)
        return {};
    lastLog_ = text;
    return text;
}

} // namespace pop2dos
