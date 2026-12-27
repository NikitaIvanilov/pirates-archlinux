#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

#include "audio/GameAudio.h"
#include "core/Cp1251.h"
#include "core/TextWrap.h"
#include "core/Utf8Text.h"
#include "formatter_package_3a_test_support.h"
#include "game/EventLog.h"
#include "game/GameGlobals.h"
#include "scene/TownInterior.h"
#include "ui/MessageBox.h"

bool GovernorTestFormatPromotionText(int nationalityIndex, int rankIndex, int rankBonusIndex,
                                     int failOperation);
bool GovernorTestRunPromotion(int cityIndex, int failOperation);

float g_pendingScreenFlash = 0.0f;
Sound2D* g_sceneSpeech = nullptr;
Sound2D* g_daughterSpeech = nullptr;
Sound2D* g_governorSpeech = nullptr;

namespace {
int s_fallbackDiagnostics = 0;
int s_redressCalls = 0;
int s_soundCalls = 0;
int s_animationCalls = 0;
int s_messageBoxCalls = 0;
int s_releaseSpeechCalls = 0;
int s_lastRedressCity = -1;
int s_lastRedressNation = 0;
int s_lastSoundScript = -1;
int s_lastSoundVolume = 0;
int s_lastSoundPan = 0;
int s_lastSoundPitch = 0;
Sound2D** s_lastSoundHandle = nullptr;
float s_lastSoundFadeIn = 0.0f;
int s_lastSoundVariant = 0;
int s_lastAnimation = -1;
std::string s_messageBoxText;

void Require(bool condition, const std::string& message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void ResetEffects()
{
    s_fallbackDiagnostics = 0;
    s_redressCalls = 0;
    s_soundCalls = 0;
    s_animationCalls = 0;
    s_messageBoxCalls = 0;
    s_releaseSpeechCalls = 0;
    s_lastRedressCity = -1;
    s_lastRedressNation = 0;
    s_lastSoundScript = -1;
    s_lastSoundVolume = 0;
    s_lastSoundPan = 0;
    s_lastSoundPitch = 0;
    s_lastSoundHandle = nullptr;
    s_lastSoundFadeIn = 0.0f;
    s_lastSoundVariant = 0;
    s_lastAnimation = -1;
    s_messageBoxText.clear();
}

void Initialize(int nation, int rankBeforePromotion)
{
    ResetEffects();
    Package3AInitializeFormatter();
    g_bTalkLikeAPirateDay = false;

    std::memset(g_eventLog, 0, sizeof(g_eventLog));
    g_logEventCount = 0;
    g_strBuffer[0] = '\0';

    g_cityStats[0].nation = static_cast<eNation>(nation);
    g_cityStats[0].flags = CF_None;
    g_player.promotions[nation] = static_cast<short>(rankBeforePromotion);
    g_player.promotionCities[nation] = 37;
    g_player.favorWithNations[nation] = 6;
    g_player.allegiance = NAT_Dutch;
    g_player.morale = 19;
    g_player.stock[GT_Gold] = 1234;
    g_cities[0].playerFavor = 5;
    g_topPirates[0].promotionsEarned = 11;
    g_pendingScreenFlash = 0.0f;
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

std::string LegacyCp1251ToUtf8(const std::string& text)
{
    Utf8Text utf8;
    if (Utf8Text::TryCreate(text, utf8)) {
        return std::string(utf8.Bytes());
    }
    for (unsigned char byte : text) {
        char32_t codePoint = 0;
        Require(Cp1251::DecodeByte(byte, &codePoint), "legacy fallback contains an invalid CP1251 byte");
        Require(utf8.AppendCodePoint(codePoint), "legacy fallback could not be converted to UTF-8");
    }
    return std::string(utf8.Bytes());
}

void VerifyPromotionSideEffects(int nation, int rankBeforePromotion)
{
    Require(g_player.promotions[nation] == rankBeforePromotion + 1,
            "the production C06 path must increment the rank exactly once");
    Require(g_player.promotionCities[nation] == 0,
            "the production C06 path must assign the promotion city exactly once");
    Require(g_player.favorWithNations[nation] == 6 && g_cities[0].playerFavor == 6,
            "the production C06 path must preserve national favor and increment town favor once");
    Require(g_player.allegiance == nation,
            "the production C06 path must update allegiance exactly once");
    Require(g_player.morale == 20,
            "the production C06 path must increment morale exactly once");
    Require(g_cityStats[0].flags & CF_PromotedThisVisit,
            "the production C06 path must set the promoted-this-visit flag");
    Require(g_topPirates[0].promotionsEarned == 12,
            "the production C06 path must increment the top-pirate promotion counter exactly once");
    Require(g_logEventCount == 1,
            "the real EventLog::AddLogEvent must append exactly one promotion event");
    Require(g_eventLog[0].type == LE_PlayerGotPromoted &&
            g_eventLog[0].arg1 == (nation << 4 | (rankBeforePromotion + 1)) &&
            g_eventLog[0].arg2 == 0 && g_eventLog[0].arg3 == 0,
            "the promotion event must retain its original type and payload");
    Require(s_redressCalls == 1 && s_lastRedressCity == 0 && s_lastRedressNation == -1,
            "promotion scene redress must occur exactly once with the original arguments");
    Require(s_soundCalls == 1 && s_lastSoundScript == S2D_Generic_FameSting,
            "the promotion fame sound must be queued exactly once");
    Require(s_lastSoundVolume == -1 && s_lastSoundPan == -1 && s_lastSoundPitch == -1 &&
            s_lastSoundHandle == nullptr && s_lastSoundFadeIn == -1.0f && s_lastSoundVariant == -1,
            "the fame sound must retain every original QueuePlaySound2D argument");
    Require(s_animationCalls == 1 && s_lastAnimation == 1070,
            "the promotion animation must play exactly once");
    Require(s_messageBoxCalls == 1,
            "the production C06 path must show exactly one message box");
    Require(s_releaseSpeechCalls == 3,
            "one StopTownDialogSounds call must release the three original speech handles exactly once");
    Require(g_pendingScreenFlash == -0.5f,
            "the original promotion message-box flash must remain in place");
}

void TestRussianRawChain()
{
    Initialize(NAT_Spanish, R_Captain);
    const std::string expected =
        "За верную службу короне Испании вас повышают до звания «Майор». Поздравляем! "
        "(Отныне ремонт кораблей будет обходиться дешевле в портах Испании)\n";

    Require(GovernorTestFormatPromotionText(NAT_Spanish, R_Major, R_Major, 0),
            "Russian C06 O32/O33 raw chain should publish its staged UTF-8 value");
    Require(std::string(g_strBuffer) == expected,
            "raw O32/O33 output must preserve fragment order, punctuation, O32 trailing space, and O33 newline");
}

void TestRussianChainOutput()
{
    Initialize(NAT_Spanish, R_Captain);
    const std::string expected =
        "За верную службу короне Испании вас повышают до звания «Майор». Поздравляем! "
        "(Отныне ремонт кораблей будет обходиться дешевле в портах Испании)\n";
    const std::string expectedWrapped = WrappedExpected(expected);

    Require(GovernorTestRunPromotion(0, 0),
            "successful Russian C06 production path should report the promotion");
    Require(s_messageBoxText == expectedWrapped,
            "the complete O32/O33 Russian message at ShowMessageBox differs after WordWrap(48, 0)");
    Require(std::string(g_strBuffer) == expectedWrapped,
            "the published Governor buffer must match the text captured at the real box boundary");
    Require(s_messageBoxText.find("«Майор»") != std::string::npos,
            "O32 must resolve the post-increment RANK index as Major");
    Require(s_messageBoxText.find("Испании") != std::string::npos,
            "O33 must resolve NATIONALITY after RANKBONUS despite WordWrap inserting line breaks");
    VerifyPromotionSideEffects(NAT_Spanish, R_Captain);
    Require(s_fallbackDiagnostics == 0,
            "valid Russian C06 fragments must not use legacy fallback");
}

void TestTypedTokenDomainsAndOrder()
{
    Initialize(NAT_Dutch, R_Count);
    const std::string expected =
        "За верную службу короне Голландии вас повышают до звания «Маркиз». Поздравляем! "
        "(Теперь купцы будут предлагать гораздо больше товаров в портах Голландии)\n";
    const std::string expectedWrapped = WrappedExpected(expected);

    Require(GovernorTestRunPromotion(0, 0),
            "valid Dutch/Marquis C06 production path should report the promotion");
    Require(s_messageBoxText == expectedWrapped,
            "NATIONALITY, RANK and RANKBONUS substitutions or O33 argument order changed");
    VerifyPromotionSideEffects(NAT_Dutch, R_Count);
    Require(s_fallbackDiagnostics == 0,
            "valid second Russian C06 fixture must not use legacy fallback");
}

void TestAtomicFallback(int failOperation)
{
    Initialize(NAT_Spanish, R_Captain);
    const std::string expected =
        "За верную службу короне Испании вас повышают до звания «Майор». Поздравляем! "
        "(Отныне ремонт кораблей будет обходиться дешевле в портах Испании)\n";
    const std::string expectedWrapped = WrappedExpected(expected);

    Require(GovernorTestRunPromotion(0, failOperation),
            "formatting fallback must not suppress the production promotion action");
    Require(LegacyCp1251ToUtf8(s_messageBoxText) == expectedWrapped,
            "whole-chain fallback must replay O32, O33 and WordWrap before ShowMessageBox");
    Require(LegacyCp1251ToUtf8(std::string(g_strBuffer)) == expectedWrapped,
            "whole-chain fallback must publish the complete legacy output buffer");
    Require(s_fallbackDiagnostics == 1,
            "one failed Russian C06 chain must emit exactly one fallback diagnostic");
    VerifyPromotionSideEffects(NAT_Spanish, R_Captain);
}
} // namespace

void OutputRemarkStringF(const char*, ...)
{
    ++s_fallbackDiagnostics;
}

void RedressTownScenePlayer(int cityIndex, int nation)
{
    ++s_redressCalls;
    s_lastRedressCity = cityIndex;
    s_lastRedressNation = nation;
}

void PlayTownSceneAnimation(int animation)
{
    ++s_animationCalls;
    s_lastAnimation = animation;
}

// ShowMessageBox receives this callback but does not invoke it in the promotion test harness.
unsigned int DrawTownScene()
{
    return 0;
}

void ReleaseSound2D(Sound2D** handle)
{
    ++s_releaseSpeechCalls;
    if (handle != nullptr) {
        *handle = nullptr;
    }
}

int GovernorPackage3ECaptureMessageBox(const char* text)
{
    ++s_messageBoxCalls;
    s_messageBoxText = text != nullptr ? text : "";
    return 1;
}

void GovernorPackage3ERecordQueuedSound(int script, int volume, int pan, int pitch,
                                        Sound2D** handle, float fadeIn, int variant)
{
    ++s_soundCalls;
    s_lastSoundScript = script;
    s_lastSoundVolume = volume;
    s_lastSoundPan = pan;
    s_lastSoundPitch = pitch;
    s_lastSoundHandle = handle;
    s_lastSoundFadeIn = fadeIn;
    s_lastSoundVariant = variant;
}

int main(int argc, char** argv)
{
    try {
        Require(argc == 2, "expected one C06 scenario name");
        const std::string scenario(argv[1]);
        if (scenario == "russian_raw_chain") {
            TestRussianRawChain();
        } else if (scenario == "russian_chain_output") {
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
