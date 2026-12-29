#pragma once

#include <cstddef>
#include <cstring>

#include "core/TextFormat.h"
#include "core/TextWrap.h"

#ifdef PIRATES_MODERN
#include <climits>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "core/Utf8FormatName.h"
#include "core/Utf8Text.h"
#include "game/GameGlobals.h"
#include "game/Utf8Names.h"
#include "town/TownUtf8Chain.h"
#endif

// The Tavern has a fixed, audited set of token/argument signatures. Keep the
// C++03-facing overloads below so the matching build executes the original
// formatter calls at their source locations.
//
// In PIRATES_MODERN, SetText/AppendText are deferred into one pending logical
// message for every language. Russian uses typed UTF-8 staging; other languages
// replay the recorded legacy formatter calls at the same publication boundary.
// The message is not copied to g_strBuffer until Wrap, WrapToThreeLines or
// PublishAndReset, so callers must not consume g_strBuffer before that boundary.
// The Matching build retains the original synchronous formatter behavior.
class TavernUtf8Chain {
public:
    void SetText(const char* format) {
#ifdef PIRATES_MODERN
        SetModern(format);
#else
        g_textFormatter.SetText(format);
#endif
    }

    // Stage a plain literal and retain the original SetText as a text-only
    // callback for atomic fallback.
    void SetLiteral(const char* source, const char* legacySource) {
#ifdef PIRATES_MODERN
        m_chain.SetLiteral(source, [legacySource] { g_textFormatter.SetText(legacySource); });
#else
        g_textFormatter.SetText(legacySource);
#endif
    }

    template <class A1>
    void SetText(const char* format, const A1& a1) {
#ifdef PIRATES_MODERN
        SetModern(format, a1);
#else
        g_textFormatter.SetText(format, a1);
#endif
    }

    template <class A1, class A2>
    void SetText(const char* format, const A1& a1, const A2& a2) {
#ifdef PIRATES_MODERN
        SetModern(format, a1, a2);
#else
        g_textFormatter.SetText(format, a1, a2);
#endif
    }

    template <class A1, class A2, class A3>
    void SetText(const char* format, const A1& a1, const A2& a2, const A3& a3) {
#ifdef PIRATES_MODERN
        SetModern(format, a1, a2, a3);
#else
        g_textFormatter.SetText(format, a1, a2, a3);
#endif
    }

    template <class A1, class A2, class A3, class A4>
    void SetText(const char* format, const A1& a1, const A2& a2, const A3& a3, const A4& a4) {
#ifdef PIRATES_MODERN
        SetModern(format, a1, a2, a3, a4);
#else
        g_textFormatter.SetText(format, a1, a2, a3, a4);
#endif
    }

    template <class A1, class A2, class A3, class A4, class A5>
    void SetText(const char* format, const A1& a1, const A2& a2, const A3& a3, const A4& a4, const A5& a5) {
#ifdef PIRATES_MODERN
        SetModern(format, a1, a2, a3, a4, a5);
#else
        g_textFormatter.SetText(format, a1, a2, a3, a4, a5);
#endif
    }

    template <class A1, class A2, class A3, class A4, class A5, class A6>
    void SetText(const char* format, const A1& a1, const A2& a2, const A3& a3, const A4& a4, const A5& a5,
                 const A6& a6) {
#ifdef PIRATES_MODERN
        SetModern(format, a1, a2, a3, a4, a5, a6);
#else
        g_textFormatter.SetText(format, a1, a2, a3, a4, a5, a6);
#endif
    }

    void AppendText(const char* format) {
#ifdef PIRATES_MODERN
        AppendModern(format);
#else
        g_textFormatter.AppendText(format);
#endif
    }

    // Append bytes to the legacy output buffer without invoking the formatter
    // hook. This preserves the semantics of the original raw strcat sites.
    void AppendRawLiteral(const char* literal) {
#ifdef PIRATES_MODERN
        m_chain.AppendLiteral(literal, [literal] { std::strcat(g_strBuffer, literal); });
#else
        std::strcat(g_strBuffer, literal);
#endif
    }

    // Stage formatter text that has no tokens, preserving the original
    // AppendText call (not a raw strcat) for atomic fallback.
    void AppendLiteral(const char* source, const char* legacySource) {
#ifdef PIRATES_MODERN
        m_chain.AppendLiteral(source, [legacySource] { g_textFormatter.AppendText(legacySource); });
#else
        g_textFormatter.AppendText(legacySource);
#endif
    }

    template <class A1>
    void AppendText(const char* format, const A1& a1) {
#ifdef PIRATES_MODERN
        AppendModern(format, a1);
#else
        g_textFormatter.AppendText(format, a1);
#endif
    }

    template <class A1, class A2>
    void AppendText(const char* format, const A1& a1, const A2& a2) {
#ifdef PIRATES_MODERN
        AppendModern(format, a1, a2);
#else
        g_textFormatter.AppendText(format, a1, a2);
#endif
    }

    template <class A1, class A2, class A3>
    void AppendText(const char* format, const A1& a1, const A2& a2, const A3& a3) {
#ifdef PIRATES_MODERN
        AppendModern(format, a1, a2, a3);
#else
        g_textFormatter.AppendText(format, a1, a2, a3);
#endif
    }

    template <class A1, class A2, class A3, class A4>
    void AppendText(const char* format, const A1& a1, const A2& a2, const A3& a3, const A4& a4) {
#ifdef PIRATES_MODERN
        AppendModern(format, a1, a2, a3, a4);
#else
        g_textFormatter.AppendText(format, a1, a2, a3, a4);
#endif
    }

    template <class A1, class A2, class A3, class A4, class A5>
    void AppendText(const char* format, const A1& a1, const A2& a2, const A3& a3, const A4& a4, const A5& a5) {
#ifdef PIRATES_MODERN
        AppendModern(format, a1, a2, a3, a4, a5);
#else
        g_textFormatter.AppendText(format, a1, a2, a3, a4, a5);
#endif
    }

    template <class A1, class A2, class A3, class A4, class A5, class A6>
    void AppendText(const char* format, const A1& a1, const A2& a2, const A3& a3, const A4& a4, const A5& a5,
                    const A6& a6) {
#ifdef PIRATES_MODERN
        AppendModern(format, a1, a2, a3, a4, a5, a6);
#else
        g_textFormatter.AppendText(format, a1, a2, a3, a4, a5, a6);
#endif
    }

    void Wrap(int width, int indent) {
#ifdef PIRATES_MODERN
        m_chain.Wrap(width, indent);
        m_chain.Publish();
        m_chain.Reset();
#else
        WordWrap(width, indent);
#endif
    }

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    const char* RawTextForTesting() const {
#ifdef PIRATES_MODERN
        return m_chain.RawTextForTesting();
#else
        return NULL;
#endif
    }
#endif

    void WrapToThreeLines(int width) {
#ifdef PIRATES_MODERN
        m_chain.WrapToThreeLines(width);
        m_chain.Publish();
        m_chain.Reset();
#else
        WordWrapToThreeLines(width);
#endif
    }

    // Publish a completed message which has no wrapping operation (for example
    // Duel's opponent label or the already formatted ship-route title).
    void PublishAndReset() {
#ifdef PIRATES_MODERN
        m_chain.Publish();
        m_chain.Reset();
#endif
    }

    // A legacy helper may have replaced/appended g_strBuffer outside this
    // adapter. Forget any staged prefix before the next independently owned
    // message; never replay the helper from this formatter chain.
    void Reset() {
#ifdef PIRATES_MODERN
        m_chain.Reset();
#endif
    }

private:
#ifdef PIRATES_MODERN
    typedef TownUtf8Chain::Argument Argument;

    static bool IsNameToken(const std::string& token) {
        return token == "CITYNAME" || token == "EVILNAME" || token == "NPCNAME" ||
               token == "PCNAME" || token == "TOP10" || token == "SHIPNAME";
    }

    static bool ListLength(const std::string& token, std::size_t& length) {
        if (token == "ANATIONALITY" || token == "NATIONALITY") length = NATION_SLOTS;
        else if (token == "APROP1" || token == "APROP2" || token == "PROP1" || token == "PROP2" ||
                 token == "PROP3" || token == "RAREPROP1" || token == "RAREPROP2") length = SPECIAL_ITEM_COUNT;
        else if (token == "ITEM") length = GOOD_TYPE_COUNT;
        else if (token == "NATION") length = NATION_ADJECTIVE_LIST_COUNT;
        else if (token == "NPCADJECTIVE") length = NPC_ADJECTIVE_LIST_COUNT;
        else if (token == "BEAUTY") length = BEAUTY_LIST_COUNT;
        else if (token == "MONTH") length = MONTH_LIST_COUNT;
        else if (token == "ORDINAL") length = ORDINAL_LIST_COUNT;
        else if (token == "RANK") length = RANK_LIST_COUNT;
        else if (token == "RELATIVE" || token == "ARELATIVE") length = RELATIVE_LIST_COUNT;
        else if (token == "SHIPTYPE") length = SHIP_TYPE_COUNT;
        else if (token == "SPEC") length = SPECIALIST_COUNT;
        else if (token == "UPGRADE" || token == "UPGRADED") length = SHIP_UPGRADE_LIST_COUNT;
        else return false;
        return true;
    }

    static std::vector<std::string> ParseTokens(const char* format) {
        std::vector<std::string> tokens;
        if (format == nullptr) return tokens;
        for (std::size_t i = 0; format[i] != '\0'; ++i) {
            if (format[i] != '@') continue;
            std::size_t end = i + 1;
            while ((format[end] >= 'A' && format[end] <= 'Z') ||
                   (format[end] >= '0' && format[end] <= '9') || format[end] == '_') {
                ++end;
            }
            if (end == i + 1) continue;
            tokens.emplace_back(format + i + 1, end - i - 1);
            i = end - 1;
        }
        return tokens;
    }

    static bool TryAuthoritativeName(const NameRecord& record, Utf8Text& text, bool& isAuthoritative) {
        isAuthoritative = false;
        std::string_view bytes;
        if (&record == &g_playerName) {
            isAuthoritative = true;
            if (!EnsureUtf8NamesInitialized()) return false;
            bytes = GetUtf8Names().playerName;
        } else {
            for (std::size_t i = 0; i < CITY_COUNT; ++i) {
                if (&record == &g_cityNames[i]) {
                    isAuthoritative = true;
                    if (!EnsureUtf8NamesInitialized()) return false;
                    bytes = GetUtf8Names().cityNames[i];
                    break;
                }
            }
            if (!isAuthoritative) {
                for (std::size_t i = 0; i < FLEET_SIZE; ++i) {
                    if (&record == &g_playerShipNames[i]) {
                        isAuthoritative = true;
                        if (!EnsureUtf8NamesInitialized()) return false;
                        bytes = GetUtf8Names().playerShipNames[i];
                        break;
                    }
                }
            }
        }
        return !isAuthoritative || Utf8Text::TryCreate(bytes, text);
    }

    static Argument MakeNameArgument(const std::string& token, const NameRecord& record) {
        if (!IsNameToken(token) ||
            (record.gender != NG_MALE && record.gender != NG_FEMALE && record.gender != NG_NEUTER) ||
            (record.plural != 0 && record.plural != 1)) {
            return Argument{};
        }
        Utf8Text text;
        bool authoritative = false;
        if (!TryAuthoritativeName(record, text, authoritative)) return Argument{};
        if (!authoritative) {
            const std::optional<Utf8FormatArgument> converted = Utf8FormatName::TryCreate(record);
            if (!converted.has_value()) return Argument{};
            return Argument{converted};
        }
        return Argument{Utf8FormatArgument::Name(
            text, static_cast<eNameGender>(record.gender), record.plural == 1)};
    }

    template <class T>
    static Argument MakeArgument(const std::string& token, const T& value) {
        typedef typename std::remove_cv<typename std::remove_reference<T>::type>::type Raw;
        if constexpr (std::is_same<Raw, NameRecord>::value) {
            return MakeNameArgument(token, value);
        } else if constexpr (std::is_integral<Raw>::value || std::is_enum<Raw>::value) {
            const long long number = static_cast<long long>(value);
            if (token == "NUM") {
                if (number < INT_MIN || number > INT_MAX) return Argument{};
                return Argument::Number(static_cast<int>(number));
            }
            if (token == "CHAR") {
                if (number < 0 || number > 0x10FFFF ||
                    (number >= 0xD800 && number <= 0xDFFF)) return Argument{};
                return Argument::Character(static_cast<char32_t>(number));
            }
            std::size_t length = 0;
            if (!ListLength(token, length) || number < 0 ||
                static_cast<unsigned long long>(number) >= length) return Argument{};
            return Argument::ListIndex(static_cast<std::size_t>(number));
        } else {
            return Argument{};
        }
    }

    static void PushArgument(std::vector<Argument>& output, const std::vector<std::string>& tokens,
                             std::size_t& index, const NameRecord& value) {
        output.push_back(index < tokens.size() ? MakeArgument(tokens[index], value) : Argument{});
        ++index;
    }

    template <class T>
    static void PushArgument(std::vector<Argument>& output, const std::vector<std::string>& tokens,
                             std::size_t& index, const T& value) {
        output.push_back(index < tokens.size() ? MakeArgument(tokens[index], value) : Argument{});
        ++index;
    }

    template <class... Args>
    static std::vector<Argument> BuildArguments(const char* format, const Args&... args) {
        const std::vector<std::string> tokens = ParseTokens(format);
        std::vector<Argument> output;
        output.reserve(sizeof...(Args) + 1);
        std::size_t index = 0;
        (PushArgument(output, tokens, index, args), ...);
        if (tokens.size() != sizeof...(Args)) output.push_back(Argument{});
        return output;
    }

    template <class Tuple>
    static void InvokeLegacySet(const char* format, const Tuple& values) {
        std::apply([&](const auto&... args) { g_textFormatter.SetText(format, args...); }, values);
    }

    template <class Tuple>
    static void InvokeLegacyAppend(const char* format, const Tuple& values) {
        std::apply([&](const auto&... args) { g_textFormatter.AppendText(format, args...); }, values);
    }

    template <class... Args>
    void SetModern(const char* format, const Args&... args) {
        const std::vector<std::string> tokens = ParseTokens(format);
        const auto values = std::make_tuple(args...);
        const auto fallback = [format, values] { InvokeLegacySet(format, values); };
        if (tokens.empty() && sizeof...(Args) == 0) {
            m_chain.SetLiteral(format, fallback);
        } else {
            const std::vector<Argument> typed = BuildArguments(format, args...);
            m_chain.SetTokenVector(format, typed, fallback);
        }
    }

    template <class... Args>
    void AppendModern(const char* format, const Args&... args) {
        const std::vector<std::string> tokens = ParseTokens(format);
        const auto values = std::make_tuple(args...);
        const auto fallback = [format, values] { InvokeLegacyAppend(format, values); };
        if (tokens.empty() && sizeof...(Args) == 0) {
            m_chain.AppendLiteral(format, fallback);
        } else {
            const std::vector<Argument> typed = BuildArguments(format, args...);
            m_chain.AppendTokenVector(format, typed, fallback);
        }
    }

    TownUtf8Chain m_chain;
#endif
};

namespace TavernTextSink {

inline void SetText(TavernUtf8Chain* chain, const char* format) {
    if (chain != NULL) chain->SetText(format);
    else g_textFormatter.SetText(format);
}

template <class A1>
inline void SetText(TavernUtf8Chain* chain, const char* format, const A1& a1) {
    if (chain != NULL) chain->SetText(format, a1);
    else g_textFormatter.SetText(format, a1);
}

template <class A1, class A2>
inline void SetText(TavernUtf8Chain* chain, const char* format, const A1& a1, const A2& a2) {
    if (chain != NULL) chain->SetText(format, a1, a2);
    else g_textFormatter.SetText(format, a1, a2);
}

inline void AppendText(TavernUtf8Chain* chain, const char* format) {
    if (chain != NULL) chain->AppendText(format);
    else g_textFormatter.AppendText(format);
}

template <class A1>
inline void AppendText(TavernUtf8Chain* chain, const char* format, const A1& a1) {
    if (chain != NULL) chain->AppendText(format, a1);
    else g_textFormatter.AppendText(format, a1);
}

template <class A1, class A2>
inline void AppendText(TavernUtf8Chain* chain, const char* format, const A1& a1, const A2& a2) {
    if (chain != NULL) chain->AppendText(format, a1, a2);
    else g_textFormatter.AppendText(format, a1, a2);
}

template <class A1, class A2, class A3>
inline void AppendText(TavernUtf8Chain* chain, const char* format,
                       const A1& a1, const A2& a2, const A3& a3) {
    if (chain != NULL) chain->AppendText(format, a1, a2, a3);
    else g_textFormatter.AppendText(format, a1, a2, a3);
}

template <class A1, class A2, class A3, class A4>
inline void AppendText(TavernUtf8Chain* chain, const char* format,
                       const A1& a1, const A2& a2, const A3& a3, const A4& a4) {
    if (chain != NULL) chain->AppendText(format, a1, a2, a3, a4);
    else g_textFormatter.AppendText(format, a1, a2, a3, a4);
}

} // namespace TavernTextSink
