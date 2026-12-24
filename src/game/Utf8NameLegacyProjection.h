#pragma once

#include "core/Cp1251.h"
#include "core/Cp1252.h"
#include "core/Utf8Text.h"

#include <string>
#include <string_view>

#ifndef PIRATES_LEGACY_CODEPAGE
#define PIRATES_LEGACY_CODEPAGE 1251
#endif

namespace Utf8NameLegacyProjection {

inline bool TryEncodeCodePoint(char32_t codePoint, unsigned char& encoded) {
#if PIRATES_LEGACY_CODEPAGE == 1251
    return Cp1251::EncodeCodePoint(codePoint, &encoded);
#elif PIRATES_LEGACY_CODEPAGE == 1252
    return Cp1252::EncodeByte(codePoint, &encoded);
#else
#error "PIRATES_LEGACY_CODEPAGE must be 1251 or 1252"
#endif
}

inline std::string ToBytes(std::string_view utf8) {
    Utf8Text validated;
    if (!Utf8Text::TryCreate(utf8, validated)) return {};

    std::string bytes;
    bytes.reserve(validated.CodePointCount());
    for (char32_t codePoint : validated) {
        unsigned char encoded = static_cast<unsigned char>('?');
        if (!TryEncodeCodePoint(codePoint, encoded)) {
            encoded = static_cast<unsigned char>('?');
        }
        bytes.push_back(static_cast<char>(encoded));
    }
    return bytes;
}

} // namespace Utf8NameLegacyProjection
