#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "audio/GameAudio.h"
#include "core/TextFormat.h"
#include "core/TextWrap.h"
#include "core/Utf8FormatName.h"
#include "core/Utf8Text.h"
#include "duel/Duel.h"
#include "formatter_package_3a_test_support.h"
#include "game/EventLog.h"
#include "game/GameGlobals.h"
#include "scene/TownInterior.h"
#include "town/TownLeaders.h"
#include "ui/MessageBox.h"

bool GovernorTestFormatPromotionText(int nationalityIndex, int rankIndex, int rankBonusIndex,
                                     int failOperation);
bool GovernorTestRunPromotion(int cityIndex, int failOperation);
bool GovernorTestRunFencingMasterOffer(int cityIndex, unsigned int gameFlags,
                                       int difficulty, int choice, int failOperation);
bool GovernorTestRunJewelryRequest(int cityIndex, int inventory, int choice, int failOperation);
bool GovernorTestRunDiplomacySummary(int cityIndex, int failOperation, bool forceLegacy,
                                      int expectedAtWarMask, int expectedEnemies);

float g_pendingScreenFlash = 0.0f;
Sound2D* g_sceneSpeech = nullptr;
Sound2D* g_daughterSpeech = nullptr;
Sound2D* g_governorSpeech = nullptr;
int g_sceneEndsBoxWait = 0;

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
int s_fencingBoxCalls = 0;
int s_fencingBoxX = 0;
int s_fencingBoxY = 0;
unsigned int s_fencingBoxTimeout = 0;
int s_fencingStopMansionCalls = 0;
bool s_fencingStopMansionArgument = false;
int s_fencingPopCameraCalls = 0;
int s_fencingRestoreCameraCalls = 0;
int s_fencingStartGovernorSoundsCalls = 0;
int s_fencingMusicCalls = 0;
int s_fencingDuelCalls = 0;
unsigned int s_fencingFlagsAtDuel = 0;
std::string s_fencingTextAtDuel;
int s_fencingDuelStage = -1;
int s_fencingDuelNation = -1;

struct JewelryBoxCall {
    int x;
    int y;
    unsigned int timeout;
    std::string text;
    int choice;
};
struct JewelryAnimationState {
    int animation;
    int inventory;
    int romanceProgress;
    int playerFavor;
    int totalDanceScore;
};
bool s_captureJewelryEvents = false;
std::vector<std::string> s_jewelryEvents;
std::vector<JewelryBoxCall> s_jewelryBoxes;
std::vector<JewelryAnimationState> s_jewelryAnimationStates;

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
    s_fencingBoxCalls = 0;
    s_fencingBoxX = 0;
    s_fencingBoxY = 0;
    s_fencingBoxTimeout = 0;
    s_fencingStopMansionCalls = 0;
    s_fencingStopMansionArgument = false;
    s_fencingPopCameraCalls = 0;
    s_fencingRestoreCameraCalls = 0;
    s_fencingStartGovernorSoundsCalls = 0;
    s_fencingMusicCalls = 0;
    s_fencingDuelCalls = 0;
    s_fencingFlagsAtDuel = 0;
    s_fencingTextAtDuel.clear();
    s_fencingDuelStage = -1;
    s_fencingDuelNation = -1;
    s_captureJewelryEvents = false;
    s_jewelryEvents.clear();
    s_jewelryBoxes.clear();
    s_jewelryAnimationStates.clear();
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

std::string LegacyWrappedExpected(int nationalityIndex, int rankIndex, int rankBonusIndex)
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(
        "In recognition of your service to the @NATIONALITY crown, I am pleased to promote you "
        "to the rank of @RANK, Congratulations! ",
        nationalityIndex, rankIndex);
    g_textFormatter.AppendText("(@RANKBONUS in @NATIONALITY ports)\n",
                                rankBonusIndex, nationalityIndex);
    WordWrap(48, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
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
    const std::string expectedLegacyWrapped = LegacyWrappedExpected(NAT_Spanish, R_Major, R_Major);

    Require(GovernorTestRunPromotion(0, failOperation),
            "formatting fallback must not suppress the production promotion action");
    Require(s_messageBoxText == expectedLegacyWrapped,
            "whole-chain fallback must replay the original legacy O32, O33 and WordWrap before ShowMessageBox");
    Require(std::string(g_strBuffer) == expectedLegacyWrapped,
            "whole-chain fallback must publish the exact original legacy output buffer");
    Require(s_fallbackDiagnostics == 1,
            "one failed Russian C06 chain must emit exactly one fallback diagnostic");
    VerifyPromotionSideEffects(NAT_Spanish, R_Captain);
}


const char kJewelryOpening[] =
    "'@RANK @PCNAME, I understand you are quite a successful young swashbuckler. ";
const char kJewelryContinuation[] =
    "I have always dreamt of wearing a flashing ruby ring or sparkling diamond necklace. "
    "Perhaps you shall come upon one in your travels.'";
const char kJewelryEmptyAnswer[] = "\n I hope that I shall, madam.\n";
const char kJewelryOneAnswer[] = "\n I just happen to have @APROP1!\n";
const char kJewelryTwoAnswer[] = "\n I just happen to have @APROP2!\n";
const char kJewelryUmmmAnswer[] = " Ummm, I wouldn't know where to look.\n";

std::string ExpectedUtf8Fragment(const char* source,
                                 const std::vector<Utf8FormatArgument>& arguments)
{
    Utf8Text formatted;
    Require(g_textFormatter.FormatUtf8(source, arguments, &formatted),
            std::string("reference FormatUtf8 failed for fragment: ") + source);
    const std::string_view bytes = formatted.Bytes();
    return std::string(bytes.data(), bytes.size());
}

void AppendExpectedUtf8(std::string& output, const char* source,
                        const std::vector<Utf8FormatArgument>& arguments)
{
    output += ExpectedUtf8Fragment(source, arguments);
}

std::string ExpectedJewelryUtf8Raw(int inventory)
{
    const auto playerName = Utf8FormatName::TryCreate(g_playerName);
    Require(playerName.has_value(), "the Russian C08 player NameRecord must convert to typed UTF-8");
    std::string output;
    AppendExpectedUtf8(output, kJewelryOpening,
                       {Utf8FormatArgument::ListIndex(R_Captain), *playerName});
    AppendExpectedUtf8(output, kJewelryContinuation, {});
    if (inventory == 0) {
        AppendExpectedUtf8(output, kJewelryEmptyAnswer, {});
    } else {
        if (inventory == 1) {
            AppendExpectedUtf8(output, kJewelryOneAnswer,
                               {Utf8FormatArgument::ListIndex(IT_Jewelry)});
        }
        if (inventory == 2) {
            AppendExpectedUtf8(output, kJewelryTwoAnswer,
                               {Utf8FormatArgument::ListIndex(IT_Jewelry)});
        }
        AppendExpectedUtf8(output, kJewelryUmmmAnswer, {});
    }
    return output;
}

std::string WrappedExpectedAtWidth(const std::string& text, int width)
{
    Require(text.size() < sizeof(g_strBuffer), "expected C08 fixture exceeds g_strBuffer");
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    std::memcpy(g_strBuffer, text.data(), text.size());
    g_strBuffer[text.size()] = '\0';
    WordWrap(width, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
}

std::string LegacyJewelryWrappedExpected()
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(kJewelryOpening, R_Captain, g_playerName);
    g_textFormatter.AppendText(kJewelryContinuation);
    if (g_player.specialItems[IT_Jewelry] == 0) {
        g_textFormatter.AppendText(kJewelryEmptyAnswer);
    } else {
        if (g_player.specialItems[IT_Jewelry] == 1) {
            g_textFormatter.AppendText(kJewelryOneAnswer, IT_Jewelry);
        }
        if (g_player.specialItems[IT_Jewelry] == 2) {
            g_textFormatter.AppendText(kJewelryTwoAnswer, IT_Jewelry);
        }
        g_textFormatter.AppendText(kJewelryUmmmAnswer);
    }
    WordWrap(56, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
}

void InitializeJewelry(int inventory)
{
    Package3AResetGameState();
    Initialize(NAT_Spanish, R_Captain);
    Package3ASetPlayerNames();
    g_textFormatter.m_language = LANGUAGE_RUSSIAN;
    g_cityStats[0].nation = NAT_Spanish;
    g_player.promotions[NAT_Spanish] = R_Captain;
    g_player.specialItems[IT_Jewelry] = static_cast<char>(inventory);
    g_cities[0].romanceProgress = 4;
    g_cities[0].playerFavor = 7;
    g_cities[0].totalDanceScore = 1000;
    g_hudWidth = 640;
    g_hudHeight = 480;
    g_pendingScreenFlash = 0.0f;
    g_sceneEndsBoxWait = 0;
    s_captureJewelryEvents = true;
}

std::string AnimationEvent(int animation)
{
    return std::string("animation:") + std::to_string(animation);
}

void RequireJewelryOrder(int secondAnimation)
{
    const std::vector<std::string> expected = {
        AnimationEvent(DAUGHTER_ANIM_RING_REQUEST),
        "box", "release", "release", "release",
        AnimationEvent(secondAnimation),
        "box", "release", "release", "release"
    };
    Require(s_jewelryEvents == expected,
            "C08 must preserve ring-request animation, first choice box, sound release, outcome animation, second box and cleanup order");
    Require(s_releaseSpeechCalls == 6,
            "the two C08 StopTownDialogSounds calls must each release the three speech handles");
    Require(s_animationCalls == 2,
            "the C08 request and outcome animations must each execute exactly once");
    Require(s_jewelryBoxes.size() == 2,
            "C08 must show the choice box and exactly one follow-up box");
    Require(s_jewelryBoxes[0].x == g_hudWidth / 8 &&
                s_jewelryBoxes[0].y == 8 &&
                s_jewelryBoxes[0].timeout == MESSAGE_BOX_NO_TIMEOUT,
            "the C08 daughter choice box must retain its original position and timeout");
}

void VerifyJewelryGivenState(int originalInventory)
{
    Require(g_player.specialItems[IT_Jewelry] == originalInventory - 1,
            "the GIVE choice must decrement the jewelry inventory exactly once");
    Require(g_cities[0].romanceProgress == 5 && g_cities[0].playerFavor == 8,
            "the GIVE choice must increment romance progress and daughter favor exactly once");
    Require(g_cities[0].totalDanceScore == 1000 + originalInventory * 250,
            "the GIVE choice must add the original inventory count to the dance score exactly once");
    Require(s_jewelryAnimationStates.size() == 2,
            "both C08 animations must be captured");
    const JewelryAnimationState& gift = s_jewelryAnimationStates[1];
    Require(gift.animation == DAUGHTER_ANIM_JEWELRY_GIVEN &&
                gift.inventory == originalInventory - 1 &&
                gift.romanceProgress == 5 && gift.playerFavor == 8 &&
                gift.totalDanceScore == 1000 + originalInventory * 250,
            "inventory, romance, favor and score must update before the gift animation");
}

void TestC08RussianInventory(int inventory)
{
    InitializeJewelry(inventory);
    const std::string expectedRaw = ExpectedJewelryUtf8Raw(inventory);
    const std::string expectedWrapped = WrappedExpectedAtWidth(expectedRaw, 56);
    Require(expectedRaw.find("Капитан Иван") != std::string::npos,
            "O53 must preserve RANK then the validated PCNAME");
    Require(expectedRaw.find("Я всегда мечтала носить") != std::string::npos,
            "O54 must retain the continuation before the conditional answer");
    if (inventory == 0) {
        const std::string emptyReply = ExpectedUtf8Fragment(kJewelryEmptyAnswer, {});
        Require(expectedRaw.find(emptyReply) != std::string::npos &&
                    expectedRaw.find(ExpectedUtf8Fragment(kJewelryOneAnswer,
                        {Utf8FormatArgument::ListIndex(IT_Jewelry)})) == std::string::npos &&
                    expectedRaw.find(ExpectedUtf8Fragment(kJewelryTwoAnswer,
                        {Utf8FormatArgument::ListIndex(IT_Jewelry)})) == std::string::npos,
                "inventory zero must select O55 only, with neither APROP reply");
    } else {
        const bool isOne = inventory == 1;
        const std::string selectedReply = ExpectedUtf8Fragment(
            isOne ? kJewelryOneAnswer : kJewelryTwoAnswer,
            {Utf8FormatArgument::ListIndex(IT_Jewelry)});
        const std::string otherReply = ExpectedUtf8Fragment(
            isOne ? kJewelryTwoAnswer : kJewelryOneAnswer,
            {Utf8FormatArgument::ListIndex(IT_Jewelry)});
        const std::string o58Reply = ExpectedUtf8Fragment(kJewelryUmmmAnswer, {});
        Require(!selectedReply.empty() && !otherReply.empty() &&
                    selectedReply != otherReply && !o58Reply.empty() &&
                    expectedRaw.find(selectedReply) != std::string::npos &&
                    expectedRaw.find(otherReply) == std::string::npos &&
                    expectedRaw.find(o58Reply) != std::string::npos,
                isOne
                    ? "inventory one must select APROP1 then O58 and must not select APROP2"
                    : "inventory two must select APROP2 then O58 and must not select APROP1");
    }

    Require(GovernorTestRunJewelryRequest(0, inventory, 0, 0),
            "the real production C08 handler must complete");
    Require(s_jewelryBoxes[0].text == expectedWrapped,
            "the complete staged Russian C08 output must match the typed-fragment reference after WordWrap(56, 0)");
    const bool hasEmptyAnswer =
        s_jewelryBoxes[0].text.find("Надеюсь, так и будет, мадам.") != std::string::npos;
    Require(hasEmptyAnswer == (inventory == 0),
            "the empty-inventory O55 fragment must appear only for inventory zero");
    Require(s_fallbackDiagnostics == 0,
            "valid Russian C08 output must not invoke the legacy fallback");
    Require(g_pendingScreenFlash == -0.5f,
            "the C08 request must retain its original pending screen flash");
    RequireJewelryOrder(inventory == 0 ? DAUGHTER_ANIM_RING_HOPE : DAUGHTER_ANIM_JEWELRY_GIVEN);

    if (inventory == 0) {
        Require(g_player.specialItems[IT_Jewelry] == 0 &&
                    g_cities[0].romanceProgress == 4 && g_cities[0].playerFavor == 7 &&
                    g_cities[0].totalDanceScore == 900,
                "empty inventory cannot be given and must retain the original ten-percent score penalty");
        Require(g_sceneEndsBoxWait == 0,
                "the timed no-jewelry box must restore g_sceneEndsBoxWait to zero");
        Require(s_jewelryBoxes[1].text.empty(),
                "the no-jewelry response box must retain the original cleared buffer");
    } else {
        VerifyJewelryGivenState(inventory);
        Require(!s_jewelryBoxes[1].text.empty(),
                "the independent O59 gratitude box must follow a successful gift");
    }
}

void TestC08KeepChoice()
{
    InitializeJewelry(2);
    const std::string expected = WrappedExpectedAtWidth(ExpectedJewelryUtf8Raw(2), 56);
    Require(GovernorTestRunJewelryRequest(0, 2, 1, 0),
            "the non-GIVE response must complete the production C08 handler");
    Require(s_jewelryBoxes[0].text == expected,
            "the C08 request shown for a retained gift must be the complete APROP2 chain");
    RequireJewelryOrder(DAUGHTER_ANIM_JEWELRY_KEPT);
    Require(g_player.specialItems[IT_Jewelry] == 2 &&
                g_cities[0].romanceProgress == 4 && g_cities[0].playerFavor == 7 &&
                g_cities[0].totalDanceScore == 900,
            "declining a nonzero jewelry gift must not consume inventory or award romance/favor and must apply the original score penalty");
    Require(g_sceneEndsBoxWait == 0 && s_jewelryBoxes[1].text.empty(),
            "the kept-jewelry timed box must retain the original cleared buffer and reset behavior");
}

void TestC08NonRussianLegacy()
{
    InitializeJewelry(2);
    g_textFormatter.m_language = LANGUAGE_ENGLISH_US;
    const std::string expected = LegacyJewelryWrappedExpected();
    Require(GovernorTestRunJewelryRequest(0, 2, 1, 0),
            "the non-Russian C08 legacy path must remain active");
    Require(s_jewelryBoxes[0].text == expected,
            "non-Russian C08 must preserve all original legacy fragments and WordWrap(56, 0)");
    Require(s_fallbackDiagnostics == 0,
            "the intentional non-Russian C08 legacy path must not report UTF-8 failure");
    RequireJewelryOrder(DAUGHTER_ANIM_JEWELRY_KEPT);
}

void TestC08PirateDayLegacy()
{
    InitializeJewelry(2);
    g_bTalkLikeAPirateDay = true;
    const std::string expected = LegacyJewelryWrappedExpected();
    Require(GovernorTestRunJewelryRequest(0, 2, 1, 0),
            "Russian Pirate Day must retain the C08 legacy path");
    Require(s_jewelryBoxes[0].text == expected,
            "Russian Pirate Day must preserve per-fragment OnTextFormatted behavior");
    Require(s_fallbackDiagnostics == 0,
            "the intentional Pirate Day legacy path is not a UTF-8 failure");
    RequireJewelryOrder(DAUGHTER_ANIM_JEWELRY_KEPT);
}

void TestC08AtomicFallback(int failOperation)
{
    InitializeJewelry(2);
    const std::string expectedLegacy = LegacyJewelryWrappedExpected();
    Require(GovernorTestRunJewelryRequest(0, 2, 0, failOperation),
            "a failed C08 fragment must not suppress the real production choice handling");
    Require(s_jewelryBoxes[0].text == expectedLegacy,
            "failure in an early or later C08 fragment must discard staged UTF-8 and replay O53-O58 plus WordWrap as one legacy chain");
    Require(s_fallbackDiagnostics == 1,
            "one failed C08 chain must emit exactly one fallback diagnostic");
    RequireJewelryOrder(DAUGHTER_ANIM_JEWELRY_GIVEN);
    VerifyJewelryGivenState(2);
}

void SetOversizedLegacyJewelryValue()
{
    TextVariable* variable = nullptr;
    for (unsigned int i = 0; i < g_textFormatter.m_variables.GetSize(); ++i) {
        TextVariable* candidate = g_textFormatter.m_variables.GetAt(i);
        if (candidate != nullptr && _stricmp(candidate->name.m_chars, "APROP1") == 0) {
            variable = candidate;
            break;
        }
    }
    Require(variable != nullptr && variable->values != nullptr &&
                variable->values->GetSize() > static_cast<unsigned int>(IT_Jewelry),
            "the real APROP1 text.ini token/list must be loaded");
    const std::string cp1251Value(2000, static_cast<char>(0xDF));
    variable->values->SetAt(IT_Jewelry, String(cp1251Value.c_str()));
    variable->valuesAreUtf8 = false;
}

void TestC08CopyCapacityFallback()
{
    InitializeJewelry(1);
    SetOversizedLegacyJewelryValue();
    const std::string expectedLegacy = LegacyJewelryWrappedExpected();
    Require(expectedLegacy.size() < sizeof(g_strBuffer),
            "the CP1251 fallback fixture must still fit the production output buffer");
    Require(GovernorTestRunJewelryRequest(0, 1, 0, 0),
            "bounded UTF-8 copy rejection must not suppress the real C08 flow");
    Require(s_fallbackDiagnostics == 1,
            "the oversized UTF-8 fragment must fail staged bounded copy and replay the complete legacy chain");
    Require(s_jewelryBoxes[0].text == expectedLegacy,
            "copy-capacity failure must expose the complete CP1251 message, never a partial UTF-8 prefix");
    Utf8Text utf8;
    Require(!Utf8Text::TryCreate(s_jewelryBoxes[0].text, utf8),
            "the failure result must be legacy CP1251, not mixed or partial UTF-8");
    RequireJewelryOrder(DAUGHTER_ANIM_JEWELRY_GIVEN);
    VerifyJewelryGivenState(1);
}

void InitializeFencingMaster(int language = LANGUAGE_RUSSIAN)
{
    Package3AResetGameState();
    Initialize(NAT_Spanish, R_Captain);
    g_textFormatter.m_language = language;
    g_bTalkLikeAPirateDay = false;
    g_cityStats[0].nation = NAT_Spanish;
    g_difficulty = DIF_Journeyman;
    g_gameFlags = 0;
    g_hudWidth = 640;
    g_hudHeight = 480;
    g_cities[0].daughterBeauty = 0;
}

std::string LegacyFencingMasterWrappedExpected()
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(
        "I see by the scar on your cheek that you have been wounded in battle. Perhaps a brief "
        "session with my fencing master will sharpen your skills.");
    g_textFormatter.AppendText("\n No, it is but a scratch.\n Well, practice makes perfect.\n");
    WordWrap(48, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
}

std::string RussianFencingMasterWrappedExpected()
{
    const std::string raw =
        "Судя по шраму на твоей щеке, ты был ранен в бою. Возможно, несколько уроков у моего мастера "
        "фехтования помогут тебе отточить мастерство.\n Нет, это просто царапина.\n "
        "Что ж, чем больше практики, чем лучше.\n";
    return WrappedExpected(raw);
}

void VerifyFencingMasterPromptEffects()
{
    Require(s_animationCalls == 1 && s_lastAnimation != -1,
            "the fencing-master animation must run exactly once");
    Require(s_fencingBoxCalls == 1,
            "the original fencing-master message box must be shown exactly once");
    Require(s_fencingBoxX == g_hudWidth / 12 && s_fencingBoxY == g_hudHeight / 16 &&
            s_fencingBoxTimeout == MESSAGE_BOX_NO_TIMEOUT,
            "the fencing-master message-box coordinates and timeout must remain unchanged");
    Require(s_releaseSpeechCalls == 3,
            "StopTownDialogSounds must release each of the three speech handles exactly once");
    Require(g_pendingScreenFlash != 0.0f,
            "the original fencing-master screen flash must remain present");
}

void TestRussianFencingMasterOutput()
{
    InitializeFencingMaster();
    const std::string expectedWrapped = RussianFencingMasterWrappedExpected();

    Require(GovernorTestRunFencingMasterOffer(0, GF_LostDuel | GF_InTownScene,
                                               DIF_Journeyman, 0, 0),
            "the original lost-duel/easy-difficulty condition must enter C07");
    Require(s_messageBoxText == expectedWrapped,
            "C07 Russian output mismatch. Expected: [" + expectedWrapped + "] Actual: [" + s_messageBoxText + "]");
    Require(std::string(g_strBuffer) == expectedWrapped,
            "the complete UTF-8 C07 chain must be published before the message box");
    VerifyFencingMasterPromptEffects();
    Require(s_fallbackDiagnostics == 0,
            "a valid Russian C07 chain must not invoke the legacy fallback");
    Require(s_fencingDuelCalls == 0,
            "the scratch choice must not start a duel");
    Require((g_gameFlags & GF_LostDuel) == 0 && (g_gameFlags & GF_InTownScene) != 0,
            "C07 must clear only the lost-duel flag and preserve unrelated game flags");
}

void TestNonRussianFencingMasterOutput()
{
    InitializeFencingMaster(LANGUAGE_ENGLISH_US);
    const std::string expectedWrapped = WrappedExpected(
        "I see by the scar on your cheek that you have been wounded in battle. Perhaps a brief "
        "session with my fencing master will sharpen your skills."
        "\n No, it is but a scratch.\n Well, practice makes perfect.\n");

    Require(GovernorTestRunFencingMasterOffer(0, GF_LostDuel, DIF_Apprentice, 0, 0),
            "the non-Russian lost-duel branch must remain active");
    Require(s_messageBoxText == expectedWrapped,
            "non-Russian locales must retain the original legacy C07 formatting output");
    VerifyFencingMasterPromptEffects();
    Require(s_fallbackDiagnostics == 0,
            "the non-Russian legacy path is not a UTF-8 failure");
    Require(s_fencingDuelCalls == 0,
            "the scratch choice must not start a duel");
}

void TestPirateDayKeepsLegacyFencingMasterPath()
{
    InitializeFencingMaster(LANGUAGE_RUSSIAN);
    g_bTalkLikeAPirateDay = true;
    const std::string expectedWrapped = LegacyFencingMasterWrappedExpected();

    Require(GovernorTestRunFencingMasterOffer(0, GF_LostDuel, DIF_Journeyman, 0, 0),
            "C07 must remain available when Pirate Day is active");
    Require(s_messageBoxText == expectedWrapped,
            "Russian Pirate Day must use the original OnTextFormatted legacy chain");
    VerifyFencingMasterPromptEffects();
    Require(s_fallbackDiagnostics == 0,
            "the intentional Pirate Day legacy path is not a UTF-8 formatting failure");
    Require(s_fencingDuelCalls == 0,
            "the Pirate Day scratch choice must not start a duel");
}

void TestFencingMasterAtomicFallback(int failOperation)
{
    InitializeFencingMaster();
    const std::string expectedLegacyWrapped = LegacyFencingMasterWrappedExpected();

    Require(GovernorTestRunFencingMasterOffer(0, GF_LostDuel, DIF_Journeyman, 0, failOperation),
            "a failed UTF-8 C07 chain must not suppress the original offer");
    Require(s_messageBoxText == expectedLegacyWrapped,
            "failure at either C07 operation must replay both legacy formatter operations and WordWrap");
    Require(std::string(g_strBuffer) == expectedLegacyWrapped,
            "complete C07 legacy replay must publish the same output shown by the message box");
    VerifyFencingMasterPromptEffects();
    Require(s_fallbackDiagnostics == 1,
            "one failed C07 chain must emit exactly one fallback diagnostic");
    Require(s_fencingDuelCalls == 0,
            "formatter fallback must not change the scratch choice into a duel");
}


void SetDiplomacyScenario(const std::vector<int>& wars, const std::vector<int>& treaties,
                          int nation, int rank, int language = LANGUAGE_RUSSIAN)
{
    Initialize(nation, rank);
    g_cityStats[0].nation = static_cast<eNation>(nation);
    g_textFormatter.m_language = language;
    g_bTalkLikeAPirateDay = false;
    std::memset(g_warPeace, 0, sizeof(g_warPeace));
    for (int other : wars) {
        g_warPeace[nation * 8 + other] = WP_War;
    }
    for (int other : treaties) {
        g_warPeace[nation * 8 + other] = WP_PeaceTreaty;
    }
}

std::string ExpectedDiplomacyUtf8Literal(const char* source)
{
    Utf8Text formatted;
    Require(g_textFormatter.FormatUtf8Literal(source, &formatted),
            std::string("reference FormatUtf8Literal failed for C02 fragment: ") + source);
    const std::string_view bytes = formatted.Bytes();
    return std::string(bytes.data(), bytes.size());
}

std::string ExpectedDiplomacyUtf8Nationality(int nation)
{
    Utf8Text formatted;
    const std::vector<Utf8FormatArgument> arguments = {
        Utf8FormatArgument::ListIndex(static_cast<std::size_t>(nation))
    };
    Require(g_textFormatter.FormatUtf8("the @NATIONALITY", arguments, &formatted),
            "reference FormatUtf8 failed for C02 NATIONALITY");
    const std::string_view bytes = formatted.Bytes();
    return std::string(bytes.data(), bytes.size());
}

std::string ExpectedDiplomacyUtf8Raw(const std::vector<int>& wars,
                                     const std::vector<int>& treaties, int rank)
{
    std::string output;
    if (wars.empty()) {
        output += ExpectedDiplomacyUtf8Literal(
            rank == R_None
                ? "You may be interested to know that we are at peace with our neighbors."
                : "As you know we are at peace with our neighbors.");
    } else {
        output += ExpectedDiplomacyUtf8Literal(
            rank == R_None
                ? "You may be interested to know that we are at War with:"
                : "As you know we are at War with:");
        for (int other : wars) {
            output += ExpectedDiplomacyUtf8Literal("\n- ");
            switch (other) {
                case NAT_Spanish: output += ExpectedDiplomacyUtf8Literal("the evil Spanish"); break;
                case NAT_English: output += ExpectedDiplomacyUtf8Literal("the perfidious English"); break;
                case NAT_French: output += ExpectedDiplomacyUtf8Literal("the slimy French"); break;
                case NAT_Dutch: output += ExpectedDiplomacyUtf8Literal("the greedy Dutch"); break;
                default: break;
            }
        }
        output += ExpectedDiplomacyUtf8Literal("\n");
    }
    for (std::size_t i = 0; i < treaties.size(); ++i) {
        if (i == 0) output += ExpectedDiplomacyUtf8Literal("We have a peace treaty with:");
        output += ExpectedDiplomacyUtf8Literal("\n- ");
        output += ExpectedDiplomacyUtf8Nationality(treaties[i]);
    }
    output += ExpectedDiplomacyUtf8Literal("\n");
    return output;
}

void VerifyDiplomacyParity(const std::vector<int>& wars, const std::vector<int>& treaties,
                           int nation, int rank, int failOperation = 0)
{
    SetDiplomacyScenario(wars, treaties, nation, rank);
    int expectedMask = 0;
    for (int other : wars) expectedMask |= 1 << other;

    // Capture the original CP1251 legacy replay without enabling Pirate-Day text transformations.
    Require(GovernorTestRunDiplomacySummary(0, 0, true, expectedMask, static_cast<int>(wars.size())),
            "the legacy C02 path must preserve its war mask and enemy count");
    const std::string expectedLegacy(g_strBuffer);

    g_strBuffer[0] = '\0';
    Require(GovernorTestRunDiplomacySummary(0, failOperation, false, expectedMask,
                                            static_cast<int>(wars.size())),
            "the UTF-8 C02 path must preserve its war mask and enemy count");
    const std::string expected = failOperation == 0
        ? WrappedExpectedAtWidth(ExpectedDiplomacyUtf8Raw(wars, treaties, rank), 48)
        : expectedLegacy;
    Require(std::string(g_strBuffer) == expected,
            failOperation == 0
                ? "the Russian UTF-8 C02 chain must match the independently formatted UTF-8 reference output"
                : "a failed C02 fragment must discard the staged prefix and replay the complete legacy CP1251 chain");
    Require(s_fallbackDiagnostics == (failOperation == 0 ? 0 : 1),
            "C02 must publish once on success and emit one diagnostic for whole-chain fallback");
}

void TestC02DiplomacyParity()
{
    VerifyDiplomacyParity({}, {}, NAT_Pirate, R_None);
    VerifyDiplomacyParity({NAT_Spanish}, {}, NAT_Pirate, R_Captain);
    VerifyDiplomacyParity({NAT_Spanish, NAT_English}, {NAT_French}, NAT_Pirate, R_Captain);
    VerifyDiplomacyParity({NAT_Spanish, NAT_English, NAT_French}, {NAT_Dutch}, NAT_Pirate, R_None);
    VerifyDiplomacyParity({NAT_Spanish, NAT_English, NAT_French, NAT_Dutch}, {}, NAT_Pirate, R_Captain);
    VerifyDiplomacyParity({}, {NAT_Spanish, NAT_English, NAT_French, NAT_Dutch}, NAT_Pirate, R_None);
}

void SetOversizedLegacyDiplomacyNationality()
{
    TextVariable* variable = nullptr;
    for (unsigned int i = 0; i < g_textFormatter.m_variables.GetSize(); ++i) {
        TextVariable* candidate = g_textFormatter.m_variables.GetAt(i);
        if (candidate != nullptr && _stricmp(candidate->name.m_chars, "NATIONALITY") == 0) {
            variable = candidate;
            break;
        }
    }
    Require(variable != nullptr && variable->values != nullptr &&
                variable->values->GetSize() > static_cast<unsigned int>(NAT_Spanish),
            "the real NATIONALITY text.ini token/list must be loaded");
    const std::string cp1251Value(sizeof(g_strBuffer) / 2 + 64, static_cast<char>(0xDF));
    variable->values->SetAt(NAT_Spanish, String(cp1251Value.c_str()));
    variable->valuesAreUtf8 = false;
}

void TestC02CapacityFallback()
{
    SetDiplomacyScenario({}, {NAT_Spanish}, NAT_Pirate, R_Captain);
    SetOversizedLegacyDiplomacyNationality();

    Require(GovernorTestRunDiplomacySummary(0, 0, true, 0, 0),
            "the oversized C02 legacy fixture must preserve empty-war outputs");
    const std::string expectedLegacy(g_strBuffer);

    g_strBuffer[0] = '\0';
    Require(GovernorTestRunDiplomacySummary(0, 0, false, 0, 0),
            "C02 capacity fallback must preserve empty-war outputs");
    Require(s_fallbackDiagnostics == 1,
            "an oversized UTF-8 NATIONALITY token must trigger one whole-chain fallback");
    Require(std::string(g_strBuffer) == expectedLegacy,
            "C02 staging capacity failure must publish the complete legacy CP1251 chain");
    Utf8Text utf8;
    Require(!Utf8Text::TryCreate(g_strBuffer, utf8),
            "C02 capacity fallback must not publish a partial or mixed UTF-8 message");
}

void TestC02EnglishRunOn()
{
    // A nation cannot be both at war and under a peace treaty with the same player.
    // Exercise the two run-on lists in separate, internally consistent diplomacy states.
    const std::vector<int> wars = {NAT_Spanish, NAT_English, NAT_French, NAT_Dutch};
    SetDiplomacyScenario(wars, {}, NAT_Pirate, R_Captain, LANGUAGE_ENGLISH_US);
    const int expectedWarMask = (1 << NAT_Spanish) | (1 << NAT_English) |
                                (1 << NAT_French) | (1 << NAT_Dutch);
    Require(GovernorTestRunDiplomacySummary(0, 0, false, expectedWarMask, 4),
            "the English legacy route must preserve the four-nation war mask and count");
    const std::string warOutput(g_strBuffer);
    Require(warOutput.find("the evil Spanish,") != std::string::npos &&
                warOutput.find("the perfidious English,") != std::string::npos &&
                warOutput.find("the slimy French and the greedy Dutch.") != std::string::npos,
            "the English run-on war list must retain comma and final-and separators");

    const std::vector<int> treaties = {NAT_Spanish, NAT_English, NAT_French};
    SetDiplomacyScenario({}, treaties, NAT_Pirate, R_Captain, LANGUAGE_ENGLISH_US);
    Require(GovernorTestRunDiplomacySummary(0, 0, false, 0, 0),
            "the English treaty-only route must preserve an empty war mask and enemy count");
    const std::string treatyOutput(g_strBuffer);
    Require(treatyOutput.find("We have a peace treaty with the Spanish,") != std::string::npos &&
                treatyOutput.find("the English and the French.") != std::string::npos,
            "the English run-on treaty list must retain its heading, comma and final conjunction");
    Require(s_fallbackDiagnostics == 0,
            "the English C02 legacy route must not enter UTF-8 fallback");
}

void TestC02AtomicFallback()
{
    VerifyDiplomacyParity({}, {NAT_Spanish}, NAT_Pirate, R_None, 4);
    VerifyDiplomacyParity({}, {NAT_Spanish, NAT_English}, NAT_Pirate, R_Captain, 5);
    VerifyDiplomacyParity({NAT_Spanish, NAT_English, NAT_French}, {NAT_Dutch},
                          NAT_Pirate, R_Captain, 1);
    VerifyDiplomacyParity({NAT_Spanish, NAT_English, NAT_French}, {NAT_Dutch},
                          NAT_Pirate, R_Captain, 2);
    VerifyDiplomacyParity({NAT_Spanish, NAT_English, NAT_French}, {NAT_Dutch},
                          NAT_Pirate, R_Captain, 3);
    VerifyDiplomacyParity({NAT_Spanish, NAT_English}, {NAT_French, NAT_Dutch},
                          NAT_Pirate, R_Captain, 6);
    VerifyDiplomacyParity({}, {NAT_Spanish, NAT_English, NAT_French, NAT_Dutch},
                          NAT_Pirate, R_None, 8);
}

void TestFencingMasterConditionAndPracticeChoice()
{
    InitializeFencingMaster();
    Require(!GovernorTestRunFencingMasterOffer(0, GF_InTownScene, DIF_Journeyman, 1, 0),
            "C07 must not run without GF_LostDuel");
    Require(s_animationCalls == 0 && s_fencingBoxCalls == 0 && s_releaseSpeechCalls == 0 &&
            g_gameFlags == GF_InTownScene,
            "the absent-lost-duel path must not run scene, sound or game-state actions");

    InitializeFencingMaster();
    Require(!GovernorTestRunFencingMasterOffer(0, GF_LostDuel, DIF_Adventurer, 1, 0),
            "C07 must not run at or above DIF_Adventurer");
    Require(s_animationCalls == 0 && s_fencingBoxCalls == 0 && s_releaseSpeechCalls == 0 &&
            g_gameFlags == GF_LostDuel,
            "the high-difficulty path must leave the lost-duel state untouched");

    InitializeFencingMaster();
    char savedInstructorBuffer[sizeof(g_strBuffer)];
    std::memcpy(savedInstructorBuffer, g_strBuffer, sizeof(savedInstructorBuffer));
    g_textFormatter.SetText("Instructor");
    const std::string expectedInstructorLabel(g_strBuffer);
    std::memcpy(g_strBuffer, savedInstructorBuffer, sizeof(savedInstructorBuffer));

    Require(GovernorTestRunFencingMasterOffer(0, GF_LostDuel | GF_InTownScene,
                                               DIF_Apprentice, 1, 0),
            "the practice choice must run inside the original C07 condition");
    VerifyFencingMasterPromptEffects();
    Require(s_fencingDuelCalls == 1 && s_fencingDuelStage == DST_GardenPool &&
            s_fencingDuelNation == NAT_Spanish,
            "the practice choice must call the original fencing-master duel exactly once");
    Require((s_fencingFlagsAtDuel & GF_LostDuel) != 0 &&
            (s_fencingFlagsAtDuel & GF_Practice) != 0,
            "GF_LostDuel and GF_Practice must retain their original state when Duel starts");
    Require(s_fencingTextAtDuel == expectedInstructorLabel,
            "the separate legacy Instructor label must retain its original formatter output");
    Require(s_fencingStopMansionCalls == 1 && s_fencingStopMansionArgument,
            "the mansion sound cleanup must run exactly once with stopMusic=true");
    Require(s_fencingPopCameraCalls == 1 && s_fencingRestoreCameraCalls == 1,
            "the camera must be popped and restored exactly once around the duel");
    Require(s_fencingStartGovernorSoundsCalls == 1 && s_fencingMusicCalls == 1,
            "the governor scene sounds and music must each restart exactly once");
    Require((g_gameFlags & GF_Practice) == 0 && (g_gameFlags & GF_LostDuel) == 0 &&
            (g_gameFlags & GF_InTownScene) != 0,
            "the practice and lost-duel flags must be cleared without disturbing unrelated flags");
    Require(s_fallbackDiagnostics == 0,
            "the valid Russian C07 chain must not fall back while handling the practice choice");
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
    if (s_captureJewelryEvents) {
        s_jewelryEvents.push_back(AnimationEvent(animation));
        s_jewelryAnimationStates.push_back({
            animation,
            static_cast<int>(g_player.specialItems[IT_Jewelry]),
            g_cities[0].romanceProgress,
            g_cities[0].playerFavor,
            g_cities[0].totalDanceScore
        });
    }
}

// ShowMessageBox receives this callback but does not invoke it in the promotion test harness.
unsigned int DrawTownScene()
{
    return 0;
}

void ReleaseSound2D(Sound2D** handle)
{
    ++s_releaseSpeechCalls;
    if (s_captureJewelryEvents) s_jewelryEvents.push_back("release");
    if (handle != nullptr) {
        *handle = nullptr;
    }
}

int GovernorPackage3ECaptureFencingMasterBox(int x, int y, unsigned int timeoutMs,
                                             const char* text, int choice)
{
    ++s_fencingBoxCalls;
    s_fencingBoxX = x;
    s_fencingBoxY = y;
    s_fencingBoxTimeout = timeoutMs;
    s_messageBoxText = text != nullptr ? text : "";
    return choice;
}

void GovernorPackage3ERecordFencingStopMansionSounds(bool stopMusic)
{
    ++s_fencingStopMansionCalls;
    s_fencingStopMansionArgument = stopMusic;
}

void GovernorPackage3ERecordFencingPopCamera()
{
    ++s_fencingPopCameraCalls;
}

void GovernorPackage3ERecordFencingRestoreTownCamera()
{
    ++s_fencingRestoreCameraCalls;
}

void GovernorPackage3ERecordFencingStartGovernorSounds()
{
    ++s_fencingStartGovernorSoundsCalls;
}

void GovernorPackage3ERecordFencingMusic()
{
    ++s_fencingMusicCalls;
}

DuelOutcome* Duel(int stage, DuelOutcome* pOutcome, int playerCrew, int playerLevel, int opponentCrew,
                  int opponentLevel, int nation, eVillain villain, int pirateCaptain, SceneModel* tavernInterface,
                  DuelOptions* options)
{
    (void)playerCrew;
    (void)playerLevel;
    (void)opponentCrew;
    (void)opponentLevel;
    (void)villain;
    (void)pirateCaptain;
    (void)tavernInterface;
    (void)options;
    ++s_fencingDuelCalls;
    s_fencingFlagsAtDuel = g_gameFlags;
    s_fencingTextAtDuel = g_strBuffer;
    s_fencingDuelStage = stage;
    s_fencingDuelNation = nation;
    pOutcome->wonLost = DO_Won;
    return pOutcome;
}

int GovernorPackage3ECaptureMessageBox(const char* text)
{
    ++s_messageBoxCalls;
    s_messageBoxText = text != nullptr ? text : "";
    return 1;
}

int GovernorPackage3ECaptureJewelryBox(int x, int y, unsigned int timeoutMs,
                                       const char* text, int choice)
{
    const std::string value = text != nullptr ? text : "";
    s_jewelryBoxes.push_back({x, y, timeoutMs, value, choice});
    s_messageBoxText = value;
    if (s_captureJewelryEvents) s_jewelryEvents.push_back("box");
    return choice;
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
        } else if (scenario == "c07_russian_output") {
            TestRussianFencingMasterOutput();
        } else if (scenario == "c07_non_russian_legacy") {
            TestNonRussianFencingMasterOutput();
        } else if (scenario == "c07_pirate_day_legacy") {
            TestPirateDayKeepsLegacyFencingMasterPath();
        } else if (scenario == "c07_first_fragment_fallback") {
            TestFencingMasterAtomicFallback(1);
        } else if (scenario == "c07_second_fragment_fallback") {
            TestFencingMasterAtomicFallback(2);
        } else if (scenario == "c07_condition_and_choice") {
            TestFencingMasterConditionAndPracticeChoice();
        } else if (scenario == "c08_inventory_0") {
            TestC08RussianInventory(0);
        } else if (scenario == "c08_inventory_1") {
            TestC08RussianInventory(1);
        } else if (scenario == "c08_inventory_2") {
            TestC08RussianInventory(2);
        } else if (scenario == "c08_keep_choice") {
            TestC08KeepChoice();
        } else if (scenario == "c08_non_russian_legacy") {
            TestC08NonRussianLegacy();
        } else if (scenario == "c08_pirate_day_legacy") {
            TestC08PirateDayLegacy();
        } else if (scenario == "c08_first_fragment_fallback") {
            TestC08AtomicFallback(1);
        } else if (scenario == "c08_late_fragment_fallback") {
            TestC08AtomicFallback(6);
        } else if (scenario == "c08_copy_capacity_fallback") {
            TestC08CopyCapacityFallback();
        } else if (scenario == "c02_diplomacy_parity") {
            TestC02DiplomacyParity();
        } else if (scenario == "c02_atomic_fallback") {
            TestC02AtomicFallback();
        } else if (scenario == "c02_english_run_on") {
            TestC02EnglishRunOn();
        } else if (scenario == "c02_capacity_fallback") {
            TestC02CapacityFallback();
        } else {
            throw std::runtime_error("unknown Governor formatter scenario: " + scenario);
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
