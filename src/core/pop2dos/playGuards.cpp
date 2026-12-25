// The others in the rooms: the guards and the rest (see play.h). Each room
// of the level keeps up to 5 of them in its record (DS:43ab + room * 0x74:
// how many, then 0x17 bytes each); those of the room shown are played in
// the slots (DS:5b76 + slot * 0x40). Their minds and the sword fights come
// with them: where the original calls their code, a comment says so.

#include "core/pop2dos/play.h"

#include <cstdlib>

namespace pop2dos {

namespace {

constexpr int kRoomRecords = 0x43ab;   // + room * 0x74
constexpr int kRoomRecord = 0x74;
constexpr int kEntry = 0x17;
constexpr int kMaxSlots = 5;
constexpr int8_t kGone = 0x56;         // the direction of one who left

} // namespace

int Play::guardCount(int room)
{
    return room > 0 ? int8_t(view_.level().at(kRoomRecords + room * kRoomRecord)) : 0;
}

int Play::guardEntry(int slot, int room)
{
    // OVL1 035a5c: where its record is (0: not there)
    if (slot >= guardCount(room))
        return 0;
    return kRoomRecords + 1 + slot * kEntry + room * kRoomRecord;
}

void Play::removeGuardEntry(int slot, int room)
{
    // OVL1 035966: the records after it move down; the slots too, if the
    // room is the one shown
    Level& level = view_.level();
    const int count = guardCount(room);
    if (slot >= count)
        return;
    for (int i = slot; i + 1 < count; ++i) {
        const int to = guardEntry(i, room);
        const int from = guardEntry(i + 1, room);
        for (int k = 0; k < kEntry; ++k)
            level.at(to + k) = level.at(from + k);
        level.at(to + 0xa) = uint8_t(i);
        if (room == drawnRoom_) {
            slots_[i] = slots_[i + 1];
            slots_[i].slot = int8_t(i);
        }
    }
    --level.at(kRoomRecords + room * kRoomRecord);
}

void Play::addGuardEntry(std::array<uint8_t, kGuardEntry>& entry, int room)
{
    // OVL1 035a14: at the end of the room's records, if there is room
    Level& level = view_.level();
    const int count = guardCount(room);
    if (count >= kMaxSlots)
        return;
    entry[0xa] = uint8_t(count);
    ++level.at(kRoomRecords + room * kRoomRecord);
    const int to = guardEntry(count, room);
    for (int k = 0; k < kEntry; ++k)
        level.at(to + k) = entry[size_t(k)];
}

void Play::takeNeighbourGuards()
{
    // OVL1 03558a: those of the rooms left and right whose place is already
    // in this one come in (their x moved by a room)
    Level& level = view_.level();
    for (int side = 0; side < 2; ++side) {
        const int room = side == 0 ? roomL_ : roomR_;
        const int shift = side == 0 ? -0x140 : 0x140;
        if (room == 0)
            continue;
        int count = guardCount(room);
        for (int i = 0; i < count; ++i) {
            const int at = guardEntry(i, room);
            const int x = int16_t(level.at(at + 1) | level.at(at + 2) << 8);
            const bool area6 = (room == 7 || room == 8) && level.area() == Area(6) && level.at(at + 0xf) == 3;
            if (!((side == 0 && x > 0x16f) || (side == 1 && x < 0xd0) || area6))
                continue;
            std::array<uint8_t, kGuardEntry> entry{};
            for (int k = 0; k < kEntry; ++k)
                entry[size_t(k)] = level.at(at + k);
            const int moved = x + shift;
            entry[1] = uint8_t(moved);
            entry[2] = uint8_t(moved >> 8);
            addGuardEntry(entry, drawnRoom_);
            removeGuardEntry(i, room);
            --i;
            --count;
        }
    }
}

void Play::loadRoomGuards()
{
    // OVL1 035214: the slots from the room's records
    Level& level = view_.level();
    takeNeighbourGuards();
    const int levelKind = int8_t(level.at(0x441e));
    const int count = guardCount(drawnRoom_);
    for (int i = 0; i < count; ++i) {
        const int at = guardEntry(i, drawnRoom_);
        auto byte = [&](int k) -> uint8_t& { return level.at(at + k); };
        auto word = [&](int k) { return int16_t(byte(k) | byte(k + 1) << 8); };
        const int8_t recordKind = int8_t(byte(0xf));
        if (levelKind != 5 && levelKind != 6 && recordKind != 1 && recordKind != 9 && recordKind != 10 &&
            recordKind != 3)
            byte(0xf) = uint8_t(levelKind);
        const int kind = int8_t(byte(0xf));
        char_ = Character{};
        char_.charid = kind >= 0 && kind < 12 ? program_->signedByte(0x96 + kind) : 2;
        // 1a63:0066: their pictures (not the prince's own nor the levels
        // whose guards are his shadows)
        if (levelKind != 5 && levelKind != 6 && char_.charid != 11 && char_.charid != 0 && char_.charid != 6)
            view_.loadPeople(kind);
        char_.slot = int8_t(i);
        char_.room = drawnRoom_;
        const int tilepos = int8_t(byte(0));
        char_.currRow = int8_t(tilepos / 10 - (tilepos < 0 ? 1 : 0));
        if (char_.charid == 2 && word(5) == 100) {
            char_.y = word(0x11);
        } else if (char_.charid == 6 && word(0x15) != 0) {
            // (the shadow's own place: with the shadow)
            char_.y = word(0x15);
        } else {
            setCharY();
        }
        char_.x = word(1);
        char_.currCol = int8_t(xToCol(char_.x));
        char_.direction = int8_t(byte(3));
        char_.byte38 = int8_t(byte(0xd));
        char_.opponent = int8_t(byte(0xe));
        char_.kind23 = 0;
        char_.special = 0;
        char_.frameBefore = 0;
        // The palette rows of its colours (the drawing changes only the
        // prince's set by them: the shadow's)
        if (char_.charid == 0)
            char_.picturePalette = 2;
        else if (char_.charid == 6)
            char_.picturePalette = 4;   // (its colours, 1790:2b1c(7, ...): with the shadow)
        else if (levelKind == 0 || levelKind == 5 || levelKind == 6)
            char_.picturePalette = int16_t(guardColours(byte(9)));
        else
            char_.picturePalette = 4;
        if (word(7) == 0) {
            // Fresh: its sequence by its kind (03e49 1328/041a and the
            // others' come with them)
            int seq = word(5);
            char_.sword = 0;
            if (char_.charid == 4) {
                startSpecial(at);
                seq = word(5);
            } else if (char_.charid == 10) {
                // a flame: in the floor, or up with its sword
                if (tileIsFloor(getTileAtChar())) {
                    seq = 0x69;
                } else {
                    seq = 0x6a;
                    char_.sword = 1;
                    char_.kind23 = 3;
                    char_.direction = int8_t(char_.x < kid_.x ? 0 : -1);
                }
            } else if (char_.charid == 7 || char_.charid == 8 || char_.charid == 11) {
                // (DS:5ac7 is not cleared before it: still the 0xff of the
                // one loaded before, alive)
                char_.alive = -1;
                seq = startHead(at);
            } else if (char_.charid == 6) {
                seq = 2;
            } else if (seq != 0x16) {
                seq = 0x4d;
            }
            byte(5) = uint8_t(seq);
            byte(6) = uint8_t(seq >> 8);
            seqtblOffsetChar(seq);
            // 0351b8: its hit points (none for the skeletons in pieces and
            // the flames in the floor)
            char_.maxHitPoints = int8_t(byte(0x10) != 0 ? byte(0x10) : 3);
            char_.hitPoints = char_.deltaHitPoints =
                (char_.charid == 4 && seq == 0x77) || (char_.charid == 10 && seq == 0x69) ? 0
                                                                                          : char_.maxHitPoints;
        } else {
            // Where it was left: its sequence goes on
            char_.repeat = 1;
            char_.seqId = uint16_t(word(5));
            char_.seqPos = uint16_t(word(7));
            char_.seqStarted = uint16_t(word(5));
            char_.sword = int8_t(byte(0xb));
            char_.hitPoints = char_.deltaHitPoints = int8_t(byte(0xc));
            char_.maxHitPoints = int8_t(byte(0x10) != 0 ? byte(0x10) : 3);
        }
        playSeq();
        if (!isDeadFrame(char_.frame) || char_.charid == 0) {
            char_.alive = -1;
        } else {
            // Dead already (a guard in its pose; the skeletons' and the
            // flames' timers from 0)
            if (char_.charid == 2)
                deadGuardPose();
            char_.alive = 7;
            char_.repeat = 0;
            char_.hitPoints = 0;
            char_.deltaHitPoints = int8_t(-char_.maxHitPoints);
            if (char_.charid == 4 || char_.charid == 10)
                setSpecialTimer(i, 0);
        }
        clearFall();
        char_.action = int8_t(char_.charid == 7 || char_.charid == 8 ? 0 : 1);
        slots_[i] = char_;
    }
    // With none, the pictures of those who come in (the level's kind; in
    // level 12's rooms 11 and 19, kind 1)
    if (count == 0) {
        int kind = -1;
        if (number_ == 12 && (drawnRoom_ == 11 || drawnRoom_ == 19))
            kind = 1;
        else if (level.at(0x528f + drawnRoom_ * 0x22) != 0 && levelKind != 5 && levelKind != 6)
            kind = levelKind;
        if (kind >= 0)
            view_.loadPeople(kind);
    }
    char_ = kid_;
}

bool Play::saveGuard()
{
    // OVL1 03567c: Char back into its record; true if it left it
    if (char_.direction == kGone || char_.special == 5 || char_.special == 4 || char_.seqStarted == 0xc4) {
        removeGuardEntry(char_.slot, char_.room);
        return true;
    }
    Level& level = view_.level();
    const int at = guardEntry(char_.slot, char_.room);
    bool left = false;
    if (at != 0) {
        const int tilepos = getTilepos(char_.currCol, char_.currRow);
        level.at(at) = uint8_t(tilepos);
        if (tilepos == 30) {
            // Outside the room: into the one it went to, with its record
            const int old = at;
            const int to = guardDestination();
            if (to == 0 || char_.charid == 12) {
                // (on the rooftops, one falling out of the rooms: its cry
                // ends, the sound 0 out of the harbour)
                if (char_.action == 9 && level.area() == Area::Rooftops) {
                    stopSound(0x2729 - 10000);
                    if (drawnRoom_ != 0x13 && drawnRoom_ != 0x10)
                        sound(0);
                }
            } else {
                std::array<uint8_t, kGuardEntry> entry{};
                for (int k = 0; k < kEntry; ++k)
                    entry[size_t(k)] = level.at(old + k);
                entry[0] = uint8_t(rowTilepos(char_.currRow));
                entry[1] = uint8_t(char_.x);
                entry[2] = uint8_t(char_.x >> 8);
                entry[3] = uint8_t(char_.direction);
                entry[5] = uint8_t(char_.seqId);
                entry[6] = uint8_t(char_.seqId >> 8);
                entry[7] = uint8_t(char_.seqPos);
                entry[8] = uint8_t(char_.seqPos >> 8);
                entry[0xb] = uint8_t(char_.sword);
                entry[0xc] = uint8_t(char_.hitPoints);
                entry[0xd] = uint8_t(char_.byte38);
                entry[0xe] = uint8_t(char_.opponent);
                addGuardEntry(entry, to);
            }
            const int slot = char_.slot;
            removeGuardEntry(slot, char_.room);
            left = true;
            if (guardCount(drawnRoom_) == 0)
                slots_[size_t(slot)].direction = kGone;
        } else {
            level.at(at + 1) = uint8_t(char_.x);
            level.at(at + 2) = uint8_t(char_.x >> 8);
            level.at(at + 3) = uint8_t(char_.direction);
            if (char_.alive < 0) {
                level.at(at + 7) = level.at(at + 8) = 0;
            } else {
                level.at(at + 7) = uint8_t(char_.seqPos);
                level.at(at + 8) = uint8_t(char_.seqPos >> 8);
                level.at(at + 5) = uint8_t(char_.seqId);
                level.at(at + 6) = uint8_t(char_.seqId >> 8);
            }
            level.at(at + 0xb) = uint8_t(char_.sword);
            level.at(at + 0xc) = uint8_t(char_.hitPoints);
            level.at(at + 0xf) = program_->byte(0xa2 + char_.charid);
            // 0358ea
            if (char_.charid == 2) {
                if (char_.seqStarted == 100 || char_.seqStarted == 0xba) {
                    level.at(at + 0x11) = uint8_t(char_.y);
                    level.at(at + 0x12) = uint8_t(char_.y >> 8);
                }
                if (level.at(0x441e) == 7)
                    level.at(at + 0xf) = 7;
            } else if (char_.charid == 11) {
                snakeSaved(&level.at(at));
            } else if (char_.charid == 6) {
                jaffarSaved(&level.at(at));
            }
        }
    }
    char_.hitPoints = 0;
    return left;
}

void Play::saveRoomGuards(int side)
{
    // OVL1 036302: when the prince leaves the room by `side`, each one back
    // in its record, or with him into his new room
    int count = guardCount(drawnRoom_);
    for (int i = 0; i < count; ++i) {
        char_ = slots_[i];
        if (char_.direction == kGone)
            continue;
        bool removed;
        if (guardFollows(side)) {
            moveGuardWithKid(side);
            removed = true;
        } else {
            removed = saveGuard();
        }
        if (removed) {
            --i;
            --count;
        }
    }
    char_ = kid_;
}

bool Play::guardFollows(int side)
{
    // OVL1 036302's choice: some dying ones, those already in his new room
    // (0364a4), the prince's own kinds; or, alive with the sword drawn (or
    // flying: 036452), those close enough to the side he left by
    const Level& level = view_.level();
    const int frame = char_.frame;
    if (((frame > 0xc9 && frame < 0xd5 && char_.byte38 == 1) || (frame > 0xb9 && frame < 0xca && char_.byte38 != 0)) &&
        (char_.charid == 2 || char_.charid == 4))
        return true;
    const Character saved = char_;
    const int to = guardDestination();
    char_ = saved;
    if (to == kid_.room)
        return true;
    if (char_.currRow != 0 && number_ == 5 && (char_.room == 10 || char_.room == 7 || char_.room == 12))
        return true;
    if (char_.charid == 0)
        return true;
    if (char_.charid == 6 && level.area() == Area::Final && (char_.room == 7 || char_.room == 8) &&
        (nextRoom_ == 7 || nextRoom_ == 8))
        return true;
    if (char_.alive >= 0)
        return false;
    const bool armed = char_.sword == 1 || char_.charid == 7 || char_.charid == 8;
    if (guardCount(kid_.room) >= kMaxSlots || !armed || char_.charid == 10)
        return false;
    switch (side) {
    case 0: return char_.x < 0xd0;
    case 1: return char_.x >= 0x173;
    case 2: return char_.currRow < 0;
    default: return char_.currRow >= 3;
    }
}

int Play::guardDestination()
{
    // OVL1 0364ea: the room Char's place is in, from its own through the
    // links (its place moved to that room's); 0: none
    const Level& level = view_.level();
    int room = char_.room;
    auto inside = [&]() { return char_.currCol >= 0 && char_.currCol <= 9 && char_.currRow >= 0; };
    if (inside() && char_.currRow < 3)
        return room;
    for (;;) {
        int before = room;
        if (char_.currRow < 0) {
            const int above = level.link(room, 2);
            if (above == 0) {
                before = 0;
            } else {
                char_.y = int16_t(char_.y + 0xc0);
                char_.currRow = int8_t(char_.currRow + 3);
                room = above;
            }
        } else if (char_.currRow > 2) {
            const int below = level.link(room, 3);
            if (below == 0) {
                before = 0;
            } else {
                char_.y = int16_t(char_.y - 0xc0);
                char_.currRow = int8_t(char_.currRow - 3);
                room = below;
            }
        }
        if (char_.currCol < 0) {
            room = level.link(room, 0);
            if (room != 0) {
                char_.x = int16_t(char_.x + 0x140);
                char_.currCol = int8_t(char_.currCol + 10);
            }
        } else if (char_.currCol < 10) {
            if (before == 0)
                room = 0;
        } else {
            room = level.link(room, 1);
            if (room != 0) {
                char_.x = int16_t(char_.x - 0x140);
                char_.currCol = int8_t(char_.currCol - 10);
            }
        }
        if (room == 0)
            return 0;
        if (inside() && char_.currCol <= 9 && char_.currRow < 3)
            return room;
    }
}

void Play::moveGuardWithKid(int side)
{
    // OVL1 035850: out of its room's records into the next one by `side`
    // (036604: its place moved to that room's), as it is now
    Level& level = view_.level();
    const int at = guardEntry(char_.slot, char_.room);
    std::array<uint8_t, kGuardEntry> entry{};
    if (at != 0)
        for (int k = 0; k < kEntry; ++k)
            entry[size_t(k)] = level.at(at + k);
    removeGuardEntry(char_.slot, char_.room);
    const int to = level.link(char_.room, side);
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
    char_.room = uint8_t(to);
    entry[0] = uint8_t(rowTilepos(char_.currRow));
    entry[1] = uint8_t(char_.x);
    entry[2] = uint8_t(char_.x >> 8);
    entry[3] = uint8_t(char_.direction);
    entry[5] = uint8_t(char_.seqId);
    entry[6] = uint8_t(char_.seqId >> 8);
    entry[7] = uint8_t(char_.seqPos);
    entry[8] = uint8_t(char_.seqPos >> 8);
    entry[9] = uint8_t(char_.picturePalette == 4 ? guardColours_[0] : guardColours_[1]);
    entry[0xb] = uint8_t(char_.sword);
    entry[0xc] = uint8_t(char_.hitPoints);
    // 0358ea
    if (char_.charid == 2) {
        if (char_.seqStarted == 100 || char_.seqStarted == 0xba) {
            entry[0x11] = uint8_t(char_.y);
            entry[0x12] = uint8_t(char_.y >> 8);
        }
        if (level.at(0x441e) == 7)
            entry[0xf] = 7;
    } else if (char_.charid == 11) {
        snakeSaved(entry.data());
    } else if (char_.charid == 6) {
        jaffarSaved(entry.data());
    }
    if (to != 0)
        addGuardEntry(entry, to);
}

int Play::rowTilepos(int row)
{
    // 12dc:07d4: the first tile of a row (a byte)
    return int8_t(row * 10);
}

void Play::playGuards()
{
    // 1e78:07ec: each one of the room shown
    if (drawnRoom_ == 0)
        return;
    int count = guardCount(drawnRoom_);
    for (int i = 0; i < count; ++i) {
        char_ = slots_[i];
        const bool noRoomBelow = view_.level().link(char_.room, 3) == 0;
        if (char_.direction == kGone || char_.room == 0 || (char_.y > 0xfe && noRoomBelow)) {
            // 12dc:0d1e: falling out of the rooms (the desert's and the
            // level 5's own come with them)
            fallAccel();
            fallSpeed();
            if (view_.level().area() == Area::Rooftops) {
                // on the rooftops a guard cries all the way down (sound
                // 0x19 again when it ends); at the bottom the thud (sound
                // 0) and dead, but not in the harbour (the water)
                if (char_.y < 0x181) {
                    if (char_.charid == 2 && char_.frame != 0xb9 && !soundPlaying(0x19))
                        sound(0x19);
                } else {
                    if (drawnRoom_ != 0x13 && drawnRoom_ != 0x10) {
                        sound(0);
                        takeHp(100);
                        char_.frame = 0xb9;
                        if (char_.charid == 0 || char_.charid == 1)
                            deathKind_ = 3;   // (12dc:0794)
                    }
                    char_.y = 0x180;
                    char_.fallY = 0;
                    char_.action = 1;
                }
            } else if (char_.y > 0x180) {
                fallenOut();
            }
        } else {
            // 12dc:0878: the prince is its opponent
            opp_ = kid_;
            loadFramDetCol();
            guardAlive();
            // 355a:1474: its mind; 37bc:048c: what its keys do
            clearControls();
            guardMind();
            if (!demo_.empty())
                demoKeys();   // (1db8:0064)
            if (char_.charid != 1 && char_.charid != 12)
                control();
            playSeq();
            if (char_.charid == 2 && (view_.level().at(0x441e) == 0 || view_.level().at(0x441e) == 2 ||
                                      view_.level().at(0x441e) == 7))
                deadGuardPose();   // (3e49:0052, with the caverns' overlay)
            if (char_.x > 0x21 && char_.x < 0x222) {
                fallAccel();
                fallSpeed();
                loadFrameToObj();
                loadFramDetCol();
                setCharCollision();
                if (char_.action == 9) {
                    char_.currRow = int8_t(yToRow(char_.y));
                } else {
                    swordAgainstWall();    // 3ab1:026e
                    gateAgainstGuard();    // 3ab1:0068
                    checkAction();
                    checkPress();
                    areaTraps();
                }
            }
        }
        slots_[i] = char_;
    }
    // Those who left: out of the records (355a:03c6 with the prince's
    // opponent, with the fights)
    for (int i = 0; i < count; ++i)
        if (slots_[i].direction == kGone) {
            removeGuardEntry(i, drawnRoom_);
            --i;
            --count;
        }
    char_ = kid_;
}

void Play::guardAlive()
{
    // 12dc:1258: dead, its frames counted (the sound and the prince's
    // opponent come with the fights)
    if (char_.alive < 0) {
        if (char_.hitPoints == 0)
            char_.alive = 0;
    } else if (char_.alive < 6) {
        if (char_.repeat != 0) {
            if (char_.alive < 20)
                ++char_.alive;
            else
                char_.repeat = 0;
        }
    } else {
        victorySong();
        if (char_.slot == kid_.opponent)
            kid_.opponent = -1;
    }
}

void Play::victorySong()
{
    // 1dee:0068: once dead (+0f), its song if nobody else fights the prince
    // and no more come here (not on the rooftops)
    if (char_.repeat == 0)
        return;
    bool play;
    int n;
    switch (char_.charid) {
    case 2:
        play = char_.alive >= 6;
        n = 0xd1;
        break;
    case 7:
    case 8:
        play = !soundPlaying(0x68);
        n = 0x93;
        break;
    case 10:
        play = !soundPlaying(0xd3);
        n = 0xc0;
        break;
    default:
        if (char_.charid == 11)
            char_.repeat = 0;
        play = kid_.alive < 0 && char_.seqStarted == 0x78 && char_.alive > 4 && !soundPlaying(0x5c) &&
               !soundPlaying(0x71) && !soundPlaying(0x72);
        n = 0x4a;
        break;
    }
    if (!play)
        return;
    if (!someoneFightsKid() && pendingSpawn(kid_.currRow, kid_.room) == 0 &&
        view_.level().area() != Area::Rooftops)
        song(n);
    char_.repeat = 0;
}

bool Play::someoneFightsKid()
{
    // OVL1 039994: another one alive in the prince's room who sees him
    const Character saved = char_;
    const Character& kid = kid_;
    bool fights = false;
    if (kid.special != 0xd && kid.charid != 1 && kid.action != 3 && kid.action != 4 && !isDeadFrame(kid.frame)) {
        const int count = guardCount(kid.room);
        for (int i = 0; i < count && !fights; ++i) {
            const Character& guard = kid.room == drawnRoom_ ? slots_[size_t(i)] : saved;
            if (guard.alive < 0 && guard.kind23 > 0 && guard.charid != 11) {
                const int at = guardEntry(i, kid.room);
                fights = !((guard.charid == 7 || guard.charid == 8) && at != 0 && view_.level().at(at + 0x11) != 1 &&
                           view_.level().at(at + 0x11) != 3);
            }
        }
    }
    char_ = saved;
    return fights;
}

namespace {
constexpr int kSpawns = 0x528f;   // + room * 0x22: how many, the guards' skill, then 10 bytes each from +4
constexpr int kSpawnRoom = 0x22;
} // namespace

bool Play::roomKeepsComing(int room)
{
    // OVL1 036004: a record of the guards to come with bit 7 of its +9
    const Level& level = view_.level();
    const int count = int8_t(level.at(kSpawns + room * kSpawnRoom));
    for (int i = 0; i < count; ++i)
        if ((level.at(kSpawns + room * kSpawnRoom + 4 + i * 10 + 9) & 0x80) != 0)
            return true;
    return false;
}

int Play::pendingSpawn(int row, int room)
{
    // OVL1 035e16: a place of the room where more come in on this row, far
    // from the prince, with some left (its address; 0: none)
    if (room <= 0)
        return 0;
    const Level& level = view_.level();
    const int count = int8_t(level.at(kSpawns + room * kSpawnRoom));
    for (int i = 0; i < count; ++i) {
        const int at = kSpawns + room * kSpawnRoom + 4 + i * 10;
        const int spawnRow = int8_t(level.at(at + 2));
        const int col = int8_t(level.at(at + 3));
        if ((spawnRow == row || int8_t(level.at(at + 7)) == row) && std::abs(col - kid_.currCol) > 2 &&
            level.at(at + 8) != 0)
            return at;
    }
    return 0;
}

void Play::spawnGuards(int room)
{
    // OVL1 035bfa, each frame: a place of the room lets one in when its
    // time comes (+4, from +5), while some are left (+8)
    if (kid_.alive >= 0 || kid_.charid == 1)
        return;
    const int at = pendingSpawn(kid_.currRow, kid_.room);
    if (at == 0 || !spawnAllowed(room, at))
        return;
    Level& level = view_.level();
    if (level.at(at + 4) == 0) {
        spawnGuard(room, at);
        level.at(at + 4) = level.at(at + 5);
        --level.at(at + 8);
    } else {
        --level.at(at + 4);
    }
}

bool Play::spawnAllowed(int room, int spawn)
{
    // OVL1 035ea8: room for one more, not leaving the level, two frames in
    // three; and not too many of them already between the place and the
    // prince (+1 at most), nor one already past the place
    const Level& level = view_.level();
    const int count = guardCount(room);
    if (count >= kMaxSlots || nextLevel_ != number_ || frameCount_ % 3 == 0)
        return false;
    const int row = int8_t(level.at(spawn + 2));
    const int col = int8_t(level.at(spawn + 3));
    // 1b52:14c2: the first wall from the place, looking away from the side
    // it is on
    const int step = col < 5 ? 1 : -1;
    int wall = col;
    for (;;) {
        wall += step;
        if (tileIsWallLike(getTile(room, wall, row)) || wall < 0 || wall > 10)
            break;
    }
    const int kidCol = kid_.currCol;
    int between = 0;
    for (int i = 0; i < count; ++i) {
        const Character& guard = slots_[size_t(i)];
        const bool sameSide = (col < kidCol && guard.x < kid_.x) || (kidCol < col && kid_.x < guard.x);
        const bool wallOutside = (col < wall && kidCol < wall) || (wall < col && wall < kidCol);
        if (guard.alive < 0 && sameSide && wallOutside) {
            ++between;
            if (between >= level.at(spawn + 1) || (col < kidCol && guard.currCol <= col) ||
                (kidCol < col && col <= guard.currCol))
                return false;
        }
    }
    return true;
}

void Play::spawnGuard(int room, int spawn)
{
    // OVL1 035c50: a new one at the end of the room's records, and in its
    // slot already walking in (sequence 0x54) or with the sword (0x5a, if
    // close to the prince and strong)
    Level& level = view_.level();
    const int slot = guardCount(room);
    if (slot >= kMaxSlots)
        return;
    const int row = int8_t(level.at(spawn + 2));
    const int col = int8_t(level.at(spawn + 3));
    const int hp = level.at(spawn + 9) & 0xf;
    std::array<uint8_t, kGuardEntry> entry{};
    entry[0] = uint8_t(rowTilepos(row) + col);
    const int x = program_->word(col < 6 ? 0xd02 + col * 2 : 0xd0a + col * 2);
    entry[1] = uint8_t(x);
    entry[2] = uint8_t(x >> 8);
    entry[3] = uint8_t(col < 6 ? 0 : -1);
    entry[4] = level.at(kSpawns + room * kSpawnRoom + 1);
    entry[9] = uint8_t(guardColours_[0]);
    entry[0xb] = 0;
    entry[0xc] = uint8_t(hp);
    entry[0xd] = level.at(spawn + 6);
    entry[0x10] = uint8_t(hp);
    entry[0x15] = level.at(spawn + 7);
    addGuardEntry(entry, room);
    if (room != drawnRoom_)
        return;
    const Character kid = kid_;
    char_ = Character{};
    char_.slot = int8_t(slot);
    char_.direction = int8_t(entry[3]);
    char_.x = int16_t(x);
    char_.charid = program_->signedByte(0x96 + level.at(0x441e));
    char_.currCol = int8_t(col);
    char_.currRow = int8_t(row);
    char_.byte38 = int8_t(level.at(spawn + 6));
    char_.room = uint8_t(room);
    char_.maxHitPoints = char_.hitPoints = char_.deltaHitPoints = int8_t(hp);
    char_.alive = -1;
    char_.picturePalette = 4;
    char_.opponent = -1;
    setCharY();
    clearFall();
    char_.special = 0;
    char_.repeat = 1;
    char_.action = 1;
    int kidCol = kid.currCol;
    const int kidFrame = kid.frame;
    if (char_.direction != kid.direction &&
        ((kidFrame != 0 && kidFrame < 0xf) || (kidFrame > 0x30 && kidFrame < 0x39) || (kidFrame > 0x21 && kidFrame < 0x2d)))
        kidCol -= program_->signedByte(0xcfb + kid.direction);
    if (col + 3 < kidCol || kidCol < col - 3 || hp < 6) {
        char_.sword = 0;
        seqtblOffsetChar(0x54);
        char_.kind23 = 0;
    } else {
        char_.sword = 1;
        seqtblOffsetChar(0x5a);
        char_.kind23 = 3;
    }
    playSeq();
    if (kid_.opponent == -1)
        kid_.opponent = int8_t(slot);
    slots_[size_t(slot)] = char_;
    char_ = kid_;
}

int Play::guardColours(int colour)
{
    // OVL1 03605c: the row of the guard's colours (PALS 750 number colour -
    // 1): the one that has them, else the first free one; both taken: row 2
    if (colour == 0)
        colour = 1;
    for (int i = 0; i < 2; ++i)
        if (guardColours_[size_t(i)] == colour)
            return 4 << i;
    for (int i = 0; i < 2; ++i)
        if (guardColours_[size_t(i)] == 0) {
            guardColours_[size_t(i)] = int8_t(colour);
            return 4 << i;
        }
    return 4;
}

void Play::putGuardColours()
{
    // OVL1 036100, after the room is drawn: the colours of its guards
    const int levelKind = view_.level().at(0x441e);
    if (levelKind == 2) {
        view_.putPeopleColours(0, 3);
        return;
    }
    if (levelKind != 0 && levelKind != 5 && levelKind != 6)
        return;
    for (int i = 0; i < 2; ++i)
        if (guardColours_[size_t(i)] != 0)
            view_.putPeopleColours(guardColours_[size_t(i)] - 1, 2 + i);
}

void Play::clearControls()
{
    // OVL1 036aae: no keys held
    ctrlForward_ = ctrlBackward_ = ctrlUp_ = ctrlDown_ = ctrlShift_ = 0;
    controlX_ = controlY_ = controlShift_ = 0;
}

void Play::drawGuards(Canvas& canvas)
{
    // 1790:0ee0 for each one in the room shown: set 3, their frames
    const int count = guardCount(drawnRoom_);
    for (int i = 0; i < count; ++i) {
        if (slots_[i].direction == kGone || slots_[i].room != drawnRoom_)
            continue;
        char_ = slots_[i];
        drawOwner(canvas, kGuardOwner + i, DrawStep::Role::Moves);
        drawChar(canvas);
        drawOwner(canvas, 0, DrawStep::Role::Still);
        // (1170:108a with 12dc:1cc2: a flame's flicker and bobbing kept)
        slots_[i].y = char_.y;
        slots_[i].flicker = char_.flicker;
    }
    char_ = kid_;
}

void Play::fallenOut()
{
    // 12dc:0dc4: fallen out of the rooms, dead
    takeHp(100);
    char_.frame = 0xb9;
    if (char_.charid == 0 || char_.charid == 1)
        deathKind_ = 3;   // (12dc:0794)
    char_.y = 0x180;
    char_.fallY = 0;
    char_.action = 1;
}

} // namespace pop2dos
