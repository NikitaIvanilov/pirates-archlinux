#pragma once

#include <cstddef>
#include <cstring>

#include "core/TextWrap.h"

#ifdef PIRATES_MODERN
#include <functional>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "core/Remarks.h"
#include "core/TextFormat.h"
#include "core/Utf8FormatBuffer.h"
#include "core/Utf8FormatName.h"
#include "game/GameGlobals.h"
#endif

// Modern builds stage a complete typed UTF-8 chain and keep text-only legacy
// callbacks for an atomic fallback. The matching build keeps the original
// formatter calls at their source locations and uses this class only for the
// existing WordWrap/Publish boundaries.
#ifdef PIRATES_MODERN
class TownUtf8Chain {
public:
    struct Argument {
        std::optional<Utf8FormatArgument> value;

        static Argument Number(int number) {
            return {Utf8FormatArgument::Number(number)};
        }
        static Argument Character(char32_t character) {
            return {Utf8FormatArgument::Character(character)};
        }
        static Argument ListIndex(std::size_t index) {
            return {Utf8FormatArgument::ListIndex(index)};
        }
        static Argument Name(const NameRecord& record) {
            return {Utf8FormatName::TryCreate(record)};
        }
    };

    TownUtf8Chain() {
        m_utf8Enabled = g_textFormatter.m_language == LANGUAGE_RUSSIAN;
        m_staging[0] = '\0';
    }

    template <class LegacyCall>
    void SetLiteral(const char* source, LegacyCall legacyCall) {
        StartSet(std::function<void()>(std::move(legacyCall)));
        if (CanStage()) {
            Utf8Text formatted;
            if (!g_textFormatter.FormatUtf8Literal(source, &formatted) ||
                !CopyUtf8TextToBuffer(formatted, m_staging, sizeof(m_staging))) {
                Fail(source);
            }
        }
    }

    template <class LegacyCall>
    void SetTokens(const char* source, std::initializer_list<Argument> arguments,
                   LegacyCall legacyCall) {
        StartSet(std::function<void()>(std::move(legacyCall)));
        if (CanStage()) {
            Format(source, arguments, false);
        }
    }

    template <class LegacyCall>
    void SetTokenVector(const char* source, const std::vector<Argument>& arguments, LegacyCall legacyCall) {
        StartSet(std::function<void()>(std::move(legacyCall)));
        if (CanStage()) {
            Format(source, arguments, false);
        }
    }

    template <class LegacyCall>
    void AppendLiteral(const char* source, LegacyCall legacyCall) {
        StartAppend(std::function<void()>(std::move(legacyCall)));
        if (CanStage()) {
            Utf8Text formatted;
            if (!g_textFormatter.FormatUtf8Literal(source, &formatted) ||
                !AppendUtf8TextToBuffer(formatted, m_staging, sizeof(m_staging))) {
                Fail(source);
            }
        }
    }

    template <class LegacyCall>
    void AppendTokens(const char* source, std::initializer_list<Argument> arguments,
                      LegacyCall legacyCall) {
        StartAppend(std::function<void()>(std::move(legacyCall)));
        if (CanStage()) {
            Format(source, arguments, true);
        }
    }

    template <class LegacyCall>
    void AppendTokenVector(const char* source, const std::vector<Argument>& arguments, LegacyCall legacyCall) {
        StartAppend(std::function<void()>(std::move(legacyCall)));
        if (CanStage()) {
            Format(source, arguments, true);
        }
    }

    // WordWrap is part of the text chain. It is run against the private staged
    // value and the global buffer is restored before returning. On fallback,
    // the same wrap operation is replayed at its original place in the chain.
    void Wrap(int width, int indent) {
        StartAppend([width, indent] { WordWrap(width, indent); });
        if (CanStage()) {
            char previous[sizeof(g_strBuffer)];
            std::memcpy(previous, g_strBuffer, sizeof(previous));
            if (!CopyStagingToGlobal()) {
                Fail("<WordWrap input>");
            } else {
                const int lines = WordWrap(width, indent);
                std::size_t length = 0;
                while (length < sizeof(g_strBuffer) && g_strBuffer[length] != '\0') ++length;
                Utf8Text wrapped;
                if (lines < 0 || length == sizeof(g_strBuffer) ||
                    !Utf8Text::TryCreate(std::string_view(g_strBuffer, length), wrapped) ||
                    !CopyUtf8TextToBuffer(wrapped, m_staging, sizeof(m_staging))) {
                    Fail("<WordWrap output>");
                }
            }
            std::memcpy(g_strBuffer, previous, sizeof(previous));
        }
    }

    // The three-line wrapper is also a mutating operation on the same staged value.
    void WrapToThreeLines(int width) {
        StartAppend([width] { WordWrapToThreeLines(width); });
        if (CanStage()) {
            char previous[sizeof(g_strBuffer)];
            std::memcpy(previous, g_strBuffer, sizeof(previous));
            if (!CopyStagingToGlobal()) {
                Fail("<WordWrapToThreeLines input>");
            } else {
                const int lines = WordWrapToThreeLines(width);
                std::size_t length = 0;
                while (length < sizeof(g_strBuffer) && g_strBuffer[length] != '\0') ++length;
                Utf8Text wrapped;
                if (lines < 0 || length == sizeof(g_strBuffer) ||
                    !Utf8Text::TryCreate(std::string_view(g_strBuffer, length), wrapped) ||
                    !CopyUtf8TextToBuffer(wrapped, m_staging, sizeof(m_staging))) {
                    Fail("<WordWrapToThreeLines output>");
                }
            }
            std::memcpy(g_strBuffer, previous, sizeof(previous));
        }
    }

    // A false return means the legacy formatter path was used: either because
    // UTF-8 staging failed here or because the caller is not using Russian.
    bool Publish() {
        if (!m_initialized) return false;
        if (m_utf8Enabled) {
            if (!m_failed && CopyStagingToGlobal()) {
                return true;
            }
            if (!m_failed) {
                m_failureSource = "<publish buffer>";
            }
            OutputRemarkStringF(
                "TownUtf8Chain: UTF-8 formatting failed for '%s'; replaying the complete legacy formatter chain.\n",
                m_failureSource != nullptr ? m_failureSource : "<unknown source>");
        }
        for (const std::function<void()>& operation : m_legacyOperations) {
            operation();
        }
        return false;
    }

    void Reset() {
        m_legacyOperations.clear();
        m_initialized = false;
        m_failed = false;
        m_failureSource = nullptr;
        m_staging[0] = '\0';
    }

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    // Read-only observation of the logical UTF-8 text before the next Wrap.
    const char* RawTextForTesting() const {
        return CanStage() ? m_staging : nullptr;
    }
#endif

private:
    void Fail(const char* source) {
        m_failed = true;
        if (m_failureSource == nullptr) {
            m_failureSource = source;
        }
    }

    void StartSet(std::function<void()> legacyCall) {
        m_legacyOperations.clear();
        m_legacyOperations.emplace_back(std::move(legacyCall));
        m_initialized = true;
        m_failed = false;
        m_failureSource = nullptr;
        m_staging[0] = '\0';
    }

    void StartAppend(std::function<void()> legacyCall) {
        if (!m_initialized) {
            m_initialized = true;
            if (m_utf8Enabled) {
                std::size_t length = 0;
                while (length < sizeof(g_strBuffer) && g_strBuffer[length] != '\0') ++length;
                Utf8Text prefix;
                if (length == sizeof(g_strBuffer) ||
                    !Utf8Text::TryCreate(std::string_view(g_strBuffer, length), prefix) ||
                    !CopyUtf8TextToBuffer(prefix, m_staging, sizeof(m_staging))) {
                    Fail("<existing g_strBuffer prefix>");
                }
            }
        }
        m_legacyOperations.emplace_back(std::move(legacyCall));
    }

    bool CanStage() const {
        return m_utf8Enabled && !m_failed && m_initialized;
    }

    bool CopyStagingToGlobal() const {
        std::size_t length = 0;
        while (length < sizeof(m_staging) && m_staging[length] != '\0') ++length;
        if (length == sizeof(m_staging)) return false;
        Utf8Text value;
        return Utf8Text::TryCreate(std::string_view(m_staging, length), value) &&
               CopyUtf8TextToBuffer(value, g_strBuffer, sizeof(g_strBuffer));
    }

    void Format(const char* source, std::initializer_list<Argument> arguments, bool append) {
        const std::vector<Argument> values(arguments);
        Format(source, values, append);
    }

    void Format(const char* source, const std::vector<Argument>& arguments, bool append) {
        std::vector<Utf8FormatArgument> values;
        values.reserve(arguments.size());
        for (const Argument& argument : arguments) {
            if (!argument.value.has_value()) {
                Fail(source);
                return;
            }
            values.push_back(*argument.value);
        }
        Utf8Text formatted;
        if (!g_textFormatter.FormatUtf8(source, values, &formatted)) {
            Fail(source);
            return;
        }
        const bool copied = append
            ? AppendUtf8TextToBuffer(formatted, m_staging, sizeof(m_staging))
            : CopyUtf8TextToBuffer(formatted, m_staging, sizeof(m_staging));
        if (!copied) Fail(source);
    }

    bool m_utf8Enabled = false;
    bool m_failed = false;
    bool m_initialized = false;
    const char* m_failureSource = nullptr;
    char m_staging[sizeof(g_strBuffer)] = {};
    std::vector<std::function<void()>> m_legacyOperations;
};
#else
class TownUtf8Chain {
public:
    __forceinline void Wrap(int width, int indent) {
        WordWrap(width, indent);
    }

    __forceinline bool Publish() {
        // SetText/AppendText have already run in their original source order.
        return false;
    }
};
#endif
