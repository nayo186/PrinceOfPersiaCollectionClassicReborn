// The title (see titleScene.h), as ovl0 255a:0708 plays its scene 4

#include "core/pop2dos/titleScene.h"

#include "core/pop2dos/animation.h"

namespace pop2dos {

namespace {
// The set of the pictures (TRANS.DAT), the animation and the colours
constexpr int kSet = 25000;
constexpr int kClouds = 25012;
constexpr int kColours = 25002;
// The songs: the story's second one, if it still plays, or the title's own
constexpr int kStorySong = 25011;
constexpr int kTitleSong = 25016;
// The colour of the sky, and the still clouds: picture, top, left
constexpr uint8_t kSkyColour = 0x10;
constexpr struct {
    int index, top, left;
} kStillClouds[] = {{0x140, 0, 0x76}, {0x141, 0x3C, 0x49}, {0x142, 0x20, -41}};
// The names: "Prince of Persia 2", "The Shadow and the Flame"; and what is
// kept under the first one to clear them (ovl0 03a90e, number 0)
constexpr struct {
    int index, top, left;
} kName = {0x138, 0x44, 0x2B}, kSubtitle = {0x139, 0x35, 0x3A}, kKept = {0x138, 0x35, 0x2B};
// The music's marks (DS:2087) and what the scene writes in their place
// once it has done what they ask
enum Mark : uint8_t {
    kBegin = 0x64,          // the colours fade in (number 0 waits for it)
    kShowName = 0x65,
    kClearName = 0x66,
    kShowSubtitle = 0x67,
    kClearSubtitle = 0x68,
    kToBlack = 0x69,
    kNameShown = 0x72,
    kSubtitleShown = 0x73,
    kCleared = 0x78,
    kGoingBlack = 0x62,
};
// The scene's function is called with this number after each frame (DS:6934)
constexpr int kAfterFrame = 2;
// The fades go a step each tick
constexpr int kFadeDelay = 1;

void title(NisPlayer& nis)
{
    Canvas& screen = nis.screen();
    nis.blackPalette();
    fillRect(screen, screen.clip, 0);
    if (!nis.soundPlaying(kStorySong))
        nis.playSound(kTitleSong);
    fillRect(screen, screen.clip, kSkyColour);
    for (const auto& cloud : kStillClouds)
        drawShape(screen, nis.shape(kSet, cloud.index), cloud.top, cloud.left, true);
    const NisPlayer::Palette colours = nis.paletteOf(kColours);

    Canvas kept;
    Rect keptRect{};
    Animation clouds(nis, kClouds, kSet);
    // ovl0 03a90e: the scene's function
    clouds.setCall([&](Animation& animation, int number) {
        if (number == 0) {
            // At the start: what is under the name kept, the colours fade
            // in, once the music has reached its mark
            keptRect = nis.shapeRect(kSet, kKept.index, kKept.top, kKept.left);
            kept = screen;
            nis.startFade(0xFFFF, colours, kFadeDelay);
            nis.waitMark(kBegin);
            return false;
        }
        if (number != kAfterFrame)
            return false;
        switch (nis.mark()) {
        case kShowName:
            drawShape(screen, nis.shape(kSet, kName.index), kName.top, kName.left, true);
            nis.setMark(kNameShown);
            [[fallthrough]];
        case kNameShown:
            drawShape(animation.picture(), nis.shape(kSet, kName.index), kName.top, kName.left, true);
            break;
        case kShowSubtitle:
            drawShape(screen, nis.shape(kSet, kSubtitle.index), kSubtitle.top, kSubtitle.left, true);
            nis.setMark(kSubtitleShown);
            [[fallthrough]];
        case kSubtitleShown:
            drawShape(animation.picture(), nis.shape(kSet, kSubtitle.index), kSubtitle.top, kSubtitle.left,
                      true);
            break;
        case kClearName:
        case kClearSubtitle: {
            // Still shown until the next frame is due; then the screen as it
            // was under it, and the window drawn again without it
            const auto& shown = nis.mark() == kClearName ? kName : kSubtitle;
            drawShape(animation.picture(), nis.shape(kSet, shown.index), shown.top, shown.left, true);
            copyRect(animation.picture(), screen, animation.window());
            while (nis.now() < animation.nextFrame())
                nis.tick();
            copyRect(kept, screen, keptRect);
            nis.setMark(kCleared);
            animation.redraw();
            break;
        }
        case kToBlack:
            nis.startFade(0xFFFF, NisPlayer::Palette{}, kFadeDelay);
            nis.setMark(kGoingBlack);
            break;
        default:
            break;
        }
        return nis.mark() == kGoingBlack && !nis.fading();
    });
    clouds.callAfterFrames(kAfterFrame);
    // Stopped by the scene's function: as by a key
    if (clouds.play())
        throw NisPlayer::Ended{};
}
} // namespace

void playTitle(NisPlayer& nis)
{
    bool ended = false;
    try {
        title(nis);
    } catch (const NisPlayer::Ended&) {
        ended = true;
    }
    if (!ended)
        return;
    // ovl0 2ab1:0be4 on a key: the colours to black, the screen cleared,
    // the sounds stopped
    nis.keysOff();
    nis.fade(0xFFFF, NisPlayer::Palette{});
    fillRect(nis.screen(), nis.screen().clip, 0);
    nis.keysOn();
    nis.stopSound(0);
    throw NisPlayer::Ended{};
}

} // namespace pop2dos
