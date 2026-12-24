#include "core/Utf8FormatName.h"

#include "core/Cp1251.h"
#include "core/Cp1252.h"
#include "game/GameTypes.h"

namespace {

bool DecodeLegacyNameByte(unsigned char byte, char32_t& codePoint) {
#if !defined(PIRATES_LEGACY_CODEPAGE)
#error "PIRATES_LEGACY_CODEPAGE must be configured"
#elif PIRATES_LEGACY_CODEPAGE == 1251
    if (!Cp1251::DecodeByte(byte, &codePoint) || codePoint == 0xFFFD) {
        // CP1251's 0x98 table entry is an undefined-byte replacement sentinel.
        return false;
    }
#elif PIRATES_LEGACY_CODEPAGE == 1252
    if (!Cp1252::DecodeByte(byte, &codePoint)) {
        // Cp1252::DecodeByte rejects undefined positions in the C1 range.
        return false;
    }
#else
#error "PIRATES_LEGACY_CODEPAGE must be 1251 or 1252"
#endif
    return true;
}

} // namespace

namespace Utf8FormatName {

std::optional<Utf8FormatArgument> TryCreate(const NameRecord& record) {
    if (record.gender != NG_MALE && record.gender != NG_FEMALE && record.gender != NG_NEUTER) {
        return std::nullopt;
    }
    if (record.plural != 0 && record.plural != 1) {
        return std::nullopt;
    }

    const int length = record.text.Length();
    if (length < 0 || record.text.m_chars == nullptr) {
        return std::nullopt;
    }

    Utf8Text decoded;
    for (int i = 0; i < length; ++i) {
        const unsigned char byte = static_cast<unsigned char>(record.text.m_chars[i]);
        char32_t codePoint = 0;
        if (!DecodeLegacyNameByte(byte, codePoint) || !decoded.AppendCodePoint(codePoint)) {
            return std::nullopt;
        }
    }

    return Utf8FormatArgument::Name(
        decoded, static_cast<eNameGender>(record.gender), record.plural == 1);
}

} // namespace Utf8FormatName
