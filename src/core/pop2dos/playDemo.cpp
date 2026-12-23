// The demonstration (see play.h): the level played by the keys recorded in
// PRINCE.DAT, as 1db8 plays them. After the level's start, each frame
// (12dc:12ca for the prince, 12dc:1258 for the others), the keys recorded
// for Char replace those of the keyboard or of its mind.
//
// The recording: its level (a byte), how many frames (a word), how many bytes
// of keys follow (a word); then, for each frame where some keys change, the
// frame (a word), how many (a byte) and for each whose (a byte: the slot, 5
// the prince) and its keys (a word: 2 bits each for forward, backward, up
// and down, the key + 1; 5 bits for Shift, the key + 2).

#include "core/pop2dos/play.h"

namespace pop2dos {

namespace {
uint16_t wordAt(const std::vector<uint8_t>& bytes, size_t at)
{
    return at + 1 < bytes.size() ? uint16_t(bytes[at] | bytes[at + 1] << 8) : 0;
}
} // namespace

bool Play::demoOver() const
{
    // 1db8:000c: its frames are over
    return !demo_.empty() && demoFrame_ >= wordAt(demo_, 1);
}

void Play::demoApply(uint16_t keys)
{
    // 1db8:01bc
    ctrlForward_ = int8_t((keys & 3) - 1);
    ctrlBackward_ = int8_t(((keys >> 2) & 3) - 1);
    ctrlUp_ = int8_t(((keys >> 4) & 3) - 1);
    ctrlDown_ = int8_t(((keys >> 6) & 3) - 1);
    ctrlShift_ = int8_t(((keys >> 8) & 0x1f) - 2);
}

void Play::demoKeys()
{
    // 1db8:0064: the keys of this frame recorded for Char, if any; then
    // those it holds
    const int slot = char_.slot == 10 ? 5 : char_.slot;
    if (slot < 0 || slot > 5)
        return;
    if (wordAt(demo_, 3) > demoAt_) {
        size_t at = size_t(demoAt_) + 5;
        if (wordAt(demo_, at) < demoFrame_) {
            // 1db8:020a: the next frame's
            demoAt_ += (at + 2 < demo_.size() ? demo_[at + 2] + 1 : 1) * 3;
            demoIndex_ = 0;
            at = size_t(demoAt_) + 5;
        }
        if (at + 2 < demo_.size() && wordAt(demo_, at) == demoFrame_ && demo_[at + 2] > demoIndex_) {
            const size_t entry = at + 3 + size_t(demoIndex_) * 3;
            if (entry + 2 < demo_.size() && demo_[entry] == slot) {
                demoHeld_[size_t(slot)] = wordAt(demo_, entry + 1);
                ++demoIndex_;
            }
        }
    }
    demoApply(demoHeld_[size_t(slot)]);
}

} // namespace pop2dos
