#include <cstdlib>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

#include "core/FormatterPackage3ATestHooks.h"
#include "core/StringTable.h"
#include "core/TextFormat.h"
#include "core/TextWrap.h"
#include "core/Utf8Text.h"
#include "game/Challenge.h"
#include "game/GameGlobals.h"
#include "game/GameState.h"
#include "ui/MessageBox.h"

static_assert(!FormatterPackage3A::Headless,
              "the dedicated Shipwright refusal target must compile the real non-Headless branch");

bool ShipwrightTestShowPirateHavenRefusal(int cityIndex, bool forceUtf8Failure,
                                          std::size_t bufferCapacity, bool* utf8Published);

namespace {
constexpr int kTestCity = 7;

struct MessageBoxCapture {
    int calls = 0;
    int x = -1;
    int y = -1;
    std::string image;
    unsigned int disabledOptions = 0;
    unsigned int timeoutMs = 0;
    MessageBoxSceneFn drawScene = nullptr;
    MessageBoxFrameFn onFrame = nullptr;
    int defaultOption = -99;
    bool playMusic = true;
    bool noEscape = true;
    std::string text;
};

MessageBoxCapture s_box;

void Require(bool condition, const std::string& message)
{
    if (!condition) throw std::runtime_error(message);
}

void InitializeFormatter()
{
    // TextFormatter owns m_stringTable and deletes it in its destructor.
    // Keep the catalogue on the heap so the formatter is the sole owner; a
    // function-local static StringTable would be deleted twice at process exit.
    static StringTable* catalogue = new StringTable;
    static bool initialized = false;
    if (!initialized) {
        Require(g_textFormatter.LoadTokens("localization/ru/text.ini"),
                "the production formatter must load the real Russian text.ini");
        String cataloguePath;
        cataloguePath = "localization/ru/strings.tsv";
        Require(catalogue->Open(&cataloguePath, false, true) == STE_OK,
                "the production StringTable must load the real Russian strings.tsv");
        initialized = true;
    }

    g_textFormatter.m_language = LANGUAGE_RUSSIAN;
    g_textFormatter.m_stringTable = catalogue;
    g_textFormatter.m_tokenPrefix = '@';
    g_textFormatter.m_output = g_strBuffer;
    g_textFormatter.m_outputSize = sizeof(g_strBuffer);
}

void ResetWorld()
{
    InitializeFormatter();
    g_player = PlayerData{};
    for (int i = 0; i < CITY_COUNT; ++i) g_cityStats[i] = CityStats{};
    for (int i = 0; i < TOP_PIRATE_COUNT; ++i) g_topPirates[i] = TopPirate{};

    g_bPirateHavenRelations = true;
    g_bTalkLikeAPirateDay = false;
    g_bCanadian = 0;
    g_player.favorWithNations[NAT_Pirate] = -1;
    g_cityStats[kTestCity].nation = NAT_Pirate;
    g_hudWidth = 1280;
    g_hudHeight = 800;
    g_strBuffer[0] = '\0';
    s_box = MessageBoxCapture{};
}

std::string WrapLiteral(const char* source)
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    const std::size_t length = std::strlen(source);
    Require(length < sizeof(g_strBuffer), "refusal fixture must fit the shared text buffer");
    std::memcpy(g_strBuffer, source, length + 1);
    WordWrap(48, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
}

std::string LegacyWrapped(const char* source, int language, bool pirateDay)
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    const int previousLanguage = g_textFormatter.m_language;
    const bool previousPirateDay = g_bTalkLikeAPirateDay;
    const char previousCanadian = g_bCanadian;

    g_textFormatter.m_language = language;
    g_bTalkLikeAPirateDay = pirateDay;
    g_bCanadian = 0;
    PiratesSrand(73);
    g_textFormatter.SetText(source);
    WordWrap(48, 0);
    const std::string wrapped(g_strBuffer);

    std::memcpy(g_strBuffer, saved, sizeof(saved));
    g_textFormatter.m_language = previousLanguage;
    g_bTalkLikeAPirateDay = previousPirateDay;
    g_bCanadian = previousCanadian;
    PiratesSrand(73);
    return wrapped;
}

void RequireMessageBox(const std::string& expected)
{
    Require(s_box.calls == 1, "a selected refusal must produce exactly one MessageBox");
    Require(s_box.x == g_hudWidth / 16 && s_box.y == g_hudHeight / 16,
            "MessageBox coordinates must remain g_hudWidth/16 and g_hudHeight/16");
    Require(s_box.image.empty(), "the refusal MessageBox image must remain empty");
    Require(s_box.disabledOptions == 0, "the refusal MessageBox must not disable options");
    Require(s_box.timeoutMs == MESSAGE_BOX_NO_TIMEOUT, "the refusal MessageBox must not time out");
    Require(s_box.drawScene == nullptr && s_box.onFrame == nullptr,
            "the helper-only harness must pass the supplied null scene/frame callbacks unchanged");
    Require(s_box.defaultOption == -1, "the refusal MessageBox default option must remain -1");
    Require(!s_box.playMusic && !s_box.noEscape,
            "the refusal MessageBox must preserve its music and Escape flags");
    Require(s_box.text == expected,
            "the MessageBox must receive the exact complete text after production WordWrap(48, 0)");
}

void RequireNoMessageBox()
{
    Require(s_box.calls == 0, "a non-refusal condition must not show a MessageBox");
}

bool Show(bool forceFailure = false, std::size_t capacity = sizeof(g_strBuffer), bool* usedUtf8 = nullptr)
{
    return ShipwrightTestShowPirateHavenRefusal(kTestCity, forceFailure, capacity, usedUtf8);
}

void SetResidentCaptainGrudge()
{
    const int captain = TOP_PIRATE_COUNT - 1;
    g_topPirates[captain].goldPlundered = 100;
    g_topPirates[captain].baseCity = kTestCity;
    g_topPirates[captain].flags = TPF_PlayerGotTreasure;
}

void TestPirateHunterPriority()
{
    ResetWorld();
    SetResidentCaptainGrudge();
    g_player.favorWithNations[NAT_Pirate] = HAVEN_HOSTILE_FAVOR_BELOW - 1;
    Require(HasHavenCaptainGrudge(kTestCity),
            "the real Challenge.cpp predicate must report the resident captain's grudge in this fixture");
    bool usedUtf8 = false;
    Require(Show(false, sizeof(g_strBuffer), &usedUtf8),
            "hostile pirate favour must select and show the pirate-hunter refusal");
    Require(usedUtf8, "Russian refusal must use the UTF-8 literal path");
    RequireMessageBox(WrapLiteral(g_textPirateHunter));
}

void TestCaptainGrudge()
{
    ResetWorld();
    SetResidentCaptainGrudge();
    g_player.favorWithNations[NAT_Pirate] = HAVEN_HOSTILE_FAVOR_BELOW;
    Require(HasHavenCaptainGrudge(kTestCity),
            "the real Challenge.cpp predicate must identify the resident captain grudge");
    bool usedUtf8 = false;
    Require(Show(false, sizeof(g_strBuffer), &usedUtf8),
            "a resident captain grudge must select and show the refusal");
    Require(usedUtf8, "Russian CaptainGrudge refusal must use the UTF-8 literal path");
    RequireMessageBox(WrapLiteral(g_textCaptainGrudge));
}

void TestNoRefusal()
{
    ResetWorld();
    g_player.favorWithNations[NAT_Pirate] = HAVEN_HOSTILE_FAVOR_BELOW;
    Require(!HasHavenCaptainGrudge(kTestCity),
            "the real Challenge.cpp predicate must report no grudge for an empty resident-pirate table");
    bool usedUtf8 = true;
    Require(!Show(false, sizeof(g_strBuffer), &usedUtf8),
            "non-hostile favour without a resident-captain grudge must not show a refusal");
    Require(!usedUtf8, "a no-refusal path must not format any text");
    RequireNoMessageBox();
}

void TestRelationsDisabled()
{
    ResetWorld();
    g_bPirateHavenRelations = false;
    g_player.favorWithNations[NAT_Pirate] = HAVEN_HOSTILE_FAVOR_BELOW - 2;
    Require(!Show(), "disabled pirate-haven relations must bypass the refusal");
    RequireNoMessageBox();
}

void TestWrongCityNation()
{
    ResetWorld();
    g_cityStats[kTestCity].nation = NAT_English;
    g_player.favorWithNations[NAT_Pirate] = HAVEN_HOSTILE_FAVOR_BELOW - 2;
    Require(!Show(), "a non-pirate city must bypass the pirate-haven refusal");
    RequireNoMessageBox();
}

void TestRussianUtf8Fallback()
{
    ResetWorld();
    g_player.favorWithNations[NAT_Pirate] = HAVEN_HOSTILE_FAVOR_BELOW - 1;
    bool usedUtf8 = false;
    Utf8Text formatted;
    Require(g_textFormatter.FormatUtf8Literal(g_textPirateHunter, &formatted),
            "the literal formatter must resolve the Russian source without token processing");
    Require(formatted.Bytes() == g_textPirateHunter,
            "the current Russian catalogue miss must preserve the exact original English-source fallback");
    Require(Show(false, sizeof(g_strBuffer), &usedUtf8),
            "Russian pirate-hunter refusal must be published");
    Require(usedUtf8, "the Russian refusal must be formatted through TryFormatUtf8LiteralToBuffer");
    RequireMessageBox(WrapLiteral(g_textPirateHunter));
}

void TestLegacyPirateDay()
{
    ResetWorld();
    g_player.favorWithNations[NAT_Pirate] = HAVEN_HOSTILE_FAVOR_BELOW - 1;
    const std::string expected = LegacyWrapped(g_textPirateHunter, LANGUAGE_RUSSIAN, true);
    g_bTalkLikeAPirateDay = true;
    bool usedUtf8 = true;
    PiratesSrand(73);
    Require(Show(false, sizeof(g_strBuffer), &usedUtf8),
            "Pirate-Day mode must preserve the selected refusal through the legacy formatter");
    Require(!usedUtf8, "Pirate-Day mode must not use the UTF-8 literal formatter");
    RequireMessageBox(expected);
}

void TestLegacyNonRussian()
{
    ResetWorld();
    SetResidentCaptainGrudge();
    const std::string expected = LegacyWrapped(g_textCaptainGrudge, LANGUAGE_ENGLISH_US, false);
    g_textFormatter.m_language = LANGUAGE_ENGLISH_US;
    bool usedUtf8 = true;
    Require(Show(false, sizeof(g_strBuffer), &usedUtf8),
            "non-Russian Shipwright refusal must retain the legacy formatter path");
    Require(!usedUtf8, "non-Russian refusal must not use the UTF-8 literal formatter");
    RequireMessageBox(expected);
}

void TestUtf8FormattingFailure()
{
    ResetWorld();
    g_player.favorWithNations[NAT_Pirate] = HAVEN_HOSTILE_FAVOR_BELOW - 1;
    const std::string expected = LegacyWrapped(g_textPirateHunter, LANGUAGE_RUSSIAN, false);
    bool usedUtf8 = true;
    Require(Show(true, sizeof(g_strBuffer), &usedUtf8),
            "a failed UTF-8 formatting attempt must not suppress the selected refusal");
    Require(!usedUtf8, "an injected UTF-8 formatting failure must select the legacy fallback");
    RequireMessageBox(expected);
}

void TestUtf8BufferCopyFailure()
{
    ResetWorld();
    SetResidentCaptainGrudge();
    const std::string expected = LegacyWrapped(g_textCaptainGrudge, LANGUAGE_RUSSIAN, false);
    std::strcpy(g_strBuffer, "stale partial content");
    bool usedUtf8 = true;
    Require(Show(false, 1, &usedUtf8),
            "a failed UTF-8 buffer copy must not suppress the selected refusal");
    Require(!usedUtf8, "an undersized UTF-8 destination must force the legacy fallback");
    RequireMessageBox(expected);
}

} // namespace

int ShipwrightPackage3CaptureMessageBox(int x, int y, const char* image,
                                        unsigned int disabledOptions, unsigned int timeoutMs,
                                        MessageBoxSceneFn drawScene, MessageBoxFrameFn onFrame,
                                        int defaultOption, bool playMusic, bool noEscape)
{
    ++s_box.calls;
    s_box.x = x;
    s_box.y = y;
    s_box.image = image != nullptr ? image : "<null>";
    s_box.disabledOptions = disabledOptions;
    s_box.timeoutMs = timeoutMs;
    s_box.drawScene = drawScene;
    s_box.onFrame = onFrame;
    s_box.defaultOption = defaultOption;
    s_box.playMusic = playMusic;
    s_box.noEscape = noEscape;
    s_box.text = g_strBuffer;
    return 1;
}

int main(int argc, char** argv)
{
    try {
        Require(argc == 2, "expected one Shipwright refusal scenario name");
        const std::string scenario(argv[1]);
        if (scenario == "pirate_hunter_priority") TestPirateHunterPriority();
        else if (scenario == "captain_grudge") TestCaptainGrudge();
        else if (scenario == "no_refusal") TestNoRefusal();
        else if (scenario == "relations_disabled") TestRelationsDisabled();
        else if (scenario == "wrong_city_nation") TestWrongCityNation();
        else if (scenario == "russian_utf8_fallback") TestRussianUtf8Fallback();
        else if (scenario == "legacy_pirate_day") TestLegacyPirateDay();
        else if (scenario == "legacy_non_russian") TestLegacyNonRussian();
        else if (scenario == "utf8_format_failure") TestUtf8FormattingFailure();
        else if (scenario == "utf8_buffer_copy_failure") TestUtf8BufferCopyFailure();
        else throw std::runtime_error("unknown Shipwright refusal scenario: " + scenario);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Shipwright refusal scenario failed: " << error.what() << "\n";
        return 1;
    }
}
