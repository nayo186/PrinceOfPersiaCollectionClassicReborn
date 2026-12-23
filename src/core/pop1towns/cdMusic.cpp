// The CD's music (see cdMusic.h)

#include "core/pop1towns/cdMusic.h"

#include <algorithm>
#include <filesystem>

namespace pop1towns {

void CdMusic::setImage(const util::CdImage* image)
{
    std::lock_guard<std::mutex> lock(mutex_);
    image_ = image;
    playing_ = false;
    file_.close();
}

void CdMusic::play(int track, bool repeat)
{
    std::lock_guard<std::mutex> lock(mutex_);
    playing_ = false;
    if (!image_)
        return;
    for (const util::CdTrack& t : image_->tracks()) {
        if (t.number != track || !t.audio || t.count == 0)
            continue;
        // Each track from its own file (one for the whole disc, or one each)
        if (!file_.is_open() || t.file != track_.file) {
            file_.close();
            file_.clear();
            file_.open(std::filesystem::u8path(t.file), std::ios::binary);
        }
        if (!file_)
            return;
        track_ = t;
        repeat_ = repeat;
        sector_ = 0;
        buffer_.clear();
        used_ = 0;
        playing_ = true;
        return;
    }
}

void CdMusic::stop()
{
    std::lock_guard<std::mutex> lock(mutex_);
    playing_ = false;
}

bool CdMusic::playing() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return playing_;
}

void CdMusic::fill(int16_t* stereo, int frames)
{
    std::lock_guard<std::mutex> lock(mutex_);
    int done = 0;
    while (done < frames && playing_) {
        if (used_ >= buffer_.size()) {
            // The next sector; at the track's end, its start again or the end
            if (sector_ >= track_.count) {
                if (!repeat_) {
                    playing_ = false;
                    break;
                }
                sector_ = 0;
            }
            buffer_.resize(util::kCdAudioSectorBytes);
            file_.clear();
            file_.seekg(std::streamoff(track_.start) +
                        std::streamoff(track_.first + sector_) * util::kCdAudioSectorBytes);
            if (!file_.read(reinterpret_cast<char*>(buffer_.data()), std::streamsize(buffer_.size()))) {
                playing_ = false;
                break;
            }
            ++sector_;
            used_ = 0;
        }
        const int count = std::min(frames - done, int((buffer_.size() - used_) / 4));
        for (int k = 0; k < count * 2; ++k) {
            const uint8_t* at = buffer_.data() + used_ + size_t(k) * 2;
            stereo[done * 2 + k] = int16_t(at[0] | at[1] << 8);
        }
        used_ += size_t(count) * 4;
        done += count;
    }
    std::fill(stereo + done * 2, stereo + frames * 2, int16_t(0));
}

} // namespace pop1towns
