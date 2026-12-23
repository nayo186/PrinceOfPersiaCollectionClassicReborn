// Falling, landing and grabbing a ledge (see play.h). The sounds, the
// traps and the areas' own tiles come with them: where the original calls
// their code, a comment says so.

#include "core/pop2dos/play.h"

namespace pop2dos {

void Play::checkAction()
{
    // 1b52:06f2: after the frame, by Char's action
    const int action = char_.action;
    if (char_.charid == 7 || char_.charid == 8 || action == 9) {
        if (char_.fallY == 0)
            return;
        doFall();
        return;
    }
    switch (action) {
    case 2:
    case 6:
        return;
    case 3:
        if (char_.frame >= 0x66 && char_.frame < 0x6a)
            checkGrab();
        return;
    case 4:
        doFall();
        return;
    case 5:
        if (char_.frame != 0x6d)
            return;
        checkOnFloor();
        return;
    default:
        checkOnFloor();
        return;
    }
}

void Play::doFall()
{
    // OVL1 037c56: falling fast the prince screams (1dee:0030) and a guard
    // too (deep, it dies: 12dc:0dc4)
    if (isScreaming_ == 0 && char_.fallY > 0x1e) {
        if (char_.charid == 0) {
            // 1dee:0030: not on the rooftops in the harbour (the water)
            if (view_.level().area() != Area::Rooftops ||
                (char_.room != 0x13 && char_.room != 0x10 && char_.room != 0xf))
                sound(1);
            isScreaming_ = 1;
        } else if (char_.charid == 2) {
            sound(0x19);
            if (char_.currRow > 5)
                fallenOut();
        }
    }
    if (char_.y < char_.currRow * 0x3f + 0x38) {
        checkGrab();
        if ((char_.charid == 7 || char_.charid == 8) && char_.fallY != 0)
            char_.currRow = int8_t(yToRow(char_.y));
        return;
    }
    uint8_t type = getTileAtChar();
    if (tileIsWallLike(type))
        type = inWall();
    if (tileIsOpen(type)) {
        ++char_.currRow;
        return;
    }
    if (type != 0xb && type != 0xf && type != 0x1a) {
        land();
        return;
    }
    // On a floor that gives way, which falls with him (OVL1 037c56)
    if (type == 0xb)
        shakeLoose(char_.fallY);
    else if (type == 0xf)
        ruinsFloorFalls();
    else
        templeFloorKnocked();
    if ((char_.fallY > 0x20 || char_.slot != 10) && char_.charid != 1)
        takeHp(100);
    char_.fallY = int8_t(char_.fallY / 2);
    char_.y = int16_t(rowFloor(char_.currRow) - 7);
    if (pendingSound_ == 1)
        pendingSound_ = -1;
    stopSound(1);
    isScreaming_ = 0;
}

void Play::land()
{
    // OVL1 037db0: on his feet, hurt or dead, by how fast he fell (the
    // sounds come with them; landing on tiles 23 and 24: 3bda:0754, with
    // the traps)
    isScreaming_ = 0;
    setCharY();
    bool dies = false;
    bool dead = false;
    int seq;
    int landSound = -1;
    const bool pit = getTileAtChar() == 0x17 || currTile_ == 0x18;
    if (!pit) {
        const int distance = distanceToEdgeWeight();
        const uint8_t front = getTileInfrontofChar(1);
        if (char_.charid != 7 && char_.charid != 8 && (tileIsOpen(front) || tileIsLoose(front)) && distance < 0xb)
            char_.x = int16_t(charDxForward(distance - 0xd));
        if (char_.alive >= 0)
            dies = true;
    }
    if (pit) {
        // (3bda:0754: in a pit he sinks)
        if (view_.level().area() == Area::Caverns)
            pitSinks();
        return;
    }
    if (char_.fallY < 0x16 || char_.charid == 1) {
        if ((char_.charid < 2 && char_.sword != 1) || char_.charid == 6 || char_.charid == 1) {
            seq = 0x11;
        } else {
            seq = char_.seqStarted == 0xba ? 0xbb : 0x3f;
            char_.sword = 1;
        }
        landSound = char_.charid == 4 ? 0x4c : 0x11;
    } else if (char_.fallY < 0x21 && char_.slot == 10) {
        if (!takeHp(1) &&
            !(char_.room == 0xb && view_.level().area() == Area::Rooftops && char_.currRow >= 3)) {
            seq = 0x14;
            landSound = 0x10;
        } else {
            takeHp(100);
            dead = true;
            seq = 0x16;
        }
    } else {
        dies = true;
        seq = 0x16;
    }
    if (dies) {
        takeHp(100);
        dead = true;
    }
    if (dead) {
        // (charid 4: 3e49:1166 and sequence 0x70, with the others)
        seq = 0x16;
        landSound = 0;
        if (char_.charid == 0 || char_.charid == 1)
            deathKind_ = 3;   // (12dc:0794)
        deadBodyPlace();
    }
    if (char_.charid == 7 || char_.charid == 8) {
        char_.x = int16_t(charDxForward(6));
        seq = 0x9b;
    }
    seqtblOffsetChar(seq);
    playSeq();
    char_.fallY = 0;
    if (landSound != -1) {
        sound(landSound);
        if (char_.charid == 0)
            isLooseShaken_ = true;   // the guards hear him (DS:6140)
    }
}

void Play::deadBodyPlace()
{
    // OVL1 037fa2: the body away from an edge
    const int distance = distanceToEdgeWeight();
    uint8_t type;
    if (distance < 0x14)
        type = getTileInfrontofChar(1);
    else if (distance < 0x15)
        type = 1;
    else
        type = getTileBehindChar();
    int kind = tileIsOpen(type) ? 1 : (type == 0xb || type == 0x1a || type == 0xf) ? 2 : 0;
    if (kind == 0)
        return;
    char_.x = int16_t(charDxForward(distance - 0x14));
    if (kind == 2 && char_.currRow > 2) {
        const int sign = distance - 0x14 < 0 ? -1 : 1;
        char_.x = int16_t(charDxForward(sign * 0x12));
        if (type == 0x1a)
            char_.x = int16_t(charDxForward(sign * 9));
    }
}

void Play::checkOnFloor()
{
    // 12dc:09f8: nothing under his feet (not on the rooftops while he
    // climbs onto the ship, 2bda:0aa0)
    if ((frameFlags_ & 0x40) == 0 || char_.charid == 10)
        return;
    uint8_t type = getTileAtChar();
    if (tileIsWallLike(type) &&
        (type != 7 || ((char_.frame < 0xf6 || char_.frame > 0x105) && char_.charid != 0xb)))
        type = inWall();
    if (tileIsOpen(type) || (type == 0x1e && (currModifier_ & 0xf) < 2)) {
        if (view_.level().area() == Area::Rooftops && char_.room == 0x13 && char_.seqStarted == 0x3b)
            return;
        if (view_.level().area() == Area::Temple && wallAt(0x10))
            return;   // (3c9e:0630: on a sliding wall)
        if (char_.charid == 0xb) {
            char_.x = int16_t(charDxForward(distanceToEdgeWeight() - 0x2a));
            return;
        }
        startFall();
    }
}

void Play::startFall()
{
    // 12dc:0aaa: begins to fall, by the frame he was in (the shadow's
    // 3763:0142 and the desert's 3c59:01fe: with them)
    const int frame = char_.frame;
    bool fromEdge = false;
    int seq = -1;
    ++char_.currRow;
    if (char_.sword == 1)
        char_.sword = 0;
    if (char_.charid == 0 && view_.level().number() == 5 && char_.room == 10 &&
        ((char_.direction == 0 && ctrlForward_ != 0) || (char_.direction == -1 && ctrlBackward_ != 0))) {
        seq = 0xc6;
        fromEdge = true;
    }
    if (seq == -1) {
        if (frame == 0x51) {
            seq = 7;
            char_.y = int16_t(char_.y + 0xc);
        } else if (frame == 9) {
            seq = 7;
        } else if (frame == 0xd) {
            seq = 0x13;
        } else if (frame == 0x1a) {
            seq = 0x12;
            fromEdge = true;
        } else if (frame == 0x2c) {
            seq = 0x15;
            fromEdge = true;
        } else {
            fromEdge = true;
            if (frame >= 0x51 && frame <= 0x55) {
                seq = 0x13;
            } else if (frame >= 0x96 && frame <= 0xb3) {
                if (char_.charid == 0) {
                    seq = frame == 0x99 || char_.seqStarted == 0x38 ? 0x5f : 0x51;
                } else {
                    const int s = char_.seqStarted;
                    seq = s == 0x56 || s == 0x43 || s == 0x6c ? 0x53 : 0x52;
                }
            } else if (char_.charid == 2 && char_.seqStarted == 100) {
                seq = 0xba;
            } else {
                seq = 7;
            }
        }
    }
    if (fromEdge) {
        bool near = tileIsWallLike(getTileInfrontofChar(1)) || tileIsWallLike(getTileBehindChar()) ||
                    !tileIsOpen(getTileAboveChar()) || !tileIsOpen(getTileFrontAboveChar()) ||
                    !tileIsOpen(getTileBehindAboveChar());
        if (near) {
            const int distance = distanceToEdgeWeight();
            if (distance < 8)
                char_.x = int16_t(charDxForward(distance - 0xb));
            else if (distance > 0x18)
                char_.x = int16_t(charDxForward(distance - 0x15));
            if (!tileIsOpen(getTileAboveChar()) || !tileIsOpen(getTileFrontAboveChar())) {
                const int top = char_.currRow * 0x3f + 1;
                if (char_.y < top)
                    char_.y = int16_t(top);
            }
        }
    }
    if (view_.level().area() == Area::Desert) {
        // (into the sea: the spots of his columns sink, 2bda:09ee; dead)
        seq = 0x1b;
        stepOnSpotsFalling();
        if (char_.charid == 0 || char_.charid == 1)
            deathKind_ = 8;   // (12dc:0794)
    } else if (char_.charid == 0 && featherFall_ != 0 && char_.seqStarted != 0xe4)
        seq = 0xe4;
    seqtblOffsetChar(seq);
    playSeq();
    loadFramDetCol();
    if (tileIsWallLike(getTileAtChar())) {
        inWall();
        return;
    }
    if (tileIsWallLike(getTileInfrontofChar(1))) {
        if (frame == 0x2c && distanceToEdgeWeight() < 0xe) {
            seqtblOffsetChar(0x72);
            playSeq();
        } else {
            char_.x = int16_t(charDxForward(-2));
        }
        loadFramDetCol();
    }
}

void Play::checkGrab()
{
    // 12dc:0e28: Shift held while falling past a ledge: hang from it (the
    // sound comes with them)
    if (ctrlShift_ == 0 || char_.fallY >= 0x20 || char_.alive >= 0 ||
        char_.currRow * 0x3f + 0x38 > char_.y + 0x19)
        return;
    const int16_t x = char_.x;
    char_.x = int16_t(charDxForward(-16));
    loadFramDetCol();
    if (!canGrab()) {
        char_.x = x;
        return;
    }
    const int distance = distanceToEdgeWeight();
    char_.x = int16_t(charDxForward(distance + 4 - (char_.direction == -1 ? 7 : 9)));
    setCharY();
    char_.fallY = 0;
    seqtblOffsetChar(0xf);
    playSeq();
    sound(0xb);
    grabTimer_ = 0xc;
    isScreaming_ = 0;
}

bool Play::canGrab()
{
    // 12dc:0ecc: a ledge in front; on the rooftops also (2bda:0aba) the
    // ship's stern in the harbour (room 19, left of x 0xd0) while it has
    // sailed less than 32 pixels (its modifier, DS:37e8)
    const uint8_t above = getTileAboveChar();
    const int aboveModifier = currModifier_;
    const uint8_t front = getTileFrontAboveChar();
    if (canGrabTiles(currModifier_ & 0xff, aboveModifier, front, above))
        return true;
    return view_.level().area() == Area::Rooftops && char_.room == 0x13 && char_.currRow < 3 && char_.x < 0xd0 &&
           view_.level().modifier(0x13, 0).low < 0x20;
}

bool Play::hangsOnShip() const
{
    // 2bda:0ae2: in the harbour (room 19), left of x 0xd0, hanging (actions
    // 2 and 6, or frame 0x50)
    return view_.level().area() == Area::Rooftops && char_.room == 0x13 && char_.x < 0xd0 &&
           (char_.action == 2 || char_.action == 6 || char_.frame == 0x50);
}

uint8_t Play::inWall()
{
    // 12dc:0f10: out of a wall he is in
    if (char_.special != 4 && char_.charid != 0xb &&
        !(char_.room == 3 && view_.level().area() == Area::Final && char_.currCol < 0)) {
        int distance = distanceToEdgeWeight();
        const uint8_t front = getTileInfrontofChar(1);
        if (distance < 0xb && !tileIsWallLike(front))
            distance += 0xb;
        else
            distance -= 0x20;
        char_.x = int16_t(charDxForward(distance));
        loadFramDetCol();
    }
    return getTileAtChar();
}

} // namespace pop2dos
