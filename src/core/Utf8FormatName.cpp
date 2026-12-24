#include "core/Utf8FormatName.h"

#include "core/Cp1251.h"
#include "core/Cp1252.h"
#include "game/GameTypes.h"

namespace {

// Unlike the legacy projection encoder's compatibility default, decoding must
// never guess a code page: a missing build selection could silently corrupt names.
#if defined(PIRATES_LEGACY_CODEPAGE) && PIRATES_LEGACY_CODEPAGE == 1251
constexpr unsigned char kCp1251UndefinedByte = 0x98;
constexpr char32_t kCp1251UndefinedByteSentinel =
    Cp1251::s_cp1251Special[kCp1251UndefinedByte - 0x80];
#endif

bool DecodeLegacyNameByte(unsigned char byte, char32_t& codePoint) {
#if !defined(PIRATES_LEGACY_CODEPAGE)
#error "PIRATES_LEGACY_CODEPAGE must be configured"
#elif PIRATES_LEGACY_CODEPAGE == 1251
    // CP1251's decoder returns true for all bytes; 0x98 maps to its table's
    // U+FFFD undefined-byte sentinel. CP1252 instead rejects undefined bytes.
    if (!Cp1251::DecodeByte(byte, &codePoint) ||
        codePoint == kCp1251UndefinedByteSentinel) {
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

    // String::Length() reads the header immediately before m_chars, so
    // validate the pointer before asking the String for its length.
    if (record.text.m_chars == nullptr) {
        return std::nullopt;
    }

    const int length = record.text.Length();
    if (length < 0) {
        return std::nullopt;
    }

    Utf8Text decoded;
    for (int i = 0; i < length; ++i) {
        const unsigned char byte = static_cast<unsigned char>(record.text.m_chars[i]);
        char32_t codePoint = 0;
        if (!DecodeLegacyNameByte(byte, codePoint) || codePoint == 0 ||
            !decoded.AppendCodePoint(codePoint)) {
            return std::nullopt;
        }
    }

    return Utf8FormatArgument::Name(
        decoded, static_cast<eNameGender>(record.gender), record.plural == 1);
}

} // namespace Utf8FormatName
