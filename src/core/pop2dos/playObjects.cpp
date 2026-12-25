// The things of the level that move (see play.h): the tiles being animated
// (gates, buttons, the level door, loose floors, potions' bubbles, torches'
// flames; 1b52:0006) and the floors falling (1b52:1a52), with their
// sounds. The areas' own things (the desert's gates, the caverns' and
// temple's special tiles...) live in the areas' overlays and come with them.

#include "core/pop2dos/play.h"

#include <algorithm>

namespace pop2dos {

namespace {
// The program's tables (DS): a gate's step by its state (0776: 0-1 going
// down slowly, 2-3 going up) and when it drops (076c, by its state 4-8),
// the level door's steps when it shuts (0764), a falling floor's picture
// height and width by its kind (0810, 082a)
constexpr int kGateStep = 0x776;
constexpr int kGateDrop = 0x76c;
constexpr int kDoorDrop = 0x764;
constexpr int kMobHeight = 0x810;
constexpr int kMobWidth = 0x82a;
// The buttons' links (DS:3e78, part of the level): 5 bytes each, its room,
// its tile, a timer, a byte and the next link (0xfd: the last)
constexpr int kLinks = 0x3e78;
} // namespace

int Play::random(int n)
{
    // 2f2e:008c: from 0 to n, with the C library's generator
    seed_ = seed_ * 0x343fd + 0x269ec3;
    return int(((seed_ >> 16) & 0xffff) % uint32_t(n + 1));
}

Play::Trob* Play::findTrob(int tilepos, int room)
{
    // 1b52:2598
    for (Trob& trob : trobs_)
        if (trob.tilepos == tilepos && trob.room == room)
            return &trob;
    return nullptr;
}

void Play::addTrob(uint8_t type, int8_t state, int tilepos, int room)
{
    // 1b52:1414: a tile to animate (up to 20), or a new state for it
    if (Trob* trob = findTrob(tilepos, room)) {
        trob->state = state;
        return;
    }
    if (trobs_.size() < 20)
        trobs_.push_back({int8_t(tilepos), uint8_t(room), state, type});
}

bool Play::nthTrob(int n, uint8_t type) const
{
    // 1b52:25d6: whether there are n tiles of that kind moving
    int count = 0;
    for (const Trob& trob : trobs_)
        if (trob.type == type && trob.state != -1 && ++count == n)
            return true;
    return false;
}

bool Play::trobVisible() const
{
    // 1b52:2620: the tile is in the room shown (or shows in it: the last
    // column of the room on the left, the first row of the one below)
    return tileVisible(trob_.tilepos, trob_.room);
}

bool Play::tileVisible(int tile, int room) const
{
    // 1b52:2620
    return room == drawnRoom_ || (room == roomL_ && tile % 10 == 9) || (room == roomB_ && tile < 10) ||
           (room == roomBL_ && tile == 9);
}

void Play::addRoomTrobs()
{
    // 1000:0b78: entering a room, its potions and torches (and the areas'
    // things) start moving; also those of the last column of the room on
    // the left and the first row of the one below
    Level& level = view_.level();
    auto look = [&](int room, int tile, bool ownRoom) {
        const uint8_t type = level.tile(room, tile);
        switch (type) {
        case 2:      // 2047:0226: bloody spikes are shown
            spikesEntered(tile, room);
            break;
        case 0xa:    // 1b52:1160: a potion, its bubbles from a random step
            if (ownRoom) {
                const uint16_t low = level.modifier(room, tile).low;
                level.setModifier(room, tile, uint16_t((low & 0xffe0) | (random(0x1a) + 1)));
                addTrob(0xa, 1, tile, room);
            }
            break;
        case 0x13:
        case 0x20: { // 1b52:13c0: a torch, its flame from a random picture
            const uint16_t low = level.modifier(room, tile).low;
            const int pictures = level.area() == Area::Caverns ? 8 : 3;
            level.setModifier(room, tile, uint16_t((low & 0xff00) | random(pictures)));
            addTrob(0x13, 1, tile, room);
            break;
        }
        case 0x1c: case 0x1d: case 0x1f: case 0x25: case 0x26: case 0x27: case 0x28: case 0x2b:
            addTrob(type, 1, tile, room);
            break;
        case 0x2c:   // 2fcd:0742: a plank of the level 5 bridge
            plankTrob(tile, room);
            break;
        case 0x17:   // 2bda:0a54: a caverns' pit bubbles
            if (ownRoom && level.area() == Area::Caverns)
                pitEntered(tile, room);
            break;
        case 0x1e:   // 2bda:0a18: the desert's sand spots rise
            if (level.area() == Area::Desert)
                sandSpot(3, tile, room);
            break;
        default:
            // (3d56:01a2 / 03d4: the final level's crystals in rooms 6-8,
            // bit 12 of their modifier, sparkle)
            if (level.area() == Area::Final && room >= 6 && room <= 8 &&
                (level.modifier(room, tile).low & 0x1000) != 0)
                sparkleTrob(tile, room);
            break;
        }
    };
    for (int tile = 0; tile < 30; ++tile)
        look(drawnRoom_, tile, true);
    if (roomL_ != 0)
        for (int row = 0; row < 3; ++row)
            look(roomL_, row * 10 + 9, false);
    if (roomB_ != 0)
        for (int tile = 0; tile < 10; ++tile)
            look(roomB_, tile, false);
}

void Play::animateTiles()
{
    // 1b52:0006: each tile one step; those that stopped leave the list
    bool stopped = false;
    for (size_t i = 0; i < trobs_.size(); ++i) {
        trob_ = trobs_[i];
        animateTile(int(i));
        trobs_[i].state = trob_.state;
        if (trob_.state < 0)
            stopped = true;
    }
    if (stopped)
        trobs_.erase(std::remove_if(trobs_.begin(), trobs_.end(), [](const Trob& trob) { return trob.state < 0; }), trobs_.end());
}

void Play::animateTile(int index)
{
    // 1b52:0096: by its kind, with its modifier (DS:5cf0), written back
    Level& level = view_.level();
    modifier_ = level.modifier(trob_.room, trob_.tilepos).low;
    trobKind_ = level.tile(trob_.room, trob_.tilepos);
    switch (trob_.type) {
    case 4:
        if (level.area() != Area::Desert)
            animateGate();
        else
            animateDesertDoor();
        break;
    case 5:
    case 6:
    case 0x22:
        animateButton();
        break;
    case 0xa:
        animatePotion();
        break;
    case 0xb:
        animateLoose();
        break;
    case 0x11:
        animateLevelDoor();
        break;
    case 0x13:
    case 0x20:
        animateTorch(index);
        break;
    case 0x26:
        if (view_.level().area() == Area::Rooftops)
            animateShip();
        break;   // (the other areas' own: their overlays)
    case 0x27:
        if (view_.level().area() == Area::Rooftops)
            animateWindow();
        break;   // (the other areas' own: their overlays)
    case 0x1b:
        animateHatch();
        break;
    case 0x1c: case 0x1d:
        if (level.area() == Area::Desert)
            animateWaves();
        break;   // (the other areas': their overlays)
    case 0x1e:
        if (level.area() == Area::Desert)
            animateSpot();
        break;
    case 0xd:
        if (level.area() == Area::Ruins || level.area() == Area::Temple)
            animateBlades();
        break;
    case 0x24:
        if (level.area() == Area::Caverns)
            animateDartHole();
        break;
    case 0x17:
        if (level.area() == Area::Caverns)
            animatePit();
        break;
    case 0x1f:   // 2bda:15a2: the final level's
        if (level.area() == Area::Final)
            animateGlint();
        break;
    case 0x28:   // 2bda:162a
        if (level.area() == Area::Final)
            animateBlink();
        break;
    case 0x29: case 0x2a:   // 2bda:17ac, 19b4
        if (level.area() == Area::Final)
            animateSparkle();
        break;
    case 0x25:
        break;   // (the areas' own tiles: their overlays)
    case 0x2b:
        templeFlame();
        break;
    case 0x2c:
        animatePlank();
        break;
    default:
        trob_.state = -1;
        break;
    }
    level.setModifier(trob_.room, trob_.tilepos, modifier_);
}

void Play::animateGate()
{
    // 1b52:0910: a gate going up or down (its modifier's low byte: how far
    // open, 0 shut, 0xff open for good)
    const bool caverns = view_.level().area() == Area::Caverns;
    int open = modifier_ & 0xff;
    int state = trob_.state;
    if (state < 0)
        return;
    if (state < 4) {
        if (open == 0xff) {
            gateStopped(open);
        } else {
            open += program_->signedByte(kGateStep + state);
            if (state == 0 || state == 1) {
                if (open < 1) {
                    open = 0;
                    gateStopped(0);
                    gateOverKid();
                } else if (open < 200) {
                    objectSound(caverns ? 7 : 4);
                    trob_.state = 1;
                    if (caverns)
                        open = cavernGateHeld(open);
                } else if (number_ == 5 && trob_.room == 7) {
                    open -= program_->signedByte(kGateStep + state);
                }
            } else if (open < 200) {
                if (caverns)
                    objectSound(7);
                else if (open % 8 == 0)
                    objectSound(4);
            } else if (state > 2) {
                open = 0xff;
                gateStopped(open);
            } else {
                // (1b52:0388: drawn again)
                open = 0xfa;
                trob_.state = 0;
                objectSound(caverns ? 8 : 5);
            }
        }
    } else {
        if (state < 8)
            trob_.state = int8_t(++state);
        open -= program_->signedByte(kGateDrop + state);
        if (open < 1) {
            int row = 0, col = 0;
            if (caverns) {
                row = trob_.tilepos / 10;
                col = trob_.tilepos % 10;
                if (trob_.room != kid_.room) {
                    if (trob_.room == roomL_)
                        col -= 10;
                    else if (trob_.room == roomR_)
                        col += 10;
                }
            }
            if (caverns && kid_.seqStarted == 0x76 && row == kid_.currRow &&
                (col == kid_.currCol || kid_.currCol - col == 1)) {
                open = 0x24;
                objectSound(9);
            } else {
                open = 0;
                gateOverKid();
                // (1b52:0b9c: a guard under it, with the guards)
                objectSound(caverns ? 9 : 0xf);
            }
            trob_.state = -1;
        }
    }
    modifier_ = uint16_t((modifier_ & 0xff00) | (open & 0xff));
}

void Play::gateStopped(int open)
{
    // 1b52:0ae8: the gate stops; shut on the prince hanging under it, he
    // lets go
    trob_.state = -1;
    objectSound(view_.level().area() == Area(3) ? 8 : 6);
    char_ = kid_;
    const int above = rowLine(char_.currRow - 1) + char_.currCol;
    if (trob_.tilepos == above && char_.direction == -1 && char_.action == 2 && open == 0) {
        seqtblOffsetChar(0x2f);
        kid_ = char_;
    }
}

int Play::cavernGateHeld(int open)
{
    // OVL4 03c8ae: in the caverns the prince can hold a gate up
    int tile = rowLine(kid_.currRow) + kid_.currCol;
    if (trob_.room != kid_.room) {
        if (trob_.room == roomL_)
            tile += 10;
        else if (trob_.room == roomR_)
            tile -= 10;
        else
            tile = 30;
    }
    if (trob_.tilepos == tile || trob_.tilepos - tile == -1) {
        if (kid_.special == 3) {
            open = 0xc;
            objectSound(9);
        } else if (kid_.frame == 0x108) {
            open -= program_->signedByte(kGateStep + trob_.state) + 2;
        } else if (kid_.frame == 0x109) {
            open = 0x24;
        } else if (kid_.frame == 0x10a) {
            trob_.state = -1;
        }
    }
    return open;
}

int Play::linkTimer(int link) const
{
    // 1b52:152e
    return int8_t(view_.level().at(kLinks + link * 5 + 2));
}

void Play::setLinkTimer(int link, int timer)
{
    // 1b52:1546
    view_.level().at(kLinks + link * 5 + 2) = uint8_t(timer);
}

void Play::animateButton()
{
    // 1b52:16bc: a button pressed counts down its link's timer; at the
    // end it comes up (bit 11 of its modifier)
    if (trob_.state < 0)
        return;
    const int link = modifier_ & 0xff;
    const int timer = linkTimer(link);
    if (timer < 0x1f) {
        setLinkTimer(link, timer - 1);
        if (timer < 2) {
            trob_.state = -1;
            modifier_ = uint16_t(modifier_ & ~0x0800);
        }
    } else {
        trob_.state = -1;
    }
}

void Play::pressButton(int link, uint8_t type)
{
    // 1b52:15d4: a button pressed (the tile looked at last): its links
    // move; it stays down while its timer counts
    if (type == 0)
        type = currTile_;
    if (link == -1)
        link = currModifier_ & 0xff;
    const int timer = linkTimer(link);
    const int tile = currTilepos_;
    const uint16_t modifier = uint16_t(currModifier_ | 0x800);
    const int room = tileRoom_;
    if (timer != 0x1f) {
        setLinkTimer(link, 5);
        if (timer < 2) {
            addTrob(type, 1, tile, room);
            // (1b52:15d4: not when he lands dead on it, nor in level 13's
            // room 4)
            if (kid_.alive < 0 && !(number_ == 13 && room == 4))
                sound(3);
        }
    }
    triggerLinks(type, link);
    view_.level().setModifier(room, tile, modifier);
}

void Play::holdButton()
{
    // 1b52:16a0: someone lying on it holds it down
    setLinkTimer(currModifier_ & 0xff, 0x1f);
}

void Play::triggerLinks(uint8_t button, int link)
{
    // 1b52:10e0: each tile of the button's links
    Level& level = view_.level();
    for (int at = link; at != 0xfd && at < 255;) {
        const int room = level.at(kLinks + at * 5);
        const int tile = int8_t(level.at(kLinks + at * 5 + 1));
        if (room >= 1 && room <= level.roomCount() && tile >= 0 && tile < 30) {
            const uint8_t type = level.tile(room, tile);
            const int state = linkedTile(button, tile, room, type);
            if (state >= 0)
                addTrob(type, int8_t(state), tile, room);
        }
        at = level.at(kLinks + at * 5 + 4);
    }
}

int Play::linkedTile(uint8_t button, int tile, int room, uint8_t type)
{
    // 1b52:12cc: what a button does to a tile (its new state, -1 nothing)
    Level& level = view_.level();
    switch (type) {
    case 4:
        return gateButton(button, tile, room);
    case 0x11:
        // the level door opens (in level 8, only in its first room or
        // with the bit of DS:5cba)
        if (level.startRoom() == room || number_ != 8 || swordKind_ == 1) {
            if ((level.modifier(room, tile).low & 0xff) != 0)
                return -1;
            // its song, unless sound 11 plays or in level 13
            if (!soundPlaying(11) && number_ != 13)
                song(0x1b);
            return 1;
        }
        return -1;
    case 0x1b:   // level 5's hatch (2fcd:0786)
        return hatchButton(tile, room);
    case 0x24:   // the caverns' dart hole (3bda:04d0)
        if ((level.modifier(room, tile).low & 0x800) == 0)
            shootDart(tile, room);
        return -1;
    case 0x19:   // the temple's sliding wall (3c9e:06ee)
        wallButton(button == 5 ? 2 : 1, tile, room);
        return -1;
    default:
        return -1;
    }
}

int Play::gateButton(uint8_t button, int tile, int room)
{
    // 1b52:11a6: a gate and its button (5 opens it, 6 shuts it; 0xe is
    // the floor that fell on one)
    Level& level = view_.level();
    uint16_t modifier = level.modifier(room, tile).low;
    const int open = modifier & 0xff;
    const uint16_t high = modifier & 0xff00;
    int result = 3;
    switch (button) {
    case 5:
        if (open == 0xff)
            return -1;
        if (open < 200) {
            modifier = uint16_t(((open + 3) & 0xfc) + high);
            level.setModifier(room, tile, modifier);
            if (char_.alive < 0 && (nextRoom_ == 0 || char_.room == nextRoom_))
                return 2;
        } else {
            level.setModifier(room, tile, uint16_t(high + 0xfa));
            if (char_.alive < 0 && (nextRoom_ == 0 || char_.room == nextRoom_))
                return -1;
            level.setModifier(room, tile, uint16_t(high + 0xff));
        }
        break;
    case 6: {
        const Trob* trob = findTrob(tile, room);
        if (isDeadFrame(char_.frame) && char_.alive > 1)
            return -1;
        if (trob != nullptr)
            return trob->state == 4 ? -1 : 4;
        return open == 0 ? -1 : 4;
    }
    case 0xe:
        if (open > 199) {
            level.setModifier(room, tile, uint16_t(high + 0xff));
            return -1;
        }
        break;
    case 0x22:
        if (level.area() == Area::Caverns)
            return cavernGateButton(tile, room);
        return -1;   // (the other areas' overlays)
    default:
        return -1;
    }
    return result;
}

int Play::cavernGateButton(int tile, int room)
{
    // OVL4 03bda0: the caverns' buttons (0x22) open a shut gate and drop
    // an open one; a floor fallen on the button keeps it open
    Level& level = view_.level();
    const uint16_t modifier = level.modifier(room, tile).low;
    const int open = modifier & 0xff;
    const uint16_t high = modifier & 0xff00;
    const bool fallen = floorOnButton();
    Trob* trob = findTrob(tile, room);
    int result = -1;
    if (trob == nullptr) {
        if (open != 0xff) {
            const bool spared = char_.charid == 4 && char_.currRow != 0 && number_ == 5 &&
                                (char_.room == 10 || char_.room == 7 || char_.room == 12);
            if (open == 0 && !spared) {
                if (fallen)
                    result = 3;
                else if ((currModifier_ & 0x800) == 0)
                    result = 2;
            } else if (open != 0 && open != 0x24 && kid_.alive < 0) {
                result = 4;
            }
        }
    } else if (trob->state == 0 || trob->state == 1) {
        uint16_t held = 0;
        if (fallen) {
            held = currModifier_;
        } else {
            const uint8_t savedTile = currTile_, savedRoom = tileRoom_;
            const uint16_t savedModifier = currModifier_;
            const int8_t savedPos = currTilepos_, savedCol = tileCol_, savedRow = tileRow_;
            if (getTile(char_.room, char_.currCol, char_.currRow) == 0x22)
                held = currModifier_;
            currTile_ = savedTile;
            tileRoom_ = savedRoom;
            currModifier_ = savedModifier;
            currTilepos_ = savedPos;
            tileCol_ = savedCol;
            tileRow_ = savedRow;
        }
        if ((held & 0x800) == 0) {
            if (open > 200)
                level.setModifier(room, tile, uint16_t(high + 200));
            trob->state = 4;
        } else {
            level.setModifier(room, tile, uint16_t(high + 0xfa));
        }
    } else if (trob->state == 2 && fallen) {
        trob->state = 3;
    }
    return result;
}

bool Play::floorOnButton() const
{
    // 1b52:1f42: a falling floor of the area's kind landed on the tile
    // looked at last (1b52:19de finds them)
    const int kind = view_.level().area() == Area::Caverns ? 1 : 3;
    for (const Mob& mob : mobs_) {
        if (mob.kind != kind || mob.speed == -1)
            continue;
        const int col = mob.x < 0 ? -(-mob.x >> 5) : mob.x >> 5;
        if (mob.room == tileRoom_ && mob.row == tileRow_ && col == tileCol_ && mob.image != 0)
            return true;
    }
    return false;
}

void Play::checkPress()
{
    // 1b52:0758: Char on a button presses it; on a loose floor, it shakes
    if (char_.charid == 0xb || char_.charid == 0xa || (char_.charid == 0 && featherFall_ != 0))
        return;
    if (char_.charid == 1 && char_.seqStarted > 0x1c && char_.seqStarted < 0x2b)
        return;
    const int action = char_.action;
    const int frame = char_.frame;
    uint8_t type = 0;
    if ((frame >= 0x57 && frame <= 99) || (frame >= 0x87 && frame <= 0x8c)) {
        type = getTileAboveChar();   // hanging: the floor he holds
    } else if (action > 1 && action != 7 && action != 5 && action != 8) {
        type = 0;
    } else {
        type = getTileAboveChar();
        if (frame == 0x4f && type == 0xb) {
            shakeLoose(0);           // jumping up, his hands hit it
        } else if (frame == 0x4f && type == 0xf) {
            ruinsFloorFalls();
            return;
        } else if ((frameFlags_ & 0x40) == 0) {
            type = 0;
        } else {
            type = getTileAtChar();
        }
    }
    if (type == 5 || type == 6 || type == 0x22) {
        if (char_.alive >= 0 && char_.charid != 4) {
            holdButton();
            return;
        }
        pressButton(-1, 0);
    } else if (type == 0xb || type == 0xf) {
        isLooseShaken_ = true;
        if (type == 0xb)
            shakeLoose(0);
        else
            ruinsFloorFalls();
    }
}

void Play::shakeLoose(int8_t state)
{
    // 1b52:184e: the loose floor looked at last starts shaking
    if (char_.charid == 1 && state == 0) {
        knockLoose();
        return;
    }
    uint16_t modifier = uint16_t(currModifier_ & ~0x40);
    if (state != 0)
        modifier = uint16_t((currModifier_ & 0xffbb) | 0xb);
    view_.level().setModifier(tileRoom_, currTilepos_, modifier);
    addTrob(0xb, state, currTilepos_, tileRoom_);
    sound(0x14);
}

void Play::knockLoose()
{
    // 1b52:18b0: a loose floor knocked (from below, or by a fall): it
    // wobbles, unless it is the third knock or he is under it; then it falls
    if ((currModifier_ & 0xf) != 0)
        return;
    const int knocks = ((currModifier_ & 0x30) >> 4) + 1;
    if ((char_.currCol != tileCol_ && knocks != 3) || char_.charid == 1) {
        currModifier_ = uint16_t((currModifier_ & 0xffcf) | ((knocks | 4) << 4));
        view_.level().setModifier(tileRoom_, currTilepos_, uint16_t(currModifier_ | 0x40));
    }
    addTrob(0xb, 1, currTilepos_, tileRoom_);
    sound(0x14);
}

void Play::knockFloors()
{
    // 1e78:0e50: Char knocked the floor above (jumping up) or his own
    // (landing): its loose floors are knocked
    if (knock_ != 0) {
        knockRow(char_.currRow - (knock_ > 0 ? 1 : 0), char_.room);
        knock_ = 0;
    }
}

void Play::knockRow(int row, int room)
{
    // 1b52:191c (with DS:441e = 2, the guards')
    for (int col = 0; col < 10; ++col) {
        const uint8_t type = getTile(room, col, row);
        if (type == 0x1a)
            templeFloorKnocked();
        else if (type == 0xb)
            knockLoose();
        else if (type == 0xf)
            ruinsFloorFalls();
    }
    if (view_.level().at(0x441e) == 2)
        skeletonsShake(row, room);
}

void Play::animateLoose()
{
    // 1b52:1744: a loose floor shaking (the low 4 bits count); after 12
    // steps it falls (a falling floor, DS:6662), after 4 if only knocked
    ++modifier_;
    if (trob_.state == -1)
        return;
    if ((modifier_ & 0x40) == 0) {
        if ((modifier_ & 0xf) > 0xb) {
            const int kind = view_.level().area() == Area::Caverns ? (modifier_ & 0x80) >> 7 : 3;
            removeLoose(trob_.tilepos, trob_.room);
            modifier_ = uint16_t(kind + 3);
            Mob mob;
            mob.x = int16_t((trob_.tilepos % 10) << 5);
            mob.y = int16_t((trob_.tilepos / 10) * 0x3f + 0x42);
            mob.room = trob_.room;
            mob.speed = trob_.state;
            mob.kind = uint8_t(kind);
            mob.row = int8_t(trob_.tilepos / 10);
            if (mobs_.size() < 30)
                mobs_.push_back(mob);
            trob_.state = -1;
        }
    } else if ((modifier_ & 0xf) > 3) {
        trob_.state = -1;
        modifier_ = uint16_t((modifier_ & 0xff00) | (modifier_ & 0xb0));
    }
}

void Play::removeLoose(int tile, int room)
{
    // 1b52:17fc: the loose floor leaves its place (nothing there now)
    Level& level = view_.level();
    level.tileAt(room, tile) = 0;
    const uint16_t modifier = number_ == 5 && room == 3 ? uint16_t(0xc000)
                                                         : uint16_t((level.modifier(room, tile).low & 0x80) + 3);
    level.setModifier(room, tile, modifier);
}

void Play::animatePotion()
{
    // 1b52:088c: a potion's bubbles (5 bits: 0 to 0x1b), while it shows
    if (trobKind_ != 0xa) {
        trob_.state = -1;
        return;
    }
    if (trob_.state < 0)
        return;
    if (!trobVisible()) {
        trob_.state = -1;
        return;
    }
    const int step = (modifier_ & 0x1f) < 0x1b ? (modifier_ & 0x1f) + 1 : 0;
    modifier_ = uint16_t(step | (modifier_ & 0xffe0));
}

void Play::animateTorch(int index)
{
    // 1b52:08d0: a torch's flame, while it shows: the caverns' OVL4 03c962
    // (another of its 9 pictures), the others' OVL7 03c590 (1 or 2 after
    // 0, 0 after them)
    (void)index;   // (it chooses which torches are drawn again this frame)
    if (!trobVisible()) {
        trob_.state = -1;
        return;
    }
    const int now = modifier_ & 0xff;
    int next;
    if (view_.level().area() == Area::Caverns) {
        next = random(8);
        if (next == now && ++next > 8)
            next = 0;
    } else {
        next = now == 0 ? random(2) + 1 : 0;
    }
    modifier_ = uint16_t((modifier_ & 0xff00) + next);
}

void Play::animateWindow()
{
    // OVL2 2bda:058a: the window the prince broke as he jumped out (the
    // rooftops' first room): its modifier counts 1 to 11, one picture of
    // the glass flying apart each (31 + the count, drawn over the whole
    // room), the sound of the glass at the first
    if (modifier_ > 10) {
        trob_.state = -1;
        return;
    }
    ++modifier_;
    if (modifier_ == 1)
        sound(0x31);
}

void Play::animateShip()
{
    // OVL2 2bda:08a2: the ship in the harbour (room 19) sails away to the
    // left, a pixel a frame, from when its room is shown (1000:0b78) until
    // its modifier passes 176; its pictures move with it (2bda:0976)
    ++modifier_;
    if (modifier_ > 0xb0)
        trob_.state = -1;
}

void Play::animateLevelDoor()
{
    // 1b52:0c66: the level door going up (to 0x2a) or down (state 4 on)
    int open = modifier_ & 0xff;
    if (trob_.state >= 0) {
        if (trob_.state < 4) {
            ++open;
            if (open >= 0x2a) {
                trob_.state = -1;
                if (!(number_ == 13 && trob_.room == 4))
                    sound(8);
            } else {
                sound(7);
            }
        } else {
            trob_.state = int8_t(trob_.state + 1);
            open -= program_->signedByte(kDoorDrop + trob_.state);
            if (open < 0) {
                open = 0;
                trob_.state = -1;
                // (sound 9)
            }
        }
    }
    modifier_ = uint16_t((modifier_ & 0xff00) + (open & 0xff));
}

void Play::shutStartDoor()
{
    // 1e78:034a: starting in the level's first room (and in levels 6 and
    // 7), the door he came in by shuts behind him (1b52:170a; sound 0x2719)
    Level& level = view_.level();
    if (level.startRoom() != kid_.room && number_ != 7 && number_ != 6)
        return;
    for (int tile = 0; tile < 30; ++tile) {
        if (level.tile(kid_.room, tile) != 0x11)
            continue;
        if (level.area() != Area::Desert) {
            const uint16_t low = level.modifier(kid_.room, tile).low;
            level.setModifier(kid_.room, tile, uint16_t((low & 0xff00) | 0x2a));
            addTrob(0x11, 4, tile, kid_.room);
        }
        return;
    }
}

bool Play::levelDoorOpen() const
{
    // 1b52:0cfa: the level door looked at last is open enough to go in
    return (currModifier_ & 0xff) >= 0x2a;
}

void Play::moveMobs()
{
    // 1b52:1a52: each falling floor a step; those that are done leave
    const size_t count = mobs_.size();
    for (size_t i = 0; i < count; ++i) {
        mob_ = mobs_[i];
        mobIndex_ = i;
        switch (mob_.kind) {
        case 0:
        case 1:
        case 3:
            // 1b52:1b3c
            looseFall();
            if (mob_.speed <= 0)
                ++mob_.speed;
            mobHitsPeople();
            break;
        case 0xb:
            plankMove();
            break;
        case 4:    // 2047:048c: spikes
            spikesMove();
            break;
        case 2:    // 3bda:02ac: a caverns' dart
            if (view_.level().area() == Area::Caverns)
                dartMove();
            break;
        case 0xa:  // 3c59:0e10: a temple floor crumbling
            crumbleMove();
            break;
        case 6:    // 3c59:07d4, 027a: a temple's sliding wall
            wallMove();
            wallPushesKid();
            break;
        case 0xc:  // 3bda:1ed0: the final level's fire ball
            if (view_.level().area() == Area::Final)
                fireMove();
            break;
        default:   // (the areas' things that fall: their overlays)
            break;
        }
        mobs_[i] = mob_;
    }
    mobs_.erase(std::remove_if(mobs_.begin(), mobs_.end(), [](const Mob& mob) { return mob.speed == -1; }), mobs_.end());
}

void Play::looseFall()
{
    // 1b52:1b7c: faster and faster; on a floor it lands, else on to the
    // next row
    if (mob_.speed < 0)
        return;
    if (mob_.speed < 0x1d)
        mob_.speed = int16_t(mob_.speed + 3);
    mob_.y = int16_t(mob_.y + mob_.speed);
    if (mob_.room == 0) {
        if (program_->word(kMobHeight + mob_.kind * 2) + 0xc0 <= mob_.y)
            mob_.speed = -2;
        return;
    }
    if ((mob_.row + 1) * 0x3f > mob_.y)
        return;
    const int col = mob_.x < 0 ? -(-mob_.x >> 5) : mob_.x >> 5;
    const uint8_t type = getTile(mob_.room, col, mob_.row);
    if (type == 0xb)
        looseHitsLoose();
    else if (type == 0xf)
        ruinsFloorFalls();
    if (type == 0xb || type == 0xf || tileIsOpen(type)) {
        mobNextRow();
        return;
    }
    sound(2);
    knockRow(mob_.row, mob_.room);
    mob_.y = int16_t((mob_.row + 1) * 0x3f);
    mob_.speed = -2;
    mob_.image = 1;
    looseLand(col);
}

void Play::looseHitsLoose()
{
    // 1b52:1e86: falling on another loose floor, that one falls too
    removeLoose(currTilepos_, tileRoom_);
    mob_.speed = int16_t(mob_.speed >> 1);
    const Mob saved = mob_;
    mob_.y = int16_t(saved.y + 6);
    mobNextRow();
    if (mobs_.size() < 30)
        mobs_.push_back(mob_);
    mob_ = saved;
}

void Play::mobNextRow()
{
    // 1b52:1f1a: into the room below after the last row
    if (++mob_.row >= 3) {
        mob_.y = int16_t(mob_.y - 0xc0);
        mob_.row = 0;
        mob_.room = mob_.room != 0 ? uint8_t(view_.level().link(mob_.room, 3)) : 0;
    }
}

void Play::looseLand(int col)
{
    // 1b52:1c7e: where a falling floor lands: a button is pressed (and
    // stays so under the pieces), a floor or a potion is broken
    Level& level = view_.level();
    uint8_t type = getTile(mob_.room, col, mob_.row);
    const uint8_t room = tileRoom_;
    const int8_t landCol = tileCol_, landRow = tileRow_;
    const int tile = currTilepos_;
    uint8_t pressed = 0;
    switch (type) {
    case 5:
        level.tileAt(room, tile) = 0xe;
        pressed = 0xe;
        [[fallthrough]];
    case 6:
    case 0x22: {
        pressButton(-1, pressed);
        if (type == 0x22)
            level.setModifier(room, tile, uint16_t(currModifier_ | 0x1800));
        getTile(mob_.room, col, mob_.row);
        currModifier_ = uint16_t(currModifier_ & 0xff00);
        if (type == 5)
            currModifier_ |= 4;
        else if (type == 6)
            currModifier_ |= 8;
        type = currTile_;
        break;
    }
    case 0xc:
    case 0xd:
        level.setModifier(room, tile, uint16_t(currModifier_ | 0x20));
        return;
    case 1: case 2: case 0xa: case 0x13: case 0x20: case 0x24:
        break;
    default:
        return;
    }
    // (a potion's trob: 1b52:02d0, drawn again)
    type = getTile(room, landCol, landRow);
    if (type == 0x13 || type == 0x20) {
        level.tileAt(room, tile) = 0x20;   // the torch, with pieces
        return;
    }
    if (type == 0xa || type == 1)
        currModifier_ = 0;
    level.tileAt(room, tile) = 0xe;        // pieces
    const Area area = level.area();
    if (area == Area::Ruins)
        level.setModifier(room, tile, uint16_t(currModifier_ | 0x40));
    else if ((area == Area::Caverns || area == Area::Temple) && type != 1)
        level.setModifier(room, tile, 0);
}

void Play::mobHitsPeople()
{
    // 1b52:2342: a falling floor on the prince (the guards: with them)
    if (mob_.room == 0)
        return;
    char_ = kid_;
    if (mobHitsChar()) {
        hurtByFloor();
        kid_ = char_;
    }
}

bool Play::mobHitsChar()
{
    // 1b52:23e8: in his room, his row and his column, above his head
    int top;
    if (char_.charid == 0xb)
        top = char_.y;
    else if (char_.charid == 7 || char_.charid == 8)
        top = char_.y - 0x14;
    else
        top = char_.y - 0x1e;
    if (char_.alive >= 0 || char_.room != mob_.room || top >= mob_.y || char_.currRow != mob_.row)
        return false;
    const int col = mob_.x < 0 ? -(-mob_.x >> 5) : mob_.x >> 5;
    return col == char_.currCol;   // (charid 0xb: also near it)
}

void Play::hurtByFloor()
{
    // OVL1 039dc0: hit by a falling floor, unless running or crouching:
    // one hit point (the others die), and he crouches
    const int frame = char_.frame;
    if ((frame >= 5 && frame < 0xf) || frame == 0x6d || (char_.action >= 2 && char_.action != 7) ||
        char_.charid == 1)
        return;
    setCharY();
    int seq;
    if (!takeHp(char_.charid == 0 ? 1 : 100)) {
        if (tileIsOpen(getTileBehindChar()))
            char_.x = int16_t(charDxForward(-4));
        char_.special = 8;
        sound(10);
        seq = 0x34;
    } else if (char_.charid == 0xb) {
        seq = 0xa9;
    } else if (char_.charid == 7 || char_.charid == 8) {
        seq = 0x92;
    } else if (char_.charid == 4) {
        return;   // (3e49:1166: the overlay's)
    } else {
        seq = 0x16;
    }
    seqtblOffsetChar(seq);
}

void Play::drawMobs(Canvas& canvas)
{
    // 1b52:1fba, 1b52:2062: the falling floors seen in the room shown,
    // drawn as things (1790:1dba: the area's two pictures), with the
    // pieces in front of their tiles over them
    for (Mob& mob : mobs_) {
        if (mob.kind == 0xb) {
            drawPlank(canvas, mob);
            continue;
        }
        if (mob.kind == 4) {
            drawSpikes(canvas, mob);
            continue;
        }
        if (mob.kind == 2) {
            if (view_.level().area() == Area::Caverns)
                drawDart(canvas, mob);
            continue;
        }
        if (mob.kind == 0xa) {
            drawCrumble(canvas, mob);
            continue;
        }
        if (mob.kind == 6) {
            drawWall(canvas, mob);
            continue;
        }
        if (mob.kind == 0xc) {
            if (view_.level().area() == Area::Final)
                drawFire(canvas, mob);
            continue;
        }
        if (mob.kind != 0 && mob.kind != 1 && mob.kind != 3)
            continue;   // (the areas' things: their overlays)
        const int height = program_->word(kMobHeight + mob.kind * 2);
        const int width = program_->word(kMobWidth + mob.kind * 2);
        int y = mob.y;
        bool shown = true;
        if (mob.room == drawnRoom_) {
            shown = height + 0xbf > y;
        } else if (mob.room == roomB_ && roomB_ != 0) {
            shown = height > y;
            y += 0xbf;
        } else if (mob.room == roomA_ && roomA_ != 0) {
            shown = 0xbf - height <= y;
            y -= 0xbf;
        } else if (mob.room == roomL_ && roomL_ != 0) {
            shown = width + mob.x > 0x140;
            if (shown) {
                mob.x = int16_t(mob.x - 0x140);
                mob.room = drawnRoom_;
            }
        } else {
            shown = false;
        }
        if (!shown)
            continue;
        int first = 0, second = 0, dx = 0, dy = 0, extra = 0;
        switch (view_.level().area()) {
        case Area::Temple:
            first = 0x15;
            second = 0x16;
            break;
        case Area::Caverns:
            first = mob.kind + 0x42;
            second = mob.kind + 0x46;
            dx = 1;
            dy = 4;
            extra = 5;
            break;
        case Area::Ruins:
            first = 0x16;
            second = 0x1a;
            break;
        default:
            break;
        }
        if (first == 0)
            continue;
        auto& set = view_.pictures().sets[4];
        // (ours, the smooth motion: each falling floor by its place in the
        // list; the first picture its body)
        drawOwner(canvas, kMobOwner + int(&mob - mobs_.data()), DrawStep::Role::Body);
        if (const Shape* shape = set.picture(first, false))
            drawShape(canvas, *shape, y - shape->height + 1, mob.x + dx, true);
        drawRole(canvas, DrawStep::Role::Moves);
        if (const Shape* shape = set.picture(second, false))
            drawShape(canvas, *shape, y + dy - shape->height + 1, mob.x, true);
        const Rect rect = {y - height, mob.x, y + 1, mob.x + width + extra};
        drawFrontOver(rect);
        drawOwner(canvas, 0, DrawStep::Role::Still);
    }
}

void Play::objectSound(int n)
{
    // 1b52:2546 (in level 5's room 7 the gate's 9 brings a song: 0x41, with
    // that room's own)
    sound(n);
}

void Play::gateOverKid()
{
    // 1b52:0b5a: the gate shut over the prince hanging under it
    if (trob_.room != kid_.room || (kid_.action != 2 && kid_.action != 6))
        return;
    const int delta = trob_.tilepos - (rowLine(kid_.currRow) + kid_.currCol);
    if (delta == -10 || delta == -11)
        sound(0x1f);
}

} // namespace pop2dos
