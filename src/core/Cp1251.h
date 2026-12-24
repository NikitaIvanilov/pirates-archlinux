#pragma once

#include <cstddef>

namespace Cp1251 {

inline constexpr char32_t s_cp1251Special[] = {
    0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021,
    0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F,
    0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0xFFFD, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F,
    0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7,
    0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407,
    0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7,
    0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457,
};

// Decode one byte using the game's explicit Windows-1251 mapping.
inline bool DecodeByte(unsigned char byte, char32_t* output) {
    if (output == nullptr) return false;
    if (byte < 0x80) {
        *output = byte;
        return true;
    }
    if (byte >= 0xC0) {
        *output = byte <= 0xDF
            ? static_cast<char32_t>(0x0410 + byte - 0xC0)
            : static_cast<char32_t>(0x0430 + byte - 0xE0);
        return true;
    }
    *output = s_cp1251Special[byte - 0x80];
    return true;
}

// Encode one Unicode scalar exactly as Windows-1251. Unlike EncodeCodePoint,
// this does not apply the font-oriented en/em-dash fallback: it is for legacy
// source-key bytes, which must match the original narrow String byte sequence.
inline bool EncodeByte(char32_t codePoint, unsigned char* output) {
    if (output == nullptr || codePoint == 0 || codePoint == 0xFFFD ||
        codePoint > 0x10FFFF || (codePoint >= 0xD800 && codePoint <= 0xDFFF)) {
        return false;
    }
    if (codePoint < 0x80) {
        *output = static_cast<unsigned char>(codePoint);
        return true;
    }
    if (codePoint >= 0x0410 && codePoint <= 0x042F) {
        *output = static_cast<unsigned char>(0xC0 + codePoint - 0x0410);
        return true;
    }
    if (codePoint >= 0x0430 && codePoint <= 0x044F) {
        *output = static_cast<unsigned char>(0xE0 + codePoint - 0x0430);
        return true;
    }
    for (std::size_t i = 0; i < sizeof(s_cp1251Special) / sizeof(s_cp1251Special[0]); ++i) {
        if (s_cp1251Special[i] == codePoint && codePoint != 0xFFFD) {
            *output = static_cast<unsigned char>(0x80 + i);
            return true;
        }
    }
    return false;
}

inline bool EncodeCodePoint(char32_t codePoint, unsigned char* output) {
    // Preserve the historical glyph fallback used by the CP1251 font path.
    if (codePoint == 0x2013 || codePoint == 0x2014) {
        codePoint = '-';
    }
    return EncodeByte(codePoint, output);
}

} // namespace Cp1251
