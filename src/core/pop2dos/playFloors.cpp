// The floors of the ruins and the temple that give way (see play.h). In the
// ruins (tile 0xf, overlay 6) one falls at once when someone steps on it or
// it is knocked, as a falling floor with no shaking first. In the temple
// (tile 0x1a, overlay 7) one crumbles away under someone standing on it:
// the place stays open while its pieces fall (a moving thing of kind 0xa,
// 17 steps), then the floor is there again.

#include "core/pop2dos/play.h"

namespace pop2dos {

namespace {

constexpr uint8_t kRuinsFloor = 0xf;
constexpr uint8_t kTempleFloor = 0x1a;
constexpr uint8_t kCrumbleMob = 0xa;
constexpr int kCrumbleDx = 0x18e6;        // where each step's picture goes
constexpr int kCrumbleDy = 0x1908;
constexpr int kCrumblePictures = 0x192a;  // the picture of each step
constexpr int kColumnX = 0x0d26;
constexpr int kRowFloor = 0x0d40;

} // namespace

void Play::addMob(const Mob& mob)
{
    // 1b52:19a2: up to 30
    if (mobs_.size() < 30)
        mobs_.push_back(mob);
}

void Play::ruinsFloorFalls()
{
    // 3c59:0126: the floor looked at last falls (a falling floor of kind 3
    // from where it was), leaving nothing there
    Mob mob;
    mob.x = int16_t((currTilepos_ % 10) << 5);
    mob.y = int16_t(tileRow_ * 0x3f + 0x42);
    mob.room = tileRoom_;
    mob.speed = 0;
    mob.kind = 3;
    mob.row = int8_t(tileRow_);
    mob.image = 0;
    addMob(mob);
    removeLoose(currTilepos_, tileRoom_);
}

void Play::templeFloorStood()
{
    // 3c9e:09f8 (each frame, the prince and the guards): someone (not the
    // shadow) on his feet on a whole one makes it crumble
    if ((frameFlags_ & 0x40) == 0 || char_.currRow * 0x3f - char_.y != -0x38 || char_.charid == 1)
        return;
    if (getTile(char_.room, char_.currCol, char_.currRow) == kTempleFloor && (currModifier_ & 0x1f) == 0)
        templeFloorCrumbles(currTilepos_, tileRoom_);
}

void Play::templeFloorKnocked()
{
    // 3c9e:0a3e: knocked (or landed on), it crumbles; knocked from another
    // column, only its last steps (bit 0x40)
    if ((currModifier_ & 0x40) != 0)
        return;
    if (currTilepos_ % 10 != char_.currCol) {
        currModifier_ = uint16_t(currModifier_ | 0x40);
        view_.level().setModifier(tileRoom_, currTilepos_, currModifier_);
    }
    templeFloorCrumbles(currTilepos_, tileRoom_);
}

void Play::templeFloorCrumbles(int tilepos, int room)
{
    // 3c9e:0a7a: the place opens (modifier 0x81) and its pieces fall from
    // the first step (from 0xb if bit 0x40), with the sound 0x5e
    Level& level = view_.level();
    level.setModifier(room, tilepos, 0x81);
    level.tileAt(room, tilepos) = 0;
    Mob mob;
    mob.speed = 0;
    mob.unused = 0;
    mob.x = int16_t(program_->word(kColumnX + (tilepos % 10) * 2));
    mob.image = (currModifier_ & 0x40) != 0 ? 0x4b : 1;
    mob.room = uint8_t(room);
    mob.y = int16_t(program_->word(kRowFloor + tileRow_ * 2));
    mob.row = int8_t(tilepos / 10);
    mob.kind = kCrumbleMob;
    addMob(mob);
    sound(0x5e);
}

void Play::crumbleMove()
{
    // 3c9e:09c0: a step up to 0x11, with the sound 0x5f while 0x5e and it
    // are not playing
    if (mob_.speed == -1)
        return;
    if ((mob_.image & 0x1f) <= 0x10)
        ++mob_.image;
    if (!soundPlaying(0x5e) && !soundPlaying(0x5f))
        sound(0x5f);
}

void Play::drawCrumble(Canvas& canvas, Mob& mob)
{
    // 3c9e:07d2 with 3c59:0f5e: past the last step the floor is there
    // again (its sound 3); seen in the room shown (or the ones around), the
    // picture of the step moved by its own amounts: the whole floor (0x15
    // and 0x16) at the end
    Level& level = view_.level();
    int step = mob.image & 0x1f;
    if (step > 0x10) {
        mob.speed = -1;
        const int tilepos = rowTilepos(mob.row) + (mob.x < 0 ? -(-mob.x >> 5) : mob.x >> 5);
        level.setModifier(mob.room, tilepos, uint16_t(level.modifier(mob.room, tilepos).low & 0xff00));
        level.tileAt(mob.room, tilepos) = kTempleFloor;
        step = 0x11;
        sound(3);
    }
    int x = mob.x + program_->word(kCrumbleDx + step * 2);
    int y = mob.y + program_->word(kCrumbleDy + step * 2);
    if (mob.room == drawnRoom_) {
    } else if (mob.room == roomB_ && roomB_ != 0) {
        y += 0xbf;
    } else if (mob.room == roomA_ && roomA_ != 0) {
        y -= 0xbf;
    } else if (mob.room == roomL_ && roomL_ != 0) {
        x -= 0x140;
    } else if (mob.room == roomR_ && roomR_ != 0) {
        x += 0x140;
    } else {
        return;
    }
    const int picture = program_->word(kCrumblePictures + step * 2);
    auto& set = view_.pictures().sets[4];
    int top = y;
    auto draw = [&](int n, int px, int py) {
        if (const Shape* shape = set.picture(n, false)) {
            drawShape(canvas, *shape, py - shape->height + 1, px, true);
            top = std::min(top, py - shape->height + 1);
        }
    };
    if (picture == 0x15) {
        draw(0x15, x + 1, y - 2);
        draw(0x16, x, y - 1);
    } else {
        draw(picture, x, y - 1);
    }
    drawFrontOver({top, x, y + 1, x + 0x45});
}

} // namespace pop2dos
