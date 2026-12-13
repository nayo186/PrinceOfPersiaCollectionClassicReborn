#pragma once
// Reading UTF-8 text one character at a time.

#include <string>
#include <vector>

namespace util {

// The characters of a UTF-8 text; a byte that does not start a valid
// sequence stays as it is (so plain 8-bit texts are read unchanged).
std::vector<char32_t> decodeUtf8(const std::string& text);

// One character as UTF-8.
std::string encodeUtf8(char32_t c);

} // namespace util
