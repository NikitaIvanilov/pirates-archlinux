#include <algorithm>
#include <cstddef>
#include <cctype>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "audio/GameAudio.h"
#include "audio/TownSounds.h"
#include "core/TextFormat.h"
#include "core/StringTable.h"
#include "core/Utf8NamesCodec.h"
#include "dance/Dance.h"
#include "game/Challenge.h"
#include "game/Utf8Names.h"
#include "quest/DeliveryMissions.h"
#include "quest/Missions.h"
#include "render/SceneModel.h"
#include "scene/WeddingAndLostCity.h"
#include "ui/MapScreen.h"
#include "core/TextWrap.h"
#include "core/Utf8FormatName.h"
#include "core/Utf8Text.h"
#include "duel/Duel.h"
#include "game/CityQueries.h"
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
#include "quest/TreasureMaps.h"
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
bool GovernorTestRunWeddingPronouncement(int failure);
bool GovernorTestRunSuitorDuel(int cityIndex, int choice, int duelResult,
                                int invitationFailure, int lossFailure, int labelFailure = 0);
bool GovernorTestRunNearestEnemyMap(int cityIndex, const int* distances,
                                    const unsigned char* atWarByNation, int failOperation,
                                    int* selectedCity, int* selectedDistance);
bool GovernorTestRunBlockadeTraderOffer(int cityIndex, int enemyCity, int difficulty, int failure);
void GovernorTestRunEstateGrant(int cityIndex, int standing, bool promoted, int failOperation);
bool GovernorTestRunSpeakToLeader(int cityIndex, int failOperation, bool stopAfterGreeting);
bool GovernorTestRunSpeakToLeaderEventSummaries(int cityIndex, int failOperation);
bool GovernorTestRunSpeakToLeaderPledge(int cityIndex, int choice, int failure);
bool GovernorTestRunSpeakToLeaderProposal(int cityIndex, int choice, int failure);
int GovernorTestBuildDiplomaticMissionText(int peaceProposal, int failure);
int GovernorTestDiplomaticMissionLegacyReplayCalls();
int GovernorTestDiplomaticMissionSpawnCalls();
const char* GovernorTestProposalPromptBuffer();
const char* GovernorTestProposalReplyBuffer();
int GovernorTestProposalPromptBoxCount();
int GovernorTestProposalReplyBoxCount();
int GovernorTestProposalPromptWrapCount();
int GovernorTestProposalReplyWrapCount();
int GovernorTestProposalPromptReplayCalls();
int GovernorTestProposalReplyReplayCalls();
int GovernorTestProposalPromptDirectSetCalls();
int GovernorTestProposalReplyDirectSetCalls();
int GovernorTestProposalWeddingMusicCalls();

const char* GovernorTestPledgeBuffer();
int GovernorTestPledgeBoxCount();
int GovernorTestPledgeWrapCount();
int GovernorTestPledgeLegacyReplayCalls();
int GovernorTestPledgeDirectLegacySetCalls();
const char* GovernorTestEventSummaryBuffer();
const char* GovernorTestEventSummaryRawBuffer();
int GovernorTestEventSummaryBoxCount();
int GovernorTestEventSummaryWrapCount();
int GovernorTestSelectPleasedEventIndexes(int nation, int maxAccepted, int* selectedIndexes);
int GovernorTestSelectOffendedEventIndexes(int nation, int maxAccepted, int* selectedIndexes);
enum eGovernorEventSummaryFailurePoint {
    GOV_SUMMARY_FAIL_NONE = 0,
    GOV_SUMMARY_C03_FIRST = 1,
    GOV_SUMMARY_C03_MIDDLE = 2,
    GOV_SUMMARY_C03_LAST = 3,
    GOV_SUMMARY_C04_FIRST = 4,
    GOV_SUMMARY_C04_MIDDLE = 5,
    GOV_SUMMARY_C04_LAST = 6,
};
void GovernorTestSetResetFavorOnPromotion(bool enabled);
int GovernorTestEstateLegacySetCalls();
int GovernorTestEstateLastLegacyMessage();

// The production delivery spawn's hunter-only branch is not entered by these NAT_None
// carrier scenarios; keep its city-query dependency deterministic in this focused harness.
int GetClosestCityEx(int, int, int, int, int, int) { return -1; }

// Globals referenced by the retained SpeakToLeader function. The integration
// scenarios never enter the promotion, ballroom, map-routing or wedding branches.
int g_promotionDifficulty = 1;
bool g_bNoGovernorDiscount = false;
int g_townMusicVariant = 0;
int g_townSceneModelChoice = TOWN_SCENE_MANSION;
SceneModel* g_townSceneModel0 = nullptr;
NiPointer<NiNode> g_spActorRoot;
int g_townSceneAnimation = -1;
char g_townSceneDialogText[128] = {};
int g_townSceneTextPending = 0;
char g_bWeddingMusicPlaying = 0;

#ifdef PIRATES_MODERN
// The production option is defined by the game host, which this focused test target does not link.
bool g_bResetFavorOnPromotion = false;
#endif

float g_pendingScreenFlash = 0.0f;
Sound2D* g_sceneSpeech = nullptr;
Sound2D* g_daughterSpeech = nullptr;
Sound2D* g_governorSpeech = nullptr;
int g_sceneEndsBoxWait = 0;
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
struct NearestEnemyBoxCall { int x; int y; unsigned int timeout; std::string text; };
struct NearestEnemyRouteCall { std::string label; int fromCity; int toCity; };
bool s_captureNearestEnemyEvents = false;
std::vector<std::string> s_nearestEnemyEvents;
std::vector<NearestEnemyBoxCall> s_nearestEnemyBoxes;
std::vector<NearestEnemyRouteCall> s_nearestEnemyRoutes;
int s_nearestEnemySleepCalls = 0;
int s_nearestEnemySleepMilliseconds = 0;
int s_nearestEnemyFlushCalls = 0;
int s_nearestEnemyDirection = 2;
int s_nearestEnemyDirectionX = 0;
int s_nearestEnemyDirectionY = 0;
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
int s_fencingDuelPlayerCrew = 0;
int s_fencingDuelPlayerLevel = 0;
int s_fencingDuelOpponentCrew = 0;
int s_fencingDuelOpponentLevel = 0;
int s_fencingDuelVillain = 0;
int s_fencingDuelPirateCaptain = 0;
bool s_fencingDuelOutcomePointerPresent = false;
bool s_fencingDuelTavernInterfaceNull = false;
bool s_fencingDuelOptionsNull = false;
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
struct EstateBoxCall {
    int x;
    int y;
    unsigned int timeout;
    std::string text;
    int estateAtBox;
    int favorAtBox;
    float flashAtBox;
};
bool s_captureFianceEvents = false;
std::vector<std::string> s_fianceEvents;
std::vector<FianceBoxCall> s_fianceBoxes;
bool s_captureEstateEvents = false;
std::vector<std::string> s_estateEvents;
std::vector<EstateBoxCall> s_estateBoxes;


struct GovernorOpeningBoxCall {
    int x;
    int y;
    unsigned int timeout;
    std::string text;
    float flash;
    int romance;
    int playerFavor;
    int danceScore;
    int logCount;
    int lostCities;
    unsigned int gameFlags;
};
struct GovernorOpeningMapPieceCall {
    int questType;
    int x;
    int y;
    int mode;
    bool playMusic;
    int logCount;
};
bool s_captureGovernorOpeningEvents = false;
bool s_captureGovernorPledgeTrace = false;
int s_governorOpeningUnexpectedExternalCalls = 0;
std::vector<std::string> s_governorOpeningEvents;
std::vector<int> s_governorOpeningAnimations;
std::vector<GovernorOpeningBoxCall> s_governorOpeningBoxes;
std::vector<GovernorOpeningMapPieceCall> s_governorOpeningMapPieces;
int s_governorOpeningForgetCalls = 0;
int s_governorOpeningStartMansionCalls = 0;
int s_governorOpeningStopMansionCalls = 0;
int s_governorOpeningBeginSceneCalls = 0;
int s_governorOpeningEndSceneCalls = 0;
int s_governorOpeningWeddingSceneCalls = 0;
std::string s_governorOpeningWeddingSceneText;
bool s_captureGovernorProposalWedding = false;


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
    s_fencingDuelPlayerCrew = 0;
    s_fencingDuelPlayerLevel = 0;
    s_fencingDuelOpponentCrew = 0;
    s_fencingDuelOpponentLevel = 0;
    s_fencingDuelVillain = 0;
    s_fencingDuelPirateCaptain = 0;
    s_fencingDuelOutcomePointerPresent = false;
    s_fencingDuelTavernInterfaceNull = false;
    s_fencingDuelOptionsNull = false;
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
    s_captureEstateEvents = false;
    s_estateEvents.clear();
    s_estateBoxes.clear();
    s_captureGovernorOpeningEvents = false;
    s_captureGovernorPledgeTrace = false;
    s_governorOpeningUnexpectedExternalCalls = 0;
    s_governorOpeningEvents.clear();
    s_governorOpeningAnimations.clear();
    s_governorOpeningBoxes.clear();
    s_governorOpeningMapPieces.clear();
    s_governorOpeningForgetCalls = 0;
    s_governorOpeningStartMansionCalls = 0;
    s_governorOpeningStopMansionCalls = 0;
    s_governorOpeningBeginSceneCalls = 0;
    s_governorOpeningEndSceneCalls = 0;
    s_governorOpeningWeddingSceneCalls = 0;
    s_governorOpeningWeddingSceneText.clear();
    s_captureGovernorProposalWedding = false;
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


const char kGovernorEstateGrant[] =
    "I am also pleased to grant you an estate of @NUM acres on the outskirts of town.\n";
const char kGovernorEstateIncrease[] =
    "I am happy to increase the size of your estate by @NUM acres.\n";

void InitializeEstate(int currentEstate, int nationalFavor)
{
    Package3AResetGameState();
    Initialize(NAT_Spanish, R_Captain);
    Package3ASetPlayerNames();
    g_cityStats[0].nation = NAT_Spanish;
    g_cities[0].playerEstate = currentEstate;
    g_player.favorWithNations[NAT_Spanish] = nationalFavor;
    g_hudWidth = 640;
    g_hudHeight = 480;
    g_pendingScreenFlash = 0.0f;
    g_sceneSpeech = reinterpret_cast<Sound2D*>(1);
    g_daughterSpeech = reinterpret_cast<Sound2D*>(2);
    g_governorSpeech = reinterpret_cast<Sound2D*>(3);
    GovernorTestSetResetFavorOnPromotion(false);
    s_captureEstateEvents = true;
}

std::string LegacyEstateWrappedExpected(const char* source, int acres)
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(source, acres);
    WordWrap(48, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
}

void VerifyEstateEffects(int expectedEstate, int expectedFavor, int initialEstate,
                         int initialFavor, int standing, const std::string& expectedText)
{
    Require(g_cities[0].playerEstate == expectedEstate,
            "the selected estate standing must be added exactly once");
    Require(g_player.favorWithNations[NAT_Spanish] == expectedFavor,
            "national favor must be reduced exactly once, then retain the configured promotion reset");
    Require(s_messageBoxCalls == 1 && s_estateBoxes.size() == 1,
            "the estate path must show exactly one original Governor message box");
    const EstateBoxCall& box = s_estateBoxes.front();
    Require(box.x == g_hudWidth / 12 && box.y == g_hudHeight / 16 &&
            box.timeout == MESSAGE_BOX_NO_TIMEOUT,
            "the estate box must preserve its original geometry and no-timeout setting");
    Require(box.text == expectedText && s_messageBoxText == expectedText &&
            std::string(g_strBuffer) == expectedText,
            "the complete wrapped estate message must match at the actual box boundary");
    Require(box.estateAtBox == initialEstate + standing,
            "the estate increment must happen before the message-box consumer");
    Require(box.favorAtBox == initialFavor,
            "national favor must still be unchanged when the estate box is displayed");
    Require(box.flashAtBox == -0.5f && g_pendingScreenFlash == -0.5f,
            "the original pending screen flash must be set immediately before the estate box");
    Require(s_animationCalls == 1 && s_lastAnimation == 1090,
            "the governor peace animation must play exactly once");
    Require(s_releaseSpeechCalls == 3 &&
            g_governorSpeech == nullptr && g_daughterSpeech == nullptr && g_sceneSpeech == nullptr,
            "PIRATES_BUGFIX sound cleanup must release all three dialog handles exactly once");
    const std::vector<std::string> expectedEvents = {
        "animation", "box", "sound-release", "sound-release", "sound-release"
    };
    Require(s_estateEvents == expectedEvents,
            "animation, message box and sound cleanup must retain their exact single execution order");
    (void)initialEstate;
}

void TestEstateO34FirstGrant()
{
    const int initialEstate = 0;
    const int initialFavor = 40;
    const int standing = 2;
    const int acres = standing * 50;
    InitializeEstate(initialEstate, initialFavor);
    const std::string raw = "Кроме того, я рад пожаловать вам поместье площадью " +
                            std::to_string(acres) + " акров на окраине города.\n";
    const std::string expected = WrappedExpected(raw);
    GovernorTestRunEstateGrant(0, standing, false, 0);
    VerifyEstateEffects(initialEstate + standing, initialFavor - standing,
                        initialEstate, initialFavor, standing, expected);
    Require(GovernorTestEstateLegacySetCalls() == 0 &&
            GovernorTestEstateLastLegacyMessage() == 0 && s_fallbackDiagnostics == 0,
            "successful Russian O34 must use typed formatting without a legacy callback");
}

void TestEstateO35Increase()
{
    const int initialEstate = 7;
    const int initialFavor = 40;
    const int standing = 3;
    const int acres = standing * 50;
    InitializeEstate(initialEstate, initialFavor);
    const std::string raw = "Я рад увеличить площадь вашего поместья на " +
                            std::to_string(acres) + " акров.\n";
    const std::string expected = WrappedExpected(raw);
    GovernorTestRunEstateGrant(0, standing, false, 0);
    VerifyEstateEffects(initialEstate + standing, initialFavor - standing,
                        initialEstate, initialFavor, standing, expected);
    Require(GovernorTestEstateLegacySetCalls() == 0 &&
            GovernorTestEstateLastLegacyMessage() == 0 && s_fallbackDiagnostics == 0,
            "successful Russian O35 must use typed formatting without a legacy callback");
}

void TestEstateNonPositiveStanding()
{
    const int initialEstate = 4;
    const int initialFavor = 17;
    InitializeEstate(initialEstate, initialFavor);
    GovernorTestRunEstateGrant(0, 0, false, 0);
    GovernorTestRunEstateGrant(0, -1, false, 0);
    Require(g_cities[0].playerEstate == initialEstate &&
            g_player.favorWithNations[NAT_Spanish] == initialFavor,
            "standing <= 0 must not change estate or national favor");
    Require(s_messageBoxCalls == 0 && s_estateBoxes.empty() &&
            s_animationCalls == 0 && s_releaseSpeechCalls == 0 &&
            s_estateEvents.empty(),
            "standing <= 0 must not animate, show a box, or stop dialog sounds");
    Require(GovernorTestEstateLegacySetCalls() == 0 && s_fallbackDiagnostics == 0,
            "standing <= 0 must not format or trigger a fallback");
}

void TestEstateNonRussianLegacy()
{
    const int initialEstate = 0;
    const int initialFavor = 20;
    const int standing = 2;
    const int acres = standing * 50;
    InitializeEstate(initialEstate, initialFavor);
    StringTable* savedFormatterTable = g_textFormatter.m_stringTable;
    StringTable* savedGlobalTable = g_pStringTable;
    const int savedLanguage = g_textFormatter.m_language;
    g_textFormatter.m_language = LANGUAGE_ENGLISH_CANADA;
    g_textFormatter.m_stringTable = nullptr;
    g_pStringTable = nullptr;
    const std::string expected = LegacyEstateWrappedExpected(kGovernorEstateGrant, acres);
    GovernorTestRunEstateGrant(0, standing, false, 0);
    g_textFormatter.m_language = savedLanguage;
    g_textFormatter.m_stringTable = savedFormatterTable;
    g_pStringTable = savedGlobalTable;
    Require(expected.find(", eh?") != std::string::npos,
            "the Canadian OnTextFormatted suffix must remain part of the legacy output");
    VerifyEstateEffects(initialEstate + standing, initialFavor - standing,
                        initialEstate, initialFavor, standing, expected);
    Require(GovernorTestEstateLegacySetCalls() == 0 && s_fallbackDiagnostics == 0,
            "non-Russian estate text must use its direct legacy path, not a UTF-8 fallback");
}

void TestEstatePirateDayLegacy()
{
    const int initialEstate = 5;
    const int initialFavor = 20;
    const int standing = 2;
    const int acres = standing * 50;
    InitializeEstate(initialEstate, initialFavor);
    g_bTalkLikeAPirateDay = true;
    const std::string expected = LegacyEstateWrappedExpected(kGovernorEstateIncrease, acres);
    GovernorTestRunEstateGrant(0, standing, false, 0);
    g_bTalkLikeAPirateDay = false;
    VerifyEstateEffects(initialEstate + standing, initialFavor - standing,
                        initialEstate, initialFavor, standing, expected);
    Require(GovernorTestEstateLegacySetCalls() == 0 && s_fallbackDiagnostics == 0,
            "Pirate Day estate text must retain the direct legacy formatter hook");
}

void TestEstateAtomicFallback()
{
    const int initialEstate = 5;
    const int initialFavor = 20;
    const int standing = 4;
    const int acres = standing * 50;
    InitializeEstate(initialEstate, initialFavor);
    const std::string expected = LegacyEstateWrappedExpected(kGovernorEstateIncrease, acres);
    GovernorTestRunEstateGrant(0, standing, false, 1);
    Require(GovernorTestEstateLegacySetCalls() == 1 &&
            GovernorTestEstateLastLegacyMessage() == 35,
            "O35 formatting failure must replay only the selected O35 SetText with its acreage snapshot");
    VerifyEstateEffects(initialEstate + standing, initialFavor - standing,
                        initialEstate, initialFavor, standing, expected);
    Require(s_fallbackDiagnostics == 1,
            "one failed O35 UTF-8 format must report exactly one atomic legacy fallback");
}

void TestEstateResetFavor(bool enabled)
{
    const int initialEstate = 0;
    const int initialFavor = 30;
    const int standing = 2;
    InitializeEstate(initialEstate, initialFavor);
    GovernorTestSetResetFavorOnPromotion(enabled);
    const std::string raw = "Кроме того, я рад пожаловать вам поместье площадью 100 акров на окраине города.\n";
    const std::string expected = WrappedExpected(raw);
    GovernorTestRunEstateGrant(0, standing, true, 0);
    const int expectedFavor = enabled ? 0 : initialFavor - standing;
    VerifyEstateEffects(initialEstate + standing, expectedFavor,
                        initialEstate, initialFavor, standing, expected);
    Require(GovernorTestEstateLegacySetCalls() == 0 && s_fallbackDiagnostics == 0,
            "the promotion-favor reset option must not alter successful O34 text formatting");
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

const char kGovernorWeddingPronouncementSource[] =
    "'I now pronounce you man and wife - you may kiss the bride.'\n";
const char kGovernorWeddingPronouncementRussian[] =
    "'Объявляю вас мужем и женой - можете поцеловать невесту.'\n";

std::string LegacyWeddingPronouncementExpected()
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(kGovernorWeddingPronouncementSource);
    WordWrap(40, 0);
    const std::string expected(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return expected;
}

void TestO74WeddingPronouncement(int language, bool pirateDay, bool injectFailure)
{
    Initialize(NAT_Spanish, R_Captain);
    g_textFormatter.m_language = language;
    g_bTalkLikeAPirateDay = pirateDay;

    const bool useUtf8 = language == LANGUAGE_RUSSIAN && !pirateDay;
    const std::string expected = useUtf8 && !injectFailure
        ? WrappedExpectedAtWidth(kGovernorWeddingPronouncementRussian, 40)
        : LegacyWeddingPronouncementExpected();

    Require(GovernorTestRunWeddingPronouncement(injectFailure ? 1 : 0),
            "the production O74 wedding-pronouncement owner must complete");
    Require(g_strBuffer == expected,
            "O74 must preserve the exact translated/legacy text and original WordWrap(40, 0) output");
    Require(s_fallbackDiagnostics == (injectFailure ? 1 : 0),
            "only the injected O74 UTF-8 failure may replay SetText plus WordWrap");

    if (useUtf8 && !injectFailure) {
        Require(Utf8Text::IsValid(g_strBuffer),
                "Russian non-Pirate-Day O74 must produce valid UTF-8");
        Require(std::string(g_strBuffer).find("Объявляю вас мужем и женой") != std::string::npos,
                "O74 must use the existing Russian catalogue sentence");
    }
}

void TestO74RussianWeddingPronouncement()
{
    TestO74WeddingPronouncement(LANGUAGE_RUSSIAN, false, false);
}

void TestO74NonRussianLegacy()
{
    TestO74WeddingPronouncement(LANGUAGE_ENGLISH_US, false, false);
}

void TestO74PirateDayLegacy()
{
    TestO74WeddingPronouncement(LANGUAGE_RUSSIAN, true, false);
}

void TestO74AtomicFallback()
{
    TestO74WeddingPronouncement(LANGUAGE_RUSSIAN, false, true);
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


std::string LegacyJewelryThanksExpected()
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText("Oh my goodness, you shouldn't.\nWell OK. I'm overwhelmed!\n");
    const std::string expected(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return expected;
}

void TestO59GiftReply(int language, bool pirateDay, bool injectFailure)
{
    InitializeJewelry(2);
    g_textFormatter.m_language = language;
    g_bTalkLikeAPirateDay = pirateDay;
    const std::string expected = LegacyJewelryThanksExpected();

    Require(GovernorTestRunJewelryRequest(0, 2, 0, injectFailure ? 7 : 0),
            "the production jewelry request must complete after the separate O59 reply");
    Require(s_jewelryBoxes.size() == 2,
            "O59 must publish exactly one follow-up box after the original jewelry request");
    if (language == LANGUAGE_RUSSIAN && !pirateDay && !injectFailure) {
        Require(Utf8Text::IsValid(s_jewelryBoxes[1].text),
                "Russian non-Pirate-Day O59 output must be valid UTF-8");
        Require(s_jewelryBoxes[1].text ==
                    "О, мой Бог, не надо.\nНу, что ж. Я разбит!\n",
                "O59 must resolve the existing Russian catalogue entry for source hash 45B8E87E");
    } else {
        Require(s_jewelryBoxes[1].text == expected,
                "O59 legacy and fallback paths must preserve the original SetText reply");
    }
    Require(s_fallbackDiagnostics == (injectFailure ? 1 : 0),
            "only an injected O59 staging failure may replay its original SetText");
    RequireJewelryOrder(DAUGHTER_ANIM_JEWELRY_GIVEN);
    VerifyJewelryGivenState(2);
}

void TestO59RussianGiftReply()
{
    TestO59GiftReply(LANGUAGE_RUSSIAN, false, false);
}

void TestO59NonRussianLegacy()
{
    TestO59GiftReply(LANGUAGE_ENGLISH_US, false, false);
}

void TestO59PirateDayLegacy()
{
    TestO59GiftReply(LANGUAGE_RUSSIAN, true, false);
}

void TestO59GiftReplyFallback()
{
    TestO59GiftReply(LANGUAGE_RUSSIAN, false, true);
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

std::string LegacyFencingInstructorLabel()
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText("Instructor");
    const std::string expected(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return expected;
}

void VerifyO44DuelConsumer(const std::string& expectedLabel, bool expectFallback)
{
    VerifyFencingMasterPromptEffects();
    Require(s_fencingDuelCalls == 1 && s_fencingDuelStage == DST_GardenPool &&
                s_fencingDuelNation == NAT_Spanish,
            "O44 must reach the original fencing-master Duel consumer exactly once");
    Require(s_fencingTextAtDuel == expectedLabel,
            "O44 must publish the complete Instructor label before Duel reads g_strBuffer");
    Require(s_fencingFlagsAtDuel == (GF_LostDuel | GF_InTownScene | GF_Practice),
            "Duel must observe the original lost-duel, in-town and practice flags");
    Require(s_fencingDuelOutcomePointerPresent &&
                s_fencingDuelPlayerCrew == -1 && s_fencingDuelPlayerLevel == 4 &&
                s_fencingDuelOpponentCrew == -1 && s_fencingDuelOpponentLevel == 2 &&
                s_fencingDuelVillain == static_cast<int>(V_None) &&
                s_fencingDuelPirateCaptain == -1 &&
                s_fencingDuelTavernInterfaceNull && s_fencingDuelOptionsNull,
            "O44 must preserve every original Duel argument, including null scene/options pointers");
    Require(s_fencingStopMansionCalls == 1 && s_fencingStopMansionArgument,
            "the original mansion sound cleanup must execute once with stopMusic=true");
    Require(s_fencingPopCameraCalls == 1 && s_fencingRestoreCameraCalls == 1,
            "the original camera pop/restore pair must execute exactly once");
    Require(s_fencingStartGovernorSoundsCalls == 1 && s_fencingMusicCalls == 1,
            "the original governor scene sounds and music must each restart exactly once");
    Require(g_gameFlags == GF_InTownScene,
            "the won-duel result must clear practice/lost-duel and preserve the unrelated town flag");
    Require(s_fallbackDiagnostics == (expectFallback ? 1 : 0),
            "only an injected O44 UTF-8 failure may emit one legacy fallback diagnostic");
}

void RunO44InstructorScenario(int language, bool pirateDay, bool failO44)
{
    InitializeFencingMaster(language);
    g_bTalkLikeAPirateDay = pirateDay;
    const bool useUtf8 = language == LANGUAGE_RUSSIAN && !pirateDay;
    const bool expectUtf8 = useUtf8 && !failO44;
    const std::string expectedLabel = expectUtf8
        ? std::string("Инструктор")
        : LegacyFencingInstructorLabel();

    Require(GovernorTestRunFencingMasterOffer(
                0, GF_LostDuel | GF_InTownScene, DIF_Apprentice, 1, failO44 ? 3 : 0),
            "the fencing-master practice choice must execute the production O44 path");
    Require(s_fencingTextAtDuel == expectedLabel,
            "O44 consumer-boundary label differs from the expected locale/fallback output");
    if (expectUtf8) {
        Require(Utf8Text::IsValid(s_fencingTextAtDuel) && s_fencingTextAtDuel == "Инструктор",
                "Russian non-Pirate-Day O44 must deliver the exact UTF-8 catalogue translation");
    } else if (language == LANGUAGE_RUSSIAN) {
        Require(!Utf8Text::IsValid(s_fencingTextAtDuel),
                "Russian legacy/Pirate-Day/fallback O44 must remain CP1251, not partial UTF-8");
    }
    VerifyO44DuelConsumer(expectedLabel, failO44);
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

    // O44: real practice-choice -> label publication -> production Duel consumer.
    RunO44InstructorScenario(LANGUAGE_RUSSIAN, false, false);
    RunO44InstructorScenario(LANGUAGE_ENGLISH_US, false, false);
    RunO44InstructorScenario(LANGUAGE_RUSSIAN, true, false);
    RunO44InstructorScenario(LANGUAGE_RUSSIAN, false, true);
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

std::string RussianFianceO63WrappedExpected()
{
    return WrappedExpectedAtWidth(
        ExpectedFianceUtf8Fragment(kFianceO63, {}), 48);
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
            "the independent O63 second-box output must remain unchanged");
    Require(std::string(g_strBuffer) == secondExpected,
            "O63 must remain the final wrapped message after the second box");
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
    const std::string secondExpected = RussianFianceO63WrappedExpected();
    Require(GovernorTestRunFianceChallenge(0, 0), "production C09 handler must run");
    VerifyFianceChallengeEffects(firstExpected, secondExpected);
    Require(s_fallbackDiagnostics == 0, "valid Russian C09 must not fall back");
}

void TestFianceChallengeO63AtomicFallback()
{
    InitializeFianceChallenge();
    const std::string firstExpected = RussianFianceFirstWrappedExpected();
    const std::string secondExpected = LegacyFianceO63WrappedExpected();
    Require(GovernorTestRunFianceChallenge(0, 4),
            "an O63 formatting failure must still complete the production C09 owner");
    VerifyFianceChallengeEffects(firstExpected, secondExpected);
    Require(s_fallbackDiagnostics == 1,
            "an O63-only failure must trigger exactly one legacy fallback diagnostic");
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
    s_captureNearestEnemyEvents = false;
    s_nearestEnemyEvents.clear();
    s_nearestEnemyBoxes.clear();
    s_nearestEnemyRoutes.clear();
    s_nearestEnemySleepCalls = 0;
    s_nearestEnemySleepMilliseconds = 0;
    s_nearestEnemyFlushCalls = 0;
    s_nearestEnemyDirection = 2;
    s_nearestEnemyDirectionX = 0;
    s_nearestEnemyDirectionY = 0;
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

std::string LegacySuitorDuelLabelExpected()
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText("Fiance");
    const std::string expected(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return expected;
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

void TestO69DuelLabel(int language, bool pirateDay, bool injectFailure)
{
    InitializeSuitor(language, pirateDay);
    const bool useUtf8 = language == LANGUAGE_RUSSIAN && !pirateDay;
    const bool expectUtf8 = useUtf8 && !injectFailure;
    const std::string expectedInvitation = useUtf8
        ? RussianSuitorInvitationWrappedExpected()
        : LegacySuitorInvitationWrappedExpected();
    const std::string expectedLabel = expectUtf8
        ? std::string("Жених")
        : LegacySuitorDuelLabelExpected();

    Require(!GovernorTestRunSuitorDuel(0, 0, DO_Won, 0, 0, injectFailure ? 1 : 0),
            "O69 label migration must retain the original accepted-duel transition");
    VerifySuitorAcceptedWin(expectedInvitation);
    Require(s_fencingTextAtDuel == expectedLabel,
            "O69 must publish the complete Fiance label before the original Duel consumer");
    if (expectUtf8) {
        Require(Utf8Text::IsValid(s_fencingTextAtDuel) && s_fencingTextAtDuel == "Жених",
                "Russian non-Pirate-Day O69 must deliver the exact UTF-8 catalogue translation");
    } else if (language == LANGUAGE_RUSSIAN) {
        Require(!Utf8Text::IsValid(s_fencingTextAtDuel),
                "Russian Pirate-Day / fallback O69 must retain the original CP1251 label");
    }
    Require(s_fallbackDiagnostics == (injectFailure ? 1 : 0),
            "only the injected O69 UTF-8 failure may report one legacy fallback");
}

void TestO69RussianLabel()
{
    TestO69DuelLabel(LANGUAGE_RUSSIAN, false, false);
}

void TestO69NonRussianLegacy()
{
    TestO69DuelLabel(LANGUAGE_ENGLISH_US, false, false);
}

void TestO69PirateDayLegacy()
{
    TestO69DuelLabel(LANGUAGE_RUSSIAN, true, false);
}

void TestO69AtomicFallback()
{
    TestO69DuelLabel(LANGUAGE_RUSSIAN, false, true);
}

void TestFianceChallengeAtomicFallback(int failOperation)
{
    InitializeFianceChallenge();
    const std::string firstExpected = LegacyFianceFirstWrappedExpected();
    // C09 alone falls back to legacy; the independent O63 message still uses Russian UTF-8.
    const std::string secondExpected = RussianFianceO63WrappedExpected();
    Require(GovernorTestRunFianceChallenge(0, failOperation),
            "formatting failure must not suppress either C09/O63 dialogue box");
    VerifyFianceChallengeEffects(firstExpected, secondExpected);
    Require(s_fallbackDiagnostics == 1, "one C09 failure must report one complete legacy fallback");
}


void InitializeNearestEnemy(int language = LANGUAGE_RUSSIAN, bool pirateDay = false,
                            int playerRank = R_LetterOfMarque)
{
    Initialize(NAT_Spanish, playerRank);
    g_textFormatter.m_language = language;
    g_bTalkLikeAPirateDay = pirateDay;

    for (int city = 0; city < MAJOR_CITY_COUNT; ++city) {
        g_cityStats[city].flags = CF_None;
        g_cityStats[city].nation = NAT_Spanish;
        g_cityStats[city].xPosLo = 0;
        g_cityStats[city].yPosLo = 0;
    }

    g_cityStats[0].nation = NAT_Spanish;
    g_cityStats[0].xPosLo = 100;
    g_cityStats[0].yPosLo = 100;
    g_cityStats[1].nation = NAT_English;
    g_cityStats[1].flags = CF_HasPort;
    g_cityStats[1].xPosLo = 135;
    g_cityStats[1].yPosLo = 100;
    const std::string cityName("\xCC\xE0\xE4\xF0\xE8\xE4", 6); // Мадрид, CP1251 NameRecord.
    LifecycleTest::SetRecord(g_cityNames[1], cityName, NG_MALE, 0);

    s_captureNearestEnemyEvents = true;
}

void FillNearestEnemyInputs(int distances[MAJOR_CITY_COUNT],
                            unsigned char atWarByNation[NATION_SLOTS])
{
    for (int city = 0; city < MAJOR_CITY_COUNT; ++city) {
        distances[city] = 500;
    }
    for (int nation = 0; nation < NATION_SLOTS; ++nation) {
        atWarByNation[nation] = 0;
    }
}

std::string ExpectedNearestEnemyNotice(bool shortDistance, int direction = 2)
{
    static const char shortSource[] =
        "As this map will show, the nearest enemy city is the @NATIONALITY city of @CITYNAME, "
        "which lies a short distance to the @DIRECTION.\n";
    static const char longSource[] =
        "As this map will show, the nearest enemy city is the @NATIONALITY city of @CITYNAME, "
        "which lies a long distance to the @DIRECTION.\n";
    const auto name = Utf8FormatName::TryCreate(g_cityNames[1]);
    Require(name.has_value(), "G3E-14 CITYNAME fixture must convert through validated NameRecord metadata");
    const std::vector<Utf8FormatArgument> arguments = {
        Utf8FormatArgument::ListIndex(NAT_English),
        *name,
        Utf8FormatArgument::ListIndex(static_cast<std::size_t>(direction))
    };
    const std::string raw = ExpectedUtf8Fragment(shortDistance ? shortSource : longSource, arguments);
    return WrappedExpectedAtWidth(raw, 48);
}

std::string ExpectedNearestEnemyRouteLabel()
{
    static const char source[] = "Nearest Enemy City: @CITYNAME";
    const auto name = Utf8FormatName::TryCreate(g_cityNames[1]);
    Require(name.has_value(), "G3E-14 O39 CITYNAME fixture must convert through validated NameRecord metadata");
    const std::vector<Utf8FormatArgument> arguments = {*name};
    return ExpectedUtf8Fragment(source, arguments);
}

std::string LegacyNearestEnemyNotice(bool shortDistance)
{
    static const char shortSource[] =
        "As this map will show, the nearest enemy city is the @NATIONALITY city of @CITYNAME, "
        "which lies a short distance to the @DIRECTION.\n";
    static const char longSource[] =
        "As this map will show, the nearest enemy city is the @NATIONALITY city of @CITYNAME, "
        "which lies a long distance to the @DIRECTION.\n";
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(shortDistance ? shortSource : longSource,
                            NAT_English, g_cityNames[1], s_nearestEnemyDirection);
    WordWrap(48, 0);
    const std::string result(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return result;
}

std::string LegacyNearestEnemyRouteLabel()
{
    static const char source[] = "Nearest Enemy City: @CITYNAME";
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(source, g_cityNames[1]);
    const std::string result(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return result;
}

void VerifyNearestEnemyEffects(const std::string& expectedNotice, const std::string& expectedRoute)
{
    Require(s_nearestEnemyBoxes.size() == 1,
            "G3E-14 must show exactly one nearest-enemy governor notice box");
    Require(s_nearestEnemyBoxes[0].x == g_hudWidth / 12 &&
                s_nearestEnemyBoxes[0].y == g_hudHeight / 16 &&
                s_nearestEnemyBoxes[0].timeout == MESSAGE_BOX_NO_TIMEOUT &&
                s_nearestEnemyBoxes[0].text == expectedNotice,
            "O37/O38 notice must reach the original governor box at the original geometry and timeout");
    Require(s_animationCalls == 1 && s_lastAnimation == 1030,
            "the nearest-enemy map animation must play exactly once");
    Require(s_releaseSpeechCalls == 3,
            "the nearest-enemy notice must stop all three original governor dialog sounds exactly once");
    Require(s_nearestEnemyRoutes.size() == 1 &&
                s_nearestEnemyRoutes[0].fromCity == 0 &&
                s_nearestEnemyRoutes[0].toCity == 1 &&
                s_nearestEnemyRoutes[0].label == expectedRoute,
            "O39 must be passed as the exact unwrapped route label to the ShowCityRouteOnMap seam");
    Require(std::string(g_strBuffer) == expectedRoute,
            "the published O39 route label must be the final global buffer contents");
    Require(s_nearestEnemySleepCalls == 1 &&
                s_nearestEnemySleepMilliseconds == 500 &&
                s_nearestEnemyFlushCalls == 1,
            "the route overlay must retain its original wait and input flush exactly once");
    const std::vector<std::string> expectedEvents = {
        "map-animation", "box", "sound-release", "sound-release", "sound-release",
        "route", "sleep", "flush"
    };
    Require(s_nearestEnemyEvents == expectedEvents,
            "the map animation, notice box, sound cleanup, route label, wait and flush order changed");
    Require(s_nearestEnemyDirectionX == 35 && s_nearestEnemyDirectionY == 0,
            "O37/O38 direction must still come from the selected enemy city's original coordinate delta");
}

void TestNearestEnemyRussianBoundary(int distance, bool shortDistance)
{
    InitializeNearestEnemy();
    int distances[MAJOR_CITY_COUNT];
    unsigned char atWarByNation[NATION_SLOTS] = {};
    FillNearestEnemyInputs(distances, atWarByNation);
    distances[1] = distance;
    atWarByNation[NAT_English] = 1;

    const std::string notice = ExpectedNearestEnemyNotice(shortDistance);
    const std::string route = ExpectedNearestEnemyRouteLabel();
    int selectedCity = -2;
    int selectedDistance = -2;
    Require(GovernorTestRunNearestEnemyMap(0, distances, atWarByNation, 0,
                                           &selectedCity, &selectedDistance),
            "valid Russian G3E-14 candidate inside map reach must display the map notice");
    Require(selectedCity == 1 && selectedDistance == distance,
            "nearest-enemy selector must retain the selected enemy city and exact candidate distance");
    VerifyNearestEnemyEffects(notice, route);
    Require(notice.find("Мадрид") != std::string::npos &&
                notice.find("восток") != std::string::npos &&
                notice.find("англий") != std::string::npos,
            "O37/O38 must substitute the validated city name, English nationality and east direction");
    Require(s_fallbackDiagnostics == 0,
            "valid Russian O37/O38/O39 chains must publish without legacy fallback");
}

void TestNearestEnemyNoEnemy()
{
    InitializeNearestEnemy();
    int distances[MAJOR_CITY_COUNT];
    unsigned char atWarByNation[NATION_SLOTS] = {};
    FillNearestEnemyInputs(distances, atWarByNation);
    for (int city = 1; city < MAJOR_CITY_COUNT; ++city) distances[city] = 29;

    int selectedCity = -2;
    int selectedDistance = -2;
    Require(!GovernorTestRunNearestEnemyMap(0, distances, atWarByNation, 0,
                                            &selectedCity, &selectedDistance),
            "no enemy at war must not enter the nearest-enemy map display");
    Require(selectedCity == -1 && selectedDistance == ANY_DISTANCE,
            "no enemy must preserve the original -1 / ANY_DISTANCE selection result");
    Require(s_nearestEnemyEvents.empty() && s_nearestEnemyBoxes.empty() &&
                s_nearestEnemyRoutes.empty() && s_animationCalls == 0 && s_releaseSpeechCalls == 0,
            "no enemy must not play map animation, show a box, route, or stop dialog audio");
}

void TestNearestEnemyEqualDistanceTie()
{
    InitializeNearestEnemy();
    int distances[MAJOR_CITY_COUNT];
    unsigned char atWarByNation[NATION_SLOTS] = {};
    FillNearestEnemyInputs(distances, atWarByNation);
    distances[1] = 29;
    distances[2] = 29;
    atWarByNation[NAT_English] = 1;
    atWarByNation[NAT_French] = 1;
    g_cityStats[2].nation = NAT_French;
    g_cityStats[2].flags = CF_HasPort;
    g_cityStats[2].xPosLo = 100;
    g_cityStats[2].yPosLo = 135;
    const std::string notice = ExpectedNearestEnemyNotice(true);
    const std::string route = ExpectedNearestEnemyRouteLabel();

    int selectedCity = -2;
    int selectedDistance = -2;
    Require(GovernorTestRunNearestEnemyMap(0, distances, atWarByNation, 0,
                                           &selectedCity, &selectedDistance),
            "an eligible tied nearest enemy must display the map notice");
    Require(selectedCity == 1 && selectedDistance == 29,
            "equal-distance candidates must keep the first city in ascending source order");
    VerifyNearestEnemyEffects(notice, route);
    Require(s_nearestEnemyDirectionX == 35 && s_nearestEnemyDirectionY == 0,
            "the tie must retain the first city's direction as well as its index");
}

void TestNearestEnemyPortFlags()
{
    InitializeNearestEnemy();
    int distances[MAJOR_CITY_COUNT];
    unsigned char atWarByNation[NATION_SLOTS] = {};
    FillNearestEnemyInputs(distances, atWarByNation);
    for (int city = 1; city <= 3; ++city) distances[city] = 29;
    atWarByNation[NAT_English] = 1;
    atWarByNation[NAT_French] = 1;
    atWarByNation[NAT_Dutch] = 1;
    g_cityStats[1].flags = (eCityFlags)(CF_Invisible | CF_HasPort);
    g_cityStats[2].nation = NAT_French;
    g_cityStats[2].flags = (eCityFlags)(CF_NoHarbour | CF_HasPort);
    g_cityStats[3].nation = NAT_Dutch;
    g_cityStats[3].flags = CF_None; // A city with no harbour/port must not qualify.

    int selectedCity = -2;
    int selectedDistance = -2;
    Require(!GovernorTestRunNearestEnemyMap(0, distances, atWarByNation, 0,
                                            &selectedCity, &selectedDistance),
            "invisible, no-harbour and no-port cities must all be excluded");
    Require(selectedCity == -1 && selectedDistance == ANY_DISTANCE,
            "the audited city-visibility and harbour flags must still gate nearest-enemy selection");
    Require(s_nearestEnemyEvents.empty() && s_nearestEnemyRoutes.empty(),
            "filtered port candidates must not trigger route display side effects");
}

void TestNearestEnemyRankAndReachGates()
{
    InitializeNearestEnemy(LANGUAGE_RUSSIAN, false, R_Captain);
    int distances[MAJOR_CITY_COUNT];
    unsigned char atWarByNation[NATION_SLOTS] = {};
    FillNearestEnemyInputs(distances, atWarByNation);
    distances[1] = 29;
    atWarByNation[NAT_English] = 1;
    int selectedCity = -2;
    int selectedDistance = -2;
    Require(!GovernorTestRunNearestEnemyMap(0, distances, atWarByNation, 0,
                                            &selectedCity, &selectedDistance) &&
                selectedCity == 1 && selectedDistance == 29,
            "the nearest enemy selection must still be computed, but the original rank gate must suppress display");
    Require(s_nearestEnemyEvents.empty(),
            "rank below Letter of Marque must not play the map animation or display text");

    InitializeNearestEnemy();
    FillNearestEnemyInputs(distances, atWarByNation);
    distances[1] = 250;
    atWarByNation[NAT_English] = 1;
    selectedCity = -2;
    selectedDistance = -2;
    Require(!GovernorTestRunNearestEnemyMap(0, distances, atWarByNation, 0,
                                            &selectedCity, &selectedDistance) &&
                selectedCity == 1 && selectedDistance == 250,
            "a selected enemy exactly at map reach must remain excluded by the strict original boundary");
    Require(s_nearestEnemyEvents.empty(),
            "distance == map reach must not play the animation or display a route");
}

void TestNearestEnemyLegacy(int language, bool pirateDay)
{
    InitializeNearestEnemy(language, pirateDay);
    int distances[MAJOR_CITY_COUNT];
    unsigned char atWarByNation[NATION_SLOTS] = {};
    FillNearestEnemyInputs(distances, atWarByNation);
    distances[1] = 30;
    atWarByNation[NAT_English] = 1;
    const std::string expectedNotice = LegacyNearestEnemyNotice(false);
    const std::string expectedRoute = LegacyNearestEnemyRouteLabel();

    int selectedCity = -2;
    int selectedDistance = -2;
    Require(GovernorTestRunNearestEnemyMap(0, distances, atWarByNation, 0,
                                           &selectedCity, &selectedDistance),
            "legacy G3E-14 path must retain the existing nearest-enemy map display");
    Require(selectedCity == 1 && selectedDistance == 30,
            "legacy path must not alter nearest-enemy selection");
    VerifyNearestEnemyEffects(expectedNotice, expectedRoute);
    Require(s_fallbackDiagnostics == 0,
            "intentional non-Russian/Pirate-Day O37/O38/O39 legacy path must not report UTF-8 fallback");
}

void TestNearestEnemyNoticeFallback(int distance, bool shortDistance)
{
    InitializeNearestEnemy();
    int distances[MAJOR_CITY_COUNT];
    unsigned char atWarByNation[NATION_SLOTS] = {};
    FillNearestEnemyInputs(distances, atWarByNation);
    distances[1] = distance;
    atWarByNation[NAT_English] = 1;
    const std::string expectedNotice = LegacyNearestEnemyNotice(shortDistance);
    const std::string expectedRoute = ExpectedNearestEnemyRouteLabel();

    int selectedCity = -2;
    int selectedDistance = -2;
    Require(GovernorTestRunNearestEnemyMap(0, distances, atWarByNation, 1,
                                           &selectedCity, &selectedDistance),
            "O37/O38 format failure must not suppress the map route");
    Require(selectedCity == 1 && selectedDistance == distance,
            "notice formatting fallback must not change nearest-enemy selection");
    VerifyNearestEnemyEffects(expectedNotice, expectedRoute);
    Require(s_fallbackDiagnostics == 1,
            "notice failure must replay only its complete SetText/WordWrap chain exactly once");
}

void TestNearestEnemyRouteLabelFallback()
{
    InitializeNearestEnemy();
    int distances[MAJOR_CITY_COUNT];
    unsigned char atWarByNation[NATION_SLOTS] = {};
    FillNearestEnemyInputs(distances, atWarByNation);
    distances[1] = 30;
    atWarByNation[NAT_English] = 1;
    const std::string expectedNotice = ExpectedNearestEnemyNotice(false);
    const std::string expectedRoute = LegacyNearestEnemyRouteLabel();

    int selectedCity = -2;
    int selectedDistance = -2;
    Require(GovernorTestRunNearestEnemyMap(0, distances, atWarByNation, 2,
                                           &selectedCity, &selectedDistance),
            "O39 format failure must still pass a complete legacy route label to the map");
    Require(selectedCity == 1 && selectedDistance == 30,
            "route-label fallback must not alter nearest-enemy selection");
    VerifyNearestEnemyEffects(expectedNotice, expectedRoute);
    Require(s_fallbackDiagnostics == 1,
            "O39 failure must replay only its own single SetText operation");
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

void SetGovernorTokenListValue(const char* tokenName, int index, const char* value)
{
    TextVariable* variable = nullptr;
    for (unsigned int i = 0; i < g_textFormatter.m_variables.GetSize(); ++i) {
        TextVariable* candidate = g_textFormatter.m_variables.GetAt(i);
        if (candidate != nullptr && _stricmp(candidate->name.m_chars, tokenName) == 0) {
            variable = candidate;
            break;
        }
    }
    Require(variable != nullptr && variable->kind == TTK_LIST && variable->values != nullptr &&
                index >= 0 && static_cast<unsigned int>(index) < variable->values->GetSize(),
            std::string("the production text.ini list must contain token ") + tokenName);
    variable->values->SetAt(static_cast<unsigned int>(index), String(value));
    variable->valuesAreUtf8 = false;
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

    // The shipped game loads the original English text.ini from its assets.
    // These source-language token values are part of the string-table hash key;
    // the Russian text.ini fixture would otherwise hash localized words instead.
    SetGovernorTokenListValue("NATIONALITY", NAT_English, "English");
    SetGovernorTokenListValue("NATIONALITY", NAT_Indian, "Indian");
    SetGovernorTokenListValue("SHIPTYPE", ST_CoastalBarque, "Coastal Barque");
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
        a.screenFlash == b.screenFlash;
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
    srand(0x4A31);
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
    srand(0x5D15);
    const bool shown = GovernorTestRunBlockadeTraderOffer(
        0, 1, brig ? DIF_Adventurer : DIF_Journeyman, failure);
    const int nextRandom = rand();
    return CaptureBlockadeTraderSnapshot(shown, nextRandom);
}

void TestG3E15DifficultyBoundaries()
{
    InitializeBlockadeTraderFixture(NAT_English);
    for (int difficulty = 0; difficulty <= DIF_Swashbuckler; ++difficulty) {
        ConfigureBlockadeTraderWorld(NAT_English);
        srand(static_cast<unsigned int>(0x3100 + difficulty));
        const bool brig = difficulty >= DIF_Adventurer;
        Require(GovernorTestRunBlockadeTraderOffer(0, 1, difficulty, 0),
                "G3E-15 difficulty boundary must show its offer");
        const int expectedType = brig ? ST_Brig : g_ships[FLEET_SIZE].type;
        Require(g_ships[FLEET_SIZE].type == expectedType,
                "G3E-15 difficulty boundary must select Brig at Adventurer and trader below it");
        const BlockadeTraderSnapshot result = CaptureBlockadeTraderSnapshot(true, rand());
        VerifyGovernorOfferSuccess(result, brig);
    }
}

void TestG3E15RussianText()
{
    InitializeBlockadeTraderFixture(NAT_Indian);
    ConfigureBlockadeTraderWorld(NAT_Indian);
    srand(0x40);
    Require(GovernorTestRunBlockadeTraderOffer(0, 1, DIF_Adventurer, 0),
            "O40 Russian blockade offer must be shown");
    const std::string expectedBrig =
        "Я собираюсь послать бриг 'Альбатрос' для блокады порта Сан-Хуан. Возможно, вы захотите "
        "последовать за ним, чтобы перехватить несколько индейских призов!\n";
    const std::string expectedBrigWrapped = WrappedOfferExpected(expectedBrig);
    Require(s_messageBoxText == expectedBrigWrapped,
            "O40 Russian text mismatch. Expected [" + expectedBrigWrapped + "] actual [" + s_messageBoxText + "]");

    bool foundCoastalBarque = false;
    for (unsigned int seed = 0; seed < 256 && !foundCoastalBarque; ++seed) {
        ConfigureBlockadeTraderWorld(NAT_English);
        srand(seed);
        Require(GovernorTestRunBlockadeTraderOffer(0, 1, DIF_Journeyman, 0),
                "O41 Russian trader sighting must be shown");
        if (g_ships[FLEET_SIZE].type == ST_CoastalBarque) {
            foundCoastalBarque = true;
            const std::string expectedTrader =
                "Оказалось, что превосходный английский каботажный барк видели сегодня утром "
                "плывущим в этом направлении!\n";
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
        srand(seed);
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

const char kGovernorPeaceMissionPrefix[] =
    "The King has ordered me to dispatch an offer of peace to the @NATIONALITY city of @CITYNAME.";
const char kGovernorUltimatumPrefix[] =
    "The King has ordered me to dispatch an ultimatum to the @NATIONALITY city of @CITYNAME which will surely lead to war with @NATION.";
const char kGovernorPeaceMissionShip[] =
    " The offer will be carried by the @SHIPTYPE '@SHIPNAME'.";
const char kGovernorUltimatumShip[] =
    " The ultimatum will be carried by the @SHIPTYPE '@SHIPNAME'.";
const char kGovernorMissionArrival[] =
    " Please insure that this vessel arrives safely at it's destination.\n";
const char kGovernorMissionChoices[] =
    " I will escort it personally.\n I doubt an escort is necessary.\n";

std::string ExpectedGovernorDiplomaticMissionUtf8(bool peaceProposal)
{
    const auto cityName = Utf8FormatName::TryCreate(g_cityNames[1]);
    const auto shipName = Utf8FormatName::TryCreate(g_sTmpShipName);
    Require(cityName.has_value() && shipName.has_value(),
            "O77-O82 fixture names must pass Utf8FormatName::TryCreate");
    std::string expected;
    if (peaceProposal) {
        AppendExpectedUtf8(expected, kGovernorPeaceMissionPrefix,
                           {Utf8FormatArgument::ListIndex(NAT_English), *cityName});
        AppendExpectedUtf8(expected, kGovernorPeaceMissionShip,
                           {Utf8FormatArgument::ListIndex(ST_MailRunner), *shipName});
    } else {
        AppendExpectedUtf8(expected, kGovernorUltimatumPrefix,
                           {Utf8FormatArgument::ListIndex(NAT_English), *cityName,
                            Utf8FormatArgument::ListIndex(NAT_English)});
        AppendExpectedUtf8(expected, kGovernorUltimatumShip,
                           {Utf8FormatArgument::ListIndex(ST_MailRunner), *shipName});
    }
    AppendExpectedUtf8(expected, kGovernorMissionArrival, {});
    AppendExpectedUtf8(expected, kGovernorMissionChoices, {});
    return WrappedExpectedAtWidth(expected, 58);
}

std::string ExpectedGovernorDiplomaticMissionLegacy(bool peaceProposal)
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    if (peaceProposal) {
        g_textFormatter.SetText(kGovernorPeaceMissionPrefix, NAT_English, g_cityNames[1]);
        g_textFormatter.AppendText(kGovernorPeaceMissionShip, ST_MailRunner, g_sTmpShipName);
    } else {
        g_textFormatter.SetText(kGovernorUltimatumPrefix, NAT_English, g_cityNames[1], NAT_English);
        g_textFormatter.AppendText(kGovernorUltimatumShip, ST_MailRunner, g_sTmpShipName);
    }
    g_textFormatter.AppendText(kGovernorMissionArrival);
    g_textFormatter.AppendText(kGovernorMissionChoices);
    WordWrap(58, 0);
    const std::string expected(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return expected;
}

void InitializeGovernorOpening(bool ordinary, int lostCityCount, bool married,
                               int language, bool pirateDay);

void InitializeGovernorDiplomaticMissionFixture(int language, bool pirateDay)
{
    InitializeGovernorOpening(true, 0, false, language, pirateDay);
    g_cityNames[1] = g_playerName;
    g_shipTypes[ST_MailRunner].size = 50;
    g_shipTypes[ST_MailRunner].type = SR_Merchant;
    g_shipTypes[ST_MailRunner].maxCrew = 80;
    g_shipTypes[ST_MailRunner].maxCannons = 20;
    g_shipTypes[ST_MailRunner].maxCargo = 200;
    g_strBuffer[0] = '\0';
}

void TestGovernorDiplomaticMissionRussian(bool peaceProposal)
{
    InitializeGovernorDiplomaticMissionFixture(LANGUAGE_RUSSIAN, false);
    const int detailedType = GovernorTestBuildDiplomaticMissionText(peaceProposal ? 1 : 0, 0);
    const int expectedType = peaceProposal ? MT_DeliverPeaceProposal : MT_DeliverUltimatum;
    const std::string expected = ExpectedGovernorDiplomaticMissionUtf8(peaceProposal);
    Require(detailedType == expectedType,
            "O77-O82 must assign the selected diplomatic detailedType exactly once");
    Require(std::string(g_strBuffer) == expected,
            "O77-O82 Russian Modern output must match the independently formatted typed fragments");
    Require(Utf8Text::IsValid(g_strBuffer),
            "O77-O82 Russian Modern publication must remain valid UTF-8");
    Require(GovernorTestDiplomaticMissionLegacyReplayCalls() == 0 &&
            GovernorTestDiplomaticMissionSpawnCalls() == 1 && s_fallbackDiagnostics == 0,
            "O77-O82 Russian Modern success must use one ship-name lookup without legacy replay");
}

void TestGovernorDiplomaticMissionLegacy(bool peaceProposal, bool pirateDay)
{
    InitializeGovernorDiplomaticMissionFixture(
        pirateDay ? LANGUAGE_RUSSIAN : LANGUAGE_ENGLISH_US, pirateDay);
    const int detailedType = GovernorTestBuildDiplomaticMissionText(peaceProposal ? 1 : 0, 0);
    const int expectedType = peaceProposal ? MT_DeliverPeaceProposal : MT_DeliverUltimatum;
    Require(detailedType == expectedType,
            "O77-O82 legacy mode must preserve the selected mission detailedType");
    Require(std::string(g_strBuffer) == ExpectedGovernorDiplomaticMissionLegacy(peaceProposal),
            "O77-O82 non-Russian/Pirate Day must preserve the exact legacy fragment order and wrap");
    Require(GovernorTestDiplomaticMissionLegacyReplayCalls() == 0 &&
            GovernorTestDiplomaticMissionSpawnCalls() == 1 && s_fallbackDiagnostics == 0,
            "O77-O82 non-Russian/Pirate Day must use direct legacy formatting and one ship-name lookup");
}

void TestGovernorDiplomaticMissionFallback(bool peaceProposal, int failure)
{
    InitializeGovernorDiplomaticMissionFixture(LANGUAGE_RUSSIAN, false);
    const int detailedType = GovernorTestBuildDiplomaticMissionText(peaceProposal ? 1 : 0, failure);
    const int expectedType = peaceProposal ? MT_DeliverPeaceProposal : MT_DeliverUltimatum;
    Require(detailedType == expectedType,
            "O77-O82 formatter fallback must not change the selected mission type");
    Require(std::string(g_strBuffer) == ExpectedGovernorDiplomaticMissionLegacy(peaceProposal),
            "O77-O82 failure must replay the complete original legacy chain without partial UTF-8");
    Require(GovernorTestDiplomaticMissionLegacyReplayCalls() == 4 &&
            GovernorTestDiplomaticMissionSpawnCalls() == 1 && s_fallbackDiagnostics == 1,
            "O77-O82 failure must replay four text-only operations without repeating ship-name lookup");
}

std::string DescribeBlockadeTraderDifference(const BlockadeTraderSnapshot& a,
                                               const BlockadeTraderSnapshot& b)
{
    std::string differences;
#define CHECK_BLOCKADE_FIELD(field) \
    if (a.field != b.field) { \
        if (!differences.empty()) differences += ", "; \
        differences += #field; \
        differences += " [" + std::to_string(a.field) + "] vs [" + std::to_string(b.field) + "]"; \
    }
    CHECK_BLOCKADE_FIELD(shown)
    CHECK_BLOCKADE_FIELD(nextRandom)
    CHECK_BLOCKADE_FIELD(shipCount)
    CHECK_BLOCKADE_FIELD(shipType)
    CHECK_BLOCKADE_FIELD(shipNation)
    CHECK_BLOCKADE_FIELD(shipDestination)
    CHECK_BLOCKADE_FIELD(shipStartingCity)
    CHECK_BLOCKADE_FIELD(shipFlags)
    CHECK_BLOCKADE_FIELD(shipCareer)
    CHECK_BLOCKADE_FIELD(shipManeuverability)
    CHECK_BLOCKADE_FIELD(shipNameIndex)
    CHECK_BLOCKADE_FIELD(shipCrew)
    CHECK_BLOCKADE_FIELD(shipCannons)
    CHECK_BLOCKADE_FIELD(shipGold)
    CHECK_BLOCKADE_FIELD(shipSpice)
    CHECK_BLOCKADE_FIELD(shipLuxuries)
    CHECK_BLOCKADE_FIELD(shipX)
    CHECK_BLOCKADE_FIELD(shipY)
    CHECK_BLOCKADE_FIELD(moveCalls)
    CHECK_BLOCKADE_FIELD(moveWithPassingTime)
    CHECK_BLOCKADE_FIELD(moveWithoutPassingTime)
    CHECK_BLOCKADE_FIELD(lastMovedShip)
    CHECK_BLOCKADE_FIELD(pictureCalls)
    CHECK_BLOCKADE_FIELD(picture)
    CHECK_BLOCKADE_FIELD(pictureNation)
    CHECK_BLOCKADE_FIELD(animations)
    CHECK_BLOCKADE_FIELD(boxes)
    CHECK_BLOCKADE_FIELD(boxX)
    CHECK_BLOCKADE_FIELD(boxY)
    CHECK_BLOCKADE_FIELD(boxTimeout)
    CHECK_BLOCKADE_FIELD(speechReleases)
    CHECK_BLOCKADE_FIELD(cityLastShipTick)
    CHECK_BLOCKADE_FIELD(gameFlags)
    CHECK_BLOCKADE_FIELD(highlightMask)
    CHECK_BLOCKADE_FIELD(screenFlash)
#undef CHECK_BLOCKADE_FIELD
    return differences;
}

void TestG3E15FallbackParity(bool brig)
{
    InitializeBlockadeTraderFixture(brig ? NAT_Indian : NAT_English);
    const BlockadeTraderSnapshot baseline = RunBlockadeTraderSnapshot(brig, 0);
    const BlockadeTraderSnapshot failed = RunBlockadeTraderSnapshot(brig, brig ? 1 : 2);
    Require(SameBlockadeTraderEffects(baseline, failed),
            "G3E-15 fallback state mismatch: " + DescribeBlockadeTraderDifference(baseline, failed));
    const std::string expectedFallbackMessage =
        brig ? LegacyBlockadeTextExpected() : LegacyTraderSightingExpected();
    Require(failed.message == expectedFallbackMessage,
            "G3E-15 fallback must replay the exact legacy SetText and WordWrap result");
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

int GovernorPackage3ECaptureEstateBox(int x, int y, unsigned int timeoutMs, const char* text)
{
    ++s_messageBoxCalls;
    s_messageBoxText = text != nullptr ? text : "";
    if (s_captureEstateEvents) s_estateEvents.push_back("box");
    s_estateBoxes.push_back({
        x, y, timeoutMs, text != nullptr ? text : "",
        g_cities[0].playerEstate,
        g_player.favorWithNations[NAT_Spanish],
        g_pendingScreenFlash
    });
    return 0;
}

int GovernorPackage3ECaptureBlockadeTraderBox(int x, int y, unsigned int timeoutMs, const char* text)
{
    ++s_messageBoxCalls;
    s_lastBoxX = x;
    s_lastBoxY = y;
    s_lastBoxTimeout = timeoutMs;
    s_messageBoxText = text != nullptr ? text : "";
    return 0;
}

int GovernorPackage3ECaptureSuitorBox(int x, int y, unsigned int timeoutMs, const char* text, int choice)
{
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("box");
    s_fianceBoxes.push_back({x, y, timeoutMs, text != nullptr ? text : ""});
    return choice;
}

int GovernorPackage3ECaptureNearestEnemyBox(int x, int y, unsigned int timeoutMs, const char* text)
{
    s_nearestEnemyBoxes.push_back({x, y, timeoutMs, text != nullptr ? text : ""});
    s_nearestEnemyEvents.emplace_back("box");
    return 0;
}

void GovernorPackage3ECaptureCityRoute(const char* label, int fromCity, int toCity)
{
    s_nearestEnemyRoutes.push_back({label != nullptr ? label : "", fromCity, toCity});
    s_nearestEnemyEvents.emplace_back("route");
}

void GovernorPackage3ERecordNearestEnemySleep(int milliseconds)
{
    ++s_nearestEnemySleepCalls;
    s_nearestEnemySleepMilliseconds = milliseconds;
    s_nearestEnemyEvents.emplace_back("sleep");
}

void GovernorPackage3ERecordNearestEnemyFlushInput()
{
    ++s_nearestEnemyFlushCalls;
    s_nearestEnemyEvents.emplace_back("flush");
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
    if (s_captureGovernorPledgeTrace) {
        s_governorOpeningEvents.emplace_back("redress");
    }
}

void PlayTownSceneAnimation(int animation)
{
    ++s_animationCalls;
    s_lastAnimation = animation;
    if (s_captureGovernorOpeningEvents) {
        s_governorOpeningAnimations.push_back(animation);
        s_governorOpeningEvents.emplace_back(std::string("animation:") + std::to_string(animation));
    }
    if (s_captureEstateEvents) s_estateEvents.push_back("animation");
    if (s_captureNearestEnemyEvents && animation == 1030) {
        s_nearestEnemyEvents.emplace_back("map-animation");
    }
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
    if (s_captureGovernorOpeningEvents) s_governorOpeningEvents.emplace_back("release-sound");
    if (s_captureEstateEvents) s_estateEvents.push_back("sound-release");
    if (s_captureFianceEvents) s_fianceEvents.emplace_back("release");
    if (s_captureNearestEnemyEvents) s_nearestEnemyEvents.emplace_back("sound-release");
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
    s_fencingDuelPlayerCrew = playerCrew;
    s_fencingDuelPlayerLevel = playerLevel;
    s_fencingDuelOpponentCrew = opponentCrew;
    s_fencingDuelOpponentLevel = opponentLevel;
    s_fencingDuelVillain = static_cast<int>(villain);
    s_fencingDuelPirateCaptain = pirateCaptain;
    s_fencingDuelOutcomePointerPresent = pOutcome != nullptr;
    s_fencingDuelTavernInterfaceNull = tavernInterface == nullptr;
    s_fencingDuelOptionsNull = options == nullptr;
    pOutcome->wonLost = static_cast<decltype(pOutcome->wonLost)>(s_suitorDuelResult);
    return pOutcome;
}


void TavernSceneCaptureMessageBox()
{
    if (s_captureGovernorOpeningEvents) ++s_governorOpeningUnexpectedExternalCalls;
}

int TavernSceneNextMessageBoxResult()
{
    if (s_captureGovernorOpeningEvents) ++s_governorOpeningUnexpectedExternalCalls;
    return 0;
}

void ForgetSound2D(Sound2D** handle)
{
    if (s_captureGovernorOpeningEvents) {
        ++s_governorOpeningForgetCalls;
        s_governorOpeningEvents.emplace_back("forget-sound");
    }
    if (handle != nullptr) {
        *handle = nullptr;
    }
}

void StartMansionSounds(int, int, bool)
{
    if (s_captureGovernorOpeningEvents) {
        ++s_governorOpeningStartMansionCalls;
        s_governorOpeningEvents.emplace_back("start-mansion-sounds");
    }
}

void StopMansionSounds(bool stopMusic)
{
    if (s_captureGovernorOpeningEvents) {
        ++s_governorOpeningStopMansionCalls;
        s_governorOpeningEvents.emplace_back(stopMusic ? "stop-mansion-sounds:music" : "stop-mansion-sounds");
    }
}

int SetTownSceneText(const char*, int)
{
    if (s_captureGovernorOpeningEvents) s_governorOpeningEvents.emplace_back("set-scene-text");
    return 0;
}

void BeginTownScene(int, int)
{
    if (s_captureGovernorOpeningEvents) {
        ++s_governorOpeningBeginSceneCalls;
        s_governorOpeningEvents.emplace_back("begin-scene");
    }
}

void EndTownScene()
{
    if (s_captureGovernorOpeningEvents) {
        ++s_governorOpeningEndSceneCalls;
        s_governorOpeningEvents.emplace_back("end-scene");
    }
}

int GiveMapPiece(eMapQuestType questType, int xPosLo, int yPosLo, int mode, bool bPlayMusic)
{
    if (s_captureGovernorOpeningEvents) {
        s_governorOpeningMapPieces.push_back({
            static_cast<int>(questType), xPosLo, yPosLo, mode, bPlayMusic, g_logEventCount
        });
        s_governorOpeningEvents.emplace_back("give-map-piece");
    }
    // This is an observation stub at the external map UI boundary. The production
    // Governor branch is real; this test asserts exactly one request and its args.
    return 0;
}


void SpeakToPirateCaptain(int) { ++s_governorOpeningUnexpectedExternalCalls; }
void SpeakToMayor(int) { ++s_governorOpeningUnexpectedExternalCalls; }
void SpeakToAbbot(int) { ++s_governorOpeningUnexpectedExternalCalls; }
void SpeakToIndianChief(int) { ++s_governorOpeningUnexpectedExternalCalls; }
int ReceiveGiftFromDaughter(int, int) {
    ++s_governorOpeningUnexpectedExternalCalls;
    return 0;
}

void ShowShipRouteOnMap(const char*, int, int) {
    ++s_governorOpeningUnexpectedExternalCalls;
}
int CreateMendozaQuest(int) {
    ++s_governorOpeningUnexpectedExternalCalls;
    return -1;
}
int DescribeNearbyDeliveryMission(int, int, int) {
    ++s_governorOpeningUnexpectedExternalCalls;
    return 0;
}
int Dance(int, BOOL, int) {
    ++s_governorOpeningUnexpectedExternalCalls;
    return 0;
}
void PlayWeddingScene(int, SceneModel*, SceneModel*)
{
    if (s_captureGovernorProposalWedding) {
        ++s_governorOpeningWeddingSceneCalls;
        s_governorOpeningWeddingSceneText = g_strBuffer;
        s_governorOpeningEvents.emplace_back("play-wedding-scene");
        return;
    }
    ++s_governorOpeningUnexpectedExternalCalls;
}

void SceneModel::ClearLitNode(NiNode*) {
    ++s_governorOpeningUnexpectedExternalCalls;
}
void SceneModel::SetLitNode(NiNode*) {
    ++s_governorOpeningUnexpectedExternalCalls;
}

bool EnsureUtf8NamesInitialized() { return false; }
const Utf8NamesCodec::Names& GetUtf8Names() {
    static const Utf8NamesCodec::Names emptyNames{};
    return emptyNames;
}

int GovernorPackage3ECaptureMessageBox(int x, int y, unsigned int timeoutMs, const char* text)
{
    ++s_messageBoxCalls;
    s_lastBoxX = x;
    s_lastBoxY = y;
    s_lastBoxTimeout = timeoutMs;
    s_messageBoxText = text != nullptr ? text : "";
    if (s_captureGovernorOpeningEvents) {
        s_governorOpeningBoxes.push_back({
            x, y, timeoutMs, s_messageBoxText, g_pendingScreenFlash,
            g_cities[0].romanceProgress, g_cities[0].playerFavor,
            g_cities[0].totalDanceScore, g_logEventCount,
            static_cast<int>(g_player.nLostCitiesFound), g_gameFlags
        });
        s_governorOpeningEvents.emplace_back("message-box");
    }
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

int GetDirectionFromVector(int x, int y)
{
    s_nearestEnemyDirectionX = x;
    s_nearestEnemyDirectionY = y;
    return s_nearestEnemyDirection;
}


namespace {


enum GovernorOpeningFailure {
    OPEN_FAIL_NONE = 0,
    OPEN_FAIL_O01 = 1,
    OPEN_FAIL_C01_FIRST = 2,
    OPEN_FAIL_C01_MIDDLE = 3,
    OPEN_FAIL_C01_LAST = 4,
    OPEN_FAIL_O05 = 5,
    OPEN_FAIL_O06 = 6,
};

struct GovernorOpeningRun {
    std::vector<GovernorOpeningBoxCall> boxes;
    std::vector<std::string> events;
    std::vector<int> animations;
    std::vector<GovernorOpeningMapPieceCall> mapPieces;
    int messageBoxes = 0;
    int animationCalls = 0;
    int releaseCalls = 0;
    int forgetCalls = 0;
    int startMansionCalls = 0;
    int stopMansionCalls = 0;
    int beginSceneCalls = 0;
    int endSceneCalls = 0;
    int fallbackDiagnostics = 0;
    int failOperation = OPEN_FAIL_NONE;
    int unexpectedExternalCalls = 0;
    int redressCalls = 0;
    int messagePictureCalls = 0;
    int logCount = 0;
    int eventType = 0;
    int eventArg1 = 0;
    int eventArg2 = 0;
    int eventArg3 = 0;
    int romance = 0;
    int playerFavor = 0;
    int danceScore = 0;
    int nationalFavor = 0;
    int lostCities = 0;
    unsigned int gameFlags = 0;
    float pendingFlash = 0.0f;
    std::string summaryBuffer;
    std::string rawSummaryBuffer;
    int summaryBoxCount = 0;
    int summaryWrapCount = 0;
};

void InitializeGovernorOpening(bool ordinary, int lostCityCount = 0, bool married = false,
                               int language = LANGUAGE_RUSSIAN, bool pirateDay = false)
{
    Package3AResetGameState();
    Initialize(NAT_Spanish, R_Captain);
    Package3ASetPlayerNames();
    g_cityStats[0].nation = NAT_Spanish;
    g_cityStats[0].type = CT_EnglishCity;
    g_cityStats[0].xPosLo = 17;
    g_cityStats[0].yPosLo = 19;
    g_cities[0].romanceProgress = ordinary ? RP_None : RP_Rescued;
    g_player.nLostCitiesFound = static_cast<decltype(g_player.nLostCitiesFound)>(lostCityCount);
    g_gameFlags = married ? GF_Married : 0;
    g_bWeddingMusicPlaying = 0;
    g_sceneEndsBoxWait = 0;
    g_hudWidth = 640;
    g_hudHeight = 480;
    g_textFormatter.m_language = language;
    g_bTalkLikeAPirateDay = pirateDay;
    g_pendingScreenFlash = 0.0f;
}

GovernorOpeningRun RunGovernorOpening(bool ordinary, int lostCityCount = 0, bool married = false,
                                      int language = LANGUAGE_RUSSIAN, bool pirateDay = false,
                                      int failOperation = OPEN_FAIL_NONE)
{
    InitializeGovernorOpening(ordinary, lostCityCount, married, language, pirateDay);
    s_captureGovernorOpeningEvents = true;
    Require(GovernorTestRunSpeakToLeader(0, failOperation, ordinary),
            "the production SpeakToLeader entry point must be invoked");
    s_captureGovernorOpeningEvents = false;

    GovernorOpeningRun result;
    result.boxes = s_governorOpeningBoxes;
    result.events = s_governorOpeningEvents;
    result.animations = s_governorOpeningAnimations;
    result.mapPieces = s_governorOpeningMapPieces;
    result.messageBoxes = s_messageBoxCalls;
    result.animationCalls = s_animationCalls;
    result.releaseCalls = s_releaseSpeechCalls;
    result.forgetCalls = s_governorOpeningForgetCalls;
    result.startMansionCalls = s_governorOpeningStartMansionCalls;
    result.stopMansionCalls = s_governorOpeningStopMansionCalls;
    result.beginSceneCalls = s_governorOpeningBeginSceneCalls;
    result.endSceneCalls = s_governorOpeningEndSceneCalls;
    result.fallbackDiagnostics = s_fallbackDiagnostics;
    result.failOperation = failOperation;
    result.unexpectedExternalCalls = s_governorOpeningUnexpectedExternalCalls;
    result.redressCalls = s_redressCalls;
    result.messagePictureCalls = s_messagePictureCalls;
    result.logCount = g_logEventCount;
    if (g_logEventCount > 0) {
        result.eventType = g_eventLog[0].type;
        result.eventArg1 = g_eventLog[0].arg1;
        result.eventArg2 = g_eventLog[0].arg2;
        result.eventArg3 = g_eventLog[0].arg3;
    }
    result.romance = g_cities[0].romanceProgress;
    result.playerFavor = g_cities[0].playerFavor;
    result.danceScore = g_cities[0].totalDanceScore;
    result.nationalFavor = g_player.favorWithNations[NAT_Spanish];
    result.lostCities = static_cast<int>(g_player.nLostCitiesFound);
    result.gameFlags = g_gameFlags;
    result.pendingFlash = g_pendingScreenFlash;
    return result;
}


struct GovernorPledgeRun {
    std::vector<GovernorOpeningBoxCall> boxes;
    std::vector<std::string> events;
    std::vector<int> animations;
    int messageBoxes = 0;
    int animationCalls = 0;
    int releaseCalls = 0;
    int redressCalls = 0;
    int redressCity = -1;
    int redressNation = 0;
    int fallbackDiagnostics = 0;
    int allegiance = 0;
    int spanishRank = 0;
    int spanishFavor = 0;
    int townFavor = 0;
    std::string pledgeBuffer;
    int pledgeBoxIndex = -1;
    int pledgeBoxCount = 0;
    int wrapCount = 0;
    int legacyReplayCalls = 0;
    int directLegacySetCalls = 0;
};

const char kGovernorPledgeSource[] =
    "@RANK @PCNAME, your deeds have not gone unnoticed at court. Would you swear your "
    "allegiance to the @NATIONALITY crown?\n I would be honored.\n Perhaps another time.\n";

void InitializeGovernorPledge(int language, bool pirateDay, bool fixEnabled,
                              int spanishRank, int spanishFavor,
                              int englishRank, int englishFavor,
                              int initialAllegiance, bool atWar)
{
    InitializeGovernorOpening(true, 0, false, language, pirateDay);
    std::memset(g_warPeace, 0, sizeof(g_warPeace));
    std::fill(g_fixEnabled, g_fixEnabled + FIX_COUNT, false);
    g_fixEnabled[FIX_AllegiancePledge] = fixEnabled;
    g_promotionDifficulty = 1;
    g_bNoGovernorDiscount = false;
    g_difficulty = DIF_Adventurer;
    g_cityStats[0].nation = static_cast<eNation>(NAT_Spanish);
    g_cityStats[0].flags = static_cast<eCityFlags>(CF_DeclinedMarriage | CF_DaughterCameThisVisit);
    g_cities[0].playerFavor = 5;
    g_cities[0].playerEstate = 0;
    g_player.promotions[NAT_Spanish] = static_cast<short>(spanishRank);
    g_player.favorWithNations[NAT_Spanish] = static_cast<short>(spanishFavor);
    g_player.promotions[NAT_English] = static_cast<short>(englishRank);
    g_player.favorWithNations[NAT_English] = static_cast<short>(englishFavor);
    g_player.allegiance = static_cast<eNation>(initialAllegiance);
    if (atWar) {
        g_warPeace[NAT_Spanish * NATION_SLOTS + NAT_English] = WP_War;
        g_warPeace[NAT_English * NATION_SLOTS + NAT_Spanish] = WP_War;
    }
}

GovernorPledgeRun RunGovernorPledge(int language, bool pirateDay, int choice,
                                    bool fixEnabled = true, int failure = 0,
                                    int spanishRank = R_Duke, int spanishFavor = 45,
                                    int englishRank = R_None, int englishFavor = 0,
                                    int initialAllegiance = NAT_Dutch, bool atWar = false,
                                    bool equalAllCrowns = false)
{
    InitializeGovernorPledge(language, pirateDay, fixEnabled, spanishRank, spanishFavor,
                             englishRank, englishFavor, initialAllegiance, atWar);
    if (equalAllCrowns) {
        // Test the production gate when every other crown is exactly equal in rank and favour.
        // Disabling the town discount prevents any pre-pledge promotion from changing the fixture.
        g_bNoGovernorDiscount = true;
        for (int nation = NAT_Spanish; nation <= NAT_Dutch; ++nation) {
            g_player.promotions[nation] = static_cast<short>(R_Duke);
            g_player.favorWithNations[nation] = 50;
        }
    }
    s_captureGovernorOpeningEvents = true;
    s_captureGovernorPledgeTrace = true;
    Require(GovernorTestRunSpeakToLeaderPledge(0, choice, failure),
            "the O36 scenario must execute the real SpeakToLeader production path");
    s_captureGovernorPledgeTrace = false;
    s_captureGovernorOpeningEvents = false;

    GovernorPledgeRun run;
    run.boxes = s_governorOpeningBoxes;
    run.events = s_governorOpeningEvents;
    run.animations = s_governorOpeningAnimations;
    run.messageBoxes = s_messageBoxCalls;
    run.animationCalls = s_animationCalls;
    run.releaseCalls = s_releaseSpeechCalls;
    run.redressCalls = s_redressCalls;
    run.redressCity = s_lastRedressCity;
    run.redressNation = s_lastRedressNation;
    run.fallbackDiagnostics = s_fallbackDiagnostics;
    run.allegiance = g_player.allegiance;
    run.spanishRank = g_player.promotions[NAT_Spanish];
    run.spanishFavor = g_player.favorWithNations[NAT_Spanish];
    run.townFavor = g_cities[0].playerFavor;
    run.pledgeBuffer = GovernorTestPledgeBuffer();
    if (!run.pledgeBuffer.empty()) {
        for (std::size_t i = 0; i < run.boxes.size(); ++i) {
            if (run.boxes[i].text == run.pledgeBuffer) {
                run.pledgeBoxIndex = static_cast<int>(i);
                break;
            }
        }
        Require(run.pledgeBoxIndex >= 0,
                "the pledge text must identify its captured message-box slot");
    }
    run.pledgeBoxCount = GovernorTestPledgeBoxCount();
    run.wrapCount = GovernorTestPledgeWrapCount();
    run.legacyReplayCalls = GovernorTestPledgeLegacyReplayCalls();
    run.directLegacySetCalls = GovernorTestPledgeDirectLegacySetCalls();
    return run;
}

std::string LegacyGovernorPledgeWrappedExpected(int rank, const NameRecord& name, int nationality)
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(kGovernorPledgeSource, rank, name, nationality);
    WordWrap(48, 0);
    const std::string wrapped(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return wrapped;
}

std::string RussianGovernorPledgeWrappedExpected(int rank, const NameRecord& name, int nationality)
{
    const std::optional<Utf8FormatArgument> utf8Name = Utf8FormatName::TryCreate(name);
    Require(utf8Name.has_value(), "the O36 player NameRecord must pass Utf8FormatName::TryCreate");
    const std::string raw = ExpectedUtf8Fragment(
        kGovernorPledgeSource,
        {Utf8FormatArgument::ListIndex(static_cast<std::size_t>(rank)),
         *utf8Name,
         Utf8FormatArgument::ListIndex(static_cast<std::size_t>(nationality))});
    return WrappedExpected(raw);
}

void VerifyGovernorPledgeBox(const GovernorPledgeRun& run, const std::string& expected,
                             bool accepted, int initialAllegiance)
{
    Require(run.pledgeBoxCount == 1 && run.wrapCount == 1,
            "an eligible O36 must wrap and show exactly one pledge message");
    Require(run.pledgeBuffer == expected,
            "the complete O36 text at the real Governor box must match its expected wrapped form");
    const auto box = std::find_if(run.boxes.begin(), run.boxes.end(),
        [&expected](const GovernorOpeningBoxCall& call) { return call.text == expected; });
    Require(box != run.boxes.end(),
            "the pledge text must reach the production-linked Governor message-box capture");
    const std::size_t boxIndex = static_cast<std::size_t>(box - run.boxes.begin());
    Require(box->x == g_hudWidth / 12 && box->y == g_hudHeight / 16 &&
            box->timeout == MESSAGE_BOX_NO_TIMEOUT && box->flash == -0.5f,
            "O36 must preserve its original coordinates, no-timeout and screen flash");

    std::size_t seenBoxes = 0;
    std::size_t pledgeEvent = run.events.size();
    for (std::size_t i = 0; i < run.events.size(); ++i) {
        if (run.events[i] == "message-box") {
            if (seenBoxes == boxIndex) {
                pledgeEvent = i;
                break;
            }
            ++seenBoxes;
        }
    }
    Require(pledgeEvent > 0 && pledgeEvent < run.events.size(),
            "the pledge box must have a matching position in the captured scene event trace");
    Require(run.events[pledgeEvent - 1] == "animation:1090",
            "the O36 peace animation must remain immediately before its message box");
    std::size_t next = pledgeEvent + 1;
    if (accepted) {
        Require(next < run.events.size() && run.events[next] == "redress",
                "accepting O36 must redress exactly once after the choice and before audio cleanup");
        ++next;
    }
    for (int i = 0; i < 3; ++i) {
        Require(next < run.events.size() && run.events[next] == "release-sound",
                "O36 must stop the three dialog sounds after the choice and optional redress");
        ++next;
    }
    Require(std::count(run.events.begin(), run.events.end(), "animation:1090") == 1,
            "the O36 peace animation must not be replayed");
    Require(run.allegiance == (accepted ? NAT_Spanish : initialAllegiance),
            "the pledge choice must update allegiance only on the accepted choice");
    if (accepted) {
        Require(run.redressCalls == 1 && run.redressCity == 0 && run.redressNation == -1,
                "accepting the pledge must redress the original city exactly once");
    } else {
        Require(run.redressCalls == 0,
                "declining the pledge must not redress the player");
    }
}

void RequireSameGovernorPledgeEffects(const GovernorPledgeRun& left,
                                      const GovernorPledgeRun& right)
{
    Require(left.events == right.events && left.animations == right.animations,
            "whole-message fallback must preserve the production scene/event ordering");
    Require(left.messageBoxes == right.messageBoxes && left.animationCalls == right.animationCalls &&
            left.releaseCalls == right.releaseCalls && left.redressCalls == right.redressCalls &&
            left.redressCity == right.redressCity && left.redressNation == right.redressNation &&
            left.allegiance == right.allegiance && left.spanishRank == right.spanishRank &&
            left.spanishFavor == right.spanishFavor && left.townFavor == right.townFavor,
            "whole-message fallback must not duplicate or suppress gameplay and presentation effects");
    Require(left.boxes.size() == right.boxes.size(),
            "whole-message fallback must preserve the number of Governor message boxes");
    Require(left.pledgeBoxIndex >= 0 && left.pledgeBoxIndex == right.pledgeBoxIndex,
            "whole-message fallback must keep the pledge at the same message-box position");
    for (std::size_t i = 0; i < left.boxes.size(); ++i) {
        Require(left.boxes[i].x == right.boxes[i].x && left.boxes[i].y == right.boxes[i].y &&
                left.boxes[i].timeout == right.boxes[i].timeout &&
                left.boxes[i].flash == right.boxes[i].flash,
                "whole-message fallback must preserve every message-box boundary");
        if (static_cast<int>(i) != left.pledgeBoxIndex) {
            Require(left.boxes[i].text == right.boxes[i].text,
                    "whole-message fallback must preserve non-pledge message-box text");
        }
    }
}

void TestGovernorO36RussianAccept()
{
    const GovernorPledgeRun run = RunGovernorPledge(LANGUAGE_RUSSIAN, false, 0);
    const std::string expected = RussianGovernorPledgeWrappedExpected(R_Duke, g_playerName, NAT_Spanish);
    VerifyGovernorPledgeBox(run, expected, true, NAT_Dutch);
    Require(run.fallbackDiagnostics == 0 && run.legacyReplayCalls == 0 &&
            run.directLegacySetCalls == 0,
            "successful Russian O36 must publish the typed UTF-8 chain without legacy replay");
}

void TestGovernorO36RussianDecline()
{
    const GovernorPledgeRun run = RunGovernorPledge(LANGUAGE_RUSSIAN, false, 1);
    const std::string expected = RussianGovernorPledgeWrappedExpected(R_Duke, g_playerName, NAT_Spanish);
    VerifyGovernorPledgeBox(run, expected, false, NAT_Dutch);
    Require(run.fallbackDiagnostics == 0 && run.legacyReplayCalls == 0 &&
            run.directLegacySetCalls == 0,
            "declining Russian O36 must still use the typed UTF-8 chain");
}

void TestGovernorO36LegacyLocale(int language, bool pirateDay)
{
    const GovernorPledgeRun run = RunGovernorPledge(language, pirateDay, 0);
    const std::string expected = LegacyGovernorPledgeWrappedExpected(R_Duke, g_playerName, NAT_Spanish);
    VerifyGovernorPledgeBox(run, expected, true, NAT_Dutch);
    Require(run.fallbackDiagnostics == 0 && run.legacyReplayCalls == 0 &&
            run.directLegacySetCalls == 1,
            "non-Russian and Pirate Day O36 must retain the direct synchronous legacy formatter route");
}

void TestGovernorO36Ineligible(const GovernorPledgeRun& run, int initialAllegiance)
{
    Require(run.pledgeBoxCount == 0 && run.wrapCount == 0 && run.pledgeBuffer.empty(),
            "an ineligible or feature-disabled O36 must not format, wrap or show a pledge box");
    Require(run.allegiance == initialAllegiance,
            "an ineligible O36 must not change the player's allegiance");
    Require(run.directLegacySetCalls == 0 && run.legacyReplayCalls == 0,
            "an ineligible O36 must not enter either formatter path");
}

void TestGovernorO36FeatureDisabled()
{
    TestGovernorO36Ineligible(
        RunGovernorPledge(LANGUAGE_RUSSIAN, false, 0, false), NAT_Dutch);
}

void TestGovernorO36CurrentAllegianceIneligible()
{
    TestGovernorO36Ineligible(
        RunGovernorPledge(LANGUAGE_RUSSIAN, false, 0, true, 0,
                          R_Duke, 45, R_None, 0, NAT_Spanish), NAT_Spanish);
}

void TestGovernorO36NoRankIneligible()
{
    TestGovernorO36Ineligible(
        RunGovernorPledge(LANGUAGE_RUSSIAN, false, 0, true, 0,
                          R_None, 0, R_None, 0, NAT_Dutch, true), NAT_Dutch);
}

void TestGovernorO36HigherRankIneligible()
{
    const GovernorPledgeRun run = RunGovernorPledge(
        LANGUAGE_RUSSIAN, false, 0, true, 0,
        R_Captain, 1, R_Duke, 0, NAT_Dutch);
    TestGovernorO36Ineligible(run, NAT_Dutch);
    Require(run.spanishRank == R_Major && run.redressCalls == 1,
            "the original pre-pledge promotion and redress must finish before the other crown's higher rank rejects O36");
}

void TestGovernorO36HigherFavorIneligible()
{
    const GovernorPledgeRun run = RunGovernorPledge(
        LANGUAGE_RUSSIAN, false, 0, true, 0,
        R_Captain, 1, R_Major, 2, NAT_Dutch);
    TestGovernorO36Ineligible(run, NAT_Dutch);
    Require(run.spanishRank == R_Major && run.redressCalls == 1,
            "after the original pre-pledge promotion, greater favor on an equal-rank crown must reject O36");
}

void TestGovernorO36WholeMessageFallback()
{
    const GovernorPledgeRun success = RunGovernorPledge(LANGUAGE_RUSSIAN, false, 0);
    const GovernorPledgeRun fallback = RunGovernorPledge(
        LANGUAGE_RUSSIAN, false, 0, true, 1);
    const std::string expectedLegacy =
        LegacyGovernorPledgeWrappedExpected(R_Duke, g_playerName, NAT_Spanish);
    VerifyGovernorPledgeBox(fallback, expectedLegacy, true, NAT_Dutch);
    Require(fallback.fallbackDiagnostics == 1 && fallback.legacyReplayCalls == 1 &&
            fallback.directLegacySetCalls == 0,
            "one typed O36 failure must replay exactly one original SetText and one WordWrap");
    RequireSameGovernorPledgeEffects(success, fallback);
}

void TestGovernorO36EqualityBoundary()
{
    const GovernorPledgeRun run = RunGovernorPledge(
        LANGUAGE_RUSSIAN, false, 0, true, 0,
        R_Duke, 50, R_Duke, 50, NAT_Dutch, false, true);
    const std::string expected =
        RussianGovernorPledgeWrappedExpected(R_Duke, g_playerName, NAT_Spanish);
    VerifyGovernorPledgeBox(run, expected, true, NAT_Dutch);
    Require(run.fallbackDiagnostics == 0 && run.legacyReplayCalls == 0,
            "the equal-rank/equal-favour O36 path must succeed without legacy fallback");
    Require(run.spanishRank == R_Duke && run.spanishFavor == 50,
            "the Spanish candidate must remain Duke/favour 50 when O36 evaluates eligibility");
    for (int nation = NAT_Spanish; nation <= NAT_Dutch; ++nation) {
        Require(g_player.promotions[nation] == R_Duke &&
                g_player.favorWithNations[nation] == 50,
                "all four crowns must have exactly equal rank and favour at the O36 eligibility boundary");
    }
}


struct GovernorProposalRun {
    std::vector<GovernorOpeningBoxCall> boxes;
    std::vector<std::string> events;
    std::vector<int> animations;
    std::string prompt;
    std::string reply;
    int rank = R_Captain;
    int promptBoxes = 0;
    int replyBoxes = 0;
    int promptWraps = 0;
    int replyWraps = 0;
    int promptReplayCalls = 0;
    int replyReplayCalls = 0;
    int promptDirectSetCalls = 0;
    int replyDirectSetCalls = 0;
    int fallbackDiagnostics = 0;
    int animationCalls = 0;
    int releaseCalls = 0;
    int messageBoxes = 0;
    unsigned int gameFlags = 0;
    int romanceProgress = 0;
    unsigned int cityFlags = 0;
    int weddingSceneCalls = 0;
    std::string weddingSceneText;
    int weddingMusicCalls = 0;
    int weddingMusicPlaying = 0;
    int sceneEndsBoxWait = 0;
    int logCount = 0;
    std::vector<int> eventLogTrace;
    int marriageEventCount = 0;
    int eventType = -1;
    int eventArg1 = 0;
    int eventArg2 = 0;
    int eventArg3 = 0;
    int unexpectedExternalCalls = 0;
};

constexpr unsigned int kGovernorProposalWeddingTimeout = 99999;

const char kGovernorProposalPrompt[] =
    "'@RANK @PCNAME, I believe you have a very important question to ask my father...'\n Sir, "
    "I ask for your daughter's hand in marriage.\n Sorry, got to run.\n";
const char kGovernorProposalAcceptedReply[] =
    "'Oh @RANK @PCNAME, I am the luckiest woman in the Western Hemisphere!'\n";

std::string RussianGovernorProposalExpected(const char* source, int rank)
{
    const std::optional<Utf8FormatArgument> name = Utf8FormatName::TryCreate(g_playerName);
    Require(name.has_value(), "proposal NameRecord must be UTF-8 formattable");
    return WrappedExpected(ExpectedUtf8Fragment(
        source, {Utf8FormatArgument::ListIndex(static_cast<std::size_t>(rank)), *name}));
}

std::string LegacyGovernorProposalExpected(const char* source, int rank)
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    g_textFormatter.SetText(source, rank, g_playerName);
    WordWrap(48, 0);
    const std::string result(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return result;
}

GovernorProposalRun RunGovernorProposal(int choice, int failure = 0,
                                        int language = LANGUAGE_RUSSIAN, bool pirateDay = false)
{
    InitializeGovernorOpening(true, 0, false, language, pirateDay);
    g_cities[0].romanceProgress = RP_GotRescueReward;
    g_cityStats[0].flags = CF_None; // Let SpeakToLeader enter the daughter branch on this visit.
    g_gameFlags = 0;
    s_captureGovernorProposalWedding = true;
    s_captureGovernorOpeningEvents = true;
    Require(GovernorTestRunSpeakToLeaderProposal(0, choice, failure),
            "must execute the real SpeakToLeader proposal branch");
    s_captureGovernorOpeningEvents = false;
    s_captureGovernorProposalWedding = false;

    GovernorProposalRun run;
    run.rank = static_cast<int>(g_player.promotions[NAT_Spanish]);
    run.boxes = s_governorOpeningBoxes;
    run.events = s_governorOpeningEvents;
    run.animations = s_governorOpeningAnimations;
    run.prompt = GovernorTestProposalPromptBuffer();
    run.reply = GovernorTestProposalReplyBuffer();
    run.promptBoxes = GovernorTestProposalPromptBoxCount();
    run.replyBoxes = GovernorTestProposalReplyBoxCount();
    run.promptWraps = GovernorTestProposalPromptWrapCount();
    run.replyWraps = GovernorTestProposalReplyWrapCount();
    run.promptReplayCalls = GovernorTestProposalPromptReplayCalls();
    run.replyReplayCalls = GovernorTestProposalReplyReplayCalls();
    run.promptDirectSetCalls = GovernorTestProposalPromptDirectSetCalls();
    run.replyDirectSetCalls = GovernorTestProposalReplyDirectSetCalls();
    run.fallbackDiagnostics = s_fallbackDiagnostics;
    run.animationCalls = s_animationCalls;
    run.releaseCalls = s_releaseSpeechCalls;
    run.messageBoxes = s_messageBoxCalls;
    run.gameFlags = g_gameFlags;
    run.romanceProgress = g_cities[0].romanceProgress;
    run.cityFlags = static_cast<unsigned int>(g_cityStats[0].flags);
    run.weddingSceneCalls = s_governorOpeningWeddingSceneCalls;
    run.weddingSceneText = s_governorOpeningWeddingSceneText;
    run.weddingMusicCalls = GovernorTestProposalWeddingMusicCalls();
    run.weddingMusicPlaying = g_bWeddingMusicPlaying;
    run.sceneEndsBoxWait = g_sceneEndsBoxWait;
    run.logCount = g_logEventCount;
    for (int eventIndex = 0; eventIndex < g_logEventCount; ++eventIndex) {
        const auto& event = g_eventLog[eventIndex];
        run.eventLogTrace.push_back(static_cast<int>(event.type));
        run.eventLogTrace.push_back(event.arg1);
        run.eventLogTrace.push_back(event.arg2);
        run.eventLogTrace.push_back(event.arg3);
        if (event.type == LE_PlayerMarried) {
            ++run.marriageEventCount;
            run.eventType = static_cast<int>(event.type);
            run.eventArg1 = event.arg1;
            run.eventArg2 = event.arg2;
            run.eventArg3 = event.arg3;
        }
    }
    run.unexpectedExternalCalls = s_governorOpeningUnexpectedExternalCalls;
    return run;
}

void VerifyGovernorProposalBox(const GovernorProposalRun& run, const std::string& expected, bool reply)
{
    const std::string& actual = reply ? run.reply : run.prompt;
    const int count = reply ? run.replyBoxes : run.promptBoxes;
    const int wraps = reply ? run.replyWraps : run.promptWraps;
    Require(count == 1 && wraps == 1,
            reply ? "O73 must wrap/publish once" : "O72 must wrap/publish once");
    Require(actual == expected,
            std::string(reply ? "O73 wrapped oracle mismatch" : "O72 wrapped oracle mismatch") +
                ": actual=[" + actual + "] expected=[" + expected + "]");
    const auto box = std::find_if(run.boxes.begin(), run.boxes.end(),
        [&expected](const GovernorOpeningBoxCall& boxCall) { return boxCall.text == expected; });
    Require(box != run.boxes.end(), "proposal text must reach the production message-box consumer");
    Require(box->x == g_hudWidth / 8 && box->y == 8 &&
            box->timeout == (reply ? kGovernorProposalWeddingTimeout : MESSAGE_BOX_NO_TIMEOUT),
            "O72/O73 must retain original coordinates and respective timeout");
}

void RequireSameGovernorProposalEffects(const GovernorProposalRun& left, const GovernorProposalRun& right)
{
    Require(left.events == right.events && left.animations == right.animations,
            "fallback must not replay scene animations, message boxes or audio cleanup");
    Require(left.rank == right.rank && left.messageBoxes == right.messageBoxes &&
            left.animationCalls == right.animationCalls &&
            left.releaseCalls == right.releaseCalls && left.gameFlags == right.gameFlags &&
            left.romanceProgress == right.romanceProgress && left.cityFlags == right.cityFlags &&
            left.weddingSceneCalls == right.weddingSceneCalls &&
            left.weddingSceneText == right.weddingSceneText &&
            left.weddingMusicCalls == right.weddingMusicCalls &&
            left.weddingMusicPlaying == right.weddingMusicPlaying &&
            left.sceneEndsBoxWait == right.sceneEndsBoxWait &&
            left.logCount == right.logCount && left.eventLogTrace == right.eventLogTrace &&
            left.marriageEventCount == right.marriageEventCount && left.eventType == right.eventType &&
            left.eventArg1 == right.eventArg1 && left.eventArg2 == right.eventArg2 &&
            left.eventArg3 == right.eventArg3 &&
            left.unexpectedExternalCalls == right.unexpectedExternalCalls,
            "fallback must not duplicate wedding scene/music, audio cleanup or marriage-state effects");
    Require(left.boxes.size() == right.boxes.size(), "fallback must preserve message-box count");
}

void TestGovernorO72O73RussianAsk()
{
    const GovernorProposalRun run = RunGovernorProposal(0);
    VerifyGovernorProposalBox(run, RussianGovernorProposalExpected(kGovernorProposalPrompt, run.rank), false);
    VerifyGovernorProposalBox(run, RussianGovernorProposalExpected(kGovernorProposalAcceptedReply, run.rank), true);
    Require(run.promptReplayCalls == 0 && run.replyReplayCalls == 0 &&
            run.promptDirectSetCalls == 0 && run.replyDirectSetCalls == 0 &&
            run.fallbackDiagnostics == 0,
            "Russian Modern O72/O73 must use independent UTF-8 chains");
    Require((run.gameFlags & GF_Married) != 0 && (run.gameFlags & GF_InTownScene) == 0,
            "accepted proposal must complete the marriage state and close the town scene");
    Require(run.romanceProgress == RP_GotRescueReward + 1 &&
            (run.cityFlags & CF_MarriedDaughter) != 0,
            "accepted proposal must apply its romance increment and married-daughter city flag once");
    Require(run.marriageEventCount == 1 && run.eventType == LE_PlayerMarried &&
            run.eventArg1 == 0 && run.eventArg2 == 0 && run.eventArg3 == 0,
            "accepted proposal must append one LE_PlayerMarried event with the original payload");
    Require(run.weddingSceneCalls == 1 &&
            run.weddingSceneText == WrappedExpectedAtWidth(kGovernorWeddingPronouncementRussian, 40),
            "O74 Russian pronouncement must reach the wedding-scene boundary exactly once");
    Require(run.weddingMusicCalls == 1 && run.weddingMusicPlaying == 1 &&
            run.sceneEndsBoxWait == 0 && run.unexpectedExternalCalls == 0,
            "accepted path must complete its wedding-music handoff and close cleanly");
}

void TestGovernorO72O73Decline()
{
    const GovernorProposalRun run = RunGovernorProposal(1);
    VerifyGovernorProposalBox(run, RussianGovernorProposalExpected(kGovernorProposalPrompt, run.rank), false);
    Require(run.replyBoxes == 0 && run.replyWraps == 0 && run.reply.empty() &&
            run.replyReplayCalls == 0 && run.replyDirectSetCalls == 0,
            "declining O72 must not format, wrap, publish or replay O73");
    Require((run.cityFlags & CF_DeclinedMarriage) != 0,
            "the original decline-state mutation must still occur");
    Require(run.weddingSceneCalls == 0 && run.weddingMusicCalls == 0 &&
            run.weddingMusicPlaying == 0 && run.marriageEventCount == 0 &&
            (run.gameFlags & GF_Married) == 0 &&
            run.romanceProgress == RP_GotRescueReward,
            "decline must not enter the wedding path or mutate marriage state");
}

void TestGovernorO72O73Legacy(int language, bool pirateDay)
{
    const GovernorProposalRun run = RunGovernorProposal(0, 0, language, pirateDay);
    VerifyGovernorProposalBox(run, LegacyGovernorProposalExpected(kGovernorProposalPrompt, run.rank), false);
    VerifyGovernorProposalBox(run, LegacyGovernorProposalExpected(kGovernorProposalAcceptedReply, run.rank), true);
    Require(run.promptDirectSetCalls == 1 && run.replyDirectSetCalls == 1 &&
            run.promptReplayCalls == 0 && run.replyReplayCalls == 0 && run.fallbackDiagnostics == 0,
            "non-Russian/Pirate Day must use direct legacy O72/O73 formatting");
    const std::string expectedWedding =
        language == LANGUAGE_RUSSIAN && !pirateDay
            ? WrappedExpectedAtWidth(kGovernorWeddingPronouncementRussian, 40)
            : LegacyWeddingPronouncementExpected();
    Require(run.weddingSceneCalls == 1 && run.weddingSceneText == expectedWedding &&
            run.weddingMusicCalls == 1 && run.weddingMusicPlaying == 1 &&
            (run.gameFlags & GF_Married) != 0 && run.marriageEventCount == 1 &&
            run.eventType == LE_PlayerMarried,
            "legacy proposal paths must still execute the unchanged wedding and marriage sequence");
}

void TestGovernorO72Fallback()
{
    const GovernorProposalRun success = RunGovernorProposal(0);
    const GovernorProposalRun failed = RunGovernorProposal(0, 1);
    VerifyGovernorProposalBox(failed, LegacyGovernorProposalExpected(kGovernorProposalPrompt, failed.rank), false);
    VerifyGovernorProposalBox(failed, RussianGovernorProposalExpected(kGovernorProposalAcceptedReply, failed.rank), true);
    Require(failed.fallbackDiagnostics == 1 && failed.promptReplayCalls == 1 &&
            failed.replyReplayCalls == 0 && failed.promptDirectSetCalls == 0 &&
            failed.replyDirectSetCalls == 0,
            "an O72 failure must replay only O72's original SetText and WordWrap exactly once");
    RequireSameGovernorProposalEffects(success, failed);
}

void TestGovernorO73Fallback()
{
    const GovernorProposalRun success = RunGovernorProposal(0);
    const GovernorProposalRun failed = RunGovernorProposal(0, 2);
    VerifyGovernorProposalBox(failed, RussianGovernorProposalExpected(kGovernorProposalPrompt, failed.rank), false);
    VerifyGovernorProposalBox(failed, LegacyGovernorProposalExpected(kGovernorProposalAcceptedReply, failed.rank), true);
    Require(failed.fallbackDiagnostics == 1 && failed.promptReplayCalls == 0 &&
            failed.replyReplayCalls == 1 && failed.promptDirectSetCalls == 0 &&
            failed.replyDirectSetCalls == 0,
            "an O73 failure must replay only O73's original SetText and WordWrap exactly once");
    RequireSameGovernorProposalEffects(success, failed);
}

std::string LegacyGovernorOpeningExpected(int operation)
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    const int rank = static_cast<unsigned char>(g_player.promotions[NAT_Spanish]);
    const int lostCity = static_cast<int>(g_player.nLostCitiesFound);
    int width = 48;
    switch (operation) {
    case 1:
        g_textFormatter.SetText(
            "'Father, brave @RANK @PCNAME has rescued me from the evil Colonel Mendoza!'\n",
            rank, g_playerName);
        break;
    case 3:
        width = 56;
        g_textFormatter.SetText("'I have an amazing story to tell you, my love. ");
        g_textFormatter.AppendText(
            "While held captive I managed to obtain this piece of a map to the legendary lost "
            "city of the @LOSTCITY! ", lostCity);
        g_textFormatter.AppendText("I will trust it to you for safekeeping.'\n");
        break;
    case 5:
        g_textFormatter.SetText(
            "'Father, I have much to tell you. However, I believe when @RANK @PCNAME returns he will "
            "have a very important question to ask you!'\n",
            rank, g_playerName);
        break;
    case 6:
        g_textFormatter.SetText("My dear @RANK @PCNAME, please come in...\n", rank, g_playerName);
        break;
    default:
        throw std::runtime_error("invalid Governor opening operation for legacy oracle");
    }
    WordWrap(width, 0);
    const std::string expected(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return expected;
}

std::string RussianGovernorOpeningRaw(int operation, int lostCity)
{
    switch (operation) {
    case 1:
        return "«Отец, храбрый Капитан Иван спас меня от злого полковника Мендосы!»\n";
    case 3:
        if (lostCity == 0) {
            return "«У меня для тебя удивительная история, любовь моя. "
                   "В плену мне удалось раздобыть фрагмент карты легендарного затерянного города инков! "
                   "Я доверю ее тебе на хранение».\n";
        }
        if (lostCity == 3) {
            return "«У меня для тебя удивительная история, любовь моя. "
                   "В плену мне удалось раздобыть фрагмент карты легендарного затерянного города ольмеков! "
                   "Я доверю ее тебе на хранение».\n";
        }
        throw std::runtime_error("unexpected lost-city index in Russian Governor fixture");
    case 5:
        return "«Отец, мне многое нужно тебе рассказать. Но, думаю, когда Капитан Иван вернется, "
               "он задаст тебе очень важный вопрос!»\n";
    case 6:
        return "Мой дорогой капитан Иван, прошу вас, входите...\n";
    default:
        throw std::runtime_error("invalid Governor opening operation for Russian fixture");
    }
}

std::string ExpectedGovernorOpeningMessage(int operation, int lostCity,
                                           int language, bool pirateDay,
                                           int failOperation = OPEN_FAIL_NONE)
{
    bool useLegacy = language != LANGUAGE_RUSSIAN || pirateDay;
    if (operation == 1 && failOperation == OPEN_FAIL_O01) useLegacy = true;
    if (operation == 3 &&
        (failOperation == OPEN_FAIL_C01_FIRST ||
         failOperation == OPEN_FAIL_C01_MIDDLE ||
         failOperation == OPEN_FAIL_C01_LAST)) useLegacy = true;
    if (operation == 5 && failOperation == OPEN_FAIL_O05) useLegacy = true;
    if (operation == 6 && failOperation == OPEN_FAIL_O06) useLegacy = true;

    if (!useLegacy) {
        return WrappedExpectedAtWidth(
            RussianGovernorOpeningRaw(operation, lostCity), operation == 3 ? 56 : 48);
    }
    return LegacyGovernorOpeningExpected(operation);
}

std::size_t FindOpeningEvent(const std::vector<std::string>& events,
                             const std::string& value, std::size_t start = 0)
{
    for (std::size_t i = start; i < events.size(); ++i) {
        if (events[i] == value) return i;
    }
    return events.size();
}

std::size_t CountOpeningEvent(const std::vector<std::string>& events, const std::string& value)
{
    return static_cast<std::size_t>(std::count(events.begin(), events.end(), value));
}

void VerifyOpeningSceneLifecycle(const GovernorOpeningRun& run, std::size_t expectedBoxes)
{
    Require(run.unexpectedExternalCalls == 0,
            "the tested opening visit must not enter alternate-leader, map-routing, mission, dance or wedding services");
    Require(run.forgetCalls == 1,
            "SpeakToLeader must forget the prior Governor voice handle exactly once");
    Require(run.startMansionCalls == 1 && run.beginSceneCalls == 1 &&
            run.endSceneCalls == 1 && run.stopMansionCalls == 1,
            "the real Governor scene must start and end exactly once");
    Require(run.redressCalls == 0 && run.messagePictureCalls == 0,
            "opening-message success/fallback must not trigger unrelated scene actions");
    Require(run.events.size() > 5 && run.events.front() == "forget-sound",
            "the production visit must begin with the original sound-handle cleanup");
    const std::size_t start = FindOpeningEvent(run.events, "start-mansion-sounds");
    const std::size_t setText = FindOpeningEvent(run.events, "set-scene-text");
    const std::size_t begin = FindOpeningEvent(run.events, "begin-scene");
    const std::size_t end = FindOpeningEvent(run.events, "end-scene");
    const std::size_t stop = FindOpeningEvent(run.events, "stop-mansion-sounds");
    Require(start < setText && setText < begin && begin < end && end < stop,
            "Governor mansion scene setup and teardown must retain production order");
    Require(run.messageBoxes == static_cast<int>(expectedBoxes) &&
            run.boxes.size() == expectedBoxes &&
            CountOpeningEvent(run.events, "message-box") == expectedBoxes,
            "all production message boxes must reach the consumer exactly once");
    Require(run.animationCalls == static_cast<int>(run.animations.size()) &&
            CountOpeningEvent(run.events, "release-sound") == static_cast<std::size_t>(run.releaseCalls),
            "animation and sound-release observations must match their actual call counts");
    Require(CountOpeningEvent(run.events, "animation:1005") +
            CountOpeningEvent(run.events, "animation:1000") == 1,
            "the production visit must execute exactly one opening animation");
    Require(run.releaseCalls == static_cast<int>((expectedBoxes - 1) * 3 +
            (run.boxes.back().timeout == MESSAGE_BOX_NO_TIMEOUT ? 3 : 3)),
            "each message box must be followed by one StopTownDialogSounds call (three releases)");
    Require(run.events.back() == "stop-mansion-sounds",
            "the visit must finish with StopMansionSounds(false)");
}

void VerifyRescuedGovernorRun(const GovernorOpeningRun& run, int lostCityCount, bool married,
                              int language, bool pirateDay)
{
    const bool hasLostCity = lostCityCount < 4;
    const bool hasRingRequest = !married;
    const std::size_t expectedBoxes = 2 + (hasLostCity ? 1 : 0) + (hasRingRequest ? 1 : 0);
    VerifyOpeningSceneLifecycle(run, expectedBoxes);

    Require(run.boxes[0].text == ExpectedGovernorOpeningMessage(1, lostCityCount, language, pirateDay, run.failOperation),
            "O01 Russian/legacy text at the real Governor box differs");
    Require(run.boxes[0].x == g_hudWidth / 8 && run.boxes[0].y == 8 &&
            run.boxes[0].timeout == MESSAGE_BOX_NO_TIMEOUT && run.boxes[0].flash == 0.0f,
            "O01 must retain its original message-box boundary and initial flash");
    Require(run.boxes[0].romance == RP_Rescued && run.boxes[0].playerFavor == 5 &&
            run.boxes[0].danceScore == 0 && run.boxes[0].logCount == 0,
            "O01's message box must occur before the rescue score/favor/event updates");

    std::size_t boxIndex = 1;
    if (hasLostCity) {
        const GovernorOpeningBoxCall& box = run.boxes[boxIndex++];
        Require(box.text == ExpectedGovernorOpeningMessage(3, lostCityCount, language, pirateDay, run.failOperation),
                "C01 must publish O02/O03/O04 in order at the real Governor box");
        Require(box.x == g_hudWidth / 8 && box.y == 8 && box.timeout == MESSAGE_BOX_NO_TIMEOUT &&
                box.flash == -0.5f,
                "C01 must retain its original box position, timeout and screen flash");
        Require(box.romance == RP_Rescued + 1 && box.playerFavor == 6 &&
                box.danceScore == 500 && box.logCount == 1,
                "C01 box must observe the rescue state and event exactly once before the map reward");
    }
    if (hasRingRequest) {
        const GovernorOpeningBoxCall& box = run.boxes[boxIndex++];
        Require(box.text == ExpectedGovernorOpeningMessage(5, lostCityCount, language, pirateDay, run.failOperation),
                "O05 must publish its independent complete message at the real Governor box");
        Require(box.x == g_hudWidth / 8 && box.y == 8 && box.timeout == MESSAGE_BOX_NO_TIMEOUT &&
                box.flash == -0.5f,
                "O05 must retain its original box position, timeout and screen flash");
        Require(box.romance == RP_Rescued + 1 && box.playerFavor == 6 &&
                box.danceScore == 500 && box.logCount == 1,
                "O05 must observe the already-completed rescue actions exactly once");
    }

    const GovernorOpeningBoxCall& farewell = run.boxes.back();
    Require(!farewell.text.empty() && farewell.x == g_hudWidth / 4 &&
            farewell.y == g_hudHeight / 12 && farewell.timeout == 9999 &&
            farewell.flash == -0.5f,
            "the rescued-daughter path must complete its original farewell box");
    Require(farewell.romance == RP_Rescued + 1 && farewell.playerFavor == 6 &&
            farewell.danceScore == 500 && farewell.logCount == 1,
            "farewell must observe the once-only rescue state");

    const std::size_t expectedAnimations = 2 + (hasLostCity ? 1 : 0) + (hasRingRequest ? 1 : 0);
    Require(run.animations.size() == expectedAnimations &&
            run.animations.front() == 1005 && run.animations.back() == 1478,
            "rescued production path must execute O01, optional C01/O05 and daughter farewell animations once");
    const int expectedStops = 2 + (hasLostCity ? 1 : 0) + (hasRingRequest ? 1 : 0);
    Require(run.releaseCalls == expectedStops * 3,
            "every production StopTownDialogSounds call must release all three speech handles exactly once");

    Require(run.logCount == 1 && run.eventType == LE_PlayerRescuedDaughter &&
            run.eventArg1 == 0 && run.eventArg2 == 0 && run.eventArg3 == 0,
            "the real AddLogEvent must append exactly one rescued-daughter event with original payload");
    Require(run.romance == RP_Rescued + 1 && run.playerFavor == 6 && run.danceScore == 500,
            "rescued-daughter romance, favor and dance score must each change exactly once");
    Require(run.nationalFavor == 6,
            "opening messages must not alter national favor");
    Require(run.lostCities == lostCityCount,
            "the observer at the map UI boundary must not mutate the fixture's lost-city count");
    Require(run.mapPieces.size() == (hasLostCity ? 1u : 0u),
            "GiveMapPiece must be invoked exactly once below the map limit and never at the limit");
    if (hasLostCity) {
        const GovernorOpeningMapPieceCall& map = run.mapPieces.front();
        Require(map.questType == MQ_LostCity && map.x == 17 && map.y == 19 &&
                map.mode == MAP_PIECE_GIVE && !map.playMusic && map.logCount == 1,
                "the original GiveMapPiece arguments and its post-rescue ordering must be preserved");
    }
    Require(run.gameFlags == (married ? GF_Married : 0) &&
            run.pendingFlash == -0.5f,
            "SpeakToLeader must clear GF_InTownScene and preserve marital state and final flash");
}

void VerifyOrdinaryGovernorRun(const GovernorOpeningRun& run,
                               int language, bool pirateDay)
{
    VerifyOpeningSceneLifecycle(run, 2);
    const GovernorOpeningBoxCall& greeting = run.boxes[0];
    Require(greeting.text == ExpectedGovernorOpeningMessage(6, 0, language, pirateDay, run.failOperation),
            "O06 Russian/legacy greeting at the real Governor box differs");
    Require(greeting.x == g_hudWidth / 8 && greeting.y == g_hudHeight / 12 &&
            greeting.timeout == MESSAGE_BOX_NO_TIMEOUT && greeting.flash == -0.5f,
            "O06 must retain its original coordinates, timeout and screen flash");
    Require(greeting.romance == RP_None && greeting.playerFavor == 5 &&
            greeting.danceScore == 0 && greeting.logCount == 0,
            "O06 must not perform rescued-daughter gameplay actions");
    const GovernorOpeningBoxCall& farewell = run.boxes[1];
    Require(!farewell.text.empty() && farewell.x == g_hudWidth / 4 &&
            farewell.y == g_hudHeight / 12 && farewell.timeout == 9999,
            "the ordinary path must complete its original Governor farewell");
    Require(run.animations.size() == 2 && run.animations[0] == 1000 &&
            run.animations[1] == 1498,
            "the ordinary production path must execute greeting and farewell animations exactly once");
    Require(run.releaseCalls == 6 && run.logCount == 0 &&
            run.romance == RP_None && run.playerFavor == 5 && run.danceScore == 0 &&
            run.mapPieces.empty(),
            "ordinary greeting path must not run rescued-daughter gameplay actions");
    Require(run.gameFlags == 0 && run.pendingFlash == -0.5f,
            "ordinary SpeakToLeader path must leave the town scene and preserve its original flash");
}

void RequireSameGovernorOpeningEffects(const GovernorOpeningRun& success,
                                       const GovernorOpeningRun& fallback)
{
    Require(success.events == fallback.events && success.animations == fallback.animations,
            "formatter fallback must preserve the exact production animation/box/sound/map/scene event order");
    Require(success.boxes.size() == fallback.boxes.size(),
            "formatter fallback must not add or remove production message boxes");
    for (std::size_t i = 0; i < success.boxes.size(); ++i) {
        const GovernorOpeningBoxCall& a = success.boxes[i];
        const GovernorOpeningBoxCall& b = fallback.boxes[i];
        Require(a.x == b.x && a.y == b.y && a.timeout == b.timeout &&
                a.flash == b.flash && a.romance == b.romance && a.playerFavor == b.playerFavor &&
                a.danceScore == b.danceScore && a.logCount == b.logCount &&
                a.lostCities == b.lostCities && a.gameFlags == b.gameFlags,
                "success/fallback production box snapshots must be identical");
    }
    Require(success.mapPieces.size() == fallback.mapPieces.size(),
            "formatter fallback must not duplicate or suppress GiveMapPiece");
    for (std::size_t i = 0; i < success.mapPieces.size(); ++i) {
        const GovernorOpeningMapPieceCall& a = success.mapPieces[i];
        const GovernorOpeningMapPieceCall& b = fallback.mapPieces[i];
        Require(a.questType == b.questType && a.x == b.x && a.y == b.y &&
                a.mode == b.mode && a.playMusic == b.playMusic && a.logCount == b.logCount,
                "success/fallback must call GiveMapPiece once with identical immutable arguments");
    }
    Require(success.messageBoxes == fallback.messageBoxes &&
            success.animationCalls == fallback.animationCalls &&
            success.releaseCalls == fallback.releaseCalls &&
            success.forgetCalls == fallback.forgetCalls &&
            success.startMansionCalls == fallback.startMansionCalls &&
            success.stopMansionCalls == fallback.stopMansionCalls &&
            success.beginSceneCalls == fallback.beginSceneCalls &&
            success.endSceneCalls == fallback.endSceneCalls &&
            success.logCount == fallback.logCount &&
            success.eventType == fallback.eventType &&
            success.eventArg1 == fallback.eventArg1 &&
            success.eventArg2 == fallback.eventArg2 &&
            success.eventArg3 == fallback.eventArg3 &&
            success.romance == fallback.romance &&
            success.playerFavor == fallback.playerFavor &&
            success.danceScore == fallback.danceScore &&
            success.nationalFavor == fallback.nationalFavor &&
            success.lostCities == fallback.lostCities &&
            success.gameFlags == fallback.gameFlags &&
            success.pendingFlash == fallback.pendingFlash &&
            success.unexpectedExternalCalls == fallback.unexpectedExternalCalls,
            "complete SpeakToLeader side-effect snapshots must be identical after formatter fallback");
}

void TestGovernorOpeningRussian(int lostCityCount = 0)
{
    const GovernorOpeningRun run = RunGovernorOpening(false, lostCityCount);
    VerifyRescuedGovernorRun(run, lostCityCount, false, LANGUAGE_RUSSIAN, false);
    Require(run.fallbackDiagnostics == 0,
            "valid Russian O01/C01/O05 messages must use typed UTF-8 without fallback");
}

void TestGovernorOpeningO06Russian()
{
    const GovernorOpeningRun run = RunGovernorOpening(true);
    VerifyOrdinaryGovernorRun(run, LANGUAGE_RUSSIAN, false);
    Require(run.fallbackDiagnostics == 0,
            "valid Russian O06 must use typed UTF-8 without fallback");
}

void TestGovernorOpeningC01AtLimit()
{
    const GovernorOpeningRun run = RunGovernorOpening(false, 4);
    VerifyRescuedGovernorRun(run, 4, false, LANGUAGE_RUSSIAN, false);
    Require(run.boxes.size() == 3 &&
            run.boxes[0].text == ExpectedGovernorOpeningMessage(1, 4, LANGUAGE_RUSSIAN, false) &&
            run.boxes[1].text == ExpectedGovernorOpeningMessage(5, 4, LANGUAGE_RUSSIAN, false),
            "C01 must be absent at the exact four-map limit while O01/O05 remain");
}

void TestGovernorOpeningO05MaritalGuard()
{
    const GovernorOpeningRun unmarried = RunGovernorOpening(false, 0, false);
    const GovernorOpeningRun married = RunGovernorOpening(false, 0, true);
    VerifyRescuedGovernorRun(unmarried, 0, false, LANGUAGE_RUSSIAN, false);
    VerifyRescuedGovernorRun(married, 0, true, LANGUAGE_RUSSIAN, false);
    Require(unmarried.boxes.size() == 4 && married.boxes.size() == 3,
            "the real GF_Married branch must suppress only O05");
    Require(std::none_of(married.boxes.begin(), married.boxes.end(),
                         [](const GovernorOpeningBoxCall& box) {
                             return box.text.find("очень важный вопрос") != std::string::npos;
                         }),
            "married SpeakToLeader must not publish the ring-request message");
}

void TestGovernorOpeningFallback(int failure)
{
    const bool ordinary = failure == OPEN_FAIL_O06;
    const GovernorOpeningRun success = RunGovernorOpening(ordinary, 0, false,
                                                          LANGUAGE_RUSSIAN, false, OPEN_FAIL_NONE);
    const GovernorOpeningRun fallback = RunGovernorOpening(ordinary, 0, false,
                                                           LANGUAGE_RUSSIAN, false, failure);
    if (ordinary) {
        VerifyOrdinaryGovernorRun(fallback, LANGUAGE_RUSSIAN, false);
    } else {
        VerifyRescuedGovernorRun(fallback, 0, false, LANGUAGE_RUSSIAN, false);
    }
    RequireSameGovernorOpeningEffects(success, fallback);
    Require(success.fallbackDiagnostics == 0 && fallback.fallbackDiagnostics == 1,
            "exactly the selected formatter chain must fall back once in the full production visit");
}

void TestGovernorOpeningLegacyPaths(int language, bool pirateDay)
{
    const GovernorOpeningRun rescued = RunGovernorOpening(false, 0, false, language, pirateDay);
    VerifyRescuedGovernorRun(rescued, 0, false, language, pirateDay);
    Require(rescued.fallbackDiagnostics == 0,
            "legacy non-Russian/Pirate-Day rescued path must not be reported as a UTF-8 failure");

    const GovernorOpeningRun ordinary = RunGovernorOpening(true, 0, false, language, pirateDay);
    VerifyOrdinaryGovernorRun(ordinary, language, pirateDay);
    Require(ordinary.fallbackDiagnostics == 0,
            "legacy non-Russian/Pirate-Day ordinary path must not be reported as a UTF-8 failure");
}

void TestGovernorOpeningNoDuplicateEffects()
{
    const GovernorOpeningRun success = RunGovernorOpening(false, 0, false,
                                                          LANGUAGE_RUSSIAN, false, OPEN_FAIL_NONE);
    const GovernorOpeningRun fallback = RunGovernorOpening(false, 0, false,
                                                           LANGUAGE_RUSSIAN, false, OPEN_FAIL_C01_MIDDLE);
    VerifyRescuedGovernorRun(fallback, 0, false, LANGUAGE_RUSSIAN, false);
    RequireSameGovernorOpeningEffects(success, fallback);
    Require(fallback.fallbackDiagnostics == 1 && fallback.logCount == 1 &&
            fallback.mapPieces.size() == 1 && fallback.animationCalls == 4 &&
            fallback.releaseCalls == 12,
            "C01 fallback through SpeakToLeader must not duplicate event, reward, animation or sound effects");
}


std::vector<LogEntry> MakeGovernorSummaryEvents(int count = 20)
{
    return std::vector<LogEntry>(static_cast<std::size_t>(count));
}

void SetGovernorSummaryEvent(std::vector<LogEntry>& events, int index, int type,
                             bool pleased, bool offended, int arg1 = 0, int arg2 = 0, int arg3 = 0)
{
    LogEntry entry = {};
    entry.type = static_cast<char>(type);
    entry.pleased = pleased ? static_cast<char>(1 << NAT_Spanish) : 0;
    entry.offended = offended ? static_cast<char>(1 << NAT_Spanish) : 0;
    entry.arg1 = arg1;
    entry.arg2 = arg2;
    entry.arg3 = arg3;
    events.at(static_cast<std::size_t>(index)) = entry;
}

GovernorOpeningRun RunGovernorEventSummaries(int language, bool pirateDay, int standing,
                                              const std::vector<LogEntry>& events,
                                              int failOperation = 0, int playerRank = -1)
{
    InitializeGovernorOpening(true, 0, false, language, pirateDay);
    if (playerRank >= 0) {
        g_player.promotions[NAT_Spanish] = static_cast<short>(playerRank);
    }
    g_logEventCount = static_cast<int>(events.size());
    for (std::size_t i = 0; i < events.size(); ++i) {
        g_eventLog[i] = events[i];
    }

    // Match the production standing expression without changing rank or town favor.
    g_bNoGovernorDiscount = false;
    g_promotionDifficulty = 1;
    const int rank = static_cast<unsigned char>(g_player.promotions[NAT_Spanish]);
    int required = (rank + 1) * (rank + 1) / 2 + g_player.promotions[NAT_Spanish];
    // Match the production Duke adjustment so the requested standing remains exact.
    if (g_player.promotions[NAT_Spanish] == R_Duke) {
        required -= R_Duke;
    }
    g_player.favorWithNations[NAT_Spanish] =
        static_cast<short>(standing + required - g_cities[0].playerFavor);

    s_captureGovernorOpeningEvents = true;
    Require(GovernorTestRunSpeakToLeaderEventSummaries(0, failOperation),
            "event-summary scenario must execute the real SpeakToLeader entry point");
    s_captureGovernorOpeningEvents = false;

    GovernorOpeningRun result;
    result.boxes = s_governorOpeningBoxes;
    result.events = s_governorOpeningEvents;
    result.animations = s_governorOpeningAnimations;
    result.mapPieces = s_governorOpeningMapPieces;
    result.messageBoxes = s_messageBoxCalls;
    result.animationCalls = s_animationCalls;
    result.releaseCalls = s_releaseSpeechCalls;
    result.forgetCalls = s_governorOpeningForgetCalls;
    result.startMansionCalls = s_governorOpeningStartMansionCalls;
    result.stopMansionCalls = s_governorOpeningStopMansionCalls;
    result.beginSceneCalls = s_governorOpeningBeginSceneCalls;
    result.endSceneCalls = s_governorOpeningEndSceneCalls;
    result.fallbackDiagnostics = s_fallbackDiagnostics;
    result.failOperation = failOperation;
    result.unexpectedExternalCalls = s_governorOpeningUnexpectedExternalCalls;
    result.redressCalls = s_redressCalls;
    result.messagePictureCalls = s_messagePictureCalls;
    result.logCount = g_logEventCount;
    if (g_logEventCount > 0) {
        result.eventType = g_eventLog[0].type;
        result.eventArg1 = g_eventLog[0].arg1;
        result.eventArg2 = g_eventLog[0].arg2;
        result.eventArg3 = g_eventLog[0].arg3;
    }
    result.romance = g_cities[0].romanceProgress;
    result.playerFavor = g_cities[0].playerFavor;
    result.danceScore = g_cities[0].totalDanceScore;
    result.nationalFavor = g_player.favorWithNations[NAT_Spanish];
    result.lostCities = static_cast<int>(g_player.nLostCitiesFound);
    result.gameFlags = g_gameFlags;
    result.pendingFlash = g_pendingScreenFlash;
    result.summaryBuffer = GovernorTestEventSummaryBuffer();
    result.rawSummaryBuffer = GovernorTestEventSummaryRawBuffer();
    result.summaryBoxCount = GovernorTestEventSummaryBoxCount();
    result.summaryWrapCount = GovernorTestEventSummaryWrapCount();
    return result;
}

std::string LegacyGovernorPleasedExpected(const std::vector<int>& selected, int standing, bool listsRunOn)
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    const char* leadIn = listsRunOn ? "I understand that recently " : "I understand that recently:\n";
    g_textFormatter.SetText(leadIn);
    for (std::size_t i = 0; i < selected.size(); ++i) {
        if (listsRunOn && i != 0) g_textFormatter.AppendText(" and ");
        DescribeLogEvent(selected[i]);
    }
    if (!selected.empty()) {
        if (listsRunOn) std::strcat(g_strBuffer, ". ");
        g_textFormatter.AppendText("Excellent! The King will be pleased.");
        const int rank = static_cast<unsigned char>(g_player.promotions[NAT_Spanish]);
        if (rank < R_Duke && standing < 0) {
            if (standing < -5) {
                g_textFormatter.AppendText(" Someday you might be promoted to @RANK.", rank + 1);
            } else if (standing < -2) {
                g_textFormatter.AppendText(" You're well on your way to the rank of @RANK.", rank + 1);
            } else {
                g_textFormatter.AppendText(" Soon you will be promoted to @RANK.", rank + 1);
            }
        }
        std::strcat(g_strBuffer, "\n");
        WordWrap(52, 0);
    }
    const std::string expected(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return expected;
}

std::string LegacyGovernorOffendedExpected(const std::vector<int>& selected,
                                            bool listsRunOn, bool pleasedAccepted)
{
    char saved[sizeof(g_strBuffer)];
    std::memcpy(saved, g_strBuffer, sizeof(saved));
    const char* leadIn;
    if (listsRunOn) {
        leadIn = pleasedAccepted
            ? "However, it has also come to my attention that "
            : "I am troubled to hear that recently ";
    } else {
        leadIn = pleasedAccepted
            ? "However, it has also come to my attention that:\n"
            : "I am troubled to hear that recently:\n";
    }
    g_textFormatter.SetText(leadIn);
    for (std::size_t i = 0; i < selected.size(); ++i) {
        if (listsRunOn && i != 0) g_textFormatter.AppendText(" and ");
        DescribeLogEvent(selected[i]);
    }
    if (!selected.empty()) {
        if (listsRunOn) std::strcat(g_strBuffer, ". ");
        g_textFormatter.AppendText(" Such offenses will not go unpunished!\n");
        WordWrap(52, 0);
    }
    const std::string expected(g_strBuffer);
    std::memcpy(g_strBuffer, saved, sizeof(saved));
    return expected;
}

std::size_t FindGovernorSummaryBox(const GovernorOpeningRun& run, const std::string& expected)
{
    for (std::size_t i = 0; i < run.boxes.size(); ++i) {
        if (run.boxes[i].text == expected) return i;
    }
    return run.boxes.size();
}

// WordWrap(52, 0) inserts line breaks and normalizes whitespace. Keep the
// complete wrapped-message oracle comparison, but use collapsed whitespace for
// assertions which reason about the order/occurrence of logical text fragments.
std::string CollapseWrappedWhitespace(const std::string& value)
{
    std::string collapsed;
    collapsed.reserve(value.size());
    bool pendingSpace = false;
    for (unsigned char byte : value) {
        if (std::isspace(byte) != 0) {
            pendingSpace = !collapsed.empty();
            continue;
        }
        if (pendingSpace) {
            collapsed.push_back(' ');
            pendingSpace = false;
        }
        collapsed.push_back(static_cast<char>(byte));
    }
    return collapsed;
}

std::string ExpectedRussianGovernorLiteral(const char* source)
{
    Utf8Text expected;
    Require(g_textFormatter.FormatUtf8Literal(source, &expected),
            "Russian UTF-8 literal oracle must format the source text");
    return std::string(expected.Bytes());
}


std::size_t FindGovernorMessageBoxEvent(const GovernorOpeningRun& run, std::size_t boxIndex)
{
    std::size_t currentBox = 0;
    for (std::size_t i = 0; i < run.events.size(); ++i) {
        if (run.events[i] == "message-box") {
            if (currentBox == boxIndex) return i;
            ++currentBox;
        }
    }
    return run.events.size();
}

void TestGovernorEventSummarySelection()
{
    InitializeGovernorOpening(true);
    std::vector<LogEntry> events = MakeGovernorSummaryEvents(20);
    SetGovernorSummaryEvent(events, 19, LE_PlayerFoundLostCity, true, false, 3, 10);
    SetGovernorSummaryEvent(events, 18, LE_PlayerDefeatedMontalban, false, false, 0, 0);
    SetGovernorSummaryEvent(events, 17, LE_PlayerFoundLostCity, true, false, 3, 999);
    SetGovernorSummaryEvent(events, 16, LE_PlayerDefeatedMontalban, true, false, 0, 0);
    SetGovernorSummaryEvent(events, 15, LE_PlayerFoundLostCity, true, false, 3, 42);
    SetGovernorSummaryEvent(events, 5, LE_PlayerDefeatedEvilCaptain, true, false, 0, 0);
    SetGovernorSummaryEvent(events, 0, LE_PlayerDefeatedEvilCaptain, true, false, 0, 0);
    std::memcpy(g_eventLog, events.data(), events.size() * sizeof(LogEntry));
    g_logEventCount = static_cast<int>(events.size());

    int selected[3] = {-1, -1, -1};
    // Isolated selector-algorithm test only: maxAccepted=3 exposes the A-B-A
    // last-accepted comparison; production SpeakToLeader always uses the fixed
    // two-event limit. This is not a production-path scenario.
    const int pleased = GovernorTestSelectPleasedEventIndexes(NAT_Spanish, 3, selected);
    Require(pleased == 3 && selected[0] == 19 && selected[1] == 16 && selected[2] == 15,
            "C03 must scan newest-first, filter the pleased bit, ignore arg2 in last-accepted duplicate comparison, and allow a repeated key after an intervening accepted event");

    events = MakeGovernorSummaryEvents(20);
    SetGovernorSummaryEvent(events, 19, LE_PlayerFoundLostCity, false, true, 3, 10);
    SetGovernorSummaryEvent(events, 18, LE_PlayerFoundLostCity, false, true, 3, 999);
    SetGovernorSummaryEvent(events, 17, LE_PlayerFoundLostCity, false, true, 3, 42);
    SetGovernorSummaryEvent(events, 5, LE_PlayerDefeatedEvilCaptain, false, true, 0, 0);
    SetGovernorSummaryEvent(events, 4, LE_PlayerDefeatedEvilCaptain, false, true, 0, 0);
    SetGovernorSummaryEvent(events, 0, LE_PlayerDefeatedEvilCaptain, false, true, 0, 0);
    std::memcpy(g_eventLog, events.data(), events.size() * sizeof(LogEntry));
    g_logEventCount = static_cast<int>(events.size());
    const int offended = GovernorTestSelectOffendedEventIndexes(NAT_Spanish, 3, selected);
    Require(offended == 3 && selected[0] == 19 && selected[1] == 18 && selected[2] == 17,
            "C04 must retain duplicate offenses and accept them newest-first");
    events = MakeGovernorSummaryEvents(20);
    SetGovernorSummaryEvent(events, 5, LE_PlayerDefeatedEvilCaptain, false, true, 0, 0);
    SetGovernorSummaryEvent(events, 4, LE_PlayerDefeatedMontalban, false, true, 0, 0);
    std::memcpy(g_eventLog, events.data(), events.size() * sizeof(LogEntry));
    g_logEventCount = static_cast<int>(events.size());
    Require(GovernorTestSelectOffendedEventIndexes(NAT_Spanish, 3, selected) == 1 && selected[0] == 5,
            "C04's 16-entry boundary contains only 15 candidate indexes: index 5 is included and index 4 excluded");

    events = MakeGovernorSummaryEvents(20);
    SetGovernorSummaryEvent(events, 6, LE_PlayerFoundLostCity, true, false, 0, 0);
    std::memcpy(g_eventLog, events.data(), events.size() * sizeof(LogEntry));
    g_logEventCount = 20;
    Require(GovernorTestSelectPleasedEventIndexes(NAT_Spanish, 2, selected) == 1 && selected[0] == 6,
            "C03 must accept count - 14 when it is the only eligible event under the production two-event cap");

    events = MakeGovernorSummaryEvents(20);
    SetGovernorSummaryEvent(events, 5, LE_PlayerFoundLostCity, true, false, 0, 0);
    std::memcpy(g_eventLog, events.data(), events.size() * sizeof(LogEntry));
    g_logEventCount = 20;
    Require(GovernorTestSelectPleasedEventIndexes(NAT_Spanish, 2, selected) == 0,
            "C03 must exclude count - 15 when it is the only eligible event under the production two-event cap");

    events = MakeGovernorSummaryEvents(2);
    SetGovernorSummaryEvent(events, 1, LE_PlayerFoundLostCity, true, true, 0, 0);
    SetGovernorSummaryEvent(events, 0, LE_PlayerDefeatedEvilCaptain, true, true, 0, 0);
    std::memcpy(g_eventLog, events.data(), events.size() * sizeof(LogEntry));
    g_logEventCount = 2;
    Require(GovernorTestSelectPleasedEventIndexes(NAT_Spanish, 3, selected) == 1 && selected[0] == 1,
            "C03 must stop before index zero");
    Require(GovernorTestSelectOffendedEventIndexes(NAT_Spanish, 3, selected) == 1 && selected[0] == 1,
            "C04 must stop before index zero");
}

void TestGovernorC03RunOnAndWindow()
{
    std::vector<LogEntry> events = MakeGovernorSummaryEvents(20);
    SetGovernorSummaryEvent(events, 19, LE_PlayerFoundLostCity, true, false, 0, 3);
    SetGovernorSummaryEvent(events, 18, LE_PlayerDefeatedEvilCaptain, false, false, 0, 0);
    SetGovernorSummaryEvent(events, 17, LE_PlayerFoundLostCity, true, false, 0, 9);
    SetGovernorSummaryEvent(events, 16, LE_PlayerDefeatedMontalban, true, false, 0, 0);
    SetGovernorSummaryEvent(events, 15, LE_PlayerDefeatedEvilCaptain, true, false, 0, 0);
    SetGovernorSummaryEvent(events, 5, LE_PlayerDefeatedMontalban, true, false, 0, 0);
    SetGovernorSummaryEvent(events, 0, LE_PlayerDefeatedMontalban, true, false, 0, 0);
    const GovernorOpeningRun run = RunGovernorEventSummaries(
        LANGUAGE_ENGLISH_US, false, -6, events);
    const std::string expected = LegacyGovernorPleasedExpected({19, 16}, -6, true);
    const std::size_t boxIndex = FindGovernorSummaryBox(run, expected);
    Require(boxIndex < run.boxes.size(),
            "C03 production message must match exact O19/O21/O22/O23 punctuation and WordWrap(52, 0) output");
    Require(run.summaryBoxCount == 1,
            "two accepted pleased events must produce exactly one C03 message box; C04 has no accepted offense");
    const GovernorOpeningBoxCall& box = run.boxes[boxIndex];
    Require(box.x == g_hudWidth / 12 && box.y == g_hudHeight / 16 &&
            box.timeout == MESSAGE_BOX_NO_TIMEOUT && box.flash == -0.5f,
            "C03 must preserve its real production message-box coordinates, timeout and flash");
    const std::string normalized = CollapseWrappedWhitespace(expected);
    const std::size_t conjunction = normalized.find(" and ");
    const std::size_t pleasedSuffix = normalized.find(". Excellent! The King will be pleased.");
    const std::size_t rankHint = normalized.find("Someday you might be promoted to");
    Require(conjunction != std::string::npos && pleasedSuffix != std::string::npos &&
            rankHint != std::string::npos && conjunction < pleasedSuffix && pleasedSuffix < rankHint,
            "C03 run-on output must place O21 before O22 and O23 after O22 in the original order");
    const std::size_t congratulation = FindOpeningEvent(run.events, "animation:1060");
    const std::size_t messageBox = FindGovernorMessageBoxEvent(run, boxIndex);
    const std::size_t soundRelease = FindOpeningEvent(run.events, "release-sound", messageBox);
    Require(congratulation < messageBox && messageBox < soundRelease,
            "C03 must animate before the real message-box consumer and release dialogue sounds afterwards");
}

void TestGovernorC03RankBranches()
{
    std::vector<LogEntry> events = MakeGovernorSummaryEvents(20);
    SetGovernorSummaryEvent(events, 19, LE_PlayerFoundLostCity, true, false, 0, 0);
    const int standings[] = {-6, -3, -1};
    const char* hints[] = {
        "Someday you might be promoted to",
        "You're well on your way to the rank of",
        "Soon you will be promoted to",
    };
    for (int i = 0; i < 3; ++i) {
        const GovernorOpeningRun run = RunGovernorEventSummaries(
            LANGUAGE_ENGLISH_US, false, standings[i], events);
        const std::string expected = LegacyGovernorPleasedExpected({19}, standings[i], true);
        Require(FindGovernorSummaryBox(run, expected) < run.boxes.size(),
                "C03 production rank/standing branch must match the original wrapped message");
        Require(expected.find(hints[i]) != std::string::npos,
                "O23/O24/O25 must retain their exact -5/-2 standing threshold selection");
        Require(run.summaryBoxCount == 1,
                "a pleased event without offenses must not create a C04 message box");
    }
}

void TestGovernorC03StandingRankBoundaries()
{
    std::vector<LogEntry> events = MakeGovernorSummaryEvents(20);
    SetGovernorSummaryEvent(events, 19, LE_PlayerFoundLostCity, true, false, 0, 0);

    struct BoundaryCase {
        int standing;
        int rank;
        const char* expectedHint;
    };
    const BoundaryCase cases[] = {
        {-5, R_Captain, "You're well on your way to the rank of"},
        {-2, R_Captain, "Soon you will be promoted to"},
        {0, R_Captain, nullptr},
        {-1, R_Duke, nullptr},
    };
    const char* forbiddenHints[] = {
        "Someday you might be promoted to",
        "You're well on your way to the rank of",
        "Soon you will be promoted to",
    };

    for (const BoundaryCase& boundary : cases) {
        const GovernorOpeningRun run = RunGovernorEventSummaries(
            LANGUAGE_ENGLISH_US, false, boundary.standing, events, 0, boundary.rank);
        const std::string expected = LegacyGovernorPleasedExpected(
            {19}, boundary.standing, true);
        const std::size_t boxIndex = FindGovernorSummaryBox(run, expected);
        Require(boxIndex < run.boxes.size() && run.summaryBoxCount == 1,
                "each C03 boundary case must reach the real Governor box with exact legacy-wrapped output");
        const std::string normalized = CollapseWrappedWhitespace(run.boxes[boxIndex].text);
        if (boundary.expectedHint != nullptr) {
            Require(normalized.find(boundary.expectedHint) != std::string::npos,
                    "standing -5 must select O24 and standing -2 must select O25");
        } else {
            for (const char* hint : forbiddenHints) {
                Require(normalized.find(hint) == std::string::npos,
                        "standing zero and R_Duke with negative standing must omit O23/O24/O25");
            }
        }
        Require(run.summaryWrapCount == 1,
                "one accepted C03 event must retain exactly one production summary wrap");
    }
}

void TestGovernorC03EmptyAndC04StandingGate()
{
    std::vector<LogEntry> events = MakeGovernorSummaryEvents(20);
    GovernorOpeningRun englishC03 = RunGovernorEventSummaries(LANGUAGE_ENGLISH_US, false, 1, events);
    Require(englishC03.summaryBoxCount == 0 &&
            englishC03.summaryBuffer == "I understand that recently ",
            "O19 must overwrite the legacy buffer for an empty list without wrapping or showing a box");
    Require(CountOpeningEvent(englishC03.events, "animation:1060") == 0,
            "an empty pleased list must not play the congratulations animation");

    SetGovernorSummaryEvent(events, 19, LE_PlayerFoundLostCity, false, true, 0, 0);
    GovernorOpeningRun standingGate = RunGovernorEventSummaries(LANGUAGE_ENGLISH_US, false, 1, events);
    Require(standingGate.summaryBoxCount == 0 &&
            standingGate.summaryBuffer == "I understand that recently ",
            "standing > 0 must suppress C04 even when an offended event exists");
    Require(standingGate.releaseCalls == englishC03.releaseCalls &&
            standingGate.animationCalls == englishC03.animationCalls &&
            standingGate.pendingFlash == englishC03.pendingFlash &&
            standingGate.summaryWrapCount == 0,
            "standing > 0 must not introduce C03/C04 wrapping, sound, animation or flash effects");

    events = MakeGovernorSummaryEvents(20);
    GovernorOpeningRun englishC04 = RunGovernorEventSummaries(LANGUAGE_ENGLISH_US, false, -1, events);
    Require(englishC04.summaryBoxCount == 0 &&
            englishC04.summaryBuffer == "I am troubled to hear that recently ",
            "O26 must overwrite the legacy buffer for an empty offense list without a box");
    Require(englishC04.releaseCalls == englishC03.releaseCalls &&
            englishC04.animationCalls == englishC03.animationCalls &&
            englishC04.pendingFlash == englishC03.pendingFlash &&
            englishC04.summaryWrapCount == 0,
            "an empty C04 offense list must not introduce wrapping, message box, sound cleanup, animation or flash");

    // Successful Russian UTF-8 publication: C03 empty while standing suppresses C04.
    const GovernorOpeningRun russianC03 = RunGovernorEventSummaries(LANGUAGE_RUSSIAN, false, 1, events);
    const std::string expectedC03 = ExpectedRussianGovernorLiteral("I understand that recently:\n");
    Require(russianC03.summaryBuffer == expectedC03,
            "an empty successful Russian C03 chain must publish the exact translated O20 lead-in");
    Require(russianC03.summaryBoxCount == 0 && russianC03.fallbackDiagnostics == 0 &&
            russianC03.summaryWrapCount == 0 &&
            CountOpeningEvent(russianC03.events, "animation:1060") == 0,
            "an empty successful Russian C03 chain must not wrap, fallback, show a summary box or animate");
    Require(russianC03.releaseCalls == englishC03.releaseCalls &&
            russianC03.animationCalls == englishC03.animationCalls &&
            russianC03.pendingFlash == englishC03.pendingFlash,
            "an empty successful Russian C03 chain must not add sound cleanup, animation or flash effects");

    // Successful Russian UTF-8 publication: C03 and C04 are both empty.
    const GovernorOpeningRun russianC04 = RunGovernorEventSummaries(LANGUAGE_RUSSIAN, false, -1, events);
    const std::string expectedC04 = ExpectedRussianGovernorLiteral("I am troubled to hear that recently:\n");
    Require(russianC04.summaryBuffer == expectedC04,
            "an empty successful Russian C04 chain must publish the exact translated O26 lead-in");
    Require(russianC04.summaryBoxCount == 0 && russianC04.fallbackDiagnostics == 0 &&
            russianC04.summaryWrapCount == 0 &&
            CountOpeningEvent(russianC04.events, "animation:1060") == 0,
            "an empty successful Russian C04 chain must not wrap, fallback, show a summary box or animate");
    Require(russianC04.releaseCalls == englishC04.releaseCalls &&
            russianC04.animationCalls == englishC04.animationCalls &&
            russianC04.pendingFlash == englishC04.pendingFlash,
            "an empty successful Russian C04 chain must not add sound cleanup, animation or flash effects");
}

std::string RussianCatalogueEntryByKey(unsigned int keyHash)
{
    Utf8Text translated;
    Require(g_textFormatter.m_stringTable != nullptr &&
                g_textFormatter.m_stringTable->IsUtf8Catalogue() &&
                g_textFormatter.m_stringTable->LookupUtf8(keyHash, &translated),
            "the active validated Russian catalogue must contain the requested fixed EventLog key");
    const std::string_view bytes = translated.Bytes();
    return std::string(bytes.data(), bytes.size());
}

void TestGovernorC03RussianEventLogFixedDescriptions()
{
    Require(static_cast<int>(LE_PlayerCapturedVillain) == 39,
            "the fixed villain EventLog fixture type must remain 39");
    Require(static_cast<int>(MT_DefeatRaymondo) == 40 &&
                static_cast<int>(MT_DefeatMendoza) == 41 &&
                static_cast<int>(MT_DefeatMontalban) == 42,
            "the three fixed villain mission payloads must retain values 40, 41 and 42");

    struct FixedVillainFixture {
        int arg1;
        unsigned int translationKey;
    };
    const FixedVillainFixture fixtures[] = {
        {MT_DefeatRaymondo, 0xBD9DDCE1u},
        {MT_DefeatMendoza, 0x16EC4580u},
        {MT_DefeatMontalban, 0xFF0D462Au},
    };

    for (const FixedVillainFixture& fixture : fixtures) {
        std::vector<LogEntry> events = MakeGovernorSummaryEvents(20);
        SetGovernorSummaryEvent(events, 19, LE_PlayerCapturedVillain, true, false,
                                fixture.arg1, 0, 0);
        const LogEntry& event = events[19];
        Require(event.type == LE_PlayerCapturedVillain && event.arg1 == fixture.arg1 &&
                    event.arg2 == 0 && event.arg3 == 0,
                "the selected fixed villain EventLog fixture must preserve type and all payloads");

        const GovernorOpeningRun run = RunGovernorEventSummaries(
            LANGUAGE_RUSSIAN, false, -6, events);
        const std::string expectedDescription =
            RussianCatalogueEntryByKey(fixture.translationKey);
        const std::string normalizedDescription =
            CollapseWrappedWhitespace(expectedDescription);
        Utf8Text checkedTranslation;
        Require(Utf8Text::TryCreate(std::string_view(expectedDescription), checkedTranslation),
                "the fixed Russian catalogue translation must be valid UTF-8");
        Require(run.fallbackDiagnostics == 0 && run.summaryBoxCount == 1 &&
                    run.summaryWrapCount == 1,
                "each fixed Russian EventLog description must use the successful C03 UTF-8 consumer path");
        Require(run.rawSummaryBuffer.find(expectedDescription) != std::string::npos,
                "the pre-WordWrap C03 snapshot must contain the actual Russian EventLog description");

        std::size_t boxIndex = run.boxes.size();
        for (std::size_t i = 0; i < run.boxes.size(); ++i) {
            if (CollapseWrappedWhitespace(run.boxes[i].text).find(normalizedDescription) !=
                std::string::npos) {
                boxIndex = i;
                break;
            }
        }
        Require(boxIndex < run.boxes.size(),
                "the real Governor message-box consumer must receive the Russian EventLog description");
        Utf8Text checkedConsumer;
        Require(Utf8Text::TryCreate(std::string_view(run.boxes[boxIndex].text), checkedConsumer),
                "the actual Russian Governor consumer output must be valid UTF-8");
        Require(WrappedExpectedAtWidth(run.rawSummaryBuffer, 52) == run.boxes[boxIndex].text,
                "the actual C03 consumer output must equal WordWrap(52, 0) applied to its raw pre-wrap snapshot");
    }
}

void TestGovernorC04LeadInVariants()
{
    std::vector<LogEntry> events = MakeGovernorSummaryEvents(20);
    GovernorOpeningRun run = RunGovernorEventSummaries(LANGUAGE_ENGLISH_US, false, -1, events);
    Require(run.summaryBuffer == "I am troubled to hear that recently " && run.summaryBoxCount == 0,
            "C04 run-on/no-C03-event lead-in must retain O26 and avoid an empty offense box");

    SetGovernorSummaryEvent(events, 19, LE_PlayerFoundLostCity, true, false, 0, 0);
    run = RunGovernorEventSummaries(LANGUAGE_ENGLISH_US, false, -1, events);
    Require(run.summaryBuffer == "However, it has also come to my attention that " &&
            run.summaryBoxCount == 1,
            "C04 run-on/with-C03-event lead-in must select the other O26 branch");

    events = MakeGovernorSummaryEvents(20);
    run = RunGovernorEventSummaries(
        LANGUAGE_RUSSIAN, false, -1, events, GOV_SUMMARY_C04_FIRST);
    const std::string expectedNoEvents = LegacyGovernorOffendedExpected({}, false, false);
    Require(run.summaryBuffer == expectedNoEvents && run.fallbackDiagnostics == 1,
            "C04 multiline/no-C03-event lead-in must publish its exact original fallback even with no offenses");

    SetGovernorSummaryEvent(events, 19, LE_PlayerFoundLostCity, true, false, 0, 0);
    run = RunGovernorEventSummaries(
        LANGUAGE_RUSSIAN, false, -1, events, GOV_SUMMARY_C04_FIRST);
    const std::string expectedWithEvents = LegacyGovernorOffendedExpected({}, false, true);
    Require(run.summaryBuffer == expectedWithEvents && run.summaryBoxCount == 1 &&
            run.fallbackDiagnostics == 1,
            "C04 multiline/with-C03-event lead-in must select its fourth variant and preserve the no-offense buffer");
}

void TestGovernorC04DuplicateAndWarning()
{
    std::vector<LogEntry> events = MakeGovernorSummaryEvents(20);
    SetGovernorSummaryEvent(events, 19, LE_PlayerFoundLostCity, false, true, 0, 11);
    SetGovernorSummaryEvent(events, 18, LE_PlayerFoundLostCity, false, true, 0, 99);
    SetGovernorSummaryEvent(events, 17, LE_PlayerDefeatedMontalban, false, true, 0, 0);
    SetGovernorSummaryEvent(events, 5, LE_PlayerDefeatedEvilCaptain, false, true, 0, 0);
    SetGovernorSummaryEvent(events, 4, LE_PlayerDefeatedMontalban, false, true, 0, 0);
    SetGovernorSummaryEvent(events, 0, LE_PlayerDefeatedEvilCaptain, false, true, 0, 0);
    const GovernorOpeningRun run = RunGovernorEventSummaries(
        LANGUAGE_ENGLISH_US, false, -1, events);
    const std::string expected = LegacyGovernorOffendedExpected({19, 18}, true, false);
    const std::size_t boxIndex = FindGovernorSummaryBox(run, expected);
    Require(boxIndex < run.boxes.size(),
            "C04 O26/O27/O28 output must match exact run-on punctuation and wrapped production text");
    Require(run.summaryBoxCount == 1,
            "C04 must emit exactly one warning box for two accepted offenses");
    const GovernorOpeningBoxCall& box = run.boxes[boxIndex];
    Require(box.x == g_hudWidth / 12 && box.y == g_hudHeight / 16 &&
            box.timeout == MESSAGE_BOX_NO_TIMEOUT && box.flash == -0.5f,
            "C04 must preserve its real production message-box coordinates, timeout and flash");
    const std::size_t boxEvent = FindGovernorMessageBoxEvent(run, boxIndex);
    const std::size_t soundRelease = FindOpeningEvent(run.events, "release-sound", boxEvent);
    Require(boxEvent < soundRelease,
            "C04 must reach the production message-box consumer before its sound cleanup");
    const std::string normalized = CollapseWrappedWhitespace(expected);
    const std::size_t first = normalized.find("you found a great lost treasure!");
    Require(first != std::string::npos &&
            normalized.find("you found a great lost treasure!", first + 1) != std::string::npos &&
            normalized.find("vanquished the Marquis Montalban") == std::string::npos &&
            normalized.find("Such offenses will not go unpunished!") != std::string::npos,
            "C04 must keep duplicate offenses, cap at two, and append O28 only with offenses");
}

void TestGovernorSummaryFallback(int failurePoint)
{
    const bool pleasedChain = failurePoint == GOV_SUMMARY_C03_FIRST ||
                              failurePoint == GOV_SUMMARY_C03_MIDDLE ||
                              failurePoint == GOV_SUMMARY_C03_LAST;
    std::vector<LogEntry> events = MakeGovernorSummaryEvents(20);
    if (pleasedChain) {
        SetGovernorSummaryEvent(events, 19, LE_PlayerFoundLostCity, true, false, 0, 0);
        SetGovernorSummaryEvent(events, 18, LE_PlayerRescuedRelative, true, false, 0, 0);
    } else {
        SetGovernorSummaryEvent(events, 19, LE_PlayerFoundLostCity, false, true, 0, 0);
        SetGovernorSummaryEvent(events, 18, LE_PlayerRescuedRelative, false, true, 0, 0);
    }
    const int standing = pleasedChain ? -6 : -1;
    const GovernorOpeningRun success = RunGovernorEventSummaries(
        LANGUAGE_RUSSIAN, false, standing, events);
    const GovernorOpeningRun fallback = RunGovernorEventSummaries(
        LANGUAGE_RUSSIAN, false, standing, events, failurePoint);
    RequireSameGovernorOpeningEffects(success, fallback);
    Require(success.fallbackDiagnostics == 0 && fallback.fallbackDiagnostics == 1,
            "one injected fragment failure must replay exactly one complete event-summary chain");
    const std::string expected = pleasedChain
        ? LegacyGovernorPleasedExpected({19, 18}, standing, false)
        : LegacyGovernorOffendedExpected({19, 18}, false, false);
    Require(FindGovernorSummaryBox(fallback, expected) < fallback.boxes.size(),
            "event-summary fallback must match the complete legacy formatter and WordWrap(52, 0) output");
}

void TestGovernorSummaryRussianUtf8AndLegacyLocales()
{
    std::vector<LogEntry> events = MakeGovernorSummaryEvents(20);
    SetGovernorSummaryEvent(events, 19, LE_PlayerFoundLostCity, true, false, 0, 0);
    SetGovernorSummaryEvent(events, 18, LE_PlayerRescuedRelative, false, true, 0, 0);
    const GovernorOpeningRun russian = RunGovernorEventSummaries(
        LANGUAGE_RUSSIAN, false, -1, events);
    Require(russian.summaryBoxCount == 2 && russian.fallbackDiagnostics == 0,
            "valid Russian C03/C04 chains must publish without fallback");
    Require(russian.boxes.size() >= 5,
            "the real Russian production visit must capture greeting, diplomacy, both summaries and farewell");
    for (std::size_t i = 2; i < 4; ++i) {
        Utf8Text checked;
        Require(Utf8Text::TryCreate(
                    std::string_view(russian.boxes[i].text.data(), russian.boxes[i].text.size()), checked),
                "Russian C03/C04 consumer text must be valid UTF-8");
        Require(russian.boxes[i].x == g_hudWidth / 12 &&
                russian.boxes[i].timeout == MESSAGE_BOX_NO_TIMEOUT &&
                russian.boxes[i].flash == -0.5f,
                "Russian C03/C04 must preserve the production message-box boundary");
    }

    const GovernorOpeningRun english = RunGovernorEventSummaries(
        LANGUAGE_ENGLISH_US, false, -1, events);
    Require(english.fallbackDiagnostics == 0 && english.summaryBoxCount == 2,
            "non-Russian event summaries must retain the direct legacy formatter route");
    Require(FindGovernorSummaryBox(english,
                LegacyGovernorPleasedExpected({19}, -1, true)) < english.boxes.size() &&
            FindGovernorSummaryBox(english,
                LegacyGovernorOffendedExpected({18}, true, true)) < english.boxes.size(),
            "non-Russian event summary text must match legacy formatter output");

    const GovernorOpeningRun pirateDay = RunGovernorEventSummaries(
        LANGUAGE_RUSSIAN, true, -1, events);
    Require(pirateDay.fallbackDiagnostics == 0 && pirateDay.summaryBoxCount == 2,
            "Pirate Day must retain the complete direct legacy formatter behavior");
    Require(FindGovernorSummaryBox(pirateDay,
                LegacyGovernorPleasedExpected({19}, -1, false)) < pirateDay.boxes.size() &&
            FindGovernorSummaryBox(pirateDay,
                LegacyGovernorOffendedExpected({18}, false, true)) < pirateDay.boxes.size(),
            "Pirate Day messages must preserve original multiline text and wrapping");
}

} // namespace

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
        } else if (scenario == "c09_o63_fallback") {
            TestFianceChallengeO63AtomicFallback();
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
        } else if (scenario == "o69_russian_label") {
            TestO69RussianLabel();
        } else if (scenario == "o69_non_russian_legacy") {
            TestO69NonRussianLegacy();
        } else if (scenario == "o69_pirate_day_legacy") {
            TestO69PirateDayLegacy();
        } else if (scenario == "o69_fallback") {
            TestO69AtomicFallback();
        } else if (scenario == "c12_o34_first_grant") {
            TestEstateO34FirstGrant();
        } else if (scenario == "c12_o35_estate_increase") {
            TestEstateO35Increase();
        } else if (scenario == "c12_non_positive_standing") {
            TestEstateNonPositiveStanding();
        } else if (scenario == "c12_non_russian_legacy") {
            TestEstateNonRussianLegacy();
        } else if (scenario == "c12_pirate_day_legacy") {
            TestEstatePirateDayLegacy();
        } else if (scenario == "c12_atomic_fallback") {
            TestEstateAtomicFallback();
        } else if (scenario == "c12_reset_favor_enabled") {
            TestEstateResetFavor(true);
        } else if (scenario == "c12_reset_favor_disabled") {
            TestEstateResetFavor(false);
        } else if (scenario == "g3e14_russian_short_29") {
            TestNearestEnemyRussianBoundary(29, true);
        } else if (scenario == "g3e14_russian_long_30") {
            TestNearestEnemyRussianBoundary(30, false);
        } else if (scenario == "g3e14_no_enemy") {
            TestNearestEnemyNoEnemy();
        } else if (scenario == "g3e14_equal_distance_tie") {
            TestNearestEnemyEqualDistanceTie();
        } else if (scenario == "g3e14_port_flags") {
            TestNearestEnemyPortFlags();
        } else if (scenario == "g3e14_rank_map_reach_gates") {
            TestNearestEnemyRankAndReachGates();
        } else if (scenario == "g3e14_non_russian_legacy") {
            TestNearestEnemyLegacy(LANGUAGE_ENGLISH_US, false);
        } else if (scenario == "g3e14_pirate_day_legacy") {
            TestNearestEnemyLegacy(LANGUAGE_RUSSIAN, true);
        } else if (scenario == "g3e14_short_notice_fallback") {
            TestNearestEnemyNoticeFallback(29, true);
        } else if (scenario == "g3e14_long_notice_fallback") {
            TestNearestEnemyNoticeFallback(30, false);
        } else if (scenario == "g3e14_route_label_fallback") {
            TestNearestEnemyRouteLabelFallback();
        } else if (scenario == "g3e_o77_o82_c12_russian") {
            TestGovernorDiplomaticMissionRussian(true);
        } else if (scenario == "g3e_o77_o82_c13_russian") {
            TestGovernorDiplomaticMissionRussian(false);
        } else if (scenario == "g3e_o77_o82_c12_non_russian_legacy") {
            TestGovernorDiplomaticMissionLegacy(true, false);
        } else if (scenario == "g3e_o77_o82_c13_non_russian_legacy") {
            TestGovernorDiplomaticMissionLegacy(false, false);
        } else if (scenario == "g3e_o77_o82_c12_pirate_day_legacy") {
            TestGovernorDiplomaticMissionLegacy(true, true);
        } else if (scenario == "g3e_o77_o82_c13_pirate_day_legacy") {
            TestGovernorDiplomaticMissionLegacy(false, true);
        } else if (scenario == "g3e_o77_o82_c12_first_fallback") {
            TestGovernorDiplomaticMissionFallback(true, 1);
        } else if (scenario == "g3e_o77_o82_c12_middle_fallback") {
            TestGovernorDiplomaticMissionFallback(true, 2);
        } else if (scenario == "g3e_o77_o82_c12_arrival_fallback") {
            TestGovernorDiplomaticMissionFallback(true, 3);
        } else if (scenario == "g3e_o77_o82_c12_choices_fallback") {
            TestGovernorDiplomaticMissionFallback(true, 4);
        } else if (scenario == "g3e_o77_o82_c13_first_fallback") {
            TestGovernorDiplomaticMissionFallback(false, 1);
        } else if (scenario == "g3e_o77_o82_c13_middle_fallback") {
            TestGovernorDiplomaticMissionFallback(false, 2);
        } else if (scenario == "g3e_o77_o82_c13_arrival_fallback") {
            TestGovernorDiplomaticMissionFallback(false, 3);
        } else if (scenario == "g3e_o77_o82_c13_choices_fallback") {
            TestGovernorDiplomaticMissionFallback(false, 4);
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
        } else if (scenario == "g3e_open_o01_russian") {
            TestGovernorOpeningRussian(0);
        } else if (scenario == "g3e_open_c01_russian") {
            TestGovernorOpeningRussian(0);
        } else if (scenario == "g3e_open_c01_below_limit") {
            TestGovernorOpeningRussian(3);
        } else if (scenario == "g3e_open_c01_at_limit") {
            TestGovernorOpeningC01AtLimit();
        } else if (scenario == "g3e_open_o05_marital_guard") {
            TestGovernorOpeningO05MaritalGuard();
        } else if (scenario == "g3e_open_o06_russian") {
            TestGovernorOpeningO06Russian();
        } else if (scenario == "g3e_open_o01_fallback") {
            TestGovernorOpeningFallback(OPEN_FAIL_O01);
        } else if (scenario == "g3e_open_c01_first_fallback") {
            TestGovernorOpeningFallback(OPEN_FAIL_C01_FIRST);
        } else if (scenario == "g3e_open_c01_middle_fallback") {
            TestGovernorOpeningFallback(OPEN_FAIL_C01_MIDDLE);
        } else if (scenario == "g3e_open_c01_last_fallback") {
            TestGovernorOpeningFallback(OPEN_FAIL_C01_LAST);
        } else if (scenario == "g3e_open_o05_fallback") {
            TestGovernorOpeningFallback(OPEN_FAIL_O05);
        } else if (scenario == "g3e_open_o06_fallback") {
            TestGovernorOpeningFallback(OPEN_FAIL_O06);
        } else if (scenario == "g3e_open_non_russian_legacy") {
            TestGovernorOpeningLegacyPaths(LANGUAGE_ENGLISH_US, false);
        } else if (scenario == "g3e_open_pirate_day_legacy") {
            TestGovernorOpeningLegacyPaths(LANGUAGE_RUSSIAN, true);
        } else if (scenario == "g3e_open_no_duplicate_effects") {
            TestGovernorOpeningNoDuplicateEffects();
        } else if (scenario == "g3e_summary_selection") {
            TestGovernorEventSummarySelection();
        } else if (scenario == "g3e_c03_run_on_window") {
            TestGovernorC03RunOnAndWindow();
        } else if (scenario == "g3e_c03_rank_branches") {
            TestGovernorC03RankBranches();
        } else if (scenario == "g3e_c03_standing_rank_boundaries") {
            TestGovernorC03StandingRankBoundaries();
        } else if (scenario == "g3e_c03_russian_eventlog_fixed_descriptions") {
            TestGovernorC03RussianEventLogFixedDescriptions();
        } else if (scenario == "g3e_c03_empty_and_c04_gate") {
            TestGovernorC03EmptyAndC04StandingGate();
        } else if (scenario == "g3e_c04_leadin_variants") {
            TestGovernorC04LeadInVariants();
        } else if (scenario == "g3e_c04_duplicate_warning") {
            TestGovernorC04DuplicateAndWarning();
        } else if (scenario == "g3e_c03_first_fallback") {
            TestGovernorSummaryFallback(GOV_SUMMARY_C03_FIRST);
        } else if (scenario == "g3e_c03_middle_fallback") {
            TestGovernorSummaryFallback(GOV_SUMMARY_C03_MIDDLE);
        } else if (scenario == "g3e_c03_last_fallback") {
            TestGovernorSummaryFallback(GOV_SUMMARY_C03_LAST);
        } else if (scenario == "g3e_c04_first_fallback") {
            TestGovernorSummaryFallback(GOV_SUMMARY_C04_FIRST);
        } else if (scenario == "g3e_c04_middle_fallback") {
            TestGovernorSummaryFallback(GOV_SUMMARY_C04_MIDDLE);
        } else if (scenario == "g3e_c04_last_fallback") {
            TestGovernorSummaryFallback(GOV_SUMMARY_C04_LAST);
        } else if (scenario == "g3e_summary_russian_and_legacy") {
            TestGovernorSummaryRussianUtf8AndLegacyLocales();
        } else if (scenario == "o59_russian_gift_reply") {
            TestO59RussianGiftReply();
        } else if (scenario == "o59_non_russian_legacy") {
            TestO59NonRussianLegacy();
        } else if (scenario == "o59_pirate_day_legacy") {
            TestO59PirateDayLegacy();
        } else if (scenario == "o59_fallback") {
            TestO59GiftReplyFallback();
        } else if (scenario == "o74_russian_wedding_pronouncement") {
            TestO74RussianWeddingPronouncement();
        } else if (scenario == "o74_non_russian_legacy") {
            TestO74NonRussianLegacy();
        } else if (scenario == "o74_pirate_day_legacy") {
            TestO74PirateDayLegacy();
        } else if (scenario == "o74_fallback") {
            TestO74AtomicFallback();
        } else if (scenario == "g3e_o36_russian_accept") {
            TestGovernorO36RussianAccept();
        } else if (scenario == "g3e_o36_russian_decline") {
            TestGovernorO36RussianDecline();
        } else if (scenario == "g3e_o36_non_russian_legacy") {
            TestGovernorO36LegacyLocale(LANGUAGE_ENGLISH_US, false);
        } else if (scenario == "g3e_o36_pirate_day_legacy") {
            TestGovernorO36LegacyLocale(LANGUAGE_RUSSIAN, true);
        } else if (scenario == "g3e_o36_feature_disabled") {
            TestGovernorO36FeatureDisabled();
        } else if (scenario == "g3e_o36_current_allegiance_ineligible") {
            TestGovernorO36CurrentAllegianceIneligible();
        } else if (scenario == "g3e_o36_no_rank_ineligible") {
            TestGovernorO36NoRankIneligible();
        } else if (scenario == "g3e_o36_higher_rank_ineligible") {
            TestGovernorO36HigherRankIneligible();
        } else if (scenario == "g3e_o36_higher_favor_ineligible") {
            TestGovernorO36HigherFavorIneligible();
        } else if (scenario == "g3e_o36_whole_message_fallback") {
            TestGovernorO36WholeMessageFallback();
        } else if (scenario == "g3e_o36_equality_boundary") {
            TestGovernorO36EqualityBoundary();
        } else if (scenario == "g3e_o72_o73_russian_ask") {
            TestGovernorO72O73RussianAsk();
        } else if (scenario == "g3e_o72_o73_decline") {
            TestGovernorO72O73Decline();
        } else if (scenario == "g3e_o72_o73_non_russian_legacy") {
            TestGovernorO72O73Legacy(LANGUAGE_ENGLISH_US,false);
        } else if (scenario == "g3e_o72_o73_pirate_day_legacy") {
            TestGovernorO72O73Legacy(LANGUAGE_RUSSIAN,true);
        } else if (scenario == "g3e_o72_fallback") {
            TestGovernorO72Fallback();
        } else if (scenario == "g3e_o73_fallback") {
            TestGovernorO73Fallback();
        } else {
            throw std::runtime_error("unknown Governor formatter scenario: " + scenario);
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
