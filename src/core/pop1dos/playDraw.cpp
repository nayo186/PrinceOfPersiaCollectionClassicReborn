// The picture of a frame (draw_game_frame, 1000:0aa3): the room, then the
// tiles marked for redrawing with the people and the falling floors among
// them. The original keeps the screen and only draws what changed; here the
// room is drawn again each frame as it is now (gates, torches...) and the
// same redrawing goes over it.

#include "core/pop1dos/play.h"

#include <algorithm>
#include <cmath>

#include <cstdlib>
#include <utility>

namespace pop1dos {

namespace {
// Data segment of PRINCE.EXE
constexpr uint16_t kSwordTable = 0x1824;   // 3 bytes a sword frame: image, dx, dy
constexpr uint16_t kTblLine = 0x2386;           // words: first tile of each row (DS)
constexpr uint16_t kLooseFramBase = 0x2822;     // falling floor images: base, left, bottom
constexpr uint16_t kLooseFramLeft = 0x282E;
constexpr uint16_t kLooseFramBottom = 0x283A;
constexpr uint16_t kEgaColors = 0x2CBA;         // 16 colours (r, g, b, 0-63): the flashes
constexpr uint16_t kChtabFlipClip = 0x269A;     // 10 bytes: the set's images are people (flip, clip, x * 320 / 280)
constexpr int kSetEnvironment = 6;

// x_to_xh_and_xl (1000:7664), with its quirk: a negative multiple of 8
// comes out 8 further left
void x_to_xh_and_xl(int x, int& xh, int& xl)
{
    if (x < 0) {
        xh = -((-x >> 3) + 1);
        xl = 7 - ((0xFFFF - (x & 0xFFFF)) % 8);
    } else {
        xh = x >> 3;
        xl = x % 8;
    }
}
} // namespace

// get_tilepos (1000:7234): -1 to -10 for the row above (row -1); 30 outside
int Play::get_tilepos(int row, int col) const
{
    if (row < 3 && col < 10 && col >= 0) {
        if (row < 0)
            return -(col + 1);
        return exe_->word(uint16_t(kTblLine + row * 2)) + col;
    }
    return 30;
}

// get_tilepos_nominus (1000:726c)
int Play::get_tilepos_nominus(int row, int col) const
{
    const int tilepos = get_tilepos(row, col);
    return tilepos < 0 ? 30 : tilepos;
}

void Play::drawStaticRoom()
{
    frame_.palette.fill(0);
    // Colours 0-15 as the BIOS leaves them in VGA (the EGA ones, the exe's
    // table): the texts are colour 15
    for (size_t i = 3; i < 16 * 3; ++i) {
        const int value = exe_->byte(uint16_t(kEgaColors + i));
        frame_.palette[i] = uint8_t((value << 2) | (value >> 4));
    }
    // Set at the start (1000:02fe): the red of the blood and the brown of
    // the palace's walls
    auto setColor = [&](int index, int r, int g, int b) {
        frame_.palette[size_t(index * 3)] = uint8_t((r << 2) | (r >> 4));
        frame_.palette[size_t(index * 3 + 1)] = uint8_t((g << 2) | (g >> 4));
        frame_.palette[size_t(index * 3 + 2)] = uint8_t((b << 2) | (b >> 4));
    };
    setColor(12, 0x38, 0x00, 0x0C);
    setColor(6, 0x30, 0x26, 0x14);
    setLevelPalette(*graphics_, frame_);
    // The guards' row (8): the colours of the last coloured guard (set by
    // redraw_screen, 1000:4ff3, as the room changes)
    for (size_t i = 0; i < guardColors_.size(); ++i) {
        const int value = guardColors_[i] & 0x3F;
        frame_.palette[size_t(8 * 16 * 3) + i] = uint8_t((value << 2) | (value >> 4));
    }
    drawRoom(*exe_, level_, drawnRoom_, *graphics_, frame_, PrinceTile{kid_.room, kid_.currRow, kid_.currCol});
}

// draw_game_frame (1000:0aa3)
void Play::draw_game_frame()
{
    if (differentRoom_ && currGuardColor_ != 0) {
        // redraw_screen (1000:4ff3): the guard's colours
        const size_t at = size_t(currGuardColor_ - 1) * guardColors_.size();
        if (at + guardColors_.size() <= graphics_->guardPalettes.size()) {
            for (size_t i = 0; i < guardColors_.size(); ++i)
                guardColors_[i] = graphics_->guardPalettes[at + i];
        }
    }
    differentRoom_ = false;
    frameMode_ = graphicsMode();
    drawStaticRoom();
    objects_.clear();
    draw_mobs();
    // draw_people (1000:c39e): the mirror image, the prince, the guard
    drawOwner_ = 3;
    check_mirror();
    drawOwner_ = 1;
    if (kid_.room != 0 && kid_.room == drawnRoom_) {
        add_kid_to_objtable();
        if (hitpDelta_ < 0)
            draw_hurt_splash();
        add_sword_to_objtable();
    }
    // draw_guard (1000:c3dd)
    drawOwner_ = 2;
    if (guard_.direction != 0x56 && guard_.room == drawnRoom_) {
        add_guard_to_objtable();
        if (guardhpDelta_ < 0)
            draw_hurt_splash();
        add_sword_to_objtable();
    }
    reset_obj_clip();
    if (blind_) {
        // The cheat Shift+B: the room black (1000:0917 clears it once and
        // the original then draws only what is redrawn)
        std::fill(frame_.pixels.begin(), frame_.pixels.begin() + 192 * platform::IndexedFrame::kWidth, uint8_t(0));
    }
    // The smooth motion (ours): this frame's room, marks and objects, and
    // the last one's (none if it showed another room)
    if (smoothDrawnRoom_ == drawnRoom_ && framesDrawn_ > 0 && !smoothScene_) {
        smoothMarksBefore_ = smoothMarks_;
        smoothObjectsBefore_ = std::move(smoothObjects_);
        smoothBgBefore_ = smoothBg_;
    } else {
        smoothMarksBefore_ = RedrawMarks();
        smoothObjectsBefore_.clear();
        smoothBgBefore_ = level_.bg;
    }
    smoothScene_ = false;
    smoothBg_ = level_.bg;
    smoothRoom_ = frame_;
    smoothMarks_ = marks_;
    smoothObjects_ = objects_;
    smoothDrawnRoom_ = drawnRoom_;
    smoothKidFrame_ = kid_.frame;
    smoothPrince_ = PrinceTile{kid_.room, kid_.currRow, kid_.currCol};
    ++framesDrawn_;
    redrawRoom(*exe_, level_, drawnRoom_, *graphics_, marks_, objects_, kid_.frame, frame_,
               PrinceTile{kid_.room, kid_.currRow, kid_.currCol});
    // The flashes (1000:5780, 579e): colour 0 of the screen for a few frames;
    // red when he is hurt
    int flash = 0;
    if (flashTime_ != 0) {
        flash = flashColor_;
        --flashTime_;
    } else if (hitpDelta_ < 0) {
        flash = 0x0C;
    }
    if (flash != 0) {
        for (int i = 0; i < 3; ++i) {
            const int value = exe_->byte(uint16_t(kEgaColors + flash * 3 + i));
            frame_.palette[size_t(i)] = uint8_t((value << 2) | (value >> 4));
        }
    }
    if (upsideDown_) {
        // The potion that turns the screen upside down (DS:5082)
        auto& pixels = frame_.pixels;
        constexpr int w = platform::IndexedFrame::kWidth;
        constexpr int h = 192;
        for (int y = 0; y < h / 2; ++y) {
            for (int x = 0; x < w; ++x)
                std::swap(pixels[size_t(y * w + x)], pixels[size_t((h - 1 - y) * w + x)]);
        }
    }
    draw_bottom_bar();
    // play_next_sound (1000:14bf), at the end of draw_game_frame (1000:0b71)
    if (sound_)
        sound_->play_next_sound();
    update_bottom_text();
}

// Not the original's: the smooth motion. Where an object is seen, in the
// screen's pixels: the middle of its first image's visible points and its
// bottom (for the people, the middle of the body and the feet, whatever
// the pose and the way it looks). False if it has no image
bool Play::seenAt(const SceneObject& object, double& x, double& y) const
{
    if (object.parts.empty())
        return false;
    const SceneObject::Part& part = object.parts[0];
    if (size_t(part.set) >= graphics_->sets.size() || part.id < 1)
        return false;
    const std::vector<Image>& images = graphics_->sets[size_t(part.set)].images;
    if (size_t(part.id - 1) >= images.size())
        return false;
    const Image& image = images[size_t(part.id - 1)];
    double sum = 0;
    int count = 0;
    for (int row = 0; row < image.height; ++row)
        for (int column = 0; column < image.width; ++column)
            if (image.pixels[size_t(row * image.width + column)] != 0) {
                sum += column;
                ++count;
            }
    const double middle = count > 0 ? sum / count : image.width / 2.0;
    // as draw_mid places it (people's x in 280 units; looking right, mirrored
    // and its right edge at x)
    double left = part.xh * 8 + part.xl;
    const bool people = exe_->byte(uint16_t(kChtabFlipClip + part.set)) != 0;
    if (people && part.set != 0)
        left = left * 320 / 280;
    const bool mirrored = people && part.direction == 0;
    if (mirrored) {
        left -= image.width;
        x = left + (image.width - 1 - middle);
    } else {
        x = left + middle;
    }
    y = part.ybottom;
    return true;
}

// Each person (their body: the prince, a guard, the shadow, the mirror
// image) or falling floor of the last frame is matched with itself in the
// frame before, and drawn that part of the way back from where it is seen
// now to where it was seen then; a person's sword and blood go with them.
// Not if it moved too far (a new place, not a move)
void Play::drawBetweenFrames(double t, platform::IndexedFrame& out) const
{
    constexpr double kMostX = 56, kMostY = 80;   // pixels in one frame
    out = smoothRoom_;
    RedrawMarks marks = smoothMarks_;
    // the tiles over them in the frame before too (in front of where they were)
    auto join = [](auto& to, const auto& from) {
        for (size_t i = 0; i < to.size(); ++i)
            to[i] = std::max(to[i], from[i]);
    };
    join(marks.full, smoothMarksBefore_.full);
    join(marks.anim, smoothMarksBefore_.anim);
    join(marks.other, smoothMarksBefore_.other);
    join(marks.floorOverlay, smoothMarksBefore_.floorOverlay);
    join(marks.fore, smoothMarksBefore_.fore);
    join(marks.above, smoothMarksBefore_.above);
    const double back = 1.0 - std::clamp(t, 0.0, 1.0);
    // the body (or the floor) of each owner: what decides its move
    auto isBody = [](const SceneObject& object) { return object.type != 3 && object.type != 5; };
    auto body = [&](const std::vector<SceneObject>& list, int owner) -> const SceneObject* {
        for (const SceneObject& object : list)
            if (object.owner == owner && isBody(object) && !object.parts.empty())
                return &object;
        return nullptr;
    };
    std::vector<SceneObject> objects = smoothObjects_;
    std::vector<std::pair<int, std::pair<int, int>>> shifts;   // owner, its shift (x in its own units, y)
    for (const SceneObject& object : smoothObjects_) {
        if (object.owner == 0 || !isBody(object))
            continue;
        const SceneObject* before = body(smoothObjectsBefore_, object.owner);
        double nowX, nowY, thenX, thenY;
        if (!before || !seenAt(object, nowX, nowY) || !seenAt(*before, thenX, thenY))
            continue;
        const double dx = nowX - thenX, dy = nowY - thenY;
        if (std::abs(dx) > kMostX || std::abs(dy) > kMostY)
            continue;
        double shiftX = -dx * back;
        const int set = object.parts[0].set;
        if (set != 0 && exe_->byte(uint16_t(kChtabFlipClip + set)) != 0)
            shiftX = shiftX * 280 / 320;   // the people's units
        shifts.push_back({object.owner, {int(std::lround(shiftX)), int(std::lround(-dy * back))}});
    }
    for (SceneObject& object : objects)
        for (const auto& shift : shifts) {
            if (shift.first != object.owner)
                continue;
            for (SceneObject::Part& part : object.parts) {
                const int x = part.xh * 8 + part.xl + shift.second.first;
                part.xh = x >> 3;   // (arithmetic: left of the screen too)
                part.xl = x & 7;
                part.ybottom += shift.second.second;
            }
        }
    // A scene: its room (or black), the people, its other images as drawn
    if (smoothScene_) {
        out.pixels = cutsceneShown_ ? background_.pixels : platform::IndexedFrame().pixels;
        drawCutscene(*exe_, *graphics_, objects, smoothImages_, out);
        out.palette = frame_.palette;
        return;
    }
    // The gates and the level's door moving: the room drawn again with their
    // openness between the two frames
    const Level* level = &level_;
    Level between;
    bool moved = false;
    for (size_t i = 0; i < smoothBg_.size() && !blind_; ++i) {
        const int tile = level_.fg[i] & 0x1F;
        if ((tile != kGate && tile != kLeveldoorLeft) || smoothBg_[i] == smoothBgBefore_[i])
            continue;
        if (!moved) {
            between = level_;
            level = &between;
            moved = true;
        }
        between.bg[i] = uint8_t(std::lround(smoothBg_[i] - (int(smoothBg_[i]) - smoothBgBefore_[i]) * back));
    }
    if (moved)
        drawRoom(*exe_, between, smoothDrawnRoom_, *graphics_, out, smoothPrince_);
    redrawRoom(*exe_, *level, smoothDrawnRoom_, *graphics_, marks, objects, smoothKidFrame_, out, smoothPrince_);
    if (upsideDown_) {
        constexpr int w = platform::IndexedFrame::kWidth;
        constexpr int h = 192;
        for (int y = 0; y < h / 2; ++y)
            for (int x = 0; x < w; ++x)
                std::swap(out.pixels[size_t(y * w + x)], out.pixels[size_t((h - 1 - y) * w + x)]);
    }
    // The bottom bar and the colours (flashes) as the last frame left them
    std::copy(frame_.pixels.begin() + 192 * platform::IndexedFrame::kWidth, frame_.pixels.end(),
              out.pixels.begin() + 192 * platform::IndexedFrame::kWidth);
    out.palette = frame_.palette;
}

// draw_mobs (1000:9dab)
void Play::draw_mobs()
{
    int n = 0;
    for (const Mob& mob : mobs_) {
        curmob_ = mob;
        drawOwner_ = 100 + n++;
        draw_mob();
    }
}

// draw_mob (1000:9de2): a falling floor, if it is seen
void Play::draw_mob()
{
    int y = curmob_.y;
    if (curmob_.room == drawnRoom_) {
        if (curmob_.y > 0xD1)
            return;
    } else if (curmob_.room == roomB_) {
        if (std::abs(int(int8_t(curmob_.y))) > 17)
            return;
        y = uint8_t(curmob_.y - 0x40);
    } else if (curmob_.room == roomA_) {
        if (curmob_.y < 0xAE)
            return;
        y = curmob_.y - 0xBD;
    } else {
        return;
    }
    const int col = curmob_.xh >> 2;
    // y_to_row_mod4 (1000:757b)
    const int row = ((y + 60) / 63) % 4 - 1;
    objTilepos_ = get_tilepos_nominus(row, col);
    int tilepos = get_tilepos(row, col + 1);
    set_redraw(marks_.other, tilepos, 1);
    set_redraw_fore(tilepos, 1);
    const int rowAbove = ((y - 18 + 60) / 63) % 4 - 1;
    if (rowAbove != row) {
        tilepos = get_tilepos(rowAbove, col + 1);
        set_redraw(marks_.other, tilepos, 1);
        set_redraw_fore(tilepos, 1);
    }
    add_mob_to_objtable(y);
}

// add_mob_to_objtable (1000:9edb) and its drawing (draw_objtable_item,
// 1000:c196, type 0x80): the three parts of the floor
void Play::add_mob_to_objtable(int y)
{
    SceneObject object;
    object.tilepos = objTilepos_;
    object.type = 0x80 | curmob_.type;
    object.y = y;
    object.owner = drawOwner_;
    const int id = 10;
    const int xh = int8_t(curmob_.xh);
    SceneObject::Part part;
    part.set = kSetEnvironment;
    part.xh = xh;
    part.xl = 0;
    part.id = exe_->byte(uint16_t(kLooseFramBase + id));
    part.ybottom = y - 3;
    part.blit = 0x10;
    object.parts.push_back(part);
    part.id = exe_->byte(uint16_t(kLooseFramBottom + id));
    part.ybottom = y;
    part.blit = 0;
    object.parts.push_back(part);
    part.id = exe_->byte(uint16_t(kLooseFramLeft + id));
    part.xh = xh + 4;
    part.ybottom = y - 1;
    part.blit = 0x10;
    object.parts.push_back(part);
    if (objTilepos_ < 30)
        marks_.objects[size_t(objTilepos_)] = 1;
    objects_.push_back(object);
}

// add_kid_to_objtable (1000:c404)
void Play::add_kid_to_objtable()
{
    loadkid();
    load_fram_det_col();
    load_frame_to_obj();
    stuck_lower();
    set_char_collision();
    set_objtile_at_char();
    redraw_at_char();
    redraw_at_char2();
    clip_char();
    add_objtable(0);
}

// add_guard_to_objtable (1000:c438)
void Play::add_guard_to_objtable()
{
    loadshad();
    load_fram_det_col();
    load_frame_to_obj();
    stuck_lower();
    set_char_collision();
    set_objtile_at_char();
    redraw_at_char();
    redraw_at_char2();
    clip_char();
    int type = 2;
    if (char_.charid == 1) {
        // The shadow; on level 4 he is hidden left of the mirror
        if (currentLevel_ == 4 && char_.room == 4)
            objClipLeft_ = 0x89;
        type = 1;
    }
    add_objtable(type);
}

// add_objtable (1000:c49c), with what draw_objtable_item (1000:c196) will
// draw: the image id + 1 with blitter 0x10 (the prince, his mirror image, a
// guard, a sword, a hurt splash); the shadow with OR and then XOR one pixel
// to the right (the prince too in the frames after he becomes one with it);
// the swords on the skeleton's level, against the prince, in colour 15
void Play::add_objtable(int type)
{
    SceneObject object;
    object.tilepos = int8_t(objTilepos_);
    object.type = type;
    object.y = objY_;
    object.owner = drawOwner_;
    if (objId_ != 0xFF) {
        SceneObject::Part part;
        part.set = objChtab_;
        part.id = objId_ + 1;
        x_to_xh_and_xl(objX_, part.xh, part.xl);
        part.ybottom = objY_;
        part.blit = 0x10;
        part.direction = objDirection_;
        part.clip = ClipRect{objClipLeft_, objClipTop_, objClipRight_, objClipBottom_};
        const bool shadow =
            type == 1 || ((type == 0 || type == 4) && unitedWithShadow_ != 0 && unitedWithShadow_ % 2 == 0);
        if (shadow) {
            if (unitedWithShadow_ == 2)
                play_sound(0x29);
            part.blit = 2;
            object.parts.push_back(part);
            part.blit = 3;
            ++part.xl;
        } else if (type == 3 && graphics_->guardType == 2 && kid_.direction != int8_t(objDirection_) &&
                   graphicsMode() != GraphicsMode::Ega && !exe_->isV10()) {
            // only the 1.3: the 1.0 draws every sword the same (19c2:20ca)
            part.blit = 0x4F;
        }
        object.parts.push_back(part);
    }
    // 1000:c537: the object's tile is redrawn
    if (uint8_t(objTilepos_) < 30)
        marks_.objects[size_t(objTilepos_)] = 1;
    objects_.push_back(object);
}

// 1000:737c: moves the object forward (by its direction)
void Play::add_obj_x(int dx)
{
    if (int8_t(objDirection_) < 0)
        dx = -dx;
    objX_ += dx;
}

// calc_screen_x_coord (1000:c716): 280 units to 320 pixels
int Play::calc_screen_x_coord(int x)
{
    return int(long(x) * 320 / 280);
}

// draw_hurt_splash (1000:882e): the blood over the prince who loses life
void Play::draw_hurt_splash()
{
    const int frame = char_.frame;
    if (frame == 0xB2)  // spiked
        return;
    // 1000:87b4 / 87f1 keep the object while the splash is added
    const int savedTilepos = objTilepos_, savedX = objX_, savedDirection = objDirection_;
    const int savedId = objId_, savedChtab = objChtab_;
    const uint8_t savedY = objY_;
    const int clipLeft = objClipLeft_, clipTop = objClipTop_, clipRight = objClipRight_, clipBottom = objClipBottom_;
    objTilepos_ = 0xFF;  // drawn after every tile
    int dx = 5;
    if (frame == 0xB9 || (frame > 0x69 && frame < 0x6F)) {
        objY_ = uint8_t(objY_ + 4);
    } else if (frame == 0xB1) {
        dx = -5;
    } else {
        objY_ = uint8_t(objY_ - ((char_.charid == 0 ? 4 : 0) + 11));
    }
    add_obj_x(dx);
    if (char_.charid == 0) {
        objChtab_ = 2;
        objId_ = 0xDA;
    } else {
        objChtab_ = 5;
        objId_ = 1;
    }
    reset_obj_clip();
    add_objtable(5);
    objTilepos_ = savedTilepos;
    objX_ = savedX;
    objY_ = savedY;
    objDirection_ = savedDirection;
    objId_ = savedId;
    objChtab_ = savedChtab;
    objClipLeft_ = clipLeft;
    objClipTop_ = clipTop;
    objClipRight_ = clipRight;
    objClipBottom_ = clipBottom;
}

// add_sword_to_objtable (1000:88f8): the sword in the hand, while he picks it
// up (frames 229 to 237) or has it drawn; from the table of DS:1824 (3 bytes
// a sword frame: image, dx, dy) and set 0. For the skeleton's level the
// original draws it with blitter 0x4f in some cases (guards come later).
void Play::add_sword_to_objtable()
{
    const int frame = char_.frame;
    if (!((frame > 0xE4 && frame < 0xEE) || char_.sword != 0 || (char_.charid == 2 && char_.alive < 0)))
        return;
    const int swordFrame = curFrame_.sword & 0x3F;
    if (swordFrame == 0)
        return;
    const uint16_t at = uint16_t(kSwordTable + swordFrame * 3);
    objId_ = exe_->byte(at);
    if (objId_ == 0xFF)
        return;
    objX_ = calc_screen_x_coord(objX_);
    add_obj_x(exe_->signedByte(uint16_t(at + 1)));
    objY_ = uint8_t(objY_ + exe_->signedByte(uint16_t(at + 2)));
    objChtab_ = 0;
    add_objtable(3);
}

// set_objtile_at_char (1000:8547): the tile he is drawn with
void Play::set_objtile_at_char()
{
    const int frame = char_.frame;
    const int action = char_.action;
    if (action == 1) {
        tileRow_ = charBottomRow_;
        tileCol_ = charColLeft_;
    } else {
        tileRow_ = char_.currRow;
        tileCol_ = char_.currCol;
    }
    if ((frame > 0x86 && frame < 0x95) || action == 2 || action == 3 || action == 4 || action == 6)
        --tileCol_;
    const int tilepos = get_tilepos(tileRow_, tileCol_);
    objTilepos_ = tilepos < 0 ? 30 : tilepos;
}

// redraw_at_char (1000:51f6): the front parts of the tiles over him
void Play::redraw_at_char()
{
    if (char_.sword > 1) {
        if (char_.direction < 0) {
            if (--charColLeft_ < 0)
                charColLeft_ = 0;
        } else if (++charColRight_ > 9) {
            charColRight_ = 9;
        }
    }
    int topRow = charTopRow_;
    int right = charColRight_;
    int left = charColLeft_;
    if (char_.charid == 0) {
        // Also where he was in the last frame
        if (prevCharTopRow_ < topRow)
            topRow = prevCharTopRow_;
        if (right < prevCharColRight_)
            right = prevCharColRight_;
        if (prevCharColLeft_ < left)
            left = prevCharColLeft_;
    }
    for (int row = topRow; row <= charBottomRow_; ++row) {
        for (int col = left; col <= right; ++col)
            set_redraw_fore(get_tilepos(row, col), 1);
    }
    if (char_.charid == 0) {
        prevCharTopRow_ = charTopRow_;
        prevCharColRight_ = charColRight_;
        prevCharColLeft_ = charColLeft_;
    }
}

// redraw_at_char2 (1000:52c5): while he climbs, jumps or falls, the tiles in
// front of him are drawn over him
void Play::redraw_at_char2()
{
    const int action = char_.action;
    const int frame = char_.frame;
    std::array<uint8_t, 30>* marks = &marks_.other;    // set_redraw2 (1000:9135)
    if (frame >= 0x4E && frame <= 0x4F) {
        // a crouched hop
    } else if (frame >= 0x89 && frame <= 0x90) {
        marks = &marks_.floorOverlay;                   // set_redraw_floor_overlay (1000:9163)
    } else if (action != 2 && action != 3 && action != 4 && action != 6 &&
               (action != 5 || frame < 0x66 || frame > 0x6A)) {
        return;
    }
    for (int col = charColRight_; col >= charColLeft_; --col) {
        if (action != 2)
            set_redraw(*marks, get_tilepos(charBottomRow_, col), 1);
        if (charTopRow_ != charBottomRow_)
            set_redraw(*marks, get_tilepos(charTopRow_, col), 1);
    }
}

// set_redraw2 / set_redraw_floor_overlay (1000:9135, 1000:9163): the row
// above the room goes to its own marks
void Play::set_redraw(std::array<uint8_t, 30>& marks, int tilepos, uint8_t frames)
{
    if (tilepos >= 30)
        return;
    if (tilepos < 0)
        marks_.above[size_t(-(tilepos + 1))] = frames;
    else
        marks[size_t(tilepos)] = frames;
}

// set_redraw_fore (1000:91bf)
void Play::set_redraw_fore(int tilepos, uint8_t frames)
{
    if (tilepos >= 0 && tilepos < 30)
        marks_.fore[size_t(tilepos)] = frames;
}

} // namespace pop1dos
