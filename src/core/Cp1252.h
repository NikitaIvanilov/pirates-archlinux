#pragma once

#include <cstddef>

namespace Cp1252 {

inline constexpr char32_t s_special[] = {
    0x20AC, 0x0000, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x0000, 0x017D, 0x0000,
    0x0000, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x0000, 0x017E, 0x0178,
};

// Undefined Windows-1252 byte positions are rejected, never converted to C1 controls.
inline bool DecodeByte(unsigned char byte, char32_t* output) {
    if (output == nullptr || byte == 0) {
        return false;
    }
    if (byte < 0x80 || byte >= 0xA0) {
        *output = static_cast<char32_t>(byte);
        return true;
    }
    const char32_t decoded = s_special[byte - 0x80];
    if (decoded == 0) {
        return false;
    }
    *output = decoded;
    return true;
}

// Exact Windows-1252 encoding for source-key compatibility.
inline bool EncodeByte(char32_t codePoint, unsigned char* output) {
    if (output == nullptr || codePoint == 0 || codePoint > 0x10FFFF ||
        (codePoint >= 0xD800 && codePoint <= 0xDFFF)) {
        return false;
    }
    if (codePoint < 0x80 || (codePoint >= 0xA0 && codePoint <= 0xFF)) {
        *output = static_cast<unsigned char>(codePoint);
        return true;
    }
    for (std::size_t i = 0; i < sizeof(s_special) / sizeof(s_special[0]); ++i) {
        if (s_special[i] == codePoint && s_special[i] != 0) {
            *output = static_cast<unsigned char>(0x80 + i);
            return true;
        }
    }
    return false;
}

} // namespace Cp1252
