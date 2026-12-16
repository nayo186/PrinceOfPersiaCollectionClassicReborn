// The cutscenes in the princess's room, as cutscene (1000:3638) plays them:
// the room of PV.DAT with its torches, stars and hourglass, the princess
// and the vizier (or the mouse, or the prince) moved by their sequences, one
// frame every few ticks (1000:2944). Each scene of PRINCE.EXE is a function
// that places them, gives them sequences and waits; here each is a list of
// those steps, run tick by tick.

#include "core/pop1dos/play.h"

#include <algorithm>

namespace pop1dos {

namespace {
// Data segment of PRINCE.EXE
constexpr uint16_t kTblCutscenes = 0x10B2;     // 16 far pointers: the scene before each level
constexpr uint16_t kStars = 0x0ED4;            // 6 stars: x, y, colour step (words)
constexpr uint16_t kStarColours = 0x0EF8;      // 5 bytes: a star's colours, in turn
constexpr uint16_t kHourglassMinutes = 0x0EFE; // 4 words: the minutes the sand states start at
constexpr uint16_t kFlameXh = 0x0F06;          // 2 words: the torches' flames
constexpr uint16_t kFlameXl = 0x0F0A;          // 2 words
constexpr uint16_t kFlameFrames = 0x0F0E;      // 2 words: each flame's frame
constexpr uint16_t kEgaColors = 0x2CBA;        // 16 colours (r, g, b, 0-63)

constexpr int kSetFlames = 1;
constexpr int kSetRoom = 8;
constexpr int kSetRug = 9;

// The palette rows the fades of the scenes change (1cc8:1a47 and 1cc8:1d1e
// with 0x6689): the screen's, the flames', the prince's, the princess's,
// the vizier's, the room's and the rug's
constexpr uint16_t kFadeRows = 0x6689;
constexpr int kFadeStepTicks = 2;
// The colour a flash paints the background with (DS:4f84 = 15, white)
constexpr int kFlashColour = 15;

using Op = Play::CutsceneOp;
using Kind = Play::CutsceneOp::Kind;

Op op(Kind kind, int value = 0) { return Op{kind, value}; }
} // namespace

uint16_t Play::cutsceneBeforeLevel(const PrinceExe& exe, int level)
{
    if (level < 0 || level > 15)
        return 0;
    const uint16_t scene = exe.word(uint16_t(kTblCutscenes + level * 4));
    if (!exe.isV10())
        return scene;
    // The 1.0 keeps the same scenes (the same code, compared instruction by
    // instruction) in segment 124f: its offsets, as the 1.3's
    switch (scene) {
    case 0x034D: return 0x2C95;
    case 0x03B7: return 0x2CFF;
    case 0x0525: return 0x2E75;
    case 0x0584: return 0x2ED4;
    case 0x05B8: return 0x2F08;
    default: return 0;
    }
}

void Play::startCutscene(const PrinceExe& exe, const LevelGraphics& graphics, uint16_t scene)
{
    smoothScene_ = false;   // (the smooth motion: nothing to draw between yet)
    smoothDrawnRoom_ = -1;
    exe_ = &exe;
    graphics_ = &graphics;
    if (!cutsceneTablesRead_) {
        // The stars and flames keep their state from one scene to the next
        // (they live in the data segment)
        for (int i = 0; i < 6; ++i)
            starStep_[size_t(i)] = exe.word(uint16_t(kStars + i * 6 + 4));
        for (int i = 0; i < 2; ++i)
            flameFrame_[size_t(i)] = exe.word(uint16_t(kFlameFrames + i * 2));
        cutsceneTablesRead_ = true;
    }
    unitedWithShadow_ = 0;

    // 1000:3638: the screen black, the room drawn off the screen with the rug
    // over it (OR), then the stars
    frame_.pixels.fill(0);
    background_.pixels.fill(0);
    drawImage(graphics.sets[kSetRoom], 0, 0, 0, 0x00, background_);
    drawImage(graphics.sets[kSetRug], 0, 0, 0x8E, 0x02, background_);
    for (int i = 0; i < 6; ++i)
        draw_star(i, false);
    cutsceneShown_ = false;
    fadeRowsDim_ = 64;
    flashShowing_ = 0;
    showCutscenePalette();

    // It waits for the sound playing to end; then 1000:322d
    ops_.clear();
    ops_.push_back(op(Kind::WaitSoundTicks));
    kid_.frame = 0;
    guard_.frame = 0;
    torchToggle_ = 0;
    canSkipCutscene_ = true;
    hourglassState_ = 0;
    hourglassSand_ = -1;
    cutsceneFrameTicks_ = 6;
    flashTime_ = 0;
    if (sound_)
        sound_->clear_next_sound();

    switch (scene) {
    case 0x2F3C:    // pv_scene: the vizier and the princess (the title sequence)
        ops_.insert(ops_.end(), {
            op(Kind::Init, 0x2C2C), op(Kind::SaveShad), op(Kind::FadeIn),
            op(Kind::Init, 0x2C4F), op(Kind::SaveKid), op(Kind::Wait, 2),
            op(Kind::Sound, 0x32), op(Kind::WaitSoundFrames),
            op(Kind::Speed, 8), op(Kind::Wait, 5),
            op(Kind::Sound, 4), op(Kind::WaitSoundFrames),
            op(Kind::Sound, 0x33), op(Kind::Wait, 3),
            op(Kind::ShadSeq, 0x62), op(Kind::Wait, 5),
            op(Kind::KidSeq, 0x60), op(Kind::Wait, 6),
            op(Kind::Sound, 0x35), op(Kind::KidSeq, 0x61), op(Kind::Wait, 4), op(Kind::Wait, 0x12),
            op(Kind::KidSeq, 0x60), op(Kind::Wait, 0x1E),
            op(Kind::KidSeq, 0x61), op(Kind::Wait, 0x23),
            op(Kind::KidSeq, 0x66), op(Kind::Speed, 7), op(Kind::Wait, 1),
            op(Kind::ShadSeq, 0x63), op(Kind::Wait, 0x11),
            op(Kind::Hourglass, 1), op(Kind::Flash, 5), op(Kind::WaitSoundFrames),
            op(Kind::KidSeq, 0x64), op(Kind::Sand, 0), op(Kind::Wait, 6),
            op(Kind::Sound, 0x34), op(Kind::Wait, 0x18),
            op(Kind::Hourglass, 2), op(Kind::Wait, 9),
            op(Kind::ShadSeq, 0x71), op(Kind::Wait, 0x1C),
            op(Kind::FadeOut),
        });
        break;
    case 0x2E75:    // before level 12: the princess lies down, unless the sand is low
        if (hourglass_state() < 6) {
            addCutscene2or6(0x2BF6);
        } else {
            ops_.insert(ops_.end(), {
                op(Kind::HourglassAndSand, hourglass_state()),
                op(Kind::Init, 0x2BCF), op(Kind::SaveShad),
                op(Kind::Sound, 0x28), op(Kind::FadeIn), op(Kind::Wait, 2),
                op(Kind::ShadSeq, 0x62), op(Kind::Wait, 0x18),
                op(Kind::FadeOut),
            });
        }
        break;
    case 0x2F08:    // before levels 2 and 6: the princess waits
        addCutscene2or6(0x2BF6);
        break;
    case 0x2ED4:    // before level 4
        addCutscene2or6(0x2BD9);
        break;
    case 0x2C95:    // before level 8: the mouse comes to the princess
        ops_.insert(ops_.end(), {
            op(Kind::Sound, 0x23), op(Kind::HourglassAndSand, hourglass_state()),
            op(Kind::Init, 0x2B5A), op(Kind::SaveKid),
            op(Kind::Init, 0x2B95), op(Kind::SaveShad),
            op(Kind::FadeIn), op(Kind::Wait, 0x14),
            op(Kind::KidSeq, 0x6B), op(Kind::Wait, 0x14),
            op(Kind::ShadSeq, 0x6F), op(Kind::Wait, 0x14),
            op(Kind::KidFrame0), op(Kind::FadeOut),
        });
        break;
    case 0x2CFF:    // before level 9: the princess sends the mouse
        ops_.insert(ops_.end(), {
            op(Kind::Sound, 0x23), op(Kind::HourglassAndSand, hourglass_state()),
            op(Kind::Init, 0x2BB2), op(Kind::SaveShad), op(Kind::FadeIn),
            op(Kind::Init, 0x2B72), op(Kind::SaveKid), op(Kind::Wait, 5),
            op(Kind::ShadSeq, 0x70), op(Kind::Wait, 9),
            op(Kind::KidSeq, 0x72), op(Kind::Wait, 0x3A),
            op(Kind::FadeOut),
        });
        break;
    case 0x2D64:    // the end (1000:333a): the prince comes, the mouse too
        ops_.insert(ops_.end(), {
            op(Kind::NoSkip), op(Kind::Show),
            op(Kind::Sound, 0x1A),
            op(Kind::Init, 0x2C00), op(Kind::SaveShad),
            op(Kind::Init, 0x2C72), op(Kind::SaveKid),
            op(Kind::Wait, 8), op(Kind::ShadSeq, 0x6C),
            op(Kind::Wait, 5), op(Kind::KidSeq, 0x0D),
            op(Kind::Wait, 2), op(Kind::KidFrame0), op(Kind::Wait, 0x27),
            op(Kind::Init, 0x2C1D), op(Kind::SaveKid), op(Kind::Wait, 9),
            op(Kind::KidSeq, 0x65), op(Kind::Wait, 0x29),
            op(Kind::FadeOut), op(Kind::WaitSoundTicks),
        });
        break;
    case 0x2E1F:    // the time has run out (1000:35ff): the hourglass is empty
        ops_.insert(ops_.end(), {
            op(Kind::NoSkip), op(Kind::HourglassAndSand, 7), op(Kind::Sand, -1),
            op(Kind::Sound, 0x24), op(Kind::FadeIn), op(Kind::Wait, 2), op(Kind::Wait, 100),
            op(Kind::FadeOut), op(Kind::WaitSoundTicks),
        });
        break;
    default:
        break;
    }
    pc_ = 0;
    framesLeft_ = 0;
    frameTicks_ = 0;
    fading_ = Fade::None;
    inFrames_ = false;
}

// 1000:2f08 and 1000:2ed4: the hourglass, the princess, a while
void Play::addCutscene2or6(uint16_t princess)
{
    ops_.insert(ops_.end(), {
        op(Kind::Sound, 0x1B), op(Kind::HourglassAndSand, hourglass_state()),
        op(Kind::Init, princess), op(Kind::SaveShad),
        op(Kind::FadeIn), op(Kind::Wait, 0x1A),
        op(Kind::FadeOut),
    });
}

// 1000:313d: the sand left, from the minutes left: 6 - how many of the
// table's minutes are reached
int Play::hourglass_state() const
{
    int i = 0;
    while (i < 4 && exe_->signedWord(uint16_t(kHourglassMinutes + i * 2)) <= remMin_)
        ++i;
    return 6 - i;
}

// The functions that place someone (Char) and start his sequence
void Play::cutscene_init(uint16_t function)
{
    auto place = [this](int charid, int x, int y, int direction, int seq) {
        char_.charid = int8_t(charid);
        char_.x = uint8_t(x);
        char_.y = uint8_t(y);
        char_.direction = int8_t(direction);
        seqtbl_offset_char(seq);
        play_seq();
    };
    auto again = [this](int seq) {
        seqtbl_offset_char(seq);
        play_seq();
    };
    switch (function) {
    case 0x2B72:    // the mouse
        place(0x18, 199, 0xA7, -1, 0x69);
        break;
    case 0x2B5A:
        place(0x18, 199, 0xA7, -1, 0x69);
        char_.x = 0x90;
        again(0x6A);
        break;
    case 0x2C1D:
        place(0x18, 199, 0xA7, -1, 0x69);
        char_.x = uint8_t(char_.x - 2);
        char_.y = 0xA4;
        break;
    case 0x2C2C:    // the princess
        place(5, 0x78, 0xA6, -1, 0x5E);
        break;
    case 0x2B95:
        place(5, 0x78, 0xA6, -1, 0x5E);
        char_.x = 0x83;
        char_.y = 0xA9;
        again(0x6E);
        break;
    case 0x2BF6:
        place(5, 0x78, 0xA6, -1, 0x5E);
        char_.direction = 0;
        break;
    case 0x2BB2:
        place(5, 0x78, 0xA6, -1, 0x5E);
        char_.direction = 0;
        char_.x = 0x90;
        char_.y = 0xA9;
        again(0x5E);
        break;
    case 0x2BCF:
        place(5, 0x78, 0xA6, -1, 0x5E);
        char_.x = 0x9C;
        break;
    case 0x2BD9:
        place(5, 0x78, 0xA6, -1, 0x5E);
        char_.x = 0x5C;
        char_.y = 0xA2;
        again(0x67);
        break;
    case 0x2C00:
        place(5, 0x78, 0xA6, -1, 0x5E);
        char_.x = 0x88;
        char_.y = 0xA4;
        again(0x6D);
        break;
    case 0x2C4F:    // the vizier
        place(6, 0xC6, 0xA6, -1, 0x5F);
        break;
    case 0x2C72:    // the prince
        place(0, 0xC6, 0xA4, -1, 1);
        break;
    default:
        break;
    }
}

bool Play::cutsceneTick(bool keyPressed)
{
    // Inside a frame (1000:2944): the timer runs, the fade goes on, a key ends the scene
    if (inFrames_) {
        if (flashShowing_ > 0 && --flashShowing_ == 0)
            showCutscenePalette();
        if (frameTicks_ > 0)
            --frameTicks_;
        if (keyPressed && canSkipCutscene_) {
            stop_sounds();
            frame_.pixels.fill(0);
            fading_ = Fade::None;
            return false;
        }
        if (fading_ != Fade::None && graphicsMode() != GraphicsMode::Vga) {
            if (!blindTick())
                return true;
            fading_ = Fade::None;
            inFrames_ = false;
            ++pc_;
            return runOps();
        }
        if (fading_ != Fade::None && fadeTick()) {
            fading_ = Fade::None;
            inFrames_ = false;
            ++pc_;      // the fade's wait is over
            return runOps();
        }
        if (frameTicks_ > 0)
            return true;
        // The frame is over
        if (--framesLeft_ > 0) {
            cutscene_frame();
            return true;
        }
        inFrames_ = false;
        const Kind kind = ops_[pc_].kind;
        if (kind == Kind::WaitSoundFrames && check_sound_playing()) {
            framesLeft_ = 1;
            inFrames_ = true;
            cutscene_frame();
            return true;
        }
        if (kind == Kind::FadeIn || kind == Kind::FadeOut) {
            framesLeft_ = 1;
            inFrames_ = true;
            cutscene_frame();
            return true;
        }
        ++pc_;
        return runOps();
    }
    if (pc_ < ops_.size() && ops_[pc_].kind == Kind::WaitSoundTicks) {
        if (check_sound_playing())
            return true;
        ++pc_;
    }
    return runOps();
}

// Runs the steps that do not wait, up to one that plays frames
bool Play::runOps()
{
    while (pc_ < ops_.size()) {
        const Op& step = ops_[pc_];
        switch (step.kind) {
        case Kind::Init:
            cutscene_init(uint16_t(step.value));
            break;
        case Kind::SaveKid:
            savekid();
            break;
        case Kind::SaveShad:
            saveshad();
            break;
        case Kind::KidSeq:      // 1000:2b41
            loadkid();
            seqtbl_offset_char(step.value);
            savekid();
            break;
        case Kind::ShadSeq:     // 1000:2b28
            loadshad();
            seqtbl_offset_char(step.value);
            saveshad();
            break;
        case Kind::KidFrame0:
            kid_.frame = 0;
            break;
        case Kind::Sound:
            play_sound(step.value);
            break;
        case Kind::Hourglass:
            hourglassState_ = step.value;
            break;
        case Kind::HourglassAndSand:    // 1000:312a
            hourglassSand_ = 0;
            hourglassState_ = step.value;
            break;
        case Kind::Sand:
            hourglassSand_ = step.value;
            break;
        case Kind::Flash:
            flashTime_ = step.value;
            flashColor_ = kFlashColour;
            break;
        case Kind::Speed:
            cutsceneFrameTicks_ = step.value;
            break;
        case Kind::NoSkip:
            canSkipCutscene_ = false;
            break;
        case Kind::Show:        // 1000:1730: the room is copied to the screen
            cutsceneShown_ = true;
            fadeRowsDim_ = 0;
            showCutscenePalette();
            break;
        case Kind::WaitSoundTicks:
            if (check_sound_playing())
                return true;
            break;
        case Kind::Wait:
        case Kind::WaitSoundFrames:
        case Kind::FadeIn:
        case Kind::FadeOut:
            if (step.kind == Kind::FadeIn) {
                // 1cc8:1a47: the rows black, the room on the screen
                fading_ = Fade::In;
                fadeRowsDim_ = 64;
                fadeTicks_ = 0;
                cutsceneShown_ = true;
            } else if (step.kind == Kind::FadeOut) {
                fading_ = Fade::Out;
                fadeRowsDim_ = 0;
                fadeTicks_ = 0;
                fadeMax_ = 0;
                for (const ImageSet& set : graphics_->sets) {
                    if (set.images.empty() || !(kFadeRows & (1 << set.paletteRow)))
                        continue;
                    for (uint8_t value : set.colors)
                        fadeMax_ = std::max(fadeMax_, value & 0x3F);
                }
                for (size_t i = 0; i < 16 * 3; ++i)
                    fadeMax_ = std::max(fadeMax_, int(exe_->byte(uint16_t(kEgaColors + i))));
            }
            framesLeft_ = step.kind == Kind::Wait ? step.value : 1;
            inFrames_ = true;
            if (fading_ != Fade::None && graphicsMode() != GraphicsMode::Vga) {
                // 1000:3998 / 1000:3a9c outside VGA: the frames stop; a fade
                // in draws one frame and shows it by blinds, a fade out
                // blinds the screen to black (1cc8:18af)
                if (fading_ == Fade::In) {
                    cutscene_frame();
                    blindPicture_.assign(frame_.pixels.begin(), frame_.pixels.end());
                    frame_.pixels.fill(0);
                }
                return true;
            }
            cutscene_frame();
            return true;
        }
        ++pc_;
    }
    return false;
}

// The fades outside VGA (1cc8:18af): 5 passes 4 ticks apart; pass p
// shows (or blacks out) the rows p, p + 5, p + 10...; true once ended
bool Play::blindTick()
{
    constexpr int kPasses = 5;
    constexpr int kPassTicks = 4;
    const int tick = fadeTicks_++;
    if (tick % kPassTicks != 0)
        return false;
    const int pass = tick / kPassTicks;
    if (pass >= kPasses)
        return true;
    constexpr int width = platform::IndexedFrame::kWidth;
    for (int y = pass; y < platform::IndexedFrame::kHeight; y += kPasses) {
        auto row = frame_.pixels.begin() + y * width;
        if (fading_ == Fade::In && blindPicture_.size() == frame_.pixels.size())
            std::copy(blindPicture_.begin() + y * width, blindPicture_.begin() + (y + 1) * width, row);
        else
            std::fill(row, row + width, uint8_t(0));
    }
    return false;
}

// One step of a fade, every 2 ticks; true once it has ended
bool Play::fadeTick()
{
    const bool step = fadeTicks_ % kFadeStepTicks == 0;
    ++fadeTicks_;
    if (!step)
        return false;
    if (fading_ == Fade::In) {
        if (fadeRowsDim_ == 0)
            return true;
        --fadeRowsDim_;
        showCutscenePalette();
        return false;
    }
    // Out: every colour goes down by one until none changes; then the
    // screen is cleared
    if (fadeRowsDim_ >= fadeMax_) {
        frame_.pixels.fill(0);
        return true;
    }
    ++fadeRowsDim_;
    showCutscenePalette();
    return false;
}

double Play::sceneProgress(double fraction) const
{
    if (!inFrames_ || !smoothScene_ || cutsceneFrameTicks_ <= 0)
        return -1;
    return std::clamp((cutsceneFrameTicks_ - frameTicks_ + fraction) / cutsceneFrameTicks_, 0.0, 1.0);
}

// A frame of a scene (the loop of 1000:2944, without its wait)
void Play::cutscene_frame()
{
    frameTicks_ = cutsceneFrameTicks_;
    // 1000:2a25: both play their sequences
    loadkid();
    if (char_.frame != 0) {
        play_seq();
        savekid();
    }
    loadshad();
    if (char_.frame != 0) {
        play_seq();
        saveshad();
    }
    // A flash (1000:326b) colours the background while the frame is drawn
    const bool flash = flashTime_ != 0;
    // 1000:2a2e: drawn
    draw_cutscene_frame();
    if (flash) {
        --flashTime_;
        flashShowing_ = 1;
    }
    showCutscenePalette(flash);
    if (!check_sound_playing() && sound_)
        sound_->play_next_sound();
}

// 1000:2a9e and 1000:2a2e: the people, the pillar, the flames, the
// hourglass, then a star twinkles every other frame
void Play::draw_cutscene_frame()
{
    frameMode_ = graphicsMode();
    objects_.clear();
    auto addPerson = [this] {
        if (char_.frame == 0)
            return;
        load_frame_to_obj();
        objTilepos_ = 30;
        add_objtable(0);
    };
    loadkid();
    drawOwner_ = 1;
    addPerson();
    loadshad();
    drawOwner_ = 2;
    addPerson();

    std::vector<TableImage> images;
    images.push_back(TableImage{TableImage::Table::Fore, kSetRoom, 2, 0x1E, 0, 0xA7, 0x10});
    // 1000:316b: the two flames, each its next frame (get_torch_frame)
    for (int n = 0; n < 2; ++n) {
        torchToggle_ = torchToggle_ == 0 ? 1 : 0;
        const size_t i = size_t(torchToggle_);
        int frame = prandom(255);
        if (frame == flameFrame_[i] || frame >= 9) {
            frame = flameFrame_[i] + 1;
            if (frame > 8)
                frame = 0;
        }
        flameFrame_[i] = frame;
        images.push_back(TableImage{TableImage::Table::Back, kSetFlames, flameFrame_[i] + 1,
                                    exe_->signedWord(uint16_t(kFlameXh + i * 2)),
                                    exe_->signedWord(uint16_t(kFlameXl + i * 2)), 0x74, 0x00});
    }
    // 1000:31c6: the sand runs, then the hourglass
    bool glass = true;
    if (hourglassSand_ >= 0) {
        hourglassSand_ = (hourglassSand_ + 1) % 3;
        if (hourglassState_ > 6)
            glass = false;
        else
            images.push_back(TableImage{TableImage::Table::Fore, kSetRoom, hourglassSand_ + 10, 0x14, 0, 0xA4, 0x10});
    }
    if (glass && hourglassState_ != 0)
        images.push_back(TableImage{TableImage::Table::Mid, kSetRoom, hourglassState_ + 2, 0x13, 0, 0xA8, 0x10});

    // The smooth motion (ours): this frame's people and images, and the last
    // frame's people (if it was this scene's)
    if (smoothScene_)
        smoothObjectsBefore_ = std::move(smoothObjects_);
    else
        smoothObjectsBefore_.clear();
    smoothScene_ = true;
    smoothObjects_ = objects_;
    smoothImages_ = images;
    ++framesDrawn_;
    frame_.pixels = cutsceneShown_ ? background_.pixels : platform::IndexedFrame().pixels;
    drawCutscene(*exe_, *graphics_, objects_, images, frame_);
    if (framesLeft_ & 1)
        draw_star(prandom(5), true);
}

// 1000:378b: a star's next colour (EGA colours 8, 7, 15...), on the room
// and, once shown, on the screen
void Play::draw_star(int star, bool onScreen)
{
    if (star < 0 || star >= 6)
        return;
    const int x = exe_->signedWord(uint16_t(kStars + star * 6));
    const int y = exe_->signedWord(uint16_t(kStars + star * 6 + 2));
    starStep_[size_t(star)] = (starStep_[size_t(star)] + 1) % 5;
    const uint8_t colour = exe_->byte(uint16_t(kStarColours + starStep_[size_t(star)]));
    if (x < 0 || y < 0 || x >= platform::IndexedFrame::kWidth || y >= platform::IndexedFrame::kHeight)
        return;
    const size_t at = size_t(y) * platform::IndexedFrame::kWidth + size_t(x);
    background_.pixels[at] = colour;
    if (onScreen && cutsceneShown_)
        frame_.pixels[at] = colour;
}

// The palette of a scene: the EGA colours, the sets' rows, the fade, a flash
void Play::showCutscenePalette(bool flash)
{
    std::array<uint8_t, 768> vga{};
    for (size_t i = 0; i < 16 * 3; ++i)
        vga[i] = exe_->byte(uint16_t(kEgaColors + i));
    // Set at the start (1000:02fe)
    const uint8_t red[3] = {0x38, 0x00, 0x0C};
    const uint8_t brown[3] = {0x30, 0x26, 0x14};
    for (size_t i = 0; i < 3; ++i) {
        vga[12 * 3 + i] = red[i];
        vga[6 * 3 + i] = brown[i];
    }
    for (const ImageSet& set : graphics_->sets) {
        if (set.images.empty())
            continue;
        for (size_t i = 0; i < 48; ++i)
            vga[size_t(set.paletteRow) * 48 + i] = set.colors[i] & 0x3F;
    }
    for (int row = 0; row < 16; ++row) {
        if (!(kFadeRows & (1 << row)))
            continue;
        for (size_t i = size_t(row) * 48; i < size_t(row) * 48 + 48; ++i)
            vga[i] = uint8_t(vga[i] > fadeRowsDim_ ? vga[i] - fadeRowsDim_ : 0);
    }
    if (flash) {
        for (size_t i = 0; i < 3; ++i)
            vga[i] = exe_->byte(uint16_t(kEgaColors + flashColor_ * 3 + i));
    }
    for (size_t i = 0; i < vga.size(); ++i)
        frame_.palette[i] = uint8_t((vga[i] << 2) | (vga[i] >> 4));
}

} // namespace pop1dos
