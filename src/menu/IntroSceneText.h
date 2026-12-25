#ifndef MENU_INTROSCENETEXT_H
#define MENU_INTROSCENETEXT_H

namespace IntroSceneText {

// Shared by the Modern UTF-8 helpers and the legacy SetText call sites.
static constexpr char kNationalityCaptionSource[] = "Sign aboard with the @NATIONALITY.";
static constexpr char kWelcomeCaptionSource[] =
    "Welcome aboard Mr. @PCNAME.  We sail with the tide.";

} // namespace IntroSceneText

#if defined(PIRATES_MODERN)

#include <cstddef>
#include <cstdio>
#include <string_view>
#include <vector>

#include "core/String.h"
#include "core/TextFormat.h"
#include "core/Utf8FormatBuffer.h"
#include "core/Utf8FormatName.h"

namespace IntroSceneText {

enum eCaptionPublishResult {
    CPR_SUCCESS,
    CPR_INVALID_TEXT,
    CPR_INSUFFICIENT_CAPACITY,
};

template <typename Formatter>
inline bool CanUseUtf8Formatter(
    const Formatter& formatter,
    const StringTable* activeTable,
    bool activeIsUtf8Catalogue,
    const char* destination,
    std::size_t capacity)
{
    if (destination == nullptr || capacity == 0) {
        return false;
    }
    if (formatter.m_output != destination ||
        formatter.m_outputSize != static_cast<int>(capacity)) {
#ifndef NDEBUG
        std::fputs(
            "IntroSceneText: formatter output buffer is not configured for UTF-8 captions; "
            "using legacy SetText\n",
            stderr);
#endif
        return false;
    }
    if (formatter.m_language == LANGUAGE_ENGLISH_US) {
        return true;
    }
    if (formatter.m_stringTable == nullptr && activeTable == nullptr) {
        return true;
    }
    return formatter.m_stringTable != nullptr &&
           formatter.m_stringTable == activeTable &&
           activeIsUtf8Catalogue;
}

template <typename Formatter>
inline eCaptionPublishResult PublishFormattedCaption(
    Formatter& formatter,
    const Utf8Text& formatted,
    char* destination,
    std::size_t capacity)
{
    // Do not publish a prefix if the complete formatted result does not fit.
    if (!CopyUtf8TextToBuffer(formatted, destination, capacity)) {
        return CPR_INSUFFICIENT_CAPACITY;
    }

    String decorated(destination);
    // OnTextFormatted is a transforming hook, not a notification: the production
    // PiratesTextFormatter can rewrite pirate-day wording or append Canadian phrasing.
    // Revalidate and bounded-copy the post-hook text because the hook may grow it.
    formatter.OnTextFormatted(&decorated);
    if (decorated.m_chars == nullptr) {
        return CPR_INVALID_TEXT;
    }

    Utf8Text validated;
    if (!Utf8Text::TryCreate(std::string_view(decorated.m_chars), validated)) {
        return CPR_INVALID_TEXT;
    }
    if (!CopyUtf8TextToBuffer(validated, destination, capacity)) {
        return CPR_INSUFFICIENT_CAPACITY;
    }
    return CPR_SUCCESS;
}

template <typename Formatter>
inline void SetLiteralCaption(
    Formatter& formatter,
    const StringTable* activeTable,
    bool activeIsUtf8Catalogue,
    const char* source,
    char* destination,
    std::size_t capacity)
{
    if (!CanUseUtf8Formatter(formatter, activeTable, activeIsUtf8Catalogue,
                             destination, capacity)) {
        destination[0] = '\0';
        formatter.SetText(source);
        return;
    }

    destination[0] = '\0';
    Utf8Text formatted;
    if (!formatter.FormatUtf8Literal(source, &formatted)) {
        formatter.SetText(source);
        return;
    }

    const eCaptionPublishResult result =
        PublishFormattedCaption(formatter, formatted, destination, capacity);
    if (result != CPR_SUCCESS) {
        destination[0] = '\0';
        if (result == CPR_INVALID_TEXT) {
            formatter.SetText(source);
        }
    }
}

template <typename Formatter>
inline void SetNationalityCaption(
    Formatter& formatter,
    const StringTable* activeTable,
    bool activeIsUtf8Catalogue,
    int listIndex,
    char* destination,
    std::size_t capacity)
{
    if (!CanUseUtf8Formatter(formatter, activeTable, activeIsUtf8Catalogue,
                             destination, capacity)) {
        destination[0] = '\0';
        formatter.SetText(kNationalityCaptionSource, listIndex);
        return;
    }

    destination[0] = '\0';
    const std::vector<Utf8FormatArgument> arguments = {
        Utf8FormatArgument::ListIndex(static_cast<std::size_t>(listIndex)),
    };
    Utf8Text formatted;
    if (!formatter.FormatUtf8(kNationalityCaptionSource, arguments, &formatted)) {
        formatter.SetText(kNationalityCaptionSource, listIndex);
        return;
    }

    const eCaptionPublishResult result =
        PublishFormattedCaption(formatter, formatted, destination, capacity);
    if (result != CPR_SUCCESS) {
        destination[0] = '\0';
        if (result == CPR_INVALID_TEXT) {
            formatter.SetText(kNationalityCaptionSource, listIndex);
        }
    }
}

template <typename Formatter>
inline void SetWelcomeCaption(
    Formatter& formatter,
    const StringTable* activeTable,
    bool activeIsUtf8Catalogue,
    const NameRecord& playerName,
    char* destination,
    std::size_t capacity)
{
    if (!CanUseUtf8Formatter(formatter, activeTable, activeIsUtf8Catalogue,
                             destination, capacity)) {
        destination[0] = '\0';
        formatter.SetText(kWelcomeCaptionSource, playerName);
        return;
    }

    destination[0] = '\0';
    // TryCreate accepts NG_MALE/NG_FEMALE/NG_NEUTER and plural 0 or 1.
    // Invalid metadata deliberately falls back to the legacy NameRecord formatter.
    const auto nameArgument = Utf8FormatName::TryCreate(playerName);
    if (!nameArgument) {
        formatter.SetText(kWelcomeCaptionSource, playerName);
        return;
    }

    const std::vector<Utf8FormatArgument> arguments = {*nameArgument};
    Utf8Text formatted;
    if (!formatter.FormatUtf8(kWelcomeCaptionSource, arguments, &formatted)) {
        formatter.SetText(kWelcomeCaptionSource, playerName);
        return;
    }

    const eCaptionPublishResult result =
        PublishFormattedCaption(formatter, formatted, destination, capacity);
    if (result != CPR_SUCCESS) {
        destination[0] = '\0';
        if (result == CPR_INVALID_TEXT) {
            formatter.SetText(kWelcomeCaptionSource, playerName);
        }
    }
}

} // namespace IntroSceneText

#endif // defined(PIRATES_MODERN)

#endif // MENU_INTROSCENETEXT_H
