#include "core/pop1dos/level.h"

#include <vector>

namespace pop1dos {

namespace {
constexpr size_t kLevelSize = 2305;

// alter_tile (1000:ba5a): what the game changes in a tile after loading
// (VGA). `room` 1-24, `tile` 0-29; roomLeft/roomRight are its neighbours.
void alterTile(Level& level, int room, int tile, int roomLeft, int roomRight)
{
    const size_t at = size_t(room - 1) * 30 + tile;
    uint8_t& modifier = level.bg[at];
    const int type = level.fg[at] & 0x1F;
    auto typeAt = [&](int r, int t) { return level.fg[size_t(r - 1) * 30 + t] & 0x1F; };
    switch (type) {
    case kGate:
        modifier = modifier == 1 ? 0xBC : 0;     // open or closed
        break;
    case kPotion:
        modifier = uint8_t(modifier << 5);
        // Level 15 changes one potion when the prince has come back: not done
        // here (it depends on the game in progress)
        break;
    case kLoose:
        modifier = 0;
        break;
    case kWall: {
        modifier = uint8_t(modifier << 7);
        // A wall on the left / on the right: a tile at the edge without a
        // neighbouring room counts as a wall, as in the original
        bool wallLeft = true;
        bool wallRight = true;
        if (tile % 10 == 0) {
            if (roomLeft != 0)
                wallLeft = typeAt(roomLeft, tile + 9) == kWall;
        } else {
            wallLeft = typeAt(room, tile - 1) == kWall;
        }
        if (tile % 10 == 9) {
            if (roomRight != 0)
                wallRight = typeAt(roomRight, tile - 9) == kWall;
        } else {
            wallRight = typeAt(room, tile + 1) == kWall;
        }
        if (wallLeft && wallRight)
            modifier |= 3;
        else if (wallLeft)
            modifier |= 2;
        else if (wallRight)
            modifier |= 1;
        break;
    }
    default:
        break;
    }
}
} // namespace

bool loadLevel(const DatFile& levels, int number, Level& level, std::string& error)
{
    std::vector<uint8_t> data;
    if (number < 0 || number > 15 || !levels.resource(uint16_t(2000 + number), data)) {
        error = number < 0 || number > 15 ? "there is no level " + std::to_string(number) : levels.error();
        return false;
    }
    if (data.size() != kLevelSize) {
        error = "level " + std::to_string(number) + " has a wrong size";
        return false;
    }
    size_t at = 0;
    auto take = [&](auto& array) {
        for (auto& value : array)
            value = data[at++];
    };
    take(level.fg);
    take(level.bg);
    take(level.doorlinks1);
    take(level.doorlinks2);
    for (auto& links : level.roomlinks)
        take(links);
    level.usedRooms = data[at];
    // used_rooms (1), roomxs (24), roomys (24), fill (15)
    at = 2112;
    level.startRoom = data[at];
    level.startPos = data[at + 1];
    level.startDir = int8_t(data[at + 2]);
    at = 2119;
    take(level.guardsTile);
    take(level.guardsDir);
    take(level.guardsX);
    take(level.guardsSeqLo);
    take(level.guardsSkill);
    take(level.guardsSeqHi);
    take(level.guardsColor);
    // A link or start outside the 24 rooms would make the game read past
    // them (a damaged or edited level)
    bool linksOk = level.startRoom >= 1 && level.startRoom <= Level::kRooms && level.startPos < 30;
    for (const auto& links : level.roomlinks) {
        for (const uint8_t link : links)
            linksOk = linksOk && link <= Level::kRooms;
    }
    if (!linksOk) {
        error = "level " + std::to_string(number) + " links to a room that does not exist";
        return false;
    }

    for (int room = 1; room <= level.usedRooms && room <= Level::kRooms; ++room) {
        const int left = level.roomlinks[room - 1][0];
        const int right = level.roomlinks[room - 1][1];
        for (int tile = 0; tile < 30; ++tile)
            alterTile(level, room, tile, left, right);
    }
    return true;
}

} // namespace pop1dos
