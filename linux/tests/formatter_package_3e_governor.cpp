#include "formatter_package_3a_test_support.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

#include "core/Remarks.h"
#include "core/TextWrap.h"
#include "game/GameGlobals.h"

bool GovernorTestFormatPromotionChain(int nationalityIndex, int rankIndex, int rankBonusIndex,
                                      int failOperation, bool wrap);

namespace {
int s_fallbackDiagnostics = 0;

void Require(bool condition, const std::string& message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void Initialize()
{
    Package3AInitializeFormatter();
    g_strBuffer[0] = '\0';
}

std::string WrappedExpected(const std::string& text)
{
    Require(text.size() < sizeof(g_strBuffer), "expected fixture exceeds the production buffer");
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    std::memcpy(g_strBuffer, text.data(), text.size());
    g_strBuffer[text.size()] = '\0';
    WordWrap(48, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
}

void TestRussianChainOutput()
{
    Initialize();
    const std::string expected =
        "За верную службу короне Испании вас повышают до звания «Капитан». Поздравляем! "
        "(Теперь набирать команду станет легче в портах Испании)\n";

    Require(GovernorTestFormatPromotionChain(0, 2, 2, 0, false),
            "Russian C06 chain should publish its staged UTF-8 value");
    Require(std::string(g_strBuffer) == expected,
            "O32/O33 Russian output changed punctuation, trailing space, parentheses or newline");

    const std::string expectedWrapped = WrappedExpected(expected);
    Require(GovernorTestFormatPromotionChain(0, 2, 2, 0, true),
            "Russian C06 chain should publish after production wrapping");
    Require(std::string(g_strBuffer) == expectedWrapped,
            "C06 output after WordWrap(48, 0) differs from the production expected buffer");
    Require(std::string(g_strBuffer).find("«Капитан»") != std::string::npos,
            "O32 must resolve the RANK index as Captain");
    Require(std::string(g_strBuffer).find("в портах Испании") != std::string::npos,
            "O33 must resolve NATIONALITY after RANKBONUS");
}

void TestTypedTokenDomainsAndOrder()
{
    Initialize();
    const std::string expected =
        "За верную службу короне Голландии вас повышают до звания «Маркиз». Поздравляем! "
        "(Отныне улучшение кораблей будет обходиться по себестоимости в портах Голландии)\n";

    Require(GovernorTestFormatPromotionChain(3, 8, 8, 0, false),
            "valid Holland/Marquis/RANKBONUS indexes should format");
    Require(std::string(g_strBuffer) == expected,
            "NATIONALITY, RANK and RANKBONUS substitutions or O33 argument order changed");

    const std::string expectedWrapped = WrappedExpected(expected);
    Require(GovernorTestFormatPromotionChain(3, 8, 8, 0, true),
            "second valid C06 fixture should wrap and publish");
    Require(std::string(g_strBuffer) == expectedWrapped,
            "second C06 typed-index fixture differs after production wrapping");
}

void TestAtomicFallback(int failOperation)
{
    Initialize();
    const std::string rawExpected =
        "За верную службу короне Испании вас повышают до звания «Капитан». Поздравляем! "
        "(Теперь набирать команду станет легче в портах Испании)\n";
    const std::string expectedWrapped = WrappedExpected(rawExpected);

    g_player.promotions[0] = 4;
    g_player.promotionCities[0] = 37;
    g_player.favorWithNations[0] = 6;
    g_player.allegiance = 3;
    g_player.morale = 19;
    g_player.stock[GT_Gold] = 1234;
    g_cities[0].playerFavor = 5;
    g_cityStats[0].flags = CF_None;
    g_topPirates[0].promotionsEarned = 11;
    g_logEventCount = 4;

    const short promotionBefore = g_player.promotions[0];
    const short promotionCityBefore = g_player.promotionCities[0];
    const short favorBefore = g_player.favorWithNations[0];
    const short allegianceBefore = g_player.allegiance;
    const short moraleBefore = g_player.morale;
    const int goldBefore = g_player.stock[GT_Gold];
    const int townFavorBefore = g_cities[0].playerFavor;
    const eCityFlags cityFlagsBefore = g_cityStats[0].flags;
    const int topPiratePromotionsBefore = g_topPirates[0].promotionsEarned;
    const int eventCountBefore = g_logEventCount;
    const int diagnosticsBefore = s_fallbackDiagnostics;

    Require(!GovernorTestFormatPromotionChain(0, 2, 2, failOperation, true),
            "injected first/second-fragment failure must select the legacy fallback");
    Require(std::string(g_strBuffer) == expectedWrapped,
            "whole-chain fallback must replay O32, O33 and WordWrap in source order");
    Require(s_fallbackDiagnostics == diagnosticsBefore + 1,
            "one failed C06 chain must emit exactly one fallback diagnostic");
    Require(g_player.promotions[0] == promotionBefore,
            "format fallback must not replay the promotion increment");
    Require(g_player.promotionCities[0] == promotionCityBefore,
            "format fallback must not replay promotion city assignment");
    Require(g_player.favorWithNations[0] == favorBefore &&
            g_cities[0].playerFavor == townFavorBefore,
            "format fallback must not replay favor changes");
    Require(g_player.allegiance == allegianceBefore,
            "format fallback must not replay allegiance updates");
    Require(g_player.morale == moraleBefore && g_player.stock[GT_Gold] == goldBefore,
            "format fallback must not change morale or gold");
    Require(g_cityStats[0].flags == cityFlagsBefore,
            "format fallback must not replay city promotion flags");
    Require(g_topPirates[0].promotionsEarned == topPiratePromotionsBefore,
            "format fallback must not replay top-pirate promotion counters");
    Require(g_logEventCount == eventCountBefore,
            "format fallback must not replay promotion event-log updates");
}
} // namespace

void OutputRemarkStringF(const char* format, ...)
{
    ++s_fallbackDiagnostics;
    char buffer[2048] = {};
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(buffer, sizeof(buffer), format, arguments);
    va_end(arguments);
}

void OutputDebugStringF(const char*, ...)
{
}

int main(int argc, char** argv)
{
    try {
        Require(argc == 2, "expected one C06 scenario name");
        const std::string scenario(argv[1]);
        if (scenario == "russian_chain_output") {
            TestRussianChainOutput();
        } else if (scenario == "typed_token_domains") {
            TestTypedTokenDomainsAndOrder();
        } else if (scenario == "first_fragment_fallback") {
            TestAtomicFallback(1);
        } else if (scenario == "second_fragment_fallback") {
            TestAtomicFallback(2);
        } else {
            throw std::runtime_error("unknown C06 scenario: " + scenario);
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
