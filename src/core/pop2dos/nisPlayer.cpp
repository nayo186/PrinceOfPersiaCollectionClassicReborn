// What the scenes are made of (see nisPlayer.h)

#include "core/pop2dos/nisPlayer.h"

#include <algorithm>

#include "core/pop2dos/ownFont.h"
#include "core/pop2dos/translation.h"
#include "platform/audio.h"
#include "util/utf8.h"

namespace pop2dos {

namespace {
// The bar below (DS:13a0), and its picture: picture 2 of the set 25000 at
// (0x9d, 0)
constexpr Rect kCaptionBar = {157, 23, 197, 296};
// The place at the top (DS:13a8), for the scene 6
constexpr Rect kTopCaption = {10, 23, 50, 296};
constexpr int kBarSet = 25000;
constexpr int kBarPicture = 2;
// The text inside the bar, 3 rows lower (2f2e:0006), and its colours: the
// shadow one to the right, the letters, their highlight (ovl0 03574f)
constexpr int kCaptionDown = 3;
constexpr uint8_t kShadowColour = 0x00;
constexpr uint8_t kLetterColour = 0x0E;
constexpr uint8_t kHighlightColour = 0x0F;
// Over a picture (DS:13cc)
constexpr uint8_t kOverLetterColour = 0x31;
constexpr uint8_t kOverHighlightColour = 0x22;
// The fonts: the letters and their highlight (ovl0 03570b)
constexpr int kBodyFont = 10;
constexpr int kHighlightFont = 11;
// The picture area inside the frame (DS:13b0)
constexpr Rect kPictureArea = {32, 40, 152, 280};
// A fade: 64 steps, one each refresh of the VGA screen (70 a second; the
// clock goes at 60)
constexpr int kFadeSteps = 64;
constexpr int kRefreshesPerSecond = 70;
constexpr int kTicksPerSecond = 60;
// The dissolve's series of numbers starts again from this one at each step
// (ovl0 03ba0e, DS:1f1e)
constexpr uint16_t kDissolveSeed = 0x4583;

// The kind of a sound (SND): its first byte. 2: a MIDI file follows
constexpr uint8_t kMidiSound = 2;

std::string resourceName(const char* kind, int id)
{
    return std::string(kind[0] ? kind : kind + 1) + " " + std::to_string(id);
}

// Step `step` of a fade (2e0e:04e0): from + (to - from) * step / 64,
// rounded towards the colour it comes from, in the rows of `rows`
void fadeColours(NisPlayer::Palette& palette, uint16_t rows, const NisPlayer::Palette& from,
                 const NisPlayer::Palette& to, int step)
{
    for (int row = 0; row < 16; ++row) {
        if (!(rows & (1 << row)))
            continue;
        for (int k = row * 48; k < row * 48 + 48; ++k) {
            const int change = (int(to[size_t(k)]) - int(from[size_t(k)])) * step;
            const int part = change < 0 ? -(-change >> 6) : change >> 6;
            palette[size_t(k)] = uint8_t(from[size_t(k)] + part);
        }
    }
}
} // namespace

NisPlayer::NisPlayer(std::vector<Source> files, const DatFile* music, FmMusic* fm, std::vector<Source> sounds,
                     const DatFile& prince, util::BlockingTask& task)
    : task_(task), files_(std::move(files)), music_(music), fm_(fm), sounds_(std::move(sounds))
{
    if (!body_.load(prince.resource("FONT", kBodyFont)) || !highlight_.load(prince.resource("FONT", kHighlightFont)))
        throw Missing{"PRINCE.DAT: " + resourceName("FONT", kBodyFont)};
}

std::vector<uint8_t> NisPlayer::resource(const char* kind, int id) const
{
    std::string names;
    const std::vector<Source>* order[2] = {extraFirst_ ? &extra_ : &files_, extraFirst_ ? &files_ : &extra_};
    for (const auto* list : order)
    for (const Source& file : *list) {
        std::vector<uint8_t> data = file.dat->resource(kind, id);
        if (!data.empty())
            return data;
        names += (names.empty() ? "" : "/") + file.name;
    }
    throw Missing{names + ": " + resourceName(kind, id)};
}

const Shape& NisPlayer::shape(int set, int index)
{
    const int id = set + index;
    const int64_t key = int64_t(set) << 16 | uint16_t(index);
    auto found = shapes_.find(key);
    if (found != shapes_.end())
        return found->second;
    Shape shape;
    if (!decodeShape(resource("SHAP", id), shape))
        throw Missing{resourceName("SHAP", id) + " (damaged)"};
    const auto rows = setRows_.find(set);
    if (rows != setRows_.end()) {
        int row[16] = {};
        int n = 0;
        for (int bit = 0; bit < 16 && n < 16; ++bit)
            if (rows->second & (1 << bit))
                row[n++] = bit;
        for (uint8_t& pixel : shape.pixels)
            if (pixel != 0)
                pixel = uint8_t(row[pixel >> 4] << 4 | (pixel & 15));
    }
    return shapes_.emplace(key, std::move(shape)).first->second;
}

void NisPlayer::loadSet(int set, uint16_t rows)
{
    if (rows == 0xFFFF)
        setRows_.erase(set);
    else
        setRows_[set] = rows;
    // (its pictures read again)
    shapes_.erase(shapes_.lower_bound(int64_t(set) << 16), shapes_.lower_bound(int64_t(set + 1) << 16));
}

void NisPlayer::mirrorShape(int set, int index)
{
    // (a picture the set does not have: nothing, as an empty handle)
    Shape* found = nullptr;
    try {
        found = const_cast<Shape*>(&shape(set, index));
    } catch (const Missing&) {
        return;
    }
    Shape& s = *found;
    for (int y = 0; y < s.height; ++y) {
        const auto row = s.pixels.begin() + std::ptrdiff_t(y) * s.width;
        std::reverse(row, row + s.width);
    }
}

Rect NisPlayer::shapeRect(int set, int index, int top, int left)
{
    const Shape& s = shape(set, index);
    return {top, left, top + s.height, left + s.width};
}

NisPlayer::Palette NisPlayer::paletteOf(int id) const
{
    const std::vector<uint8_t> data = resource("PALT", id);
    Palette palette{};
    std::copy_n(data.begin(), std::min(data.size(), palette.size()), palette.begin());
    return palette;
}

void NisPlayer::tick()
{
    task_.wait();
    ++now_;
    if (timer_ > 0)
        --timer_;
    if (fadeTimer_ > 0)
        --fadeTimer_;
    advanceMusic();
    if (digitalId_ != 0 && now_ >= digitalEnd_)
        digitalId_ = 0;
    if (keyPressed_ && keysOn_)
        throw Ended{};
}

void NisPlayer::wait(int ticks)
{
    setTimer(ticks);
    waitTimer();
}

void NisPlayer::waitTimer()
{
    while (timer_ > 0)
        tick();
}

void NisPlayer::fade(uint16_t rows, const Palette& target, int delay)
{
    // 2e0e:03e6: from the colours now; nothing to do if they are the same
    const Palette from = palette_;
    bool same = true;
    for (int row = 0; row < 16; ++row)
        if (rows & (1 << row))
            same = same && std::equal(from.begin() + row * 48, from.begin() + row * 48 + 48, target.begin() + row * 48);
    if (same)
        return;
    // 2e0e:04e0: step n of 64 is from + (target - from) * n / 64, rounded
    // towards the colour it comes from
    int step = 0;
    for (int ticks = 1;; ++ticks) {
        const int steps = delay > 0 ? std::min(kFadeSteps, (ticks + delay - 1) / delay)
                                    : std::min(kFadeSteps, ticks * kRefreshesPerSecond / kTicksPerSecond);
        if (step < steps) {
            step = steps;
            fadeColours(palette_, rows, from, target, step);
        }
        if (step == kFadeSteps)
            return;
        tick();
    }
}

void NisPlayer::startFade(uint16_t rows, const Palette& target, int delay)
{
    fadeOn_ = true;
    fadeRows_ = rows;
    fadeFrom_ = palette_;
    fadeTo_ = target;
    fadeStep_ = 0;
    fadeDelay_ = delay;
    fadeTimer_ = 0;
}

bool NisPlayer::stepFade()
{
    if (!fadeOn_ || fadeTimer_ != 0)
        return false;
    fadeTimer_ = fadeDelay_;
    fadeColours(palette_, fadeRows_, fadeFrom_, fadeTo_, ++fadeStep_);
    if (fadeStep_ < kFadeSteps)
        return false;
    fadeOn_ = false;
    return true;
}

void NisPlayer::fadeThrough(const Canvas& picture, const Palette& target, int delay)
{
    fade(0xFFFE, Palette{}, delay);
    copyRect(picture, screen_, kPictureArea);
    fade(0xFFFF, target, delay);
}

void NisPlayer::show(const Canvas& picture)
{
    copyRect(picture, screen_, kPictureArea);
}

void NisPlayer::cut(const Canvas& picture, const Palette& palette)
{
    std::fill(palette_.begin() + 48, palette_.end(), uint8_t(0));
    show(picture);
    wait(2);
    palette_ = palette;
}

void NisPlayer::dissolve(const Canvas& picture, const Rect& rect, int ticks)
{
    const Rect r = {std::max(rect.top, 0), std::max(rect.left, 0), std::min(rect.bottom, Canvas::kHeight),
                    std::min(rect.right, Canvas::kWidth)};
    // ovl0 03bc60: the level goes from 0 to 255 in that time; 2129:13e6
    // copies the points whose number of the series is not above it. The
    // series: the low and the high byte of a word, then word * 5 + 1
    for (int elapsed = 0; elapsed < ticks; ++elapsed) {
        const int level = elapsed * 255 / std::max(ticks, 1);
        uint16_t series = kDissolveSeed;
        bool high = false;
        for (int y = r.top; y < r.bottom; ++y)
            for (int x = r.left; x < r.right; ++x) {
                const int number = high ? series >> 8 : series & 0xFF;
                if (high)
                    series = uint16_t(series * 5 + 1);
                high = !high;
                if (number <= level)
                    screen_.at(x, y) = picture.at(x, y);
            }
        tick();
    }
    copyRect(picture, screen_, r);
}

std::string NisPlayer::text(int number, int strings) const
{
    // STRL: how many texts (a byte), then each ending in a zero byte
    // (2129:8580)
    const std::vector<uint8_t> data = resource("STRL", strings);
    if (number < 1 || number > data[0])
        throw Missing{resourceName("STRL", strings) + " #" + std::to_string(number)};
    size_t at = 1;
    for (int k = 1; k < number && at < data.size(); ++k)
        while (at < data.size() && data[at++] != 0) {
        }
    std::string result;
    while (at < data.size() && data[at] != 0)
        result += char(data[at++]);
    return result;
}

void NisPlayer::dropCap(int set, int index, int top, int left)
{
    dropCap_ = {true, set, index, top, left};
}

void NisPlayer::caption(int number, int strings)
{
    const bool own = ownLetters();
    const std::string words = number == 0 ? std::string() : own ? ownWords(number, strings) : text(number, strings);
    if (topUnder_) {
        const Rect saved = screen_.clip;
        screen_.clip = kTopCaption;
        copyRect(*topUnder_, screen_, kTopCaption);
        if (own)
            drawOwnCaption(words, kLetterColour, kHighlightColour, kTopCaption, false);
        else
            drawCaptionText(words, kLetterColour, kHighlightColour, kTopCaption);
        screen_.clip = saved;
        return;
    }
    const Rect saved = screen_.clip;
    screen_.clip = kCaptionBar;
    drawShape(screen_, shape(kBarSet, kBarPicture), kCaptionBar.top, 0, false);
    if (own) {
        drawOwnCaption(words, kLetterColour, kHighlightColour, kCaptionBar, dropCap_.pending && number != 0);
        dropCap_.pending = false;
        screen_.clip = saved;
        return;
    }
    if (dropCap_.pending) {
        drawShape(screen_, shape(dropCap_.set, dropCap_.index), dropCap_.top, dropCap_.left, false);
        dropCap_.pending = false;
    }
    drawCaptionText(words, kLetterColour, kHighlightColour, kCaptionBar);
    screen_.clip = saved;
}

void NisPlayer::captionOver(int number, int strings, const Canvas& under)
{
    const bool own = ownLetters();
    const std::string words = number == 0 ? std::string() : own ? ownWords(number, strings) : text(number, strings);
    const Rect saved = screen_.clip;
    screen_.clip = kCaptionBar;
    copyRect(under, screen_, kCaptionBar);
    if (own)
        drawOwnCaption(words, kOverLetterColour, kOverHighlightColour, kCaptionBar, false);
    else
        drawCaptionText(words, kOverLetterColour, kOverHighlightColour, kCaptionBar);
    screen_.clip = saved;
}

std::string NisPlayer::ownWords(int number, int strings) const
{
    // The original's text as our letters write it: '<' and '"' are its
    // opening and closing quotes; the room left for the big first letter
    // (spaces at the start) goes, the letter's own is put back (the
    // pictures 3-7 of the frame's set: O, I, T, M, W)
    std::string english;
    const std::string original = text(number, strings);
    size_t at = 0;
    if (dropCap_.pending && !original.empty() && original[0] == ' ') {
        static const char kCapLetters[] = {'O', 'I', 'T', 'M', 'W'};
        if (dropCap_.index >= 3 && dropCap_.index <= 7)
            english += kCapLetters[dropCap_.index - 3];
        while (at < original.size() && original[at] == ' ')
            ++at;
    }
    for (; at < original.size(); ++at) {
        const char c = original[at];
        if (c == '<')
            english += "\xE2\x80\x9C";   // the opening quote
        else if (c == '"')
            english += "\xE2\x80\x9D";   // the closing one
        else
            english += c;
    }
    return translatedText("s" + std::to_string(strings) + "." + std::to_string(number), english);
}

void NisPlayer::drawOwnCaption(const std::string& words, uint8_t letters, uint8_t highlight, const Rect& bar,
                               bool withCap)
{
    const OwnFont& font = sceneFont();
    const Rect box = {bar.top + kCaptionDown, bar.left, bar.bottom, bar.right};
    const int boxWidth = box.right - box.left;
    const int boxHeight = box.bottom - box.top;
    // The big first letter: the original's picture if it is that letter,
    // else ours; without either, it stays in the text
    const std::vector<char32_t> all = util::decodeUtf8(words);
    std::string body = words;
    int capWidth = 0;
    const Shape* capPicture = nullptr;
    char32_t cap = 0;
    if (withCap && !all.empty()) {
        cap = util::upperCase(all[0]);
        // (a Cyrillic letter of the same shape as a picture's: О, Т)
        const char32_t latin = util::latinTwin(cap) != 0 ? util::latinTwin(cap) : cap;
        static const char32_t kCapLetters[] = {U'O', U'I', U'T', U'M', U'W'};
        for (int k = 0; k < 5; ++k)
            if (kCapLetters[k] == latin)
                capPicture = &shape(dropCap_.set, 3 + k);
        capWidth = capPicture != nullptr ? capPicture->width : capitalFont().capitalWidth(cap);
        if (capWidth > 0)
            body = words.substr(util::encodeUtf8(all[0]).size());
        else
            cap = 0;
    }
    const int capIndent = cap != 0 ? capWidth + 1 : 0;
    // The lines: up to a new line, or what fits, cut at a space; the first
    // after the big letter
    std::vector<std::string> lines;
    std::vector<std::string> paragraphs(1);
    for (const char c : body) {
        if (c == '\r' || c == '\n')
            paragraphs.emplace_back();
        else
            paragraphs.back() += c;
    }
    for (const std::string& paragraph : paragraphs) {
        std::string line;
        size_t at = 0;
        while (at <= paragraph.size()) {
            size_t end = paragraph.find(' ', at);
            if (end == std::string::npos)
                end = paragraph.size();
            const std::string word = paragraph.substr(at, end - at);
            at = end + 1;
            if (word.empty())
                continue;
            const std::string longer = line.empty() ? word : line + " " + word;
            const int indent = lines.empty() ? capIndent : 0;
            if (!line.empty() && font.width(longer) + indent > boxWidth) {
                lines.push_back(line);
                line = word;
            } else {
                line = longer;
            }
        }
        lines.push_back(line);
    }
    const int lineHeight = font.above() + font.below() + font.lineSpace();
    const int total = lineHeight * int(lines.size()) - font.lineSpace();
    const int top = box.top + (boxHeight >> 1) + (boxHeight & 1) - (total >> 1) - (total & 1);
    // Three times, as the original: the shadow one point to the right, the
    // letters, their highlight; then the big letter
    for (int pass = 0; pass < 3; ++pass)
        for (size_t k = 0; k < lines.size(); ++k) {
            const int indent = k == 0 ? capIndent : 0;
            const int width = font.width(lines[k]) + indent;
            const int left = box.left + (boxWidth >> 1) - (width >> 1);
            const int y = top + int(k) * lineHeight;
            if (pass == 0)
                font.draw(screen_, lines[k], y, left + indent + 1, kShadowColour);
            else if (pass == 1)
                font.draw(screen_, lines[k], y, left + indent, letters);
            else
                font.drawHighlight(screen_, lines[k], y, left + indent, highlight);
            if (pass == 2 && k == 0 && cap != 0) {
                if (capPicture != nullptr)
                    drawShape(screen_, *capPicture, dropCap_.top, left, false);
                else
                    capitalFont().drawCapital(screen_, cap, dropCap_.top, left);
            }
        }
}

void NisPlayer::drawCaptionText(const std::string& words, uint8_t letters, uint8_t highlight, const Rect& bar)
{
    // 2129:64fe: the lines (2129:537a: up to a '\r', or what fits, cut
    // after a space or a '-'), centred one under the other in the bar
    const Rect box = {bar.top + kCaptionDown, bar.left, bar.bottom, bar.right};
    const int boxWidth = box.right - box.left;
    const int boxHeight = box.bottom - box.top;
    std::vector<std::string> lines;
    size_t at = 0;
    while (at < words.size()) {
        size_t length = 0, cut = 0;
        int width = 0;
        while (at + length < words.size()) {
            width += body_.width(std::string(1, words[at + length]));
            if (width > boxWidth) {
                length = cut != 0 ? cut : length;
                break;
            }
            const char c = words[at + length++];
            if (c == '\r')
                break;
            if (c == '-' || c == ' ' || (at + length < words.size() && words[at + length] == ' '))
                cut = length;
        }
        if (length == 0)
            break;
        lines.push_back(words.substr(at, length));
        at += length;
    }
    const int lineHeight = body_.above() + body_.below() + body_.lineSpace();
    const int total = lineHeight * int(lines.size()) - body_.lineSpace();
    const int top = box.top + (boxHeight >> 1) + (boxHeight & 1) - (total >> 1) - (total & 1);
    // Three times: the shadow one point to the right, the letters, and their
    // highlight with the other font
    const struct {
        const Font& font;
        int right;
        uint8_t colour;
    } passes[] = {{body_, 1, kShadowColour}, {body_, 0, letters}, {highlight_, 0, highlight}};
    for (const auto& pass : passes)
        for (size_t k = 0; k < lines.size(); ++k) {
            const int width = pass.font.width(lines[k]);
            const int left = box.left + pass.right + (boxWidth >> 1) - (width >> 1);
            pass.font.draw(screen_, lines[k], top + int(k) * lineHeight, left, pass.colour);
        }
}

void NisPlayer::playSound(int id)
{
    if (music_ == nullptr || music_->resource("\0SND", id).empty()) {
        playDigital(id);
        return;
    }
    auto found = songs_.find(id);
    if (found == songs_.end()) {
        // SND: its kind, then a standard MIDI file; or the speaker's (its
        // time and marks kept as a song's)
        const std::vector<uint8_t> data = music_->resource("\0SND", id);
        std::unique_ptr<util::MidiSong> song;
        std::string why;
        if (data.size() > 1 && data[0] == kMidiSound) {
            song = std::make_unique<util::MidiSong>();
            if (!util::readMidiFile(data.data() + 1, data.size() - 1, *song, why))
                song.reset();
        } else if (speaker_ != nullptr) {
            auto tune = std::make_unique<SpeakerTune>();
            if (readSpeakerTune(data, *tune)) {
                song = std::make_unique<util::MidiSong>(tune->timeline);
                tunes_[id] = std::move(tune);
            }
        }
        found = songs_.emplace(id, std::move(song)).first;
    }
    if (!found->second)
        return;
    song_ = found->second.get();
    songId_ = id;
    songStart_ = now_;
    nextCue_ = 0;
    // A song started sets the mark back to 0 (2129:3668), also in the middle
    // of a scene (the ship's storm waits for the marks of its own song)
    mark_ = 0;
    const auto tune = tunes_.find(id);
    tune_ = tune != tunes_.end() ? tune->second.get() : nullptr;
    if (speaker_ != nullptr && tune_ != nullptr) {
        speaker_->play(tune_, speakerVolume_);
    } else if (fm_ != nullptr) {
        fm_->play(song_);
    } else {
        platform::stopMidi();
        platform::playMidi(*song_);
    }
}

void NisPlayer::playGameSong(const DatFile* songs, int piece)
{
    const int id = 10000 + piece;
    if (songs == nullptr)
        return;
    // (kept apart from the scenes' songs: by a negative number)
    auto found = songs_.find(-id);
    if (found == songs_.end()) {
        // its kind (the top bit: it loops), then a standard MIDI file; or
        // the speaker's
        const std::vector<uint8_t> data = songs->resource("\0SND", id);
        std::unique_ptr<util::MidiSong> song;
        std::string why;
        if (data.size() > 1 && (data[0] & 0x7F) == kMidiSound) {
            song = std::make_unique<util::MidiSong>();
            if (!util::readMidiFile(data.data() + 1, data.size() - 1, *song, why))
                song.reset();
        } else if (speaker_ != nullptr) {
            auto tune = std::make_unique<SpeakerTune>();
            if (readSpeakerTune(data, *tune)) {
                song = std::make_unique<util::MidiSong>(tune->timeline);
                tunes_[-id] = std::move(tune);
            }
        }
        found = songs_.emplace(-id, std::move(song)).first;
    }
    if (song_ != nullptr)
        stopSongOut();
    song_ = nullptr;
    tune_ = nullptr;
    songId_ = 0;
    if (!found->second)
        return;
    song_ = found->second.get();
    songId_ = id;
    songStart_ = now_;
    nextCue_ = 0;
    mark_ = 0;
    const auto tune = tunes_.find(-id);
    tune_ = tune != tunes_.end() ? tune->second.get() : nullptr;
    if (speaker_ != nullptr && tune_ != nullptr) {
        speaker_->play(tune_, speakerVolume_);
    } else if (fm_ != nullptr) {
        fm_->play(song_);
    } else {
        platform::stopMidi();
        platform::playMidi(*song_);
    }
}

void NisPlayer::stopSongOut()
{
    if (speaker_ != nullptr)
        speaker_->stop();
    else if (fm_ != nullptr)
        fm_->stop();
    else
        platform::stopMidi();
}

void NisPlayer::setMusic(const DatFile* music, FmMusic* fm, SpeakerSound* speaker, bool digital, float volume)
{
    speakerVolume_ = volume;
    if (speaker_ != nullptr)
        speaker_->setVolume(volume);
    if (music == music_ && fm == fm_ && speaker == speaker_ && digital == digitalOn_)
        return;
    const int id = song_ != nullptr ? songId_ : 0;
    const uint32_t started = songStart_;
    const double fromMs = double(now_ - songStart_) * 1000.0 / kTicksPerSecond;
    if (song_ != nullptr)
        stopSongOut();
    if (digital != digitalOn_ && digitalId_ != 0) {
        platform::stopSamples();
        digitalId_ = 0;
    }
    if (music != music_) {
        songs_.clear();   // its songs were of the other file
        tunes_.clear();
    }
    music_ = music;
    fm_ = fm;
    speaker_ = speaker;
    digitalOn_ = digital;
    song_ = nullptr;
    tune_ = nullptr;
    songId_ = 0;
    if (id == 0 || music_ == nullptr || music_->resource("\0SND", id).empty())
        return;
    // The same song in the new file, from the same point, its marks as they were
    const int mark = mark_;
    const size_t cue = nextCue_;
    playSound(id);
    if (song_ == nullptr)
        return;
    songStart_ = started;
    mark_ = mark;
    nextCue_ = std::min(cue, song_->cuePoints.size());
    if (speaker_ != nullptr && tune_ != nullptr)
        speaker_->play(tune_, speakerVolume_, fromMs);
    else if (fm_ != nullptr)
        fm_->play(song_, false, fromMs);
    else
        platform::playMidi(*song_, fromMs);
}

void NisPlayer::playDigital(int id)
{
    if (!digitalOn_)
        return;
    auto found = digital_.find(id);
    if (found == digital_.end()) {
        std::unique_ptr<DigitalSound> sound;
        for (const Source& file : sounds_) {
            const std::vector<uint8_t> data = file.dat->resource("\0SND", id);
            if (data.empty())
                continue;
            sound = std::make_unique<DigitalSound>();
            if (!decodeDigitalSound(data, *sound))
                sound.reset();
            break;
        }
        found = digital_.emplace(id, std::move(sound)).first;
    }
    if (!found->second)
        return;
    const DigitalSound& sound = *found->second;
    platform::playSamples(sound.samples, sound.rate);
    digitalId_ = id;
    digitalEnd_ = now_ + uint32_t((uint64_t(sound.samples.size()) * kTicksPerSecond + uint64_t(sound.rate) - 1) /
                                  uint64_t(sound.rate));
}

void NisPlayer::advanceMusic()
{
    // The marks the song has passed, counted with the scene's ticks (as the
    // game's driver sets DS:2087 when it plays one)
    if (song_ == nullptr)
        return;
    const double ms = double(now_ - songStart_) * 1000.0 / kTicksPerSecond;
    while (nextCue_ < song_->cuePoints.size() && song_->cuePoints[nextCue_].timeMs <= ms) {
        const std::vector<uint8_t>& text = song_->cuePoints[nextCue_++].text;
        if (!text.empty())
            mark_ = text[0];
    }
    if (ms >= song_->lengthMs) {
        song_ = nullptr;
        songId_ = 0;
    }
}

void NisPlayer::waitMark(int mark)
{
    while (song_ != nullptr && mark_ < mark)
        tick();
}

void NisPlayer::waitWhilePlaying(int id)
{
    while (soundPlaying(id))
        tick();
}

void NisPlayer::stopSound(int id)
{
    if (song_ != nullptr && (id == 0 || songId_ == id)) {
        stopSongOut();
        song_ = nullptr;
        tune_ = nullptr;
        songId_ = 0;
    }
    if (digitalId_ != 0 && (id == 0 || digitalId_ == id)) {
        platform::stopSamples();
        digitalId_ = 0;
    }
}

void NisPlayer::voice(int ticks, int sound)
{
    if (sounds_.empty() || !digitalOn_)
        soundEnd_ = now_ + uint32_t(ticks);
    else
        playSound(sound);
}

void NisPlayer::waitVoice(int sound)
{
    if (!sounds_.empty() && digitalOn_) {
        waitWhilePlaying(sound);
        return;
    }
    while (now_ < soundEnd_)
        tick();
}

void NisPlayer::say(int ticks, int sound, int text, int strings)
{
    caption(text, strings);
    voice(ticks, sound);
    waitVoice(sound);
}

} // namespace pop2dos
