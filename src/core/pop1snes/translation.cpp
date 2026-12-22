#include "core/pop1snes/translation.h"

#include "util/utf8.h"

namespace pop1snes {

bool Translation::load(const std::string& path, std::string& error)
{
    active_ = texts_.load(path, error);
    return active_;
}

const std::string* Translation::find(const std::string& key) const
{
    return active_ ? texts_.find(key) : nullptr;
}

std::vector<uint8_t> Translation::codes(util::SnesPpu& ppu, const std::string& key)
{
    const std::string* text = find(key);
    return text ? encode(ppu, *text) : std::vector<uint8_t>{};
}

std::vector<uint8_t> Translation::encode(util::SnesPpu& ppu, const std::string& text)
{
    std::vector<uint8_t> out;
    for (const char32_t c : util::decodeUtf8(text))
        out.push_back(c == U'|' ? uint8_t(0x0d) : letters_.code(ppu, c));
    return out;
}

std::vector<uint8_t> Translation::encode(util::SnesPpu& ppu, const std::u32string& line)
{
    std::vector<uint8_t> out;
    for (const char32_t c : line)
        out.push_back(letters_.code(ppu, c));
    return out;
}

std::vector<std::u32string> Translation::lines(const std::string& key, size_t width) const
{
    std::vector<std::u32string> result;
    const std::string* text = find(key);
    if (!text)
        return result;
    std::u32string line, word;
    auto endWord = [&] {
        if (word.empty())
            return;
        if (!line.empty() && line.size() + 1 + word.size() > width) {
            result.push_back(line);
            line.clear();
        }
        if (!line.empty())
            line += U' ';
        line += word;
        word.clear();
    };
    for (const char32_t c : util::decodeUtf8(*text)) {
        if (c == U' ') {
            endWord();
        } else if (c == U'|') {
            endWord();
            result.push_back(line);
            line.clear();
        } else {
            word += c;
        }
    }
    endWord();
    if (!line.empty())
        result.push_back(line);
    return result;
}

void Translation::fontLoaded(util::SnesPpu& ppu, uint16_t vramWord, const std::vector<uint8_t>& freeCodes)
{
    if (active_)
        letters_.fontLoaded(ppu, vramWord, freeCodes);
}

} // namespace pop1snes
