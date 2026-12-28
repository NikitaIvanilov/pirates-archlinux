#include <cstring>
#include <cstdlib>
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
#include "game/CityEconomy.h"
#include "game/ShipSpawn.h"
#include "sailing/MoveShip.h"
#include "sailing/ShipNavigation.h"
#include "town/Tavern.h"
#include "utf8_name_lifecycle_support.h"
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
bool GovernorTestRunFianceChallenge(int cityIndex, int failOperation);
bool GovernorTestRunSuitorDuel(int cityIndex, int choice, int duelResult,
                                int invitationFailure, int lossFailure);
bool GovernorTestRunBlockadeTraderOffer(int cityIndex, int enemyCity, int difficulty, int failure);

float g_pendingScreenFlash = 0.0f;
Sound2D* g_sceneSpeech = nullptr;
Sound2D* g_daughterSpeech = nullptr;
Sound2D* g_governorSpeech = nullptr;
int g_sceneEndsBoxWait = 0;

// The Governor target now links the real ShipSpawn.cpp producers. These are the
// small world tables it normally receives from the complete game data owner.
int g_dirToXOffset[8] = {0, 1, 1, 1, 0, -1, -1, -1};
int g_dirToYOffset[8] = {1, 1, 0, -1, -1, -1, 0, 1};
int g_avgMajorCityPopulationLevel = 100;
int g_traderShipTypes[32] = {};
int g_tavernHighlightMask = 0;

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
int s_lastBoxX = 0;
int s_lastBoxY = 0;
unsigned int s_lastBoxTimeout = 0;
int s_moveShipCalls = 0;
int s_moveShipWithPassingTime = 0;
int s_moveShipWithoutPassingTime = 0;
int s_lastMovedShip = -1;
int s_messagePictureCalls = 0;
int s_lastMessagePicture = -1;
int s_lastMessagePictureNation = -1;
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
int s_suitorPushScreenCalls = 0;
int s_suitorPopScreenCalls = 0;
int s_suitorStreamingResetCalls = 0;
int s_suitorDuelResult = 0;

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
std::vector<int> s_jewelryOperations;

struct FianceBoxCall { int x; int y; unsigned int timeout; std::string text; };
bool s_captureFianceEvents = false;
std::vector<std::string> s_fianceEvents;
std::vector<FianceBoxCall> s_fianceBoxes;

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
    s_lastBoxX = 0;
    s_lastBoxY = 0;
    s_lastBoxTimeout = 0;
    s_moveShipCalls = 0;
    s_moveShipWithPassingTime = 0;
    s_moveShipWithoutPassingTime = 0;
    s_lastMovedShip = -1;
    s_messagePictureCalls = 0;
    s_lastMessagePicture = -1;
    s_lastMessagePictureNation = -1;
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
    s_suitorPushScreenCalls = 0;
    s_suitorPopScreenCalls = 0;
    s_suitorStreamingResetCalls = 0;
    s_suitorDuelResult = DO_Won;
    s_captureJewelryEvents = false;
    s_jewelryEvents.clear();
    s_jewelryBoxes.clear();
    s_jewelryAnimationStates.clear();
    s_jewelryOperations.clear();
    s_captureFianceEvents = false;
    s_fianceEvents.clear();
    s_fianceBoxes.clear();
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
    Require(GovernorTestRunJewelryRequest(0, inventory, 0, 0),
            "the real production C08 handler must complete");
    Require(s_jewelryBoxes[0].text == expectedWrapped,
            "the complete staged Russian C08 output must match the typed-fragment reference after WordWrap(56, 0)");
    const std::vector<int> expectedOperations = inventory == 0 ? std::vector<int>{55}
        : inventory == 1 ? std::vector<int>{56} : std::vector<int>{57};
    Require(s_jewelryOperations == expectedOperations,
            inventory == 0 ? "production must select O55 only"
                : inventory == 1 ? "production must execute O56/APROP1 and not O57/APROP2"
                                 : "production must execute O57/APROP2 and not O56/APROP1");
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

std::string FlattenRunOnLineBreaks(const std::string& text)
{
    std::string flattened;
    flattened.reserve(text.size());
    bool pendingSpace = false;
    for (unsigned char byte : text) {
        if (byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n' ||
            byte == '\f' || byte == '\v') {
            pendingSpace = !flattened.empty();
            continue;
        }
        if (pendingSpace) flattened.push_back(' ');
        flattened.push_back(static_cast<char>(byte));
        pendingSpace = false;
    }
    return flattened;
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
    const std::string flattenedWarOutput = FlattenRunOnLineBreaks(warOutput);
    Require(flattenedWarOutput.find("the evil Spanish,") != std::string::npos &&
                flattenedWarOutput.find("the perfidious English,") != std::string::npos &&
                flattenedWarOutput.find("the slimy French and the greedy Dutch.") != std::string::npos,
            "the English run-on war list must retain comma and final-and separators");

    const std::vector<int> treaties = {NAT_Spanish, NAT_English, NAT_French};
    SetDiplomacyScenario({}, treaties, NAT_Pirate, R_Captain, LANGUAGE_ENGLISH_US);
    Require(GovernorTestRunDiplomacySummary(0, 0, false, 0, 0),
            "the English treaty-only route must preserve an empty war mask and enemy count");
    const std::string treatyOutput(g_strBuffer);
    const std::string flattenedTreatyOutput = FlattenRunOnLineBreaks(treatyOutput);
    const std::size_t treatyHeading =
        flattenedTreatyOutput.find("We have a peace treaty with ");
    const std::size_t treatyComma = treatyHeading == std::string::npos
        ? std::string::npos
        : flattenedTreatyOutput.find(", ", treatyHeading +
            std::strlen("We have a peace treaty with "));
    const std::size_t treatyConjunction = treatyComma == std::string::npos
        ? std::string::npos
        : flattenedTreatyOutput.find(" and ", treatyComma + 2);
    const std::string treatyDiagnostic =
        "English treaty run-on separators mismatch: [" + flattenedTreatyOutput + "]";
    Require(treatyHeading != std::string::npos && treatyComma != std::string::npos &&
                treatyConjunction != std::string::npos && !flattenedTreatyOutput.empty() &&
                flattenedTreatyOutput.back() == '.',
            treatyDiagnostic.c_str());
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
const char kFianceOpening[] =
    "'@RANK @PCNAME, I was so hoping you would return. ";
const char kFianceAttention[] =
    "However, your generous gift has come to the attention of my fiance, a very jealous senior "
    "lieutenant. ";
const char kFianceDuel[] =
    "In fact, he has challenged you to a duel upon your next visit!\n";
const char kFianceO63[] =
    "As much as I detest the thought of bloodshed, I do hope that you will prove yourself to be "
    "a fearless swordsman upon your return.\n";

void InitializeFianceChallenge(int language = LANGUAGE_RUSSIAN, bool pirateDay = false)
{
    Package3AResetGameState();
    Initialize(NAT_Spanish, R_Captain);
    Package3ASetPlayerNames();
    g_textFormatter.m_language = language;
    g_bTalkLikeAPirateDay = pirateDay;
    g_cityStats[0].nation = NAT_Spanish;
    g_cityStats[0].flags = (eCityFlags)(CF_DaughterCameThisVisit | CF_MetDaughter);
    g_cities[0].romanceProgress = RP_GaveJewelry;
    g_hudWidth = 640;
    g_hudHeight = 480;
    g_pendingScreenFlash = 0.0f;
    s_captureFianceEvents = true;
}

std::string ExpectedFianceUtf8Fragment(const char* source,
                                       const std::vector<Utf8FormatArgument>& arguments)
{
    Utf8Text formatted;
    Require(g_textFormatter.FormatUtf8(source, arguments, &formatted),
            std::string("reference FormatUtf8 failed for C09 fragment: ") + source);
    const std::string_view bytes = formatted.Bytes();
    return std::string(bytes.data(), bytes.size());
}

std::string RussianFianceFirstWrappedExpected()
{
    const auto playerName = Utf8FormatName::TryCreate(g_playerName);
    Require(playerName.has_value(), "C09 PCNAME must have valid UTF-8 NameRecord metadata");
    std::string raw;
    raw += ExpectedFianceUtf8Fragment(
        kFianceOpening, {Utf8FormatArgument::ListIndex(R_Captain), *playerName});
    raw += ExpectedFianceUtf8Fragment(kFianceAttention, {});
    raw += ExpectedFianceUtf8Fragment(kFianceDuel, {});
    return WrappedExpectedAtWidth(raw, 56);
}

std::string LegacyFianceFirstWrappedExpected()
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(kFianceOpening, R_Captain, g_playerName);
    g_textFormatter.AppendText(kFianceAttention);
    g_textFormatter.AppendText(kFianceDuel);
    WordWrap(56, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
}

std::string LegacyFianceO63WrappedExpected()
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(kFianceO63);
    WordWrap(48, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
}

void VerifyFianceChallengeEffects(const std::string& firstExpected,
                                  const std::string& secondExpected)
{
    Require(s_fianceBoxes.size() == 2,
            "C09 must show exactly the fiancé challenge and separate O63 message boxes");
    Require(s_fianceBoxes[0].text == firstExpected,
            "C09 O60–O62 first-box output mismatch. Expected: [" + firstExpected +
                "] Actual: [" + s_fianceBoxes[0].text + "]");
    Require(s_fianceBoxes[1].text == secondExpected,
            "the independent legacy O63 second-box output must remain unchanged");
    Require(std::string(g_strBuffer) == secondExpected,
            "O63 must remain the final legacy message after the second box");
    Require(s_fianceBoxes[0].x == g_hudWidth / 8 && s_fianceBoxes[0].y == 8 &&
                s_fianceBoxes[0].timeout == MESSAGE_BOX_NO_TIMEOUT,
            "C09 first message box coordinates and timeout must remain unchanged");
    Require(s_fianceBoxes[1].x == g_hudWidth / 6 && s_fianceBoxes[1].y == 16 &&
                s_fianceBoxes[1].timeout == MESSAGE_BOX_NO_TIMEOUT,
            "the separate O63 box coordinates and timeout must remain unchanged");
    const std::vector<std::string> expectedEvents = {
        std::string("animation:") + std::to_string(DAUGHTER_ANIM_FIANCE),
        "box", "release", "release", "release",
        "box", "release", "release", "release"
    };
    Require(s_fianceEvents == expectedEvents,
            "C09 must preserve fiancé animation, first box, sound cleanup, O63 box and second cleanup order");
    Require(s_animationCalls == 1 && s_lastAnimation == DAUGHTER_ANIM_FIANCE,
            "C09 must play its fiancé animation exactly once");
    Require(s_releaseSpeechCalls == 6,
            "each of the two StopTownDialogSounds calls must release all three speech handles");
    Require(g_pendingScreenFlash != 0.0f,
            "the original C09 screen flash must remain present");
    Require(g_cities[0].romanceProgress == static_cast<int>(RP_GaveJewelry) + 1,
            "C09 must advance romance progress exactly once after both boxes");
    Require((g_cityStats[0].flags & CF_DaughterCameThisVisit) == 0 &&
                (g_cityStats[0].flags & CF_MetDaughter) != 0,
            "C09 must clear only CF_DaughterCameThisVisit and preserve unrelated city flags");
}

void TestRussianFianceChallenge()
{
    InitializeFianceChallenge();
    const std::string firstExpected = RussianFianceFirstWrappedExpected();
    const std::string secondExpected = LegacyFianceO63WrappedExpected();
    Require(GovernorTestRunFianceChallenge(0, 0), "production C09 handler must run");
    VerifyFianceChallengeEffects(firstExpected, secondExpected);
    Require(s_fallbackDiagnostics == 0, "valid Russian C09 must not fall back");
}

void TestLegacyFianceChallenge(int language, bool pirateDay)
{
    InitializeFianceChallenge(language, pirateDay);
    const std::string firstExpected = LegacyFianceFirstWrappedExpected();
    const std::string secondExpected = LegacyFianceO63WrappedExpected();
    Require(GovernorTestRunFianceChallenge(0, 0), "C09 must run through intentional legacy path");
    VerifyFianceChallengeEffects(firstExpected, secondExpected);
    Require(s_fallbackDiagnostics == 0,
            "intentional non-Russian / Pirate-Day legacy path must not report UTF-8 fallback");
}

const char kSuitorOpening[] =
    "'@RANK @PCNAME, I knew that your courage would not desert you. ";
const char kSuitorFountain[] = "My jealous fiance awaits you by the fountain. ";
const char kSuitorInjury[] = "I pray no harm will come to you.'\n";
const char kSuitorFight[] = " Have no fear madam, I will deal with him quickly.\n";
const char kSuitorSword[] = " Oh darn, I forgot my sword.\n";
const char kSuitorLossOpening[] =
    "'My my, @RANK @PCNAME, I trust you are not seriously injured. ";
const char kSuitorLossFarewell[] =
    "Perhaps you would do well to meet my younger sister. Good bye.'\n";

void InitializeSuitor(int language = LANGUAGE_RUSSIAN, bool pirateDay = false)
{
    Package3AResetGameState();
    Initialize(NAT_Spanish, R_Captain);
    Package3ASetPlayerNames();
    g_textFormatter.m_language = language;
    g_bTalkLikeAPirateDay = pirateDay;
    g_cityStats[0].nation = NAT_Spanish;
    g_cityStats[0].flags = (eCityFlags)(CF_DaughterCameThisVisit | CF_MetDaughter);
    g_cities[0].romanceProgress = RP_WonDuel;
    g_cities[0].totalDanceScore = 777;
    g_cities[0].playerFavor = 5;
    g_hudWidth = 640;
    g_hudHeight = 480;
    g_pendingScreenFlash = 0.0f;
    g_sceneEndsBoxWait = 0;
    s_captureFianceEvents = true;
    s_fianceEvents.clear();
    s_fianceBoxes.clear();
}

std::string RussianSuitorInvitationWrappedExpected()
{
    const auto playerName = Utf8FormatName::TryCreate(g_playerName);
    Require(playerName.has_value(), "C10 PCNAME must have valid UTF-8 NameRecord metadata");
    std::string raw;
    raw += ExpectedFianceUtf8Fragment(
        kSuitorOpening, {Utf8FormatArgument::ListIndex(R_Captain), *playerName});
    raw += ExpectedFianceUtf8Fragment(kSuitorFountain, {});
    raw += ExpectedFianceUtf8Fragment(kSuitorInjury, {});
    raw += ExpectedFianceUtf8Fragment(kSuitorFight, {});
    raw += ExpectedFianceUtf8Fragment(kSuitorSword, {});
    return WrappedExpectedAtWidth(raw, 56);
}

std::string LegacySuitorInvitationWrappedExpected()
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(kSuitorOpening, R_Captain, g_playerName);
    g_textFormatter.AppendText(kSuitorFountain);
    g_textFormatter.AppendText(kSuitorInjury);
    g_textFormatter.AppendText(kSuitorFight);
    g_textFormatter.AppendText(kSuitorSword);
    WordWrap(56, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
}

std::string RussianSuitorLossWrappedExpected()
{
    const auto playerName = Utf8FormatName::TryCreate(g_playerName);
    Require(playerName.has_value(), "C11 PCNAME must have valid UTF-8 NameRecord metadata");
    std::string raw;
    raw += ExpectedFianceUtf8Fragment(
        kSuitorLossOpening, {Utf8FormatArgument::ListIndex(R_Captain), *playerName});
    raw += ExpectedFianceUtf8Fragment(kSuitorLossFarewell, {});
    return WrappedExpectedAtWidth(raw, 48);
}

std::string LegacySuitorLossWrappedExpected()
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(kSuitorLossOpening, R_Captain, g_playerName);
    g_textFormatter.AppendText(kSuitorLossFarewell);
    WordWrap(48, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
}

void VerifySuitorBox(const std::string& expected, bool refusal = false)
{
    Require(s_fianceBoxes.size() == (refusal ? 2u : 1u),
            "the suitor invitation must show its choice box and only the original refusal wait box when declined");
    Require(s_fianceBoxes[0].text == expected,
            "suitor dialogue output differs at the real Governor box boundary");
    Require(s_fianceBoxes[0].x == g_hudWidth / 8 && s_fianceBoxes[0].y == 8 &&
                s_fianceBoxes[0].timeout == MESSAGE_BOX_NO_TIMEOUT,
            "suitor dialogue box coordinates and timeout must remain unchanged");
    Require(std::string(g_strBuffer) == (refusal ? "" : expected),
            "the final suitor buffer must reflect the original choice / refusal clear");
    std::vector<std::string> events = {
        std::string("animation:") + std::to_string(DAUGHTER_ANIM_DUEL),
        "box", "release", "release", "release"
    };
    if (refusal) {
        Require(s_fianceBoxes[1].text.empty() &&
                    s_fianceBoxes[1].x == g_hudWidth / 4 && s_fianceBoxes[1].y == 16 &&
                    s_fianceBoxes[1].timeout == 9999,
                "the refusal wait box must retain its empty text, geometry and timeout");
        events.push_back(std::string("animation:") + std::to_string(DAUGHTER_ANIM_DUEL_REFUSED));
        events.push_back("box");
        events.push_back("release");
        events.push_back("release");
        events.push_back("release");
        Require(g_sceneEndsBoxWait == 0,
                "the refusal wait must clear g_sceneEndsBoxWait after the box");
    }
    Require(s_fianceEvents == events,
            "suitor choice must preserve duel animation, choice box, refusal animation/wait and sound cleanup order");
    Require(s_releaseSpeechCalls == (refusal ? 6 : 3) &&
                s_animationCalls == (refusal ? 2 : 1),
            "suitor choice must execute only the original animations and sound cleanups");
}

std::vector<std::string> SuitorAcceptedWinEvents()
{
    return {
        std::string("animation:") + std::to_string(DAUGHTER_ANIM_DUEL),
        "box", "release", "release", "release",
        std::string("animation:") + std::to_string(DAUGHTER_ANIM_DUEL_ACCEPTED),
        "box", "release", "release", "release",
        "pop-screen", "landscape-stream", "stop-mansion", "pop-camera", "duel",
        "restore-camera", "push-screen", "start-sounds", "music"
    };
}

std::vector<std::string> SuitorLossEvents()
{
    std::vector<std::string> events = SuitorAcceptedWinEvents();
    events.push_back(std::string("animation:") + std::to_string(DAUGHTER_ANIM_DUEL));
    events.push_back("box");
    events.push_back("release");
    events.push_back("release");
    events.push_back("release");
    return events;
}

void VerifySuitorInvitationBox(const std::string& expected)
{
    Require(!s_fianceBoxes.empty() && s_fianceBoxes[0].text == expected,
            "C10 invitation must be complete and wrapped before the first daughter box");
    Require(s_fianceBoxes[0].x == g_hudWidth / 8 && s_fianceBoxes[0].y == 8 &&
                s_fianceBoxes[0].timeout == MESSAGE_BOX_NO_TIMEOUT,
            "C10 invitation box coordinates and timeout must remain unchanged");
    Require(g_pendingScreenFlash != 0.0f,
            "C10 must preserve the original screen-flash anchor");
}

void VerifySuitorAcceptedWin(const std::string& expected)
{
    VerifySuitorInvitationBox(expected);
    Require(s_fianceBoxes.size() == 2 && s_fianceBoxes[1].text.empty() &&
                s_fianceBoxes[1].x == g_hudWidth / 4 && s_fianceBoxes[1].y == 16 &&
                s_fianceBoxes[1].timeout == 9999,
            "the accepted-duel wait box must preserve its empty text, geometry and timeout");
    Require(s_fianceEvents == SuitorAcceptedWinEvents(),
            "C10 accepted path must preserve animation, wait, screen, streaming, audio, camera and duel order");
    Require(s_fencingDuelCalls == 1 && s_suitorPopScreenCalls == 1 &&
                s_suitorStreamingResetCalls == 1 && s_fencingStopMansionCalls == 1 &&
                s_fencingPopCameraCalls == 1 && s_fencingRestoreCameraCalls == 1 &&
                s_suitorPushScreenCalls == 1 && s_fencingStartGovernorSoundsCalls == 1 &&
                s_fencingMusicCalls == 1 && s_fencingStopMansionArgument,
            "each C10 accepted-duel scene/gameplay operation must execute exactly once with stopMusic=true");
    Require(s_fencingDuelStage == DST_GardenFountain,
            "the suitor duel must retain DST_GardenFountain; captured stage was " +
                std::to_string(s_fencingDuelStage));
    Require(s_fencingDuelNation == NAT_Spanish,
            "the suitor duel must retain the governor's nation; captured nation was " +
                std::to_string(s_fencingDuelNation));
    Require(g_logEventCount == 1 && g_eventLog[0].type == LE_PlayerDueledSuitor,
            "the accepted suitor duel must publish exactly one duel-result event");
    Require(g_cities[0].romanceProgress == static_cast<int>(RP_WonDuel) + 1 &&
                g_cities[0].playerFavor == 6,
            "a won suitor duel must advance romance and daughter favor exactly once");
    Require(g_sceneEndsBoxWait == 0 && s_releaseSpeechCalls == 6 && s_animationCalls == 2,
            "C10 accepted path must restore wait state and release both dialog sound groups");
}

void TestC10RussianChoice(int choice)
{
    InitializeSuitor();
    const std::string expected = RussianSuitorInvitationWrappedExpected();
    const bool shouldLeave = GovernorTestRunSuitorDuel(0, choice, DO_Won, 0, 0);
    if (choice == 0) {
        Require(!shouldLeave, "SUITOR_CHOICE_FIGHT must continue into the accepted duel");
        VerifySuitorAcceptedWin(expected);
    } else {
        Require(shouldLeave, "every non-fight choice must take the original refusal/farewell branch");
        VerifySuitorInvitationBox(expected);
        Require(s_fianceBoxes.size() == 2 && s_fianceBoxes[1].text.empty() &&
                    s_fianceBoxes[1].x == g_hudWidth / 4 && s_fianceBoxes[1].y == 16 &&
                    s_fianceBoxes[1].timeout == 9999,
                "the refusal wait box must retain its original geometry and timeout");
        const std::vector<std::string> expectedEvents = {
            std::string("animation:") + std::to_string(DAUGHTER_ANIM_DUEL),
            "box", "release", "release", "release",
            std::string("animation:") + std::to_string(DAUGHTER_ANIM_DUEL_REFUSED),
            "box", "release", "release", "release"
        };
        Require(s_fianceEvents == expectedEvents && s_fencingDuelCalls == 0 &&
                    s_suitorPopScreenCalls == 0 && g_logEventCount == 0,
                "C10 refusal must not enter the duel or replay accepted-path side effects");
        Require(g_sceneEndsBoxWait == 0 && s_releaseSpeechCalls == 6 && s_animationCalls == 2,
                "C10 refusal must restore wait state and clean up each dialog sound group once");
    }
    Require(s_fallbackDiagnostics == 0, "valid Russian C10 must not use legacy fallback");
}

void TestC10Legacy(int language, bool pirateDay)
{
    InitializeSuitor(language, pirateDay);
    const std::string expected = LegacySuitorInvitationWrappedExpected();
    Require(!GovernorTestRunSuitorDuel(0, 0, DO_Won, 0, 0),
            "the legacy C10 path must preserve the fight choice and accepted duel");
    VerifySuitorAcceptedWin(expected);
    Require(s_fallbackDiagnostics == 0,
            "intentional non-Russian / Pirate-Day C10 path must not report UTF-8 fallback");
}

void TestC10AtomicFallback(int failOperation)
{
    InitializeSuitor();
    const std::string expected = LegacySuitorInvitationWrappedExpected();
    Require(!GovernorTestRunSuitorDuel(0, 0, DO_Won, failOperation, 0),
            "C10 fallback must preserve the original accepted-duel transition");
    VerifySuitorAcceptedWin(expected);
    Require(s_fallbackDiagnostics == 1,
            "one failed C10 fragment must replay all five original operations exactly once");
}

void VerifySuitorLossState(const std::string& invitationExpected, const std::string& lossExpected)
{
    VerifySuitorInvitationBox(invitationExpected);
    Require(s_fianceBoxes.size() == 3 && s_fianceBoxes[1].text.empty() &&
                s_fianceBoxes[1].x == g_hudWidth / 4 && s_fianceBoxes[1].y == 16 &&
                s_fianceBoxes[1].timeout == 9999,
            "the accepted-duel wait box must remain between C10 and C11");
    Require(s_fianceBoxes[2].text == lossExpected &&
                s_fianceBoxes[2].x == g_hudWidth / 8 && s_fianceBoxes[2].y == 8 &&
                s_fianceBoxes[2].timeout == MESSAGE_BOX_NO_TIMEOUT,
            "C11 loss response must be wrapped and shown in the original daughter box");
    Require(g_logEventCount == 1 && g_eventLog[0].type == LE_PlayerDueledSuitor &&
                g_eventLog[0].arg1 == 0 && g_eventLog[0].arg2 == 0 && g_eventLog[0].arg3 == 0,
            "the production C11 loss handler must publish exactly one original suitor-duel event");
    Require(g_cities[0].romanceProgress == RP_None && g_cities[0].totalDanceScore == 0,
            "C11 loss must reset romance progress and dance score exactly as before");
    Require(s_fencingRestoreCameraCalls == 1 && s_suitorPushScreenCalls == 1 &&
                s_fencingStartGovernorSoundsCalls == 1 && s_fencingMusicCalls == 1 &&
                s_suitorPopScreenCalls == 1 && s_suitorStreamingResetCalls == 1 &&
                s_fencingStopMansionCalls == 1 && s_fencingStopMansionArgument &&
                s_fencingPopCameraCalls == 1 && s_fencingDuelCalls == 1,
            "C11 must preserve exactly-once camera, screen, streaming, sound, music and duel operations");
    Require(s_fianceEvents == SuitorLossEvents(),
            "C11 loss must preserve the complete C10/duel/C11 animation, box and cleanup order");
    Require(g_sceneEndsBoxWait == 0 && s_releaseSpeechCalls == 9 && s_animationCalls == 3,
            "C11 loss must release all three dialog sound groups and restore wait state");
}

void TestC11RussianLoss()
{
    InitializeSuitor();
    const std::string invitation = RussianSuitorInvitationWrappedExpected();
    const std::string loss = RussianSuitorLossWrappedExpected();
    const int losingResult = (DO_Won == 0 ? 1 : 0);
    Require(GovernorTestRunSuitorDuel(0, 0, losingResult, 0, 0),
            "the production C11 loss handler must select the farewell path");
    VerifySuitorLossState(invitation, loss);
    Require(s_fallbackDiagnostics == 0, "valid Russian C11 must not use legacy fallback");
}

void TestC11LegacyLoss(int language, bool pirateDay)
{
    InitializeSuitor(language, pirateDay);
    const std::string invitation = LegacySuitorInvitationWrappedExpected();
    const std::string loss = LegacySuitorLossWrappedExpected();
    const int losingResult = (DO_Won == 0 ? 1 : 0);
    Require(GovernorTestRunSuitorDuel(0, 0, losingResult, 0, 0),
            "the C11 loss handler must retain the original non-winning result path");
    VerifySuitorLossState(invitation, loss);
    Require(s_fallbackDiagnostics == 0,
            "intentional non-Russian / Pirate-Day C11 path must not report UTF-8 fallback");
}

void TestC11AtomicFallback(int failOperation)
{
    InitializeSuitor();
    const std::string invitation = RussianSuitorInvitationWrappedExpected();
    const std::string loss = LegacySuitorLossWrappedExpected();
    const int losingResult = (DO_Won == 0 ? 1 : 0);
    Require(GovernorTestRunSuitorDuel(0, 0, losingResult, 0, failOperation),
            "C11 fallback must retain the lost-duel farewell path");
    VerifySuitorLossState(invitation, loss);
    Require(s_fallbackDiagnostics == 1,
            "one failed C11 fragment must replay the complete two-operation legacy chain");
}

void TestFianceChallengeAtomicFallback(int failOperation)
{
    InitializeFianceChallenge();
    const std::string firstExpected = LegacyFianceFirstWrappedExpected();
    const std::string secondExpected = LegacyFianceO63WrappedExpected();
    Require(GovernorTestRunFianceChallenge(0, failOperation),
            "formatting failure must not suppress either C09/O63 dialogue box");
    VerifyFianceChallengeEffects(firstExpected, secondExpected);
    Require(s_fallbackDiagnostics == 1, "one C09 failure must report one complete legacy fallback");
}



std::string WrappedOfferExpected(const std::string& value)
{
    Require(value.size() < sizeof(g_strBuffer), "G3E-15 expected text exceeds the production buffer");
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    std::memcpy(g_strBuffer, value.data(), value.size());
    g_strBuffer[value.size()] = '\0';
    WordWrap(40, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
}

void ConfigureBlockadeTraderWorld(int enemyNation)
{
    Package3AResetGameState();
    ResetEffects();
    g_textFormatter.m_language = LANGUAGE_RUSSIAN;
    g_textFormatter.m_output = g_strBuffer;
    g_textFormatter.m_outputSize = sizeof(g_strBuffer);
    g_textFormatter.m_tokenPrefix = '@';
    g_bTalkLikeAPirateDay = false;
    g_gameFlags = GF_None;
    g_elapsedGameTicks = 765432;
    g_hudWidth = 1280;
    g_hudHeight = 800;
    g_pendingScreenFlash = 0.0f;
    g_tavernHighlightMask = 0;
    g_avgMajorCityPopulationLevel = 100;
    std::memset(g_traderShipTypes, 0, sizeof(g_traderShipTypes));
    g_traderShipTypes[0] = ST_CoastalBarque;
    std::memset(g_cityLastShipTicks, 0, sizeof(g_cityLastShipTicks));
    g_cityLastShipTicks[0] = -777;

    g_player.allegiance = NAT_Spanish;
    g_cityStats[0].nation = NAT_Spanish;
    g_cityStats[0].type = CT_SpanishCity;
    g_cityStats[0].flags = CF_HasPort;
    g_cityStats[0].xPosLo = 100;
    g_cityStats[0].yPosLo = 100;
    g_cityStats[0].wealthLevel = 100;
    g_cityStats[0].populationLevel = 0;

    g_cityStats[1].nation = static_cast<eNation>(enemyNation);
    g_cityStats[1].type = CT_EnglishCity;
    g_cityStats[1].flags = CF_HasPort;
    g_cityStats[1].xPosLo = 140;
    g_cityStats[1].yPosLo = 100;
    g_cityStats[1].wealthLevel = 50;
    g_cityStats[1].populationLevel = 0;
    g_cities[0].shipLaunchDirection = 0;
    g_cities[1].shipLaunchDirection = 0;
    for (int good = 0; good < GOOD_TYPE_COUNT; ++good) {
        g_cities[0].goodPrices[good] = 50;
        g_cities[1].goodPrices[good] = 50;
    }
    g_cities[0].goodPrices[GT_Luxuries] = 1;
    g_cities[1].goodPrices[GT_Luxuries] = 100;

    const int shipClasses[] = {ST_CoastalBarque, ST_Barque, ST_OceanBarque, ST_Brig};
    for (int shipType : shipClasses) {
        g_shipTypes[shipType].size = 50;
        g_shipTypes[shipType].type = 0;
        g_shipTypes[shipType].maxCrew = 100;
        g_shipTypes[shipType].maxCannons = 24;
        g_shipTypes[shipType].maxCargo = 240;
    }

    const std::string shipName("\xC0\xEB\xFC\xE1\xE0\xF2\xF0\xEE\xF1", 9); // Альбатрос, CP1251
    for (int name = 0; name < 64; ++name) {
        LifecycleTest::SetRecord(g_shipNames[name], shipName, NG_FEMALE, 0);
    }
    const std::string cityName("\xD1\xE0\xED-\xD5\xF3\xE0\xED", 8); // Сан-Хуан, CP1251
    LifecycleTest::SetRecord(g_cityNames[1], cityName, NG_MALE, 0);
}

void InitializeBlockadeTraderFixture(int enemyNation)
{
    Initialize(NAT_Spanish, R_LetterOfMarque);
    ConfigureBlockadeTraderWorld(enemyNation);
}

int CountGovernorShips()
{
    int count = 0;
    for (int ship = 0; ship < SHIP_COUNT; ++ship) {
        if (g_ships[ship].type != ST_None) ++count;
    }
    return count;
}

struct BlockadeTraderSnapshot {
    bool shown = false;
    int nextRandom = 0;
    int shipCount = 0;
    int shipType = ST_None;
    int shipNation = -1;
    int shipDestination = -1;
    int shipStartingCity = -1;
    int shipFlags = 0;
    int shipCareer = -1;
    int shipManeuverability = -1;
    int shipNameIndex = -1;
    int shipCrew = -1;
    int shipCannons = -1;
    int shipGold = -1;
    int shipSpice = -1;
    int shipLuxuries = -1;
    int shipX = 0;
    int shipY = 0;
    int moveCalls = 0;
    int moveWithPassingTime = 0;
    int moveWithoutPassingTime = 0;
    int lastMovedShip = -1;
    int pictureCalls = 0;
    int picture = -1;
    int pictureNation = -1;
    int animations = 0;
    int boxes = 0;
    int boxX = -1;
    int boxY = -1;
    unsigned int boxTimeout = 0;
    int speechReleases = 0;
    int cityLastShipTick = 0;
    unsigned int gameFlags = 0;
    int highlightMask = 0;
    float screenFlash = 0.0f;
    int fallbackDiagnostics = 0;
    std::string message;
};

BlockadeTraderSnapshot CaptureBlockadeTraderSnapshot(bool shown, int nextRandom)
{
    BlockadeTraderSnapshot result;
    result.shown = shown;
    result.nextRandom = nextRandom;
    result.shipCount = CountGovernorShips();
    const Ship& ship = g_ships[FLEET_SIZE];
    result.shipType = ship.type;
    result.shipNation = ship.nation;
    result.shipDestination = ship.destinationCity;
    result.shipStartingCity = ship.startingCity;
    result.shipFlags = static_cast<int>(ship.flags);
    result.shipCareer = ship.career;
    result.shipManeuverability = ship.maneuverability;
    result.shipNameIndex = ship.nameIndex;
    result.shipCrew = ship.crewCount;
    result.shipCannons = ship.cannon;
    result.shipGold = ship.stock.normal.gold;
    result.shipSpice = ship.stock.normal.spice;
    result.shipLuxuries = ship.stock.normal.luxuries;
    result.shipX = ship.xPosHi;
    result.shipY = ship.yPosHi;
    result.moveCalls = s_moveShipCalls;
    result.moveWithPassingTime = s_moveShipWithPassingTime;
    result.moveWithoutPassingTime = s_moveShipWithoutPassingTime;
    result.lastMovedShip = s_lastMovedShip;
    result.pictureCalls = s_messagePictureCalls;
    result.picture = s_lastMessagePicture;
    result.pictureNation = s_lastMessagePictureNation;
    result.animations = s_animationCalls;
    result.boxes = s_messageBoxCalls;
    result.boxX = s_lastBoxX;
    result.boxY = s_lastBoxY;
    result.boxTimeout = s_lastBoxTimeout;
    result.speechReleases = s_releaseSpeechCalls;
    result.cityLastShipTick = g_cityLastShipTicks[0];
    result.gameFlags = g_gameFlags;
    result.highlightMask = g_tavernHighlightMask;
    result.screenFlash = g_pendingScreenFlash;
    result.fallbackDiagnostics = s_fallbackDiagnostics;
    result.message = s_messageBoxText;
    return result;
}

bool SameBlockadeTraderEffects(const BlockadeTraderSnapshot& a, const BlockadeTraderSnapshot& b)
{
    return a.shown == b.shown &&
        a.nextRandom == b.nextRandom &&
        a.shipCount == b.shipCount &&
        a.shipType == b.shipType &&
        a.shipNation == b.shipNation &&
        a.shipDestination == b.shipDestination &&
        a.shipStartingCity == b.shipStartingCity &&
        a.shipFlags == b.shipFlags &&
        a.shipCareer == b.shipCareer &&
        a.shipManeuverability == b.shipManeuverability &&
        a.shipNameIndex == b.shipNameIndex &&
        a.shipCrew == b.shipCrew &&
        a.shipCannons == b.shipCannons &&
        a.shipGold == b.shipGold &&
        a.shipSpice == b.shipSpice &&
        a.shipLuxuries == b.shipLuxuries &&
        a.shipX == b.shipX &&
        a.shipY == b.shipY &&
        a.moveCalls == b.moveCalls &&
        a.moveWithPassingTime == b.moveWithPassingTime &&
        a.moveWithoutPassingTime == b.moveWithoutPassingTime &&
        a.lastMovedShip == b.lastMovedShip &&
        a.pictureCalls == b.pictureCalls &&
        a.picture == b.picture &&
        a.pictureNation == b.pictureNation &&
        a.animations == b.animations &&
        a.boxes == b.boxes &&
        a.boxX == b.boxX &&
        a.boxY == b.boxY &&
        a.boxTimeout == b.boxTimeout &&
        a.speechReleases == b.speechReleases &&
        a.cityLastShipTick == b.cityLastShipTick &&
        a.gameFlags == b.gameFlags &&
        a.highlightMask == b.highlightMask &&
        a.screenFlash == b.screenFlash &&
        a.message == b.message;
}

void VerifyGovernorOfferSuccess(const BlockadeTraderSnapshot& result, bool brig)
{
    Require(result.shown, "G3E-15: successful ship producer must show the Governor message");
    Require(result.shipCount == 2, "G3E-15: exactly one ship must be created");
    Require(result.boxes == 1, "G3E-15: each offer owns exactly one message box");
    Require(result.boxX == g_hudWidth / 4 && result.boxY == g_hudHeight / 16,
            "G3E-15: message-box coordinates must remain the original Governor coordinates");
    Require(result.boxTimeout == MESSAGE_BOX_NO_TIMEOUT,
            "G3E-15: offer must retain its original no-timeout message-box ownership");
    Require(result.pictureCalls == 1, "G3E-15: ship picture must be selected once");
    Require(result.animations == 1, "G3E-15: prize animation must play once");
    Require(result.highlightMask == 0x1000, "G3E-15: tavern offer highlight must retain the original mask");
    Require(result.gameFlags == GF_None, "G3E-15: no temporary game flag may remain set");
    Require(result.screenFlash == -0.5f, "G3E-15: original message screen flash must be retained");
    Require(result.fallbackDiagnostics == 0, "G3E-15: valid Russian UTF-8 formatting must not fall back");
    if (brig) {
        Require(result.shipType == ST_Brig, "O40 must spawn the fixed Brig class");
        Require(result.shipNation == NAT_Spanish, "O40 Brig must retain the origin city's nation");
        Require(result.shipDestination == 1 && result.shipStartingCity == 0,
                "O40 Brig must retain its destination and production starting-city selection");
        Require((result.shipFlags & SF_TippedOff) != 0,
                "O40 Brig must retain SF_TippedOff");
        Require(result.shipCareer == CAR_Raider && result.shipManeuverability == 2,
                "O40 Brig must retain raider career and Governor maneuverability");
        Require(result.shipGold == 250,
                "O40 must retain the real prosperity-derived gold produced by SpawnShip");
        Require(result.moveCalls == 0, "O40 must not run the trader head-start movement");
        Require(result.pictureNation == NAT_Spanish,
                "O40 picture keeps the origin city's nation, not the enemy's");
    } else {
        Require(result.shipType == ST_CoastalBarque || result.shipType == ST_Barque ||
                result.shipType == ST_OceanBarque,
                "O41 must use one of the three production-selected trader classes");
        Require(result.shipNation == NAT_English && result.shipDestination == 1,
                "O41 trader must retain enemy nationality and destination");
        Require((result.shipFlags & SF_TippedOff) != 0,
                "O41 trader must retain SF_TippedOff");
        Require(result.shipManeuverability == 1,
                "O41 trader must retain Governor maneuverability");
        Require(result.shipCrew >= 25 && result.shipCrew < 50,
                "O41 trader crew must reflect the selected class's production crew range");
        Require(result.shipCannons > 0 && (result.shipCannons & 1) == 0,
                "O41 trader cannons must remain even");
        Require(result.shipGold >= 500 && result.shipGold < 600,
                "O41 trader must retain the production gold range");
        Require(result.shipSpice == 10 && result.shipLuxuries == 10,
                "O41 trader must retain its cargo values");

        Require(result.moveCalls == 150 && result.moveWithPassingTime == 150 &&
                result.moveWithoutPassingTime == 0 && result.lastMovedShip == FLEET_SIZE,
                "O41 must make exactly 150 head-start moves while GF_PassingTime is set");
        Require(result.cityLastShipTick == 765432,
                "O41 must timestamp the port after trader setup");
        Require(result.pictureNation == NAT_English,
                "O41 picture keeps the enemy trader's nation");
    }
}

std::string LegacyBlockadeTextExpected()
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(
        "I am about to send the Brig '@SHIPNAME' to blockade @CITYNAME. Perhaps you would "
        "like to tag along and pluck a few @NATIONALITY prizes!\n",
        g_sTmpShipName, g_cityNames[1], (int)g_cityStats[1].nation);
    WordWrap(40, 0);
    const std::string expected(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return expected;
}

std::string LegacyTraderSightingExpected()
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(
        "In fact a juicy @NATIONALITY @SHIPTYPE was seen this morning headed in that "
        "direction!\n",
        (int)g_ships[FLEET_SIZE].nation, (int)g_ships[FLEET_SIZE].type);
    WordWrap(40, 0);
    const std::string expected(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return expected;
}

void RunLegacyOfferAndCompare(bool brig, int language, bool pirateDay)
{
    ConfigureBlockadeTraderWorld(brig ? NAT_Indian : NAT_English);
    g_textFormatter.m_language = language;
    g_bTalkLikeAPirateDay = pirateDay;
    std::srand(0x4A31);
    const bool shown = GovernorTestRunBlockadeTraderOffer(0, 1, brig ? DIF_Adventurer : DIF_Journeyman, 0);
    Require(shown, "G3E-15 legacy path must preserve successful ship creation and dialogue");
    const std::string expected = brig ? LegacyBlockadeTextExpected() : LegacyTraderSightingExpected();
    Require(s_messageBoxText == expected,
            "G3E-15 non-Russian/Pirate-Day text must match the original SetText and WordWrap result");
    Require(s_fallbackDiagnostics == 0,
            "G3E-15 non-Russian/Pirate-Day paths must not enter UTF-8 fallback");
    Require(s_messageBoxCalls == 1 && CountGovernorShips() == 2,
            "G3E-15 legacy path must retain exactly one spawned ship and one message box");
}

BlockadeTraderSnapshot RunBlockadeTraderSnapshot(bool brig, int failure)
{
    ConfigureBlockadeTraderWorld(brig ? NAT_Indian : NAT_English);
    std::srand(0x5D15);
    const bool shown = GovernorTestRunBlockadeTraderOffer(
        0, 1, brig ? DIF_Adventurer : DIF_Journeyman, failure);
    const int nextRandom = std::rand();
    return CaptureBlockadeTraderSnapshot(shown, nextRandom);
}

void TestG3E15DifficultyBoundaries()
{
    InitializeBlockadeTraderFixture(NAT_English);
    for (int difficulty = 0; difficulty <= DIF_Swashbuckler; ++difficulty) {
        ConfigureBlockadeTraderWorld(NAT_English);
        std::srand(static_cast<unsigned int>(0x3100 + difficulty));
        const bool brig = difficulty >= DIF_Adventurer;
        Require(GovernorTestRunBlockadeTraderOffer(0, 1, difficulty, 0),
                "G3E-15 difficulty boundary must show its offer");
        const int expectedType = brig ? ST_Brig : g_ships[FLEET_SIZE].type;
        Require(g_ships[FLEET_SIZE].type == expectedType,
                "G3E-15 difficulty boundary must select Brig at Adventurer and trader below it");
        const BlockadeTraderSnapshot result = CaptureBlockadeTraderSnapshot(true, std::rand());
        VerifyGovernorOfferSuccess(result, brig);
    }
}

void TestG3E15RussianText()
{
    InitializeBlockadeTraderFixture(NAT_Indian);
    ConfigureBlockadeTraderWorld(NAT_Indian);
    std::srand(0x40);
    Require(GovernorTestRunBlockadeTraderOffer(0, 1, DIF_Adventurer, 0),
            "O40 Russian blockade offer must be shown");
    const std::string expectedBrig =
        "Я собираюсь послать бриг 'Альбатрос' для блокады порта Сан-Хуан. Возможно, вы захотите "
        "последовать за ним, чтобы перехватить несколько индейских призов!";
    Require(s_messageBoxText == WrappedOfferExpected(expectedBrig),
            "O40 Russian text must match the exact SHIPNAME/CITYNAME/NATIONALITY translation");

    bool foundCoastalBarque = false;
    for (unsigned int seed = 0; seed < 256 && !foundCoastalBarque; ++seed) {
        ConfigureBlockadeTraderWorld(NAT_English);
        std::srand(seed);
        Require(GovernorTestRunBlockadeTraderOffer(0, 1, DIF_Journeyman, 0),
                "O41 Russian trader sighting must be shown");
        if (g_ships[FLEET_SIZE].type == ST_CoastalBarque) {
            foundCoastalBarque = true;
            const std::string expectedTrader =
                "Оказалось, что превосходный английский каботажный барк видели сегодня утром "
                "плывущим в этом направлении!";
            Require(s_messageBoxText == WrappedOfferExpected(expectedTrader),
                    "O41 Russian text must match the exact NATIONALITY/SHIPTYPE translation");
        }
    }
    Require(foundCoastalBarque,
            "O41 production random class selection must reach the Coastal Barque for exact translation coverage");
}

void TestG3E15TraderClassCoverage()
{
    InitializeBlockadeTraderFixture(NAT_English);
    bool sawCoastalBarque = false;
    bool sawBarque = false;
    bool sawOceanBarque = false;
    for (unsigned int seed = 0; seed < 256 &&
         !(sawCoastalBarque && sawBarque && sawOceanBarque); ++seed) {
        ConfigureBlockadeTraderWorld(NAT_English);
        std::srand(seed);
        Require(GovernorTestRunBlockadeTraderOffer(0, 1, DIF_Journeyman, 0),
                "O41 class coverage must successfully spawn a trader");
        const int selected = g_ships[FLEET_SIZE].type;
        sawCoastalBarque |= selected == ST_CoastalBarque;
        sawBarque |= selected == ST_Barque;
        sawOceanBarque |= selected == ST_OceanBarque;
        Require(selected == ST_CoastalBarque || selected == ST_Barque || selected == ST_OceanBarque,
                "O41 random class selection must retain its original three-class domain");
    }
    Require(sawCoastalBarque && sawBarque && sawOceanBarque,
            "O41 production RNG must select all three trader classes across deterministic seeds");
}

void TestG3E15SpawnFailures()
{
    InitializeBlockadeTraderFixture(NAT_English);
    for (int difficulty : {DIF_Journeyman, DIF_Adventurer}) {
        ConfigureBlockadeTraderWorld(difficulty >= DIF_Adventurer ? NAT_Indian : NAT_English);
        for (int ship = FLEET_SIZE; ship < SHIP_COUNT; ++ship) {
            g_ships[ship].type = ST_Sloop;
            g_ships[ship].flags = SF_Docked;
        }
        const int beforeShips = CountGovernorShips();
        const int beforeTick = g_cityLastShipTicks[0];
        const bool shown = GovernorTestRunBlockadeTraderOffer(0, 1, difficulty, 0);
        Require(!shown, "G3E-15 full ship table must preserve the no-spawn branch");
        Require(CountGovernorShips() == beforeShips,
                "G3E-15 failed SpawnShip/SpawnTradeShip must not create another ship");
        Require(g_cityLastShipTicks[0] == beforeTick,
                "G3E-15 failed spawn must not update city ship ticks");
        Require(g_gameFlags == GF_None && g_tavernHighlightMask == 0,
                "G3E-15 failed spawn must not alter gameplay or tavern flags");
        Require(s_messagePictureCalls == 0 && s_animationCalls == 0 && s_messageBoxCalls == 0,
                "G3E-15 failed spawn must not select a picture, animate, or show a message");
        Require(s_moveShipCalls == 0,
                "G3E-15 failed spawn must not run follow-up movement");
    }
}

void TestG3E15LegacyPaths(bool pirateDay)
{
    InitializeBlockadeTraderFixture(NAT_English);
    const int language = pirateDay ? LANGUAGE_RUSSIAN : LANGUAGE_ENGLISH_US;
    RunLegacyOfferAndCompare(true, language, pirateDay);
    RunLegacyOfferAndCompare(false, language, pirateDay);
}

void TestG3E15FallbackParity(bool brig)
{
    InitializeBlockadeTraderFixture(brig ? NAT_Indian : NAT_English);
    const BlockadeTraderSnapshot baseline = RunBlockadeTraderSnapshot(brig, 0);
    const BlockadeTraderSnapshot failed = RunBlockadeTraderSnapshot(brig, brig ? 1 : 2);
    Require(SameBlockadeTraderEffects(baseline, failed),
            "G3E-15 formatting fallback must not repeat RNG, ship creation, ship setup, flags, movement, or message ownership");
    Require(baseline.fallbackDiagnostics == 0 && failed.fallbackDiagnostics == 1,
            "G3E-15 must report one and only one complete-message fallback");
    Require(baseline.shipCount == 2,
            "G3E-15 fallback comparison must cover a successful production ship spawn");
    if (brig) {
        Require(failed.shipStartingCity == 0 && failed.shipGold == 250,
                "O40 fallback must not redo the real starting-city/prosperity setup");
    } else {
        Require(failed.moveCalls == 150 && failed.moveWithPassingTime == 150,
                "O41 fallback must occur after all original trader head-start movement");
    }
}

} // namespace

int GovernorPackage3ECaptureFianceBox(int x, int y, unsigned int timeoutMs, const char* text)
{
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("box");
    s_fianceBoxes.push_back({x, y, timeoutMs, text != nullptr ? text : ""});
    return 0;
}

int GovernorPackage3ECaptureSuitorBox(int x, int y, unsigned int timeoutMs, const char* text, int choice)
{
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("box");
    s_fianceBoxes.push_back({x, y, timeoutMs, text != nullptr ? text : ""});
    return choice;
}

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
    if (s_captureFianceEvents) {
        s_fianceEvents.emplace_back(std::string("animation:") + std::to_string(animation));
    }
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
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("release");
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
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("stop-mansion");
}

void GovernorPackage3ERecordFencingPopCamera()
{
    ++s_fencingPopCameraCalls;
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("pop-camera");
}

void GovernorPackage3ERecordFencingRestoreTownCamera()
{
    ++s_fencingRestoreCameraCalls;
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("restore-camera");
}

void GovernorPackage3ERecordFencingStartGovernorSounds()
{
    ++s_fencingStartGovernorSoundsCalls;
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("start-sounds");
}

void GovernorPackage3ERecordFencingMusic()
{
    ++s_fencingMusicCalls;
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("music");
}

void GovernorPackage3ERecordSuitorPushTownScreenState()
{
    ++s_suitorPushScreenCalls;
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("push-screen");
}

void GovernorPackage3ERecordSuitorPopScreenState()
{
    ++s_suitorPopScreenCalls;
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("pop-screen");
}

void GovernorPackage3ERecordSuitorLandscapeStreaming()
{
    ++s_suitorStreamingResetCalls;
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("landscape-stream");
}

void GovernorPackage3ESetSuitorDuelResult(int result)
{
    s_suitorDuelResult = result;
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
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("duel");
    s_fencingFlagsAtDuel = g_gameFlags;
    s_fencingTextAtDuel = g_strBuffer;
    s_fencingDuelStage = stage;
    s_fencingDuelNation = nation;
    pOutcome->wonLost = static_cast<decltype(pOutcome->wonLost)>(s_suitorDuelResult);
    return pOutcome;
}

int GovernorPackage3ECaptureMessageBox(int x, int y, unsigned int timeoutMs, const char* text)
{
    ++s_messageBoxCalls;
    s_lastBoxX = x;
    s_lastBoxY = y;
    s_lastBoxTimeout = timeoutMs;
    s_messageBoxText = text != nullptr ? text : "";
    return 1;
}

void MoveShip(int shipIndex)
{
    ++s_moveShipCalls;
    s_lastMovedShip = shipIndex;
    if ((g_gameFlags & GF_PassingTime) != 0) ++s_moveShipWithPassingTime;
    else ++s_moveShipWithoutPassingTime;
}

void SetMessagePicture(int picture, int nation)
{
    ++s_messagePictureCalls;
    s_lastMessagePicture = picture;
    s_lastMessagePictureNation = nation;
}

void GovernorPackage3ERecordJewelryOperation(int operation)
{
    s_jewelryOperations.push_back(operation);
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
        Require(argc == 2, "expected one Governor formatter scenario name");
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
        } else if (scenario == "c09_russian_output") {
            TestRussianFianceChallenge();
        } else if (scenario == "c09_non_russian_legacy") {
            TestLegacyFianceChallenge(LANGUAGE_ENGLISH_US, false);
        } else if (scenario == "c09_pirate_day_legacy") {
            TestLegacyFianceChallenge(LANGUAGE_RUSSIAN, true);
        } else if (scenario == "c09_first_fragment_fallback") {
            TestFianceChallengeAtomicFallback(1);
        } else if (scenario == "c09_middle_fragment_fallback") {
            TestFianceChallengeAtomicFallback(2);
        } else if (scenario == "c09_last_fragment_fallback") {
            TestFianceChallengeAtomicFallback(3);
        } else if (scenario == "c10_russian_fight_choice") {
            TestC10RussianChoice(0);
        } else if (scenario == "c10_russian_refusal_choice") {
            TestC10RussianChoice(1);
        } else if (scenario == "c10_non_russian_legacy") {
            TestC10Legacy(LANGUAGE_ENGLISH_US, false);
        } else if (scenario == "c10_pirate_day_legacy") {
            TestC10Legacy(LANGUAGE_RUSSIAN, true);
        } else if (scenario == "c10_first_fragment_fallback") {
            TestC10AtomicFallback(1);
        } else if (scenario == "c10_middle_fragment_fallback") {
            TestC10AtomicFallback(3);
        } else if (scenario == "c10_last_fragment_fallback") {
            TestC10AtomicFallback(5);
        } else if (scenario == "c11_russian_loss") {
            TestC11RussianLoss();
        } else if (scenario == "c11_non_russian_legacy") {
            TestC11LegacyLoss(LANGUAGE_ENGLISH_US, false);
        } else if (scenario == "c11_pirate_day_legacy") {
            TestC11LegacyLoss(LANGUAGE_RUSSIAN, true);
        } else if (scenario == "c11_first_fragment_fallback") {
            TestC11AtomicFallback(1);
        } else if (scenario == "c11_last_fragment_fallback") {
            TestC11AtomicFallback(2);
        } else if (scenario == "g3e15_russian_text") {
            TestG3E15RussianText();
        } else if (scenario == "g3e15_difficulty_boundaries") {
            TestG3E15DifficultyBoundaries();
        } else if (scenario == "g3e15_trader_class_coverage") {
            TestG3E15TraderClassCoverage();
        } else if (scenario == "g3e15_spawn_failure") {
            TestG3E15SpawnFailures();
        } else if (scenario == "g3e15_non_russian_legacy") {
            TestG3E15LegacyPaths(false);
        } else if (scenario == "g3e15_pirate_day_legacy") {
            TestG3E15LegacyPaths(true);
        } else if (scenario == "g3e15_o40_fallback_parity") {
            TestG3E15FallbackParity(true);
        } else if (scenario == "g3e15_o41_fallback_parity") {
            TestG3E15FallbackParity(false);
        } else {
            throw std::runtime_error("unknown Governor formatter scenario: " + scenario);
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
