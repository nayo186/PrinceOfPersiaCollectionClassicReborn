#pragma once

// What the game's scenes (NIS.DAT: the presentation, the story between the
// levels) are made of, as PRINCE.EXE does it (docs/POP2_EXE.md, "Las
// escenas"): the clock of 60 ticks a second (2129:7ee7), its timer 0
// (DS:24dc), palette fades of 64 steps (2e0e:037e), the dissolve that
// uncovers a picture (ovl0 2b96:0000), the text of the bar below
// (ovl0 03574f) and the sounds' times.
//
// A scene is written as the game's code, with its waits: it runs in a
// util::BlockingTask and each wait gives back one tick. A key pressed ends
// it: the waits throw Ended, as the game's checks of a key (2f74:009c).
// The music is played by the Sound Blaster Pro's FM chip (fmMusic.h, the
// songs of NISMIDI.DAT) or, without its files, by the system's synthesizer
// (the General MIDI songs of NIS3VC.DAT); its cue points are the marks the
// scenes wait for (DS:2087), counted with the scene's own ticks. The voices and sounds are the digital
// ones (NISDIGI.DAT, DIGISND.DAT), as with a Sound Blaster; their ends are
// counted with the ticks too.

#include <array>
#include <cstdint>
#include <memory>
#include <map>
#include <string>
#include <vector>

#include "core/pop2dos/canvas.h"
#include "core/pop2dos/datFile.h"
#include "core/pop2dos/digitalSound.h"
#include "core/pop2dos/speakerSound.h"
#include "core/pop2dos/fmMusic.h"
#include "core/pop2dos/font.h"
#include "core/pop2dos/shape.h"
#include "util/blockingTask.h"
#include "util/midiFile.h"

namespace pop2dos {

class NisPlayer {
public:
    // Thrown by the waits when a key ends the scene
    struct Ended {};
    // Thrown when a picture, a palette or a text is missing in the files
    struct Missing {
        std::string what;
    };

    // A palette as the VGA keeps it: 256 colours of three values 0-63
    using Palette = std::array<uint8_t, 768>;

    // A .DAT file and its name (for the messages)
    struct Source {
        std::string name;
        const DatFile* dat = nullptr;
    };

    // The scenes' pictures, palettes, texts and animations are looked for
    // in `files`, in that order (the game asks all its open files); the
    // music in `music` (none: no music, as with no sound card), played by
    // `fm` (none: by the system's MIDI synthesizer), the voices
    // and sounds in `sounds` (none: the voices last their time, as with no
    // digital sound); the fonts in `prince` (PRINCE.DAT). All must outlive
    // the player. The scene runs in `task`.
    NisPlayer(std::vector<Source> files, const DatFile* music, FmMusic* fm, std::vector<Source> sounds,
              const DatFile& prince, util::BlockingTask& task);

    // The screen and its colours as they are now
    const Canvas& screen() const { return screen_; }
    Canvas& screen() { return screen_; }
    const Palette& palette() const { return palette_; }
    // A key was pressed: the scene ends at its next wait
    void keyPressed() { keyPressed_ = true; }
    // The songs from now on: from `music` (null: none), by the FM chip `fm`,
    // the speaker `speaker` (its songs, kind 0) or, with neither, by the
    // system's MIDI synthesizer, at `volume` (0 to 1, the speaker's); with
    // `digital` false the voices are not heard (they last their time, as
    // with no digital sound). The song playing goes on, the new file's of
    // the same number, from where it was
    void setMusic(const DatFile* music, FmMusic* fm, SpeakerSound* speaker, bool digital, float volume);
    // From now on the keys end nothing (2e0e:064a clears the key check
    // before its last fade); keysOn() lets them end the next scene
    void keysOff() { keysOn_ = false; }
    void keysOn()
    {
        keysOn_ = true;
        keyPressed_ = false;
    }

    // The picture `index` of the set `set` (SHPL set: SHAP set + index)
    const Shape& shape(int set, int index);
    // The set `set` loaded for the palette rows `rows` (a bit a row; ovl0
    // 0355ae writes them in its SHPL): each pixel's high 4 bits become those
    // rows in order, as pictureSet.h (2129:0afe). All 16 rows unless said
    void loadSet(int set, uint16_t rows);
    // Turns that picture round in place (1000:1414, 1447: as the scenes do
    // to their pictures in memory; it stays so until forgetShapes())
    void mirrorShape(int set, int index);
    // The pictures read again from their files when next used (a set
    // loaded again, ovl0 0355ae)
    void forgetShapes()
    {
        shapes_.clear();
        setRows_.clear();
    }
    // The place of that picture drawn at (top, left) (ovl0 0396e7)
    Rect shapeRect(int set, int index, int top, int left);
    // A palette (PALT)
    Palette paletteOf(int id) const;
    // More files looked in after the others, in that order (those the game
    // has open when a scene between levels uses their pictures)
    // (`first`: looked in before the scenes' own files)
    void setExtraSources(std::vector<Source> sources, bool first = false)
    {
        extra_ = std::move(sources);
        extraFirst_ = first;
    }
    void setExtraFirst(bool first) { extraFirst_ = first; }
    // A resource of the scenes' files; throws Missing if there is none
    std::vector<uint8_t> resource(const char* kind, int id) const;
    // All colours black at once (2129:79a3), or those of a palette
    void blackPalette() { palette_.fill(0); }
    void setPalette(const Palette& palette) { palette_ = palette; }

    // One tick (1/60 s): the scene waits for the next one. Counts the
    // timers down and the music on; throws Ended if a key was pressed
    void tick();
    // The ticks since the start (DS:24e4)
    uint32_t now() const { return now_; }
    // Sets the timer 0 to that many ticks and waits until it runs out
    // (2f74:0158)
    void wait(int ticks);
    // Sets the timer 0 without waiting (DS:24dc), and waits for it (2f74:0104)
    void setTimer(int ticks) { timer_ = ticks; }
    void waitTimer();

    // Fades the colours of the palette's rows in `rows` (a bit a row of 16
    // colours; 0xffff all, 0xfffe all but the first) to `target`, in 64
    // steps: one each refresh of the VGA screen (70 a second), or with a
    // `delay`, one every that many ticks (its timer 3, DS:24e2)
    void fade(uint16_t rows, const Palette& target, int delay = 0);
    // A fade that goes on by itself (2e0e:03e6): each stepFade() makes its
    // next step, if `delay` ticks have passed since the last one (its timer
    // 3, DS:24e2; 2e0e:04e0). stepFade() is true when the last one is made
    void startFade(uint16_t rows, const Palette& target, int delay);
    bool stepFade();
    bool fading() const { return fadeOn_; }
    // Fades to black and back to `target` with the picture area of
    // `picture` copied to the screen in between (ovl0 03955d), each fade
    // with that `delay` (see fade())
    void fadeThrough(const Canvas& picture, const Palette& target, int delay = 0);

    // The picture area of `picture` on the screen at once (ovl0 03953e)
    void show(const Canvas& picture);
    // A cut to it: all colours but the first 16 black, the picture area
    // copied, 2 ticks, then the colours of `palette` at once (ovl0 0394f2)
    void cut(const Canvas& picture, const Palette& palette);

    // Uncovers the rectangle of `picture` on the screen point by point in
    // that many ticks (the dissolve, ovl0 0395b1, 2129:13e6)
    void dissolve(const Canvas& picture, const Rect& rect, int ticks);

    // The bar below: drawn again with the text `number` of the STRL `strings`
    // (0: none), and the big first letter set by dropCap() (ovl0 03574f)
    void caption(int number, int strings);
    // The same over the picture `under` (DS:13cc set: the bar's place taken
    // from it, DS:2b20), its letters in colours 0x31 and 0x22
    void captionOver(int number, int strings, const Canvas& under);
    // From now on the captions (also those of say()) at the top of the
    // screen over `under` (DS:13ce set: the place DS:13a8, taken from the
    // copy DS:2b22), or in the bar again (null)
    void captionsAtTop(const Canvas* under) { topUnder_ = under; }
    // The big first letter drawn with the next caption: picture `index` of
    // the set `set` at (top, left) (DS:692c-6932)
    void dropCap(int set, int index, int top, int left);

    // The sound `id` (SND) starts (2129:840e): a song of the music file in
    // place of the one playing, or a digital sound in place of the one
    // playing; if there is none, nothing plays
    void playSound(int id);
    // A song of the game's music, `songs` (MIDISND.DAT, or the speaker's
    // IBMSND.DAT), as 1dee:053c starts piece `piece` (its SND 10000 +
    // piece): the hall of fame's and the credits'. stopSound(10000 + piece)
    // stops it
    void playGameSong(const DatFile* songs, int piece);
    // The sound `id` is playing, or any if it is 0 (2129:8426, 2129:33ce)
    bool soundPlaying(int id) const
    {
        return (song_ != nullptr && (id == 0 || songId_ == id)) || (digitalId_ != 0 && (id == 0 || digitalId_ == id));
    }
    // Waits until the music reaches the mark `mark`, or while no sound
    // plays (ovl0 0356d5): with no music it goes on at once
    void waitMark(int mark);
    // Waits while the sound `id` (0: any) plays (2f74:0176)
    void waitWhilePlaying(int id);
    // The sound `id` stops, or every sound if it is 0 (2129:83d2, 2129:3320)
    void stopSound(int id);
    // The last mark the music reached (DS:2087); the scenes also write it
    uint8_t mark() const { return mark_; }
    void setMark(uint8_t mark) { mark_ = mark; }

    // A voice (SND `sound`) starts; with no digital sound it lasts `ticks`
    // (ovl0 03563c). waitVoice() waits for its end (ovl0 035684)
    void voice(int ticks, int sound);
    void waitVoice(int sound);
    // A voice with the caption `text` of `strings`, waited for (ovl0 0396b9)
    void say(int ticks, int sound, int text, int strings);

private:
    std::string text(int number, int strings) const;
    void drawCaptionText(const std::string& text, uint8_t letters, uint8_t highlight, const Rect& bar);
    // Ours: the text `number` of `strings`, translated, for our letters
    std::string ownWords(int number, int strings) const;
    // Ours: the same with our letters (ownFont.h); with the page's big first
    // letter when one is waiting (its picture if it is the original's, else
    // ours)
    void drawOwnCaption(const std::string& words, uint8_t letters, uint8_t highlight, const Rect& bar, bool withCap);
    void advanceMusic();
    void playDigital(int id);

    std::vector<Source> files_;
    std::vector<Source> extra_;
    const Canvas* topUnder_ = nullptr;
    bool extraFirst_ = false;
    const DatFile* music_ = nullptr;
    FmMusic* fm_ = nullptr;
    SpeakerSound* speaker_ = nullptr;
    bool digitalOn_ = true;
    float speakerVolume_ = 1;
    std::map<int, std::unique_ptr<SpeakerTune>> tunes_;   // the speaker's songs read
    const SpeakerTune* tune_ = nullptr;                    // the one playing
    // The song line's device stops
    void stopSongOut();
    std::vector<Source> sounds_;
    util::BlockingTask& task_;
    Font body_, highlight_;
    std::map<int64_t, Shape> shapes_;   // by set (high 16 bits) and index
    std::map<int, uint16_t> setRows_;   // the rows of the sets loaded with fewer
    Canvas screen_;
    Palette palette_{};
    bool keyPressed_ = false;
    bool keysOn_ = true;
    uint32_t now_ = 0;        // ticks since the start (DS:24e4)
    int timer_ = 0;           // the timer 0 (DS:24dc)
    uint32_t soundEnd_ = 0;   // when the voice ends with no digital sound (DS:2b1c)
    // The digital sounds read, the one playing and when it ends
    std::map<int, std::unique_ptr<DigitalSound>> digital_;
    int digitalId_ = 0;
    uint32_t digitalEnd_ = 0;
    // The fade that goes on by itself, and its timer (DS:24e2)
    bool fadeOn_ = false;
    uint16_t fadeRows_ = 0;
    Palette fadeFrom_{}, fadeTo_{};
    int fadeStep_ = 0, fadeDelay_ = 0, fadeTimer_ = 0;
    // The music: the songs read, the one playing, from when, its next mark
    std::map<int, std::unique_ptr<util::MidiSong>> songs_;
    const util::MidiSong* song_ = nullptr;
    int songId_ = 0;
    uint32_t songStart_ = 0;
    size_t nextCue_ = 0;
    uint8_t mark_ = 0;
    struct Cap {
        bool pending = false;
        int set = 0, index = 0, top = 0, left = 0;
    } dropCap_;
};

} // namespace pop2dos
