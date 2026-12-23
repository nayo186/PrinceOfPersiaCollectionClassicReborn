// What the keys do to the prince (OVL1; see play.h). The sword, the guards,
// the items and the areas' own tiles come with them: where the original
// calls their code, a comment says so.

#include "core/pop2dos/play.h"

namespace pop2dos {

void Play::control()
{
    // OVL1 03804c: by Char's frame
    const int frame = char_.frame;
    if (char_.alive >= 0) {
        // dead: the prince looks for another opponent; the prince's flame
        // dead, he is his body again (3763:0344); level 14's room 3, its
        // guards (2bda:0054)
        if (char_.charid != 0 && char_.slot == kid_.opponent)
            kid_.opponent = int8_t(findOpponent(1));
        if (char_.charid == 1) {
            if (char_.alive > 6)
                flameDies();
        } else if (char_.room == 3 && view_.level().area() == Area::Final && char_.charid == 2) {
            ghostDying();
        }
        return;
    }
    const int action = char_.action;
    if (action == 5 || action == 4 || action == 9 || char_.seqStarted == 0x1b || char_.seqStarted == 0x6e) {
        releaseArrows();
        return;
    }
    if (char_.sword == 1) {
        controlWithSword();
        return;
    }
    if (char_.charid >= 2) {
        controlOthers();
        return;
    }
    if (frame == 0xf || (frame > 0x31 && frame < 0x35)) {
        controlStanding();
    } else if (frame >= 0x2d && frame <= 0x31) {
        controlTurning();
    } else if (frame >= 1 && frame <= 3) {
        controlStartrun();
    } else if (frame >= 0x43 && frame <= 0x45) {
        controlJumpup();
    } else if (frame < 0xf) {
        controlRunning();
    } else if (frame >= 0x57 && frame <= 0x63) {
        if (view_.level().area() != Area::Desert)
            controlHanging();
    } else if (frame == 0x51 && char_.seqStarted == 0x44) {
        hangRelease();
    } else if (frame == 0x6d) {
        controlCrouched();
    } else if ((frame >= 0xf6 && frame <= 0x105) || (frame >= 0x100 && frame <= 0x107)) {
        // (03824e: the desert's sand, with its tiles)
    } else if (frame >= 0xd9 && frame <= 0xe2) {
        // (038942: the stairs of the level door, with the doors)
    } else if (frame == 0x127) {
        carpetFrame();   // (3fcd:04fa)
    } else if (isDeadFrame(frame) || (frame > 0xb2 && frame < 0xb8)) {
        dyingFrames();
    } else if (frame >= 0x110 && frame <= 0x119) {
        if (view_.level().area() == Area::Final)
            throwFire();   // (2bda:1f8a, the final level's overlay)
    } else if (frame == 0x2c || frame == 0x1a) {
        releaseArrows();
    }
}

void Play::controlStanding()
{
    // OVL1 038644 (in the temple and the final level, first his turns'
    // colours: 3763:01fc)
    if (view_.level().area() == Area::Temple || view_.level().area() == Area::Final)
        turnGlow();
    bool handled = false;
    if (ctrlShift_ == -1 && pickup()) {
        handled = true;
    } else if (char_.slot != 10) {
        // the others: down and forward, the sword
        if (ctrlDown_ < 0 && ctrlForward_ < 0) {
            drawSword();
            handled = true;
        }
    } else if ((char_.sword != -1 || (view_.level().area() == Area(6) && char_.charid == 1)) &&
               ctrlShift_ == -2 && ctrlForward_ == 0 && ctrlBackward_ == 0 && ctrlUp_ == 0 &&
               ctrlDown_ == 0) {
        // Ctrl: the sword drawn, his opponent the nearest in front
        ctrlShift_ = 2;
        releaseArrows();
        drawSword();
        char_.opponent = int8_t(findOpponent(char_.direction));
        if (char_.opponent == -1)
            char_.opponent = 0;
        handled = true;
    } else if (opp_.kind23 > 1 && char_.charid != 1 && char_.special != 0xd && opp_.charid != 6) {
        // a guard close behind him: turned round
        const int distance = oppDistance();
        if (distance > -0xb && distance < 0xd0 && distance < 0 && distance > -0xf) {
            backPressed();
            handled = true;
        }
    }
    if (!handled && (ctrlShift_ == -1 || ctrlShift_ == 1)) {
        if (ctrlBackward_ < 0) {
            backPressed();
            handled = true;
        } else if (ctrlUp_ < 0) {
            upPressed();
            handled = true;
        } else if (ctrlDown_ < 0) {
            downPressed();
            handled = true;
        } else if (ctrlForward_ < 0 && ctrlUp_ == 0 && ctrlDown_ == 0) {
            safeStep(0);
            handled = true;
        } else if (ctrlForward_ != 0) {
            handled = true;
        }
    }
    if (!handled) {
        if (ctrlForward_ < 0) {
            if (ctrlUp_ >= 0)
                forwardPressed();
            else
                standingJump();
        } else if (ctrlBackward_ < 0) {
            backPressed();
        } else if (ctrlUp_ >= 0) {
            if (ctrlDown_ < 0)
                downPressed();
            else if (ctrlForward_ != 0)
                forwardPressed();
        } else {
            upPressed();
        }
    }
    if (char_.seqStarted != 5 && char_.charid == 0 && char_.picturePalette != 0)
        char_.picturePalette = 0;
}

bool Play::pickup()
{
    // OVL1 038c0c: a potion (10) or the sword (22) here or in front
    const uint8_t here = getTileAtChar();
    if (here != 0xa && here != 0x16) {
        const uint8_t front = getTileInfrontofChar(1);
        if (front != 0xa && front != 0x16)
            return false;
    }
    return pickupItem();
}

bool Play::pickupItem()
{
    // OVL1 038c7e: first he crouches where he can reach it; crouched, he
    // takes it: the sword (sequence 0x5b) or a potion (0x4e, drinking)
    const uint8_t item = currTile_;
    const uint8_t savedRoom = tileRoom_;
    const uint16_t savedModifier = currModifier_;
    const int8_t savedPos = currTilepos_, savedCol = tileCol_, savedRow = tileRow_;
    const int swordKind = currModifier_ & 3;
    const int distance = distanceToEdgeWeight();
    const uint8_t here = getTileAtChar();
    if (char_.frame != 0x6d) {
        int dx;
        if (here == item)
            dx = char_.direction == 0 ? distance - 0x19 : distance - 0x11;
        else
            dx = char_.direction == 0 ? distance + 1 : distance + 0xf;
        char_.x = int16_t(charDxForward(dx));
        crouch();
        return true;
    }
    if (char_.seqStarted != 0x32 && (char_.seqStarted == 0x14 || ctrlShift_ != -1))
        return false;
    if (char_.direction == 0) {
        if (distance <= 0x17 && here != item)
            char_.x = int16_t(charDxForward(distance - 4));
    } else {
        char_.x = int16_t(charDxForward(distance - 0x16));
    }
    currTile_ = item;
    tileRoom_ = savedRoom;
    currModifier_ = savedModifier;
    currTilepos_ = savedPos;
    tileCol_ = savedCol;
    tileRow_ = savedRow;
    if (item == 0x16 && number_ == 8 && char_.room == 9 && !visionDone_) {
        // OVL1 038c7e: level 8's room 9 before its scene (DS:2bb2): a step
        // back, the sequence 0xed and its song; the scene 6 comes at its
        // frame 0xb9 (the sword is taken after it)
        char_.x = int16_t(charDxForward(-0x0E));
        if (char_.direction == -1)
            char_.x = int16_t(charDxForward(2));
        seqtblOffsetChar(0xED);
        song(0xFE);
    } else if (item == 0x16) {
        seqtblOffsetChar(0x5b);
        takeItem(-1);
        swordKind_ = int8_t(swordKind);
        if (!(number_ == 8 && char_.room == 9))
            song(0x97);
    } else {
        takeItem(currModifier_ >> 5);
        seqtblOffsetChar(0x4e);
    }
    return true;
}

void Play::takeItem(int kind)
{
    // 12dc:1548: what he took (DS:27c0: the potion's kind, -1 the sword)
    // and the floor without it (the caverns and ruins keep some bits of the
    // modifier)
    pickedItem_ = int16_t(kind);
    ctrlShift_ = 1;
    Level& level = view_.level();
    uint16_t modifier = 0;
    if (level.area() == Area::Caverns)
        modifier = currModifier_ & 0x3f00;
    else if (level.area() == Area::Ruins)
        modifier = currModifier_ & 0xf00;
    level.tileAt(tileRoom_, currTilepos_) = 1;
    level.setModifier(tileRoom_, currTilepos_, modifier);
}

void Play::controlCrouched()
{
    // OVL1 038400: in the ruins, crouched before a false wall, it shows
    // what it is (3d56:02f8); on level 5's carpet, he sits on it (3fcd:05e8)
    if (view_.level().area() == Area::Ruins)
        falseWallSeen();
    if (carpetUnder()) {
        carpetSits();
        return;
    }
    if (char_.seqStarted == 0x6f || pickup()) {
        ctrlShift_ = int8_t(releaseArrows());
        return;
    }
    int seq = -1;
    if (ctrlDown_ == 0) {
        // (not under closed blades, DS:4406 and 3bda:0380)
        if (!underGate() && !(view_.level().usesPictures(3) && bladesShut()))
            seq = 0x31;
        else if (ctrlForward_ < 0)
            seq = 0x4f;
    } else if (ctrlForward_ < 0) {
        ctrlForward_ = int8_t(releaseArrows());
        const uint8_t front = getTileInfrontofChar(1);
        if ((front == 7 || front == 0xc || front == 0xd) && !(front == 7 && (currModifier_ & 3) == 3)) {
            // crawling under it: up to its edge
            const int col = relativeCol();
            int delta = 0;
            if (char_.direction == 0) {
                const int d = columnLeft(col) - char_.x;
                if (d != -6 && 5 < -d)
                    delta = d + 6;
            } else if (char_.direction == -1) {
                const int d = char_.x - columnLeft(col + 1);
                if (d < 0x16)
                    delta = d - 0x16;
            }
            if (delta != 0)
                char_.x = int16_t(charDxForward(delta));
            seq = 0x7d;
        } else {
            seq = 0x4f;
        }
    }
    if (ctrlDown_ != 0)
        ctrlDown_ = int8_t(releaseArrows());
    if (seq != -1)
        seqtblOffsetChar(seq);
}

bool Play::underGate()
{
    // OVL1 03a7de: under a gate not open enough to stand up
    if (char_.room == 9 && view_.level().number() == 8)
        return false;
    if (getTile(char_.room, char_.currCol, char_.currRow) != 4 && getTileInfrontofChar(1) != 4 &&
        getTileBehindChar() != 4)
        return false;
    const int open = currModifier_ & 0xff;
    const int x = charDxForward(-6) - 0xe;
    return open != 0 && open < 200 && columnLeft(tileCol_) + 0xc <= x && x <= columnLeft(tileCol_ + 1) + 4;
}

void Play::controlTurning()
{
    // OVL1 03899a (turning round again, his turns' colours: 3763:01fc)
    if (char_.slot == 10 && char_.seqStarted == 5)
        turnGlow();
    if (char_.frame == 0x30 && ctrlShift_ >= 0 && ctrlForward_ != 0 && ctrlUp_ == 0 && ctrlDown_ == 0) {
        seqtblOffsetChar(0x2b);
        if (char_.charid == 0 && char_.picturePalette != 0)
            char_.picturePalette = 0;
    }
}

void Play::controlStartrun()
{
    // OVL1 038e08
    if (ctrlUp_ < 0 && ctrlForward_ < 0) {
        ctrlForward_ = ctrlUp_ = int8_t(releaseArrows());
        standingJump();
    }
}

void Play::controlJumpup()
{
    // OVL1 038e26
    if (ctrlForward_ != 0)
        standingJump();
}

void Play::standingJump()
{
    // OVL1 038e32
    ctrlForward_ = 1;
    ctrlUp_ = 1;
    seqtblOffsetChar(3);
}

void Play::controlRunning()
{
    // OVL1 038ae6
    if (ctrlForward_ == 0 && ctrlBackward_ == 0 && (char_.frame == 7 || char_.frame == 0xb)) {
        ctrlForward_ = int8_t(releaseArrows());
        seqtblOffsetChar(0xd);
    } else if (ctrlBackward_ == 0) {
        if (ctrlUp_ != 0) {
            if (ctrlUp_ < 0)
                runJump(4);
        } else if (ctrlDown_ < 0) {
            ctrlDown_ = int8_t(releaseArrows());
            seqtblOffsetChar(0x1a);
        }
    } else {
        ctrlBackward_ = int8_t(releaseArrows());
        seqtblOffsetChar(6);
    }
    if (ctrlForward_ < 0)
        ctrlForward_ = 1;
}

bool Play::runJump(int seq)
{
    // OVL1 039366: a running jump (4) from the edge, if there is a gap in
    // the next two tiles
    if (!(seq == 4 && (char_.frame == 7 || char_.frame == 0xb)) &&
        !(seq == 100 && (char_.frame == 0xc0 || char_.frame == 0xc4)))
        return false;
    const int ahead = charDxForward(9);
    int col = xToCol(ahead);
    bool solid = true;
    int count = 0;
    while (solid) {
        col += frontDir();
        const uint8_t type = getTile(char_.room, col, char_.currRow);
        if (!isStandable(currModifier_ & 0xff, type) && type != 0xb) {
            solid = false;
        } else if (++count == 2) {
            break;
        }
    }
    if (!solid) {
        int delta = distanceToEdge(ahead) + count * 0x20 - (seq == 4 ? 0x1f : 0x23);
        if (delta < -0x14 || delta > 9) {
            if (delta < 0 && seq == 4)
                return false;
            delta = -9;
        }
        char_.x = int16_t(charDxForward(delta + 9));
    }
    seqtblOffsetChar(seq);
    ctrlUp_ = int8_t(releaseArrows());
    return true;
}

bool Play::isStandable(int modifier, uint8_t type) const
{
    // OVL1 0375d0: a floor that holds (no wall, no closed gate, nothing
    // loose)
    bool standable = !tileIsWallLike(type) && (type != 4 || modifier > 0x6f);
    if (standable && char_.charid != 10) {
        standable = !tileIsLoose(type);
        if (standable && char_.charid != 7 && char_.charid != 8)
            standable = !tileIsOpen(type);
    }
    return standable;
}

void Play::upPressed()
{
    // OVL1 038802: at an open level door (not the one he came in by), he
    // goes in (038922: sequence 0x46, the stairs); else he jumps
    if (view_.level().startRoom() != drawnRoom_ && char_.charid == 0) {
        if ((getTileAtChar() == 0x11 || getTileBehindChar() == 0x11 || getTileInfrontofChar(1) == 0x11) &&
            levelDoorOpen()) {
            char_.x = int16_t(columnLeft(tileCol_ - 1) + 0x1e);
            char_.direction = -1;
            seqtblOffsetChar(0x46);
            return;
        }
    }
    if (ctrlForward_ == 0)
        jumpUp();
    else
        standingJump();
}

void Play::downPressed()
{
    // OVL1 038850: climb down from the edge, step back to it, or crouch
    ctrlDown_ = 1;
    if (!tileIsOpen(getTileInfrontofChar(1)) || distanceToEdgeWeight() > 2) {
        const uint8_t behind = getTileBehindChar();
        const int behindModifier = currModifier_;
        if (tileIsOpen(behind) && distanceToEdgeWeight() >= 8) {
            const uint8_t here = getTileAtChar();
            if (canGrabTiles(currModifier_ & 0xff, behindModifier, here, behind) &&
                !(char_.direction != 0 && getTileAtChar() == 4 && (currModifier_ & 0xfffc) < 0x18)) {
                const int d = distanceToEdgeWeight();
                char_.x = int16_t(charDxForward(char_.direction == 0 ? d - 0x17 : d - 0x13));
                seqtblOffsetChar(0x44);
                return;
            }
        }
        crouch();
        return;
    }
    char_.x = int16_t(charDxForward(10));
    loadFramDetCol();
}

void Play::crouch()
{
    // OVL1 0389ee (the flame near its body lies into it: 3763:000a)
    int seq = char_.charid == 1 ? flameCrouch() : -1;
    seqtblOffsetChar(seq == -1 ? 0x32 : seq);
    ctrlDown_ = int8_t(releaseArrows());
}

void Play::backPressed()
{
    // OVL1 038a1a: turn round (against a gate in front, a step away
    // first). The temple's and the final level's 0376a8: with their tiles
    ctrlBackward_ = int8_t(releaseArrows());
    char_.repeat = 1;
    const int distance = distanceToEdgeWeight();
    if (getTileInfrontofChar(1) == 4 && gateStops()) {
        int limit = 4;
        if (view_.level().area() == Area::Caverns)
            limit = 7;
        else if (drawnRoom_ == 9 && view_.level().number() == 8)
            limit = -100;
        if (distance < limit)
            char_.x = int16_t(charDxForward(distance - limit));
    }
    // (3763:0078: in the temple and the final level, not in level 14's
    // rooms 1 and 2, his turns counted)
    const Area area = view_.level().area();
    if (area == Area::Temple ||
        (area == Area::Final && !(number_ == 14 && (char_.room == 1 || char_.room == 2))))
        turnCount();
    if (char_.seqStarted != 0x47)
        seqtblOffsetChar(5);
}

void Play::forwardPressed()
{
    // OVL1 038ab0: start running, or a careful step near a wall
    const int distance = edgeDistance();
    if (edgeType_ == 1 && distance < 0x12) {
        if (ctrlForward_ < 0)
            safeStep(0);
    } else {
        seqtblOffsetChar(1);
    }
    ctrlForward_ = int8_t(releaseArrows());
}

int Play::safeStep(int steps)
{
    // OVL1 038b5c: careful steps up to the edge (DS:0174 on meanwhile)
    safeStepping_ = true;
    ctrlForward_ = 1;
    ctrlShift_ = 1;
    if (steps == 0)
        steps = edgeDistance();
    if (edgeType_ == 1)
        --steps;
    int seq = 0x2a;
    if (steps < 1) {
        if (char_.repeat != 0 && (edgeType_ != 1 || currTile_ == 0xc || currTile_ == 0xd)) {
            char_.repeat = 0;
            seq = 0x2c;
        }
    } else {
        char_.repeat = 1;
        if (steps < 0x1c) {
            seq = steps == 1 ? -1 : steps / 2 + 0x1c;
            if (steps % 2 != 0)
                char_.x = int16_t(charDxForward(1));
        }
    }
    if (seq != -1)
        seqtblOffsetChar(seq);
    safeStepping_ = false;
    return steps;
}

int Play::edgeDistance()
{
    // OVL1 03aa54: how far Char can walk (DS:13e8: 1 a wall, 0 an edge, 2
    // nothing near)
    determineCol();
    loadFrameToObj();
    setCharCollision();
    uint8_t type = getTileAtChar();
    int at = wallType(type) != 0 ? wallDistance(char_.currCol, char_.room, type) : -1;
    if (at < 0) {
        if (type != 0x18) {
            const int col = char_.currCol + frontDir();
            type = getTileInfrontofChar(1);
            at = wallType(type) != 0 ? wallDistance(col, char_.room, type) : -1;
            if (at < 0) {
                if ((tileIsOpen(type) || tileIsLoose(type) || type == 0x1e) && type != 0x18) {
                    edgeType_ = 0;
                    return distanceToEdgeWeight();
                }
                if (type == 6 || type == 0x16 || type == 2 || type == 0x22) {
                    const int d = distanceToEdgeWeight();
                    if (d != 0) {
                        edgeType_ = 0;
                        return d - 1;
                    }
                    edgeType_ = 2;
                    return 0x1c;
                }
                if (type != 0x18) {
                    edgeType_ = 2;
                    return 0x1c;
                }
            }
        }
        if (at < 0) {
            if (char_.direction == -1) {
                const int d = distanceToEdgeWeight();
                return char_.currCol == tileCol_ ? d - 0xf : d + 0x11;
            }
            edgeType_ = 2;
            return 0x1c;
        }
    }
    if (at < 0x20) {
        edgeType_ = 1;
        return at;
    }
    edgeType_ = 2;
    return 0x1c;
}

int Play::wallDistance(int col, int room, uint8_t type)
{
    // OVL1 03af4a: from Char's side to the wall of that tile (-1: none, or
    // a gate open enough)
    if (type == 4 && !gateStops())
        return -1;
    const int x = roomX(columnLeft(col) + 0xe, room);
    collisionX_ = x;
    const int kind = wallType(type);
    if (kind == 0)
        return -1;
    if (char_.direction == 0)
        return program_->signedByte(0x0d48 + kind) - collRight_ + x;
    return program_->signedByte(0x0d52 + kind) - x + collLeft_ - 0x1f;
}

bool Play::canGrabTiles(int frontModifier, int aboveModifier, uint8_t front, uint8_t above) const
{
    // 12dc:146e: a ledge to hang from: nothing at `above`, a floor that
    // holds at `front`
    const Level& level = view_.level();
    if (!tileIsOpen(above))
        return false;
    if (level.area() == Area::Desert && (aboveModifier & 0x80) != 0)
        return false;
    if ((front == 0xb || front == 0xf) && (frontModifier & 0xf) != 0)
        return false;
    if (!tileIsFloor(front))
        return false;
    if (front == 4 && frontModifier == 0 && char_.direction == -1)
        return false;
    if (level.area() == Area::Rooftops && char_.room == 0xf && char_.currRow != 0)
        return false;
    return true;
}

void Play::jumpUp()
{
    // OVL1 038e44: up to the ledge in front, the one behind, or just up
    // (a temple's sliding wall within 0x20 of him: straight up)
    ctrlUp_ = int8_t(releaseArrows());
    uint8_t above = getTileAboveChar();
    int aboveModifier = currModifier_;
    uint8_t front = getTileFrontAboveChar();
    int frontModifier = currModifier_ & 0xff;
    if (front == 4)
        frontModifier = 200;
    int wall = wallNearChar();
    if (wall != 0 && std::abs(wall - char_.x) > 0x20)
        wall = 0;
    if (wall != 0) {
        jumpStraight();
        return;
    }
    if (canGrabTiles(frontModifier, aboveModifier, front, above)) {
        jumpHang(false);
        return;
    }
    above = getTileBehindAboveChar();
    aboveModifier = currModifier_;
    front = getTileAboveChar();
    frontModifier = currModifier_ & 0xff;
    if (front == 4)
        frontModifier = 200;
    if (canGrabTiles(frontModifier, aboveModifier, front, above)) {
        jumpBackHang();
        return;
    }
    jumpStraight();
}

void Play::jumpBackHang()
{
    // OVL1 038f08
    const int distance = distanceToEdgeWeight();
    if (distance < 0x10) {
        jumpStraight();
        return;
    }
    if (!tileIsOpen(getTileBehindChar())) {
        char_.x = int16_t(charDxForward(distance - 0x20));
        loadFramDetCol();
        jumpHang(true);
        return;
    }
    // 038f5a
    char_.x = int16_t(charDxForward(distanceToEdgeWeight() - 0x18));
    seqtblOffsetChar(0x10);
}

void Play::jumpHang(bool back)
{
    // OVL1 039300
    int distance = distanceToEdgeWeight();
    if (back && distance == 0x20)
        distance = 0;
    if (distance < 4) {
        const int edge = edgeDistance();
        if (edge < 4 && edgeType_ != 1) {
            char_.x = int16_t(charDxForward(distance));
            seqtblOffsetChar(8);
            return;
        }
    }
    char_.x = int16_t(charDxForward(distance - (char_.direction == -1 ? 7 : 9)));
    seqtblOffsetChar(0x18);
}

void Play::jumpStraight()
{
    // OVL1 038f7a: up, into the ceiling (14) or with nothing above (28)
    ctrlUp_ = int8_t(releaseArrows());
    const int edge = edgeDistance();
    if (edge < 4 && edgeType_ == 1)
        char_.x = int16_t(charDxForward(edge - 6));
    const int col = xToCol(dxWeight() - 6 + 0xe);
    const uint8_t above = getTile(char_.room, col, char_.currRow - 1);
    const Level& level = view_.level();
    const Area area = level.area();
    const int room = char_.room;
    const int row = char_.currRow, c = char_.currCol;
    bool ceiling = !tileIsOpen(above) && !(area == Area::Rooftops && room == 0xf);
    if (ceiling && room == 7 && area == Area::Final && !(row == 2 && (c == 2 || c == 6)))
        ceiling = false;
    if (ceiling && room == 8 && area == Area::Final && !(row == 2 && c != 3 && c != 4))
        ceiling = false;
    seqtblOffsetChar(ceiling ? 0xe : 0x1c);
}

void Play::controlHanging()
{
    // OVL1 03904a (the rooftops' 3c80:0082: with their tiles)
    if (char_.alive < 0) {
        if (grabTimer_ == 0 && ctrlUp_ != 0) {
            climbUp();
            return;
        }
        if (ctrlShift_ == 0 || char_.special == 0xb) {
            char_.special = 0;
        } else {
            const uint8_t here = getTileAtChar();
            if ((char_.action != 6 && tileIsWallLike(here)) || (char_.direction == -1 && here == 4) ||
                (view_.level().area() == Area::Rooftops && char_.room == 0xf)) {
                seqtblOffsetChar(0x19);
                return;
            }
            if (!tileIsOpen(getTileAboveChar()))
                return;
            // (the rooftops' 2bda:0ae2: he keeps hanging from the ship)
            if (hangsOnShip())
                return;
        }
    }
    hangRelease();
}

void Play::climbUp()
{
    // OVL1 0390f0 (the rooftops' 3c80:0082: with their tiles)
    int seq = 10;
    if (view_.level().number() == 5 && char_.room == 10 && char_.sword != -1) {
        seq = 0xec;
        char_.sword = -1;
        sound(0x13);
    }
    ctrlShift_ = ctrlUp_ = int8_t(releaseArrows());
    const uint8_t above = getTileAboveChar();
    if (char_.charid != 1 && above == 4 && char_.direction == -1 && (currModifier_ & 0xfffc) <= 0x17)
        seq = 0x49;
    else if (view_.level().area() == Area::Temple && wallAt(0))
        seq = 0x49;   // (a sliding wall over the ledge)
    else if (hangsOnShip())
        seq = 0x3b;   // (2bda:0ae2: up onto the ship's deck, and the level ends)
    seqtblOffsetChar(seq);
    if (char_.direction == 0 || view_.level().area() != Area::Caverns)
        char_.x = int16_t(charDxForward(-2));
}

void Play::hangRelease()
{
    // OVL1 039196: let go
    ctrlDown_ = int8_t(releaseArrows());
    const uint8_t behind = getTileBehindChar();
    const uint8_t here = getTileAtChar();
    int seq;
    int delta = 0;
    if (tileIsOpen(behind) && tileIsOpen(here)) {
        seq = sequenceGoesBack() ? 99 : 0x17;
    } else {
        bool hereSolid = isSolidFloor(here);
        bool behindSolid = isSolidFloor(behind);
        if (!hereSolid && !behindSolid) {
            if (tileIsFloor(behind) && tileIsWallLike(here))
                behindSolid = true;
            else if (tileIsFloor(here) && tileIsWallLike(behind))
                hereSolid = true;
        }
        if (tileIsWallLike(here)) {
            delta = -0xe;
            seq = behindSolid ? 0xb : 0x17;
        } else if (!hereSolid && behindSolid) {
            delta = -8;
            seq = 0xb;
        } else if (hereSolid && !behindSolid) {
            delta = 6;
            seq = 0xb;
        } else {
            seq = hereSolid && behindSolid ? 0xb : 0x17;
        }
    }
    if (delta != 0)
        char_.x = int16_t(charDxForward(delta));
    seqtblOffsetChar(seq);
}

bool Play::sequenceGoesBack()
{
    // OVL1 0392b6: whether the sequence's next frame is not after this one
    // (its place in the sequence is kept; its frame is not)
    const uint16_t started = char_.seqStarted, pos = char_.seqPos, id = char_.seqId;
    const int frame = char_.frame;
    playSeq();
    char_.seqStarted = started;
    char_.seqPos = pos;
    char_.seqId = id;
    return frame >= char_.frame;
}

bool Play::isSolidFloor(uint8_t type)
{
    // 1790:2878
    return tileIsFloor(type) && !tileIsLoose(type) && type != 6 && type != 0x22;
}

} // namespace pop2dos
